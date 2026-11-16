#include "filtres_pixane.h"

#include <Mlt.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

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

    if (niveau >= 0.999) // rien à faire : laisser l'image dans son format
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;

    const int n = *largeur * *hauteur;
    uint8_t *px = *image;
    if (alpha) {
        const int k = int(niveau * 256);
        for (int i = 0; i < n; ++i, px += 4)
            px[3] = uint8_t((px[3] * k) >> 8);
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
    for (int i = 0; i < n; ++i, px += 4) {
        px[0] = uint8_t((px[0] * k + cr) >> 8);
        px[1] = uint8_t((px[1] * k + cv) >> 8);
        px[2] = uint8_t((px[2] * k + cb) >> 8);
    }
    return 0;
}

mlt_frame fonduProcess(mlt_filter filtre, mlt_frame trame)
{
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
    const double lum = std::clamp(mlt_properties_get_double(p, "luminosite"), -100.0, 100.0) / 100;
    const double con = std::clamp(mlt_properties_get_double(p, "contraste"), -100.0, 100.0) / 100;
    const double tem = std::clamp(mlt_properties_get_double(p, "temperature"), -100.0, 100.0) / 100;
    const int sat = int(std::lround(std::clamp(mlt_properties_get_double(p, "saturation"), 0.0, 200.0) * 256 / 100));
    if (std::abs(lum) < 1e-4 && std::abs(con) < 1e-4 && std::abs(tem) < 1e-4 && sat == 256)
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

    *format = mlt_image_rgba;
    const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
    if (erreur || !*image || *format != mlt_image_rgba)
        return erreur;

    // une table par couleur : contraste autour du gris moyen, puis luminosité, puis température (rouge / bleu)
    const double facteur = con >= 0 ? 1 + 2 * con : 1 + con;
    uint8_t table[3][256];
    for (int k = 0; k < 3; ++k) {
        const double gainTemp = k == 0 ? 1 + 0.18 * tem : k == 2 ? 1 - 0.18 * tem : 1;
        for (int v = 0; v < 256; ++v) {
            double x = (v / 255.0 - 0.5) * facteur + 0.5 + 0.5 * lum;
            x *= gainTemp;
            table[k][v] = uint8_t(std::clamp(int(std::lround(x * 255)), 0, 255));
        }
    }
    const int n = *largeur * *hauteur;
    uint8_t *px = *image;
    for (int i = 0; i < n; ++i, px += 4) {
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
    }
    return f;
}

// ---------- pixane_recadrage ----------------------------------------------------------------------------------
// bords retirés (gauche, droite, haut, bas, en % de l'image) : rendus transparents (on voit les pistes du dessous)

int recadrageImage(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur,
                   int ecriture)
{
    auto filtre = static_cast<mlt_filter>(mlt_frame_pop_service(trame));
    mlt_properties p = MLT_FILTER_PROPERTIES(filtre);
    const double g = std::clamp(mlt_properties_get_double(p, "gauche"), 0.0, 100.0);
    const double d = std::clamp(mlt_properties_get_double(p, "droite"), 0.0, 100.0);
    const double h = std::clamp(mlt_properties_get_double(p, "haut"), 0.0, 100.0);
    const double b = std::clamp(mlt_properties_get_double(p, "bas"), 0.0, 100.0);
    if (g + d + h + b < 1e-4)
        return mlt_frame_get_image(trame, image, format, largeur, hauteur, ecriture);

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

} // namespace

void enregistrerFiltresPixane(Mlt::Repository *depot)
{
    if (!depot)
        return;
    depot->register_service(mlt_service_filter_type, "pixane_fondu", reinterpret_cast<mlt_register_callback>(fonduInit));
    depot->register_service(mlt_service_filter_type, "pixane_volume",
                            reinterpret_cast<mlt_register_callback>(volumeInit));
    depot->register_service(mlt_service_filter_type, "pixane_niveau",
                            reinterpret_cast<mlt_register_callback>(niveauInit));
    depot->register_service(mlt_service_filter_type, "pixane_couleur",
                            reinterpret_cast<mlt_register_callback>(couleurInit));
    depot->register_service(mlt_service_filter_type, "pixane_recadrage",
                            reinterpret_cast<mlt_register_callback>(recadrageInit));
}
