// Enlever un texte d'une vidéo (titre, nom d'artiste, logo) : pixane-ia reperer / texte.
//
//   pixane-ia reperer <vidéo> <seconde> <det.onnx> <image.jpg> [<couche.texte>…]   (« - » à la place du modèle :
//     l'image seulement)
//     Image de la vidéo à cette seconde (JPEG) et zones de texte trouvées : « zone x0 y0 x1 y1 » (fractions de
//     l'image), puis « fini ».
//   pixane-ia texte <vidéo> <det.onnx> <lama.onnx> <sortie.texte> <t0> <t1> <mode> <zones> [<couche.texte>…]
//     « pinceau=<image.pgm> » (parmi les couches) : zone peinte à la main (blanc = zone), ajoutée aux rectangles.
//     « debut=<s> », « fin=<s> » : partie choisie par l'utilisateur (secondes du fichier) ; avant et après, l'endroit
//     est propre et peut servir de décor. Sans eux, le texte ou l'élément est supposé là dans tout le fichier.
//     « interdit=<t0>|<t1>|<zones>|<image.pgm, .masques ou rien> » : autre partie du même élément, plus tard : pas de
//     décor là (.masques pas encore calculé : pas de décor du tout dans ces images).
//     « suivre=<dossier des modèles>|<seconde>|<fichier .masques> » : l'élément qui bouge, montré à cette seconde par les
//     zones, est suivi image par image (voir ia_suivi.h) ; les masques déjà calculés sont relus.
//   pixane-ia suivre <vidéo> <dossier des modèles> <sortie.masques> <t0> <t1> <seconde> <zones> [pinceau=…] [couches…]
//     Le suivi seul : fichier .masques : « PXMASQ01 », largeur, hauteur (u32), images par seconde (f64), première image
//     (i32), nombre (u32), puis pour chaque image : taille (u32, 0 = rien) et masque compressé par zlib.
//     Couches : textes déjà enlevés (fichiers .texte précédents), recollés sur chaque image lue : le texte suivant est
//     enlevé d'une image déjà nettoyée (jamais l'ancien texte repris comme décor).
//     Refait les images de t0 à t1 (secondes du fichier) sans le texte. mode : lettres (le texte seul), bloc (tout le
//     bloc autour du texte : logo avec un dessin) ou rectangle (toute la zone, sans repérage) ; zones : choisies par
//     l'utilisateur, « x0,y0,x1,y1;… » en fractions de l'image : seul ce qui est dedans est enlevé.
//
// Méthode :
//   1. repérage du texte image par image (PP-OCRv4 « det », Apache-2.0), seulement dans les zones ; gardé s'il est
//      stable (6 images sur 9), élargi dans le temps et autour des lettres ;
//   2. mouvement de la caméra d'une image à l'autre (points ORB hors du texte, homographie, OpenCV Apache-2.0) ;
//   3. pour chaque pixel caché par le texte : la vraie image du décor, prise dans l'image la plus proche (avant ou
//      après, jusqu'à 8 s) où cet endroit est visible, recalée sur le mouvement de la caméra, en pleine définition ;
//      (élément qui bouge, suivi : voir ia_flot.inc)
//   4. ce qui n'est visible nulle part : inventé par LaMa (Apache-2.0, en 512 × 512) d'après ce qui l'entoure, par
//      petites parties (chaque texte à part, un long texte en morceaux) : moins réduit, donc plus net.
// Sortie standard : « materiel … », « progression <0-100> », puis « fini » ou « erreur … ».
//
// Fichier .texte (lu par le filtre pixane_texte) : seulement ce qui change, sans perte :
//   « PXTEXT01 », largeur (u32), hauteur (u32), images par seconde (f64) ;
//   pour chaque image refaite : rectangle x, y, l, h (i32, pixels du fichier) puis l × h pixels RGBA compressés par
//   zlib (A = part de l'image refaite, 0 hors du texte) ;
//   table : pour chaque image de « premiere » à premiere + nombre - 1 : début (u64) et taille (u32, 0 = rien) ;
//   pour finir : position de la table (u64), premiere (i32), nombre (u32), « PXTEXT01 ».
// Image n° i = image du fichier au temps i / ips.

#include "carte_ia.h"
#include "ia_affinage.h"
#include "ia_suivi.h"
#include "ia_texte.h"

#include <onnxruntime_cxx_api.h>
#include <dml_provider_factory.h>

#include <opencv2/calib3d.hpp>
#include <opencv2/core.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}
#include "hdr_image.h"

#include <zlib.h>

#include <windows.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int LARGEUR_REPERAGE = 960; // largeur des images pour le repérage et le mouvement
// masque élargi de r points dans toutes les directions (disque) ; même durée quel que soit r
static cv::Mat elargir(const cv::Mat &m, int r)
{
    if (cv::countNonZero(m) == 0)
        return cv::Mat::zeros(m.size(), CV_8U);
    cv::Mat d;
    cv::distanceTransform(m == 0, d, cv::DIST_L2, cv::DIST_MASK_PRECISE);
    return d <= float(r) + 0.25f;
}

// partie « cadre » d'une image agrandie à la taille « pleine », sans calculer le reste
static cv::Mat agrandirCadre(const cv::Mat &m, cv::Size pleine, const cv::Rect &cadre, int methode)
{
    const double sx = double(m.cols) / pleine.width, sy = double(m.rows) / pleine.height;
    const cv::Matx23d M(sx, 0, (cadre.x + 0.5) * sx - 0.5, 0, sy, (cadre.y + 0.5) * sy - 0.5);
    cv::Mat x;
    cv::warpAffine(m, x, M, cadre.size(), methode | cv::WARP_INVERSE_MAP, cv::BORDER_REPLICATE);
    return x;
}

// valeurs connues (masque) prolongées partout ailleurs, en douceur : pyramide « pousser / tirer »
static cv::Mat prolonger(const cv::Mat &valeurs, const cv::Mat &connu)
{
    cv::Mat poids;
    connu.convertTo(poids, CV_32F, 1.0 / 255);
    cv::Mat v = valeurs.clone();
    v.setTo(cv::Scalar::all(0), connu == 0);
    std::vector<cv::Mat> vs{v}, ps{poids};
    while (vs.back().cols > 2 && vs.back().rows > 2) {
        cv::Mat pv, pp;
        cv::Mat vp;
        std::vector<cv::Mat> c;
        cv::split(vs.back(), c);
        for (cv::Mat &x : c)
            x = x.mul(ps.back());
        cv::merge(c, vp);
        cv::resize(vp, pv, cv::Size((vs.back().cols + 1) / 2, (vs.back().rows + 1) / 2), 0, 0, cv::INTER_AREA);
        cv::resize(ps.back(), pp, pv.size(), 0, 0, cv::INTER_AREA);
        cv::split(pv, c);
        for (cv::Mat &x : c)
            cv::divide(x, cv::max(pp, 1e-6), x);
        cv::merge(c, pv);
        vs.push_back(pv);
        ps.push_back(cv::min(pp * 4.0, 1.0));
    }
    for (int n = int(vs.size()) - 2; n >= 0; --n) {
        cv::Mat haut;
        cv::resize(vs[size_t(n) + 1], haut, vs[size_t(n)].size(), 0, 0, cv::INTER_LINEAR);
        std::vector<cv::Mat> a, b;
        cv::split(vs[size_t(n)], a);
        cv::split(haut, b);
        for (size_t c = 0; c < a.size(); ++c)
            a[c] = a[c].mul(ps[size_t(n)]) + b[c].mul(1.0 - ps[size_t(n)]);
        cv::merge(a, vs[size_t(n)]);
    }
    return vs[0];
}

constexpr double PORTEE = 8.0;        // secondes avant / après où chercher le décor (au moins)
constexpr double PORTEE_MAX = 15.0;   // texte long : la portée suit sa durée (images propres d'avant et d'après), au plus
constexpr double MORCEAU = 2.0;       // longueur d'une partie, en fois sa largeur (au moins LONGUEUR pixels)
constexpr int LONGUEUR = 300;
constexpr int RECOUVRE = 32;          // pixels communs à deux parties voisines (fondues l'une dans l'autre)
constexpr double BLOC = 20.0;         // secondes de texte traitées d'un coup (mémoire)

std::string utf8(const std::wstring &texte)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, texte.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, texte.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

// ---------- lecture de la vidéo (FFmpeg), images BGR en pleine définition -----------------------------------------

// Fichier .texte déjà calculé (couche précédente), recollé sur les images lues.
struct CoucheLue {
    std::ifstream f;
    int premiere = 0, L = 0, H = 0;
    std::vector<std::pair<uint64_t, uint32_t>> table;

    bool ouvrir(const std::filesystem::path &chemin)
    {
        f.open(chemin, std::ios::binary);
        char magie[8];
        uint32_t l = 0, h = 0;
        if (!f.read(magie, 8) || std::memcmp(magie, "PXTEXT01", 8) != 0 || !f.read(reinterpret_cast<char *>(&l), 4)
            || !f.read(reinterpret_cast<char *>(&h), 4))
            return false;
        L = int(l);
        H = int(h);
        f.seekg(-24, std::ios::end);
        uint64_t pos = 0;
        int32_t p = 0;
        uint32_t n = 0;
        if (!f.read(reinterpret_cast<char *>(&pos), 8) || !f.read(reinterpret_cast<char *>(&p), 4)
            || !f.read(reinterpret_cast<char *>(&n), 4) || n > 10000000)
            return false;
        premiere = p;
        table.resize(n);
        f.seekg(std::streamoff(pos));
        for (auto &[debut, taille] : table)
            if (!f.read(reinterpret_cast<char *>(&debut), 8) || !f.read(reinterpret_cast<char *>(&taille), 4))
                return false;
        return true;
    }
    // pièce d'une image : rectangle et pixels RGBA ; false s'il n'y en a pas
    bool piece(int numero, cv::Rect &r, cv::Mat &rgba)
    {
        const int i = numero - premiere;
        if (i < 0 || i >= int(table.size()) || table[size_t(i)].second <= 16)
            return false;
        std::vector<char> b(table[size_t(i)].second);
        f.clear();
        f.seekg(std::streamoff(table[size_t(i)].first));
        if (!f.read(b.data(), std::streamsize(b.size())))
            return false;
        int32_t rc[4];
        std::memcpy(rc, b.data(), 16);
        r = cv::Rect(rc[0], rc[1], rc[2], rc[3]);
        if (r.width <= 0 || r.height <= 0 || (r & cv::Rect(0, 0, L, H)) != r)
            return false;
        rgba.create(r.height, r.width, CV_8UC4);
        uLongf n = uLongf(rgba.total() * 4);
        return uncompress(rgba.data, &n, reinterpret_cast<const Bytef *>(b.data() + 16), uLong(b.size() - 16)) == Z_OK
               && n == rgba.total() * 4;
    }
    void appliquer(int numero, cv::Mat &bgr)
    {
        cv::Rect r;
        cv::Mat rgba;
        if (bgr.cols != L || bgr.rows != H || !piece(numero, r, rgba))
            return;
        cv::Mat zone = bgr(r);
        for (int y = 0; y < r.height; ++y) {
            const uint8_t *s = rgba.ptr<uint8_t>(y);
            uint8_t *d = zone.ptr<uint8_t>(y);
            for (int x = 0; x < r.width; ++x, s += 4, d += 3) {
                const int a = s[3];
                if (!a)
                    continue;
                d[0] = uint8_t((d[0] * (255 - a) + s[2] * a + 127) / 255);
                d[1] = uint8_t((d[1] * (255 - a) + s[1] * a + 127) / 255);
                d[2] = uint8_t((d[2] * (255 - a) + s[0] * a + 127) / 255);
            }
        }
    }
};

struct Lecteur {
    std::vector<std::unique_ptr<CoucheLue>> couches; // textes déjà enlevés, recollés dans l'ordre
    bool ajouterCouche(const std::filesystem::path &chemin)
    {
        auto c = std::make_unique<CoucheLue>();
        if (!c->ouvrir(chemin))
            return false;
        couches.push_back(std::move(c));
        return true;
    }
    AVFormatContext *fmt = nullptr;
    AVCodecContext *dec = nullptr;
    AVStream *st = nullptr;
    int flux = -1;
    SwsContext *sws = nullptr;
    AVPacket *paquet = nullptr;
    AVFrame *image = nullptr;
    bool finLecture = false, vide = false;
    int L = 0, H = 0;
    double ips = 25, duree = 0;
    int64_t depart = 0;
    int dernier = -1;

    ~Lecteur()
    {
        av_frame_free(&image);
        av_packet_free(&paquet);
        sws_freeContext(sws);
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
    }
    bool ouvrir(const std::filesystem::path &chemin)
    {
        if (avformat_open_input(&fmt, utf8(chemin.wstring()).c_str(), nullptr, nullptr) < 0
            || avformat_find_stream_info(fmt, nullptr) < 0)
            return false;
        flux = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (flux < 0)
            return false;
        st = fmt->streams[flux];
        const AVCodec *codec = avcodec_find_decoder(st->codecpar->codec_id);
        dec = codec ? avcodec_alloc_context3(codec) : nullptr;
        if (!dec || avcodec_parameters_to_context(dec, st->codecpar) < 0)
            return false;
        dec->thread_count = 0;
        if (avcodec_open2(dec, codec, nullptr) < 0)
            return false;
        const AVRational r = st->avg_frame_rate.num > 0 ? st->avg_frame_rate : st->r_frame_rate;
        ips = r.num > 0 && r.den > 0 ? av_q2d(r) : 25.0;
        duree = st->duration != AV_NOPTS_VALUE ? st->duration * av_q2d(st->time_base) : fmt->duration / double(AV_TIME_BASE);
        depart = st->start_time != AV_NOPTS_VALUE ? st->start_time : 0;
        L = dec->width;
        H = dec->height;
        paquet = av_packet_alloc();
        image = av_frame_alloc();
        return L > 0 && H > 0;
    }
    int nombre() const { return std::max(1, int(std::lround(duree * ips))); }
    void aller(double seconde)
    {
        const int64_t ts = depart + int64_t(std::max(0.0, seconde) / av_q2d(st->time_base));
        av_seek_frame(fmt, flux, ts, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(dec);
        finLecture = vide = false;
        dernier = -1;
    }
    // Image suivante (BGR) et son numéro ; false à la fin. Les images en double sont sautées.
    bool suivante(cv::Mat &bgr, int &numero)
    {
        while (true) {
            const int r = avcodec_receive_frame(dec, image);
            if (r == 0) {
                const int64_t pts = image->best_effort_timestamp != AV_NOPTS_VALUE ? image->best_effort_timestamp : image->pts;
                numero = pts != AV_NOPTS_VALUE ? int(std::lround((pts - depart) * av_q2d(st->time_base) * ips)) : dernier + 1;
                if (numero <= dernier)
                    continue;
                dernier = numero;
                bgr.create(image->height, image->width, CV_8UC3);
                sws = sws_getCachedContext(sws, image->width, image->height, AVPixelFormat(image->format), image->width,
                                           image->height, AV_PIX_FMT_BGR24, SWS_BILINEAR, nullptr, nullptr, nullptr);
                { // mêmes couleurs que l'affichage et l'exportation (sinon la partie refaite change de teinte)
                    int norme = SWS_CS_ITU709;
                    switch (image->colorspace) {
                    case AVCOL_SPC_BT709: break;
                    case AVCOL_SPC_BT2020_NCL:
                    case AVCOL_SPC_BT2020_CL: norme = SWS_CS_BT2020; break;
                    case AVCOL_SPC_SMPTE170M:
                    case AVCOL_SPC_BT470BG: norme = SWS_CS_ITU601; break;
                    case AVCOL_SPC_FCC: norme = SWS_CS_FCC; break;
                    case AVCOL_SPC_SMPTE240M: norme = SWS_CS_SMPTE240M; break;
                    default: norme = image->width * image->height > 750000 ? SWS_CS_ITU709 : SWS_CS_ITU601; // comme MLT
                    }
                    const int *c = sws_getCoefficients(norme);
                    sws_setColorspaceDetails(sws, c, image->color_range == AVCOL_RANGE_JPEG, c, 1, 0, 1 << 16, 1 << 16);
                }
                uint8_t *dst[1] = {bgr.data};
                int pas[1] = {int(bgr.step)};
                if (!hdrVersNormal(image, bgr.data, int(bgr.step), image->width, image->height, true, SWS_BILINEAR))
                    sws_scale(sws, image->data, image->linesize, 0, image->height, dst, pas);
                for (auto &c : couches)
                    c->appliquer(numero, bgr);
                return true;
            }
            if (r == AVERROR_EOF || vide)
                return false;
            if (finLecture) {
                avcodec_send_packet(dec, nullptr);
                vide = true;
                continue;
            }
            if (av_read_frame(fmt, paquet) < 0) {
                finLecture = true;
                continue;
            }
            if (paquet->stream_index == flux)
                avcodec_send_packet(dec, paquet);
            av_packet_unref(paquet);
        }
    }
};

// ---------- modèles (ONNX Runtime : carte graphique par DirectML, sinon processeur) ----------------------------------

std::unique_ptr<Ort::Session> session(Ort::Env &env, const std::filesystem::path &modele, bool &carte)
{
    Ort::SessionOptions options;
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
    options.DisableMemPattern();
    options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
    carte = false;
    if (!carteia::processeur()) try {
        Ort::ThrowOnError(OrtSessionOptionsAppendExecutionProvider_DML(options, carteia::indexDirectML()));
        carte = true;
        return std::make_unique<Ort::Session>(env, modele.wstring().c_str(), options);
    } catch (const Ort::Exception &) {
    }
    carte = false;
    Ort::SessionOptions cpu;
    cpu.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    return std::make_unique<Ort::Session>(env, modele.wstring().c_str(), cpu);
}

// Repérage du texte (PP-OCRv4 det) : probabilité « texte » pour chaque pixel de l'image (BGR, taille de repérage).
struct Reperage {
    std::unique_ptr<Ort::Session> s;
    std::string entree, sortie;
    std::vector<float> tenseur;

    cv::Mat probabilite(const cv::Mat &bgr)
    {
        const int l32 = (bgr.cols + 31) / 32 * 32, h32 = (bgr.rows + 31) / 32 * 32;
        cv::Mat x;
        cv::resize(bgr, x, cv::Size(l32, h32), 0, 0, cv::INTER_LINEAR);
        const float moy[3] = {0.485f, 0.456f, 0.406f}, ect[3] = {0.229f, 0.224f, 0.225f};
        const size_t plan = size_t(l32) * h32;
        tenseur.resize(3 * plan);
        for (int y = 0; y < h32; ++y) {
            const uint8_t *p = x.ptr<uint8_t>(y);
            for (int xx = 0; xx < l32; ++xx)
                for (int c = 0; c < 3; ++c)
                    tenseur[c * plan + size_t(y) * l32 + xx] = (p[xx * 3 + c] / 255.0f - moy[c]) / ect[c];
        }
        const std::array<int64_t, 4> forme{1, 3, h32, l32};
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        Ort::Value v = Ort::Value::CreateTensor<float>(mem, tenseur.data(), tenseur.size(), forme.data(), 4);
        const char *e[] = {entree.c_str()}, *so[] = {sortie.c_str()};
        auto r = s->Run(Ort::RunOptions{nullptr}, e, &v, 1, so, 1);
        const auto dims = r[0].GetTensorTypeAndShapeInfo().GetShape();
        const int sh = int(dims[dims.size() - 2]), sl = int(dims[dims.size() - 1]);
        cv::Mat p(sh, sl, CV_32F, const_cast<float *>(r[0].GetTensorData<float>()));
        cv::Mat q;
        cv::resize(p, q, bgr.size(), 0, 0, cv::INTER_LINEAR);
        return q;
    }
};

// LaMa : remplit les trous (masque) d'une image RGB 512 × 512 ; sortie 0 à 255.
struct Lama {
    std::unique_ptr<Ort::Session> s;
    std::string image, masque, sortie;
    std::vector<float> ti, tm;

    // bgr : image (taille quelconque), trous : masque (255 = à inventer) ; rend l'image remplie à la même taille.
    cv::Mat remplir(const cv::Mat &bgr, const cv::Mat &trous, int bord = 3)
    {
        cv::Mat x, m;
        cv::resize(bgr, x, cv::Size(512, 512), 0, 0, cv::INTER_AREA);
        // tout point qui contient un peu du trou est dans le trou : le texte ne déborde jamais sur ce que l'IA voit
        cv::resize(trous, m, cv::Size(512, 512), 0, 0, cv::INTER_AREA);
        m = m > 0;
        cv::dilate(m, m, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(bord, bord)));
        x.setTo(cv::Scalar::all(0), m); // ce qui est effacé (couleur du titre) ne doit rien donner à l'IA
        const size_t plan = 512 * 512;
        ti.resize(3 * plan);
        tm.resize(plan);
        for (int y = 0; y < 512; ++y) {
            const uint8_t *p = x.ptr<uint8_t>(y), *q = m.ptr<uint8_t>(y);
            for (int xx = 0; xx < 512; ++xx) {
                for (int c = 0; c < 3; ++c) // BGR -> RGB
                    ti[c * plan + size_t(y) * 512 + xx] = p[xx * 3 + 2 - c] / 255.0f;
                tm[size_t(y) * 512 + xx] = q[xx] ? 1.0f : 0.0f;
            }
        }
        const std::array<int64_t, 4> fi{1, 3, 512, 512}, fm{1, 1, 512, 512};
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        Ort::Value entrees[2] = {Ort::Value::CreateTensor<float>(mem, ti.data(), ti.size(), fi.data(), 4),
                                 Ort::Value::CreateTensor<float>(mem, tm.data(), tm.size(), fm.data(), 4)};
        const char *e[] = {image.c_str(), masque.c_str()}, *so[] = {sortie.c_str()};
        auto r = s->Run(Ort::RunOptions{nullptr}, e, entrees, 2, so, 1);
        const float *v = r[0].GetTensorData<float>();
        cv::Mat y(512, 512, CV_8UC3);
        for (int yy = 0; yy < 512; ++yy) {
            uint8_t *p = y.ptr<uint8_t>(yy);
            for (int xx = 0; xx < 512; ++xx)
                for (int c = 0; c < 3; ++c)
                    p[xx * 3 + 2 - c] = cv::saturate_cast<uint8_t>(v[c * plan + size_t(yy) * 512 + xx]);
        }
        cv::Mat res;
        cv::resize(y, res, bgr.size(), 0, 0, cv::INTER_CUBIC);
        return res;
    }
};

// ---------- masques (taille de repérage), gardés compressés --------------------------------------------------------

struct Masques {
    int l = 0, h = 0;
    std::vector<std::vector<uint8_t>> z; // vide = aucun texte

    int nombre() const { return int(z.size()); }
    void ajouter(const cv::Mat &m)
    {
        z.emplace_back();
        if (cv::countNonZero(m) == 0)
            return;
        uLongf taille = compressBound(uLong(m.total()));
        z.back().resize(taille);
        compress2(z.back().data(), &taille, m.data, uLong(m.total()), 1);
        z.back().resize(taille);
    }
    bool vide(int i) const { return i < 0 || i >= nombre() || z[i].empty(); }
    cv::Mat lire(int i) const
    {
        cv::Mat m = cv::Mat::zeros(h, l, CV_8U);
        if (!vide(i)) {
            uLongf taille = uLongf(m.total());
            uncompress(m.data, &taille, z[i].data(), uLong(z[i].size()));
        }
        return m;
    }
};

// Pour chaque image : nombre de masques non nuls (pixel par pixel) entre i - r et i + r, comparé à « seuil ».
// « et » : le résultat garde seulement ce qui est aussi dans le masque de l'image i.
Masques fenetre(const Masques &src, int r, int seuil, bool et)
{
    Masques res;
    res.l = src.l;
    res.h = src.h;
    cv::Mat somme = cv::Mat::zeros(src.h, src.l, CV_16S);
    auto ajouterA = [&](int j, int signe) {
        if (src.vide(j))
            return;
        cv::Mat m = src.lire(j);
        cv::Mat m16;
        m.convertTo(m16, CV_16S, 1.0 / 255);
        if (signe > 0)
            somme += m16;
        else
            somme -= m16;
    };
    for (int j = 0; j < std::min(r, src.nombre()); ++j)
        ajouterA(j, 1);
    for (int i = 0; i < src.nombre(); ++i) {
        ajouterA(i + r, 1);
        ajouterA(i - r - 1, -1);
        cv::Mat m = somme >= seuil; // 255 / 0
        if (et)
            m &= src.lire(i);
        res.ajouter(m);
    }
    return res;
}

// Masque d'une image : texte repéré (élargi à la taille réelle des lettres), seulement dans les zones.
// Zones choisies (rectangles et zone peinte), à la taille de repérage.
cv::Mat masqueZones(cv::Size t, const std::vector<cv::Rect> &zones, const cv::Mat &peint)
{
    cv::Mat m = cv::Mat::zeros(t, CV_8U);
    for (const cv::Rect &z : zones)
        m(z) = 255;
    if (!peint.empty())
        m |= peint;
    return m;
}

cv::Mat masqueTexte(const cv::Mat &proba, const std::vector<cv::Rect> &zones, bool bloc, const cv::Mat &peint = {})
{
    cv::Mat binaire = proba > 0.3f;
    const cv::Mat dansZones = masqueZones(proba.size(), zones, peint);
    binaire &= dansZones;
    cv::Mat lab, stats, centres;
    const int n = cv::connectedComponentsWithStats(binaire, lab, stats, centres, 8, CV_32S);
    cv::Mat res = cv::Mat::zeros(proba.size(), CV_8U);
    for (int i = 1; i < n; ++i) {
        const int x = stats.at<int>(i, cv::CC_STAT_LEFT), y = stats.at<int>(i, cv::CC_STAT_TOP);
        const int bw = stats.at<int>(i, cv::CC_STAT_WIDTH), bh = stats.at<int>(i, cv::CC_STAT_HEIGHT);
        if (stats.at<int>(i, cv::CC_STAT_AREA) < 30)
            continue;
        if (cv::mean(proba(cv::Rect(x, y, bw, bh)), lab(cv::Rect(x, y, bw, bh)) == i)[0] < 0.6)
            continue;
        if (std::getenv("PIXANE_DIAG_TACHES"))
            std::fprintf(stderr, "tache %d %d %d x %d aire %d proba %.2f\n", x, y, bw, bh, stats.at<int>(i, cv::CC_STAT_AREA),
                         cv::mean(proba(cv::Rect(x, y, bw, bh)), lab(cv::Rect(x, y, bw, bh)) == i)[0]);
        // grande tache plus haute que large : une silhouette (personne, piano à contre-jour), pas une ligne de texte
        // (le repérage trouve les lignes, toujours plus larges que hautes) ; gardée si l'utilisateur l'a peinte
        if (bh > 1.3 * bw && bh > proba.rows * 0.10
            && (peint.empty() || cv::countNonZero(peint(cv::Rect(x, y, bw, bh))) == 0))
            continue;
        // le repérage ne garde que le cœur des lettres : élargi comme PP-OCR (« unclip », rapport 1,6)
        const int d = int(std::ceil(bw * bh * 1.6 / (2.0 * (bw + bh))));
        const cv::Rect r = cv::Rect(x - d, y - d, bw + 2 * d, bh + 2 * d) & cv::Rect(0, 0, proba.cols, proba.rows);
        res(r) = 255;
    }
    res &= dansZones;
    if (bloc) { // tout le bloc autour du texte de chaque zone (logo avec un dessin)
        for (const cv::Rect &z : zones) {
            cv::Mat part = res(z);
            if (cv::countNonZero(part) > 0)
                part(cv::boundingRect(part)) = 255;
        }
        // zone peinte : chaque tache peinte où il y a du texte est prise en entier
        if (!peint.empty()) {
            cv::Mat lab;
            const int n = cv::connectedComponents(peint, lab, 8, CV_32S);
            for (int i = 1; i < n; ++i) {
                const cv::Mat tache = lab == i;
                if (cv::countNonZero(res & tache) > 0)
                    res.setTo(255, tache);
            }
        }
    }
    return res;
}

// Lettres décorées (grande boucle d'un S, fioritures) mal vues par le repérage : autour du texte repéré, les points de la
// couleur du texte sont ajoutés. Couleur du texte : celle des lettres repérées qui est rare juste autour (le fond, lui,
// se retrouve autour).
cv::Mat grandirParCouleur(const cv::Mat &entier, const cv::Mat &probaE, const cv::Mat &bgrE, const cv::Mat &dansZonesE)
{
    // seulement autour du texte : beaucoup plus rapide
    const cv::Rect b = cv::boundingRect(entier);
    if (b.area() == 0)
        return entier;
    const int bord = std::max(4, entier.cols / 25) + 8;
    const cv::Rect ici = cv::Rect(b.x - bord, b.y - bord, b.width + 2 * bord, b.height + 2 * bord)
                         & cv::Rect(0, 0, entier.cols, entier.rows);
    cv::Mat resultat = entier.clone();
    const cv::Mat m = entier(ici), proba = probaE(ici), bgr = bgrE(ici), dansZones = dansZonesE(ici);
    const cv::Mat coeur = (proba > 0.6f) & m;
    if (cv::countNonZero(coeur) < 200)
        return entier;
    cv::Mat lab;
    bgr.convertTo(lab, CV_32F, 1.0 / 255);
    cv::cvtColor(lab, lab, cv::COLOR_BGR2Lab);
    // deux couleurs dans les lettres repérées : le texte et le fond entre les lettres
    std::vector<cv::Vec3f> pts;
    for (int y = 0; y < coeur.rows; y += 2)
        for (int x = 0; x < coeur.cols; x += 2)
            if (coeur.at<uint8_t>(y, x))
                pts.push_back(lab.at<cv::Vec3f>(y, x));
    if (pts.size() < 50)
        return entier;
    cv::Mat donnees(int(pts.size()), 3, CV_32F, pts.data()), etiq, centres;
    cv::kmeans(donnees, 2, etiq, cv::TermCriteria(cv::TermCriteria::EPS + cv::TermCriteria::COUNT, 10, 0.5), 2,
               cv::KMEANS_PP_CENTERS, centres);
    // autour (anneau hors du texte) : la couleur la moins présente est celle du texte
    cv::Mat large, anneau;
    const int r = std::max(3, entier.cols / 120);
    large = elargir(m, r);
    anneau = large & ~m & dansZones;
    auto proche = [&](int k, float seuil) {
        const cv::Vec3f c(centres.at<float>(k, 0), centres.at<float>(k, 1), centres.at<float>(k, 2));
        cv::Mat d(lab.size(), CV_8U);
        for (int y = 0; y < lab.rows; ++y) {
            const cv::Vec3f *p = lab.ptr<cv::Vec3f>(y);
            uint8_t *q = d.ptr<uint8_t>(y);
            for (int x = 0; x < lab.cols; ++x)
                {
                const cv::Vec3f e = p[x] - c;
                q[x] = e[0] * e[0] + e[1] * e[1] + e[2] * e[2] < seuil * seuil ? 255 : 0;
            }
        }
        return d;
    };
    const float SEUIL = 12.f; // écart de couleur (Lab)
    const cv::Mat p0 = proche(0, SEUIL), p1 = proche(1, SEUIL);
    const double n = std::max(1, cv::countNonZero(anneau));
    const double f0 = cv::countNonZero(p0 & anneau) / n, f1 = cv::countNonZero(p1 & anneau) / n;
    const int k = f0 < f1 ? 0 : 1;
    if (std::min(f0, f1) > 0.25) // couleur du texte partout autour : rien à ajouter sans risque
        return entier;
    // points de cette couleur près du texte (4 % de la largeur) et reliés à lui (une tache qui touche les lettres)
    cv::Mat pres;
    const int rp = std::max(4, entier.cols / 25);
    pres = elargir(m, rp);
    cv::Mat brut = (k == 0 ? p0 : p1) & pres & dansZones;
    cv::morphologyEx(brut, brut, cv::MORPH_OPEN, cv::Mat::ones(2, 2, CV_8U)); // points isolés (bruit) écartés
    cv::Mat lab2, ajout = cv::Mat::zeros(m.size(), CV_8U);
    const int nb = cv::connectedComponents(brut, lab2, 8, CV_32S);
    std::vector<uint8_t> touche(size_t(nb), 0);
    for (int y = 0; y < m.rows; ++y) {
        const int *e = lab2.ptr<int>(y);
        const uint8_t *q = large.ptr<uint8_t>(y);
        for (int x = 0; x < m.cols; ++x)
            if (e[x] > 0 && q[x])
                touche[size_t(e[x])] = 1;
    }
    for (int y = 0; y < m.rows; ++y) {
        const int *e = lab2.ptr<int>(y);
        uint8_t *q = ajout.ptr<uint8_t>(y);
        for (int x = 0; x < m.cols; ++x)
            if (e[x] > 0 && touche[size_t(e[x])])
                q[x] = 255;
    }
    cv::dilate(ajout, ajout, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
    resultat(ici) |= ajout;
    return resultat;
}

std::vector<cv::Rect> zonesEnPixels(const std::vector<cv::Rect2d> &zones, int l, int h)
{
    std::vector<cv::Rect> res;
    for (const cv::Rect2d &z : zones) {
        cv::Rect r(int(std::floor(z.x * l)), int(std::floor(z.y * h)), int(std::ceil(z.width * l)), int(std::ceil(z.height * h)));
        r &= cv::Rect(0, 0, l, h);
        if (r.area() > 0)
            res.push_back(r);
    }
    return res;
}

// « x0,y0,x1,y1;… » -> rectangles (fractions de l'image)
std::vector<cv::Rect2d> lireZones(const std::string &texte)
{
    std::vector<cv::Rect2d> res;
    size_t debut = 0;
    while (debut < texte.size()) {
        size_t fin = texte.find(';', debut);
        if (fin == std::string::npos)
            fin = texte.size();
        double v[4];
        if (std::sscanf(texte.substr(debut, fin - debut).c_str(), "%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3]) == 4) {
            const double x0 = std::clamp(std::min(v[0], v[2]), 0.0, 1.0), x1 = std::clamp(std::max(v[0], v[2]), 0.0, 1.0);
            const double y0 = std::clamp(std::min(v[1], v[3]), 0.0, 1.0), y1 = std::clamp(std::max(v[1], v[3]), 0.0, 1.0);
            if (x1 > x0 && y1 > y0)
                res.emplace_back(x0, y0, x1 - x0, y1 - y0);
        }
        debut = fin + 1;
    }
    return res;
}

// ---------- suivi d'un élément ---------------------------------------------------------------------------------------

struct MasquesSuivi {
    Masques m;
    int premiere = 0;
    double ips = 25;

    bool couvre(int a, int b) const { return m.nombre() > 0 && premiere <= a && premiere + m.nombre() - 1 >= b; }
    cv::Mat lire(int numero, cv::Size t) const
    {
        cv::Mat x = cv::Mat::zeros(m.h, m.l, CV_8U);
        const int i = numero - premiere;
        if (!m.vide(i))
            x = m.lire(i);
        if (x.size() != t) {
            cv::resize(x, x, t, 0, 0, cv::INTER_LINEAR);
            x = x > 127;
        }
        return x;
    }
    bool ouvrir(const std::filesystem::path &chemin)
    {
        std::ifstream f(chemin, std::ios::binary);
        char marque[8];
        uint32_t l = 0, h = 0, n = 0;
        int32_t p = 0;
        auto lit = [&f](auto &v) { return bool(f.read(reinterpret_cast<char *>(&v), sizeof v)); };
        if (!f.read(marque, 8) || std::memcmp(marque, "PXMASQ01", 8) != 0 || !lit(l) || !lit(h) || !lit(ips) || !lit(p)
            || !lit(n) || l == 0 || h == 0 || l > 8192 || h > 8192 || n > 10000000)
            return false;
        m.l = int(l);
        m.h = int(h);
        premiere = p;
        for (uint32_t i = 0; i < n; ++i) {
            uint32_t taille = 0;
            if (!lit(taille) || taille > 100000000)
                return false;
            m.z.emplace_back(taille);
            if (taille && !f.read(reinterpret_cast<char *>(m.z.back().data()), taille))
                return false;
        }
        return true;
    }
    bool ecrire(const std::filesystem::path &chemin) const
    {
        const std::filesystem::path partiel = chemin.wstring() + L".part";
        std::ofstream f(partiel, std::ios::binary | std::ios::trunc);
        auto met = [&f](auto v) { f.write(reinterpret_cast<const char *>(&v), sizeof v); };
        f.write("PXMASQ01", 8);
        met(uint32_t(m.l));
        met(uint32_t(m.h));
        met(ips);
        met(int32_t(premiere));
        met(uint32_t(m.nombre()));
        for (const auto &z : m.z) {
            met(uint32_t(z.size()));
            f.write(reinterpret_cast<const char *>(z.data()), std::streamsize(z.size()));
        }
        f.close();
        std::error_code ec;
        std::filesystem::remove(chemin, ec);
        std::filesystem::rename(partiel, chemin, ec);
        return !f.fail() && !ec;
    }
};

cv::Size tailleReperage(int L, int H)
{
    const double k = std::min(1.0, double(LARGEUR_REPERAGE) / L);
    return {std::max(32, int(std::lround(L * k))), std::max(32, int(std::lround(H * k)))};
}

// ---------- fichier .texte ------------------------------------------------------------------------------------------

struct EcrivainTexte {
    std::ofstream f;
    int premiere = 0;
    std::vector<std::pair<uint64_t, uint32_t>> table;
    std::vector<uint8_t> tampon;

    bool ouvrir(const std::filesystem::path &chemin, uint32_t l, uint32_t h, double ips, int premiere_, int nombre)
    {
        f.open(chemin, std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        premiere = premiere_;
        table.assign(size_t(std::max(0, nombre)), {0, 0});
        f.write("PXTEXT01", 8);
        f.write(reinterpret_cast<const char *>(&l), 4);
        f.write(reinterpret_cast<const char *>(&h), 4);
        f.write(reinterpret_cast<const char *>(&ips), 8);
        return bool(f);
    }
    // rgba : pixels du rectangle (x, y en pixels du fichier)
    bool ajouter(int numero, const cv::Rect &r, const cv::Mat &rgba)
    {
        const int i = numero - premiere;
        if (i < 0 || i >= int(table.size()))
            return true;
        uLongf taille = compressBound(uLong(rgba.total() * 4));
        tampon.resize(taille);
        cv::Mat continu = rgba.isContinuous() ? rgba : rgba.clone();
        if (compress2(tampon.data(), &taille, continu.data, uLong(continu.total() * 4), 3) != Z_OK)
            return false;
        const uint64_t debut = uint64_t(f.tellp());
        const int32_t rect[4] = {r.x, r.y, r.width, r.height};
        f.write(reinterpret_cast<const char *>(rect), 16);
        f.write(reinterpret_cast<const char *>(tampon.data()), std::streamsize(taille));
        table[i] = {debut, uint32_t(16 + taille)};
        return bool(f);
    }
    bool finir()
    {
        const uint64_t pos = uint64_t(f.tellp());
        for (const auto &[debut, taille] : table) {
            f.write(reinterpret_cast<const char *>(&debut), 8);
            f.write(reinterpret_cast<const char *>(&taille), 4);
        }
        const int32_t p = premiere;
        const uint32_t n = uint32_t(table.size());
        f.write(reinterpret_cast<const char *>(&pos), 8);
        f.write(reinterpret_cast<const char *>(&p), 4);
        f.write(reinterpret_cast<const char *>(&n), 4);
        f.write("PXTEXT01", 8);
        f.close();
        return !f.fail();
    }
};

std::unique_ptr<Reperage> chargerReperage(Ort::Env &env, const std::filesystem::path &modele, bool &carte)
{
    auto r = std::make_unique<Reperage>();
    r->s = session(env, modele, carte);
    Ort::AllocatorWithDefaultOptions a;
    r->entree = r->s->GetInputNameAllocated(0, a).get();
    r->sortie = r->s->GetOutputNameAllocated(0, a).get();
    return r;
}

// Zone peinte, lue par la mémoire (chemins avec des accents) ; vide si impossible.
cv::Mat lirePinceau(const std::filesystem::path &chemin)
{
    std::ifstream fp(chemin, std::ios::binary);
    const std::vector<uint8_t> octets((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    return octets.empty() ? cv::Mat() : cv::imdecode(octets, cv::IMREAD_GRAYSCALE);
}

// Contour regardé de près : le suivi voit toute l'image réduite (un point = plusieurs pixels) et laisse échapper des bords
// (main, chapeau, semelle). L'élément est découpé une 2e fois dans un carré autour de lui, montré par son cadre et par
// des points bien à l'intérieur ; ce qui est trouvé tout près de lui est ajouté (rien n'est enlevé).
cv::Mat contourDePres(Suiveur &s, const cv::Mat &image, const cv::Mat &masque)
{
    cv::Mat res = masque.clone(), large, lab, stats, centres;
    const double f = double(image.cols) / masque.cols;
    const int d = std::max(3, masque.cols / 40) | 1;
    cv::dilate(masque, large, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(d, d)));
    const int n = cv::connectedComponentsWithStats(large, lab, stats, centres, 8, CV_32S);
    std::vector<std::pair<int, int>> taches; // surface, numéro
    for (int i = 1; i < n; ++i)
        taches.emplace_back(-stats.at<int>(i, cv::CC_STAT_AREA), i);
    std::sort(taches.begin(), taches.end());
    if (taches.size() > 3)
        taches.resize(3);
    for (const auto &[surface, i] : taches) {
        cv::Mat tache = (lab == i) & (masque > 0);
        const cv::Rect r = cv::boundingRect(tache);
        if (r.width < 6 || r.height < 6)
            continue;
        // carré : l'élément et un quart de marge, au moins 256 pixels
        const int cote = std::min({int(std::max(256.0, 1.4 * f * std::max(r.width, r.height))), image.cols, image.rows * 2});
        cv::Rect c(int((r.x + r.width / 2.0) * f) - cote / 2, int((r.y + r.height / 2.0) * f) - cote / 2, cote, cote);
        c.x = std::clamp(c.x, 0, std::max(0, image.cols - cote));
        c.y = std::clamp(c.y, 0, std::max(0, image.rows - cote));
        c &= cv::Rect(0, 0, image.cols, image.rows);
        if (c.area() == 0)
            continue;
        std::vector<cv::Point2f> points;
        std::vector<int32_t> marques;
        auto place = [&](double x, double y) { // repérage -> fraction du carré
            return cv::Point2f(float(std::clamp((x * f - c.x) / c.width, 0.0, 1.0)), float(std::clamp((y * f - c.y) / c.height, 0.0, 1.0)));
        };
        const double marge = 0.015 * std::max(r.width, r.height);
        points = {place(r.x - marge, r.y - marge), place(r.x + r.width + marge, r.y + r.height + marge)};
        marques = {2, 3};
        cv::Mat reste = tache.clone(), loin;
        for (int k = 0; k < 5; ++k) { // des points bien à l'intérieur, éloignés les uns des autres
            cv::copyMakeBorder(reste, loin, 1, 1, 1, 1, cv::BORDER_CONSTANT, cv::Scalar(0));
            cv::distanceTransform(loin, loin, cv::DIST_L2, 3);
            double mieux = 0;
            cv::Point ou;
            cv::minMaxLoc(loin, nullptr, &mieux, nullptr, &ou);
            if (mieux < 3)
                break;
            points.push_back(place(ou.x - 0.5, ou.y - 0.5));
            marques.push_back(1);
            cv::circle(reste, ou - cv::Point(1, 1), int(1.5 * mieux), cv::Scalar(0), -1);
        }
        cv::Mat petite;
        cv::resize(image(c), petite, cv::Size(Suiveur::COTE, Suiveur::COTE), 0, 0, c.width > Suiveur::COTE ? cv::INTER_AREA : cv::INTER_CUBIC);
        auto vue = s.voir(petite);
        const cv::Mat trouve = s.decouper(vue, points, marques);
        // à la taille de repérage
        cv::Mat plein = cv::Mat::zeros(masque.size(), CV_8U), z;
        const cv::Rect cr = cv::Rect(int(std::lround(c.x / f)), int(std::lround(c.y / f)), int(std::lround(c.width / f)),
                                     int(std::lround(c.height / f))) & cv::Rect(0, 0, masque.cols, masque.rows);
        cv::resize(trouve, z, cr.size(), 0, 0, cv::INTER_AREA);
        z = z > 90;
        z.copyTo(plein(cr));
        // jugé bon seulement s'il ressemble à ce qui est suivi
        const double commun = cv::countNonZero(plein & tache), total = cv::countNonZero(tache), nouveau = cv::countNonZero(plein);
        if (std::getenv("PIXANE_DIAG"))
            std::fprintf(stderr, "pres %.3f %.3f\n", commun / std::max(1.0, total), commun / std::max(1.0, nouveau));
        if (commun < 0.5 * total || commun < 0.6 * nouveau)
            continue;
        cv::Mat autour;
        const int k = std::max(5, int(0.06 * std::max(r.width, r.height))) | 1;
        cv::dilate(tache, autour, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(2 * k + 1, 2 * k + 1)));
        res |= plein & autour;
    }
    // petits creux et fentes entre deux parties de l'élément
    cv::morphologyEx(res, res, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(7, 7)));
    return res;
}

// Suit les éléments montrés à l'image « reference » par les zones (un cadre = un élément) et les taches peintes (des
// points dedans), de l'image a à l'image b. progres : 0 à 1.
MasquesSuivi calculerSuivi(Ort::Env &env, const std::filesystem::path &modeles, Lecteur &v, int a, int b, int reference,
                           const std::vector<cv::Rect2d> &zones, const cv::Mat &pinceau, bool &carte,
                           const std::function<void(double)> &progres)
{
    reference = std::clamp(reference, a, b);
    Suiveur s;
    s.vision = session(env, modeles / L"suivi-vision.onnx", carte);
    s.decodeur = session(env, modeles / L"suivi-decodeur.onnx", carte);
    s.attention = session(env, modeles / L"suivi-attention.onnx", carte);
    s.memoire = session(env, modeles / L"suivi-memoire.onnx", carte);
    std::printf(carte ? "materiel carte\n" : "materiel processeur\n");

    std::vector<Suiveur::Element> elements;
    for (const cv::Rect2d &z : zones) {
        Suiveur::Element e;
        e.points = {cv::Point2f(float(z.x), float(z.y)), cv::Point2f(float(z.x + z.width), float(z.y + z.height))};
        e.marques = {2, 3};
        elements.push_back(std::move(e));
    }
    if (!pinceau.empty()) { // chaque tache : les points les plus éloignés de son bord (et entre eux)
        cv::Mat lab, stats, centres;
        const cv::Mat p = pinceau > 127;
        const int n = cv::connectedComponentsWithStats(p, lab, stats, centres, 8, CV_32S);
        for (int i = 1; i < n && elements.size() < 8; ++i) {
            if (stats.at<int>(i, cv::CC_STAT_AREA) < 20)
                continue;
            cv::Mat tache = lab == i, loin;
            Suiveur::Element e;
            for (int k = 0; k < 4; ++k) {
                cv::copyMakeBorder(tache, loin, 1, 1, 1, 1, cv::BORDER_CONSTANT, cv::Scalar(0));
                cv::distanceTransform(loin, loin, cv::DIST_L2, 3);
                double mieux = 0;
                cv::Point ou;
                cv::minMaxLoc(loin, nullptr, &mieux, nullptr, &ou);
                if (mieux < 2 && k > 0)
                    break;
                e.points.emplace_back(float(ou.x - 0.5) / p.cols, float(ou.y - 0.5) / p.rows);
                e.marques.push_back(1);
                cv::circle(tache, ou - cv::Point(1, 1), std::max(2, int(mieux)), cv::Scalar(0), -1);
            }
            elements.push_back(std::move(e));
        }
    }

    MasquesSuivi res;
    const cv::Size t = tailleReperage(v.L, v.H);
    res.m.l = t.width;
    res.m.h = t.height;
    res.premiere = a;
    res.ips = v.ips;
    res.m.z.resize(size_t(b - a + 1));
    auto poser = [&](int numero, const cv::Mat &m1024) {
        cv::Mat m;
        cv::resize(m1024, m, t, 0, 0, cv::INTER_AREA);
        m = m > 100;
        Masques un;
        un.ajouter(m);
        res.m.z[size_t(numero - a)] = std::move(un.z.front());
    };
    int faites = 0;
    auto une = [&](int numero, const cv::Mat &petite, int sens) {
        auto vue = s.voir(petite);
        cv::Mat somme = cv::Mat::zeros(Suiveur::COTE, Suiveur::COTE, CV_8U);
        for (auto &e : elements)
            somme |= numero == reference ? s.commencer(e, numero, vue) : s.suivre(e, numero, vue, sens);
        poser(numero, somme);
        progres(0.55 * double(++faites) / (b - a + 1));
    };
    // avant l'image montrée : gardées (JPEG), suivies ensuite à reculons
    std::map<int, std::vector<uint8_t>> gardees;
    cv::Mat image, petite;
    int numero = -1, dernier = a - 1;
    bool montre = false;
    v.aller(double(a) / v.ips - 1.0);
    while (v.suivante(image, numero)) {
        if (numero < a)
            continue;
        if (numero > b)
            break;
        cv::resize(image, petite, cv::Size(Suiveur::COTE, Suiveur::COTE), 0, 0, cv::INTER_AREA);
        if (numero < reference) {
            cv::imencode(".jpg", petite, gardees[numero], {cv::IMWRITE_JPEG_QUALITY, 95});
        } else {
            if (!montre)
                reference = numero;
            montre = true;
            une(numero, petite, 1);
        }
        dernier = numero;
    }
    if (!montre && !gardees.empty()) { // l'image montrée n'existe pas : la dernière lue
        reference = gardees.rbegin()->first;
        auto vue = s.voir(cv::imdecode(gardees.rbegin()->second, cv::IMREAD_COLOR));
        cv::Mat somme = cv::Mat::zeros(Suiveur::COTE, Suiveur::COTE, CV_8U);
        for (auto &e : elements)
            somme |= s.commencer(e, reference, vue);
        poser(reference, somme);
        gardees.erase(reference);
    }
    for (auto &e : elements)
        e.recents.clear();
    for (auto it = gardees.rbegin(); it != gardees.rend(); ++it)
        une(it->first, cv::imdecode(it->second, cv::IMREAD_COLOR), -1);
    // images manquantes dans le fichier : le masque d'avant
    for (int i = a + 1; i <= std::min(b, dernier); ++i)
        if (res.m.vide(i - a) && !gardees.count(i) && i < reference)
            res.m.z[size_t(i - a)] = res.m.z[size_t(i - a - 1)];
    // 2e passage : les contours, de près
    v.aller(double(a) / v.ips - 1.0);
    numero = -1;
    while (v.suivante(image, numero)) {
        if (numero < a)
            continue;
        if (numero > b)
            break;
        if (!res.m.vide(numero - a)) {
            Masques un;
            un.ajouter(contourDePres(s, image, res.m.lire(numero - a)));
            res.m.z[size_t(numero - a)] = std::move(un.z.front());
        }
        progres(0.55 + 0.45 * double(numero - a + 1) / (b - a + 1));
    }
    return res;
}

// Parties trop fines pour être suivies (cordes, fils) : la silhouette tendue autour de chaque tache, comme un élastique.
cv::Mat silhouette(const cv::Mat &m)
{
    cv::Mat res = m.clone(), large, lab;
    const int d = std::max(3, m.cols / 60) | 1;
    cv::dilate(m, large, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(d, d)));
    const int n = cv::connectedComponents(large, lab, 8, CV_32S);
    for (int i = 1; i < n; ++i) {
        std::vector<cv::Point> points, tour;
        cv::findNonZero((lab == i) & (m > 0), points);
        if (points.size() < 20)
            continue;
        cv::convexHull(points, tour);
        cv::fillConvexPoly(res, tour, cv::Scalar(255));
    }
    cv::dilate(res, res, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
    return res;
}

// Masques d'un fichier : relus s'ils sont là, sinon calculés et écrits. « …-fines.masques » : ceux de « ….masques » avec
// les parties fines. Faux : écriture impossible.
bool masquesDuFichier(MasquesSuivi &r, const std::filesystem::path &fichier, int a, int b, const std::function<MasquesSuivi()> &calcul)
{
    if (MasquesSuivi x; x.ouvrir(fichier) && x.couvre(a, b)) {
        r = std::move(x);
        return true;
    }
    const std::wstring fin = L"-fines.masques", nom = fichier.wstring();
    if (nom.size() <= fin.size() || nom.compare(nom.size() - fin.size(), fin.size(), fin) != 0) {
        r = calcul();
        return r.ecrire(fichier);
    }
    if (!masquesDuFichier(r, nom.substr(0, nom.size() - fin.size()) + L".masques", a, b, calcul))
        return false;
    for (int i = 0; i < r.m.nombre(); ++i)
        if (!r.m.vide(i)) {
            Masques un;
            un.ajouter(silhouette(r.m.lire(i)));
            r.m.z[size_t(i)] = std::move(un.z.front());
        }
    return r.ecrire(fichier);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------

static std::vector<cv::Rect> blocsTexte(Reperage &rep, const cv::Mat &image, cv::Size t);

int reperer(int argc, wchar_t **argv)
{
    if (argc < 6) {
        std::fprintf(stderr, "Usage : pixane-ia reperer <video> <seconde> <det.onnx> <image.jpg>\n");
        return 1;
    }
    Lecteur v;
    if (!v.ouvrir(argv[2])) {
        std::printf("erreur video\n");
        return 2;
    }
    for (int i = 6; i < argc; ++i)
        if (!v.ajouterCouche(argv[i])) {
            std::printf("erreur couche\n");
            return 2;
        }
    const double seconde = std::max(0.0, _wtof(argv[3]));
    const int cible = int(std::lround(seconde * v.ips));
    v.aller(seconde - 1);
    cv::Mat image, im;
    int n = -1;
    while (v.suivante(im, n)) {
        image = im;
        if (n >= cible)
            break;
    }
    if (image.empty()) {
        std::printf("erreur video\n");
        return 2;
    }
    {
        // par la mémoire : imwrite ne sait pas écrire dans un chemin avec des accents
        std::vector<uint8_t> octets;
        cv::imencode(".jpg", image, octets, {cv::IMWRITE_JPEG_QUALITY, 92});
        std::ofstream f(std::filesystem::path(argv[5]), std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char *>(octets.data()), std::streamsize(octets.size()));
        if (!f) {
            std::printf("erreur ecriture\n");
            return 4;
        }
    }
    if (std::wstring(argv[4]) == L"-") { // l'image seulement
        std::printf("fini\n");
        return 0;
    }
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    bool carte = false;
    std::unique_ptr<Reperage> rep;
    try {
        rep = chargerReperage(env, argv[4], carte);
    } catch (const Ort::Exception &e) {
        std::printf("erreur modele %s\n", e.what());
        return 3;
    }
    const cv::Size t = tailleReperage(v.L, v.H);
    for (const cv::Rect &r : blocsTexte(*rep, image, t))
        std::printf("zone %.5f %.5f %.5f %.5f\n", double(r.x) / t.width, double(r.y) / t.height,
                    double(r.x + r.width) / t.width, double(r.y + r.height) / t.height);
    std::printf("fini\n");
    return 0;
}

// Blocs de texte d'une image, en pixels de la taille de repérage.
static std::vector<cv::Rect> blocsTexte(Reperage &rep, const cv::Mat &image, cv::Size t)
{
    std::vector<cv::Rect> blocs;
    cv::Mat petite;
    cv::resize(image, petite, t, 0, 0, cv::INTER_AREA);
    cv::Mat m = masqueTexte(rep.probabilite(petite), {cv::Rect(0, 0, t.width, t.height)}, false);
    // lettres voisines réunies en lignes, lignes proches réunies en blocs
    const int ex = std::max(3, t.width / 60), ey = std::max(3, t.height / 40);
    cv::dilate(m, m, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(ex, ey)));
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(m, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
    for (const auto &c : contours) {
        cv::Rect r = cv::boundingRect(c);
        r.x += ex / 2;
        r.y += ey / 2;
        r.width -= ex;
        r.height -= ey;
        r &= cv::Rect(0, 0, t.width, t.height);
        if (r.area() <= 0)
            continue;
        // un peu de marge autour du texte
        const int mx = std::max(4, r.height / 4);
        blocs.push_back(cv::Rect(r.x - mx, r.y - mx, r.width + 2 * mx, r.height + 2 * mx) & cv::Rect(0, 0, t.width, t.height));
    }
    return blocs;
}

// pixane-ia balayer <vidéo> <t0> <t1> <pas> <det.onnx> <dossier> [<couches déjà enlevées>…] : textes de toute une partie
// du fichier, une image tous les « pas » secondes. Un texte vu plusieurs fois de suite au même endroit ne fait qu'une
// ligne : « texte <début> <fin> <x0> <y0> <x1> <y1> <vignette.jpg> ». Vu une seule fois : reflet ou décor, laissé.
int balayerTextes(int argc, wchar_t **argv)
{
    if (argc < 8) {
        std::fprintf(stderr, "Usage : pixane-ia balayer <video> <t0> <t1> <pas> <det.onnx> <dossier>\n");
        return 1;
    }
    Lecteur v;
    if (!v.ouvrir(argv[2])) {
        std::printf("erreur video\n");
        return 2;
    }
    for (int i = 8; i < argc; ++i)
        if (!v.ajouterCouche(argv[i])) {
            std::printf("erreur couche\n");
            return 2;
        }
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    bool carte = false;
    std::unique_ptr<Reperage> rep;
    try {
        rep = chargerReperage(env, argv[6], carte);
    } catch (const Ort::Exception &e) {
        std::printf("erreur modele %s\n", e.what());
        return 3;
    }
    struct Suite {
        cv::Rect zone, derniere;
        double debut, fin;
        int vus = 1, meilleure = 0;
        cv::Mat vignette;
    };
    const double t0 = std::max(0.0, _wtof(argv[3])), t1 = _wtof(argv[4]), pas = std::max(0.1, _wtof(argv[5]));
    const std::filesystem::path dossier = argv[7];
    const cv::Size t = tailleReperage(v.L, v.H);
    std::vector<Suite> suites;
    v.aller(t0);
    cv::Mat image;
    int n = -1, montre = -1;
    double prochain = t0;
    while (v.suivante(image, n)) {
        const double s = n / v.ips;
        if (s > t1 + 0.5 / v.ips)
            break;
        if (s + 0.5 / v.ips < prochain)
            continue;
        prochain = std::max(prochain + pas, s + 0.5 * pas);
        for (const cv::Rect &r : blocsTexte(*rep, image, t)) {
            Suite *suite = nullptr;
            for (auto &x : suites) // même endroit, vu il y a peu (une image manquée est pardonnée)
                if (s - x.fin <= 2.2 * pas && (x.derniere & r).area() > 0.5 * std::min(x.derniere.area(), r.area()))
                    suite = &x;
            if (!suite) {
                suites.push_back({r, r, s, s});
                suite = &suites.back();
            } else if (suite->fin < s) {
                ++suite->vus;
            }
            suite->fin = s;
            suite->derniere = r;
            suite->zone |= r;
            if (r.area() > suite->meilleure) { // vignette : là où il se voit le plus, avec un peu de décor
                suite->meilleure = r.area();
                const double fx = double(v.L) / t.width, fy = double(v.H) / t.height;
                const int m = r.height;
                const cv::Rect g = cv::Rect(int((r.x - m) * fx), int((r.y - m) * fy), int((r.width + 2 * m) * fx),
                                            int((r.height + 2 * m) * fy)) & cv::Rect(0, 0, image.cols, image.rows);
                const double k = std::min({1.0, 480.0 / std::max(1, g.width), 180.0 / std::max(1, g.height)});
                cv::resize(image(g), suite->vignette, cv::Size(std::max(1, int(g.width * k)), std::max(1, int(g.height * k))), 0, 0, cv::INTER_AREA);
            }
        }
        const int p = int(100 * std::clamp((s - t0) / std::max(0.001, t1 - t0), 0.0, 1.0));
        if (p != montre)
            std::printf("progression %d\n", montre = p);
    }
    // une ligne puis deux au même endroit : le même titre, qui s'est complété
    for (size_t i = 0; i < suites.size(); ++i)
        for (size_t j = i + 1; j < suites.size();) {
            Suite &a = suites[i], &b = suites[j];
            const bool ensemble = b.debut <= a.fin + 1e-3 && a.debut <= b.fin + 1e-3;
            if (!ensemble || (a.zone & b.zone).area() < 0.5 * std::min(a.zone.area(), b.zone.area())) {
                ++j;
                continue;
            }
            a.debut = std::min(a.debut, b.debut);
            a.fin = std::max(a.fin, b.fin);
            a.vus += b.vus;
            a.zone |= b.zone;
            if (b.meilleure > a.meilleure) {
                a.meilleure = b.meilleure;
                a.vignette = b.vignette;
            }
            suites.erase(suites.begin() + j);
            j = i + 1; // agrandie : à comparer de nouveau
        }
    int k = 0;
    for (const auto &x : suites) {
        if (x.vus < 2)
            continue;
        std::vector<uint8_t> octets;
        cv::imencode(".jpg", x.vignette, octets, {cv::IMWRITE_JPEG_QUALITY, 88});
        const std::filesystem::path f = dossier / ("texte-" + std::to_string(++k) + ".jpg");
        std::ofstream o(f, std::ios::binary | std::ios::trunc);
        o.write(reinterpret_cast<const char *>(octets.data()), std::streamsize(octets.size()));
        const double marge = pas + 2 / v.ips; // l'écart entre deux images regardées peut dépasser le pas d'une image
        // un pas de plus de chaque côté : apparition et disparition comprises
        std::printf("texte %.3f %.3f %.5f %.5f %.5f %.5f %s\n", std::max(t0, x.debut - marge), std::min(t1, x.fin + marge),
                    double(x.zone.x) / t.width, double(x.zone.y) / t.height, double(x.zone.x + x.zone.width) / t.width,
                    double(x.zone.y + x.zone.height) / t.height, utf8(f.wstring()).c_str());
    }
    std::printf("fini\n");
    return 0;
}

// Mouvement de caméra plausible d'une image à la suivante : surtout un glissement, un léger zoom ou une petite
// rotation ; sinon (peu de détails, nuages, reflets) il est jeté et traité comme une coupure.
static int g_diag[4] = {0, 0, 0, 0}; // essais : mouvements jetés, gardés, décors refusés, acceptés
static bool vraisemblable(const cv::Matx33d &h, cv::Size taille)
{
    if (std::getenv("PIXANE_DIAG")) {
        const cv::Matx33d n = h * (1.0 / h(2, 2));
        cv::Mat w;
        cv::SVD::compute(cv::Mat(cv::Matx22d(n(0, 0), n(0, 1), n(1, 0), n(1, 1))), w);
        std::fprintf(stderr, "mv p=%.4f %.4f s=%.3f %.3f t=%.1f %.1f\n", n(2, 0) * std::max(taille.width, taille.height),
                     n(2, 1) * std::max(taille.width, taille.height), w.at<double>(0), w.at<double>(1), n(0, 2), n(1, 2));
    }
    if (std::abs(h(2, 2)) < 1e-9)
        return false;
    const cv::Matx33d n = h * (1.0 / h(2, 2));
    const double cote = std::max(taille.width, taille.height);
    if (std::abs(n(2, 0)) * cote > 0.05 || std::abs(n(2, 1)) * cote > 0.05)
        return false;
    cv::Matx22d a(n(0, 0), n(0, 1), n(1, 0), n(1, 1));
    cv::Mat w;
    cv::SVD::compute(cv::Mat(a), w);
    const double s0 = w.at<double>(0), s1 = w.at<double>(1);
    if (s1 < 0.85 || s0 > 1.18 || s0 / s1 > 1.08)
        return false;
    return std::abs(n(0, 2)) < 0.25 * taille.width && std::abs(n(1, 2)) < 0.25 * taille.height;
}

// Masque d'un bloc d'images découpé en petites parties : chaque tache à part (taches proches réunies), une tache longue
// en morceaux environ deux fois plus longs que larges. Rectangles en pixels de la taille de repérage (f : pixels du
// fichier par pixel de repérage).
static std::vector<cv::Rect> petitesParties(const cv::Mat &masque, double f)
{
    std::vector<cv::Rect> res;
    cv::Mat large;
    const int d = std::max(3, masque.cols / 40) | 1;
    cv::dilate(masque, large, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(d, d)));
    cv::Mat lab, stats, centres;
    const int n = cv::connectedComponentsWithStats(large, lab, stats, centres, 8, CV_32S);
    std::vector<cv::Rect> taches;
    for (int i = 1; i < n; ++i) {
        const cv::Rect r = cv::boundingRect((lab == i) & (masque > 0));
        if (r.area() > 0)
            taches.push_back(r);
    }
    // rectangles qui se touchent : réunis
    for (bool change = true; change;) {
        change = false;
        for (size_t a = 0; a < taches.size() && !change; ++a)
            for (size_t b = a + 1; b < taches.size() && !change; ++b)
                if ((taches[a] & taches[b]).area() > 0) {
                    taches[a] |= taches[b];
                    taches.erase(taches.begin() + std::ptrdiff_t(b));
                    change = true;
                }
    }
    for (const cv::Rect &r : taches) {
        const bool couche = r.width >= r.height;
        const int lon = couche ? r.width : r.height, lar = couche ? r.height : r.width;
        const int k = std::clamp(int(std::lround(lon / std::max(double(LONGUEUR) / f, MORCEAU * lar))), 1, 8);
        for (int i = 0; i < k; ++i) {
            const int p0 = lon * i / k, p1 = lon * (i + 1) / k;
            res.push_back(couche ? cv::Rect(r.x + p0, r.y, p1 - p0, r.height) : cv::Rect(r.x, r.y + p0, r.width, p1 - p0));
        }
    }
    return res;
}

#include "ia_detail.inc"
#include "ia_flot.inc"
#include "ia_masque_fin.inc"
#include "ia_video.inc"
#include "ia_grain.inc"
#include "ia_controle.inc"
#include "ia_plaque.inc"

int suivreElement(int argc, wchar_t **argv)
{
    if (argc < 9) {
        std::fprintf(stderr, "Usage : pixane-ia suivre <video> <dossier modeles> <sortie.masques> <t0> <t1> <seconde> "
                             "<zones>\n");
        return 1;
    }
    Lecteur v;
    if (!v.ouvrir(argv[2])) {
        std::printf("erreur video\n");
        return 2;
    }
    cv::Mat pinceau;
    for (int i = 9; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a.rfind(L"pinceau=", 0) == 0)
            pinceau = lirePinceau(a.substr(8));
        else if (!v.ajouterCouche(argv[i])) {
            std::printf("erreur couche\n");
            return 2;
        }
    }
    const int a = std::max(0, int(std::lround(_wtof(argv[5]) * v.ips)));
    const int b = std::max(a, int(std::lround(_wtof(argv[6]) * v.ips)));
    Ort::Env env(ORT_LOGGING_LEVEL_FATAL, "pixane");
    try {
        bool carte = false;
        MasquesSuivi m;
        if (!masquesDuFichier(m, argv[4], a, b, [&] {
                return calculerSuivi(env, argv[3], v, a, b, int(std::lround(_wtof(argv[7]) * v.ips)), lireZones(utf8(argv[8])),
                                     pinceau, carte, [](double x) {
                                         std::printf("progression %d\n", std::clamp(int(100 * x), 0, 99));
                                     });
            })) {
            std::printf("erreur ecriture\n");
            return 4;
        }
    } catch (const Ort::Exception &e) {
        std::printf("erreur modele %s\n", e.what());
        return 3;
    }
    std::printf("progression 100\nfini\n");
    return 0;
}

// Finition par l'IA vidéo après le premier passage (« video=… », ia_video.inc) : le premier passage compte pour 40 %.
static std::set<int> g_lettresExactes; // images refaites lettre par lettre (numéros dans le fichier)
static double g_partPremier = 1.0;
static int premierPassage(int argc, wchar_t **argv);

int enleverTexte(int argc, wchar_t **argv)
{
    finition::Reglage reglage;
    for (int i = 10; i < argc; ++i)
        if (std::wstring(argv[i]).rfind(L"video=", 0) == 0)
            reglage = finition::lire(utf8(std::wstring(argv[i]).substr(6)));
    if (!reglage.actif() && argc >= 10)
        reglage = finition::lire({}); // PIXANE_VIDEO (essais)
    g_partPremier = reglage.actif() ? 0.4 : 1.0;
    // contrôle des traces sur le résultat final (voir ia_controle.inc) ; une erreur ici ne fait pas échouer l'effacement
    auto lecteur = [&](Lecteur &v) {
        if (!v.ouvrir(argv[2]))
            return false;
        for (int i = 10; i < argc; ++i) {
            const std::wstring a = argv[i];
            if (a.find(L'=') == std::wstring::npos || a.find(L'=') > 12)
                if (!v.ajouterCouche(argv[i]))
                    return false;
        }
        return true;
    };
    auto controler = [&] {
        // grain vivant (voir ia_grain.inc), puis contrôle des traces sur le résultat final
        if (!std::getenv("PIXANE_SANS_GRAIN")) {
            Lecteur v;
            if (lecteur(v))
                grain::animer(v, argv[5]);
        }
        if (std::getenv("PIXANE_SANS_CONTROLE"))
            return;
        Lecteur v;
        if (lecteur(v))
            controle::controler(v, argv[5]);
    };
    // grand élément immobile sur un plan fixe : une seule image redessinée (voir ia_plaque.inc) ; sinon comme d'habitude
    int parPlaque = 1;
    try {
        parPlaque = plaque::essayer(argc, argv);
    } catch (const std::exception &e) {
        std::printf("plaque en erreur : %s\n", e.what());
    }
    if (parPlaque == 0) {
        if (Lecteur v; !std::getenv("PIXANE_SANS_CONTROLE") && lecteur(v))
            controle::controler(v, argv[5]);
        std::printf("progression 100\nfini\n");
        return 0;
    }
    const int r = premierPassage(argc, argv);
    if (r != 0)
        return r;
    if (!reglage.actif()) {
        controler();
        return r;
    }
    // premier passage fini : modèles ONNX libérés, la carte graphique est au moteur IA
    Lecteur v;
    if (!v.ouvrir(argv[2]))
        return 0;
    for (int i = 10; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a.find(L'=') == std::wstring::npos || a.find(L'=') > 12) // couches d'avant (chemins), pas les options
            if (!v.ajouterCouche(argv[i]))
                return 0;
    }
    int dernier = -1;
    finition::finir(v, argv[5], reglage, g_lettresExactes, [&](double x) {
        const int p = std::clamp(int(40 + 60 * x), 40, 99);
        if (p != dernier) {
            dernier = p;
            std::printf("progression %d\n", p);
            std::fflush(stdout);
        }
    });
    controler();
    std::printf("progression 100\nfini\n");
    return 0;
}

int controlerTexte(int argc, wchar_t **argv)
{
    if (argc < 4) {
        std::printf("erreur arguments\n");
        return 2;
    }
    Lecteur v;
    if (!v.ouvrir(argv[2])) {
        std::printf("erreur lecture\n");
        return 1;
    }
    for (int i = 4; i < argc; ++i)
        if (!v.ajouterCouche(argv[i])) {
            std::printf("erreur couche\n");
            return 1;
        }
    if (!controle::controler(v, argv[3])) {
        std::printf("erreur controle\n");
        return 1;
    }
    std::printf("fini\n");
    return 0;
}

int animerGrain(int argc, wchar_t **argv)
{
    if (argc < 4)
        return 2;
    Lecteur v;
    if (!v.ouvrir(argv[2]))
        return 1;
    for (int i = 4; i < argc; ++i)
        if (!v.ajouterCouche(argv[i]))
            return 1;
    std::printf(grain::animer(v, argv[3]) ? "fini\n" : "rien\n");
    return 0;
}

static int premierPassage(int argc, wchar_t **argv)
{
    if (argc < 10) {
        std::fprintf(stderr, "Usage : pixane-ia texte <video> <det.onnx> <lama.onnx> <sortie.texte> <t0> <t1> "
                             "<lettres|bloc|rectangle> <zones>\n");
        return 1;
    }
    const std::filesystem::path video = argv[2], modeleDet = argv[3], modeleLama = argv[4], sortie = argv[5];
    double t0 = _wtof(argv[6]), t1 = _wtof(argv[7]);
    const std::string mode = utf8(argv[8]);
    const auto zonesFrac = lireZones(utf8(argv[9]));
    const bool rectangle = mode == "rectangle", bloc = mode == "bloc";
    if (t1 < t0)
        std::swap(t0, t1);

    Lecteur v;
    if (!v.ouvrir(video)) {
        std::printf("erreur video\n");
        return 2;
    }
    std::filesystem::path cheminPeint;
    double debutChoisi = -1, finChoisie = -1;
    struct Autre { // partie suivante du même élément : à ne pas prendre comme décor
        double t0 = -1, t1 = -1;
        std::vector<cv::Rect2d> zones;
        std::filesystem::path pgm;
        cv::Mat masque; // taille de repérage
        std::shared_ptr<MasquesSuivi> suivi; // élément suivi
    };
    std::filesystem::path modelesSuivi, fichierSuivi;
    double secondeSuivi = 0;
    std::vector<Autre> autres;
    for (int i = 10; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a.rfind(L"pinceau=", 0) == 0) {
            cheminPeint = a.substr(8);
            continue;
        }
        if (a.rfind(L"interdit=", 0) == 0) {
            std::vector<std::wstring> m;
            std::wstringstream flot(a.substr(9));
            for (std::wstring x; std::getline(flot, x, L'|');)
                m.push_back(x);
            m.resize(4);
            autres.push_back({_wtof(m[0].c_str()), _wtof(m[1].c_str()), lireZones(utf8(m[2])), m[3], {}});
            continue;
        }
        if (a.rfind(L"suivre=", 0) == 0) {
            std::vector<std::wstring> m;
            std::wstringstream flot(a.substr(7));
            for (std::wstring x; std::getline(flot, x, L'|');)
                m.push_back(x);
            m.resize(3);
            modelesSuivi = m[0];
            secondeSuivi = _wtof(m[1].c_str());
            fichierSuivi = m[2];
            continue;
        }
        if (a.rfind(L"affiner=", 0) == 0) { // ce que LaMa invente, redessiné par Flux Fill (ia_affinage.h)
            affinage::adresse = affinage::lire(utf8(a.substr(8)));
            continue;
        }
        if (a.rfind(L"plaque=", 0) == 0 || a.rfind(L"contour=", 0) == 0) // déjà essayé (ia_plaque.inc)
            continue;
        if (a.rfind(L"video=", 0) == 0) // finition par l'IA vidéo, après ce passage (enleverTexte)
            continue;
        if (a.rfind(L"debut=", 0) == 0) {
            debutChoisi = _wtof(a.c_str() + 6);
            continue;
        }
        if (a.rfind(L"fin=", 0) == 0) {
            finChoisie = _wtof(a.c_str() + 4);
            continue;
        }
        if (!v.ajouterCouche(argv[i])) {
            std::printf("erreur couche\n");
            return 2;
        }
    }
    const int L = v.L, H = v.H;
    const double ips = v.ips;
    const int premiere = std::max(0, int(std::lround(t0 * ips))), derniere = std::max(premiere, int(std::lround(t1 * ips)));
    // un titre long cache le même décor longtemps : on va chercher jusqu'aux images propres d'avant et d'après
    const int portee = int(std::lround(std::clamp(t1 - t0, PORTEE, PORTEE_MAX) * ips));
    // images où le texte ou l'élément est là (mode rectangle, rien n'est repéré)
    const int presentDe = debutChoisi >= 0 ? int(std::lround(debutChoisi * ips)) : 0;
    const int presentA = finChoisie >= 0 ? int(std::lround(finChoisie * ips)) : INT_MAX;

    const std::filesystem::path partiel = sortie.wstring() + L".part";
    EcrivainTexte ecr;
    if (!ecr.ouvrir(partiel, uint32_t(L), uint32_t(H), ips, premiere, derniere - premiere + 1)) {
        std::printf("erreur ecriture\n");
        return 4;
    }
    auto finir = [&]() -> int {
        affinage::liberer(); // Flux Fill déchargé : la carte graphique pour la suite
        if (!ecr.finir()) {
            std::filesystem::remove(partiel);
            std::printf("erreur ecriture\n");
            return 4;
        }
        std::error_code ec;
        std::filesystem::remove(sortie, ec);
        std::filesystem::rename(partiel, sortie, ec);
        if (ec) {
            std::printf("erreur ecriture\n");
            return 4;
        }
        if (g_partPremier >= 1.0) // sinon la finition vidéo suit (enleverTexte)
            std::printf("progression 100\nfini\n");
        return 0;
    };
    // zone peinte (lue par la mémoire : chemins avec des accents)
    cv::Mat peintBrut;
    for (Autre &x : autres) {
        cv::Mat p;
        if (x.pgm.extension() == L".masques") {
            auto s = std::make_shared<MasquesSuivi>();
            if (s->ouvrir(x.pgm))
                x.suivi = std::move(s);
            else
                x.zones = {cv::Rect2d(0, 0, 1, 1)};
        } else if (!x.pgm.empty()) {
            p = lirePinceau(x.pgm);
            if (p.empty()) {
                std::printf("erreur pinceau\n");
                return 2;
            }
            cv::resize(p, p, tailleReperage(L, H), 0, 0, cv::INTER_LINEAR);
            p = p > 127;
        }
        const cv::Size t = tailleReperage(L, H);
        x.masque = masqueZones(t, zonesEnPixels(x.zones, t.width, t.height), p);
    }
    if (!cheminPeint.empty()) {
        peintBrut = lirePinceau(cheminPeint);
        if (peintBrut.empty()) {
            std::printf("erreur pinceau\n");
            return 2;
        }
    }
    if (zonesFrac.empty() && (peintBrut.empty() || cv::countNonZero(peintBrut > 127) == 0))
        return finir();

    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    bool carte = false, carteLama = false;
    std::unique_ptr<Reperage> rep;
    Lama lama;
    const bool suivi = rectangle && !fichierSuivi.empty();
    MasquesSuivi suivis;
    try {
        if (suivi) { // avant les autres modèles : la carte graphique n'a pas tout en même temps
            const int a = std::max(premiere, presentDe), b = std::max(a, std::min(derniere, presentA));
            bool c = false;
            masquesDuFichier(suivis, fichierSuivi, a, b, [&] {
                return calculerSuivi(env, modelesSuivi, v, a, b, int(std::lround(secondeSuivi * ips)), zonesFrac, peintBrut, c,
                                     [](double x) {
                                         std::printf("progression %d\n", std::clamp(int(30 * x * g_partPremier), 0, 30));
                                     });
            });
        }
        // élément : le repérage sert aussi, pour ne pas mesurer le mouvement de la caméra sur un titre incrusté
        if (!rectangle || (!modeleDet.empty() && std::filesystem::exists(modeleDet)))
            rep = chargerReperage(env, modeleDet, carte);
        lama.s = session(env, modeleLama, carteLama);
        Ort::AllocatorWithDefaultOptions a;
        lama.image = lama.s->GetInputNameAllocated(0, a).get();
        lama.masque = lama.s->GetInputNameAllocated(1, a).get();
        lama.sortie = lama.s->GetOutputNameAllocated(0, a).get();
    } catch (const Ort::Exception &e) {
        std::printf("erreur modele %s\n", e.what());
        return 3;
    }
    std::printf(carteLama ? "materiel carte\n" : "materiel processeur\n");

    // ---------- 1) repérage et mouvement, de t0 - portée à t1 + portée
    const cv::Size tr = tailleReperage(L, H);
    const int l = tr.width, h = tr.height;
    const double f = double(L) / l;
    const auto zones = zonesEnPixels(zonesFrac, l, h);
    cv::Mat peint;
    if (!peintBrut.empty()) {
        cv::resize(peintBrut, peint, tr, 0, 0, cv::INTER_LINEAR);
        peint = peint > 127;
    }
    // élément suivi sans début (ou fin) choisi : on ne sait pas où il est hors du clip, rien n'y est pris
    const int debutLecture = suivi && debutChoisi < 0 ? premiere : std::max(0, premiere - portee);
    const int finLecture = suivi && finChoisie < 0 ? derniere : derniere + portee;
    Masques bruts, ailleurs; // ailleurs : autres parties du même élément
    bruts.l = ailleurs.l = l;
    bruts.h = ailleurs.h = h;
    std::vector<std::optional<cv::Matx33d>> mouvements; // image i -> image i + 1 (taille de repérage)
    std::vector<char> coupures;                         // image i + 1 : autre plan que l'image i
    auto orb = cv::ORB::create(3000);
    cv::BFMatcher apparieur(cv::NORM_HAMMING, true);
    std::vector<cv::KeyPoint> ptsAvant;
    cv::Mat descAvant;
    const cv::Mat noyau9 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(9, 9));
    v.aller(double(debutLecture) / ips - 1.0);
    cv::Mat image, petite, gris, grisAvant, horsAvant;
    int numero = -1, attendu = -1, base = -1; // base : numéro de l'image d'indice 0
    int dernierPourcent = -1;
    auto progression = [&](double x) {
        const int p = std::clamp(int(x * g_partPremier), 0, 99);
        if (p != dernierPourcent) {
            dernierPourcent = p;
            std::printf("progression %d\n", p);
        }
    };
    while (v.suivante(image, numero)) {
        if (numero < debutLecture)
            continue;
        if (numero > finLecture)
            break;
        cv::resize(image, petite, tr, 0, 0, cv::INTER_AREA);
        cv::Mat m;
        if (rectangle) {
            m = cv::Mat::zeros(tr, CV_8U);
            if (numero >= presentDe && numero <= presentA)
                m = suivi ? suivis.lire(numero, tr) : masqueZones(tr, zones, peint);
        } else {
            if (std::getenv("PIXANE_DIAG_TACHES"))
                std::fprintf(stderr, "== image %d\n", numero);
            const cv::Mat proba = rep->probabilite(petite);
            m = masqueTexte(proba, zones, bloc, peint);
            m = grandirParCouleur(m, proba, petite, masqueZones(m.size(), zones, peint));
        }
        cv::Mat autre = cv::Mat::zeros(tr, CV_8U);
        for (const Autre &x : autres)
            if ((x.t0 < 0 || numero >= std::lround(x.t0 * ips)) && (x.t1 < 0 || numero <= std::lround(x.t1 * ips)))
                autre |= x.suivi ? x.suivi->lire(numero, tr) : x.masque;
        // mouvement de la caméra (points hors du texte)
        cv::cvtColor(petite, gris, cv::COLOR_BGR2GRAY);
        cv::Mat hors, fixe = m | autre;
        // élément : un texte incrusté (titre, générique) ne bouge pas avec le décor ; ses points fausseraient le
        // mouvement de la caméra (titre immobile pendant que la caméra avance) : il est mis de côté aussi
        if (rectangle && rep)
            fixe |= masqueTexte(rep->probabilite(petite), {cv::Rect(0, 0, l, h)}, false);
        cv::dilate(fixe, hors, noyau9, cv::Point(-1, -1), 2);
        hors = hors == 0;
        hors &= gris > 18; // bandes noires et coins sombres immobiles : ils fausseraient le mouvement
        std::vector<cv::KeyPoint> pts;
        cv::Mat desc;
        orb->detectAndCompute(gris, hors, pts, desc);
        std::optional<cv::Matx33d> mv;
        if (!descAvant.empty() && !desc.empty() && ptsAvant.size() > 20 && pts.size() > 20) {
            std::vector<cv::DMatch> ap;
            apparieur.match(descAvant, desc, ap);
            if (ap.size() > 20) {
                std::vector<cv::Point2f> a, b;
                for (const cv::DMatch &d : ap) {
                    a.push_back(ptsAvant[d.queryIdx].pt);
                    b.push_back(pts[d.trainIdx].pt);
                }
                cv::Mat bons;
                cv::Mat hm = cv::findHomography(a, b, cv::RANSAC, 2.0, bons);
                if (!hm.empty() && cv::countNonZero(bons) >= 15 && vraisemblable(cv::Matx33d(hm), petite.size()))
                    mv = cv::Matx33d(hm);
            }
        }
        // pas assez de détails (scène presque noire) mais image pareille à la précédente : caméra immobile
        if (!mv && !grisAvant.empty()) {
            const cv::Mat commun = hors & horsAvant;
            if (cv::countNonZero(commun) > commun.total() / 4) {
                cv::Mat d;
                cv::absdiff(gris, grisAvant, d);
                if (cv::mean(d, commun)[0] < 1.5)
                    mv = cv::Matx33d::eye();
            } else {
                cv::Mat d;
                cv::absdiff(gris, grisAvant, d);
                if (cv::mean(d)[0] < 1.0) // tout est sombre (hors masqué) : image figée
                    mv = cv::Matx33d::eye();
            }
        }
        if (std::getenv("PIXANE_DIAG"))
            std::fprintf(stderr, "image %d points %d mouvement %s\n", numero, int(pts.size()), mv ? "oui" : "non");
        if (base < 0)
            base = attendu = numero;
        // images manquantes : la précédente répétée
        while (attendu < numero && bruts.nombre() > 0) {
            bruts.z.push_back(bruts.z.back());
            ailleurs.z.push_back(ailleurs.z.back());
            mouvements.push_back(cv::Matx33d::eye());
            coupures.push_back(0);
            ++attendu;
        }
        if (bruts.nombre() > 0) {
            mouvements.push_back(mv);
            bool autrePlan = false;
            if (!mv && !grisAvant.empty()) { // ni mouvement suivi ni image ressemblante : nouveau plan
                cv::Mat x, y, d;
                cv::resize(gris, x, cv::Size(64, 36), 0, 0, cv::INTER_AREA);
                cv::resize(grisAvant, y, cv::Size(64, 36), 0, 0, cv::INTER_AREA);
                cv::absdiff(x, y, d);
                autrePlan = cv::mean(d)[0] > 14;
            }
            coupures.push_back(autrePlan);
        }
        bruts.ajouter(m);
        ailleurs.ajouter(autre);
        attendu = numero + 1;
        ptsAvant = std::move(pts);
        descAvant = desc;
        gris.copyTo(grisAvant);
        hors.copyTo(horsAvant);
        progression(40.0 * (numero - debutLecture) / std::max(1, finLecture - debutLecture));
    }
    const int N = bruts.nombre();
    if (N == 0)
        return finir();

    // gardé s'il est stable (6 images sur 9), puis prolongé de 4 images, élargi autour des lettres
    const cv::Mat noyau3 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
    const cv::Mat noyau11 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(11, 11)); // suivi : flou de bougé, bords
    // élément suivi : un peu plus bas aussi (ombre collée sous les pieds, les roues, la coque)
    auto versLeBas = [](cv::Mat &m) {
        const cv::Rect r = cv::boundingRect(m);
        const int k = std::clamp(int(0.02 * r.height), 2, 14);
        cv::dilate(m, m, cv::Mat::ones(k + 1, 1, CV_8U), cv::Point(0, k));
    };
    Masques stables = rectangle ? bruts : fenetre(bruts, 4, 6, true);
    // le texte (hors élément suivi ou tracé) ne se prolonge jamais dans un autre plan
    std::vector<int> plan(N, 0);
    for (int i = 1; i < N; ++i)
        plan[i] = plan[i - 1] + (coupures[i - 1] ? 1 : 0);
    if (std::getenv("PIXANE_DIAG"))
        for (int i = 1; i < N; ++i)
            if (coupures[i - 1])
                std::fprintf(stderr, "fin : nouveau plan a l'image %d\n", i);
    auto prolongerTexte = [&](const Masques &src, int rayon) {
        Masques p = fenetre(src, rayon, 1, false);
        for (int i = 0; i < N; ++i) {
            if (p.vide(i))
                continue;
            bool loin = false; // un autre plan dans le rayon : recalculé avec les images du même plan seulement
            for (int j = std::max(0, i - rayon); j <= std::min(N - 1, i + rayon) && !loin; ++j)
                loin = plan[j] != plan[i];
            if (!loin)
                continue;
            cv::Mat m = cv::Mat::zeros(h, l, CV_8U);
            for (int j = std::max(0, i - rayon); j <= std::min(N - 1, i + rayon); ++j)
                if (plan[j] == plan[i] && !src.vide(j))
                    m |= src.lire(j);
            Masques un;
            un.l = l;
            un.h = h;
            un.ajouter(m);
            p.z[i] = un.z[0];
        }
        return p;
    };
    // prolongé de 0,75 s avant et après : pendant un fondu, le texte pâle n'est plus repéré mais se voit encore
    // (morceaux de lettres restés) ; l'élément suivi garde ses 4 images (il bouge)
    const int prolonge = suivi ? 4 : std::max(4, int(std::lround(0.75 * ips)));
    Masques etendus = rectangle ? bruts : prolongerTexte(stables, prolonge);
    {
        Masques d;
        d.l = l;
        d.h = h;
        for (int i = 0; i < N; ++i) {
            cv::Mat m = etendus.lire(i);
            if (suivi && !etendus.vide(i))
                versLeBas(m);
            if (!etendus.vide(i))
                cv::dilate(m, m, suivi ? noyau11 : rectangle ? noyau3 : noyau9); // rectangle : ce qui est tracé, presque sans marge
            // seulement dans la partie demandée
            const int num = base + i;
            if (num < premiere || num > derniere)
                m.setTo(0);
            d.ajouter(m);
        }
        etendus = std::move(d);
    }
    // endroits à ne pas prendre comme décor dans une image : le texte repéré dans la seconde autour (pendant un fondu,
    // le texte est là sans être repéré), aussi hors de la partie demandée
    const Masques interdits = [&] {
        Masques tous = rectangle ? bruts : prolongerTexte(stables, prolonge);
        // élément suivi : sa place est connue à chaque image, l'endroit est libre dès qu'il est parti
        // texte : déjà prolongé de 0,75 s (fondus), quelques images en plus suffisent ; plus large, les images propres
        // juste après le titre (seul endroit où l'on voit ce qu'il cachait, ex. une personne qui bouge) seraient perdues
        Masques u = rectangle ? fenetre(tous, suivi ? 1 : std::max(1, int(std::lround(ips))), 1, false) : prolongerTexte(tous, 4);
        Masques d;
        d.l = l;
        d.h = h;
        // un peu plus large que ce qui est refait (élargi de 9 × 9) : jamais de bord de lettre pris comme décor
        const cv::Mat k = cv::getStructuringElement(cv::MORPH_ELLIPSE, suivi ? cv::Size(17, 17) : cv::Size(13, 13));
        for (int i = 0; i < N; ++i) {
            cv::Mat m = u.lire(i);
            if (suivi && !u.vide(i))
                versLeBas(m);
            if (!u.vide(i))
                cv::dilate(m, m, k);
            if (!ailleurs.vide(i)) {
                cv::Mat x;
                cv::dilate(ailleurs.lire(i), x, k);
                m |= x;
            }
            d.ajouter(m);
        }
        return d;
    }();

    // images à refaire, en blocs de BLOC secondes au plus
    std::vector<int> aFaire;
    for (int i = 0; i < N; ++i)
        if (!etendus.vide(i))
            aFaire.push_back(i);
    if (aFaire.empty())
        return finir();
    std::vector<std::pair<int, int>> blocs;
    const int tailleBloc = std::max(1, int((suivi ? BLOC_SUIVI : BLOC) * ips));
    for (int i : aFaire) {
        if (blocs.empty() || i > blocs.back().second + portee || i - blocs.back().first >= tailleBloc)
            blocs.emplace_back(i, i);
        else
            blocs.back().second = i;
    }

    // homographie d'une image à l'autre (taille de repérage) : par segments sans coupure
    std::vector<int> segment(N, 0);
    std::vector<cv::Matx33d> versRef(N, cv::Matx33d::eye()); // image i -> image de référence de son segment
    for (int i = 1; i < N; ++i) {
        const auto &mv = mouvements[i - 1];
        if (!mv) {
            segment[i] = segment[i - 1] + 1;
            versRef[i] = cv::Matx33d::eye();
        } else {
            segment[i] = segment[i - 1];
            versRef[i] = versRef[i - 1] * mv->inv();
        }
    }
    auto homographie = [&](int s, int t) -> std::optional<cv::Matx33d> { // s -> t (taille de repérage)
        if (segment[s] != segment[t])
            return std::nullopt;
        return versRef[t].inv() * versRef[s];
    };
    const cv::Matx33d E(f, 0, 0, 0, f, 0, 0, 0, 1), Ei = E.inv();
    const double kc = 0.5; // cartes à la moitié de la taille de repérage
    const cv::Matx33d D(kc, 0, 0, 0, kc, 0, 0, 0, 1), Di = D.inv();
    const cv::Size tc(std::max(8, int(l * kc)), std::max(8, int(h * kc)));
    const cv::Mat noyauBord = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(9, 9));

    int faites = 0;
    for (const auto &[b0, b1] : blocs) {
        const int w0 = std::max(0, b0 - portee), w1 = std::min(N - 1, b1 + portee);
        if (suivi) { // élément qui bouge : décor suivi point par point (ia_flot.inc)
            const double part = double(std::count_if(aFaire.begin(), aFaire.end(), [&](int i) { return i >= b0 && i <= b1; })) / aFaire.size();
            const double fait = double(std::count_if(aFaire.begin(), aFaire.end(), [&](int i) { return i < b0; })) / aFaire.size();
            if (const int r = remplirParFlot(v, lama, ecr, etendus, interdits, base, w0, w1, b0, b1,
                                             [&](double x) { progression(40.0 + 60.0 * (fait + part * x)); }))
                return r;
            continue;
        }
        // cadre de travail : tout le texte du bloc + 35 % de marge (LaMa voit ce qui entoure)
        cv::Mat reunion = cv::Mat::zeros(h, l, CV_8U);
        for (int i = b0; i <= b1; ++i)
            if (!etendus.vide(i))
                reunion |= etendus.lire(i);
        const cv::Rect cadreP = cv::boundingRect(reunion);
        const double marge = std::max(64.0, 0.35 * std::max(cadreP.width, cadreP.height) * f);
        const cv::Rect cadre = cv::Rect(int(cadreP.x * f - marge), int(cadreP.y * f - marge),
                                        int(cadreP.width * f + 2 * marge), int(cadreP.height * f + 2 * marge))
                               & cv::Rect(0, 0, L, H);
        const cv::Matx33d T(1, 0, -cadre.x, 0, 1, -cadre.y, 0, 0, 1);
        // petites parties du bloc, les mêmes pour toutes ses images (sinon l'image scintillerait), en pixels du cadre
        std::vector<cv::Rect> parties;
        for (const cv::Rect &p : petitesParties(reunion, f)) {
            const int x0 = int(std::floor(p.x * f)) - RECOUVRE / 2, y0 = int(std::floor(p.y * f)) - RECOUVRE / 2;
            const int x1 = int(std::ceil((p.x + p.width) * f)) + RECOUVRE / 2;
            const int y1 = int(std::ceil((p.y + p.height) * f)) + RECOUVRE / 2;
            const cv::Rect r = (cv::Rect(x0, y0, x1 - x0, y1 - y0) - cadre.tl()) & cv::Rect(0, 0, cadre.width, cadre.height);
            if (r.area() > 0)
                parties.push_back(r);
        }

        // images du bloc en pleine définition, gardées en JPEG (qualité 97) pour la mémoire
        std::vector<std::vector<uint8_t>> jpeg(size_t(w1 - w0 + 1));
        v.aller(double(base + w0) / ips - 1.0);
        while (v.suivante(image, numero)) {
            const int i = numero - base;
            if (i < w0)
                continue;
            if (i > w1)
                break;
            cv::imencode(".jpg", image, jpeg[size_t(i - w0)], {cv::IMWRITE_JPEG_QUALITY, 97});
        }
        for (size_t k = 1; k < jpeg.size(); ++k) // images manquantes : la précédente
            if (jpeg[k].empty())
                jpeg[k] = jpeg[k - 1];
        // les dernières images ouvertes restent en mémoire (les voisines reprennent souvent le même décor)
        std::deque<std::pair<int, cv::Mat>> ouvertes;
        const size_t gardees = L > 2000 ? 12 : 40;
        auto pleine = [&](int i) {
            for (auto it = ouvertes.begin(); it != ouvertes.end(); ++it)
                if (it->first == i) {
                    const auto x = *it;
                    ouvertes.erase(it);
                    ouvertes.push_back(x);
                    return x.second;
                }
            const cv::Mat x = jpeg[size_t(i - w0)].empty() ? cv::Mat() : cv::imdecode(jpeg[size_t(i - w0)], cv::IMREAD_COLOR);
            ouvertes.emplace_back(i, x);
            if (ouvertes.size() > gardees)
                ouvertes.pop_front();
            return x;
        };
        // forme exacte des lettres (titre immobile), au lieu du rectangle de chaque ligne
        FenetreFine fine;
        if (!rectangle && !bloc && !std::getenv("PIXANE_SANS_FIN"))
            fine = fenetreFine(stables, interdits, ailleurs, plan, w0, w1, prolonge, cadre, f, pleine);
        if (std::getenv("PIXANE_DIAG_IMAGES"))
            continue;
        auto estFine = [&](int i) { return !fine.connu.empty() && i >= w0 && i <= w1 && fine.connu[size_t(i - w0)]; };
        auto cacheDe = [&](int i) { return estFine(i) ? fine.cache[size_t(i - w0)] : interdits.lire(i); };
        auto interditCarte = [&](int i) {
            cv::Mat m;
            cv::resize(cacheDe(i), m, tc, 0, 0, cv::INTER_AREA);
            m = m > 0;
            return m;
        };

        // carte « image source la plus proche avant » (taille des cartes), puis la même vers l'arrière en refaisant
        std::vector<cv::Mat> avant(size_t(w1 - w0 + 1));
        for (int i = w0; i <= w1; ++i) {
            cv::Mat c(tc, CV_32F, cv::Scalar(float(i)));
            cv::Mat cache = interditCarte(i) > 0;
            if (i > w0 && mouvements[i - 1]) {
                cv::Mat prec;
                cv::warpPerspective(avant[size_t(i - 1 - w0)], prec, cv::Mat(D * *mouvements[i - 1] * Di), tc,
                                    cv::INTER_NEAREST, cv::BORDER_CONSTANT, cv::Scalar(-1));
                prec.copyTo(c, cache);
            } else {
                c.setTo(-1, cache);
            }
            avant[size_t(i - w0)] = c;
        }
        cv::Mat apres;
        // décor jamais visible (caché tout le temps) : inventé une fois par LaMa sur une image « clé », puis déplacé
        // avec la caméra dans les images voisines ; inventé à chaque image, il changerait sans cesse (trace qui bouge)
        cv::Mat cle;
        int tCle = -1;
        int sDecor = -1; // image dont le vrai décor a servi en dernier (titres de couleur)
        const cv::Matx33d Ti = T.inv();
        for (int t = w1; t >= w0; --t) {
            {
                cv::Mat c(tc, CV_32F, cv::Scalar(float(t)));
                cv::Mat cache = interditCarte(t) > 0;
                if (!apres.empty() && t < N - 1 && mouvements[t]) {
                    cv::Mat suiv;
                    cv::warpPerspective(apres, suiv, cv::Mat(D * mouvements[t]->inv() * Di), tc, cv::INTER_NEAREST,
                                        cv::BORDER_CONSTANT, cv::Scalar(-1));
                    suiv.copyTo(c, cache);
                } else {
                    c.setTo(-1, cache);
                }
                apres = c;
            }
            if (t < b0 || t > b1 || etendus.vide(t))
                continue;

            // ---- image t : le texte est remplacé par le décor des autres images, sinon inventé par LaMa
            const cv::Mat plein = pleine(t);
            if (plein.empty())
                continue;
            const cv::Mat a = plein(cadre);
            cv::Mat m;
            if (estFine(t)) {
                m = fine.cible[size_t(t - w0)];
                if (m.empty() || cv::countNonZero(m) == 0) { // le titre n'est pas (ou plus) là : image gardée telle quelle
                    ++faites;
                    continue;
                }
            } else {
                m = agrandirCadre(etendus.lire(t), cv::Size(L, H), cadre, cv::INTER_LINEAR) > 127;
            }
            // source choisie pour chaque endroit : la plus proche dans le temps
            const cv::Mat &ca = avant[size_t(t - w0)], &cp = apres;
            cv::Mat choix(tc, CV_32F);
            for (int y = 0; y < tc.height; ++y) {
                const float *pa = ca.ptr<float>(y), *pp = cp.ptr<float>(y);
                float *pc = choix.ptr<float>(y);
                for (int x = 0; x < tc.width; ++x) {
                    const float da = pa[x] >= 0 ? float(t) - pa[x] : 1e9f, dp = pp[x] >= 0 ? pp[x] - float(t) : 1e9f;
                    pc[x] = da >= 1e9f && dp >= 1e9f ? -1.f : (da <= dp ? pa[x] : pp[x]);
                }
            }
            const cv::Mat choixG = agrandirCadre(choix, cv::Size(L, H), cadre, cv::INTER_NEAREST);
            std::vector<char> vues(size_t(w1 - w0 + 1), 0); // images choisies au moins une fois
            for (int y = 0; y < m.rows; ++y) {
                const uint8_t *pm = m.ptr<uint8_t>(y);
                const float *pc = choixG.ptr<float>(y);
                for (int x = 0; x < m.cols; ++x)
                    if (pm[x] && pc[x] >= 0)
                        vues[size_t(int(pc[x]) - w0)] = 1;
            }
            std::vector<int> ordre;
            for (int i = w0; i <= w1; ++i)
                if (vues[size_t(i - w0)])
                    ordre.push_back(i);
            std::sort(ordre.begin(), ordre.end(), [t](int p, int q) { return std::abs(p - t) < std::abs(q - t); });
            if (std::getenv("PIXANE_DIAG"))
                std::fprintf(stderr, "cible %d bloc %d-%d fenetre %d-%d sources %d texte %d segment %d\n", t, b0, b1, w0, w1,
                             int(ordre.size()), cv::countNonZero(m), segment[t]);
            if (std::getenv("PIXANE_DIAG")) {
                const cv::Rect rb = cv::boundingRect(m), rs = stables.vide(t) ? cv::Rect() : cv::boundingRect(stables.lire(t)),
                               rr = bruts.vide(t) ? cv::Rect() : cv::boundingRect(bruts.lire(t));
                std::fprintf(stderr, "  masque %d,%d %dx%d (cadre) stables %d,%d %dx%d bruts %d,%d %dx%d\n", rb.x, rb.y, rb.width, rb.height,
                             rs.x, rs.y, rs.width, rs.height, rr.x, rr.y, rr.width, rr.height);
            }
            if (std::getenv("PIXANE_DIAG")) { // où va le centre du texte dans les autres images du segment
                const cv::Rect r = cv::boundingRect(etendus.lire(t));
                const cv::Vec3d c(r.x + r.width / 2.0, r.y + r.height / 2.0, 1);
                for (int s2 : {t - 60, t - 20, t + 20, t + 60})
                    if (s2 >= 0 && s2 < N)
                        if (const auto hh = homographie(t, s2)) {
                            const cv::Vec3d q = *hh * c;
                            std::fprintf(stderr, "  vers %d : %.0f %.0f (texte %d x %d)\n", s2, q[0] / q[2] - c[0], q[1] / q[2] - c[1], r.width, r.height);
                        }
            }
            cv::Mat reste = m.clone();
            // lettres exactes : le décor visible tout autour guide l'invention ; un décor venu d'une autre image doit
            // alors coller de très près, sinon il se voit (forme des lettres d'une autre teinte)
            const double ecartCle = estFine(t) ? 5 : 8;
            double ecartSource = 18;
            cv::Mat rempli;
            a.convertTo(rempli, CV_32FC3);
            cv::Mat anneauBase;
            anneauBase = elargir(m, 15);
            anneauBase &= (m == 0);
            // grandes formes de l'image autour du texte : comparées à celles des autres images, en petit (bien plus rapide)
            const int reduit = 2 * std::max(1, L / 1920);
            const cv::Size tf(std::max(4, cadre.width / reduit), std::max(4, cadre.height / reduit));
            auto formes = [&](const cv::Mat &x) {
                cv::Mat y;
                if (estFine(t)) { // sans les lettres : leur lueur floue fausserait la lumière mesurée juste à côté
                    cv::Mat z, part;
                    x.convertTo(z, CV_32FC3);
                    z.setTo(cv::Scalar::all(0), m);
                    cv::resize(z, y, tf, 0, 0, cv::INTER_AREA);
                    cv::Mat(m == 0).convertTo(part, CV_32F, 1.0 / 255);
                    cv::resize(part, part, tf, 0, 0, cv::INTER_AREA);
                    cv::GaussianBlur(y, y, cv::Size(0, 0), 1.5);
                    cv::GaussianBlur(part, part, cv::Size(0, 0), 1.5);
                    part = cv::max(part, 1e-3);
                    cv::merge(std::vector<cv::Mat>(3, part), z);
                    cv::divide(y, z, y);
                    return y;
                }
                cv::resize(x, y, tf, 0, 0, cv::INTER_AREA);
                if (y.depth() != CV_32F)
                    y.convertTo(y, CV_32FC3);
                cv::GaussianBlur(y, y, cv::Size(0, 0), 1.5);
                return y;
            };
            auto enPetit = [&](const cv::Mat &masque) {
                cv::Mat y;
                cv::resize(masque, y, tf, 0, 0, cv::INTER_AREA);
                return cv::Mat(y > 250);
            };
            const cv::Mat af = formes(a);
            // écart moyen entre les formes d'ici et celles d'une autre image, là où les deux sont connues
            auto ecartFormes = [&](const cv::Mat &sf, const cv::Mat &anneauP) {
                cv::Mat diff;
                cv::absdiff(af, sf, diff);
                const cv::Scalar e = cv::mean(diff, anneauP);
                return (e[0] + e[1] + e[2]) / 3;
            };
            if (estFine(t)) {
                // décor lisse (ciel, route floue) : l'invention est parfaite, un décor d'une autre image doit coller de
                // très près ; décor plein de détails (ville, foule) : l'invention est floue, le vrai décor vaut mieux
                cv::Mat fins;
                cv::GaussianBlur(a, fins, cv::Size(0, 0), 3.0 * std::max(1, L / 1920));
                cv::absdiff(a, fins, fins);
                const cv::Scalar d = cv::mean(fins, anneauBase);
                const double details = (d[0] + d[1] + d[2]) / 3;
                ecartSource = std::clamp(3.0 + 2.0 * details, 5.0, 14.0);
                const cv::Mat lisse = remplirLisse(a, m, reste, rempli, std::max(1.0, L / 1920.0));
                reste.setTo(0, lisse);
                if (std::getenv("PIXANE_DIAG"))
                    std::fprintf(stderr, "details %d %.1f, fond lisse %d %%\n", t, details, 100 * cv::countNonZero(lisse) / std::max(1, cv::countNonZero(m)));
            }
            // différence de lumière lissée mesurée autour, prolongée dedans
            auto ajusterLumiere = [&](cv::Mat &srcF, const cv::Mat &sf, const cv::Mat &anneauP) {
                const cv::Size petit(std::max(4, cadre.width / 8), std::max(4, cadre.height / 8));
                cv::Mat ecart = af - sf, ecartP, connu;
                cv::resize(ecart, ecartP, petit, 0, 0, cv::INTER_AREA);
                cv::resize(anneauP, connu, petit, 0, 0, cv::INTER_NEAREST);
                if (cv::countNonZero(connu) == 0)
                    return;
                ecartP = prolonger(ecartP, connu > 0);
                cv::GaussianBlur(ecartP, ecartP, cv::Size(0, 0), 2.0);
                cv::resize(ecartP, ecart, cadre.size(), 0, 0, cv::INTER_LINEAR);
                srcF += ecart;
            };
            // titre de couleur en plan fixe : le décor caché ne se voit dans aucune autre image, et des gens bougent souvent
            // derrière. Chaque image est inventée, puis fondue avec l'invention précédente là où rien n'a bougé (jugé
            // endroit par endroit autour des lettres, prolongé dedans) : ni scintillement, ni morceaux mal raccordés
            const bool parEndroit = estFine(t) && fine.couleur[size_t(t - w0)];
            cv::Mat cleF, cleP; // invention précédente (CV_32FC3) et sa part (0 à 1)
            auto partDe = [&](const cv::Mat &sf, const cv::Mat &anneauP) {
                const cv::Size petit(std::max(4, cadre.width / 8), std::max(4, cadre.height / 8));
                cv::Mat ecart, ecartP, part, p3;
                cv::absdiff(af, sf, ecart);
                ecart.setTo(cv::Scalar::all(0), anneauP == 0);
                anneauP.convertTo(part, CV_32F, 1.0 / 255);
                cv::resize(ecart, ecartP, petit, 0, 0, cv::INTER_AREA);
                cv::resize(part, part, petit, 0, 0, cv::INTER_AREA);
                const cv::Mat connu = part > 0.15;
                if (cv::countNonZero(connu) == 0)
                    return cv::Mat(cv::Mat::zeros(cadre.size(), CV_32F));
                cv::merge(std::vector<cv::Mat>(3, cv::max(part, 0.01)), p3);
                cv::divide(ecartP, p3, ecartP);
                ecartP = prolonger(ecartP, connu);
                std::vector<cv::Mat> c;
                cv::split(ecartP, c);
                cv::Mat pire = cv::max(cv::max(c[0], c[1]), c[2]);
                cv::dilate(pire, pire, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
                cv::GaussianBlur(pire, pire, cv::Size(0, 0), 2.5);
                cv::Mat w = cv::min(cv::max((6.0 - pire) / 4.0, 0.0), 1.0); // 2 niveaux d'écart : gardée ; 6 : refaite
                cv::resize(w, w, cadre.size(), 0, 0, cv::INTER_LINEAR);
                return w;
            };
            // décor de l'image s posé dans t, là où s est choisie
            auto poser = [&](int s) {
                if (s < w0 || s > w1 || s == t)
                    return;
                const auto hst = homographie(s, t);
                if (!hst)
                    return;
                const cv::Mat ps = pleine(s);
                if (ps.empty())
                    return;
                const cv::Matx33d Hc = T * E * *hst * Ei; // pleine image s -> cadre de t
                cv::Mat src, ok;
                cv::warpPerspective(ps, src, cv::Mat(Hc), cadre.size(), cv::INTER_LINEAR, cv::BORDER_CONSTANT);
                cv::Mat libre = cacheDe(s) == 0;
                cv::warpPerspective(libre, ok, cv::Mat(Hc * E), cadre.size(), cv::INTER_NEAREST, cv::BORDER_CONSTANT);
                cv::erode(ok, ok, noyauBord); // loin des bords du texte de s et de l'image
                cv::Mat prendre = (reste > 0) & (ok > 0);
                prendre &= cv::abs(choixG - float(s)) < 0.5f;
                if (cv::countNonZero(prendre) == 0)
                    return;
                // même lumière : petite correction de couleur mesurée autour du texte
                cv::Scalar corr(0, 0, 0);
                cv::Mat anneau = anneauBase & (ok > 0);
                if (cv::countNonZero(anneau) > 200)
                    corr = cv::mean(a, anneau) - cv::mean(src, anneau);
                cv::Mat srcF;
                src.convertTo(srcF, CV_32FC3);
                srcF += corr;
                // le décor de s doit coller à celui qui entoure le texte dans t (sinon : mouvement mal mesuré)
                if (cv::countNonZero(anneau) > 200) {
                    // grandes formes seulement (les petits détails décalés de quelques pixels ne comptent pas)
                    const cv::Mat sf = formes(srcF), anneauP = enPetit(anneau);
                    const double e = ecartFormes(sf, anneauP);
                    if (std::getenv("PIXANE_DIAG"))
                        std::fprintf(stderr, "anneau %d %d %.1f\n", t, s, e);
                    if (e > ecartSource)
                        return;
                    if (estFine(t))
                        ajusterLumiere(srcF, sf, anneauP);
                }
                srcF.copyTo(rempli, prendre);
                reste.setTo(0, prendre);
            };
            for (int s : ordre) {
                if (parEndroit || cv::countNonZero(reste) == 0)
                    break;
                poser(s);
            }
            // titre de couleur, décor caché visible en entier dans UNE autre image (le titre apparaît ou disparaît dans le
            // plan) : c'est le vrai décor. Lumière recalée (gain et décalage : le plan s'éclaire souvent pendant un fondu)
            bool vraiDecor = false;
            cv::Mat decor, decorOk;
            if (parEndroit && cv::countNonZero(reste) > 0) {
                const int aRemplir = cv::countNonZero(reste);
                int essais = 0;
                // l'image propre la plus proche est souvent prise pendant le fondu du titre (floue, plus sombre) : des
                // images plus loin, toutes les demi-secondes, du même côté (Loïc Nottet : nette 1 s après la fin du titre)
                std::vector<int> candidats = ordre;
                const int pasLoin = std::max(1, int(std::lround(ips / 2)));
                for (int s : ordre)
                    for (int k = 1; k <= 6; ++k) {
                        const int u = s > t ? s + k * pasLoin : s - k * pasLoin;
                        if (u >= w0 && u <= w1 && std::find(candidats.begin(), candidats.end(), u) == candidats.end())
                            candidats.push_back(u);
                    }
                for (int s : candidats) {
                    if (vraiDecor || ++essais > 8)
                        break;
                    const auto hst = s == t ? std::nullopt : homographie(s, t);
                    if (!hst || s < w0 || s > w1)
                        continue;
                    cv::Matx33d Hc = T * E * *hst * Ei;
                    { // recalage direct sur le décor autour du titre : le mouvement additionné image par image dérive
                      // sur une source lointaine (caméra qui glisse lentement : Loïc Nottet, 50 pixels en 3 s)
                        const cv::Mat ps0 = pleine(s);
                        if (!ps0.empty()) {
                            const double g = std::min(1.0, 900.0 / std::max(cadre.width, cadre.height));
                            const cv::Matx33d G(g, 0, 0, 0, g, 0, 0, 0, 1);
                            const cv::Size tg(std::max(16, int(cadre.width * g)), std::max(16, int(cadre.height * g)));
                            cv::Mat sg, ag, masque;
                            cv::warpPerspective(ps0, sg, cv::Mat(G * Hc), tg, cv::INTER_AREA, cv::BORDER_REPLICATE);
                            cv::resize(a, ag, tg, 0, 0, cv::INTER_AREA);
                            cv::cvtColor(sg, sg, cv::COLOR_BGR2GRAY);
                            cv::cvtColor(ag, ag, cv::COLOR_BGR2GRAY);
                            cv::resize(elargir(m, 25) == 0, masque, tg, 0, 0, cv::INTER_NEAREST);
                            if (cv::countNonZero(masque) > tg.area() / 5) {
                                cv::Mat w = cv::Mat::eye(3, 3, CV_32F);
                                try {
                                    const double cc = cv::findTransformECC(ag, sg, w, cv::MOTION_HOMOGRAPHY,
                                                                           cv::TermCriteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 60, 1e-5),
                                                                           masque, 5);
                                    cv::Matx33d W;
                                    cv::Mat(w).convertTo(cv::Mat(3, 3, CV_64F, W.val), CV_64F);
                                    // petit reste seulement (sinon l'ECC s'est égaré)
                                    const cv::Point2d c0(tg.width / 2.0, tg.height / 2.0);
                                    const cv::Vec3d q = W * cv::Vec3d(c0.x, c0.y, 1);
                                    if (cc > 0.5 && std::hypot(q[0] / q[2] - c0.x, q[1] / q[2] - c0.y) < 0.08 * tg.width)
                                        Hc = G.inv() * W.inv() * G * Hc;
                                    if (std::getenv("PIXANE_DIAG"))
                                        std::fprintf(stderr, "recale %d %d cc %.2f ecart %.1f\n", t, s, cc,
                                                     std::hypot(q[0] / q[2] - c0.x, q[1] / q[2] - c0.y) / g);
                                } catch (const cv::Exception &) {
                                }
                            }
                        }
                    }
                    cv::Mat src, ok;
                    const cv::Mat libre = cacheDe(s) == 0;
                    cv::warpPerspective(libre, ok, cv::Mat(Hc * E), cadre.size(), cv::INTER_NEAREST, cv::BORDER_CONSTANT);
                    cv::erode(ok, ok, noyauBord);
                    if (cv::countNonZero(reste & (ok > 0)) < 0.97 * aRemplir)
                        continue;
                    const cv::Mat anneau = anneauBase & (ok > 0);
                    const cv::Mat ps = pleine(s);
                    if (ps.empty() || cv::countNonZero(anneau) <= 200)
                        continue;
                    cv::warpPerspective(ps, src, cv::Mat(Hc), cadre.size(), cv::INTER_LINEAR, cv::BORDER_CONSTANT);
                    cv::Scalar ma, ea, ms, es;
                    cv::meanStdDev(a, ma, ea, anneau);
                    cv::meanStdDev(src, ms, es, anneau);
                    cv::Mat srcF;
                    src.convertTo(srcF, CV_32FC3);
                    cv::Scalar gain, plus;
                    for (int c = 0; c < 3; ++c) {
                        gain[c] = std::clamp(ea[c] / std::max(1.0, es[c]), 0.4, 2.5);
                        plus[c] = ma[c] - gain[c] * ms[c];
                    }
                    cv::multiply(srcF, gain, srcF);
                    cv::add(srcF, plus, srcF);
                    const cv::Mat anneauP = enPetit(anneau);
                    { // lumière qui change par endroits (brume, projecteurs) : écart large et doux retiré avant de juger
                        const cv::Size petit(std::max(4, cadre.width / 8), std::max(4, cadre.height / 8));
                        cv::Mat ecart = af - formes(srcF), poids, p3;
                        ecart.setTo(cv::Scalar::all(0), anneauP == 0);
                        anneauP.convertTo(poids, CV_32F, 1.0 / 255);
                        cv::resize(ecart, ecart, petit, 0, 0, cv::INTER_AREA);
                        cv::resize(poids, poids, petit, 0, 0, cv::INTER_AREA);
                        const double large = std::max(3.0, petit.width / 25.0);
                        cv::GaussianBlur(ecart, ecart, cv::Size(0, 0), large);
                        cv::GaussianBlur(poids, poids, cv::Size(0, 0), large);
                        cv::merge(std::vector<cv::Mat>(3, cv::max(poids, 1e-4)), p3);
                        cv::divide(ecart, p3, ecart);
                        cv::resize(ecart, ecart, cadre.size(), 0, 0, cv::INTER_LINEAR);
                        srcF += ecart;
                    }
                    // mêmes formes autour du titre ? (corrélation sans les grandes masses : de petits décalages sur des bords
                    // contrastés ne comptent pas, un autre décor ou quelqu'un qui a bougé se voit tout de suite)
                    const cv::Mat sf = formes(srcF);
                    double colle = 0;
                    {
                        auto relief = [&](const cv::Mat &x) {
                            cv::Mat g, large;
                            cv::cvtColor(x, g, cv::COLOR_BGR2GRAY);
                            cv::GaussianBlur(g, large, cv::Size(0, 0), std::max(4.0, 30.0 * L / 960.0 / reduit));
                            return cv::Mat(g - large);
                        };
                        const cv::Mat ra = relief(af), rs = relief(sf);
                        cv::Scalar m1, e1, m2, e2;
                        cv::meanStdDev(ra, m1, e1, anneauP);
                        cv::meanStdDev(rs, m2, e2, anneauP);
                        const double ensemble = cv::mean((ra - m1[0]).mul(rs - m2[0]), anneauP)[0];
                        colle = ensemble / std::max(1e-3, e1[0] * e2[0]);
                    }
                    if (std::getenv("PIXANE_DIAG"))
                        std::fprintf(stderr, "decor %d %d %.2f\n", t, s, colle);
                    if (colle < (s == sDecor ? 0.70 : 0.90)) // la même que pour l'image voisine : gardée plus longtemps
                        continue;
                    ajusterLumiere(srcF, sf, anneauP);
                    srcF.convertTo(decor, CV_8UC3);
                    decorOk = ok > 0;
                    sDecor = s;
                    vraiDecor = true;
                }
            }
            cv::Mat refait;
            rempli.convertTo(refait, CV_8UC3);
            if (vraiDecor) {
                const cv::Mat sur = reste & decorOk;
                decor.copyTo(refait, sur);
                reste.setTo(0, sur);
                if (cv::countNonZero(reste) == 0) { // les images voisines partiront de ce vrai décor
                    cle = refait.clone();
                    tCle = t;
                }
            }
            if (!vraiDecor && cv::countNonZero(reste) > 0 && tCle >= 0) // décor inventé pour l'image clé, suivi jusqu'ici
                if (const auto hk = homographie(tCle, t)) {
                    const cv::Matx33d Hk = T * E * *hk * Ei * Ti; // cadre de la clé -> cadre de t
                    cv::Mat src, ok;
                    cv::warpPerspective(cle, src, cv::Mat(Hk), cadre.size(), cv::INTER_LINEAR, cv::BORDER_CONSTANT);
                    cv::warpPerspective(cv::Mat(cle.size(), CV_8U, cv::Scalar(255)), ok, cv::Mat(Hk), cadre.size(),
                                        cv::INTER_NEAREST, cv::BORDER_CONSTANT);
                    cv::erode(ok, ok, noyauBord);
                    const cv::Mat prendre = (reste > 0) & (ok > 0);
                    const cv::Mat anneau = anneauBase & (ok > 0);
                    if ((parEndroit || cv::countNonZero(prendre) == cv::countNonZero(reste)) && cv::countNonZero(anneau) > 200) {
                        cv::Mat srcF;
                        src.convertTo(srcF, CV_32FC3);
                        srcF += cv::mean(a, anneau) - cv::mean(src, anneau); // même lumière
                        const cv::Mat sf = formes(srcF), anneauP = enPetit(anneau);
                        const double e = ecartFormes(sf, anneauP);
                        if (std::getenv("PIXANE_DIAG"))
                            std::fprintf(stderr, "cle %d %d %.1f\n", t, tCle, e);
                        // la lumière change (projecteurs, brouillard) : écart lissé mesuré autour, prolongé dedans ;
                        // le décor suit la lumière doucement au lieu d'être réinventé d'un coup (saut visible)
                        if (parEndroit) {
                            cleP = partDe(sf, anneauP);
                            cleP.setTo(0, ok == 0);
                            ajusterLumiere(srcF, sf, anneauP);
                            cleF = srcF;
                            cv::Mat change = (cleP < 0.98) & reste;
                            if (cv::countNonZero(change) == 0) { // rien n'a bougé nulle part : rien à inventer
                                cv::Mat s8;
                                cleF.convertTo(s8, CV_8UC3);
                                s8.copyTo(refait, reste);
                                reste.setTo(0);
                            }
                        } else if (e <= ecartCle) {
                            ajusterLumiere(srcF, sf, anneauP);
                            cv::Mat s8;
                            srcF.convertTo(s8, CV_8UC3);
                            s8.copyTo(refait, prendre);
                            reste.setTo(0);
                        }
                    }
                }
            const bool nouvelleCle = cv::countNonZero(reste) > 0;
            if (nouvelleCle) { // jamais visible : LaMa, d'après ce qui l'entoure
                try {
                    // partie par partie, fondues là où elles se recouvrent
                    cv::Mat somme = cv::Mat::zeros(reste.size(), CV_32FC3), poids = cv::Mat::zeros(reste.size(), CV_32F);
                    for (const cv::Rect &p : parties) {
                        if (cv::countNonZero(reste(p)) == 0)
                            continue;
                        // un carré autour, pour que l'IA voie assez de décor ; jamais agrandi (au moins 512 pixels)
                        const int cote = std::max(p.width, p.height);
                        const int c = std::max(512, cote + 2 * int(std::lround(0.35 * cote)));
                        auto place = [c](int milieu, int total) { return std::clamp(milieu - c / 2, 0, std::max(0, total - c)); };
                        const int cx = cadre.x + p.x + p.width / 2, cy = cadre.y + p.y + p.height / 2; // toute l'image
                        const cv::Rect g = cv::Rect(place(cx, L), place(cy, H), c, c) & cv::Rect(0, 0, L, H);
                        cv::Mat zone = plein(g).clone(), trous = cv::Mat::zeros(g.size(), CV_8U);
                        const cv::Rect commun = g & cadre;
                        refait(commun - cadre.tl()).copyTo(zone(commun - g.tl()));
                        reste(commun - cadre.tl()).copyTo(trous(commun - g.tl()));
                        const bool couleurTitre = estFine(t) && fine.couleur[size_t(t - w0)];
                        cv::Mat invente = lama.remplir(zone, trous, couleurTitre ? 5 : 3);
                        const cv::Rect pr = p + cadre.tl() - g.tl();
                        cv::Mat part;
                        if (couleurTitre) {
                            // titre posé sur quelqu'un ou un décor détaillé : trois essais (normal, en miroir, vu de plus
                            // loin), la valeur du milieu ; une invention ratée dans l'un ne reste pas
                            cv::Mat zm, tm, miroir, loin;
                            cv::flip(zone, zm, 1);
                            cv::flip(trous, tm, 1);
                            cv::flip(lama.remplir(zm, tm, 5), miroir, 1);
                            const int c2 = c * 4 / 3;
                            auto place2 = [c2](int milieu, int total) { return std::clamp(milieu - c2 / 2, 0, std::max(0, total - c2)); };
                            const cv::Rect g2 = cv::Rect(place2(cx, L), place2(cy, H), c2, c2) & cv::Rect(0, 0, L, H);
                            cv::Mat z2 = plein(g2).clone(), t2 = cv::Mat::zeros(g2.size(), CV_8U);
                            const cv::Rect co = g2 & cadre;
                            refait(co - cadre.tl()).copyTo(z2(co - g2.tl()));
                            reste(co - cadre.tl()).copyTo(t2(co - g2.tl()));
                            loin = lama.remplir(z2, t2, 5)(p + cadre.tl() - g2.tl());
                            const cv::Mat n1 = invente(pr), n2 = miroir(pr);
                            cv::Mat bas, haut, milieu;
                            cv::min(n1, n2, bas);
                            cv::max(n1, n2, haut);
                            cv::min(haut, loin, haut);
                            cv::max(bas, haut, milieu);
                            milieu.convertTo(part, CV_32FC3);
                        } else {
                            invente(pr).convertTo(part, CV_32FC3);
                        }
                        for (int y = 0; y < p.height; ++y) {
                            const cv::Vec3f *src = part.ptr<cv::Vec3f>(y);
                            cv::Vec3f *ds = somme.ptr<cv::Vec3f>(p.y + y) + p.x;
                            float *dp = poids.ptr<float>(p.y + y) + p.x;
                            const int by = std::min({y + 1, p.height - y, RECOUVRE});
                            for (int x = 0; x < p.width; ++x) {
                                const float k = float(by * std::min({x + 1, p.width - x, RECOUVRE}));
                                ds[x] += src[x] * k;
                                dp[x] += k;
                            }
                        }
                    }
                    for (int y = 0; y < reste.rows; ++y) {
                        const uint8_t *pm = reste.ptr<uint8_t>(y);
                        const cv::Vec3f *s = somme.ptr<cv::Vec3f>(y);
                        const float *k = poids.ptr<float>(y);
                        cv::Vec3b *d = refait.ptr<cv::Vec3b>(y);
                        for (int x = 0; x < reste.cols; ++x)
                            if (pm[x] && k[x] > 0)
                                for (int n = 0; n < 3; ++n)
                                    d[x][n] = cv::saturate_cast<uint8_t>(s[x][n] / k[x]);
                    }
                    cv::Mat oublie = (poids == 0) & reste; // bords oubliés par l'arrondi (aucun en principe)
                    if (cv::countNonZero(oublie) > 0) {
                        const cv::Mat invente = lama.remplir(refait, oublie);
                        invente.copyTo(refait, oublie);
                    }
                } catch (const Ort::Exception &e) {
                    std::printf("erreur calcul %s\n", e.what());
                    return 4;
                }
            }
            if (nouvelleCle && (parEndroit || !estFine(t))) // même teinte et même lumière que ce qui l'entoure
                raccorder(refait, reste, std::max(1.0, L / 1920.0));
            if (nouvelleCle && !cleF.empty()) { // invention d'ici fondue avec la précédente
                for (int y = 0; y < reste.rows; ++y) {
                    const uint8_t *pm = reste.ptr<uint8_t>(y);
                    const cv::Vec3f *k = cleF.ptr<cv::Vec3f>(y);
                    const float *w = cleP.ptr<float>(y);
                    cv::Vec3b *d = refait.ptr<cv::Vec3b>(y);
                    for (int x = 0; x < reste.cols; ++x)
                        if (pm[x])
                            for (int n = 0; n < 3; ++n)
                                d[x][n] = cv::saturate_cast<uint8_t>(w[x] * k[x][n] + (1 - w[x]) * d[x][n]);
                }
            }
            if (nouvelleCle) { // nouvelle image clé
                cle = refait.clone();
                tCle = t;
            }
            // recollé avec un bord adouci
            cv::Mat alpha;
            cv::dilate(m, alpha, noyauBord);
            alpha.convertTo(alpha, CV_32F, 1.0 / 255);
            cv::GaussianBlur(alpha, alpha, cv::Size(0, 0), 3);
            alpha = cv::min(alpha * 1.5, 1.0);
            cv::Mat a8;
            alpha.convertTo(a8, CV_8U, 255);
            const cv::Rect r = cv::boundingRect(a8);
            if (r.area() > 0) {
                cv::Mat rgba;
                cv::cvtColor(refait(r), rgba, cv::COLOR_BGR2RGBA);
                std::vector<cv::Mat> canaux;
                cv::split(rgba, canaux);
                canaux[3] = a8(r).clone();
                for (int c = 0; c < 3; ++c)
                    canaux[c].setTo(0, canaux[3] == 0);
                cv::merge(canaux, rgba);
                if (!ecr.ajouter(base + t, cv::Rect(r.x + cadre.x, r.y + cadre.y, r.width, r.height), rgba)) {
                    std::printf("erreur ecriture\n");
                    return 4;
                }
            }
            if (estFine(t))
                g_lettresExactes.insert(base + t);
            ++faites;
            progression(40.0 + 60.0 * faites / double(aFaire.size()));
        }
    }
    return finir();
}
