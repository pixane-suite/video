#include "image_calcul.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace image {

namespace {

// moyenne glissante sur une ligne (ou une colonne : « pas » entre deux pixels), les 4 canaux
void boite(const uint8_t *src, uint8_t *dst, int n, int pas, int r)
{
    if (r <= 0) {
        for (int i = 0; i < n; ++i)
            std::memcpy(dst + size_t(i) * pas, src + size_t(i) * pas, 4);
        return;
    }
    const int largeur = 2 * r + 1;
    int somme[4] = {0, 0, 0, 0};
    auto pixel = [&](int i) { return src + size_t(std::clamp(i, 0, n - 1)) * pas; };
    for (int i = -r; i <= r; ++i)
        for (int k = 0; k < 4; ++k)
            somme[k] += pixel(i)[k];
    for (int i = 0; i < n; ++i) {
        uint8_t *d = dst + size_t(i) * pas;
        for (int k = 0; k < 4; ++k)
            d[k] = uint8_t((somme[k] + largeur / 2) / largeur);
        const uint8_t *sort = pixel(i - r), *entre = pixel(i + r + 1);
        for (int k = 0; k < 4; ++k)
            somme[k] += entre[k] - sort[k];
    }
}

void flouBoite(uint8_t *px, int l, int h, int r, std::vector<uint8_t> &tmp)
{
    tmp.resize(size_t(l) * h * 4);
    for (int y = 0; y < h; ++y)
        boite(px + size_t(y) * l * 4, tmp.data() + size_t(y) * l * 4, l, 4, r);
    for (int x = 0; x < l; ++x)
        boite(tmp.data() + size_t(x) * 4, px + size_t(x) * 4, h, l * 4, r);
}

uint32_t hasard(uint32_t &g)
{
    g ^= g << 13;
    g ^= g >> 17;
    g ^= g << 5;
    return g;
}

} // namespace

void flou(uint8_t *px, int l, int h, double rayon)
{
    if (rayon < 0.5 || l < 2 || h < 2)
        return;
    // trois flous « boîte » de suite ≈ un flou gaussien
    const int r = std::max(1, int(std::lround(rayon / 1.7)));
    std::vector<uint8_t> tmp;
    for (int i = 0; i < 3; ++i)
        flouBoite(px, l, h, r, tmp);
}

void nettete(uint8_t *px, int l, int h, double force)
{
    if (force <= 0.001 || l < 3 || h < 3)
        return;
    std::vector<uint8_t> f(px, px + size_t(l) * h * 4), tmp;
    const int r = std::max(1, int(std::lround(h / 720.0)));
    flouBoite(f.data(), l, h, r, tmp);
    const int k = int(std::lround(force * 1.6 * 256));
    const size_t n = size_t(l) * h * 4;
    for (size_t i = 0; i < n; ++i) {
        if ((i & 3) == 3)
            continue; // la transparence ne change pas
        const int v = px[i] + (((px[i] - f[i]) * k) >> 8);
        px[i] = uint8_t(std::clamp(v, 0, 255));
    }
}

void vignette(uint8_t *px, int l, int h, double force)
{
    if (force <= 0.001)
        return;
    const double cx = l / 2.0, cy = h / 2.0, rayon = std::hypot(cx, cy);
    std::vector<uint16_t> facteur(static_cast<size_t>(l)); // une ligne à la fois
    for (int y = 0; y < h; ++y) {
        const double dy = (y + 0.5 - cy) / rayon;
        for (int x = 0; x < l; ++x) {
            const double dx = (x + 0.5 - cx) / rayon;
            const double d = std::sqrt(dx * dx + dy * dy); // 0 au centre, 1 dans les coins
            double t = std::clamp((d - 0.35) / 0.65, 0.0, 1.0);
            t = t * t * (3 - 2 * t);
            facteur[size_t(x)] = uint16_t(std::lround((1 - force * 0.85 * t) * 256));
        }
        uint8_t *p = px + size_t(y) * l * 4;
        for (int x = 0; x < l; ++x, p += 4)
            for (int k = 0; k < 3; ++k)
                p[k] = uint8_t((p[k] * facteur[size_t(x)]) >> 8);
    }
}

void grain(uint8_t *px, int l, int h, double force, uint32_t graine)
{
    if (force <= 0.001)
        return;
    uint32_t g = graine * 2654435761u + 1;
    const int amplitude = int(std::lround(force * 48));
    // grain un peu plus gros que le pixel sur les grandes images (comme un film)
    const int pas = std::max(1, h / 1080);
    for (int y = 0; y < h; y += pas)
        for (int x = 0; x < l; x += pas) {
            // somme de deux tirages : grain plus doux qu'un bruit uniforme
            const int b = int((hasard(g) & 255) + (hasard(g) & 255)) - 255;
            const int v = b * amplitude / 255;
            for (int yy = y; yy < std::min(h, y + pas); ++yy)
                for (int xx = x; xx < std::min(l, x + pas); ++xx) {
                    uint8_t *p = px + (size_t(yy) * l + xx) * 4;
                    // pas de grain dans le noir pur (bandes noires) ni le blanc pur, moins près d'eux
                    const int lu = (77 * p[0] + 150 * p[1] + 29 * p[2]) >> 8;
                    const int vv = v * std::min({lu, 255 - lu, 64}) / 64;
                    for (int k = 0; k < 3; ++k)
                        p[k] = uint8_t(std::clamp(p[k] + vv, 0, 255));
                }
        }
}

void glitch(uint8_t *px, int l, int h, double force, uint32_t graine)
{
    if (force <= 0.001 || l < 8 || h < 8)
        return;
    uint32_t g = graine * 2246822519u + 7;
    hasard(g);
    // par moments seulement : plus la force est grande, plus c'est souvent et fort
    const double tirage = (hasard(g) % 1000) / 1000.0;
    const bool fort = tirage < 0.15 + 0.5 * force;
    const double k = fort ? force : force * 0.25;
    std::vector<uint8_t> ligne(size_t(l) * 4);
    // couleurs séparées : le rouge à gauche, le bleu à droite
    const int ecart = int(std::lround(k * h / 60.0));
    if (ecart > 0)
        for (int y = 0; y < h; ++y) {
            uint8_t *p = px + size_t(y) * l * 4;
            std::memcpy(ligne.data(), p, ligne.size());
            for (int x = 0; x < l; ++x) {
                p[size_t(x) * 4 + 0] = ligne[size_t(std::clamp(x + ecart, 0, l - 1)) * 4 + 0];
                p[size_t(x) * 4 + 2] = ligne[size_t(std::clamp(x - ecart, 0, l - 1)) * 4 + 2];
            }
        }
    if (!fort)
        return;
    // bandes décalées sur le côté
    const int bandes = 2 + int(hasard(g) % unsigned(2 + int(force * 10)));
    for (int b = 0; b < bandes; ++b) {
        const int y0 = int(hasard(g) % unsigned(h));
        const int hb = std::max(2, int(hasard(g) % unsigned(std::max(3, int(h * (0.02 + 0.1 * force))))));
        const int dx = int(int(hasard(g) % 2001) - 1000) * int(l * 0.12 * force) / 1000;
        for (int y = y0; y < std::min(h, y0 + hb); ++y) {
            uint8_t *p = px + size_t(y) * l * 4;
            std::memcpy(ligne.data(), p, ligne.size());
            for (int x = 0; x < l; ++x)
                std::memcpy(p + size_t(x) * 4, ligne.data() + size_t(((x - dx) % l + l) % l) * 4, 3);
        }
    }
}

} // namespace image
