// pixane-ia detourer : calcule le masque (personne / reste) de chaque image d'une vidéo, avec ONNX Runtime (MIT) par
// la carte graphique (DirectML) ou le processeur. Modèles : MODNet (rapide, Apache-2.0) ou BiRefNet lite (contours
// précis, MIT).
//
// Usage : pixane-ia detourer <vidéo> <modèle.onnx> <sortie.masque> [processeur]
// Sortie standard : « materiel … », « progression <0-100> », puis « fini » ou « erreur … ».
//
// Fichier .masque (lu par le filtre pixane_detourage) :
//   « PXMASQ01 », largeur (u32), hauteur (u32), images par seconde (f64),
//   puis chaque masque compressé par zlib (largeur × hauteur octets, 255 = personne),
//   puis la table : début de chaque masque (u64) × nombre, puis la fin (u64) ;
//   et pour finir : position de la table (u64), nombre de masques (u32), « PXMASQ01 ».
// Masque n° i = image du fichier au temps i / ips.

#include "carte_ia.h"
#include "ia_detourage.h"

#include <onnxruntime_cxx_api.h>
#include <dml_provider_factory.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}
#include "hdr_image.h"

#include <zlib.h>

#include <dxgi1_4.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

std::string utf8(const std::wstring &texte)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, texte.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, texte.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

// Nom de la carte graphique utilisée par DirectML (la première, celle de l'écran principal).
std::string nomCarte()
{
    return carteia::utf8(carteia::utilisee().nom);
}

[[maybe_unused]] std::string nomPremiereCarte()
{
    IDXGIFactory1 *usine = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&usine))))
        return {};
    std::string nom;
    IDXGIAdapter1 *carte = nullptr;
    if (SUCCEEDED(usine->EnumAdapters1(0, &carte))) {
        DXGI_ADAPTER_DESC1 d{};
        carte->GetDesc1(&d);
        nom = utf8(d.Description);
        carte->Release();
    }
    usine->Release();
    return nom;
}

// Redimensionne un masque (bilinéaire).
void redimensionner(const float *src, int sl, int sh, std::vector<uint8_t> &dst, int dl, int dh, bool logits)
{
    dst.resize(size_t(dl) * dh);
    for (int y = 0; y < dh; ++y) {
        const double fy = std::clamp((y + 0.5) * sh / dh - 0.5, 0.0, sh - 1.0);
        const int y0 = int(fy), y1 = std::min(y0 + 1, sh - 1);
        const double ay = fy - y0;
        for (int x = 0; x < dl; ++x) {
            const double fx = std::clamp((x + 0.5) * sl / dl - 0.5, 0.0, sl - 1.0);
            const int x0 = int(fx), x1 = std::min(x0 + 1, sl - 1);
            const double ax = fx - x0;
            double v = (src[y0 * sl + x0] * (1 - ax) + src[y0 * sl + x1] * ax) * (1 - ay)
                       + (src[y1 * sl + x0] * (1 - ax) + src[y1 * sl + x1] * ax) * ay;
            if (logits)
                v = 1.0 / (1.0 + std::exp(-v));
            dst[size_t(y) * dl + x] = uint8_t(std::lround(std::clamp(v, 0.0, 1.0) * 255));
        }
    }
}

struct Ecrivain {
    std::ofstream f;
    std::vector<uint64_t> debuts;
    std::vector<uint8_t> tampon;

    bool ouvrir(const std::filesystem::path &chemin, uint32_t l, uint32_t h, double ips)
    {
        f.open(chemin, std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        f.write("PXMASQ01", 8);
        f.write(reinterpret_cast<const char *>(&l), 4);
        f.write(reinterpret_cast<const char *>(&h), 4);
        f.write(reinterpret_cast<const char *>(&ips), 8);
        return bool(f);
    }
    bool ajouter(const std::vector<uint8_t> &masque)
    {
        uLongf taille = compressBound(uLong(masque.size()));
        tampon.resize(taille);
        if (compress2(tampon.data(), &taille, masque.data(), uLong(masque.size()), 6) != Z_OK)
            return false;
        debuts.push_back(uint64_t(f.tellp()));
        f.write(reinterpret_cast<const char *>(tampon.data()), std::streamsize(taille));
        return bool(f);
    }
    bool finir()
    {
        const uint64_t fin = uint64_t(f.tellp());
        const uint64_t table = fin;
        for (uint64_t d : debuts)
            f.write(reinterpret_cast<const char *>(&d), 8);
        f.write(reinterpret_cast<const char *>(&fin), 8);
        const uint32_t n = uint32_t(debuts.size());
        f.write(reinterpret_cast<const char *>(&table), 8);
        f.write(reinterpret_cast<const char *>(&n), 4);
        f.write("PXMASQ01", 8);
        f.close();
        return !f.fail();
    }
};

} // namespace

int detourer(int argc, wchar_t **argv)
{
    if (argc < 5) {
        std::fprintf(stderr, "Usage : pixane-ia detourer <video> <modele.onnx> <sortie.masque> [processeur]\n");
        return 1;
    }
    const std::filesystem::path video = argv[2], modele = argv[3], sortie = argv[4];
    const bool processeur = argc > 5 && std::wstring(argv[5]) == L"processeur";
    // BiRefNet : image carrée de 1024, sortie en « logits » ; MODNet : petit côté 512, sortie de 0 à 1
    const bool birefnet = modele.filename().wstring().find(L"birefnet") != std::wstring::npos;

    // --- vidéo
    AVFormatContext *fmt = nullptr;
    if (avformat_open_input(&fmt, utf8(video.wstring()).c_str(), nullptr, nullptr) < 0
        || avformat_find_stream_info(fmt, nullptr) < 0) {
        std::printf("erreur video\n");
        return 2;
    }
    const int flux = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (flux < 0) {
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
    AVRational r = st->avg_frame_rate.num > 0 ? st->avg_frame_rate : st->r_frame_rate;
    const double ips = r.num > 0 && r.den > 0 ? av_q2d(r) : 25.0;
    double duree = st->duration != AV_NOPTS_VALUE ? st->duration * av_q2d(st->time_base)
                                                  : fmt->duration / double(AV_TIME_BASE);
    const int total = std::max(1, int(std::lround(duree * ips)));
    const int L = dec->width, H = dec->height;
    if (L <= 0 || H <= 0) {
        std::printf("erreur video\n");
        return 2;
    }

    // taille donnée au modèle, taille du masque enregistré (proportions de la vidéo, 1024 au plus)
    int le, he;
    if (birefnet) {
        le = he = 1024;
    } else {
        const double k = 512.0 / std::min(L, H);
        le = std::max(32, int(std::lround(L * k / 32)) * 32);
        he = std::max(32, int(std::lround(H * k / 32)) * 32);
    }
    const double km = std::min(1.0, 1024.0 / std::max(L, H));
    const int lm = std::max(16, int(std::lround(L * km))), hm = std::max(16, int(std::lround(H * km)));

    // --- modèle
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    Ort::SessionOptions options;
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    bool carte = false;
    if (!processeur && !carteia::processeur()) {
        options.DisableMemPattern();
        options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
        try {
            Ort::ThrowOnError(OrtSessionOptionsAppendExecutionProvider_DML(options, carteia::indexDirectML()));
            carte = true;
        } catch (const Ort::Exception &) {
            carte = false;
        }
    }
    std::unique_ptr<Ort::Session> session;
    try {
        session = std::make_unique<Ort::Session>(env, modele.wstring().c_str(), options);
    } catch (const Ort::Exception &e) {
        if (!carte) {
            std::printf("erreur modele %s\n", e.what());
            return 3;
        }
        // la carte n'a pas pu charger le modèle : processeur
        Ort::SessionOptions cpu;
        cpu.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        carte = false;
        try {
            session = std::make_unique<Ort::Session>(env, modele.wstring().c_str(), cpu);
        } catch (const Ort::Exception &e2) {
            std::printf("erreur modele %s\n", e2.what());
            return 3;
        }
    }
    if (carte)
        std::printf("materiel carte %s\n", nomCarte().c_str());
    else
        std::printf("materiel processeur\n");

    Ort::AllocatorWithDefaultOptions alloc;
    const std::string nomEntree = session->GetInputNameAllocated(0, alloc).get();
    const std::string nomSortie = session->GetOutputNameAllocated(0, alloc).get();
    // modèle en demi-précision (float16) : moitié moins de mémoire sur la carte, plus rapide
    const bool demi = session->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetElementType()
                      == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16;
    std::vector<Ort::Float16_t> tenseurDemi;
    std::vector<float> sortieFloat;
    const char *entrees[] = {nomEntree.c_str()};
    const char *sorties[] = {nomSortie.c_str()};
    const float moyenne[3] = {birefnet ? 0.485f : 0.5f, birefnet ? 0.456f : 0.5f, birefnet ? 0.406f : 0.5f};
    const float ecart[3] = {birefnet ? 0.229f : 0.5f, birefnet ? 0.224f : 0.5f, birefnet ? 0.225f : 0.5f};
    std::vector<float> tenseur(size_t(3) * le * he);
    const std::array<int64_t, 4> forme{1, 3, he, le};
    Ort::MemoryInfo memoire = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    SwsContext *sws = nullptr;
    std::vector<uint8_t> rgb(size_t(3) * le * he);
    std::vector<uint8_t> masque, precedent;

    const std::filesystem::path partiel = sortie.wstring() + L".part";
    Ecrivain ecr;
    if (!ecr.ouvrir(partiel, uint32_t(lm), uint32_t(hm), ips)) {
        std::printf("erreur ecriture\n");
        return 4;
    }

    AVPacket *paquet = av_packet_alloc();
    AVFrame *image = av_frame_alloc();
    int dernierPourcent = -1;
    bool echec = false;
    auto traiter = [&](AVFrame *im) -> bool {
        // numéro de l'image d'après son temps (les images manquantes reprennent le masque d'avant)
        int64_t pts = im->best_effort_timestamp != AV_NOPTS_VALUE ? im->best_effort_timestamp : im->pts;
        int numero = int(ecr.debuts.size());
        if (pts != AV_NOPTS_VALUE) {
            const int64_t depart = st->start_time != AV_NOPTS_VALUE ? st->start_time : 0;
            numero = int(std::lround((pts - depart) * av_q2d(st->time_base) * ips));
        }
        if (numero < int(ecr.debuts.size()))
            return true; // image en double
        sws = sws_getCachedContext(sws, im->width, im->height, AVPixelFormat(im->format), le, he, AV_PIX_FMT_RGB24,
                                   SWS_BILINEAR, nullptr, nullptr, nullptr);
        uint8_t *dst[1] = {rgb.data()};
        int pas[1] = {3 * le};
        if (!hdrVersNormal(im, rgb.data(), 3 * le, le, he, false, SWS_BILINEAR))
            sws_scale(sws, im->data, im->linesize, 0, im->height, dst, pas);
        const size_t plan = size_t(le) * he;
        for (size_t i = 0; i < plan; ++i)
            for (int c = 0; c < 3; ++c)
                tenseur[c * plan + i] = (rgb[i * 3 + c] / 255.0f - moyenne[c]) / ecart[c];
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
        std::vector<Ort::Value> res;
        try {
            res = session->Run(Ort::RunOptions{nullptr}, entrees, &entree, 1, sorties, 1);
        } catch (const Ort::Exception &e) {
            std::printf("erreur calcul %s\n", e.what());
            return false;
        }
        const auto info = res[0].GetTensorTypeAndShapeInfo();
        const auto dims = info.GetShape();
        const int sh = int(dims.size() >= 2 ? dims[dims.size() - 2] : he);
        const int sl = int(dims.size() >= 1 ? dims[dims.size() - 1] : le);
        const float *valeurs = nullptr;
        if (info.GetElementType() == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16) {
            const Ort::Float16_t *v = res[0].GetTensorData<Ort::Float16_t>();
            sortieFloat.resize(size_t(sl) * sh);
            for (size_t i = 0; i < sortieFloat.size(); ++i)
                sortieFloat[i] = v[i].ToFloat();
            valeurs = sortieFloat.data();
        } else {
            valeurs = res[0].GetTensorData<float>();
        }
        redimensionner(valeurs, sl, sh, masque, lm, hm, birefnet);
        while (int(ecr.debuts.size()) < numero) // trou : répéter le masque précédent (ou celui-ci)
            if (!ecr.ajouter(precedent.empty() ? masque : precedent))
                return false;
        if (!ecr.ajouter(masque))
            return false;
        precedent = masque;
        const int pourcent = std::min(99, int(100.0 * ecr.debuts.size() / total));
        if (pourcent != dernierPourcent) {
            dernierPourcent = pourcent;
            std::printf("progression %d\n", pourcent);
        }
        return true;
    };
    while (!echec && av_read_frame(fmt, paquet) >= 0) {
        if (paquet->stream_index == flux && avcodec_send_packet(dec, paquet) >= 0)
            while (!echec && avcodec_receive_frame(dec, image) >= 0)
                echec = !traiter(image);
        av_packet_unref(paquet);
    }
    avcodec_send_packet(dec, nullptr); // images restées dans le décodeur
    while (!echec && avcodec_receive_frame(dec, image) >= 0)
        echec = !traiter(image);
    av_frame_free(&image);
    av_packet_free(&paquet);
    sws_freeContext(sws);
    avcodec_free_context(&dec);
    avformat_close_input(&fmt);

    if (echec || ecr.debuts.empty() || !ecr.finir()) {
        ecr.f.close();
        std::filesystem::remove(partiel);
        if (!echec)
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
    std::printf("progression 100\nfini\n");
    return 0;
}
