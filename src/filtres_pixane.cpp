#include "filtres_pixane.h"
#include "lottie_mlt.h"

#include "couleurs_calcul.h"
#include "effets_image.h"
#include "hdr_etendre.h"
#include "hdr_normal.h"
#include "image_calcul.h"
#include "particules.h"
#include "son_calcul.h"
#include "hote_son.h"

#include "visu_dessin.h"

#include <Mlt.h>
extern "C" {
#include <framework/mlt_luma_map.h>
}

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <sstream>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <emmintrin.h>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <zlib.h>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

// Image RGBA réduite sur tous les cœurs : moitiés par moyennes de 2 × 2 (couleurs pondérées par l'opacité : pas de
// halo), puis bilinéaire jusqu'à la taille voulue. Remplace la réduction de MLT (swscale, un seul cœur), qui rendait
// l'export d'une vidéo 4K en 1080 deux fois plus lent qu'en 4K (chrypox, 06/12/2026).
std::vector<uint8_t> reduireRgba(const uint8_t *src, int sw, int sh, int dw, int dh)
{
    std::vector<uint8_t> moitie;
    while (sw >= 2 * dw && sh >= 2 * dh && sw >= 4 && sh >= 4) {
        const int nw = sw / 2, nh = sh / 2;
        std::vector<uint8_t> n(size_t(nw) * nh * 4);
        image::parLignes(nh, size_t(nw) * nh, [&](int ya, int yb) {
            for (int y = ya; y < yb; ++y) {
                const uint8_t *a = src + size_t(2 * y) * sw * 4, *b = a + size_t(sw) * 4;
                uint8_t *o = n.data() + size_t(y) * nw * 4;
                for (int x = 0; x < nw; ++x, a += 8, b += 8, o += 4) {
                    const int al = a[3] + a[7] + b[3] + b[7];
                    if (al == 4 * 255) {
                        for (int c = 0; c < 3; ++c)
                            o[c] = uint8_t((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) >> 2);
                    } else if (al > 0) {
                        for (int c = 0; c < 3; ++c)
                            o[c] = uint8_t((a[c] * a[3] + a[c + 4] * a[7] + b[c] * b[3] + b[c + 4] * b[7] + al / 2) / al);
                    } else {
                        o[0] = o[1] = o[2] = 0;
                    }
                    o[3] = uint8_t((al + 2) >> 2);
                }
            }
        });
        moitie.swap(n);
        src = moitie.data();
        sw = nw;
        sh = nh;
    }
    if (sw == dw && sh == dh)
        return moitie.empty() ? std::vector<uint8_t>(src, src + size_t(sw) * sh * 4) : std::move(moitie);
    std::vector<uint8_t> r(size_t(dw) * dh * 4);
    const double kx = double(sw) / dw, ky = double(sh) / dh;
    image::parLignes(dh, size_t(dw) * dh, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y) {
            const double v = std::clamp((y + 0.5) * ky - 0.5, 0.0, sh - 1.0);
            const int y0 = int(v), y1 = std::min(y0 + 1, sh - 1);
            const int fy = int((v - y0) * 256);
            uint8_t *o = r.data() + size_t(y) * dw * 4;
            for (int x = 0; x < dw; ++x, o += 4) {
                const double u = std::clamp((x + 0.5) * kx - 0.5, 0.0, sw - 1.0);
                const int x0 = int(u), x1 = std::min(x0 + 1, sw - 1);
                const int fx = int((u - x0) * 256);
                const uint8_t *p00 = src + (size_t(y0) * sw + x0) * 4, *p01 = src + (size_t(y0) * sw + x1) * 4,
                              *p10 = src + (size_t(y1) * sw + x0) * 4, *p11 = src + (size_t(y1) * sw + x1) * 4;
                const int w00 = (256 - fx) * (256 - fy), w01 = fx * (256 - fy), w10 = (256 - fx) * fy, w11 = fx * fy;
                const int a00 = p00[3] * w00, a01 = p01[3] * w01, a10 = p10[3] * w10, a11 = p11[3] * w11;
                const int as = a00 + a01 + a10 + a11;
                if (as == 0) {
                    std::memset(o, 0, 4);
                    continue;
                }
                for (int c = 0; c < 3; ++c)
                    o[c] = uint8_t((int64_t(p00[c]) * a00 + int64_t(p01[c]) * a01 + int64_t(p10[c]) * a10
                                    + int64_t(p11[c]) * a11 + as / 2) / as);
                o[3] = uint8_t((as + 32768) >> 16);
            }
        }
    });
    return r;
}

// ---------- vidéo HDR avec effets, fondus ou transitions (exportation HDR seulement) ------------------------------------
// L'image passe d'un filtre à l'autre en « image de travail » (hdr_normal.h) : RVBA, 4 entiers de 16 bits signés, dans un
// tampon rgba64 de MLT. Elle est reconnue à sa marque « color_trc » = TRC_TRAVAIL, que MLT transmet avec l'image (pistes
// et transitions imbriquées comprises). Un élément normal seul garde son calcul en 8 bits.
bool g_hdr = false;
bool g_dixBits = false; // exportation en 10 bits sans HDR
bool g_hlg = false;
float g_plafond = 495; // lumière la plus forte qu'un effet peut créer (255 = blanc normal) : 1000 nits
constexpr int TRC_TRAVAIL = 1000;
constexpr int TRAVAIL = CourbesHdr::TRAVAIL;

bool trcHdr(int c) { return c == mlt_color_trc_smpte2084 || c == mlt_color_trc_arib_std_b67 || c == TRC_TRAVAIL; }

// Image à calculer en lumières HDR ? Une vidéo HDR, ou une image dont on ne sait rien encore (transition, élément
// fusionné) ; pas un titre, une photo ou une vidéo normale.
bool peutEtreHdr(mlt_frame trame)
{
    if (!g_hdr)
        return false;
    mlt_properties p = MLT_FRAME_PROPERTIES(trame);
    return trcHdr(mlt_properties_get_int(p, "color_trc")) || mlt_properties_get_int(p, "pixane.melee")
           || !mlt_properties_get(p, "pixane.fusion");
}

// Image de travail d'une trame, modifiable ; nul si elle ne peut pas être lue
int16_t *lireTravail(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *l, int *h)
{
    *format = mlt_image_rgba64;
    if (mlt_frame_get_image(trame, image, format, l, h, 1) || !*image || *format != mlt_image_rgba64)
        return nullptr;
    mlt_properties p = MLT_FRAME_PROPERTIES(trame);
    const int trc = mlt_properties_get_int(p, "color_trc");
    auto *s = reinterpret_cast<uint16_t *>(*image);
    auto *d = reinterpret_cast<int16_t *>(*image);
    if (trc != TRC_TRAVAIL) {
        const int L = *l;
        image::parLignes(*h, size_t(L) * *h, [&](int a, int b) {
            const size_t debut = size_t(a) * L * 4, n = size_t(b - a) * L;
            if (trcHdr(trc)) {
                CourbesHdr::lui().versTravail(s + debut, d + debut, n, trc == mlt_color_trc_arib_std_b67);
            } else { // image normale : même courbe, il suffit de changer d'échelle
                const float k = TRAVAIL / (mlt_properties_get(p, "color_trc") ? CourbesHdr::BLANC_SWS : 65535.f); // vidéo ou image
                for (size_t i = debut; i < debut + n * 4; ++i)
                    d[i] = int16_t(std::min(float(TRAVAIL), s[i] * k + 0.5f));
            }
        });
        mlt_properties_set_int(p, "color_trc", TRC_TRAVAIL);
    }
    return d;
}

// La même en « float » (255 = blanc normal, opacité 0 à 255), pour les effets
class ImageFine
{
public:
    ImageFine(const int16_t *s, int l, int h) : m_l(l), m_h(h), m_px(static_cast<float *>(mlt_pool_alloc(int(size_t(l) * h * 16))))
    {
        parValeurs([&](size_t a, size_t b) {
            for (size_t i = a; i < b; ++i)
                m_px[i] = float(s[i]) * (255.f / TRAVAIL);
        });
    }
    ~ImageFine() { mlt_pool_release(m_px); }
    ImageFine(const ImageFine &) = delete;
    ImageFine &operator=(const ImageFine &) = delete;
    float *px() { return m_px; }
    void rendre(int16_t *d, float plafond) const // plafond : lumière la plus forte
    {
        parValeurs([&](size_t a, size_t b) {
            for (size_t i = a; i < b; i += 4) {
                float v[4] = {m_px[i] / 255, m_px[i + 1] / 255, m_px[i + 2] / 255, std::clamp(m_px[i + 3] / 255, 0.f, 1.f)};
                CourbesHdr::lui().plafonner(v, plafond / 255);
                for (int k = 0; k < 4; ++k)
                    d[i + k] = int16_t(std::lrintf(std::clamp(v[k] * TRAVAIL, -32767.f, 32767.f)));
            }
        });
    }

private:
    template <class F>
    void parValeurs(F f) const
    {
        image::parLignes(m_h, size_t(m_l) * m_h, [&](int a, int b) { f(size_t(a) * m_l * 4, size_t(b) * m_l * 4); });
    }
    int m_l, m_h;
    float *m_px;
};
constexpr float SANS_PLAFOND = 1e6f;

// f(float *px, l, h) sur l'image de travail d'une trame
template <class F>
int enLumieres(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *l, int *h, float plafond, F f)
{
    int16_t *px = lireTravail(trame, image, format, l, h);
    if (!px)
        return 1;
    ImageFine fine(px, *l, *h);
    f(fine.px(), *l, *h);
    fine.rendre(px, plafond);
    return 0;
}

// l'opacité seule : f(x, y) = part gardée, 0 à 1
template <class F>
int opaciteTravail(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *l, int *h, F f)
{
    int16_t *px = lireTravail(trame, image, format, l, h);
    if (!px)
        return 1;
    const int L = *l;
    image::parLignes(*h, size_t(L) * *h, [&](int a, int b) {
        for (int y = a; y < b; ++y)
            for (int x = 0; x < L; ++x) {
                int16_t &o = px[(size_t(y) * L + x) * 4 + 3];
                o = int16_t(o * f(x, y) + 0.5f);
            }
    });
    return 0;
}

// ---------- pixane_hdr_etendre --------------------------------------------------------------------------------
// « Convertir en HDR » : lumières fortes d'un clip normal étendues jusqu'à « nits » (hdr_etendre.h). Seulement dans une
// exportation HDR ; ailleurs l'image passe telle quelle. La suite des effets se calcule alors en lumières HDR.

int etendreImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    int16_t *px = lireTravail(trame, image, format, largeur, hauteur);
    if (!px)
        return 1;
    hdretendre::etendre(px, *largeur, *hauteur, mlt_properties_get_double(MLT_FILTER_PROPERTIES(filtre), "nits"));
    return 0;
}

mlt_frame etendreProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_properties p = MLT_FRAME_PROPERTIES(trame);
    if (g_hdr && !trcHdr(mlt_properties_get_int(p, "color_trc"))) { // une vraie vidéo HDR garde ses lumières
        mlt_properties_set_int(p, "pixane.melee", 1); // image de travail : hdrImage et les effets suivants doivent le savoir
        mlt_frame_push_service(trame, filtre);
        mlt_frame_push_get_image(trame, etendreImage);
    }
    return trame;
}

mlt_filter etendreInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = etendreProcess;
    return f;
}

// ---------- pixane_fondu --------------------------------------------------------------------------------------

int fonduImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    const double niveau = std::clamp(mlt_properties_anim_get_double(p, "niveau", pos, longueur), 0.0, 1.0);
    const char *mode = mlt_properties_get(p, "mode");
    const bool alpha = mode && std::strcmp(mode, "alpha") == 0;
    const bool flou = mode && std::strcmp(mode, "flou") == 0;
    const bool film = mode && std::strcmp(mode, "film") == 0;

    if (niveau >= 0.999) // rien à faire : laisser l'image dans son format
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    if (peutEtreHdr(trame)) {
        const float t = float(1 - niveau), g = float(niveau);
        if (alpha)
            return opaciteTravail(trame, image, format, largeur, hauteur, [g](int, int) { return g; });
        float vers[3] = {0, 0, 0};
        if (const char *c = mlt_properties_get(p, "couleur"); c && c[0] == '#' && std::strlen(c) >= 7) {
            const long v = std::strtol(c + 1, nullptr, 16);
            for (int k = 0; k < 3; ++k)
                vers[k] = float((v >> (16 - 8 * k)) & 255);
        }
        return enLumieres(trame, image, format, largeur, hauteur, film ? g_plafond : SANS_PLAFOND, [&](float *px, int l, int h) {
            if (flou)
                image::flou(px, l, h, int(std::lround(t * t * std::min(l, h) / 30.0)) * 1.7);
            const float sombre = float(std::pow(niveau, 0.8)), blanc = t * t * (3 - 2 * t);
            const float teinte[3] = {255 * t * 0.9f, 120 * t * 0.9f, 30 * t * 0.9f}, fin[3] = {255, 236, 205};
            image::parLignes(h, size_t(l) * h, [&](int a, int b) {
                for (size_t i = size_t(a) * l * 4; i < size_t(b) * l * 4; i += 4)
                    for (int k = 0; k < 3; ++k) {
                        float &v = px[i + k];
                        if (flou)
                            v *= sombre;
                        else if (film)
                            v = std::min(g_plafond, v * (1 + 3 * t) + teinte[k]) * (1 - blanc) + fin[k] * blanc;
                        else
                            v = v * g + vers[k] * t;
                    }
            });
        });
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;

    const int n = *largeur * *hauteur;
    uint8_t *px = *image;
    auto tous = [px, n](auto f) { // f(pixel) sur toute l'image, partagée entre les cœurs
        image::parLignes(n, size_t(n), [&](int a, int b) {
            for (uint8_t *q = px + size_t(a) * 4, *fin = px + size_t(b) * 4; q < fin; q += 4)
                f(q);
        });
    };
    if (flou) { // l'image devient floue en s'assombrissant (flou de plus en plus fort, 3 passes ≈ gaussien)
        const double t = 1 - niveau;
        const int r = int(std::lround(t * t * std::min(*largeur, *hauteur) / 30.0));
        image::flou(px, *largeur, *hauteur, r * 1.7);
        const int g = int(std::pow(niveau, 0.8) * 256);
        tous([=](uint8_t *px) {
            for (int c = 0; c < 3; ++c)
                px[c] = uint8_t((px[c] * g) >> 8);
        });
        return 0;
    }
    if (film) { // brûlure de pellicule : surexposition chaude, puis blanc chaud
        const double t = 1 - niveau;
        const double gain = 1 + 3 * t;
        const double teinte[3] = {255 * t * 0.9, 120 * t * 0.9, 30 * t * 0.9};
        const double fin[3] = {255, 236, 205};
        const double m = t * t * (3 - 2 * t); // mélange vers le blanc chaud (doux)
        tous([&](uint8_t *px) {
            for (int c = 0; c < 3; ++c) {
                const double v = std::min(255.0, px[c] * gain + teinte[c]);
                px[c] = uint8_t(std::lround(v * (1 - m) + fin[c] * m));
            }
        });
        return 0;
    }
    if (alpha) {
        const int k = int(niveau * 256);
        image::parLignes(n, size_t(n), [=](int a, int b) {
            const __m128i kk = _mm_set1_epi32(k), rvb = _mm_set1_epi32(0xFFFFFF);
            for (; a + 4 <= b; a += 4) {
                auto *q = reinterpret_cast<__m128i *>(px + size_t(a) * 4);
                const __m128i v = _mm_loadu_si128(q);
                const __m128i al = _mm_slli_epi32(_mm_srli_epi32(_mm_mullo_epi16(_mm_srli_epi32(v, 24), kk), 8), 24);
                _mm_storeu_si128(q, _mm_or_si128(_mm_and_si128(v, rvb), al));
            }
            for (; a < b; ++a)
                px[size_t(a) * 4 + 3] = uint8_t((px[size_t(a) * 4 + 3] * k) >> 8);
        });
        return 0;
    }
    // couleur « #rrggbb » (noir par défaut)
    int r = 0, v = 0, b = 0;
    if (const char *c = mlt_properties_get(p, "couleur"); c && c[0] == '#' && std::strlen(c) >= 7) {
        const long valeur = std::strtol(c + 1, nullptr, 16);
        r = (valeur >> 16) & 255;
        v = (valeur >> 8) & 255;
        b = valeur & 255;
    }
    const int k = int(niveau * 256), reste = 256 - k;
    const int cr = r * reste, cv = v * reste, cb = b * reste;
    tous([=](uint8_t *px) {
        px[0] = uint8_t((px[0] * k + cr) >> 8);
        px[1] = uint8_t((px[1] * k + cv) >> 8);
        px[2] = uint8_t((px[2] * k + cb) >> 8);
    });
    return 0;
}

mlt_frame fonduProcess(mlt_filter filtre, mlt_frame trame)
{
    if (g_hdr && trcHdr(mlt_properties_get_int(MLT_FRAME_PROPERTIES(trame), "color_trc")))
        mlt_properties_set_int(MLT_FRAME_PROPERTIES(trame), "pixane.melee", 1); // posé sur la piste : hdrImage doit le savoir
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, fonduImage);
    return trame;
}

mlt_filter fonduInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f) {
        f->process = fonduProcess;
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "niveau", "1");
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "couleur", "#000000");
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "mode", "couleur");
    }
    return f;
}

// ---------- pixane_volume -------------------------------------------------------------------------------------

int volumeSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    const double g0 = std::clamp(mlt_properties_anim_get_double(p, "gain", pos, longueur), 0.0, 4.0);
    const double g1 = std::clamp(mlt_properties_anim_get_double(p, "gain", pos + 1, longueur), 0.0, 4.0);

    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0)
        return erreur;
    if (g0 >= 0.9999 && g1 >= 0.9999 && g0 <= 1.0001 && g1 <= 1.0001)
        return 0;
    auto *s = static_cast<float *>(*tampon);
    const int n = *echantillons, c = *canaux;
    for (int i = 0; i < n; ++i) {
        const float g = float(g0 + (g1 - g0) * i / n); // passage doux d'une image à la suivante
        for (int k = 0; k < c; ++k)
            s[i * c + k] *= g;
    }
    return 0;
}

mlt_frame volumeProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(volumeSon));
    return trame;
}

mlt_filter volumeInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f) {
        f->process = volumeProcess;
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "gain", "1");
    }
    return f;
}

// ---------- pixane_canaux ----------------------------------------------------------------------------------------
// volume de chaque canal d'un son 5.1, 7.1… : « canaux » (nombre) et « gains » (« 1|1|0.5|… »). Rend toujours tous les
// canaux du fichier ; le filtre swresample posé après donne ceux qui sont demandés.

int canauxSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const int n = std::clamp(mlt_properties_get_int(p, "canaux"), 1, 8);
    float g[8];
    std::fill(g, g + 8, 1.0f);
    if (const char *t = mlt_properties_get(p, "gains")) {
        for (int k = 0; k < n && *t; ++k) {
            g[k] = float(std::clamp(std::strtod(t, nullptr), 0.0, 4.0));
            t = std::strchr(t, '|');
            if (!t)
                break;
            ++t;
        }
    }
    *format = mlt_audio_f32le;
    *canaux = n;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0 || *canaux != n)
        return erreur;
    auto *s = static_cast<float *>(*tampon);
    for (int i = 0; i < *echantillons; ++i)
        for (int k = 0; k < n; ++k)
            s[i * n + k] *= g[k];
    return 0;
}

mlt_frame canauxProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(canauxSon));
    return trame;
}

mlt_filter canauxInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = canauxProcess;
    return f;
}

// ---------- pixane_debruit ------------------------------------------------------------------------------------
// réduction du bruit de fond (son_calcul.h) ; « force » 1 à 3. L'état suit la lecture : un saut le remet à zéro.

struct EtatDebruit {
    son::Debruiteur d;
    mlt_position suivante = -1;
};

int debruitSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_frame_get_position(trame);
    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0)
        return erreur;
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *etat = static_cast<EtatDebruit *>(mlt_properties_get_data(p, "etat", nullptr));
    if (!etat) {
        etat = new EtatDebruit;
        mlt_properties_set_data(p, "etat", etat, 0, [](void *e) { delete static_cast<EtatDebruit *>(e); }, nullptr);
    }
    etat->d.regler(std::clamp(mlt_properties_get_int(p, "force"), 1, 3), *canaux);
    if (pos != etat->suivante)
        etat->d.reprendre();
    etat->suivante = pos + 1;
    etat->d.traiter(static_cast<float *>(*tampon), *echantillons, *canaux);
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    return 0;
}

mlt_frame debruitProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(debruitSon));
    return trame;
}

mlt_filter debruitInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f) {
        f->process = debruitProcess;
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "force", "2");
    }
    return f;
}

// ---------- pixane_retard : son retardé de « echantillons » (deux versions d'un même son à caler) -------------------

struct EtatRetard {
    std::vector<float> garde;
    mlt_position suivante = -1;
};

int retardSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_frame_get_position(trame);
    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0)
        return erreur;
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *etat = static_cast<EtatRetard *>(mlt_properties_get_data(p, "etat", nullptr));
    if (!etat) {
        etat = new EtatRetard;
        mlt_properties_set_data(p, "etat", etat, 0, [](void *e) { delete static_cast<EtatRetard *>(e); }, nullptr);
    }
    const size_t r = size_t(std::clamp(mlt_properties_get_int(p, "echantillons"), 0, 4800)) * size_t(*canaux);
    const size_t n = size_t(*echantillons) * size_t(*canaux);
    auto *s = static_cast<float *>(*tampon);
    if (pos != etat->suivante || etat->garde.size() != r)
        etat->garde.assign(r, 0.0f);
    etat->suivante = pos + 1;
    std::vector<float> tout(std::move(etat->garde));
    tout.insert(tout.end(), s, s + n);
    std::copy(tout.begin(), tout.begin() + std::ptrdiff_t(n), s);
    etat->garde.assign(tout.begin() + std::ptrdiff_t(n), tout.end());
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    return 0;
}

mlt_frame retardProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(retardSon));
    return trame;
}

mlt_filter retardInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = retardProcess;
    return f;
}

// ---------- pixane_resonance ----------------------------------------------------------------------------------
// écho léger d'une « fin douce » : ajouté au son déjà baissé, il monte sur la fin du fondu et s'éteint après le clip.
// « force » 0 à 100, « montee » (s) début de l'écho, « duree » (s) fin de l'écho, « ips ».

struct EtatResonance {
    son::Resonance r;
    mlt_position suivante = -1;
};

int resonanceSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0)
        return erreur;
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *etat = static_cast<EtatResonance *>(mlt_properties_get_data(p, "etat", nullptr));
    if (!etat) {
        etat = new EtatResonance;
        mlt_properties_set_data(p, "etat", etat, 0, [](void *e) { delete static_cast<EtatResonance *>(e); }, nullptr);
    }
    etat->r.regler(*frequence, *canaux);
    if (pos != etat->suivante)
        etat->r.reprendre();
    etat->suivante = pos + 1;
    const double ips = std::max(1.0, mlt_properties_get_double(p, "ips"));
    etat->r.traiter(static_cast<float *>(*tampon), *echantillons, *canaux, pos / ips, mlt_properties_get_double(p, "montee"),
                    mlt_properties_get_double(p, "duree"), mlt_properties_get_double(p, "force") / 100);
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    return 0;
}

mlt_frame resonanceProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(resonanceSon));
    mlt_properties_set_int(MLT_FRAME_PROPERTIES(trame), "test_audio", 0); // dans un vide : MLT ne lirait pas ce son
    return trame;
}

mlt_filter resonanceInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = resonanceProcess;
    return f;
}

// ---------- pixane_egaliseur : égaliseur et compresseur d'une piste -------------------------------------------
// « bandes » = 5 gains en dB séparés par des espaces ; « compresseur » 0 à 3.

struct EtatEgaliseur {
    son::Egaliseur e;
    mlt_position suivante = -1;
};

int egaliseurSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_frame_get_position(trame);
    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0)
        return erreur;
    double gains[son::Egaliseur::BANDES] = {};
    if (const char *b = mlt_properties_get(p, "bandes")) {
        std::istringstream in(b);
        for (double &g : gains)
            if (!(in >> g))
                g = 0;
    }
    for (double &g : gains)
        g = std::clamp(g, -12.0, 12.0);
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *etat = static_cast<EtatEgaliseur *>(mlt_properties_get_data(p, "etat", nullptr));
    if (!etat) {
        etat = new EtatEgaliseur;
        mlt_properties_set_data(p, "etat", etat, 0, [](void *e) { delete static_cast<EtatEgaliseur *>(e); }, nullptr);
    }
    etat->e.regler(gains, mlt_properties_get_int(p, "compresseur"), *frequence, *canaux);
    if (pos != etat->suivante)
        etat->e.reprendre();
    etat->suivante = pos + 1;
    etat->e.traiter(static_cast<float *>(*tampon), *echantillons, *canaux);
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    return 0;
}

mlt_frame egaliseurProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(egaliseurSon));
    return trame;
}

mlt_filter egaliseurInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = egaliseurProcess;
    return f;
}

// ---------- pixane_plugins : plugins audio VST3 / CLAP d'une piste (hote_son.h) ---------------------------------
// « plugins » = liste écrite par hoteson::ecrireListe (un plugin par ligne, avec son état). Les plugins sont créés au
// premier son (et refaits si la liste, la fréquence ou le nombre de canaux change) ; un plugin qui ne se charge pas
// est passé (le son continue sans lui).

struct EtatPlugins {
    std::string liste;
    int frequence = 0, canaux = 0;
    std::vector<std::unique_ptr<hoteson::Instance>> instances;
    mlt_position suivante = -1;
};

int pluginsSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_audio(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_frame_get_position(trame);
    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0 || *canaux <= 0)
        return erreur;
    const char *texte = mlt_properties_get(p, "plugins");
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *etat = static_cast<EtatPlugins *>(mlt_properties_get_data(p, "etat", nullptr));
    if (!etat) {
        etat = new EtatPlugins;
        mlt_properties_set_data(p, "etat", etat, 0, [](void *e) { delete static_cast<EtatPlugins *>(e); }, nullptr);
    }
    constexpr int BLOC = 4096;
    const std::string liste = texte ? texte : "";
    if (liste != etat->liste || *frequence != etat->frequence || *canaux != etat->canaux) {
        etat->instances.clear();
        etat->liste = liste;
        etat->frequence = *frequence;
        etat->canaux = *canaux;
        for (const hoteson::Element &e : hoteson::lireListe(liste)) {
            std::string err;
            auto i = hoteson::Instance::creer(e.genre, e.chemin, e.id, *frequence, *canaux, BLOC, &err);
            if (!i) {
                std::fprintf(stderr, "pixane_plugins : %s : %s\n", e.chemin.c_str(), err.c_str());
                continue;
            }
            if (!e.etat.empty())
                i->chargerEtat(e.etat);
            etat->instances.push_back(std::move(i));
        }
        etat->suivante = pos;
    }
    if (pos != etat->suivante)
        for (auto &i : etat->instances)
            i->reprendre();
    etat->suivante = pos + 1;
    auto *x = static_cast<float *>(*tampon);
    for (int fait = 0; fait < *echantillons; fait += BLOC) {
        const int n = std::min(BLOC, *echantillons - fait);
        for (auto &i : etat->instances)
            i->traiter(x + size_t(fait) * size_t(*canaux), n, *canaux);
    }
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    return 0;
}

mlt_frame pluginsProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(pluginsSon));
    return trame;
}

mlt_filter pluginsInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = pluginsProcess;
    return f;
}

// ---------- pixane_niveau -------------------------------------------------------------------------------------

int niveauSon(mlt_frame trame, void **tampon, mlt_audio_format *format, int *frequence, int *canaux, int *echantillons)
{
    mlt_frame_pop_audio(trame); // le filtre (rien à lire)
    *format = mlt_audio_f32le;
    const int erreur = mlt_frame_get_audio(trame, tampon, format, frequence, canaux, echantillons);
    if (erreur || !*tampon || *format != mlt_audio_f32le || *echantillons <= 0)
        return erreur;
    const auto *s = static_cast<const float *>(*tampon);
    const int n = *echantillons, c = *canaux;
    float crete[2] = {0, 0};
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < c; ++k) {
            const float v = std::abs(s[i * c + k]);
            float &x = crete[std::min(k, 1)];
            if (v > x)
                x = v;
        }
    if (c == 1)
        crete[1] = crete[0];
    mlt_properties p = MLT_FRAME_PROPERTIES(trame);
    mlt_properties_set_double(p, "pixane.niveau.0", crete[0]);
    mlt_properties_set_double(p, "pixane.niveau.1", crete[1]);
    return 0;
}

mlt_frame niveauProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_audio(trame, filtre);
    mlt_frame_push_audio(trame, reinterpret_cast<void *>(niveauSon));
    return trame;
}

mlt_filter niveauInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = niveauProcess;
    return f;
}

// ---------- pixane_couleur ------------------------------------------------------------------------------------
// luminosité, contraste, température (-100 à 100) et saturation (0 à 200, 100 = inchangée)

int couleurImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    auto lire = [&](const char *nom) { return mlt_properties_anim_get_double(p, nom, pos, longueur); }; // images clés
    const double lum = std::clamp(lire("luminosite"), -100.0, 100.0) / 100;
    const double con = std::clamp(lire("contraste"), -100.0, 100.0) / 100;
    const double tem = std::clamp(lire("temperature"), -100.0, 100.0) / 100;
    const double tei = std::clamp(lire("teinte"), -100.0, 100.0) / 100;
    const int sat = int(std::lround(std::clamp(lire("saturation"), 0.0, 200.0) * 256 / 100));
    // étalonnage : roues (« x y niveau » × 3), courbes (luminance, rouge, vert, bleu), LUT 3D
    couleurs::Roue roues[3];
    bool avecRoues = false;
    if (const char *r = mlt_properties_get(p, "roues"); r && *r) {
        double v[9] = {};
        std::sscanf(r, "%lf %lf %lf %lf %lf %lf %lf %lf %lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8]);
        for (int k = 0; k < 3; ++k) {
            roues[k] = {v[3 * k], v[3 * k + 1], v[3 * k + 2]};
            avecRoues = avecRoues || !roues[k].neutre();
        }
    }
    couleurs::Courbe courbes[4];
    bool avecCourbes = false;
    for (int k = 0; k < 4; ++k) {
        char nom[16];
        std::snprintf(nom, sizeof nom, "courbe%d", k);
        courbes[k] = couleurs::lireCourbe(mlt_properties_get(p, nom));
        avecCourbes = avecCourbes || courbes[k].size() >= 2;
    }
    std::shared_ptr<const couleurs::Lut3d> lut;
    if (const char *l = mlt_properties_get(p, "lut"); l && *l)
        lut = couleurs::lut(l);
    const double forceLut = std::clamp(mlt_properties_get(p, "force_lut") ? mlt_properties_get_double(p, "force_lut") : 100.0, 0.0, 100.0) / 100;
    if (std::abs(lum) < 1e-4 && std::abs(con) < 1e-4 && std::abs(tem) < 1e-4 && std::abs(tei) < 1e-4 && sat == 256
        && !avecRoues && !avecCourbes && !(lut && forceLut > 0))
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    if (peutEtreHdr(trame)) {
        // mêmes étapes que l'image normale, sans arrondi, tabulées de -1530 à 1530 (6 fois le blanc)
        constexpr int N = 12240, ZERO = 6120; // 4 valeurs par niveau
        std::vector<float> t[3];
        const double facteur = con >= 0 ? 1 + 2 * con : 1 + con;
        double bas[4], haut[4];
        for (int k = 0; k < 4; ++k) {
            const bool c = courbes[k].size() >= 2;
            bas[k] = c ? couleurs::courbe(courbes[k], 0) : 0;
            haut[k] = c ? couleurs::courbe(courbes[k], 1) : 1;
        }
        auto selon = [&](int k, double x) { // au-delà du noir et du blanc, la courbe continue
            if (courbes[k].size() < 2)
                return x;
            return x < 0 ? bas[k] + x : x > 1 ? haut[k] * x : couleurs::courbe(courbes[k], x);
        };
        for (int k = 0; k < 3; ++k) {
            const double gainTemp = (k == 0 ? 1 + 0.18 * tem : k == 2 ? 1 - 0.18 * tem : 1) * (k == 1 ? 1 - 0.18 * tei : 1);
            t[k].resize(N + 2);
            for (int i = 0; i < N + 2; ++i) {
                double x = (((i - ZERO) / 1020.0 - 0.5) * facteur + 0.5 + 0.5 * lum) * gainTemp;
                if (avecRoues)
                    x = couleurs::roue(roues[0], roues[1], roues[2], k, x);
                t[k][size_t(i)] = float(selon(0, selon(k + 1, x)) * 255);
            }
        }
        const float s = float(sat) / 256;
        return enLumieres(trame, image, format, largeur, hauteur, g_plafond, [&](float *px, int l, int h) {
            image::parLignes(h, size_t(l) * h, [&](int a, int b) {
                for (size_t i = size_t(a) * l * 4; i < size_t(b) * l * 4; i += 4) {
                    float *q = px + i;
                    const float gris = (77 * q[0] + 150 * q[1] + 29 * q[2]) / 256;
                    for (int k = 0; k < 3; ++k) {
                        const float x = std::clamp((gris + (q[k] - gris) * s) * 4 + ZERO, 0.f, float(N));
                        const int e = int(x);
                        q[k] = t[k][size_t(e)] + (t[k][size_t(e) + 1] - t[k][size_t(e)]) * (x - float(e));
                    }
                }
                if (lut && forceLut > 0)
                    lut->appliquer(px + size_t(a) * l * 4, (b - a) * l, forceLut);
            });
        });
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;

    // une table par couleur : contraste autour du gris moyen, puis luminosité, puis température (rouge / bleu) et
    // teinte (vert / magenta), puis les roues, puis les courbes (la couleur, puis la luminance)
    const double facteur = con >= 0 ? 1 + 2 * con : 1 + con;
    uint8_t tRoues[3][256], tCourbe[4][256];
    if (avecRoues)
        couleurs::tablesRoues(roues[0], roues[1], roues[2], tRoues);
    for (int k = 0; k < 4; ++k)
        couleurs::table(courbes[k], tCourbe[k]);
    uint8_t table[3][256];
    for (int k = 0; k < 3; ++k) {
        const double gainTemp = (k == 0 ? 1 + 0.18 * tem : k == 2 ? 1 - 0.18 * tem : 1) * (k == 1 ? 1 - 0.18 * tei : 1);
        for (int v = 0; v < 256; ++v) {
            double x = (v / 255.0 - 0.5) * facteur + 0.5 + 0.5 * lum;
            x *= gainTemp;
            int u = std::clamp(int(std::lround(x * 255)), 0, 255);
            if (avecRoues)
                u = tRoues[k][u];
            u = tCourbe[0][tCourbe[k + 1][u]];
            table[k][v] = uint8_t(u);
        }
    }
    const int n = *largeur * *hauteur;
    uint8_t *const debutImage = *image;
    image::parLignes(n, size_t(n), [&](int debut, int fin) {
    uint8_t *px = debutImage + size_t(debut) * 4;
    for (int i = debut; i < fin; ++i, px += 4) {
        int r = px[0], v = px[1], b = px[2];
        if (sat != 256) {
            const int gris = (77 * r + 150 * v + 29 * b) >> 8;
            r = std::clamp(gris + (((r - gris) * sat) >> 8), 0, 255);
            v = std::clamp(gris + (((v - gris) * sat) >> 8), 0, 255);
            b = std::clamp(gris + (((b - gris) * sat) >> 8), 0, 255);
        }
        px[0] = table[0][r];
        px[1] = table[1][v];
        px[2] = table[2][b];
    }
    if (lut && forceLut > 0)
        lut->appliquer(debutImage + size_t(debut) * 4, fin - debut, forceLut);
    });
    return 0;
}

mlt_frame couleurProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, couleurImage);
    return trame;
}

mlt_filter couleurInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f) {
        f->process = couleurProcess;
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "luminosite", "0");
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "contraste", "0");
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "saturation", "100");
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "temperature", "0");
        mlt_properties_set(MLT_FILTER_PROPERTIES(f), "teinte", "0");
    }
    return f;
}

// ---------- pixane_cadre ---------------------------------------------------------------------------------------
// zoom, position, rotation d'un clip (remplace « affine » de MLT : l'image du fichier n'est plus agrandie d'abord
// en un seul fil ; elle est prise à sa taille, puis posée en une passe, sur tous les cœurs).
// « transition.rect » : « x% y% l% h% opacité » (images clés possibles) ; l'image tient dans ce rectangle, centrée,
// sans déformation ; « transition.fix_rotate_x » : rotation en degrés ; le reste est transparent.

// la même chose pour une vidéo HDR (image de travail)
struct PlaceCadre { int sl, sh, L, H; double cx, cy, affL, affH, angle, opacite; };
int cadreHdr(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, const PlaceCadre &c)
{
    int lw = c.sl, lh = c.sh;
    uint8_t *lue = nullptr;
    const int16_t *src = lireTravail(trame, &lue, format, &lw, &lh);
    if (!src || lw < 1 || lh < 1)
        return 1;
    std::vector<int16_t> reduite; // moitié de taille tant que l'image dépasse 1,5 fois l'affichage
    while (c.affH >= 8 && lh > c.affH * 1.5 && lw >= 4 && lh >= 4) {
        const int nw = lw / 2, nh = lh / 2, sw = lw;
        std::vector<int16_t> n(size_t(nw) * nh * 4);
        image::parLignes(nh, size_t(nw) * nh, [&](int ya, int yb) {
            for (int y = ya; y < yb; ++y)
                for (int x = 0; x < nw; ++x) {
                    const int16_t *a = src + (size_t(2 * y) * sw + 2 * x) * 4, *b = a + size_t(sw) * 4;
                    int16_t *o = n.data() + (size_t(y) * nw + x) * 4;
                    const int al = a[3] + a[7] + b[3] + b[7]; // couleurs pondérées par l'opacité
                    for (int k = 0; k < 3 && al > 0; ++k)
                        o[k] = int16_t(std::lrint(double(int64_t(a[k]) * a[3] + int64_t(a[k + 4]) * a[7] + int64_t(b[k]) * b[3] + int64_t(b[k + 4]) * b[7]) / al));
                    o[3] = int16_t((al + 2) >> 2);
                }
        });
        reduite.swap(n);
        src = reduite.data();
        lw = nw;
        lh = nh;
    }
    const size_t taille = size_t(c.L) * c.H * 8;
    auto *dst = static_cast<int16_t *>(mlt_pool_alloc(int(taille)));
    if (!dst)
        return 1;
    const double ex = c.affL / lw, ey = c.affH / lh, co = std::cos(c.angle), si = std::sin(c.angle);
    const double ux = co / ex, uy = si / ex, vx = -si / ey, vy = co / ey;
    image::parLignes(c.H, size_t(c.L) * c.H, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y) {
            int16_t *o = dst + size_t(y) * c.L * 4;
            const double dy = y + 0.5 - c.cy;
            for (int x = 0; x < c.L; ++x, o += 4) {
                const double dx = x + 0.5 - c.cx, u = dx * ux + dy * uy + lw / 2.0 - 0.5, v = dx * vx + dy * vy + lh / 2.0 - 0.5;
                if (!(u > -1 && v > -1 && u < lw && v < lh)) {
                    std::memset(o, 0, 8);
                    continue;
                }
                const int x0 = int(u + 1) - 1, y0 = int(v + 1) - 1;
                const float fx = float(u - x0), fy = float(v - y0);
                __m128 s = _mm_setzero_ps(); // couleurs x opacité, opacité
                for (int j = 0; j < 2; ++j)
                    for (int i = 0; i < 2; ++i) {
                        const int xx = x0 + i, yy = y0 + j;
                        if (xx < 0 || yy < 0 || xx >= lw || yy >= lh)
                            continue;
                        const __m128i e = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(src + (size_t(yy) * lw + xx) * 4));
                        const __m128 q = _mm_cvtepi32_ps(_mm_srai_epi32(_mm_unpacklo_epi16(e, e), 16));
                        const __m128 a = _mm_mul_ps(_mm_shuffle_ps(q, q, 0xFF), _mm_set1_ps((i ? fx : 1 - fx) * (j ? fy : 1 - fy)));
                        const __m128 un = _mm_setr_ps(1, 1, 1, 0);
                        s = _mm_add_ps(s, _mm_mul_ps(a, _mm_add_ps(_mm_mul_ps(q, un), _mm_setr_ps(0, 0, 0, 1))));
                    }
                alignas(16) float t[4];
                _mm_store_ps(t, s);
                if (t[3] < 1) {
                    std::memset(o, 0, 8);
                    continue;
                }
                for (int k = 0; k < 3; ++k)
                    o[k] = int16_t(std::lrintf(t[k] / t[3]));
                o[3] = int16_t(std::min(float(TRAVAIL), t[3]) * float(c.opacite) + 0.5f);
            }
        }
    });
    mlt_frame_set_image(trame, reinterpret_cast<uint8_t *>(dst), int(taille), mlt_pool_release);
    mlt_properties_set_int(MLT_FRAME_PROPERTIES(trame), "pixane.compose", 1);
    *image = reinterpret_cast<uint8_t *>(dst);
    *format = mlt_image_rgba64;
    *largeur = c.L;
    *hauteur = c.H;
    return 0;
}

int cadreImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    mlt_properties pt = MLT_FRAME_PROPERTIES(trame);
    mlt_profile profil = mlt_service_profile(MLT_FILTER_SERVICE(filtre));
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    const int L = profil ? profil->width : *largeur, H = profil ? profil->height : *hauteur;
    const double sarSortie = profil ? std::max(1e-3, mlt_profile_sar(profil)) : 1.0;

    mlt_rect r = mlt_properties_anim_get_rect(p, "transition.rect", pos, longueur);
    const char *texte = mlt_properties_get(p, "transition.rect");
    if (texte && std::strchr(texte, '%')) {
        r.x *= L, r.w *= L;
        r.y *= H, r.h *= H;
    }
    const double opacite = (r.o == DBL_MIN || r.o < 0) ? 1.0 : std::min(r.o, 1.0);
    const double angle = mlt_properties_anim_get_double(p, "transition.fix_rotate_x", pos, longueur) * 3.14159265358979323846 / 180;

    // taille demandée au fichier : la sienne, ou moins si elle dépasse nettement ce qui sera affiché
    int sl = mlt_properties_get_int(pt, "meta.media.width"), sh = mlt_properties_get_int(pt, "meta.media.height");
    double darSource = sl > 0 && sh > 0 ? double(sl) / sh : double(L) * sarSortie / H;
    if (const double sar = mlt_properties_get_double(pt, "meta.media.sample_aspect_num"),
        sard = mlt_properties_get_double(pt, "meta.media.sample_aspect_den");
        sar > 0 && sard > 0)
        darSource *= sar / sard;
    const double affL = std::min(r.w, r.h * darSource / sarSortie); // largeur affichée (pixels du montage)
    const double affH = affL * sarSortie / darSource;
    if (sl <= 0 || sh <= 0) {
        sl = L;
        sh = H;
    }
    // image bien plus grande que l'affichage (4K exportée en 1080) : demandée à sa taille, puis réduite ici par moyennes
    // de 2 × 2 sur tous les cœurs ; la réduction de MLT (un seul cœur) rendait l'export en 1080 deux fois plus lent
    // qu'en 4K (chrypox, 06/12/2026). PIXANE_REDUCTION_MLT=1 : l'ancienne façon.
    static const bool reductionMlt = std::getenv("PIXANE_REDUCTION_MLT") != nullptr;
    if (reductionMlt && sh > affH * 1.5 && affH >= 8) {
        const double k = affH * 1.25 / sh;
        sl = std::max(2, int(std::lround(sl * k)) & ~1);
        sh = std::max(2, int(std::lround(sh * k)) & ~1);
    }
    mlt_properties_set_int(pt, "distort", 1); // pas de bandes ajoutées par MLT : l'image entière, déformée nulle part
    mlt_image_format f = mlt_image_rgba;
    uint8_t *src = nullptr;
    int lw = sl, lh = sh;
    if (peutEtreHdr(trame))
        return cadreHdr(trame, image, format, largeur, hauteur, {sl, sh, L, H, r.x + r.w / 2, r.y + r.h / 2, affL, affH, angle, opacite});
    const int erreur = mlt_frame_get_image(trame, &src, &f, &lw, &lh, 0);
    if (erreur || !src || f != mlt_image_rgba || lw < 1 || lh < 1)
        return erreur ? erreur : 1;
    std::vector<uint8_t> reduite; // moitié de taille tant que l'image dépasse 1,5 fois l'affichage
    while (!reductionMlt && affH >= 8 && lh > affH * 1.5 && lw >= 4 && lh >= 4) {
        const int nw = lw / 2, nh = lh / 2;
        std::vector<uint8_t> n(size_t(nw) * nh * 4);
        const uint8_t *s0 = src;
        const int sw = lw;
        image::parLignes(nh, size_t(nw) * nh, [&](int ya, int yb) {
            for (int y = ya; y < yb; ++y) {
                const uint8_t *a = s0 + size_t(2 * y) * sw * 4, *b = a + size_t(sw) * 4;
                uint8_t *o = n.data() + size_t(y) * nw * 4;
                for (int x = 0; x < nw; ++x, a += 8, b += 8, o += 4) {
                    const int al = a[3] + a[7] + b[3] + b[7];
                    if (al == 4 * 255) { // opaque (le cas courant) : moyenne simple
                        for (int c = 0; c < 3; ++c)
                            o[c] = uint8_t((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) >> 2);
                    } else if (al > 0) { // couleurs pondérées par l'opacité : pas de halo sur les bords
                        for (int c = 0; c < 3; ++c)
                            o[c] = uint8_t((a[c] * a[3] + a[c + 4] * a[7] + b[c] * b[3] + b[c + 4] * b[7] + al / 2) / al);
                    } else {
                        o[0] = o[1] = o[2] = 0;
                    }
                    o[3] = uint8_t((al + 2) >> 2);
                }
            }
        });
        reduite.swap(n);
        src = reduite.data();
        lw = nw;
        lh = nh;
    }

    const size_t taille = size_t(L) * H * 4;
    auto *dst = static_cast<uint8_t *>(mlt_pool_alloc(int(taille)));
    if (!dst)
        return 1;
    const double ex = affL / lw, ey = affH / lh; // pixels du montage par pixel du fichier
    const double cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    const double co = std::cos(angle), si = std::sin(angle);
    const int a8 = int(std::lround(opacite * 256));
    // sans rotation (le cas courant) : colonnes du milieu [xd, xf[ entièrement dans l'image, place et poids calculés
    // une seule fois pour toutes les lignes
    const double ux = co / ex, uy = si / ex, vx = -si / ey, vy = co / ey;
    const double uc = lw / 2.0 - 0.5, vc = lh / 2.0 - 0.5;
    std::vector<int> colonne, poids;
    int xd = L, xf = L;
    if (std::abs(si) < 1e-12 && co > 0 && opacite >= 1) {
        colonne.resize(size_t(L));
        poids.resize(size_t(L));
        xd = xf = 0;
        for (int x = 0; x < L; ++x) {
            const double u = (x + 0.5 - cx) * ux + uc;
            if (u < 0)
                xd = xf = x + 1;
            else if (u < lw - 1) {
                colonne[size_t(x)] = int(u) * 4;
                const int ax = int((u - int(u)) * 128 + 0.5);
                poids[size_t(x)] = (128 - ax) | (ax << 16);
                xf = x + 1;
            }
        }
    }
    image::parLignes(H, size_t(L) * H, [&](int ya, int yb) {
        std::vector<int16_t> melee(xf > xd ? size_t(lw) * 4 : 0);
        for (int y = ya; y < yb; ++y) {
            uint8_t *const debutLigne = dst + size_t(y) * L * 4;
            uint8_t *o = debutLigne;
            const double dy = y + 0.5 - cy;
            bool milieuFait = false; // colonnes [xd, xf[ déjà calculées
            if (const double v = dy * vy + vc; xf > xd && v >= 0 && v < lh - 1) {
                const int y0 = int(v), ay = int((v - y0) * 128 + 0.5);
                const uint8_t *h0 = src + size_t(y0) * lw * 4, *h1 = h0 + size_t(lw) * 4;
                const int g = colonne[size_t(xd)], d = colonne[size_t(xf - 1)] + 8; // octets utiles de la ligne
                const __m128i z = _mm_setzero_si128(), w0 = _mm_set1_epi16(short(128 - ay)), w1 = _mm_set1_epi16(short(ay));
                __m128i opaques = _mm_set1_epi8(-1);
                int i = g;
                for (; i + 16 <= d; i += 16) { // les deux lignes voisines mêlées d'abord
                    const __m128i a = _mm_loadu_si128(reinterpret_cast<const __m128i *>(h0 + i));
                    const __m128i b = _mm_loadu_si128(reinterpret_cast<const __m128i *>(h1 + i));
                    opaques = _mm_and_si128(opaques, _mm_and_si128(a, b));
                    _mm_storeu_si128(reinterpret_cast<__m128i *>(melee.data() + i),
                                     _mm_add_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(a, z), w0), _mm_mullo_epi16(_mm_unpacklo_epi8(b, z), w1)));
                    _mm_storeu_si128(reinterpret_cast<__m128i *>(melee.data() + i + 8),
                                     _mm_add_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(a, z), w0), _mm_mullo_epi16(_mm_unpackhi_epi8(b, z), w1)));
                }
                const __m128i alphas = _mm_set1_epi32(int(0xFF000000u));
                bool opaque = _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_and_si128(opaques, alphas), alphas)) == 0xFFFF;
                for (; i < d; ++i) {
                    melee[size_t(i)] = int16_t(h0[i] * (128 - ay) + h1[i] * ay);
                    if ((i & 3) == 3)
                        opaque = opaque && h0[i] == 255 && h1[i] == 255;
                }
                if (opaque) {
                    const __m128i arrondi = _mm_set1_epi32(8192);
                    for (int x = xd; x < xf; ++x) {
                        const __m128i p = _mm_loadu_si128(reinterpret_cast<const __m128i *>(melee.data() + colonne[size_t(x)]));
                        const __m128i m = _mm_srli_epi32(_mm_add_epi32(_mm_madd_epi16(_mm_unpacklo_epi16(p, _mm_srli_si128(p, 8)),
                                                                                      _mm_set1_epi32(poids[size_t(x)])), arrondi), 14);
                        const int32_t r = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(m, m), m));
                        std::memcpy(debutLigne + size_t(x) * 4, &r, 4);
                    }
                    milieuFait = true;
                }
            }
            for (int x = 0; x < L; ++x, o += 4) {
                if (milieuFait && x == xd) {
                    if (xf >= L)
                        break;
                    x = xf;
                    o = debutLigne + size_t(x) * 4;
                }
                const double dx = x + 0.5 - cx;
                // point du fichier qui arrive ici (rotation inverse, puis échelle)
                const double u = dx * ux + dy * uy + uc;
                const double v = dx * vx + dy * vy + vc;
                if (u <= -1 || v <= -1 || u >= lw || v >= lh) {
                    std::memset(o, 0, 4);
                    continue;
                }
                const int x0 = int(u + 1) - 1, y0 = int(v + 1) - 1; // arrondi vers le bas (u et v > -1)
                const double fx = u - x0, fy = v - y0;
                if (x0 >= 0 && y0 >= 0 && x0 + 1 < lw && y0 + 1 < lh) { // dans l'image et opaque : calcul en entiers
                    const uint8_t *h0 = src + (size_t(y0) * lw + x0) * 4, *h1 = h0 + size_t(lw) * 4;
                    if ((h0[3] & h0[7] & h1[3] & h1[7]) == 255) {
                        const int ax = int(fx * 128 + 0.5), ay = int(fy * 128 + 0.5);
                        const __m128i z = _mm_setzero_si128();
                        const __m128i l0 = _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(h0)), z);
                        const __m128i l1 = _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(h1)), z);
                        const __m128i w0 = _mm_set1_epi32(((128 - ax) * (128 - ay)) | ((ax * (128 - ay)) << 16));
                        const __m128i w1 = _mm_set1_epi32(((128 - ax) * ay) | ((ax * ay) << 16));
                        const __m128i s0 = _mm_madd_epi16(_mm_unpacklo_epi16(l0, _mm_srli_si128(l0, 8)), w0);
                        const __m128i s1 = _mm_madd_epi16(_mm_unpacklo_epi16(l1, _mm_srli_si128(l1, 8)), w1);
                        const __m128i m = _mm_srli_epi32(_mm_add_epi32(_mm_add_epi32(s0, s1), _mm_set1_epi32(8192)), 14);
                        const int32_t pixel = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(m, m), m));
                        std::memcpy(o, &pixel, 4);
                        o[3] = uint8_t((255 * a8) >> 8);
                        continue;
                    }
                }
                double s[4] = {0, 0, 0, 0};
                for (int j = 0; j < 2; ++j) {
                    const int yy = y0 + j;
                    if (yy < 0 || yy >= lh)
                        continue;
                    const double wy = j ? fy : 1 - fy;
                    for (int i = 0; i < 2; ++i) {
                        const int xx = x0 + i;
                        if (xx < 0 || xx >= lw)
                            continue;
                        const double w = wy * (i ? fx : 1 - fx);
                        const uint8_t *q = src + (size_t(yy) * lw + xx) * 4;
                        const double a = q[3] * w; // couleurs pondérées par l'opacité (bords nets, sans halo)
                        s[0] += q[0] * a, s[1] += q[1] * a, s[2] += q[2] * a, s[3] += a;
                    }
                }
                if (s[3] < 0.5) {
                    std::memset(o, 0, 4);
                    continue;
                }
                o[0] = uint8_t(std::min(255.0, s[0] / s[3] + 0.5));
                o[1] = uint8_t(std::min(255.0, s[1] / s[3] + 0.5));
                o[2] = uint8_t(std::min(255.0, s[2] / s[3] + 0.5));
                o[3] = uint8_t((int(std::min(255.0, s[3] + 0.5)) * a8) >> 8);
            }
        }
    });
    mlt_frame_set_image(trame, dst, int(taille), mlt_pool_release);
    mlt_properties_set_int(pt, "pixane.compose", 1); // déjà à la taille du montage, à sa place (lu par pixane_melange)
    *image = dst;
    *format = mlt_image_rgba;
    *largeur = L;
    *hauteur = H;
    return 0;
}

mlt_frame cadreProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, cadreImage);
    return trame;
}

mlt_filter cadreInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = cadreProcess;
    return f;
}

// ---------- pixane_style ---------------------------------------------------------------------------------------
// flou, netteté, vignette, grain, glitch (0 à 100, images clés possibles) : voir image_calcul.h

int styleImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    auto lire = [&](const char *nom) { return std::clamp(mlt_properties_anim_get_double(p, nom, pos, longueur), 0.0, 100.0) / 100; };
    const double fl = lire("flou"), ne = lire("nettete"), vi = lire("vignette"), gr = lire("grain"), gl = lire("glitch");
    if (fl < 1e-4 && ne < 1e-4 && vi < 1e-4 && gr < 1e-4 && gl < 1e-4)
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);
    if (peutEtreHdr(trame)) {
        const auto g = uint32_t(mlt_frame_get_position(trame) + 1);
        return enLumieres(trame, image, format, largeur, hauteur, g_plafond, [&](float *px, int l, int h) {
            image::glitch(px, l, h, gl, g);
            image::flou(px, l, h, fl * h / 25.0);
            image::nettete(px, l, h, ne);
            image::grain(px, l, h, gr, g);
            image::vignette(px, l, h, vi);
        });
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    const int l = *largeur, h = *hauteur;
    const auto graine = uint32_t(mlt_frame_get_position(trame) + 1);
    image::glitch(*image, l, h, gl, graine);
    image::flou(*image, l, h, fl * h / 25.0); // 100 % : un rayon de 4 % de la hauteur
    image::nettete(*image, l, h, ne);
    image::grain(*image, l, h, gr, graine);
    image::vignette(*image, l, h, vi);
    return 0;
}

mlt_frame styleProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, styleImage);
    return trame;
}

mlt_filter styleInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = styleProcess;
    return f;
}

// ---------- pixane_pile : effets Pixane ajoutés au clip (lueur, VHS, tourbillon…), voir effets_image.h ---------------
// propriété « pile » : « id v1 v2 …;id … », appliqués dans l'ordre

int pileImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const char *texte = mlt_properties_get(p, "pile");
    std::vector<effets::Element> pile = effets::lirePile(texte ? texte : "");
    { // images clés : « cle.<effet>.<réglage> » remplace la valeur fixe
        const mlt_position pos = mlt_filter_get_position(filtre, trame);
        const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
        char nom[48];
        for (size_t j = 0; j < pile.size(); ++j)
            for (size_t k = 0; k < pile[j].valeurs.size(); ++k) {
                std::snprintf(nom, sizeof nom, "cle.%zu.%zu", j, k);
                if (mlt_properties_get(p, nom))
                    pile[j].valeurs[k] = mlt_properties_anim_get_double(p, nom, pos, longueur);
            }
    }
    if (pile.empty())
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);
    if (peutEtreHdr(trame)) {
        const mlt_position pos = mlt_filter_get_position(filtre, trame);
        const double fps = mlt_profile_fps(mlt_service_profile(MLT_FILTER_SERVICE(filtre)));
        return enLumieres(trame, image, format, largeur, hauteur, g_plafond, [&](float *px, int l, int h) {
            for (const effets::Element &e : pile)
                effets::appliquer(e.id, px, l, h, e.valeurs, fps > 0 ? pos / fps : 0, uint32_t(pos + 1));
        });
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const double fps = mlt_profile_fps(mlt_service_profile(MLT_FILTER_SERVICE(filtre)));
    const double temps = fps > 0 ? pos / fps : 0;
    const auto graine = uint32_t(pos + 1);
    for (const effets::Element &e : pile)
        effets::appliquer(e.id, *image, *largeur, *hauteur, e.valeurs, temps, graine);
    return 0;
}

mlt_frame pileProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, pileImage);
    return trame;
}

mlt_filter pileInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = pileProcess;
    return f;
}

// ---------- pixane_incrustation : fond vert, masque ------------------------------------------------------------

int incrustationImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    auto lire = [&](const char *nom, double mini, double maxi) {
        return std::clamp(mlt_properties_anim_get_double(p, nom, pos, longueur), mini, maxi) / 100;
    };
    auto calculer = [&](auto *px, int l, int h) {
        if (mlt_properties_get_int(p, "incruster"))
            image::incrustation(px, l, h, uint32_t(mlt_properties_get_int(p, "couleur")) & 0xFFFFFF,
                                lire("tolerance", 0, 100), lire("douceur", 0, 100), lire("debordement", 0, 100));
        if (const int forme = mlt_properties_get_int(p, "masque"); forme > 0)
            image::masque(px, l, h, forme, lire("masque_x", -100, 200), lire("masque_y", -100, 200),
                          lire("masque_l", 0, 300), lire("masque_h", 0, 300), lire("masque_douceur", 0, 100),
                          mlt_properties_get_int(p, "masque_inverse") != 0);
    };
    if (peutEtreHdr(trame))
        return enLumieres(trame, image, format, largeur, hauteur, SANS_PLAFOND, calculer);
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    calculer(*image, *largeur, *hauteur);
    return 0;
}

mlt_frame incrustationProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, incrustationImage);
    return trame;
}

mlt_filter incrustationInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = incrustationProcess;
    return f;
}

// ---------- pixane_recadrage ----------------------------------------------------------------------------------
// bords retirés (gauche, droite, haut, bas, en % de l'image) : rendus transparents (on voit les pistes du dessous)

int recadrageImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur,
                   int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    const mlt_position longueur = mlt_filter_get_length2(filtre, trame);
    auto lire = [&](const char *nom) { return mlt_properties_anim_get_double(p, nom, pos, longueur); }; // images clés
    const double g = std::clamp(lire("gauche"), 0.0, 100.0);
    const double d = std::clamp(lire("droite"), 0.0, 100.0);
    const double h = std::clamp(lire("haut"), 0.0, 100.0);
    const double b = std::clamp(lire("bas"), 0.0, 100.0);
    if (g + d + h + b < 1e-4)
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    if (peutEtreHdr(trame)) {
        int16_t *px = lireTravail(trame, image, format, largeur, hauteur);
        if (!px)
            return 1;
        const int L = *largeur, H = *hauteur;
        const int x0 = std::clamp(int(std::lround(L * g / 100)), 0, L), x1 = std::clamp(L - int(std::lround(L * d / 100)), x0, L);
        const int y0 = std::clamp(int(std::lround(H * h / 100)), 0, H), y1 = std::clamp(H - int(std::lround(H * b / 100)), y0, H);
        for (int y = 0; y < H; ++y) {
            int16_t *ligne = px + size_t(y) * L * 4;
            const bool vide = y < y0 || y >= y1;
            std::fill(ligne, ligne + size_t(vide ? L : x0) * 4, int16_t(0));
            std::fill(ligne + size_t(vide ? L : x1) * 4, ligne + size_t(L) * 4, int16_t(0));
        }
        return 0;
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    const int L = *largeur, H = *hauteur;
    const int x0 = std::clamp(int(std::lround(L * g / 100)), 0, L);
    const int x1 = std::clamp(L - int(std::lround(L * d / 100)), x0, L);
    const int y0 = std::clamp(int(std::lround(H * h / 100)), 0, H);
    const int y1 = std::clamp(H - int(std::lround(H * b / 100)), y0, H);
    uint8_t *px = *image;
    // image opaque avant le recadrage (vidéo ordinaire) : il reste un rectangle plein, posé tel quel par pixane_melange
    bool opaque = x1 > x0 && y1 > y0;
    for (int y = y0; y < y1 && opaque; y += 7)
        for (int x = x0; x < x1 && opaque; x += 61)
            opaque = px[(size_t(y) * L + x) * 4 + 3] == 255;
    for (int y = 0; y < H; ++y) {
        uint8_t *ligne = px + size_t(y) * L * 4;
        if (y < y0 || y >= y1) {
            std::memset(ligne, 0, size_t(L) * 4);
            continue;
        }
        if (x0 > 0)
            std::memset(ligne, 0, size_t(x0) * 4);
        if (x1 < L)
            std::memset(ligne + size_t(x1) * 4, 0, size_t(L - x1) * 4);
    }
    mlt_properties pt = MLT_FRAME_PROPERTIES(trame);
    mlt_properties_set_int(pt, "pixane.plein", opaque ? 1 : 0);
    if (opaque) {
        mlt_properties_set_int(pt, "pixane.plein_x0", x0);
        mlt_properties_set_int(pt, "pixane.plein_y0", y0);
        mlt_properties_set_int(pt, "pixane.plein_x1", x1);
        mlt_properties_set_int(pt, "pixane.plein_y1", y1);
        mlt_properties_set_int(pt, "pixane.plein_l", L);
        mlt_properties_set_int(pt, "pixane.plein_h", H);
    }
    return 0;
}

mlt_frame recadrageProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, recadrageImage);
    return trame;
}

mlt_filter recadrageInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = recadrageProcess;
    return f;
}

// ---------- pixane_retourner ---------------------------------------------------------------------------------
// miroir : « sens » 1 = de gauche à droite, 2 = de haut en bas, 3 = les deux

int retournerImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    const int sens = mlt_properties_get_int(MLT_FILTER_PROPERTIES(filtre), "sens") & 3;
    auto retourner = [&](auto *px) { // un élément par pixel
        const int L = *largeur, H = *hauteur;
        if (sens & 1)
            image::parLignes(H, size_t(L) * H, [&](int a, int b) {
                for (int y = a; y < b; ++y)
                    std::reverse(px + size_t(y) * L, px + size_t(y) * L + L);
            });
        if (sens & 2)
            for (int y = 0; y < H / 2; ++y)
                std::swap_ranges(px + size_t(y) * L, px + size_t(y) * L + L, px + size_t(H - 1 - y) * L);
        return 0;
    };
    if (peutEtreHdr(trame)) {
        int16_t *px = lireTravail(trame, image, format, largeur, hauteur);
        return px ? retourner(reinterpret_cast<uint64_t *>(px)) : 1;
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba || !sens)
        return erreur;
    return retourner(reinterpret_cast<uint32_t *>(*image));
}

mlt_frame retournerProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, retournerImage);
    return trame;
}

mlt_filter retournerInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = retournerProcess;
    return f;
}

// numéro de l'image du fichier, sans dépasser la fin du clip (voir pixane_bornes) ; pas = images du fichier par position
int dansLesBornes(mlt_frame trame, int numero, double pas)
{
    mlt_properties f = MLT_FRAME_PROPERTIES(trame);
    if (!mlt_properties_exists(f, "pixane.fin"))
        return numero;
    const int premiere = int(std::lround(mlt_properties_get_int(f, "pixane.debut") * pas));
    const int derniere = int(std::lround(mlt_properties_get_int(f, "pixane.fin") * pas)) - 1;
    return std::min(numero, std::max(premiere, derniere));
}

// ---------- pixane_detourage ---------------------------------------------------------------------------------
// Rend transparent ce qui n'est pas la personne, d'après les masques calculés par pixane-ia (fichier .masque, voir
// ia_detourage.cpp). Le filtre est posé sur l'enveloppe du clip : « decalage » = image de la source à la position 0
// de l'enveloppe ; vitesse, inverse, duree_fichier, figee : comme ClipPose::imageFichier ; ips = cadence du montage.
// Sans fichier de masques (calcul pas fini) : l'image passe telle quelle.

struct Masques {
    std::mutex verrou;
    FILE *f = nullptr;
    uint32_t largeur = 0, hauteur = 0;
    double ips = 25;
    std::vector<uint64_t> table; // début de chaque masque, puis la fin
    int dernier = -1;
    std::vector<uint8_t> masque, tampon;

    ~Masques()
    {
        if (f)
            std::fclose(f);
    }
    bool ouvrir(const char *chemin)
    {
#ifdef _WIN32
        const int n = MultiByteToWideChar(CP_UTF8, 0, chemin, -1, nullptr, 0);
        std::wstring w(n > 0 ? n - 1 : 0, L'\0');
        if (n > 1)
            MultiByteToWideChar(CP_UTF8, 0, chemin, -1, w.data(), n);
        f = _wfopen(w.c_str(), L"rb");
#else
        f = std::fopen(chemin, "rb");
#endif
        if (!f)
            return false;
        char marque[8];
        if (std::fread(marque, 1, 8, f) != 8 || std::memcmp(marque, "PXMASQ01", 8) != 0
            || std::fread(&largeur, 4, 1, f) != 1 || std::fread(&hauteur, 4, 1, f) != 1 || std::fread(&ips, 8, 1, f) != 1)
            return false;
        uint64_t posTable = 0;
        uint32_t nombre = 0;
        if (_fseeki64(f, -20, SEEK_END) != 0 || std::fread(&posTable, 8, 1, f) != 1 || std::fread(&nombre, 4, 1, f) != 1)
            return false;
        if (nombre == 0 || largeur == 0 || hauteur == 0 || ips <= 0)
            return false;
        table.resize(size_t(nombre) + 1);
        if (_fseeki64(f, int64_t(posTable), SEEK_SET) != 0 || std::fread(table.data(), 8, table.size(), f) != table.size())
            return false;
        masque.resize(size_t(largeur) * hauteur);
        return true;
    }
    int nombre() const { return int(table.size()) - 1; }
    // copie le masque n° i dans « sortie » ; false si illisible
    bool lire(int i, std::vector<uint8_t> &sortie)
    {
        std::lock_guard<std::mutex> v(verrou);
        i = std::clamp(i, 0, nombre() - 1);
        if (i != dernier) {
            const uint64_t debut = table[i], fin = table[i + 1];
            if (fin <= debut)
                return false;
            tampon.resize(size_t(fin - debut));
            if (_fseeki64(f, int64_t(debut), SEEK_SET) != 0 || std::fread(tampon.data(), 1, tampon.size(), f) != tampon.size())
                return false;
            uLongf taille = uLongf(masque.size());
            if (uncompress(masque.data(), &taille, tampon.data(), uLong(tampon.size())) != Z_OK || taille != masque.size())
                return false;
            dernier = i;
        }
        sortie = masque;
        return true;
    }
};

void detruireMasques(void *m)
{
    delete static_cast<Masques *>(m);
}

int detourageImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);

    // fichier de masques ouvert une fois (puis gardé par le filtre)
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *m = static_cast<Masques *>(mlt_properties_get_data(p, "_masques", nullptr));
    if (!m && !mlt_properties_get_int(p, "_essaye")) {
        mlt_properties_set_int(p, "_essaye", 1);
        const char *chemin = mlt_properties_get(p, "masque");
        auto *nouveau = new Masques;
        if (chemin && nouveau->ouvrir(chemin)) {
            m = nouveau;
            mlt_properties_set_data(p, "_masques", m, 0, detruireMasques, nullptr);
        } else {
            delete nouveau;
        }
    }
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    if (!m)
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    // image du fichier (à vitesse normale) montrée ici, puis son temps -> numéro du masque
    const double vitesse = mlt_properties_get_double(p, "vitesse") > 0 ? mlt_properties_get_double(p, "vitesse") : 1.0;
    const int figee = mlt_properties_get(p, "figee") ? mlt_properties_get_int(p, "figee") : -1;
    const double dureeFichier = std::max(1, mlt_properties_get_int(p, "duree_fichier"));
    double imageFichier;
    if (figee >= 0) {
        imageFichier = figee;
    } else {
        const double f = (mlt_properties_get_int(p, "decalage") + pos) * vitesse;
        imageFichier = std::clamp(mlt_properties_get_int(p, "inverse") ? dureeFichier - 1 - f : f, 0.0, dureeFichier - 1);
    }
    const double ips = mlt_properties_get_double(p, "ips") > 0 ? mlt_properties_get_double(p, "ips") : 25.0;
    const int numero = dansLesBornes(trame, int(std::lround(imageFichier / ips * m->ips)), vitesse / ips * m->ips);
    std::vector<uint8_t> masque;
    if (!m->lire(numero, masque))
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    if (peutEtreHdr(trame)) {
        const int ml = int(m->largeur), mh = int(m->hauteur);
        return opaciteTravail(trame, image, format, largeur, hauteur, [&](int x, int y) { // largeur et hauteur lues d'abord
            const float fx = std::clamp((x + 0.5f) * ml / *largeur - 0.5f, 0.f, ml - 1.f), fy = std::clamp((y + 0.5f) * mh / *hauteur - 0.5f, 0.f, mh - 1.f);
            const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, ml - 1), y1 = std::min(y0 + 1, mh - 1);
            auto v = [&](int i, int j) { return float(masque[size_t(j) * ml + i]); };
            const float a = v(x0, y0) + (v(x1, y0) - v(x0, y0)) * (fx - x0), b = v(x0, y1) + (v(x1, y1) - v(x0, y1)) * (fx - x0);
            return (a + (b - a) * (fy - y0)) / 255;
        });
    }
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    const int L = *largeur, H = *hauteur;
    const int ml = int(m->largeur), mh = int(m->hauteur);
    // masque agrandi (bilinéaire) à la taille de l'image ; l'alpha de l'image est multiplié par le masque
    std::vector<int> x0(L), x1(L), ax(L);
    for (int x = 0; x < L; ++x) {
        const double fx = std::clamp((x + 0.5) * ml / L - 0.5, 0.0, ml - 1.0);
        x0[x] = int(fx);
        x1[x] = std::min(x0[x] + 1, ml - 1);
        ax[x] = int((fx - x0[x]) * 256);
    }
    uint8_t *px = *image;
    for (int y = 0; y < H; ++y) {
        const double fy = std::clamp((y + 0.5) * mh / H - 0.5, 0.0, mh - 1.0);
        const int y0 = int(fy), y1 = std::min(y0 + 1, mh - 1);
        const int ay = int((fy - y0) * 256);
        const uint8_t *l0 = masque.data() + size_t(y0) * ml, *l1 = masque.data() + size_t(y1) * ml;
        uint8_t *ligne = px + size_t(y) * L * 4;
        for (int x = 0; x < L; ++x) {
            const int haut = l0[x0[x]] * (256 - ax[x]) + l0[x1[x]] * ax[x];
            const int bas = l1[x0[x]] * (256 - ax[x]) + l1[x1[x]] * ax[x];
            const int v = (haut * (256 - ay) + bas * ay) >> 16; // 0 à 255
            ligne[x * 4 + 3] = uint8_t((ligne[x * 4 + 3] * v + 127) / 255);
        }
    }
    return 0;
}

mlt_frame detourageProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, detourageImage);
    return trame;
}

mlt_filter detourageInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = detourageProcess;
    return f;
}

// ---------- pixane_texte ------------------------------------------------------------------------------------
// Enlève un texte : recolle par-dessus l'image les parties refaites par pixane-ia (fichier .texte, voir ia_texte.cpp).
// Mêmes réglages que pixane_detourage (« texte » = chemin du fichier). Sans fichier (calcul pas fini) : l'image passe
// telle quelle.

struct Retouches {
    std::mutex verrou;
    FILE *f = nullptr;
    uint32_t largeur = 0, hauteur = 0;
    double ips = 25;
    int premiere = 0;
    std::vector<std::pair<uint64_t, uint32_t>> table;
    int dernier = -1;
    int rx = 0, ry = 0, rl = 0, rh = 0;
    std::vector<uint8_t> pixels, tampon; // RGBA du rectangle

    ~Retouches()
    {
        if (f)
            std::fclose(f);
    }
    bool ouvrir(const char *chemin)
    {
#ifdef _WIN32
        const int n = MultiByteToWideChar(CP_UTF8, 0, chemin, -1, nullptr, 0);
        std::wstring w(n > 0 ? n - 1 : 0, L'\0');
        if (n > 1)
            MultiByteToWideChar(CP_UTF8, 0, chemin, -1, w.data(), n);
        f = _wfopen(w.c_str(), L"rb");
#else
        f = std::fopen(chemin, "rb");
#endif
        if (!f)
            return false;
        char marque[8];
        if (std::fread(marque, 1, 8, f) != 8 || std::memcmp(marque, "PXTEXT01", 8) != 0
            || std::fread(&largeur, 4, 1, f) != 1 || std::fread(&hauteur, 4, 1, f) != 1 || std::fread(&ips, 8, 1, f) != 1)
            return false;
        uint64_t posTable = 0;
        int32_t p = 0;
        uint32_t nombre = 0;
        if (_fseeki64(f, -24, SEEK_END) != 0 || std::fread(&posTable, 8, 1, f) != 1 || std::fread(&p, 4, 1, f) != 1
            || std::fread(&nombre, 4, 1, f) != 1)
            return false;
        if (largeur == 0 || hauteur == 0 || ips <= 0 || nombre > 10000000)
            return false;
        premiere = p;
        table.resize(nombre);
        if (_fseeki64(f, int64_t(posTable), SEEK_SET) != 0)
            return false;
        for (auto &[debut, taille] : table)
            if (std::fread(&debut, 8, 1, f) != 1 || std::fread(&taille, 4, 1, f) != 1)
                return false;
        return true;
    }
    // Charge la retouche de l'image n° i ; false s'il n'y en a pas.
    bool lire(int i)
    {
        i -= premiere;
        if (i < 0 || i >= int(table.size()) || table[i].second <= 16)
            return false;
        if (i == dernier)
            return true;
        dernier = -1;
        tampon.resize(table[i].second);
        if (_fseeki64(f, int64_t(table[i].first), SEEK_SET) != 0 || std::fread(tampon.data(), 1, tampon.size(), f) != tampon.size())
            return false;
        int32_t r[4];
        std::memcpy(r, tampon.data(), 16);
        if (r[2] <= 0 || r[3] <= 0 || r[0] < 0 || r[1] < 0 || uint32_t(r[0] + r[2]) > largeur || uint32_t(r[1] + r[3]) > hauteur)
            return false;
        pixels.resize(size_t(r[2]) * r[3] * 4);
        uLongf taille = uLongf(pixels.size());
        if (uncompress(pixels.data(), &taille, tampon.data() + 16, uLong(tampon.size() - 16)) != Z_OK || taille != pixels.size())
            return false;
        rx = r[0];
        ry = r[1];
        rl = r[2];
        rh = r[3];
        dernier = i;
        return true;
    }
};

void detruireRetouches(void *r)
{
    delete static_cast<Retouches *>(r);
}

// Exportation HDR : la retouche, calculée en couleurs normales, retrouve les lumières de la vidéo HDR (l'inverse de ce que
// l'IA a lu) ; sur un clip normal, elle garde ses couleurs.
int texteTravail(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, const Retouches &r)
{
    const bool deHdr = mlt_properties_get_int(MLT_FRAME_PROPERTIES(trame), "pixane.source_hdr") != 0;
    int16_t *px = lireTravail(trame, image, format, largeur, hauteur);
    if (!px)
        return 1;
    const int L = *largeur, H = *hauteur, rl = r.rl, rh = r.rh;
    std::vector<float> q(size_t(rl) * rh * 4); // retouche en image de travail
    image::parLignes(rh, size_t(rl) * rh, [&](int a, int b) {
        uint32_t memo = 0;
        float couleur[3] = {0, 0, 0};
        for (size_t i = size_t(a) * rl * 4; i < size_t(b) * rl * 4; i += 4) {
            const uint8_t *s = r.pixels.data() + i;
            if (!s[3])
                continue;
            const uint32_t c = 0x1000000u | uint32_t(s[0]) << 16 | uint32_t(s[1]) << 8 | s[2];
            if (c != memo) {
                memo = c;
                if (deHdr)
                    CourbesHdr::lui().depuisNormale(s, couleur, g_plafond / 255);
                for (int k = 0; k < 3; ++k)
                    couleur[k] = deHdr ? couleur[k] * TRAVAIL : s[k] * (TRAVAIL / 255.f);
            }
            std::copy_n(couleur, 3, q.data() + i);
            q[i + 3] = s[3] / 255.f;
        }
    });
    const double sx = double(L) / r.largeur, sy = double(H) / r.hauteur;
    const int x0 = std::max(0, int(std::floor(r.rx * sx))), x1 = std::min(L, int(std::ceil((r.rx + rl) * sx)));
    const int y0 = std::max(0, int(std::floor(r.ry * sy))), y1 = std::min(H, int(std::ceil((r.ry + rh) * sy)));
    image::parLignes(std::max(0, y1 - y0), size_t(std::max(0, x1 - x0)) * std::max(0, y1 - y0), [&](int a, int b) {
        for (int y = y0 + a; y < y0 + b; ++y) {
            const double fy = std::clamp((y + 0.5) / sy - 0.5 - r.ry, 0.0, rh - 1.0);
            const int ya = int(fy), yb = std::min(ya + 1, rh - 1);
            const float ay = float(fy - ya);
            for (int x = x0; x < x1; ++x) {
                const double fx = std::clamp((x + 0.5) / sx - 0.5 - r.rx, 0.0, rl - 1.0);
                const int xa = int(fx), xb = std::min(xa + 1, rl - 1);
                const float ax = float(fx - xa);
                const float *p[4] = {q.data() + (size_t(ya) * rl + xa) * 4, q.data() + (size_t(ya) * rl + xb) * 4,
                                     q.data() + (size_t(yb) * rl + xa) * 4, q.data() + (size_t(yb) * rl + xb) * 4};
                const float w[4] = {(1 - ax) * (1 - ay), ax * (1 - ay), (1 - ax) * ay, ax * ay};
                float v[3] = {0, 0, 0}, part = 0;
                for (int i = 0; i < 4; ++i) {
                    const float o = p[i][3] * w[i];
                    part += o;
                    for (int k = 0; k < 3; ++k)
                        v[k] += p[i][k] * o;
                }
                if (part <= 0)
                    continue;
                int16_t *d = px + (size_t(y) * L + x) * 4;
                if (deHdr) { // là où la retouche n'a rien changé, la vidéo garde ses vraies valeurs (couleurs très vives, 10 bits)
                    float f[3], avant[3], c[3], ecart = 0;
                    const int16_t rendu[3] = {int16_t(std::clamp(v[0] / part, -32767.f, 32767.f)), int16_t(std::clamp(v[1] / part, -32767.f, 32767.f)),
                                              int16_t(std::clamp(v[2] / part, -32767.f, 32767.f))};
                    CourbesHdr::lui().force(d, f);
                    CourbesHdr::lui().normaleDeForces(f, avant);
                    CourbesHdr::lui().force(rendu, f);
                    CourbesHdr::lui().normaleDeForces(f, c);
                    // une composante presque nulle à côté des autres (vert vif : rouge à 0 ou 3) ne se voit pas : pas comptée
                    const float haut = std::max({c[0], c[1], c[2], avant[0], avant[1], avant[2]});
                    for (int k = 0; k < 3; ++k)
                        if (std::max(c[k], avant[k]) > 0.04f * haut)
                            ecart = std::max(ecart, std::abs(c[k] - avant[k]));
                    part *= std::clamp((ecart - 2) / 4, 0.f, 1.f); // jusqu'à 2 niveaux sur 255 : pareil ; dès 6 : la retouche
                    for (int k = 0; k < 3; ++k)
                        v[k] = float(rendu[k]) * part;
                }
                for (int k = 0; k < 3; ++k)
                    d[k] = int16_t(std::lrintf(std::clamp(d[k] * (1 - part) + v[k], -32767.f, 32767.f)));
            }
        }
    });
    return 0;
}

int texteImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);

    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *r = static_cast<Retouches *>(mlt_properties_get_data(p, "_retouches", nullptr));
    if (!r && !mlt_properties_get_int(p, "_essaye")) {
        mlt_properties_set_int(p, "_essaye", 1);
        const char *chemin = mlt_properties_get(p, "texte");
        auto *nouveau = new Retouches;
        if (chemin && nouveau->ouvrir(chemin)) {
            r = nouveau;
            mlt_properties_set_data(p, "_retouches", r, 0, detruireRetouches, nullptr);
        } else {
            delete nouveau;
        }
    }
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));
    if (!r)
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    // image du fichier montrée ici (comme pixane_detourage), puis son numéro dans le fichier .texte
    const double vitesse = mlt_properties_get_double(p, "vitesse") > 0 ? mlt_properties_get_double(p, "vitesse") : 1.0;
    const int figee = mlt_properties_get(p, "figee") ? mlt_properties_get_int(p, "figee") : -1;
    const double dureeFichier = std::max(1, mlt_properties_get_int(p, "duree_fichier"));
    double imageFichier;
    if (figee >= 0) {
        imageFichier = figee;
    } else {
        const double f = (mlt_properties_get_int(p, "decalage") + pos) * vitesse;
        imageFichier = std::clamp(mlt_properties_get_int(p, "inverse") ? dureeFichier - 1 - f : f, 0.0, dureeFichier - 1);
    }
    const double ips = mlt_properties_get_double(p, "ips") > 0 ? mlt_properties_get_double(p, "ips") : 25.0;
    const int numero = dansLesBornes(trame, int(std::lround(imageFichier / ips * r->ips)), vitesse / ips * r->ips);

    std::lock_guard<std::mutex> verrou(r->verrou);
    if (!r->lire(numero))
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);
    if (peutEtreHdr(trame))
        return texteTravail(trame, image, format, largeur, hauteur, *r);
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    const int L = *largeur, H = *hauteur;
    const double sx = double(L) / r->largeur, sy = double(H) / r->hauteur;
    const int x0 = std::max(0, int(std::floor(r->rx * sx))), x1 = std::min(L, int(std::ceil((r->rx + r->rl) * sx)));
    const int y0 = std::max(0, int(std::floor(r->ry * sy))), y1 = std::min(H, int(std::ceil((r->ry + r->rh) * sy)));
    const uint8_t *q = r->pixels.data();
    const int rl = r->rl, rh = r->rh;
    uint8_t *px = *image;
    const bool memeTaille = std::abs(sx - 1) < 1e-9 && std::abs(sy - 1) < 1e-9;
    for (int y = y0; y < y1; ++y) {
        uint8_t *ligne = px + size_t(y) * L * 4;
        if (memeTaille) {
            const uint8_t *src = q + (size_t(y - r->ry) * rl + (x0 - r->rx)) * 4;
            for (int x = x0; x < x1; ++x, src += 4) {
                const int a = src[3];
                if (!a)
                    continue;
                uint8_t *d = ligne + x * 4;
                for (int c = 0; c < 3; ++c)
                    d[c] = uint8_t((d[c] * (255 - a) + src[c] * a + 127) / 255);
            }
            continue;
        }
        // autre taille (aperçu, copie allégée) : interpolation bilinéaire, couleurs prémultipliées par la transparence
        const double fy = std::clamp((y + 0.5) / sy - 0.5 - r->ry, 0.0, rh - 1.0);
        const int ya = int(fy), yb = std::min(ya + 1, rh - 1);
        const double ay = fy - ya;
        for (int x = x0; x < x1; ++x) {
            const double fx = std::clamp((x + 0.5) / sx - 0.5 - r->rx, 0.0, rl - 1.0);
            const int xa = int(fx), xb = std::min(xa + 1, rl - 1);
            const double ax = fx - xa;
            const uint8_t *p00 = q + (size_t(ya) * rl + xa) * 4, *p01 = q + (size_t(ya) * rl + xb) * 4;
            const uint8_t *p10 = q + (size_t(yb) * rl + xa) * 4, *p11 = q + (size_t(yb) * rl + xb) * 4;
            const double w00 = (1 - ax) * (1 - ay) * p00[3], w01 = ax * (1 - ay) * p01[3];
            const double w10 = (1 - ax) * ay * p10[3], w11 = ax * ay * p11[3];
            const double a = (w00 + w01 + w10 + w11) / 255.0;
            if (a <= 0)
                continue;
            uint8_t *d = ligne + x * 4;
            for (int c = 0; c < 3; ++c) {
                const double v = (p00[c] * w00 + p01[c] * w01 + p10[c] * w10 + p11[c] * w11) / 255.0; // prémultiplié
                d[c] = uint8_t(std::clamp(d[c] * (1 - a) + v + 0.5, 0.0, 255.0));
            }
        }
    }
    return 0;
}

mlt_frame texteProcess(mlt_filter filtre, mlt_frame trame)
{
    if (g_hdr && trcHdr(mlt_properties_get_int(MLT_FRAME_PROPERTIES(trame), "color_trc")))
        mlt_properties_set_int(MLT_FRAME_PROPERTIES(trame), "pixane.source_hdr", 1);
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, texteImage);
    return trame;
}

mlt_filter texteInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = texteProcess;
    return f;
}

// ---------- pixane_defile -------------------------------------------------------------------------------------
// Générique ou texte défilant : fait glisser un texte dessiné une seule fois (fichier « .defile » de titres.cpp : tuiles
// RGBA prémultipliées, compressées par zlib). Réglages : fichier, horizontal, depart (place du texte à l'image 0), pas
// (pixels par image), decalage (image du texte à la position 0), largeur, hauteur (taille du dessin), bande_y, bande_h,
// bande (#aarrggbb : bandeau fixe sur toute la largeur).

struct Defile {
    struct Tuile {
        int32_t x = 0, y = 0, l = 0, h = 0;
        uint64_t debut = 0;
        uint32_t taille = 0;
    };
    FILE *f = nullptr;
    std::vector<Tuile> tuiles;
    std::map<size_t, std::shared_ptr<std::vector<uint8_t>>> pretes;
    std::mutex verrou;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0; // tout le texte

    ~Defile()
    {
        if (f)
            std::fclose(f);
    }
    bool ouvrir(const char *chemin)
    {
#ifdef _WIN32
        const int n = MultiByteToWideChar(CP_UTF8, 0, chemin, -1, nullptr, 0);
        std::wstring w(n > 0 ? n : 1, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, chemin, -1, w.data(), n);
        f = _wfopen(w.c_str(), L"rb");
#else
        f = std::fopen(chemin, "rb");
#endif
        char marque[8];
        uint32_t nombre = 0;
        if (!f || std::fread(marque, 1, 8, f) != 8 || std::memcmp(marque, "PXDEFI01", 8) != 0
            || std::fread(&nombre, 4, 1, f) != 1 || nombre > 1000000)
            return false;
        tuiles.resize(nombre);
        for (Tuile &t : tuiles) {
            if (std::fread(&t.x, 4, 1, f) != 1 || std::fread(&t.y, 4, 1, f) != 1 || std::fread(&t.l, 4, 1, f) != 1
                || std::fread(&t.h, 4, 1, f) != 1 || std::fread(&t.debut, 8, 1, f) != 1 || std::fread(&t.taille, 4, 1, f) != 1
                || t.l <= 0 || t.h <= 0 || int64_t(t.l) * t.h > 100000000)
                return false;
            const bool premiere = &t == &tuiles.front();
            x0 = premiere ? t.x : std::min(x0, t.x);
            y0 = premiere ? t.y : std::min(y0, t.y);
            x1 = premiere ? t.x + t.l : std::max(x1, t.x + t.l);
            y1 = premiere ? t.y + t.h : std::max(y1, t.y + t.h);
        }
        return true;
    }
    // Fenêtre (x, y, l, h) du texte, RGBA prémultiplié.
    void fenetre(int x, int y, int l, int h, std::vector<uint8_t> &sortie)
    {
        sortie.assign(size_t(l) * h * 4, 0);
        std::vector<std::pair<Tuile, std::shared_ptr<std::vector<uint8_t>>>> ici;
        {
            std::lock_guard<std::mutex> g(verrou);
            for (size_t i = 0; i < tuiles.size(); ++i) {
                const Tuile &t = tuiles[i];
                if (t.x >= x + l + 1024 || t.x + t.l <= x - 1024 || t.y >= y + h + 1024 || t.y + t.h <= y - 1024) {
                    pretes.erase(i); // loin : oubliée
                    continue;
                }
                if (t.x >= x + l || t.x + t.l <= x || t.y >= y + h || t.y + t.h <= y)
                    continue;
                auto &p = pretes[i];
                if (!p) {
                    p = std::make_shared<std::vector<uint8_t>>(size_t(t.l) * t.h * 4, uint8_t(0));
                    std::vector<uint8_t> z(t.taille);
                    uLongf n = uLongf(p->size());
                    if (_fseeki64(f, int64_t(t.debut), SEEK_SET) != 0 || std::fread(z.data(), 1, z.size(), f) != z.size()
                        || uncompress(p->data(), &n, z.data(), uLong(z.size())) != Z_OK || n != p->size())
                        std::fill(p->begin(), p->end(), uint8_t(0));
                }
                ici.emplace_back(t, p);
            }
        }
        for (const auto &[t, p] : ici) {
            const int a = std::max(x, t.x), b = std::min(x + l, t.x + t.l);
            for (int yy = std::max(y, t.y); yy < std::min(y + h, t.y + t.h); ++yy)
                std::memcpy(sortie.data() + (size_t(yy - y) * l + (a - x)) * 4,
                            p->data() + (size_t(yy - t.y) * t.l + (a - t.x)) * 4, size_t(b - a) * 4);
        }
    }
};
void detruireDefile(void *d)
{
    delete static_cast<Defile *>(d);
}

int defileImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int ecriture)
{
    (void)ecriture;
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);

    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *d = static_cast<Defile *>(mlt_properties_get_data(p, "_defile", nullptr));
    if (!d && !mlt_properties_get_int(p, "_essaye")) {
        mlt_properties_set_int(p, "_essaye", 1);
        const char *chemin = mlt_properties_get(p, "fichier");
        auto *nouveau = new Defile;
        if (chemin && nouveau->ouvrir(chemin)) {
            d = nouveau;
            mlt_properties_set_data(p, "_defile", d, 0, detruireDefile, nullptr);
        } else {
            delete nouveau;
        }
    }
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));

    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba || !d)
        return erreur;
    const int L = *largeur, H = *hauteur;
    const int RL = std::max(1, mlt_properties_get_int(p, "largeur")), RH = std::max(1, mlt_properties_get_int(p, "hauteur"));
    const bool horizontal = mlt_properties_get_int(p, "horizontal");
    const double place = mlt_properties_get_double(p, "depart")
                         - (double(pos) + mlt_properties_get_int(p, "decalage")) * mlt_properties_get_double(p, "pas");
    // coin du cadre de l'image dans le texte : partie entière et reste
    const double cx = horizontal ? -place : 0, cy = horizontal ? 0 : -place;
    const int ex = int(std::floor(cx)), ey = int(std::floor(cy));
    const double rx = cx - ex, ry = cy - ey;
    const double sx = double(RL) / L, sy = double(RH) / H; // pixels du dessin par pixel de l'image

    // bandeau fixe
    const double by = mlt_properties_get_double(p, "bande_y"), bh = mlt_properties_get_double(p, "bande_h");
    float bande[4] = {0, 0, 0, 0}; // prémultiplié
    if (const char *c = mlt_properties_get(p, "bande"); bh > 0 && c && c[0] == '#' && std::strlen(c) == 9) {
        const unsigned long v = std::strtoul(c + 1, nullptr, 16);
        const float a = float((v >> 24) & 255);
        bande[0] = float((v >> 16) & 255) * a / 255;
        bande[1] = float((v >> 8) & 255) * a / 255;
        bande[2] = float(v & 255) * a / 255;
        bande[3] = a;
    }

    // partie du texte qui se voit (deux pixels de plus pour le lissage)
    const int fx0 = std::max(ex, d->x0 - 1), fx1 = std::min(ex + RL + 2, d->x1 + 1);
    const int fy0 = std::max(ey, d->y0 - 1), fy1 = std::min(ey + RH + 2, d->y1 + 1);
    const bool visible = fx1 > fx0 && fy1 > fy0;
    std::vector<uint8_t> f;
    const int fl = std::max(0, fx1 - fx0), fh = std::max(0, fy1 - fy0);
    if (visible)
        d->fenetre(fx0, fy0, fl, fh, f);
    auto point = [&](int x, int y) -> const uint8_t * { // dans la fenêtre, ou rien
        static const uint8_t rien[4] = {0, 0, 0, 0};
        return x < 0 || y < 0 || x >= fl || y >= fh ? rien : f.data() + (size_t(y) * fl + x) * 4;
    };
    const bool memeTaille = L == RL && H == RH;
    // réduction (aperçu) : plusieurs points par pixel, pour ne pas hacher les lettres
    const int nx = memeTaille ? 1 : std::clamp(int(std::ceil(sx)), 1, 4), ny = memeTaille ? 1 : std::clamp(int(std::ceil(sy)), 1, 4);
    for (int y = 0; y < H; ++y) {
        // part du bandeau sur cette ligne
        const double ya = y * sy, yb = (y + 1) * sy;
        const float part = bh > 0 ? float(std::clamp((std::min(yb, by + bh) - std::max(ya, by)) / sy, 0.0, 1.0)) : 0.0f;
        const bool texteIci = visible && ya + ey + 2 >= fy0 - sy && ya + ey <= fy1 + sy;
        if (part <= 0 && !texteIci)
            continue;
        uint8_t *ligne = *image + size_t(y) * L * 4;
        int xa = 0, xb = L;
        if (part <= 0) { // seulement les colonnes du texte
            xa = std::clamp(int(std::floor((fx0 - cx) / sx)) - 1, 0, L);
            xb = std::clamp(int(std::ceil((fx1 - cx) / sx)) + 1, 0, L);
        }
        for (int x = xa; x < xb; ++x) {
            float s[4] = {0, 0, 0, 0};
            if (texteIci) {
                for (int j = 0; j < ny; ++j)
                    for (int i = 0; i < nx; ++i) {
                        // place dans la fenêtre du centre de ce point, moins un demi-pixel (interpolation)
                        const double px = (x + (i + 0.5) / nx) * sx - 0.5 + rx + (ex - fx0);
                        const double py = (y + (j + 0.5) / ny) * sy - 0.5 + ry + (ey - fy0);
                        const int ix = int(std::floor(px)), iy = int(std::floor(py));
                        const float ax = float(px - ix), ay = float(py - iy);
                        const uint8_t *a = point(ix, iy), *b = point(ix + 1, iy), *c = point(ix, iy + 1), *e = point(ix + 1, iy + 1);
                        for (int k = 0; k < 4; ++k)
                            s[k] += (a[k] * (1 - ax) + b[k] * ax) * (1 - ay) + (c[k] * (1 - ax) + e[k] * ax) * ay;
                    }
                for (float &v : s)
                    v /= float(nx * ny);
            }
            if (part > 0) // le texte sur le bandeau
                for (int k = 0; k < 4; ++k)
                    s[k] += bande[k] * part * (1 - s[3] / 255);
            if (s[3] < 0.5f)
                continue;
            uint8_t *o = ligne + size_t(x) * 4;
            for (int k = 0; k < 3; ++k)
                o[k] = uint8_t(std::clamp(s[k] * 255 / s[3] + 0.5f, 0.0f, 255.0f));
            o[3] = uint8_t(std::clamp(s[3] + 0.5f, 0.0f, 255.0f));
        }
    }
    return 0;
}

mlt_frame defileProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, defileImage);
    return trame;
}

mlt_filter defileInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = defileProcess;
    return f;
}

// ---------- pixane_sequence -----------------------------------------------------------------------------------
// Titre animé : une image QOI par morceau (titres::preparer), lue au moment voulu sur un fond transparent. Remplace
// un lecteur par image (des milliers en 4K : mémoire pleine, exportation bloquée). Réglage : liste (« duree|fichier »
// par ligne, dans l'ordre). Garde en mémoire les 4 dernières images lues seulement.

bool lireQoi(const char *chemin, std::vector<uint8_t> &rgba, int &l, int &h)
{
#ifdef _WIN32
    FILE *f = nullptr;
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, chemin, -1, nullptr, 0);
        std::wstring w(size_t(std::max(n, 1)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, chemin, -1, w.data(), n);
        f = _wfopen(w.c_str(), L"rb");
    }
#else
    FILE *f = std::fopen(chemin, "rb");
#endif
    if (!f)
        return false;
    std::vector<uint8_t> d;
    uint8_t tampon[65536];
    size_t n;
    while ((n = std::fread(tampon, 1, sizeof tampon, f)) > 0)
        d.insert(d.end(), tampon, tampon + n);
    std::fclose(f);
    if (d.size() < 22 || std::memcmp(d.data(), "qoif", 4) != 0)
        return false;
    auto be = [&](size_t i) { return uint32_t(d[i]) << 24 | uint32_t(d[i + 1]) << 16 | uint32_t(d[i + 2]) << 8 | d[i + 3]; };
    l = int(be(4));
    h = int(be(8));
    if (l <= 0 || h <= 0 || l > 16384 || h > 16384)
        return false;
    const size_t total = size_t(l) * h;
    rgba.assign(total * 4, 0);
    uint8_t index[64][4] = {};
    uint8_t px[4] = {0, 0, 0, 255};
    size_t p = 14, fin = d.size() - 8;
    int run = 0;
    for (size_t i = 0; i < total; ++i) {
        if (run > 0) {
            --run;
        } else if (p < fin) {
            const uint8_t b1 = d[p++];
            if (b1 == 0xfe) {
                px[0] = d[p++], px[1] = d[p++], px[2] = d[p++];
            } else if (b1 == 0xff) {
                px[0] = d[p++], px[1] = d[p++], px[2] = d[p++], px[3] = d[p++];
            } else if ((b1 & 0xc0) == 0x00) {
                std::memcpy(px, index[b1], 4);
            } else if ((b1 & 0xc0) == 0x40) {
                px[0] += ((b1 >> 4) & 3) - 2, px[1] += ((b1 >> 2) & 3) - 2, px[2] += (b1 & 3) - 2;
            } else if ((b1 & 0xc0) == 0x80) {
                const uint8_t b2 = d[p++];
                const int vg = (b1 & 0x3f) - 32;
                px[0] += vg - 8 + ((b2 >> 4) & 0x0f), px[1] += vg, px[2] += vg - 8 + (b2 & 0x0f);
            } else {
                run = b1 & 0x3f;
                if ((px[0] | px[1] | px[2] | px[3]) == 0) { // suite de pixels vides : déjà à zéro, sautée d'un coup
                    i += size_t(run);
                    run = 0;
                    continue;
                }
            }
            std::memcpy(index[(px[0] * 3 + px[1] * 5 + px[2] * 7 + px[3] * 11) % 64], px, 4);
        }
        std::memcpy(&rgba[i * 4], px, 4);
    }
    return true;
}

struct Sequence {
    struct Image {
        std::string fichier;
        std::shared_ptr<std::vector<uint8_t>> rgba;
        int l = 0, h = 0;
        int x0 = 0, y0 = 0, x1 = -1, y1 = -1; // zone non transparente (vide si x1 < x0)
    };
    std::vector<std::pair<int64_t, std::string>> morceaux; // fin (exclue) du morceau, fichier
    std::vector<Image> pretes;                             // 4 au plus, la plus récente à la fin
    std::mutex verrou;
};

void detruireSequence(void *s) { delete static_cast<Sequence *>(s); }

int sequenceImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *s = static_cast<Sequence *>(mlt_properties_get_data(p, "_sequence", nullptr));
    if (!s) {
        s = new Sequence;
        const char *liste = mlt_properties_get(p, "liste");
        int64_t fin = 0;
        for (const char *c = liste ? liste : ""; *c;) {
            const char *nl = std::strchr(c, '\n');
            const std::string ligne(c, nl ? size_t(nl - c) : std::strlen(c));
            const size_t barre = ligne.find('|');
            if (barre != std::string::npos) {
                fin += std::max(1, std::atoi(ligne.substr(0, barre).c_str()));
                s->morceaux.emplace_back(fin, ligne.substr(barre + 1));
            }
            c = nl ? nl + 1 : c + std::strlen(c);
        }
        mlt_properties_set_data(p, "_sequence", s, 0, detruireSequence, nullptr);
    }
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));

    *format = mlt_image_rgba;
    if (*largeur <= 0 || *hauteur <= 0)
        if (mlt_profile profil = mlt_service_profile(MLT_FILTER_SERVICE(filtre))) {
            *largeur = profil->width;
            *hauteur = profil->height;
        }
    if (*largeur <= 0 || *hauteur <= 0 || s->morceaux.empty())
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    // le fond (une couleur transparente) n'est pas demandé à MLT, qui le remplissait puis le recopiait en entier
    // l'un après l'autre (titre sur une vidéo 4K à la limite du temps réel) : image vide faite ici
    {
        const int taille = *largeur * *hauteur * 4;
        auto *vide = static_cast<uint8_t *>(mlt_pool_alloc(taille));
        if (!vide)
            return 1;
        const size_t pas = size_t(*largeur) * 4;
        image::parLignes(*hauteur, size_t(*largeur) * *hauteur, [=](int a, int b) {
            std::memset(vide + size_t(a) * pas, 0, size_t(b - a) * pas);
        });
        mlt_frame_set_image(trame, vide, taille, mlt_pool_release);
        *image = vide;
    }
    auto it = std::upper_bound(s->morceaux.begin(), s->morceaux.end(), int64_t(std::max<mlt_position>(pos, 0)),
                               [](int64_t v, const auto &m) { return v < m.first; });
    const std::string &fichier = (it == s->morceaux.end() ? s->morceaux.back() : *it).second;
    Sequence::Image im;
    {
        std::lock_guard<std::mutex> g(s->verrou);
        for (auto &x : s->pretes)
            if (x.fichier == fichier)
                im = x;
    }
    if (!im.rgba) {
        im.fichier = fichier;
        im.rgba = std::make_shared<std::vector<uint8_t>>();
        if (!lireQoi(fichier.c_str(), *im.rgba, im.l, im.h))
            return 0;
        im.x0 = im.l, im.y0 = im.h;
        for (int y = 0; y < im.h; ++y) {
            const uint8_t *l = im.rgba->data() + size_t(y) * im.l * 4;
            for (int x = 0; x < im.l; ++x)
                if (l[x * 4 + 3]) {
                    im.x0 = std::min(im.x0, x), im.x1 = std::max(im.x1, x), im.y0 = std::min(im.y0, y), im.y1 = y;
                }
        }
        std::lock_guard<std::mutex> g(s->verrou);
        s->pretes.push_back(im);
        if (s->pretes.size() > 4)
            s->pretes.erase(s->pretes.begin());
    }
    const int L = *largeur, H = *hauteur;
    const uint8_t *src = im.rgba->data();
    if (L == im.l && H == im.h) { // fond déjà transparent : seule la zone du texte est recopiée
        for (int y = im.y0; y <= im.y1 && im.x1 >= im.x0; ++y)
            std::memcpy(*image + (size_t(y) * L + im.x0) * 4, src + (size_t(y) * L + im.x0) * 4, size_t(im.x1 - im.x0 + 1) * 4);
        mlt_properties pt = MLT_FRAME_PROPERTIES(trame);
        mlt_properties_set_int(pt, "pixane.boite", 1); // lue par pixane_melange (pas besoin de chercher le texte)
        mlt_properties_set_int(pt, "pixane.boite_x0", im.x0);
        mlt_properties_set_int(pt, "pixane.boite_y0", im.y0);
        mlt_properties_set_int(pt, "pixane.boite_x1", im.x1);
        mlt_properties_set_int(pt, "pixane.boite_y1", im.y1);
        return 0;
    }
    for (int y = 0; y < H; ++y) { // autre taille : bilinéaire
        const float fy = std::clamp((y + 0.5f) * im.h / H - 0.5f, 0.0f, float(im.h - 1));
        const int y0 = int(fy), y1 = std::min(y0 + 1, im.h - 1);
        const float ay = fy - y0;
        uint8_t *o = *image + size_t(y) * L * 4;
        for (int x = 0; x < L; ++x, o += 4) {
            const float fx = std::clamp((x + 0.5f) * im.l / L - 0.5f, 0.0f, float(im.l - 1));
            const int x0 = int(fx), x1 = std::min(x0 + 1, im.l - 1);
            const float ax = fx - x0;
            const uint8_t *a = src + (size_t(y0) * im.l + x0) * 4, *b = src + (size_t(y0) * im.l + x1) * 4,
                          *c = src + (size_t(y1) * im.l + x0) * 4, *e = src + (size_t(y1) * im.l + x1) * 4;
            for (int k = 0; k < 4; ++k)
                o[k] = uint8_t((a[k] * (1 - ax) + b[k] * ax) * (1 - ay) + (c[k] * (1 - ax) + e[k] * ax) * ay + 0.5f);
        }
    }
    return 0;
}

mlt_frame sequenceProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, sequenceImage);
    return trame;
}

mlt_filter sequenceInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = sequenceProcess;
    return f;
}

// ---------- pixane_visualiseur --------------------------------------------------------------------------------
// Visualiseur audio : dessine les barres d'après le spectre des sons qui jouent au même moment (voir visu_dessin.h).
// « segments » : une ligne par son, « debut;fin;seconde;vitesse;fichier » : de la position « debut » à « fin » (en
// images du filtre), le son du spectre « fichier » est à « seconde » + (position - debut) / ips × vitesse.
// Réglages : style, couleur, couleur2 (#rrggbb), x, y, l, h (zone), barres, gain, ips.

struct Segment {
    int debut = 0, fin = 0;
    double seconde = 0, vitesse = 1;
    std::shared_ptr<const visu::Spectre> spectre;
};
struct Segments {
    std::vector<Segment> liste;
};
void detruireSegments(void *s)
{
    delete static_cast<Segments *>(s);
}

void lireCouleur(const char *c, uint8_t sortie[3])
{
    if (c && c[0] == '#' && std::strlen(c) >= 7) {
        const long v = std::strtol(c + 1, nullptr, 16);
        sortie[0] = uint8_t((v >> 16) & 255);
        sortie[1] = uint8_t((v >> 8) & 255);
        sortie[2] = uint8_t(v & 255);
    }
}

int visualiseurImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur,
                     int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);

    mlt_service_lock(MLT_FILTER_SERVICE(filtre));
    auto *segs = static_cast<Segments *>(mlt_properties_get_data(p, "_segments", nullptr));
    if (!segs) {
        segs = new Segments;
        const char *texte = mlt_properties_get(p, "segments");
        std::string tout = texte ? texte : "";
        size_t debut = 0;
        while (debut < tout.size()) {
            size_t fin = tout.find('\n', debut);
            if (fin == std::string::npos)
                fin = tout.size();
            const std::string ligne = tout.substr(debut, fin - debut);
            debut = fin + 1;
            // quatre nombres, puis le chemin (qui peut contenir des « ; »)
            Segment s;
            size_t a = 0;
            double nombres[4] = {0, 0, 0, 1};
            bool ok = true;
            for (double &n : nombres) {
                const size_t b = ligne.find(';', a);
                if (b == std::string::npos) {
                    ok = false;
                    break;
                }
                n = std::strtod(ligne.substr(a, b - a).c_str(), nullptr);
                a = b + 1;
            }
            if (!ok)
                continue;
            s.debut = int(nombres[0]);
            s.fin = int(nombres[1]);
            s.seconde = nombres[2];
            s.vitesse = nombres[3];
            s.spectre = visu::charger(ligne.substr(a));
            if (s.spectre)
                segs->liste.push_back(s);
        }
        mlt_properties_set_data(p, "_segments", segs, 0, detruireSegments, nullptr);
    }
    mlt_service_unlock(MLT_FILTER_SERVICE(filtre));

    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;

    const double ips = mlt_properties_get_double(p, "ips") > 0 ? mlt_properties_get_double(p, "ips") : 25.0;
    float bandes[visu::BANDES] = {};
    for (const Segment &s : segs->liste)
        if (pos >= s.debut && pos < s.fin)
            s.spectre->valeurs(s.seconde + (pos - s.debut) / ips * s.vitesse, bandes);

    visu::Reglages r;
    r.style = mlt_properties_get_int(p, "style");
    lireCouleur(mlt_properties_get(p, "couleur"), r.c1);
    lireCouleur(mlt_properties_get(p, "couleur2"), r.c2);
    if (mlt_properties_get(p, "l")) {
        r.x = float(mlt_properties_get_double(p, "x"));
        r.y = float(mlt_properties_get_double(p, "y"));
        r.l = float(mlt_properties_get_double(p, "l"));
        r.h = float(mlt_properties_get_double(p, "h"));
    }
    r.cote = mlt_properties_get_int(p, "cote");
    if (mlt_properties_get(p, "barres"))
        r.barres = mlt_properties_get_int(p, "barres");
    if (mlt_properties_get(p, "gain"))
        r.gain = float(mlt_properties_get_double(p, "gain"));
    visu::dessiner(*image, *largeur, *hauteur, r, bandes);
    return 0;
}

mlt_frame visualiseurProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, visualiseurImage);
    return trame;
}

mlt_filter visualiseurInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = visualiseurProcess;
    return f;
}

// --- pixane_particules : neige, pluie, confettis… (voir particules.h) ; « depart » = secondes à la position 0
int particulesImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const mlt_position pos = mlt_filter_get_position(filtre, trame);
    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    const double ips = mlt_properties_get_double(p, "ips") > 0 ? mlt_properties_get_double(p, "ips") : 25.0;
    particules::Reglages r;
    r.type = std::max(0, particules::typeDe(mlt_properties_get(p, "type")));
    uint8_t c[3] = {255, 255, 255}, c2[3] = {255, 176, 46};
    lireCouleur(mlt_properties_get(p, "couleur"), c);
    lireCouleur(mlt_properties_get(p, "couleur2"), c2);
    r.couleur = uint32_t(c[0]) << 16 | uint32_t(c[1]) << 8 | c[2];
    r.couleur2 = uint32_t(c2[0]) << 16 | uint32_t(c2[1]) << 8 | c2[2];
    if (mlt_properties_get(p, "quantite"))
        r.quantite = mlt_properties_get_double(p, "quantite");
    if (mlt_properties_get(p, "taille"))
        r.taille = mlt_properties_get_double(p, "taille");
    if (mlt_properties_get(p, "vitesse"))
        r.vitesse = mlt_properties_get_double(p, "vitesse");
    r.vent = mlt_properties_get_double(p, "vent");
    particules::dessiner(*image, *largeur, *hauteur, mlt_properties_get_double(p, "depart") + pos / ips, r);
    return 0;
}

mlt_frame particulesProcess(mlt_filter filtre, mlt_frame trame)
{
    mlt_frame_push_service(trame, filtre);
    mlt_frame_push_get_image(trame, particulesImage);
    return trame;
}

mlt_filter particulesInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = particulesProcess;
    return f;
}

// --- pixane_mode : marque les images du clip avec son mode de fusion (lu par pixane_melange)
mlt_frame modeProcess(mlt_filter filter, mlt_frame frame)
{
    mlt_properties_set_int(MLT_FRAME_PROPERTIES(frame), "pixane.fusion",
                           mlt_properties_get_int(MLT_FILTER_PROPERTIES(filter), "mode"));
    if (mlt_properties_get_int(MLT_FILTER_PROPERTIES(filter), "melee")) // élément fusionné : HDR et normal peuvent s'y mêler
        mlt_properties_set_int(MLT_FRAME_PROPERTIES(frame), "pixane.melee", 1);
    return frame;
}

mlt_filter modeInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = modeProcess;
    return f;
}

// --- pixane_bornes : première position du clip et position juste après lui, dans son fichier (à la cadence du montage).
// Lues par le lecteur de MLT (dependances/mlt-pixane.patch), pixane_detourage et pixane_texte : une vidéo plus lente que
// le montage ne montre jamais, sur la dernière image du clip, l'image d'après la coupe.
mlt_frame bornesProcess(mlt_filter filter, mlt_frame frame)
{
    mlt_properties p = MLT_FILTER_PROPERTIES(filter), f = MLT_FRAME_PROPERTIES(frame);
    mlt_properties_set_int(f, "pixane.debut", mlt_properties_get_int(p, "premiere"));
    mlt_properties_set_int(f, "pixane.fin", mlt_properties_get_int(p, "suivante"));
    return frame;
}

mlt_filter bornesInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = bornesProcess;
    return f;
}

// --- pixane_melange : pose une piste vidéo sur celles du dessous. Image normale : la transition « affine » de MLT
// (proportions, transparence) ; image marquée d'un mode de fusion : mélange par image::fusionner.
int melangeImage(mlt_frame a, uint8_t **image, mlt_image_format *format, int *width, int *height, int writable)
{
    mlt_frame b = mlt_frame_pop_frame(a);
    const int mode = mlt_properties_get_int(MLT_FRAME_PROPERTIES(b), "pixane.fusion");
    *format = mlt_image_rgba;
    int erreur = mlt_frame_get_image(a, image, format, width, height, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;
    mlt_image_format fb = mlt_image_rgba;
    int lb = *width, hb = *height;
    uint8_t *dessus = nullptr;
    if (mlt_frame_get_image(b, &dessus, &fb, &lb, &hb, 0) == 0 && dessus && fb == mlt_image_rgba && lb == *width && hb == *height)
        image::fusionner(*image, dessus, lb * hb, mode);
    (void)writable;
    return 0;
}

// Exportation en 10 bits sans HDR : une vidéo sans effet, aux proportions du montage et opaque, est prise telle quelle, dans le
// format demandé (Y Cb Cr 10 bits). Faux : pose habituelle, en RVB 8 bits (effets, titres, autres proportions, transparence).
bool image10Bits(mlt_frame a, mlt_frame b, uint8_t **image, mlt_image_format *format, int *width, int *height)
{
    mlt_properties pa = MLT_FRAME_PROPERTIES(a), pb = MLT_FRAME_PROPERTIES(b);
    const mlt_image_format voulu = *format;
    if ((voulu != mlt_image_yuv420p10 && voulu != mlt_image_yuv444p10) || mlt_properties_get_int(pb, "pixane.fusion") != -1
        || mlt_properties_get_int(pb, "test_image") || !mlt_properties_get(pb, "color_trc")) // écrite sur chaque image d'une vidéo
        return false;
    const int courbe = mlt_properties_get_int(pb, "color_trc");
    const int ml = mlt_properties_get_int(pb, "meta.media.width"), mh = mlt_properties_get_int(pb, "meta.media.height");
    const double sar = mlt_properties_get_double(pb, "aspect_ratio") > 0 ? mlt_properties_get_double(pb, "aspect_ratio") : 1.0;
    const double cadre = *height > 0 ? double(*width) / *height * mlt_frame_get_aspect_ratio(a) : 0;
    if (trcHdr(courbe) || ml <= 0 || mh <= 0 || cadre <= 0 || std::abs(ml * sar / mh - cadre) > 0.001 * cadre)
        return false;
    for (int i = 0; i < mlt_properties_count(pb); ++i)
        if (const char *nom = mlt_properties_get_name(pb, i); nom && std::strncmp(nom, "transition.", 11) == 0)
            return false;
    mlt_image_format fb = voulu;
    int lb = *width, hb = *height, na = 0;
    uint8_t *dessus = nullptr;
    if (mlt_frame_get_image(b, &dessus, &fb, &lb, &hb, 0) || !dessus || fb != voulu || lb != *width || hb != *height)
        return false;
    if (const uint8_t *alpha = mlt_frame_get_alpha_size(b, &na); alpha && std::any_of(alpha, alpha + na, [](uint8_t v) { return v != 255; }))
        return false;
    const int taille = mlt_image_format_size(voulu, lb, hb, nullptr);
    auto *copie = static_cast<uint8_t *>(mlt_pool_alloc(taille));
    std::memcpy(copie, dessus, size_t(taille));
    mlt_frame_set_image(a, copie, taille, mlt_pool_release);
    mlt_frame_set_alpha(a, nullptr, 0, nullptr);
    for (const char *nom : {"colorspace", "full_range", "color_trc", "color_primaries"})
        if (mlt_properties_get(pb, nom))
            mlt_properties_set_int(pa, nom, mlt_properties_get_int(pb, nom));
    mlt_properties_set_int(pa, "test_image", 0);
    *image = copie;
    return true;
}

// Image du dessus opaque, pleine image et aux bonnes proportions : elle cache tout le dessous, prise telle quelle
// (sans « affine », qui coûte cher en 4K). Sinon : « affine » (proportions, transparence).
int directImage(mlt_frame a, uint8_t **image, mlt_image_format *format, int *width, int *height, int writable)
{
    mlt_frame b = mlt_frame_pop_frame(a);
    auto *affine = static_cast<mlt_transition>(mlt_frame_pop_service(a));
    mlt_properties pb = MLT_FRAME_PROPERTIES(b);
    if (g_dixBits && image10Bits(a, b, image, format, width, height))
        return 0;
    const int ml = mlt_properties_get_int(pb, "meta.media.width"), mh = mlt_properties_get_int(pb, "meta.media.height");
    const double sar = mlt_properties_get_double(pb, "aspect_ratio") > 0 ? mlt_properties_get_double(pb, "aspect_ratio") : 1.0;
    const double attendu = *width > 0 && *height > 0 ? double(*width) / *height * mlt_frame_get_aspect_ratio(a) : 0;
    // sans taille d'origine (titre, couleur) : l'image est faite à la taille demandée
    const bool proportions = (ml <= 0 && mh <= 0)
                             || (ml > 0 && mh > 0 && attendu > 0 && std::abs(ml * sar / mh - attendu) < 0.01 * attendu);
    const bool sansFusion = mlt_properties_get_int(pb, "pixane.fusion") == -1 || mlt_properties_get_int(pb, "pixane.fusion") == -3;
    // plus grande que l'image (4K exportée en 1080) : réduite ici sur tous les cœurs, puis posée de la même façon
    const double kr = ml > 0 && mh > 0 && *width > 0 && *height > 0
                          ? std::min(1.0, std::min(double(*width) / ml, double(*height) / mh)) : 1.0;
    const int tw = kr < 1 ? std::min(*width, int(std::lround(ml * kr))) : ml;
    const int th = kr < 1 ? std::min(*height, int(std::lround(mh * kr))) : mh;
    static const bool sansReduction = std::getenv("PIXANE_REDUCTION_MLT") != nullptr;
    if (!proportions && sansFusion && ml > 0 && mh > 0 && std::abs(sar - 1) < 1e-9 && !mlt_properties_get_int(pb, "test_image")
        && !std::getenv("PIXANE_SANS_POSE") && (kr >= 1 || !sansReduction) && (tw == *width) != (th == *height)
        && tw <= *width && th <= *height) {
        // autres proportions, même hauteur (ou même largeur) que le montage : l'image se pose au centre telle quelle,
        // sans être redessinée (« affine » la recalculait pixel par pixel : 5 fois plus lent en 4K)
        bool simple = true;
        for (int i = 0; i < mlt_properties_count(pb) && simple; ++i) {
            const char *nom = mlt_properties_get_name(pb, i);
            simple = !(nom && std::strncmp(nom, "transition.", 11) == 0);
        }
        mlt_image_format fb = mlt_image_rgba;
        int lb = ml, hb = mh;
        uint8_t *dessus = nullptr;
        std::vector<uint8_t> reduite;
        if (simple && mlt_frame_get_image(b, &dessus, &fb, &lb, &hb, 0) == 0 && dessus && fb == mlt_image_rgba
            && lb == ml && hb == mh && (tw != ml || th != mh) && !mlt_properties_get_int(pb, "pixane.compose")) {
            reduite = reduireRgba(dessus, lb, hb, tw, th);
            dessus = reduite.data();
            lb = tw;
            hb = th;
        }
        if (simple && dessus && fb == mlt_image_rgba
            && ((lb == tw && hb == th)
                || (lb == *width && hb == *height && mlt_properties_get_int(pb, "pixane.compose")))) {
            mlt_image_format fa = mlt_image_rgba;
            int la = *width, ha = *height;
            uint8_t *fond = nullptr;
            if (mlt_frame_get_image(a, &fond, &fa, &la, &ha, 1) == 0 && fond && fa == mlt_image_rgba && la == *width
                && ha == *height) {
                const int dx = (la - lb) / 2, dy = (ha - hb) / 2;
                image::parLignes(hb, size_t(lb) * hb, [&](int ya, int yb) {
                    for (int y = ya; y < yb; ++y) {
                        const uint8_t *d = dessus + size_t(y) * lb * 4;
                        uint8_t *o = fond + (size_t(y + dy) * la + dx) * 4;
                        image::poserPixels(o, d, lb);
                    }
                });
                *image = fond;
                *format = mlt_image_rgba;
                *width = la;
                *height = ha;
                return 0;
            }
            if (fond)
                return mlt_frame_get_image(a, image, format, width, height, writable);
        }
    }
    if (proportions && sansFusion && !mlt_properties_get_int(pb, "test_image")) {
        mlt_image_format fb = mlt_image_rgba;
        int lb = *width, hb = *height;
        uint8_t *dessus = nullptr;
        // plus grande que l'image (4K exportée en 1080) : demandée à sa taille et réduite ici sur tous les cœurs
        std::vector<uint8_t> reduite;
        double kp = 1; // échelle des repères « pixane.plein_* » (posés par le recadrage à la taille d'origine)
        bool lue;
        if (!sansReduction && ml > *width && mh > *height && std::abs(sar - 1) < 1e-9) {
            int nl = ml, nh = mh;
            lue = mlt_frame_get_image(b, &dessus, &fb, &nl, &nh, 0) == 0 && dessus && fb == mlt_image_rgba;
            if (lue && nl == ml && nh == mh && !mlt_properties_get_int(pb, "pixane.compose")) {
                reduite = reduireRgba(dessus, nl, nh, *width, *height);
                dessus = reduite.data();
                kp = double(*width) / nl;
            } else if (lue) {
                lb = nl;
                hb = nh;
            }
        } else {
            lue = mlt_frame_get_image(b, &dessus, &fb, &lb, &hb, 0) == 0 && dessus && fb == mlt_image_rgba;
        }
        auto repere = [pb, kp](const char *nom) { return int(std::lround(mlt_properties_get_int(pb, nom) * kp)); };
        if (lue && lb == *width && hb == *height) {
            // effets du clip (place, taille, recadrage, rotation : « transition.* ») ou transparence à part : affine
            bool simple = true; // image RGBA : sa transparence est dans l'image (le masque à part ne sert pas)
            for (int i = 0; i < mlt_properties_count(pb) && simple; ++i) {
                const char *nom = mlt_properties_get_name(pb, i);
                simple = !(nom && std::strncmp(nom, "transition.", 11) == 0);
            }
            bool opaque = simple;
            const int n = lb * hb;
            for (int i = 3; i < n * 4 && opaque; i += 4 * 61) // échantillon : pas de transparence
                opaque = dessus[i] == 255;
            if (opaque) {
                const int taille = n * 4;
                auto *copie = static_cast<uint8_t *>(mlt_pool_alloc(taille));
                std::memcpy(copie, dessus, size_t(taille));
                mlt_frame_set_image(a, copie, taille, mlt_pool_release);
                *image = copie;
                *format = mlt_image_rgba;
                return 0;
            }
            if (simple && mlt_properties_get_int(pb, "pixane.plein") == 1 && repere("pixane.plein_l") == lb
                && repere("pixane.plein_h") == hb) {
                // clip recadré : un rectangle plein, recopié ligne par ligne sur le dessous (sans regarder chaque pixel)
                const int x0 = std::clamp(repere("pixane.plein_x0"), 0, lb);
                const int x1 = std::clamp(repere("pixane.plein_x1"), x0, lb);
                const int y0 = std::clamp(repere("pixane.plein_y0"), 0, hb);
                const int y1 = std::clamp(repere("pixane.plein_y1"), y0, hb);
                // un effet posé après le recadrage (opacité…) a pu changer la transparence : vérifié par échantillons
                bool plein = true;
                for (int y = y0; y < y1 && plein; y += 13)
                    for (int x = x0 + (y % 61); x < x1 && plein; x += 61)
                        plein = dessus[(size_t(y) * lb + x) * 4 + 3] == 255;
                mlt_image_format fa = mlt_image_rgba;
                int la = *width, ha = *height;
                uint8_t *fond = nullptr;
                if (plein && mlt_frame_get_image(a, &fond, &fa, &la, &ha, 1) == 0 && fond && fa == mlt_image_rgba && la == lb
                    && ha == hb) {
                    for (int y = y0; y < y1; ++y)
                        std::memcpy(fond + (size_t(y) * la + x0) * 4, dessus + (size_t(y) * lb + x0) * 4, size_t(x1 - x0) * 4);
                    *image = fond;
                    *format = mlt_image_rgba;
                    *width = la;
                    *height = ha;
                    return 0;
                }
                if (fond)
                    return mlt_frame_get_image(a, image, format, width, height, writable);
            }
            if (simple) { // transparent (titre, sous-titre) : posé tel quel, seulement là où il y a quelque chose
                int x0 = lb, y0 = hb, x1 = -1, y1 = -1;
                // zone donnée par pixane_sequence : juste seulement sans effet (-1) ; un effet a pu déplacer le titre
                const bool connue = mlt_properties_get_int(pb, "pixane.boite") && mlt_properties_get_int(pb, "pixane.fusion") == -1;
                if (connue) {
                    x0 = std::max(0, mlt_properties_get_int(pb, "pixane.boite_x0"));
                    y0 = std::max(0, mlt_properties_get_int(pb, "pixane.boite_y0"));
                    x1 = std::min(lb - 1, mlt_properties_get_int(pb, "pixane.boite_x1"));
                    y1 = std::min(hb - 1, mlt_properties_get_int(pb, "pixane.boite_y1"));
                }
                if (!connue) {
                    std::mutex verrou;
                    image::parLignes(hb, size_t(lb) * hb, [&](int ya, int yb) {
                        int gx = lb, dx = -1, hy = hb, by = -1;
                        for (int y = ya; y < yb; ++y) {
                            const uint8_t *l = dessus + size_t(y) * lb * 4;
                            int g = 0, d = lb - 1; // premier et dernier pixel visibles de la ligne
                            while (g < lb && !l[g * 4 + 3])
                                ++g;
                            if (g == lb)
                                continue;
                            while (!l[d * 4 + 3])
                                --d;
                            gx = std::min(gx, g);
                            dx = std::max(dx, d);
                            hy = std::min(hy, y);
                            by = y;
                        }
                        std::lock_guard<std::mutex> garde(verrou);
                        x0 = std::min(x0, gx);
                        x1 = std::max(x1, dx);
                        y0 = std::min(y0, hy);
                        y1 = std::max(y1, by);
                    });
                }
                mlt_image_format fa = mlt_image_rgba;
                int la = *width, ha = *height;
                uint8_t *fond = nullptr;
                if (mlt_frame_get_image(a, &fond, &fa, &la, &ha, 1) == 0 && fond && fa == mlt_image_rgba && la == lb
                    && ha == hb) {
                    if (y1 >= y0)
                        image::parLignes(y1 - y0 + 1, size_t(y1 - y0 + 1) * size_t(x1 - x0 + 1), [&](int ya, int yb) {
                    for (int y = y0 + ya; y < y0 + yb; ++y) {
                        const uint8_t *d = dessus + (size_t(y) * lb + x0) * 4;
                        uint8_t *o = fond + (size_t(y) * la + x0) * 4;
                        image::poserPixels(o, d, x1 - x0 + 1);
                    }
                        });
                    *image = fond;
                    *format = mlt_image_rgba;
                    *width = la;
                    *height = ha;
                    return 0;
                }
                if (fond) // le fond n'a pas la bonne forme : rien de plus à faire, il reste tel quel
                    return mlt_frame_get_image(a, image, format, width, height, writable);
            }
        }
    }
    if (!affine)
        return mlt_frame_get_image(a, image, format, width, height, writable);
    mlt_transition_process(affine, a, b);
    return mlt_frame_get_image(a, image, format, width, height, writable);
}

// --- superposition en 10 bits (exportation HDR), directement en Y Cb Cr 4:2:0 : mélanger ces valeurs revient au même que
// mélanger R'V'B' (changement linéaire), et une vidéo seulement coupée garde ses valeurs exactes.
// Élément normal (SDR : titre, image, vidéo) posé sur une image HDR. Son blanc vaut 203 nits (recommandation UIT-R
// BT.2408), sa courbe est celle d'un écran normal (gamma 2,4), ses couleurs BT.709 sont écrites en BT.2020. Les parties
// transparentes sont mélangées dans cette même courbe : bords, ombres et fondus gardent l'allure de l'aperçu.
// « Force » f ci-dessous : lumière = 203 nits x f^2,4, par couleur BT.2020 (1 = blanc normal, plus de 5 = 10 000 nits).
// (calcul : CourbesHdr, hdr_normal.h)

// Pose un élément SDR (RVBA, 8 ou 16 bits par composante, dl x dh) à (dx, dy), pairs, sur une image Y Cb Cr 10 bits.
template <typename T>
void poserNormal(uint8_t *const plan[4], const int pas[4], const T *dessus, int dl, int dh, int dx, int dy)
{
    const CourbesHdr &courbes = CourbesHdr::lui();
    constexpr bool FIN = std::is_same_v<T, int16_t>; // image de travail d'une vidéo HDR
    constexpr float MAX = FIN ? float(TRAVAIL) : sizeof(T) == 1 ? 255.f : 65535.f;
    constexpr int VERS16 = sizeof(T) == 1 ? 257 : 1;
    image::parLignes(dh / 2, size_t(dl) * dh, [&](int ya, int yb) {
        std::vector<float> cb(size_t(dl) * 2), cr(size_t(dl) * 2);
        for (int yy = ya; yy < yb; ++yy) {
            auto *ub = reinterpret_cast<uint16_t *>(plan[1] + size_t(yy + dy / 2) * pas[1]) + dx / 2;
            auto *vr = reinterpret_cast<uint16_t *>(plan[2] + size_t(yy + dy / 2) * pas[2]) + dx / 2;
            const T *ligne = dessus + size_t(yy) * 2 * dl * 4;
            // partie visible de ces deux lignes
            int g = dl, d = -1;
            for (int k = 0; k < 2; ++k) {
                const T *l = ligne + size_t(k) * dl * 4;
                int x = 0;
                while (x < g && !l[x * 4 + 3])
                    ++x;
                g = std::min(g, x);
                for (x = dl - 1; x > d && !l[x * 4 + 3];)
                    --x;
                d = std::max(d, x);
            }
            if (d < g)
                continue;
            g = std::max(0, (g & ~1) - 2); // la couleur d'un pixel touche aussi le bloc voisin
            d = std::min(dl - 1, (d | 1) + 2);
            for (int k = 0; k < 2; ++k) {
                const T *l = ligne + size_t(k) * dl * 4;
                auto *lum = reinterpret_cast<uint16_t *>(plan[0] + size_t(yy * 2 + k + dy) * pas[0]) + dx;
                float *b = cb.data() + size_t(k) * dl, *r = cr.data() + size_t(k) * dl;
                T memo[3] = {};
                float memoS[3] = {}, memoF[3] = {};
                bool connu = false;
                for (int x = g; x <= d; ++x) {
                    const T *p = l + size_t(x) * 4;
                    const float fb = float(ub[x / 2]) - 512, fr = float(vr[x / 2]) - 512;
                    if (!p[3]) {
                        b[x] = fb;
                        r[x] = fr;
                        continue;
                    }
                    if (!connu || p[0] != memo[0] || p[1] != memo[1] || p[2] != memo[2]) {
                        if constexpr (FIN) {
                            courbes.force(p, memoF);
                        } else {
                            uint16_t c[3] = {uint16_t(p[0] * VERS16), uint16_t(p[1] * VERS16), uint16_t(p[2] * VERS16)};
                            for (int i = 0; i < 3 && sizeof(T) == 2; ++i) // vidéo passée par swscale
                                c[i] = uint16_t(std::min(65535.f, c[i] * (65535 / CourbesHdr::BLANC_SWS) + 0.5f));
                            courbes.force(c, memoF);
                        }
                        courbes.signal(memoF, memoS, g_hlg);
                        std::copy_n(p, 3, memo);
                        connu = true;
                    }
                    float s[3] = {memoS[0], memoS[1], memoS[2]};
                    if (float(p[3]) < MAX) {
                        const float a = float(p[3]) / MAX, y = (float(lum[x]) - 64) / 876;
                        const float fond[3] = {y + fr * (1.4746f / 896), y - fb * (0.16455313f / 896) - fr * (0.57135313f / 896),
                                               y + fb * (1.8814f / 896)};
                        float f[3];
                        courbes.inverse(fond, f, g_hlg);
                        for (int i = 0; i < 3; ++i)
                            f[i] = memoF[i] * a + f[i] * (1 - a);
                        courbes.signal(f, s, g_hlg);
                    }
                    const float y = 0.2627f * s[0] + 0.678f * s[1] + 0.0593f * s[2];
                    lum[x] = uint16_t(64.5f + 876 * y);
                    b[x] = (s[2] - y) * (896 / 1.8814f);
                    r[x] = (s[0] - y) * (896 / 1.4746f);
                }
            }
            // une couleur pour quatre pixels, placée sur la colonne de gauche (comme les fichiers H.265 / AV1)
            const T *l2 = ligne + size_t(dl) * 4;
            for (int x = g & ~1; x + 1 <= d; x += 2) {
                const int x0 = std::max(x - 1, g);
                if (!(ligne[x0 * 4 + 3] || ligne[x * 4 + 3] || ligne[x * 4 + 7] || l2[x0 * 4 + 3] || l2[x * 4 + 3] || l2[x * 4 + 7]))
                    continue;
                auto moyenne = [&](const std::vector<float> &c) {
                    const float *a = c.data(), *b = a + dl;
                    return uint16_t(std::clamp(512.5f + (a[x0] + b[x0] + 2 * (a[x] + b[x]) + a[x + 1] + b[x + 1]) / 8, 0.f, 1023.f));
                };
                ub[x / 2] = moyenne(cb);
                vr[x / 2] = moyenne(cr);
            }
        }
    });
}

// Mode de fusion (écran, produit…) sur une image HDR : le dessous est lu en lumières, mélangé, puis reposé où il a changé.
// octets : 0 = image de travail, 4 ou 8 = élément normal
void poserFusion(uint8_t *const plan[4], const int pas[4], const uint8_t *dessus, int octets, int dl, int dh, int dx, int dy, int mode)
{
    const size_t n = size_t(dl) * dh;
    struct Tampon {
        explicit Tampon(size_t t) : p(mlt_pool_alloc(int(t))) {}
        ~Tampon() { mlt_pool_release(p); }
        void *p;
    } td(n * 16), tf(n * 16), tr(n * 8);
    auto *d = static_cast<float *>(td.p), *f = static_cast<float *>(tf.p);
    auto *r = static_cast<int16_t *>(tr.p);
    image::parLignes(dh, n, [&](int ya, int yb) {
        std::vector<uint16_t> ligne(size_t(dl) * 4);
        std::vector<int16_t> t(size_t(dl) * 4);
        for (int y = ya; y < yb; ++y) {
            const size_t debut = size_t(y) * dl * 4;
            for (size_t i = debut; i < debut + size_t(dl) * 4; ++i)
                d[i] = octets == 4   ? float(dessus[i])
                       : octets == 8 ? float(reinterpret_cast<const uint16_t *>(dessus)[i]) / 257
                                     : float(reinterpret_cast<const int16_t *>(dessus)[i]) * (255.f / TRAVAIL);
            const auto *Y = reinterpret_cast<const uint16_t *>(plan[0] + size_t(y + dy) * pas[0]) + dx;
            const auto *U = reinterpret_cast<const uint16_t *>(plan[1] + size_t((y + dy) / 2) * pas[1]) + dx / 2;
            const auto *V = reinterpret_cast<const uint16_t *>(plan[2] + size_t((y + dy) / 2) * pas[2]) + dx / 2;
            for (int x = 0; x < dl; ++x) {
                const float lum = (float(Y[x]) - 64) / 876, b = (float(U[x / 2]) - 512) / 896, c = (float(V[x / 2]) - 512) / 896;
                const float q[3] = {lum + 1.4746f * c, lum - 0.16455313f * b - 0.57135313f * c, lum + 1.8814f * b};
                for (int k = 0; k < 3; ++k)
                    ligne[size_t(x) * 4 + k] = uint16_t(std::clamp(q[k], 0.f, 1.f) * CourbesHdr::BLANC_SWS + 0.5f);
                ligne[size_t(x) * 4 + 3] = 65535;
            }
            CourbesHdr::lui().versTravail(ligne.data(), t.data(), size_t(dl), g_hlg);
            for (int i = 0; i < dl * 4; ++i)
                f[debut + i] = float(t[size_t(i)]) * (255.f / TRAVAIL);
        }
    });
    image::fusionner(f, d, int(n), mode);
    image::parLignes(dh, n, [&](int ya, int yb) {
        for (size_t i = size_t(ya) * dl * 4; i < size_t(yb) * dl * 4; i += 4) {
            float v[3] = {f[i] / 255, f[i + 1] / 255, f[i + 2] / 255};
            CourbesHdr::lui().plafonner(v, g_plafond / 255);
            for (int k = 0; k < 3; ++k)
                r[i + k] = int16_t(std::lrintf(std::clamp(v[k] * TRAVAIL, -32767.f, 32767.f)));
            r[i + 3] = d[i + 3] > 0 ? int16_t(TRAVAIL) : int16_t(0);
        }
    });
    poserNormal(plan, pas, r, dl, dh, dx, dy);
}

// --- pixane_passage : transition entre deux clips d'une piste, pour l'exportation HDR. pixane-export le met à la place de
// « luma » (fondu enchaîné, volets : « resource » = motif, « softness ») et de « affine » (glissements, zoom : « rect »).
// Mêmes formules que MLT, sur les images de travail ; un clip normal y est converti.
int passageImage(mlt_frame a, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
{
    mlt_frame b = mlt_frame_pop_frame(a);
    auto *t = static_cast<mlt_transition>(mlt_frame_pop_service(a));
    mlt_properties p = MLT_TRANSITION_PROPERTIES(t);
    const int L = *largeur, H = *hauteur;
    // un clip d'autres proportions ou sans image : posé au centre, transparent autour
    auto lire = [&](mlt_frame f, uint8_t **i) -> int16_t * {
        mlt_properties pf = MLT_FRAME_PROPERTIES(f);
        int dl = L, dh = H;
        const int ml = mlt_properties_get_int(pf, "meta.media.width"), mh = mlt_properties_get_int(pf, "meta.media.height");
        const double sar = mlt_properties_get_double(pf, "aspect_ratio") > 0 ? mlt_properties_get_double(pf, "aspect_ratio") : 1.0;
        mlt_profile profil = mlt_service_profile(MLT_TRANSITION_SERVICE(t));
        if (ml > 0 && mh > 0) {
            const double voulu = ml * sar / mh, cadre = double(L) / H * (profil ? mlt_profile_sar(profil) : 1.0);
            if (voulu > cadre * 1.001)
                dh = std::clamp(int(std::lround(H * cadre / voulu / 2)) * 2, 2, H);
            else if (voulu < cadre * 0.999)
                dl = std::clamp(int(std::lround(L * voulu / cadre / 2)) * 2, 2, L);
            mlt_properties_set_int(pf, "distort", 1);
        }
        mlt_image_format ff = mlt_image_rgba64;
        const int16_t *lue = mlt_properties_get_int(pf, "test_image") ? nullptr : lireTravail(f, i, &ff, &dl, &dh);
        if (lue && dl == L && dh == H)
            return const_cast<int16_t *>(lue);
        const size_t taille = size_t(L) * H * 8;
        auto *o = static_cast<int16_t *>(mlt_pool_alloc(int(taille)));
        std::memset(o, 0, taille);
        const int dx = (L - dl) / 4 * 2, dy = (H - dh) / 4 * 2;
        for (int y = 0; lue && dl <= L && dh <= H && y < dh; ++y)
            std::memcpy(o + (size_t(y + dy) * L + dx) * 4, lue + size_t(y) * dl * 4, size_t(dl) * 8);
        *i = reinterpret_cast<uint8_t *>(o);
        mlt_frame_set_image(f, *i, int(taille), mlt_pool_release);
        mlt_properties_set_int(pf, "color_trc", TRC_TRAVAIL);
        return o;
    };
    uint8_t *ia = nullptr, *ib = nullptr;
    int16_t *da = lire(a, &ia);
    const int16_t *db = lire(b, &ib);
    // part du second clip
    if (mlt_properties_get(p, "rect")) { // glissement, zoom : posé dans un rectangle qui bouge
        mlt_rect r = mlt_properties_anim_get_rect(p, "rect", mlt_transition_get_position(t, a), mlt_transition_get_length(t));
        mlt_profile profil = mlt_service_profile(MLT_TRANSITION_SERVICE(t));
        const double kx = profil ? double(L) / profil->width : 1, ky = profil ? double(H) / profil->height : 1;
        r.x *= kx, r.w *= kx, r.y *= ky, r.h *= ky;
        image::parLignes(H, size_t(L) * H, [&](int ya, int yb) {
            for (int y = ya; y < yb && r.w > 0.5 && r.h > 0.5; ++y)
                for (int x = 0; x < L; ++x) {
                    const double u = (x + 0.5 - r.x) * L / r.w - 0.5, v = (y + 0.5 - r.y) * H / r.h - 0.5;
                    if (u < -0.5 || v < -0.5 || u >= L - 0.5 || v >= H - 0.5)
                        continue;
                    const int x0 = std::max(0, int(u)), y0 = std::max(0, int(v)), x1 = std::min(L - 1, x0 + 1), y1 = std::min(H - 1, y0 + 1);
                    const float fx = float(std::max(0.0, u - x0)), fy = float(std::max(0.0, v - y0));
                    float s[4] = {0, 0, 0, 0};
                    const int16_t *coins[4] = {db + (size_t(y0) * L + x0) * 4, db + (size_t(y0) * L + x1) * 4, db + (size_t(y1) * L + x0) * 4, db + (size_t(y1) * L + x1) * 4};
                    const float w[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
                    for (int i = 0; i < 4; ++i) {
                        const float al = coins[i][3] * w[i];
                        for (int k = 0; k < 3; ++k)
                            s[k] += coins[i][k] * al;
                        s[3] += al;
                    }
                    if (s[3] < 1)
                        continue;
                    int16_t *o = da + (size_t(y) * L + x) * 4;
                    const float ab = s[3], aa = o[3] * (1 - ab / TRAVAIL), as = aa + ab;
                    for (int k = 0; k < 3; ++k)
                        o[k] = int16_t(std::lrintf((s[k] + o[k] * aa) / as));
                    o[3] = int16_t(std::lrintf(std::min(as, float(TRAVAIL))));
                }
        });
    } else {
        const float pos = float(mlt_transition_get_progress(t, a)), doux = float(mlt_properties_get_double(p, "softness"));
        int ml = 0, mh = 0;
        const uint16_t *motif = nullptr;
        if (const char *chemin = mlt_properties_get(p, "resource"); chemin && *chemin) { // lu une fois, gardé par la transition
            mlt_service_lock(MLT_TRANSITION_SERVICE(t));
            motif = static_cast<uint16_t *>(mlt_properties_get_data(p, "_motif", nullptr));
            if (!motif && !mlt_properties_get_int(p, "_essaye")) {
                uint16_t *lu = nullptr;
                mlt_properties_set_int(p, "_essaye", 1);
                if (mlt_luma_map_from_pgm(chemin, &lu, &ml, &mh) == 0 && lu) {
                    mlt_properties_set_data(p, "_motif", lu, 0, mlt_pool_release, nullptr);
                    mlt_properties_set_int(p, "_motif_l", ml);
                    mlt_properties_set_int(p, "_motif_h", mh);
                    motif = lu;
                } else {
                    mlt_log_warning(MLT_TRANSITION_SERVICE(t), "HDR : motif de transition pas lu : %s\n", chemin);
                }
            }
            ml = mlt_properties_get_int(p, "_motif_l");
            mh = mlt_properties_get_int(p, "_motif_h");
            mlt_service_unlock(MLT_TRANSITION_SERVICE(t));
        }
        image::parLignes(H, size_t(L) * H, [&](int ya, int yb) {
            for (int y = ya; y < yb; ++y) {
                const uint16_t *lm = motif ? motif + size_t(int64_t(y) * mh / H) * ml : nullptr;
                int16_t *o = da + size_t(y) * L * 4;
                const int16_t *q = db + size_t(y) * L * 4;
                for (int x = 0; x < L; ++x, o += 4, q += 4) {
                    float part = pos;
                    if (lm) {
                        const float v = lm[int64_t(x) * ml / L] / 65535.f, e = pos * (1 + doux) - v;
                        part = e < 0 ? 0 : e >= doux ? 1 : e / doux;
                        part = part * part * (3 - 2 * part);
                    }
                    const float aa = (1 - part) * o[3], ab = part * q[3], as = aa + ab;
                    for (int k = 0; k < 3 && as > 0; ++k)
                        o[k] = int16_t(std::lrintf((o[k] * aa + q[k] * ab) / as));
                    o[3] = int16_t(std::lrintf(as));
                }
            }
        });
    }
    *image = reinterpret_cast<uint8_t *>(da);
    *format = mlt_image_rgba64;
    *largeur = L;
    *hauteur = H;
    mlt_properties_set_int(MLT_FRAME_PROPERTIES(a), "width", L);
    mlt_properties_set_int(MLT_FRAME_PROPERTIES(a), "height", H);
    return 0;
}

mlt_frame passageProcess(mlt_transition t, mlt_frame a, mlt_frame b)
{
    mlt_frame_push_service(a, t);
    mlt_frame_push_frame(a, b);
    mlt_frame_push_get_image(a, passageImage);
    return a;
}

mlt_transition passageInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_transition t = mlt_transition_new();
    if (t) {
        t->process = passageProcess;
        mlt_properties_set_int(MLT_TRANSITION_PROPERTIES(t), "_transition_type", 1); // image seulement
    }
    return t;
}

// --- pixane_hdr_normal : vidéo HDR (PQ ou HLG) ramenée en couleurs normales dès sa lecture, avant ses effets : aperçu,
// vignettes, copies allégées, exportation normale. Posé tout seul par MLT sur chaque fichier ouvert (loader.ini, après
// la mise à la taille). Une exportation HDR garde les valeurs du fichier.
int hdrNormalImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    mlt_properties p = MLT_FRAME_PROPERTIES(trame);
    const bool hlg = mlt_properties_get_int(p, "color_trc") == mlt_color_trc_arib_std_b67;
    *format = mlt_image_rgba64;
    const int erreur = mlt_frame_get_image(trame, image, format, width, height, 0);
    if (erreur || !*image || *format != mlt_image_rgba64)
        return erreur;
    const int l = *width, h = *height, taille = l * h * 4;
    const auto *s = reinterpret_cast<const uint16_t *>(*image);
    auto *d = static_cast<uint8_t *>(mlt_pool_alloc(taille));
    const CourbesHdr &courbes = CourbesHdr::lui();
    image::parLignes(h, size_t(l) * h, [&](int ya, int yb) {
        courbes.normale(s + size_t(ya) * l * 4, 4, d + size_t(ya) * l * 4, 4, size_t(yb - ya) * l, hlg);
        for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i)
            d[i * 4 + 3] = uint8_t(s[i * 4 + 3] >> 8);
    });
    mlt_frame_set_image(trame, d, taille, mlt_pool_release);
    mlt_properties_set_int(p, "colorspace", mlt_colorspace_bt709);
    mlt_properties_set_int(p, "color_trc", mlt_color_trc_bt709);
    mlt_properties_set_int(p, "color_primaries", mlt_color_pri_bt709);
    mlt_properties_set_int(p, "full_range", 1);
    *image = d;
    *format = mlt_image_rgba;
    return 0;
}

mlt_frame hdrNormalProcess(mlt_filter, mlt_frame trame)
{
    const int courbe = mlt_properties_get_int(MLT_FRAME_PROPERTIES(trame), "color_trc");
    if (!g_hdr && (courbe == mlt_color_trc_smpte2084 || courbe == mlt_color_trc_arib_std_b67))
        mlt_frame_push_get_image(trame, hdrNormalImage);
    return trame;
}

mlt_filter hdrNormalInit(mlt_profile, mlt_service_type, const char *, const void *)
{
    mlt_filter f = mlt_filter_new();
    if (f)
        f->process = hdrNormalProcess;
    return f;
}

int hdrImage(mlt_frame a, uint8_t **image, mlt_image_format *format, int *width, int *height, int)
{
    mlt_frame b = mlt_frame_pop_frame(a);
    mlt_properties pa = MLT_FRAME_PROPERTIES(a), pb = MLT_FRAME_PROPERTIES(b);
    const int l = *width, h = *height;
    auto lire = [](mlt_frame f, int fl, int fh, int ecriture) -> uint8_t * {
        if (mlt_properties_get_int(MLT_FRAME_PROPERTIES(f), "test_image")) // rien à cet endroit
            return nullptr;
        mlt_image_format ff = mlt_image_yuv420p10;
        const int vl = fl, vh = fh;
        uint8_t *p = nullptr;
        if (mlt_frame_get_image(f, &p, &ff, &fl, &fh, ecriture) || ff != mlt_image_yuv420p10 || fl != vl || fh != vh)
            return nullptr;
        return p;
    };
    struct Plans { uint8_t *p[4]; int pas[4]; };
    auto plans = [](uint8_t *o, int pl, int ph) {
        Plans r{};
        mlt_image_format_planes(mlt_image_yuv420p10, pl, ph, o, r.p, r.pas);
        return r;
    };
    // autres proportions que le montage : demandée à sa taille ajustée, posée au centre (le filtre « resize » de MLT ne
    // sait pas faire les bandes en 4:2:0). Tailles et décalages pairs.
    int dl = l, dh = h;
    const int ml = mlt_properties_get_int(pb, "meta.media.width"), mh = mlt_properties_get_int(pb, "meta.media.height");
    const double sar = mlt_properties_get_double(pb, "aspect_ratio") > 0 ? mlt_properties_get_double(pb, "aspect_ratio") : 1.0;
    if (ml > 0 && mh > 0) {
        const double voulu = ml * sar / mh, cadre = double(l) / h * mlt_frame_get_aspect_ratio(a);
        if (voulu > cadre * 1.001)
            dh = std::clamp(int(std::lround(h * cadre / voulu / 2)) * 2, 2, h);
        else if (voulu < cadre * 0.999)
            dl = std::clamp(int(std::lround(l * voulu / cadre / 2)) * 2, 2, l);
        mlt_properties_set_int(pb, "distort", 1); // taille exacte, sans bandes
    }
    int dx = (l - dl) / 4 * 2, dy = (h - dh) / 4 * 2;
    // élément normal (titre, image, vidéo SDR) : calculé comme d'habitude avec ses effets, puis converti en étant posé
    const int courbe = mlt_properties_get_int(pb, "color_trc"); // écrite par MLT sur chaque image d'une vidéo
    const int mode = mlt_properties_get_int(pb, "pixane.fusion");
    const bool travail = peutEtreHdr(b) && (mode != -1 || mlt_properties_get_int(pb, "pixane.melee") || courbe == TRC_TRAVAIL
                                             || (trcHdr(courbe) && courbe != (g_hlg ? mlt_color_trc_arib_std_b67 : mlt_color_trc_smpte2084))); // HLG dans un HDR10
    const bool normal = !travail && courbe != mlt_color_trc_smpte2084 && courbe != mlt_color_trc_arib_std_b67;
    // image déjà posée à sa place, à la taille du montage (pixane_cadre)
    auto accepter = [&](int lb, int hb) {
        if (lb == l && hb == h) {
            dl = l;
            dh = h;
            dx = dy = 0;
        }
        return lb == dl && hb == dh;
    };
    uint8_t *dessus = nullptr;
    const uint8_t *alpha = nullptr; // transparence ; nul = opaque
    int octets = 0;                 // élément normal : 4 ou 8 par pixel
    if (normal) {
        if (!mlt_properties_get_int(pb, "test_image")) {
            // vidéo sans effet : prise en 16 bits (bandeaux ProRes, vidéos 10 bits)
            mlt_image_format fb = mlt_properties_get(pb, "color_trc") && mlt_properties_get_int(pb, "pixane.fusion") == -1 ? mlt_image_rgba64 : mlt_image_rgba;
            int lb = dl, hb = dh;
            if (mlt_frame_get_image(b, &dessus, &fb, &lb, &hb, 0) || !accepter(lb, hb)
                || (fb != mlt_image_rgba && fb != mlt_image_rgba64)) {
                dessus = nullptr;
                mlt_log_warning(nullptr, "HDR : element normal pas lu (%s %dx%d)\n", mlt_image_format_name(fb), lb, hb);
            }
            octets = fb == mlt_image_rgba64 ? 8 : 4;
        }
    } else if (travail) { // vidéo HDR avec effets, transition, élément fusionné
        if (!mlt_properties_get_int(pb, "test_image")) {
            mlt_image_format fb = mlt_image_rgba64;
            int lb = dl, hb = dh;
            if (!lireTravail(b, &dessus, &fb, &lb, &hb) || !accepter(lb, hb)) {
                mlt_log_warning(nullptr, "HDR : image pas lue (%s %dx%d)\n", mlt_image_format_name(fb), lb, hb);
                dessus = nullptr;
            }
        }
    } else {
        dessus = lire(b, dl, dh, 0);
    }
    const bool plein = dl == l && dh == h;
    if (dessus && !normal && !travail) {
        int taille = 0;
        alpha = mlt_frame_get_alpha_size(b, &taille);
        if (alpha && taille < dl * dh)
            alpha = nullptr;
        if (alpha) {
            std::atomic<bool> opaque{true};
            image::parLignes(dh, size_t(dl) * dh, [&](int ya, int yb) {
                const uint8_t *fin = alpha + size_t(yb) * dl;
                if (std::find_if(alpha + size_t(ya) * dl, fin, [](uint8_t v) { return v != 255; }) != fin)
                    opaque = false;
            });
            if (opaque)
                alpha = nullptr;
        }
    }
    const bool cache = dessus && !normal && !travail && !alpha && plein; // rien à voir en dessous
    uint8_t *fond = cache ? nullptr : lire(a, l, h, 1);
    if (!fond) { // image du dessus seule, ou fond noir
        const int taille = mlt_image_format_size(mlt_image_yuv420p10, l, h, nullptr);
        fond = static_cast<uint8_t *>(mlt_pool_alloc(taille));
        if (cache) {
            std::memcpy(fond, dessus, size_t(taille));
        } else {
            const Plans f = plans(fond, l, h);
            for (int k = 0; k < 3; ++k)
                for (int y = 0; y < (k ? h / 2 : h); ++y)
                    std::fill_n(reinterpret_cast<uint16_t *>(f.p[k] + size_t(y) * f.pas[k]), k ? l / 2 : l, uint16_t(k ? 512 : 64));
        }
        mlt_frame_set_image(a, fond, taille, mlt_pool_release);
        mlt_properties_set_int(pa, "test_image", 0);
    }
    if (dessus && mode > 0 && (normal || travail)) {
        const Plans f = plans(fond, l, h);
        poserFusion(f.p, f.pas, dessus, travail ? 0 : octets, dl, dh, dx, dy, mode);
    } else if (dessus && travail) {
        const Plans f = plans(fond, l, h);
        poserNormal(f.p, f.pas, reinterpret_cast<const int16_t *>(dessus), dl, dh, dx, dy);
    } else if (dessus && normal) {
        const Plans f = plans(fond, l, h);
        if (octets == 8)
            poserNormal(f.p, f.pas, reinterpret_cast<const uint16_t *>(dessus), dl, dh, dx, dy);
        else
            poserNormal(f.p, f.pas, dessus, dl, dh, dx, dy);
    } else if (dessus && !cache) {
        const Plans f = plans(fond, l, h), d = plans(dessus, dl, dh);
        image::parLignes(dh / 2, size_t(dl) * dh, [&](int ya, int yb) { // deux lignes de luminance pour une de couleur
            for (int k = 0; k < 3; ++k) {
                const int e = k ? 2 : 1, n = dl / e;
                for (int y = ya * 2 / e; y < yb * 2 / e; ++y) {
                    const auto *s = reinterpret_cast<const uint16_t *>(d.p[k] + size_t(y) * d.pas[k]);
                    auto *o = reinterpret_cast<uint16_t *>(f.p[k] + size_t(y + dy / e) * f.pas[k]) + dx / e;
                    if (!alpha) {
                        std::copy_n(s, n, o);
                    } else if (!k) {
                        const uint8_t *t = alpha + size_t(y) * dl;
                        for (int x = 0; x < n; ++x)
                            o[x] = uint16_t((s[x] * t[x] + o[x] * (255 - t[x]) + 127) / 255);
                    } else {
                        const uint8_t *t = alpha + size_t(y) * 2 * dl, *u = t + dl;
                        for (int x = 0; x < n; ++x) {
                            const int v = t[x * 2] + t[x * 2 + 1] + u[x * 2] + u[x * 2 + 1];
                            o[x] = uint16_t((s[x] * v + o[x] * (1020 - v) + 510) / 1020);
                        }
                    }
                }
            }
        });
    }
    mlt_frame_set_alpha(a, nullptr, 0, nullptr);
    mlt_properties_set_int(pa, "colorspace", mlt_colorspace_bt2020_ncl);
    mlt_properties_set_int(pa, "full_range", 0);
    mlt_properties_set_int(pa, "color_trc", g_hlg ? mlt_color_trc_arib_std_b67 : mlt_color_trc_smpte2084);
    *image = fond;
    *format = mlt_image_yuv420p10;
    return 0;
}

mlt_frame melangeProcess(mlt_transition t, mlt_frame a, mlt_frame b)
{
    if (g_hdr) {
        mlt_frame_push_frame(a, b);
        mlt_frame_push_get_image(a, hdrImage);
        return a;
    }
    auto *affine = static_cast<mlt_transition>(mlt_properties_get_data(MLT_TRANSITION_PROPERTIES(t), "affine", nullptr));
    if ((mlt_properties_get_int(MLT_FRAME_PROPERTIES(b), "pixane.fusion") == -1 || mlt_properties_get_int(MLT_FRAME_PROPERTIES(b), "pixane.fusion") == -3) && affine) { // -1 : sans effet, -3 : avec effets
        mlt_frame_push_service(a, affine);
        mlt_frame_push_frame(a, b);
        mlt_frame_push_get_image(a, directImage);
        return a;
    }
    if (mlt_properties_get_int(MLT_FRAME_PROPERTIES(b), "pixane.fusion") <= 0 && affine)
        return mlt_transition_process(affine, a, b);
    mlt_frame_push_frame(a, b);
    mlt_frame_push_get_image(a, melangeImage);
    return a;
}

mlt_transition melangeInit(mlt_profile profile, mlt_service_type, const char *, const void *)
{
    mlt_transition t = mlt_transition_new();
    if (!t)
        return nullptr;
    t->process = melangeProcess;
    mlt_properties_set_int(MLT_TRANSITION_PROPERTIES(t), "_transition_type", 1); // image seulement
    mlt_transition affine = mlt_factory_transition(profile, "affine", nullptr);
    if (affine) {
        mlt_properties pa = MLT_TRANSITION_PROPERTIES(affine);
        mlt_properties_set_int(pa, "always_active", 1);
        mlt_properties_set_int(pa, "fill", 1);
        mlt_properties_set_int(pa, "distort", 0);
        mlt_properties_set_data(MLT_TRANSITION_PROPERTIES(t), "affine", affine, 0,
                                reinterpret_cast<mlt_destructor>(mlt_transition_close), nullptr);
    }
    return t;
}

} // namespace

void activerHdr(bool oui, bool hlg, double nits)
{
    g_hdr = oui;
    g_hlg = hlg;
    g_plafond = float(255 * std::pow(std::clamp(nits > 0 ? nits : 1000.0, 203.0, 10000.0) / 203, 1 / 2.4));
}

void activerDixBits(bool oui) { g_dixBits = oui; }

void poserSurHdr(uint8_t *image, int l, int h, const uint8_t *rgba, int dl, int dh, int dx, int dy)
{
    uint8_t *p[4];
    int pas[4];
    mlt_image_format_planes(mlt_image_yuv420p10, l, h, image, p, pas);
    poserNormal(p, pas, rgba, dl, dh, dx, dy);
}

void enregistrerFiltresPixane(Mlt::Repository *depot)
{
    if (!depot)
        return;
    depot->register_service(mlt_service_producer_type, "pixane_lottie", reinterpret_cast<mlt_register_callback>(lottieInit));
    depot->register_service(mlt_service_transition_type, "pixane_passage", reinterpret_cast<mlt_register_callback>(passageInit));
    depot->register_service(mlt_service_filter_type, "pixane_hdr_etendre", reinterpret_cast<mlt_register_callback>(etendreInit));
    depot->register_service(mlt_service_filter_type, "pixane_hdr_normal", reinterpret_cast<mlt_register_callback>(hdrNormalInit));
    depot->register_service(mlt_service_filter_type, "pixane_fondu", reinterpret_cast<mlt_register_callback>(fonduInit));
    depot->register_service(mlt_service_filter_type, "pixane_mode", reinterpret_cast<mlt_register_callback>(modeInit));
    depot->register_service(mlt_service_filter_type, "pixane_bornes", reinterpret_cast<mlt_register_callback>(bornesInit));
    depot->register_service(mlt_service_filter_type, "pixane_particules", reinterpret_cast<mlt_register_callback>(particulesInit));
    depot->register_service(mlt_service_transition_type, "pixane_melange", reinterpret_cast<mlt_register_callback>(melangeInit));
    depot->register_service(mlt_service_filter_type, "pixane_volume",
                            reinterpret_cast<mlt_register_callback>(volumeInit));
    depot->register_service(mlt_service_filter_type, "pixane_canaux", reinterpret_cast<mlt_register_callback>(canauxInit));
    depot->register_service(mlt_service_filter_type, "pixane_egaliseur",
                            reinterpret_cast<mlt_register_callback>(egaliseurInit));
    depot->register_service(mlt_service_filter_type, "pixane_plugins", reinterpret_cast<mlt_register_callback>(pluginsInit));
    depot->register_service(mlt_service_filter_type, "pixane_debruit", reinterpret_cast<mlt_register_callback>(debruitInit));
    depot->register_service(mlt_service_filter_type, "pixane_retard", reinterpret_cast<mlt_register_callback>(retardInit));
    depot->register_service(mlt_service_filter_type, "pixane_resonance", reinterpret_cast<mlt_register_callback>(resonanceInit));
    depot->register_service(mlt_service_filter_type, "pixane_niveau",
                            reinterpret_cast<mlt_register_callback>(niveauInit));
    depot->register_service(mlt_service_filter_type, "pixane_couleur",
                            reinterpret_cast<mlt_register_callback>(couleurInit));
    depot->register_service(mlt_service_filter_type, "pixane_incrustation",
                            reinterpret_cast<mlt_register_callback>(incrustationInit));
    depot->register_service(mlt_service_filter_type, "pixane_cadre", reinterpret_cast<mlt_register_callback>(cadreInit));
    depot->register_service(mlt_service_filter_type, "pixane_style", reinterpret_cast<mlt_register_callback>(styleInit));
    depot->register_service(mlt_service_filter_type, "pixane_pile", reinterpret_cast<mlt_register_callback>(pileInit));
    depot->register_service(mlt_service_filter_type, "pixane_recadrage",
                            reinterpret_cast<mlt_register_callback>(recadrageInit));
    depot->register_service(mlt_service_filter_type, "pixane_retourner",
                            reinterpret_cast<mlt_register_callback>(retournerInit));
    depot->register_service(mlt_service_filter_type, "pixane_detourage",
                            reinterpret_cast<mlt_register_callback>(detourageInit));
    depot->register_service(mlt_service_filter_type, "pixane_texte", reinterpret_cast<mlt_register_callback>(texteInit));
    depot->register_service(mlt_service_filter_type, "pixane_visualiseur",
                            reinterpret_cast<mlt_register_callback>(visualiseurInit));
    depot->register_service(mlt_service_filter_type, "pixane_defile", reinterpret_cast<mlt_register_callback>(defileInit));
    depot->register_service(mlt_service_filter_type, "pixane_sequence", reinterpret_cast<mlt_register_callback>(sequenceInit));
}

#include "journal_bord.h"

#include <cstdarg>

namespace {
void surLogMlt(void *ptr, int niveau, const char *format, va_list args)
{
    // en mode dépannage : aussi les messages ordinaires de MLT et de FFmpeg (le dialogue avec la bibliothèque)
    if (niveau > MLT_LOG_WARNING && (niveau > MLT_LOG_INFO || !jb::detail()))
        return;
    char texte[2048];
    std::vsnprintf(texte, sizeof texte, format, args);
    size_t n = std::strlen(texte);
    while (n > 0 && (texte[n - 1] == '\n' || texte[n - 1] == '\r'))
        texte[--n] = 0;
    const char *service = ptr ? mlt_properties_get(static_cast<mlt_properties>(ptr), "mlt_service") : nullptr;
    jb::ecrire(jb::Partie::Medias,
               niveau <= MLT_LOG_ERROR ? jb::Niveau::Erreur : niveau <= MLT_LOG_WARNING ? jb::Niveau::Attention : jb::Niveau::Detail, "MLT %s : %s",
               service ? service : "", texte);
}
} // namespace

void journalMlt()
{
    mlt_log_set_callback(surLogMlt);
    mlt_log_set_level(MLT_LOG_INFO);   // tri fait par surLogMlt
}
