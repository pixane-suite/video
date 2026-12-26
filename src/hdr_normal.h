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
    // Image de travail d'une vidéo HDR avec effets, fondus ou transitions : RVB BT.709 + opacité, entiers 16 bits signés,
    // même courbe que l'aperçu (gamma 2,4) ; TRAVAIL = blanc normal (203 nits) et opaque. Les lumières HDR vont au-dessus
    // (jusqu'à 10 000 nits), une couleur plus vive que le BT.709 descend un peu sous 0 : rien n'est perdu.
    static constexpr int TRAVAIL = 5100;
    // blanc d'une image Y Cb Cr passée en RVB 16 bits par swscale : un peu moins que 65535 (mesuré le 24/12/2026, pareil
    // pour toutes ses façons de calculer) ; sans cela, 1000 nits en devenaient 973
    static constexpr float BLANC_SWS = 65283.f;
    void versTravail(const uint16_t *s, int16_t *d, size_t n, bool hlg) const // RVBA du fichier, 16 bits
    {
        for (size_t i = 0; i < n; ++i, s += 4, d += 4) {
            const float v[3] = {std::min(1.f, s[0] / BLANC_SWS), std::min(1.f, s[1] / BLANC_SWS), std::min(1.f, s[2] / BLANC_SWS)};
            const int a = s[3] >= 65280 ? TRAVAIL : (s[3] * TRAVAIL + 32767) / 65535;
            float f[3];
            inverse(v, f, hlg);
            for (float &x : f)
                x = LUMIERE_MAX * lue(m_lumiere, x / FORCE_MAX);
            const float c[3] = {1.660491f * f[0] - 0.587641f * f[1] - 0.07285f * f[2], -0.12455f * f[0] + 1.1329f * f[1] - 0.00835f * f[2],
                                -0.018151f * f[0] - 0.100579f * f[1] + 1.11873f * f[2]};
            for (int k = 0; k < 3; ++k) {
                const float r = racine(std::abs(c[k])) * TRAVAIL;
                d[k] = int16_t(std::clamp(c[k] < 0 ? -r - 0.5f : r + 0.5f, -32767.f, 32767.f));
            }
            d[3] = int16_t(a);
        }
    }
    // image de travail (float, 1 = blanc normal) : aucune composante BT.2020 au-dessus de « plafond »
    void plafonner(float *c, float plafond) const
    {
        if (std::max({c[0], c[1], c[2]}) <= plafond)
            return;
        float l[3];
        for (int k = 0; k < 3; ++k)
            l[k] = std::copysign(std::pow(std::abs(c[k]), 2.4f), c[k]);
        const float haut = std::pow(plafond, 2.4f);
        const float d[3] = {std::min(haut, 0.627404f * l[0] + 0.329283f * l[1] + 0.043313f * l[2]),
                            std::min(haut, 0.069097f * l[0] + 0.919541f * l[1] + 0.011362f * l[2]),
                            std::min(haut, 0.016391f * l[0] + 0.088013f * l[1] + 0.895595f * l[2])};
        const float r[3] = {1.660491f * d[0] - 0.587641f * d[1] - 0.07285f * d[2], -0.12455f * d[0] + 1.1329f * d[1] - 0.00835f * d[2],
                            -0.018151f * d[0] - 0.100579f * d[1] + 1.11873f * d[2]};
        for (int k = 0; k < 3; ++k)
            c[k] = std::copysign(std::pow(std::abs(r[k]), 1 / 2.4f), r[k]);
    }
    void force(const int16_t *s, float *f) const // image de travail -> forces BT.2020
    {
        float c[3];
        for (int k = 0; k < 3; ++k) {
            const float x = std::abs(float(s[k])) / TRAVAIL;
            c[k] = x <= 1 ? lue(m_lumiere, x) : LUMIERE_MAX * lue(m_lumiere, x / FORCE_MAX);
            if (s[k] < 0)
                c[k] = -c[k];
        }
        f[0] = racine(std::max(0.f, 0.627404f * c[0] + 0.329283f * c[1] + 0.043313f * c[2]));
        f[1] = racine(std::max(0.f, 0.069097f * c[0] + 0.919541f * c[1] + 0.011362f * c[2]));
        f[2] = racine(std::max(0.f, 0.016391f * c[0] + 0.088013f * c[1] + 0.895595f * c[2]));
    }
    // image HDR (RVB BT.2020 du fichier, 16 bits) -> image normale (RVB BT.709, 8 bits). Jusqu'à environ 50 nits rien ne
    // change ; au-dessus, les lumières sont resserrées en douceur : 203 nits (blanc d'un titre) donne 213 sur 255, 1000 nits
    // 250. Moitié sur la couleur entière (teinte gardée), moitié par composante (les lumières vives blanchissent).
    // Calculé une fois pour 65 x 65 x 65 couleurs, puis lu entre les plus proches (tétraèdres : les gris restent gris).
    void normale(const uint16_t *s, int pasS, uint8_t *d, int pasD, size_t n, bool hlg) const
    {
        static const std::vector<float> tables[2] = {table(false), table(true)};
        const float *t = tables[hlg ? 1 : 0].data();
        constexpr float ECHELLE = (COTE - 1) / BLANC_SWS;
        constexpr int PR = COTE * COTE * 4, PV = COTE * 4, PB = 4;
        const __m128 demi = _mm_set1_ps(0.5f);
        for (size_t i = 0; i < n; ++i, s += pasS, d += pasD) {
            constexpr float FIN = COTE - 1;
            const float r = std::min(FIN, s[0] * ECHELLE), v = std::min(FIN, s[1] * ECHELLE), b = std::min(FIN, s[2] * ECHELLE);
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
    // L'inverse : couleur normale (0 à 255, comme rendue par normale()) -> image de travail (float, 1 = blanc normal). Pour
    // une retouche calculée en couleurs normales et recollée dans la vidéo HDR ; plafond : lumière la plus forte.
    void depuisNormale(const uint8_t *s, float *d, float plafond) const
    {
        const uint16_t t[3] = {uint16_t(s[0] * 257), uint16_t(s[1] * 257), uint16_t(s[2] * 257)};
        float f[3];
        force(t, f);
        const float m = std::max({f[0], f[1], f[2]});
        if (m > GENOU) {
            const float M = std::min(plafond, ouvrir(m)), k = serrer(M) / M;
            for (float &x : f) { // 0,5 (x k + serrer(x)) = o
                const float o = x;
                x = std::min(M, o / k);
                for (int i = 0; i < 8; ++i)
                    x -= (0.5f * (x * k + serrer(x)) - o) / (0.5f * (k + (x > GENOU ? std::exp((GENOU - x) / (1 - GENOU)) : 1.f)));
                x = std::clamp(x, 0.f, M);
            }
        }
        for (float &x : f)
            x = std::pow(x, 2.4f);
        const float c[3] = {1.660491f * f[0] - 0.587641f * f[1] - 0.07285f * f[2], -0.12455f * f[0] + 1.1329f * f[1] - 0.00835f * f[2],
                            -0.018151f * f[0] - 0.100579f * f[1] + 1.11873f * f[2]};
        for (int k = 0; k < 3; ++k)
            d[k] = std::copysign(std::pow(std::abs(c[k]), 1 / 2.4f), c[k]);
    }
    // lumières au-dessus du genou resserrées sous 1 (même forme que normale()), et rouvertes sans perte
    static float serrer(float f) { return f <= GENOU ? f : GENOU + (1 - GENOU) * (1 - std::exp(-(f - GENOU) / (1 - GENOU))); }
    static float ouvrir(float y) { return y <= GENOU ? y : GENOU - (1 - GENOU) * std::log(std::max(1e-5f, (1 - y) / (1 - GENOU))); }
    void exacte(const float *v, float *d, bool hlg) const // signal du fichier, 0 à 1 -> 0 à 255
    {
        float f[3];
        inverse(v, f, hlg);
        normaleDeForces(f, d);
    }
    void normaleDeForces(float (&f)[3], float *d) const // forces BT.2020 -> couleur normale, 0 à 255
    {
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
        garderTeinte(c);
        for (int k = 0; k < 3; ++k)
            d[k] = 255 * lue(m_puissance, std::sqrt(std::sqrt(std::clamp(c[k], 0.f, 1.f))));
    }
    // Couleur (lumière linéaire) trop vive pour le BT.709 : ramenée juste au bord, sans changer la teinte vue par l'oeil
    // (espace Oklab de Björn Ottosson, domaine public). Une flamme orange reste orange ; vers le gris de même lumière, comme
    // avant le 26/12/2026, elle devenait rose. Les couleurs qui rentrent déjà ne changent pas.
    static void garderTeinte(float *c)
    {
        if (std::min({c[0], c[1], c[2]}) >= 0 && std::max({c[0], c[1], c[2]}) <= 1)
            return;
        const float l = std::cbrt(0.41222147f * c[0] + 0.53633254f * c[1] + 0.05144599f * c[2]);
        const float m = std::cbrt(0.2119035f * c[0] + 0.68069955f * c[1] + 0.10739696f * c[2]);
        const float s = std::cbrt(0.08830246f * c[0] + 0.28171884f * c[1] + 0.6299787f * c[2]);
        const float L = 0.21045426f * l + 0.79361779f * m - 0.00407205f * s;
        const float a = 1.9779985f * l - 2.4285922f * m + 0.45059371f * s, b = 0.02590404f * l + 0.78277177f * m - 0.80867577f * s;
        // vers un gris un peu plus proche du milieu : une couleur très vive perd un peu de clarté plutôt que sa couleur
        const float ecart = L - 0.5f, e = 0.5f + std::abs(ecart) + std::sqrt(a * a + b * b);
        const float but = std::clamp(0.5f * (1 + std::copysign(e - std::sqrt(std::max(0.f, e * e - 2 * std::abs(ecart))), ecart)), 0.f, 1.f);
        float garde = 0, trop = 1, r[3] = {but * but * but, but * but * but, but * but * but};
        for (int i = 0; i < 14; ++i) {
            const float t = 0.5f * (garde + trop), Lt = but + (L - but) * t, at = a * t, bt = b * t;
            const float l3 = Lt + 0.39633778f * at + 0.21580376f * bt, m3 = Lt - 0.10556135f * at - 0.06385417f * bt,
                        s3 = Lt - 0.08948418f * at - 1.29148555f * bt;
            const float x = l3 * l3 * l3, y = m3 * m3 * m3, z = s3 * s3 * s3;
            const float q[3] = {4.07674166f * x - 3.30771159f * y + 0.23096993f * z, -1.26843801f * x + 2.60975740f * y - 0.34131940f * z,
                                -0.00419609f * x - 0.70341861f * y + 1.70761470f * z};
            if (std::min({q[0], q[1], q[2]}) >= -1e-4f && std::max({q[0], q[1], q[2]}) <= 1.0001f) {
                garde = t;
                for (int k = 0; k < 3; ++k)
                    r[k] = q[k];
            } else {
                trop = t;
            }
        }
        for (int k = 0; k < 3; ++k)
            c[k] = std::clamp(r[k], 0.f, 1.f);
    }

private:
    static constexpr float GENOU = 0.55f;
    static constexpr int N = 8192;
    static constexpr float FORCE_MAX = 5.08f;
    static constexpr float LUMIERE_MAX = 49.439368f; // FORCE_MAX ^ 2,4
    float racine(float x) const // x ^ (1 / 2,4)
    {
        return x <= 1 ? lue(m_puissance, std::sqrt(std::sqrt(x))) : 6.8129207f * lue(m_puissance, std::sqrt(std::sqrt(x / 100)));
    }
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
