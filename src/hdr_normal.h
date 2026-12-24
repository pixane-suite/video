// Lumières et couleurs HDR <-> normales (24/12/2026), sans Qt ni MLT : mélange des pistes, aperçu, exportation et IA.
//
// Élément normal (SDR : titre, image, vidéo) posé sur une image HDR. Son blanc vaut 203 nits (recommandation UIT-R
// BT.2408), sa courbe est celle d'un écran normal (gamma 2,4), ses couleurs BT.709 sont écrites en BT.2020. Les parties
// transparentes sont mélangées dans cette même courbe : bords, ombres et fondus gardent l'allure de l'aperçu.
// « Force » f ci-dessous : lumière = 203 nits x f^2,4, par couleur BT.2020 (1 = blanc normal, plus de 5 = 10 000 nits).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <emmintrin.h>
#include <utility>
#include <vector>

class CourbesHdr {
public:
    static const CourbesHdr &lui()
    {
        static const CourbesHdr c;
        return c;
    }
    // élément SDR, composantes 0 à 65535 -> forces BT.2020
    void force(const uint16_t *s, float *f) const
    {
        const float r = m_lineaire[s[0]], v = m_lineaire[s[1]], b = m_lineaire[s[2]];
        const float c[3] = {0.627404f * r + 0.329283f * v + 0.043313f * b, 0.069097f * r + 0.919541f * v + 0.011362f * b,
                            0.016391f * r + 0.088013f * v + 0.895595f * b};
        for (int i = 0; i < 3; ++i)
            f[i] = lue(m_puissance, std::sqrt(std::sqrt(c[i])));
    }
    // forces -> signal du fichier (PQ ou HLG), 0 à 1
    void signal(const float *f, float *s, bool hlg) const
    {
        if (!hlg) {
            for (int i = 0; i < 3; ++i)
                s[i] = lue(m_pq, std::sqrt(std::max(0.f, f[i]) / FORCE_MAX));
            return;
        }
        float d[3]; // HLG, écran de référence de 1000 nits, gamma de système 1,2
        for (int i = 0; i < 3; ++i)
            d[i] = std::min(1.f, 0.203f * std::pow(std::max(0.f, f[i]), 2.4f));
        const float y = 0.2627f * d[0] + 0.678f * d[1] + 0.0593f * d[2];
        const float k = y > 0 ? std::pow(y, -1 / 6.f) : 0;
        for (int i = 0; i < 3; ++i) {
            const float e = std::min(1.f, d[i] * k);
            s[i] = e <= 1 / 12.f ? std::sqrt(3 * e) : 0.17883277f * std::log(12 * e - 0.28466892f) + 0.55991073f;
        }
    }
    // signal du fichier -> forces
    void inverse(const float *s, float *f, bool hlg) const
    {
        if (!hlg) {
            for (int i = 0; i < 3; ++i)
                f[i] = lue(m_inverse, s[i]);
            return;
        }
        float e[3];
        for (int i = 0; i < 3; ++i) {
            const float v = std::clamp(s[i], 0.f, 1.f);
            e[i] = v <= 0.5f ? v * v / 3 : (std::exp((v - 0.55991073f) / 0.17883277f) + 0.28466892f) / 12;
        }
        const float k = std::pow(0.2627f * e[0] + 0.678f * e[1] + 0.0593f * e[2], 0.2f) / 0.203f;
        for (int i = 0; i < 3; ++i)
            f[i] = std::pow(e[i] * k, 1 / 2.4f);
    }
    // image HDR (RVB BT.2020 du fichier, 16 bits) -> image normale (RVB BT.709, 8 bits). Jusqu'à environ 50 nits rien ne
    // change ; au-dessus, les lumières sont resserrées en douceur : 203 nits (blanc d'un titre) donne 213 sur 255, 1000 nits
    // 250. Moitié sur la couleur entière (teinte gardée), moitié par composante (les lumières vives blanchissent).
    // Calculé une fois pour 65 x 65 x 65 couleurs, puis lu entre les plus proches (tétraèdres : les gris restent gris).
    void normale(const uint16_t *s, int pasS, uint8_t *d, int pasD, size_t n, bool hlg) const
    {
        static const std::vector<float> tables[2] = {table(false), table(true)};
        const float *t = tables[hlg ? 1 : 0].data();
        constexpr float ECHELLE = (COTE - 1) / 65535.f;
        constexpr int PR = COTE * COTE * 4, PV = COTE * 4, PB = 4;
        const __m128 demi = _mm_set1_ps(0.5f);
        for (size_t i = 0; i < n; ++i, s += pasS, d += pasD) {
            const float r = s[0] * ECHELLE, v = s[1] * ECHELLE, b = s[2] * ECHELLE;
            const int ir = std::min(int(r), COTE - 2), iv = std::min(int(v), COTE - 2), ib = std::min(int(b), COTE - 2);
            float x = r - float(ir), y = v - float(iv), z = b - float(ib);
            int px = PR, py = PV, pz = PB; // rangés du plus grand reste au plus petit
            if (x < y) { std::swap(x, y); std::swap(px, py); }
            if (y < z) { std::swap(y, z); std::swap(py, pz); }
            if (x < y) { std::swap(x, y); std::swap(px, py); }
            const float *p = t + ir * PR + iv * PV + ib * PB;
            __m128 c = _mm_mul_ps(_mm_loadu_ps(p), _mm_set1_ps(1 - x));
            p += px;
            c = _mm_add_ps(c, _mm_mul_ps(_mm_loadu_ps(p), _mm_set1_ps(x - y)));
            p += py;
            c = _mm_add_ps(c, _mm_mul_ps(_mm_loadu_ps(p), _mm_set1_ps(y - z)));
            p += pz;
            c = _mm_add_ps(c, _mm_mul_ps(_mm_loadu_ps(p), _mm_set1_ps(z)));
            __m128i e = _mm_cvttps_epi32(_mm_add_ps(c, demi));
            e = _mm_packs_epi32(e, e);
            e = _mm_packus_epi16(e, e);
            const uint32_t o = uint32_t(_mm_cvtsi128_si32(e));
            d[0] = uint8_t(o);
            d[1] = uint8_t(o >> 8);
            d[2] = uint8_t(o >> 16);
        }
    }
    void exacte(const float *v, float *d, bool hlg) const // signal du fichier, 0 à 1 -> 0 à 255
    {
        float f[3];
        inverse(v, f, hlg);
        const float m = std::max({f[0], f[1], f[2]});
        if (m > GENOU) {
            const float k = lue(m_epaule, m / FORCE_MAX) / m;
            for (float &x : f)
                x = 0.5f * (x * k + lue(m_epaule, x / FORCE_MAX));
        }
        for (float &x : f)
            x = lue(m_lumiere, x);
        float c[3] = {1.660491f * f[0] - 0.587641f * f[1] - 0.07285f * f[2], -0.12455f * f[0] + 1.1329f * f[1] - 0.00835f * f[2],
                      -0.018151f * f[0] - 0.100579f * f[1] + 1.11873f * f[2]};
        // couleur hors du BT.709 : rapprochée du gris de même lumière, juste assez
        const float y = 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
        const float bas = std::min({c[0], c[1], c[2]}), haut = std::max({c[0], c[1], c[2]});
        float t = 1;
        if (bas < 0)
            t = y / (y - bas);
        if (haut > 1)
            t = std::min(t, (1 - y) / (haut - y));
        for (int k = 0; k < 3; ++k)
            d[k] = 255 * lue(m_puissance, std::sqrt(std::sqrt(std::max(0.f, t < 1 ? y + (c[k] - y) * t : c[k]))));
    }

private:
    static constexpr float GENOU = 0.55f;
    static constexpr int N = 8192;
    static constexpr float FORCE_MAX = 5.08f;
    CourbesHdr() : m_lineaire(65536), m_puissance(N + 2), m_pq(N + 2), m_inverse(N + 2), m_epaule(N + 2), m_lumiere(N + 2)
    {
        const double m1 = 2610.0 / 16384, m2 = 2523.0 / 32, c1 = 3424.0 / 4096, c2 = 2413.0 / 128, c3 = 2392.0 / 128;
        for (int i = 0; i < 65536; ++i)
            m_lineaire[size_t(i)] = float(std::pow(i / 65535.0, 2.4));
        for (int i = 0; i < N + 2; ++i) {
            const double x = double(i) / N;
            m_puissance[size_t(i)] = float(std::pow(x, 4 / 2.4));
            const double y = std::pow(std::min(1.0, 0.0203 * std::pow(x * x * FORCE_MAX, 2.4)), m1);
            m_pq[size_t(i)] = float(std::pow((c1 + c2 * y) / (1 + c3 * y), m2));
            const double f = x * FORCE_MAX;
            m_epaule[size_t(i)] = float(f <= GENOU ? f : GENOU + (1 - GENOU) * (1 - std::exp(-(f - GENOU) / (1 - GENOU))));
            m_lumiere[size_t(i)] = float(std::pow(x, 2.4));
            const double p = std::pow(std::min(1.0, x), 1 / m2);
            m_inverse[size_t(i)] = float(std::pow(std::pow(std::max(0.0, p - c1) / (c2 - c3 * p), 1 / m1) / 0.0203, 1 / 2.4));
        }
    }
    static constexpr int COTE = 65;
    std::vector<float> table(bool hlg) const
    {
        std::vector<float> t(size_t(COTE) * COTE * COTE * 4);
        float *o = t.data();
        for (int r = 0; r < COTE; ++r)
            for (int v = 0; v < COTE; ++v)
                for (int b = 0; b < COTE; ++b, o += 4) {
                    const float s[3] = {float(r) / (COTE - 1), float(v) / (COTE - 1), float(b) / (COTE - 1)};
                    exacte(s, o, hlg);
                }
        return t;
    }
    static float lue(const std::vector<float> &t, float x)
    {
        const float p = std::clamp(x, 0.f, 1.f) * N;
        const int i = int(p);
        return t[size_t(i)] + (t[size_t(i) + 1] - t[size_t(i)]) * (p - float(i));
    }
    std::vector<float> m_lineaire, m_puissance, m_pq, m_inverse, m_epaule, m_lumiere;
};
