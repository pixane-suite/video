// pixane-ia ameliorer : agrandit une vidéo (Real-ESRGAN « general x4v3 », BSD-3) ou la ralentit avec des images
// inventées entre les vraies (RIFE 4.25, MIT), avec ONNX Runtime par la carte graphique (DirectML) ou le processeur.
//
// Usage : pixane-ia ameliorer <vidéo> <sortie.mkv> agrandir <2|4> <agrandir-x4.onnx> <début> <fin> [processeur]
//         pixane-ia ameliorer <vidéo> <sortie.mkv> ralentir <2|4|8> <ralenti-rife.onnx> <début> <fin> [processeur]
// <début> <fin> : partie de la vidéo à traiter, en secondes (fin 0 : jusqu'au bout).
// Agrandir : même nombre d'images, son recopié tel quel. Ralentir : N fois plus long (mêmes images par seconde), sans son.
// La sortie est en H.265 par la carte NVIDIA (qualité presque sans perte), sinon en FFV1 (sans perte, fichier plus gros).
// Sortie standard : « materiel … », « progression <0-100> », puis « fini » ou « erreur … ».
// Un fichier « <sortie>.stop » demande l'arrêt.

#include "carte_ia.h"
#include "ia_ameliorer.h"

#include <onnxruntime_cxx_api.h>
#include <dml_provider_factory.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}
#include "hdr_image.h"

#include <opencv2/imgproc.hpp>

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {

std::string utf8(const std::wstring &t) { return carteia::utf8(t); }

// matrice de couleurs de swscale pour un flux (non indiquée : BT.709 en HD, BT.601 en dessous, comme les lecteurs)
int matrice(AVColorSpace cs, int hauteur)
{
    switch (cs) {
    case AVCOL_SPC_BT709: return SWS_CS_ITU709;
    case AVCOL_SPC_BT2020_NCL:
    case AVCOL_SPC_BT2020_CL: return SWS_CS_BT2020;
    case AVCOL_SPC_SMPTE170M:
    case AVCOL_SPC_BT470BG: return SWS_CS_ITU601;
    case AVCOL_SPC_FCC: return SWS_CS_FCC;
    case AVCOL_SPC_SMPTE240M: return SWS_CS_SMPTE240M;
    default: return hauteur >= 720 ? SWS_CS_ITU709 : SWS_CS_ITU601;
    }
}

// --- lecture : images RVB 8 bits, l'une après l'autre
struct Lecture {
    AVFormatContext *fmt = nullptr;
    AVCodecContext *dec = nullptr;
    SwsContext *sws = nullptr;
    AVPacket *p = nullptr;
    AVFrame *f = nullptr;
    int flux = -1, son = -1, L = 0, H = 0;
    double ips = 25;
    int64_t images = 0;
    bool fin = false;
    std::vector<AVPacket *> paquetsSon; // gardés pour être recopiés (agrandir)
    bool garderSon = false;
    double debut = 0, fin2 = 0; // partie à lire (secondes ; fin2 0 = jusqu'au bout)

    ~Lecture()
    {
        for (AVPacket *a : paquetsSon)
            av_packet_free(&a);
        av_frame_free(&f);
        av_packet_free(&p);
        sws_freeContext(sws);
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
    }
    bool ouvrir(const std::wstring &chemin)
    {
        if (avformat_open_input(&fmt, utf8(chemin).c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(fmt, nullptr) < 0)
            return false;
        flux = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (flux < 0)
            return false;
        son = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, flux, nullptr, 0);
        AVStream *st = fmt->streams[flux];
        const AVCodec *c = avcodec_find_decoder(st->codecpar->codec_id);
        if (!c || !(dec = avcodec_alloc_context3(c)) || avcodec_parameters_to_context(dec, st->codecpar) < 0)
            return false;
        dec->thread_count = 0;
        if (avcodec_open2(dec, c, nullptr) < 0)
            return false;
        L = dec->width;
        H = dec->height;
        const AVRational r = st->avg_frame_rate.num ? st->avg_frame_rate : st->r_frame_rate;
        ips = r.num > 0 && r.den > 0 ? av_q2d(r) : 25;
        const double duree = fmt->duration > 0 ? fmt->duration / double(AV_TIME_BASE) : 0;
        images = st->nb_frames > 0 ? st->nb_frames : int64_t(std::llround(duree * ips));
        p = av_packet_alloc();
        f = av_frame_alloc();
        if (debut > 0) {
            av_seek_frame(fmt, -1, int64_t(debut * AV_TIME_BASE), AVSEEK_FLAG_BACKWARD);
            avcodec_flush_buffers(dec);
        }
        const double fin = fin2 > debut ? fin2 : duree;
        if (fin > debut)
            images = int64_t(std::llround((fin - debut) * ips));
        return L > 0 && H > 0;
    }
    // image suivante en RVB (L × H × 3), faux à la fin
    bool suivante(cv::Mat &rvb)
    {
        while (true) {
            const int r = avcodec_receive_frame(dec, f);
            if (r == 0) {
                const AVRational tb = fmt->streams[flux]->time_base;
                const int64_t ts = f->best_effort_timestamp;
                const double t = ts == AV_NOPTS_VALUE ? debut : ts * av_q2d(tb) - (fmt->start_time > 0 ? fmt->start_time / double(AV_TIME_BASE) : 0);
                if (t < debut - 0.5 / ips)
                    continue; // avant la partie voulue
                if (fin2 > debut && t >= fin2 - 0.5 / ips)
                    return false;
                sws = sws_getCachedContext(sws, f->width, f->height, AVPixelFormat(f->format), L, H, AV_PIX_FMT_RGB24,
                                           SWS_BICUBIC, nullptr, nullptr, nullptr);
                { // les couleurs de la source (matrice et plage), sinon elles changent un peu
                    const int *c = sws_getCoefficients(matrice(f->colorspace, f->height));
                    sws_setColorspaceDetails(sws, c, f->color_range == AVCOL_RANGE_JPEG, c, 1, 0, 1 << 16, 1 << 16);
                }
                rvb.create(H, L, CV_8UC3);
                uint8_t *d[1] = {rvb.data};
                const int ls[1] = {int(rvb.step)};
                if (!hdrVersNormal(f, rvb.data, int(rvb.step), L, H, false, SWS_BICUBIC))
                    sws_scale(sws, f->data, f->linesize, 0, f->height, d, ls);
                return true;
            }
            if (r == AVERROR_EOF || fin && r == AVERROR(EAGAIN))
                return false;
            if (av_read_frame(fmt, p) < 0) {
                fin = true;
                avcodec_send_packet(dec, nullptr);
                continue;
            }
            if (p->stream_index == flux)
                avcodec_send_packet(dec, p);
            else if (garderSon && p->stream_index == son && p->pts != AV_NOPTS_VALUE) {
                const AVRational tb = fmt->streams[son]->time_base;
                const double t = p->pts * av_q2d(tb) - (fmt->start_time > 0 ? fmt->start_time / double(AV_TIME_BASE) : 0);
                if (t >= debut && (fin2 <= debut || t < fin2)) {
                    AVPacket *a = av_packet_clone(p);
                    const int64_t d = av_rescale_q(int64_t((debut + (fmt->start_time > 0 ? fmt->start_time / double(AV_TIME_BASE) : 0)) * 1000000), {1, 1000000}, tb);
                    a->pts -= d;
                    if (a->dts != AV_NOPTS_VALUE)
                        a->dts -= d;
                    paquetsSon.push_back(a);
                }
            }
            av_packet_unref(p);
        }
    }
};

// --- écriture : H.265 NVENC (presque sans perte) ou FFV1, et le son recopié
struct Ecriture {
    AVFormatContext *fmt = nullptr;
    AVCodecContext *enc = nullptr;
    AVStream *st = nullptr, *stSon = nullptr;
    SwsContext *sws = nullptr;
    AVFrame *f = nullptr;
    AVPacket *p = nullptr;
    int64_t n = 0;
    AVRational base{1, 25};
    int coef = SWS_CS_ITU709; // matrice écrite (la même que celle de la source)

    ~Ecriture()
    {
        av_packet_free(&p);
        av_frame_free(&f);
        sws_freeContext(sws);
        avcodec_free_context(&enc);
        if (fmt) {
            if (fmt->pb)
                avio_closep(&fmt->pb);
            avformat_free_context(fmt);
        }
    }
    bool ouvrir(const std::wstring &chemin, int L, int H, double ips, const AVStream *son, const AVCodecParameters *source)
    {
        // couleurs : celles de la source, inscrites dans le fichier (non indiquées : d'après la hauteur de la source)
        AVColorSpace cs = source ? source->color_space : AVCOL_SPC_UNSPECIFIED;
        AVColorPrimaries pr = source ? source->color_primaries : AVCOL_PRI_UNSPECIFIED;
        AVColorTransferCharacteristic trc = source ? source->color_trc : AVCOL_TRC_UNSPECIFIED;
        if (estHdr(trc)) { // vidéo HDR : lue en couleurs normales (hdr_image.h)
            cs = AVCOL_SPC_BT709;
            pr = AVCOL_PRI_BT709;
            trc = AVCOL_TRC_BT709;
        }
        coef = matrice(cs, source ? source->height : H);
        if (cs == AVCOL_SPC_UNSPECIFIED || cs == AVCOL_SPC_RESERVED) {
            cs = coef == SWS_CS_ITU709 ? AVCOL_SPC_BT709 : AVCOL_SPC_SMPTE170M;
            if (pr == AVCOL_PRI_UNSPECIFIED)
                pr = coef == SWS_CS_ITU709 ? AVCOL_PRI_BT709 : AVCOL_PRI_SMPTE170M;
            if (trc == AVCOL_TRC_UNSPECIFIED)
                trc = coef == SWS_CS_ITU709 ? AVCOL_TRC_BT709 : AVCOL_TRC_SMPTE170M;
        }
        if (avformat_alloc_output_context2(&fmt, nullptr, "matroska", utf8(chemin).c_str()) < 0)
            return false;
        base = av_d2q(1.0 / ips, 100000);
        for (const char *nom : {"hevc_nvenc", "ffv1"}) {
            const AVCodec *c = avcodec_find_encoder_by_name(nom);
            if (!c)
                continue;
            enc = avcodec_alloc_context3(c);
            enc->width = L;
            enc->height = H;
            enc->time_base = base;
            enc->framerate = av_inv_q(base);
            enc->pix_fmt = AV_PIX_FMT_YUV420P;
            enc->colorspace = cs;
            enc->color_primaries = pr;
            enc->color_trc = trc;
            enc->color_range = AVCOL_RANGE_MPEG;
            if (fmt->oformat->flags & AVFMT_GLOBALHEADER)
                enc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
            if (std::string(nom) == "hevc_nvenc") {
                av_opt_set(enc->priv_data, "preset", "p6", 0);
                av_opt_set(enc->priv_data, "rc", "vbr", 0);
                av_opt_set_int(enc->priv_data, "cq", 16, 0);
                enc->bit_rate = 0;
            } else {
                enc->thread_count = 0;
            }
            if (avcodec_open2(enc, c, nullptr) == 0)
                break;
            avcodec_free_context(&enc);
        }
        if (!enc)
            return false;
        st = avformat_new_stream(fmt, nullptr);
        avcodec_parameters_from_context(st->codecpar, enc);
        st->time_base = enc->time_base;
        if (son) {
            stSon = avformat_new_stream(fmt, nullptr);
            avcodec_parameters_copy(stSon->codecpar, son->codecpar);
            stSon->codecpar->codec_tag = 0;
            stSon->time_base = son->time_base;
        }
        if (avio_open(&fmt->pb, utf8(chemin).c_str(), AVIO_FLAG_WRITE) < 0 || avformat_write_header(fmt, nullptr) < 0)
            return false;
        f = av_frame_alloc();
        f->format = enc->pix_fmt;
        f->colorspace = enc->colorspace;
        f->color_primaries = enc->color_primaries;
        f->color_trc = enc->color_trc;
        f->color_range = enc->color_range;
        f->width = L;
        f->height = H;
        av_frame_get_buffer(f, 32);
        p = av_packet_alloc();
        return true;
    }
    bool vider(bool tout)
    {
        while (true) {
            const int r = avcodec_receive_packet(enc, p);
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF)
                return true;
            if (r < 0)
                return false;
            if (p->duration <= 0)
                p->duration = 1; // une image : sinon la durée du fichier oublie la dernière (MLT lit une image de moins)
            av_packet_rescale_ts(p, enc->time_base, st->time_base);
            p->stream_index = st->index;
            if (av_interleaved_write_frame(fmt, p) < 0)
                return false;
        }
        (void)tout;
    }
    bool ajouter(const cv::Mat &rvb)
    {
        sws = sws_getCachedContext(sws, rvb.cols, rvb.rows, AV_PIX_FMT_RGB24, enc->width, enc->height, enc->pix_fmt,
                                   SWS_BICUBIC, nullptr, nullptr, nullptr);
        const int *c = sws_getCoefficients(coef);
        sws_setColorspaceDetails(sws, c, 1, c, 0, 0, 1 << 16, 1 << 16);
        av_frame_make_writable(f);
        const uint8_t *s[1] = {rvb.data};
        const int ls[1] = {int(rvb.step)};
        sws_scale(sws, s, ls, 0, rvb.rows, f->data, f->linesize);
        f->pts = n++;
        return avcodec_send_frame(enc, f) >= 0 && vider(false);
    }
    bool finir(std::vector<AVPacket *> &son, AVRational baseSon)
    {
        avcodec_send_frame(enc, nullptr);
        bool ok = vider(true);
        if (stSon)
            for (AVPacket *a : son) {
                av_packet_rescale_ts(a, baseSon, stSon->time_base);
                a->stream_index = stSon->index;
                ok = av_interleaved_write_frame(fmt, a) >= 0 && ok;
            }
        return av_write_trailer(fmt) == 0 && ok;
    }
};

std::unique_ptr<Ort::Session> session(Ort::Env &env, const std::wstring &modele, bool processeur, bool &carte)
{
    Ort::SessionOptions o;
    o.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    carte = false;
    if (!processeur && !carteia::processeur()) {
        o.DisableMemPattern();
        o.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
        try {
            Ort::ThrowOnError(OrtSessionOptionsAppendExecutionProvider_DML(o, carteia::indexDirectML()));
            carte = true;
        } catch (const Ort::Exception &) {
        }
    }
    try {
        return std::make_unique<Ort::Session>(env, modele.c_str(), o);
    } catch (const Ort::Exception &) {
        if (!carte)
            throw;
    }
    carte = false;
    Ort::SessionOptions cpu;
    cpu.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    return std::make_unique<Ort::Session>(env, modele.c_str(), cpu);
}

// RVB 8 bits -> tenseur 1 × 3 × h × w (0 à 1)
void versTenseur(const cv::Mat &rvb, std::vector<float> &t)
{
    const int h = rvb.rows, w = rvb.cols;
    t.resize(size_t(3) * h * w);
    for (int y = 0; y < h; ++y) {
        const uint8_t *l = rvb.ptr<uint8_t>(y);
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 3; ++c)
                t[(size_t(c) * h + y) * w + x] = l[x * 3 + c] / 255.0f;
    }
}

void depuisTenseur(const float *t, int h, int w, cv::Mat &rvb, int x0, int y0, int dx, int dy, int l, int hh)
{
    // copie la partie [dx, dx + l) × [dy, dy + hh) du tenseur à (x0, y0) dans rvb
    for (int y = 0; y < hh; ++y) {
        uint8_t *o = rvb.ptr<uint8_t>(y0 + y) + size_t(x0) * 3;
        for (int x = 0; x < l; ++x)
            for (int c = 0; c < 3; ++c) {
                const float v = t[(size_t(c) * h + dy + y) * w + dx + x];
                o[x * 3 + c] = uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255));
            }
    }
}

// agrandissement ×4 par tuiles de taille fixe (une seule forme : DirectML garde son calcul préparé), puis réduit si ×2
bool agrandir(Ort::Session &s, const cv::Mat &rvb, int facteur, cv::Mat &sortie)
{
    constexpr int T = 192, M = 16; // tuile utile et marge autour (pas de raccord visible)
    const int h = rvb.rows, w = rvb.cols;
    cv::Mat bord;
    cv::copyMakeBorder(rvb, bord, M, M + T, M, M + T, cv::BORDER_REFLECT_101);
    cv::Mat x4(h * 4, w * 4, CV_8UC3);
    std::vector<float> t;
    const std::array<int64_t, 4> forme{1, 3, T + 2 * M, T + 2 * M};
    Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    const char *entree[] = {"image"}, *sortieNom[] = {"agrandie"};
    for (int y = 0; y < h; y += T)
        for (int x = 0; x < w; x += T) {
            versTenseur(bord(cv::Rect(x, y, T + 2 * M, T + 2 * M)), t);
            Ort::Value v = Ort::Value::CreateTensor<float>(mem, t.data(), t.size(), forme.data(), 4);
            auto r = s.Run(Ort::RunOptions{nullptr}, entree, &v, 1, sortieNom, 1);
            const int S = (T + 2 * M) * 4;
            depuisTenseur(r[0].GetTensorData<float>(), S, S, x4, x * 4, y * 4, M * 4, M * 4, std::min(T, w - x) * 4,
                          std::min(T, h - y) * 4);
        }
    if (facteur == 4)
        sortie = x4;
    else
        cv::resize(x4, sortie, cv::Size(w * facteur, h * facteur), 0, 0, cv::INTER_AREA);
    return true;
}

// image au temps « t » (0 à 1) entre a et b
cv::Mat entre(Ort::Session &s, const cv::Mat &a, const cv::Mat &b, float t)
{
    const int h = a.rows, w = a.cols, H = (h + 63) / 64 * 64, W = (w + 63) / 64 * 64;
    cv::Mat pa, pb;
    cv::copyMakeBorder(a, pa, 0, H - h, 0, W - w, cv::BORDER_REPLICATE);
    cv::copyMakeBorder(b, pb, 0, H - h, 0, W - w, cv::BORDER_REPLICATE);
    std::vector<float> ta, tb;
    versTenseur(pa, ta);
    versTenseur(pb, tb);
    const std::array<int64_t, 4> forme{1, 3, H, W}, formeT{1, 1, 1, 1};
    Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    std::array<Ort::Value, 3> v{Ort::Value::CreateTensor<float>(mem, ta.data(), ta.size(), forme.data(), 4),
                                Ort::Value::CreateTensor<float>(mem, tb.data(), tb.size(), forme.data(), 4),
                                Ort::Value::CreateTensor<float>(mem, &t, 1, formeT.data(), 4)};
    const char *entrees[] = {"img0", "img1", "t"}, *sorties[] = {"image"};
    auto r = s.Run(Ort::RunOptions{nullptr}, entrees, v.data(), 3, sorties, 1);
    cv::Mat res(h, w, CV_8UC3);
    depuisTenseur(r[0].GetTensorData<float>(), H, W, res, 0, 0, 0, 0, w, h);
    return res;
}

} // namespace

int ameliorer(int argc, wchar_t **argv)
{
    if (argc < 9) {
        std::printf("erreur usage : pixane-ia ameliorer <video> <sortie.mkv> agrandir|ralentir <facteur> <modele.onnx> <debut> <fin> [processeur]\n");
        return 1;
    }
    const std::wstring video = argv[2], sortie = argv[3], mode = argv[4], modele = argv[6];
    const int facteur = _wtoi(argv[5]);
    const bool processeur = argc > 9 && std::wstring(argv[9]) == L"processeur";
    const bool agr = mode == L"agrandir";
    if ((agr && facteur != 2 && facteur != 4) || (!agr && mode != L"ralentir") || (!agr && facteur != 2 && facteur != 4 && facteur != 8)) {
        std::printf("erreur reglages\n");
        return 1;
    }
    const std::filesystem::path stop = std::filesystem::path(sortie).concat(L".stop");
    std::error_code ec;
    std::filesystem::remove(stop, ec);
    Lecture lec;
    lec.garderSon = agr;
    lec.debut = std::max(0.0, _wtof(argv[7]));
    lec.fin2 = std::max(0.0, _wtof(argv[8]));
    if (!lec.ouvrir(video)) {
        std::printf("erreur lecture\n");
        return 2;
    }
    if (agr && int64_t(lec.L) * lec.H * facteur * facteur > int64_t(7680) * 4320) {
        std::printf("erreur taille : l'image agrandie dépasserait 8K\n");
        return 2;
    }
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    bool carte = false;
    std::unique_ptr<Ort::Session> s;
    try {
        s = session(env, modele, processeur, carte);
    } catch (const Ort::Exception &e) {
        std::printf("erreur modele %s\n", e.what());
        return 3;
    }
    std::printf(carte ? "materiel carte %s\n" : "materiel processeur%s\n", carte ? carteia::utf8(carteia::utilisee().nom).c_str() : "");
    Ecriture ecr;
    const int L = agr ? lec.L * facteur : lec.L, H = agr ? lec.H * facteur : lec.H;
    if (!ecr.ouvrir(sortie, L, H, lec.ips, agr && lec.son >= 0 ? lec.fmt->streams[lec.son] : nullptr,
                     lec.fmt->streams[lec.flux]->codecpar)) {
        std::printf("erreur ecriture\n");
        return 4;
    }
    const int64_t total = std::max<int64_t>(1, lec.images);
    int64_t fait = 0;
    int dernier = -1;
    cv::Mat avant, im, res;
    bool ok = true, arret = false;
    try {
        while (lec.suivante(im)) {
            if (std::filesystem::exists(stop, ec)) {
                arret = true;
                break;
            }
            if (agr) {
                agrandir(*s, im, facteur, res);
                ok = ecr.ajouter(res);
            } else {
                if (!avant.empty())
                    for (int k = 1; k < facteur && ok; ++k)
                        ok = ecr.ajouter(entre(*s, avant, im, float(k) / facteur));
                ok = ok && ecr.ajouter(im);
                im.copyTo(avant);
            }
            if (!ok)
                break;
            const int pc = int(std::min<int64_t>(99, ++fait * 100 / total));
            if (pc != dernier) {
                std::printf("progression %d\n", pc);
                dernier = pc;
            }
        }
        // ralenti : la dernière image dure aussi « facteur » images (durée juste : n × facteur)
        if (!agr && !arret && ok && !avant.empty())
            for (int k = 1; k < facteur && ok; ++k)
                ok = ecr.ajouter(avant);
    } catch (const Ort::Exception &e) {
        std::printf("erreur calcul %s\n", e.what());
        ok = false;
    }
    const AVRational baseSon = lec.son >= 0 ? lec.fmt->streams[lec.son]->time_base : AVRational{1, 1000};
    ok = ecr.finir(lec.paquetsSon, baseSon) && ok;
    if (arret) {
        std::filesystem::remove(stop, ec);
        std::printf("erreur arrete\n");
        return 5;
    }
    if (!ok || fait == 0) {
        std::printf("erreur ecriture\n");
        return 4;
    }
    std::printf("progression 100\nfini\n");
    return 0;
}
