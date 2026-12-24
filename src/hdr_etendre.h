// « Convertir en HDR » (24/12/2026), sans Qt ni MLT : une image normale (SDR) dont les lumières fortes sont étendues
// au-dessus du blanc normal (203 nits), jusqu'à la lumière choisie. Ce n'est pas du vrai HDR filmé : rien n'est inventé
// dans un blanc brûlé, il est seulement plus lumineux.
//  - sous 65 % du signal (environ 70 nits : ombres, tons moyens, l'essentiel des visages), rien ne change ;
//  - le gain vient d'une image lissée qui respecte les bords (filtre guidé, calculé en petit) : il ne creuse pas les
//    paliers d'un ciel en 8 bits et ne fait pas de halo ;
//  - une grande surface claire (mur, neige, page blanche) monte moins qu'un reflet ou une lampe ;
//  - chaque image est calculée seule : pas de pompage d'une image à l'autre.
#pragma once

#include "hdr_normal.h"
#include "image_calcul.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace hdretendre {

constexpr float SEUIL = 0.65f;       // début des lumières étendues (part du signal normal)
constexpr float RETENUE = 0.55f;     // part du gain retirée au milieu d'une grande surface claire

// clarté d'un pixel, 0 à 1 : entre la luminance et la composante la plus forte (un rouge vif n'est pas une lampe)
inline float clarte(const int16_t *p)
{
    const float y = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2], m = float(std::max({p[0], p[1], p[2]}));
    return std::clamp((y + m) * (0.5f / CourbesHdr::TRAVAIL), 0.f, 1.f);
}
inline float montee(float q) { return std::clamp((q - SEUIL) / (1 - SEUIL), 0.f, 1.f); }

// moyenne sur (2r + 1)², bords compris justement
inline void moyenne(std::vector<float> &v, int l, int h, int r)
{
    std::vector<float> t(v.size());
    for (int y = 0; y < h; ++y) {
        const float *s = v.data() + size_t(y) * l;
        float *d = t.data() + size_t(y) * l;
        double somme = 0;
        for (int x = 0; x < std::min(r, l); ++x)
            somme += s[x];
        for (int x = 0; x < l; ++x) {
            if (x + r < l)
                somme += s[x + r];
            if (x - r - 1 >= 0)
                somme -= s[x - r - 1];
            d[x] = float(somme / (std::min(l - 1, x + r) - std::max(0, x - r) + 1));
        }
    }
    std::vector<double> col(size_t(l), 0.0);
    for (int y = 0; y < std::min(r, h); ++y)
        for (int x = 0; x < l; ++x)
            col[size_t(x)] += t[size_t(y) * l + x];
    for (int y = 0; y < h; ++y) {
        const float *plus = y + r < h ? t.data() + size_t(y + r) * l : nullptr;
        const float *moins = y - r - 1 >= 0 ? t.data() + size_t(y - r - 1) * l : nullptr;
        const float n = 1.f / float(std::min(h - 1, y + r) - std::max(0, y - r) + 1);
        float *d = v.data() + size_t(y) * l;
        for (int x = 0; x < l; ++x) {
            double &c = col[size_t(x)];
            if (plus)
                c += plus[x];
            if (moins)
                c -= moins[x];
            d[x] = float(c) * n;
        }
    }
}

// px : image de travail (RVBA, voir CourbesHdr::TRAVAIL), modifiée ; nits : lumière donnée à un petit blanc pur
inline void etendre(int16_t *px, int l, int h, double nits)
{
    const float haut = float(std::pow(std::clamp(nits, 203.0, 10000.0) / 203, 1 / 2.4)) - 1;
    if (haut <= 0 || l < 1 || h < 1)
        return;
    constexpr int F = 4;
    const int pl = (l + F - 1) / F, ph = (h + F - 1) / F;
    std::vector<float> a(size_t(pl) * ph), b(a.size()), zone(a.size());
    image::parLignes(ph, size_t(l) * h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < pl; ++x) {
                const int x1 = std::min(l, (x + 1) * F), y1 = std::min(h, (y + 1) * F);
                float s = 0;
                for (int yy = y * F; yy < y1; ++yy)
                    for (int xx = x * F; xx < x1; ++xx)
                        s += clarte(px + (size_t(yy) * l + xx) * 4);
                b[size_t(y) * pl + x] = s / float((x1 - x * F) * (y1 - y * F));
            }
    });
    for (size_t i = 0; i < b.size(); ++i) {
        a[i] = b[i] * b[i];
        zone[i] = montee(b[i]);
    }
    const int r = std::max(2, ph / 60), grand = std::max(4, ph / 8);
    moyenne(b, pl, ph, r);
    moyenne(a, pl, ph, r);
    for (size_t i = 0; i < b.size(); ++i) {
        const float var = std::max(0.f, a[i] - b[i] * b[i]);
        a[i] = var / (var + 0.0015f);
        b[i] *= 1 - a[i];
    }
    moyenne(a, pl, ph, r);
    moyenne(b, pl, ph, r);
    moyenne(zone, pl, ph, grand);
    moyenne(zone, pl, ph, grand);
    image::parLignes(h, size_t(l) * h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y) {
            const float v = std::clamp((y + 0.5f) / F - 0.5f, 0.f, float(ph - 1));
            const int y0 = int(v), y1 = std::min(ph - 1, y0 + 1);
            const float fy = v - float(y0);
            int16_t *p = px + size_t(y) * l * 4;
            for (int x = 0; x < l; ++x, p += 4) {
                const float m = clarte(p);
                if (m <= SEUIL - 0.1f) // loin des lumières
                    continue;
                const float u = std::clamp((x + 0.5f) / F - 0.5f, 0.f, float(pl - 1));
                const int x0 = int(u), x1 = std::min(pl - 1, x0 + 1);
                const float fx = u - float(x0);
                auto lu = [&](const std::vector<float> &t) {
                    const float *t0 = t.data() + size_t(y0) * pl, *t1 = t.data() + size_t(y1) * pl;
                    return (t0[x0] * (1 - fx) + t0[x1] * fx) * (1 - fy) + (t1[x0] * (1 - fx) + t1[x1] * fx) * fy;
                };
                const float t = std::min(montee(lu(a) * m + lu(b)), std::max(0.f, (m - SEUIL) / (1 - SEUIL) + 0.1f));
                if (t <= 0)
                    continue;
                const float gain = 1 + haut * t * t * (1 - RETENUE * lu(zone));
                for (int k = 0; k < 3; ++k)
                    p[k] = int16_t(std::clamp(std::lrintf(float(p[k]) * gain), -32767L, 32767L));
            }
        }
    });
}

} // namespace hdretendre
