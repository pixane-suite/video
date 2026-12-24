// pixane-ia cadrer : trouve où est le sujet dans une vidéo (ou une image), quelques fois par seconde, pour le
// recadrage automatique (format vertical ou carré). Le sujet = les personnes (MODNet, ONNX Runtime par la carte
// graphique ou le processeur) ; sans personne : ce qui bouge et ce qui est détaillé, plutôt vers le centre.
//
// Usage : pixane-ia cadrer <vidéo> <modnet.onnx> <sortie.txt> [processeur]
// Sortie standard : « progression <0-100> », puis « fini » ou « erreur … ».
// Fichier de sortie : une ligne par instant : « temps(s) x y personne » ; x, y = centre du sujet (0 à 1 de la
// largeur / hauteur), personne = part de l'image occupée par des personnes (0 : pas de personne). Changement de plan
// (image très différente de la précédente) : une ligne « coupe temps(s) », et le sujet est cherché tout de suite.

#include "carte_ia.h"
#include "ia_cadrage.h"

#include <onnxruntime_cxx_api.h>
#include <dml_provider_factory.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}
#include "hdr_image.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

std::string versUtf8(const std::wstring &texte)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, texte.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, texte.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

} // namespace

int cadrer(int argc, wchar_t **argv)
{
    if (argc < 5) {
        std::fprintf(stderr, "Usage : pixane-ia cadrer <video> <modnet.onnx> <sortie.txt> [processeur]\n");
        return 1;
    }
    const std::filesystem::path video = argv[2], modele = argv[3], sortie = argv[4];
    const bool processeur = argc > 5 && std::wstring(argv[5]) == L"processeur";

    AVFormatContext *fmt = nullptr;
    if (avformat_open_input(&fmt, versUtf8(video.wstring()).c_str(), nullptr, nullptr) < 0
        || avformat_find_stream_info(fmt, nullptr) < 0) {
        std::printf("erreur video\n");
        return 2;
    }
    const int flux = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (flux < 0) {
        avformat_close_input(&fmt);
        std::printf("erreur video\n");
        return 2;
    }
    AVStream *st = fmt->streams[flux];
    const AVCodec *codec = avcodec_find_decoder(st->codecpar->codec_id);
    AVCodecContext *dec = codec ? avcodec_alloc_context3(codec) : nullptr;
    if (!dec || avcodec_parameters_to_context(dec, st->codecpar) < 0) {
        std::printf("erreur video\n");
        return 2;
    }
    dec->thread_count = 0;
    if (avcodec_open2(dec, codec, nullptr) < 0) {
        std::printf("erreur video\n");
        return 2;
    }
    double duree = st->duration != AV_NOPTS_VALUE ? st->duration * av_q2d(st->time_base)
                                                  : fmt->duration / double(AV_TIME_BASE);
    if (!(duree > 0))
        duree = 1;
    const int L = dec->width, H = dec->height;
    if (L <= 0 || H <= 0) {
        std::printf("erreur video\n");
        return 2;
    }
    // MODNet : petit côté 256 (assez pour trouver où sont les personnes), multiple de 32
    const double k = 256.0 / std::min(L, H);
    const int le = std::max(32, int(std::lround(L * k / 32)) * 32), he = std::max(32, int(std::lround(H * k / 32)) * 32);

    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    std::unique_ptr<Ort::Session> session;
    auto creer = [&](bool carte) {
        Ort::SessionOptions options;
        options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        if (carte) {
            options.DisableMemPattern();
            options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
            Ort::ThrowOnError(OrtSessionOptionsAppendExecutionProvider_DML(options, carteia::indexDirectML()));
        }
        session = std::make_unique<Ort::Session>(env, modele.wstring().c_str(), options);
    };
    try {
        creer(!processeur && !carteia::processeur());
    } catch (const Ort::Exception &) {
        try {
            creer(false);
        } catch (const Ort::Exception &e) {
            session.reset(); // pas de modèle : ce qui bouge et le détail seulement
            std::printf("modele absent %s\n", e.what());
        }
    }
    Ort::AllocatorWithDefaultOptions alloc;
    std::string nomEntree, nomSortie;
    bool demi = false;
    if (session) {
        nomEntree = session->GetInputNameAllocated(0, alloc).get();
        nomSortie = session->GetOutputNameAllocated(0, alloc).get();
        demi = session->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetElementType()
               == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16;
    }
    std::vector<float> tenseur(size_t(3) * le * he);
    std::vector<Ort::Float16_t> tenseurDemi;
    const std::array<int64_t, 4> forme{1, 3, he, le};
    Ort::MemoryInfo memoire = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    SwsContext *sws = nullptr, *swsPetit = nullptr;
    constexpr int PL = 64, PH = 36; // vignette grise de chaque image : changements de plan
    std::vector<uint8_t> petit(size_t(PL) * PH), petitAvant;
    std::vector<uint8_t> rgb(size_t(3) * le * he), gris(size_t(le) * he), grisAvant;
    std::ofstream out(sortie, std::ios::trunc);
    if (!out) {
        std::printf("erreur ecriture\n");
        return 4;
    }
    const double pas = 0.25; // 4 fois par seconde
    double prochain = -1;
    int dernier = -1;
    bool echec = false;

    auto traiter = [&](AVFrame *im) -> bool {
        int64_t pts = im->best_effort_timestamp != AV_NOPTS_VALUE ? im->best_effort_timestamp : im->pts;
        const int64_t depart = st->start_time != AV_NOPTS_VALUE ? st->start_time : 0;
        const double t = pts != AV_NOPTS_VALUE ? (pts - depart) * av_q2d(st->time_base) : std::max(0.0, prochain);
        {
            swsPetit = sws_getCachedContext(swsPetit, im->width, im->height, AVPixelFormat(im->format), PL, PH,
                                            AV_PIX_FMT_GRAY8, SWS_AREA, nullptr, nullptr, nullptr);
            uint8_t *d[1] = {petit.data()};
            int l[1] = {PL};
            sws_scale(swsPetit, im->data, im->linesize, 0, im->height, d, l);
            bool coupe = false;
            if (!petitAvant.empty()) {
                // écart moyen, et part des points très changés : un plan qui change, pas un mouvement
                long somme = 0;
                int forts = 0;
                for (size_t i = 0; i < petit.size(); ++i) {
                    const int e = std::abs(int(petit[i]) - int(petitAvant[i]));
                    somme += e;
                    forts += e > 40;
                }
                coupe = somme / double(petit.size()) > 28 && forts > int(petit.size()) / 3;
            }
            petitAvant = petit;
            if (coupe && t > 0.05) {
                char l2[48];
                std::snprintf(l2, sizeof l2, "coupe %.3f\n", t);
                out << l2;
                prochain = t; // le nouveau plan : sujet cherché tout de suite
                grisAvant.clear();
            }
        }
        if (t + 1e-6 < prochain)
            return true;
        prochain = (prochain < 0 ? 0 : prochain) + pas;
        while (prochain <= t)
            prochain += pas;
        sws = sws_getCachedContext(sws, im->width, im->height, AVPixelFormat(im->format), le, he, AV_PIX_FMT_RGB24,
                                   SWS_BILINEAR, nullptr, nullptr, nullptr);
        uint8_t *dst[1] = {rgb.data()};
        int lignes[1] = {3 * le};
        if (!hdrVersNormal(im, rgb.data(), 3 * le, le, he, false, SWS_BILINEAR))
            sws_scale(sws, im->data, im->linesize, 0, im->height, dst, lignes);
        const size_t plan = size_t(le) * he;
        for (size_t i = 0; i < plan; ++i)
            gris[i] = uint8_t((77 * rgb[i * 3] + 150 * rgb[i * 3 + 1] + 29 * rgb[i * 3 + 2]) >> 8);

        // 1. personnes
        double sx = 0, sy = 0, sp = 0;
        if (session) {
            for (size_t i = 0; i < plan; ++i)
                for (int c = 0; c < 3; ++c)
                    tenseur[c * plan + i] = (rgb[i * 3 + c] / 255.0f - 0.5f) / 0.5f;
            Ort::Value entree{nullptr};
            if (demi) {
                tenseurDemi.resize(tenseur.size());
                for (size_t i = 0; i < tenseur.size(); ++i)
                    tenseurDemi[i] = Ort::Float16_t(tenseur[i]);
                entree = Ort::Value::CreateTensor<Ort::Float16_t>(memoire, tenseurDemi.data(), tenseurDemi.size(),
                                                                  forme.data(), 4);
            } else {
                entree = Ort::Value::CreateTensor<float>(memoire, tenseur.data(), tenseur.size(), forme.data(), 4);
            }
            const char *entrees[] = {nomEntree.c_str()};
            const char *sorties[] = {nomSortie.c_str()};
            try {
                auto res = session->Run(Ort::RunOptions{nullptr}, entrees, &entree, 1, sorties, 1);
                const auto info = res[0].GetTensorTypeAndShapeInfo();
                const auto dims = info.GetShape();
                const int mh = int(dims.size() >= 2 ? dims[dims.size() - 2] : he);
                const int ml = int(dims.size() >= 1 ? dims[dims.size() - 1] : le);
                const bool f16 = info.GetElementType() == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16;
                const float *v32 = f16 ? nullptr : res[0].GetTensorData<float>();
                const Ort::Float16_t *v16 = f16 ? res[0].GetTensorData<Ort::Float16_t>() : nullptr;
                // centre des personnes : le haut du corps compte plus (le visage doit rester dans l'image)
                for (int y = 0; y < mh; ++y)
                    for (int x = 0; x < ml; ++x) {
                        const size_t i = size_t(y) * ml + x;
                        const double a = f16 ? v16[i].ToFloat() : v32[i];
                        if (a < 0.5)
                            continue;
                        const double w = a * (1.6 - double(y) / mh);
                        sx += w * (x + 0.5) / ml;
                        sy += w * (y + 0.5) / mh;
                        sp += w;
                    }
                const double part = sp / (double(ml) * mh);
                if (part < 0.004) // quelques points : pas une personne
                    sp = 0;
            } catch (const Ort::Exception &e) {
                std::printf("erreur calcul %s\n", e.what());
                return false;
            }
        }
        double cx, cy, personne = 0;
        if (sp > 0) {
            cx = sx / sp;
            cy = sy / sp;
            personne = sp / (double(le) * he);
        } else {
            // 2. sans personne : ce qui bouge (différence avec l'instant d'avant) et le détail, centre favorisé
            double wx = 0, wy = 0, w = 0;
            for (int y = 1; y < he - 1; ++y)
                for (int x = 1; x < le - 1; ++x) {
                    const size_t i = size_t(y) * le + x;
                    double e = std::abs(int(gris[i + 1]) - int(gris[i - 1])) + std::abs(int(gris[i + le]) - int(gris[i - le]));
                    if (!grisAvant.empty())
                        e += 3.0 * std::abs(int(gris[i]) - int(grisAvant[i]));
                    const double dx = (x + 0.5) / le - 0.5, dy = (y + 0.5) / he - 0.5;
                    e *= std::exp(-(dx * dx + dy * dy) * 4);
                    wx += e * (x + 0.5) / le;
                    wy += e * (y + 0.5) / he;
                    w += e;
                }
            cx = w > 0 ? wx / w : 0.5;
            cy = w > 0 ? wy / w : 0.5;
        }
        grisAvant = gris;
        char ligne[96];
        std::snprintf(ligne, sizeof ligne, "%.3f %.4f %.4f %.4f\n", t, cx, cy, personne);
        out << ligne;
        const int pourcent = std::min(99, int(100 * t / duree));
        if (pourcent != dernier) {
            dernier = pourcent;
            std::printf("progression %d\n", pourcent);
        }
        return true;
    };
    AVPacket *paquet = av_packet_alloc();
    AVFrame *image = av_frame_alloc();
    while (!echec && av_read_frame(fmt, paquet) >= 0) {
        if (paquet->stream_index == flux && avcodec_send_packet(dec, paquet) >= 0)
            while (!echec && avcodec_receive_frame(dec, image) >= 0)
                echec = !traiter(image);
        av_packet_unref(paquet);
    }
    avcodec_send_packet(dec, nullptr);
    while (!echec && avcodec_receive_frame(dec, image) >= 0)
        echec = !traiter(image);
    av_frame_free(&image);
    av_packet_free(&paquet);
    sws_freeContext(sws);
    sws_freeContext(swsPetit);
    avcodec_free_context(&dec);
    avformat_close_input(&fmt);
    out.close();
    if (echec || !out) {
        std::error_code ec;
        std::filesystem::remove(sortie, ec);
        return 4;
    }
    std::printf("progression 100\nfini\n");
    return 0;
}
