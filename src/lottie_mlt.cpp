// Lecteur MLT « pixane_lottie » : animations Lottie (.json exporté par Bodymovin, LottieFiles…) dessinées par ThorVG
// (MIT) à la taille demandée, fond transparent. Branché sur les fichiers .json / .lottie par le loader.dict de MLT.
#include "lottie_mlt.h"

#include <framework/mlt.h>
#include <thorvg-1/thorvg.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

struct Lottie {
    std::unique_ptr<tvg::Animation> animation;
    std::unique_ptr<tvg::SwCanvas> toile;
    std::vector<char> donnees; // le fichier (ThorVG lit depuis la mémoire : chemins accentués compris)
    float largeur = 0, hauteur = 0, images = 0, duree = 0;
    std::mutex verrou;
    ~Lottie()
    {
        toile.reset(); // avant l'animation (l'image lui appartient)
        animation.reset();
    }
};

bool lireFichier(const char *chemin, std::vector<char> &d)
{
    FILE *f = nullptr;
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, chemin, -1, nullptr, 0);
    std::wstring w(size_t(std::max(0, n)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, chemin, -1, w.data(), n);
    f = _wfopen(w.c_str(), L"rb");
#else
    f = std::fopen(chemin, "rb");
#endif
    if (!f)
        return false;
    char tampon[65536];
    size_t lu;
    while ((lu = std::fread(tampon, 1, sizeof tampon, f)) > 0)
        d.insert(d.end(), tampon, tampon + lu);
    std::fclose(f);
    return !d.empty();
}

void initialiser()
{
    static std::once_flag fait;
    std::call_once(fait, [] { tvg::Initializer::init(0); });
}

int lottieImage(mlt_frame frame, uint8_t **buffer, mlt_image_format *format, int *width, int *height, int)
{
    auto producer = static_cast<mlt_producer>(mlt_frame_pop_service(frame));
    auto *l = static_cast<Lottie *>(mlt_properties_get_data(MLT_PRODUCER_PROPERTIES(producer), "pixane.lottie", nullptr));
    mlt_profile profil = mlt_service_profile(MLT_PRODUCER_SERVICE(producer));
    int w = *width > 0 ? *width : profil->width, h = *height > 0 ? *height : profil->height;
    w = std::max(2, w);
    h = std::max(2, h);
    const int taille = w * h * 4;
    auto *image = static_cast<uint8_t *>(mlt_pool_alloc(taille));
    std::memset(image, 0, size_t(taille));
    if (l) {
        std::lock_guard<std::mutex> garde(l->verrou);
        const double ips = mlt_profile_fps(profil);
        const double t = double(mlt_frame_get_position(frame)) / (ips > 0 ? ips : 25);
        float no = 0;
        if (l->images > 1 && l->duree > 0) {
            no = float(t * l->images / l->duree);
            if (mlt_properties_get_int(MLT_PRODUCER_PROPERTIES(producer), "boucle"))
                no = std::fmod(no, l->images);
            no = std::clamp(no, 0.0f, l->images - 1);
        }
        l->animation->frame(no);
        tvg::Picture *image_l = l->animation->picture();
        // l'animation entière dans l'image, proportions gardées, centrée
        const float s = std::min(w / l->largeur, h / l->hauteur);
        image_l->size(l->largeur * s, l->hauteur * s);
        image_l->translate((w - l->largeur * s) / 2, (h - l->hauteur * s) / 2);
        l->toile->target(reinterpret_cast<uint32_t *>(image), uint32_t(w), uint32_t(w), uint32_t(h), tvg::ColorSpace::ABGR8888S);
        l->toile->update();
        l->toile->draw(true);
        l->toile->sync();
    }
    mlt_frame_set_image(frame, image, taille, mlt_pool_release);
    *buffer = image;
    *format = mlt_image_rgba;
    *width = w;
    *height = h;
    return 0;
}

int lottieTrame(mlt_producer producer, mlt_frame_ptr frame, int)
{
    *frame = mlt_frame_init(MLT_PRODUCER_SERVICE(producer));
    if (!*frame)
        return 1;
    mlt_properties fp = MLT_FRAME_PROPERTIES(*frame);
    mlt_frame_set_position(*frame, mlt_producer_position(producer));
    mlt_profile profil = mlt_service_profile(MLT_PRODUCER_SERVICE(producer));
    mlt_properties_set_int(fp, "progressive", 1);
    mlt_properties_set_double(fp, "aspect_ratio", mlt_profile_sar(profil));
    mlt_properties_set_int(fp, "meta.media.width", profil->width);
    mlt_properties_set_int(fp, "meta.media.height", profil->height);
    mlt_properties_set_int(fp, "test_audio", 1); // pas de son
    mlt_frame_push_service(*frame, producer);
    mlt_frame_push_get_image(*frame, lottieImage);
    mlt_producer_prepare_next(producer);
    return 0;
}

void lottieFermer(mlt_producer producer)
{
    producer->close = nullptr;
    mlt_producer_close(producer);
    std::free(producer);
}

void detruire(void *p)
{
    delete static_cast<Lottie *>(p);
}

} // namespace

mlt_producer lottieInit(mlt_profile profile, mlt_service_type, const char *, const void *arg)
{
    const char *chemin = static_cast<const char *>(arg);
    if (!chemin || !*chemin)
        return nullptr;
    initialiser();
    auto l = std::make_unique<Lottie>();
    if (!lireFichier(chemin, l->donnees))
        return nullptr;
    l->animation.reset(tvg::Animation::gen());
    tvg::Picture *p = l->animation->picture();
    if (p->load(l->donnees.data(), uint32_t(l->donnees.size()), "lottie+json", nullptr, true) != tvg::Result::Success
        && p->load(l->donnees.data(), uint32_t(l->donnees.size()), "lottie", nullptr, true) != tvg::Result::Success)
        return nullptr;
    p->size(&l->largeur, &l->hauteur);
    l->images = l->animation->totalFrame();
    l->duree = l->animation->duration();
    if (l->largeur <= 0 || l->hauteur <= 0)
        return nullptr;
    l->toile.reset(tvg::SwCanvas::gen());
    if (!l->toile || l->toile->add(p) != tvg::Result::Success)
        return nullptr;
    mlt_producer producer = static_cast<mlt_producer>(std::calloc(1, sizeof(struct mlt_producer_s)));
    if (!producer || mlt_producer_init(producer, nullptr) != 0) {
        std::free(producer);
        return nullptr;
    }
    producer->get_frame = lottieTrame;
    producer->close = reinterpret_cast<mlt_destructor>(lottieFermer);
    mlt_properties pp = MLT_PRODUCER_PROPERTIES(producer);
    const double ips = mlt_profile_fps(profile) > 0 ? mlt_profile_fps(profile) : 25;
    // une animation fixe (une seule image) dure 5 s, comme une photo
    const int longueur = std::max(1, int(std::lround((l->images > 1 && l->duree > 0 ? l->duree : 5.0) * ips)));
    mlt_properties_set(pp, "resource", chemin);
    mlt_properties_set_int(pp, "length", longueur);
    mlt_properties_set_int(pp, "out", longueur - 1);
    mlt_properties_set_int(pp, "seekable", 1);
    mlt_properties_set_int(pp, "meta.media.nb_streams", 1);
    mlt_properties_set(pp, "meta.media.0.stream.type", "video");
    mlt_properties_set(pp, "meta.media.0.codec.name", "lottie");
    mlt_properties_set_int(pp, "meta.media.width", int(std::lround(l->largeur)));
    mlt_properties_set_int(pp, "meta.media.height", int(std::lround(l->hauteur)));
    mlt_properties_set_int(pp, "meta.media.0.codec.width", int(std::lround(l->largeur)));
    mlt_properties_set_int(pp, "meta.media.0.codec.height", int(std::lround(l->hauteur)));
    if (l->duree > 0 && l->images > 1)
        mlt_properties_set_double(pp, "meta.media.0.stream.frame_rate", l->images / l->duree);
    mlt_properties_set_double(pp, "meta.media.sample_aspect_num", 1);
    mlt_properties_set_double(pp, "meta.media.sample_aspect_den", 1);
    if (l->duree > 0 && l->images > 1) {
        mlt_properties_set_int(pp, "meta.media.frame_rate_num", int(std::lround(l->images / l->duree * 1000)));
        mlt_properties_set_int(pp, "meta.media.frame_rate_den", 1000);
    }
    mlt_properties_set_data(pp, "pixane.lottie", l.release(), 0, detruire, nullptr);
    return producer;
}

bool estLottie(const char *chemin)
{
    // un .json n'est une animation Lottie que s'il en a les marques (« v », « fr », « layers »)
    std::vector<char> d;
    if (!lireFichier(chemin, d))
        return false;
    const std::string debut(d.data(), std::min<size_t>(d.size(), 4096));
    return debut.find("\"layers\"") != std::string::npos || (debut.find("\"fr\"") != std::string::npos && debut.find("\"ip\"") != std::string::npos);
}
