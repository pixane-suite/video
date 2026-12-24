#include "couleurs_calcul.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

namespace couleurs {

void direction(double x, double y, double d[3])
{
    const double force = std::min(1.0, std::hypot(x, y));
    const double a = std::atan2(y, x);
    constexpr double tiers = 2.0943951023931953; // 120°
    d[0] = force * std::cos(a);
    d[1] = force * std::cos(a - tiers);
    d[2] = force * std::cos(a + tiers);
}

double courbe(const Courbe &c, double x)
{
    if (c.size() < 2)
        return x;
    if (x <= c.front().first)
        return c.front().second;
    if (x >= c.back().first)
        return c.back().second;
    // pentes de Fritsch-Carlson : la courbe passe par les points sans dépasser (pas de bosses)
    const size_t n = c.size();
    std::vector<double> pente(n - 1), m(n);
    for (size_t i = 0; i + 1 < n; ++i) {
        const double dx = std::max(1e-9, c[i + 1].first - c[i].first);
        pente[i] = (c[i + 1].second - c[i].second) / dx;
    }
    m[0] = pente[0];
    m[n - 1] = pente[n - 2];
    for (size_t i = 1; i + 1 < n; ++i)
        m[i] = pente[i - 1] * pente[i] <= 0 ? 0 : (pente[i - 1] + pente[i]) / 2;
    for (size_t i = 0; i + 1 < n; ++i) {
        if (std::abs(pente[i]) < 1e-12) {
            m[i] = m[i + 1] = 0;
            continue;
        }
        const double a = m[i] / pente[i], b = m[i + 1] / pente[i];
        const double s = a * a + b * b;
        if (s > 9) {
            const double t = 3 / std::sqrt(s);
            m[i] = t * a * pente[i];
            m[i + 1] = t * b * pente[i];
        }
    }
    size_t i = 0;
    while (i + 2 < n && x > c[i + 1].first)
        ++i;
    const double h = std::max(1e-9, c[i + 1].first - c[i].first);
    const double t = (x - c[i].first) / h;
    const double t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * c[i].second + (t3 - 2 * t2 + t) * h * m[i] + (-2 * t3 + 3 * t2) * c[i + 1].second
           + (t3 - t2) * h * m[i + 1];
}

void table(const Courbe &c, uint8_t sortie[256])
{
    for (int v = 0; v < 256; ++v)
        sortie[v] = uint8_t(std::clamp(int(std::lround(courbe(c, v / 255.0) * 255)), 0, 255));
}

Courbe lireCourbe(const char *texte)
{
    Courbe c;
    if (!texte)
        return c;
    const char *p = texte;
    while (*p) {
        char *fin = nullptr;
        const double x = std::strtod(p, &fin);
        if (fin == p || *fin != ',')
            break;
        p = fin + 1;
        const double y = std::strtod(p, &fin);
        if (fin == p)
            break;
        c.emplace_back(std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0));
        p = fin;
        if (*p == ';')
            ++p;
    }
    std::sort(c.begin(), c.end());
    return c;
}

std::string ecrireCourbe(const Courbe &c)
{
    std::string t;
    char tampon[64];
    for (const auto &[x, y] : c) {
        std::snprintf(tampon, sizeof tampon, "%s%.4f,%.4f", t.empty() ? "" : ";", x, y);
        t += tampon;
    }
    return t;
}

double roue(const Roue &ombres, const Roue &moyens, const Roue &lumieres, int k, double x)
{
    double dO[3], dM[3], dL[3];
    direction(ombres.x, ombres.y, dO);
    direction(moyens.x, moyens.y, dM);
    direction(lumieres.x, lumieres.y, dL);
    const double lift = ombres.niveau / 100 * 0.3 + dO[k] * 0.15, gain = 1 + lumieres.niveau / 100 * 0.5 + dL[k] * 0.3;
    x = lift + x * (gain - lift);
    return x <= 0 ? std::min(0.0, x) : std::pow(x, 1 / std::pow(2.0, moyens.niveau / 100 + dM[k] * 0.5));
}

void tablesRoues(const Roue &ombres, const Roue &moyens, const Roue &lumieres, uint8_t sortie[3][256])
{
    double dO[3], dM[3], dL[3];
    direction(ombres.x, ombres.y, dO);
    direction(moyens.x, moyens.y, dM);
    direction(lumieres.x, lumieres.y, dL);
    for (int k = 0; k < 3; ++k) {
        // ombres : relève (ou enfonce) le noir ; lumières : gain sur le blanc ; tons moyens : gamma
        const double lift = ombres.niveau / 100 * 0.3 + dO[k] * 0.15;
        const double gain = 1 + lumieres.niveau / 100 * 0.5 + dL[k] * 0.3;
        const double gamma = std::pow(2.0, moyens.niveau / 100 + dM[k] * 0.5);
        for (int v = 0; v < 256; ++v) {
            double x = v / 255.0;
            x = lift + x * (gain - lift);
            x = std::pow(std::clamp(x, 0.0, 1.0), 1 / gamma);
            sortie[k][v] = uint8_t(std::clamp(int(std::lround(x * 255)), 0, 255));
        }
    }
}

namespace {

std::shared_ptr<const Lut3d> lireLut(const std::string &chemin)
{
#ifdef _WIN32
    // chemin en UTF-8 : ouvert en UTF-16 sous Windows (accents)
    std::wstring large;
    {
        const std::string &s = chemin;
        size_t i = 0;
        while (i < s.size()) {
            unsigned c = uint8_t(s[i]);
            int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
            unsigned u = n == 0 ? c : n == 1 ? c & 0x1F : n == 2 ? c & 0x0F : c & 0x07;
            for (int k = 1; k <= n && i + k < s.size(); ++k)
                u = (u << 6) | (uint8_t(s[i + k]) & 0x3F);
            i += n + 1;
            if (u >= 0x10000) {
                u -= 0x10000;
                large += wchar_t(0xD800 + (u >> 10));
                large += wchar_t(0xDC00 + (u & 0x3FF));
            } else {
                large += wchar_t(u);
            }
        }
    }
    std::ifstream f(large);
#else
    std::ifstream f(chemin);
#endif
    if (!f)
        return nullptr;
    auto l = std::make_shared<Lut3d>();
    std::string ligne;
    while (std::getline(f, ligne)) {
        if (!ligne.empty() && ligne.back() == '\r')
            ligne.pop_back();
        const size_t debut = ligne.find_first_not_of(" \t");
        if (debut == std::string::npos || ligne[debut] == '#')
            continue;
        std::istringstream in(ligne.substr(debut));
        std::string mot;
        in >> mot;
        if (mot == "LUT_3D_SIZE") {
            in >> l->n;
            if (l->n < 2 || l->n > 256)
                return nullptr;
            l->v.reserve(size_t(l->n) * l->n * l->n * 3);
        } else if (mot == "DOMAIN_MIN") {
            in >> l->min[0] >> l->min[1] >> l->min[2];
        } else if (mot == "DOMAIN_MAX") {
            in >> l->max[0] >> l->max[1] >> l->max[2];
        } else if (mot == "TITLE" || mot == "LUT_1D_SIZE" || mot == "LUT_1D_INPUT_RANGE" || mot == "LUT_3D_INPUT_RANGE") {
            if (mot == "LUT_1D_SIZE")
                return nullptr; // LUT 1D : pas prise en charge
        } else {
            std::istringstream nombres(ligne.substr(debut));
            float r, v, b;
            if (nombres >> r >> v >> b) {
                l->v.push_back(r);
                l->v.push_back(v);
                l->v.push_back(b);
            }
        }
    }
    if (l->n < 2 || l->v.size() != size_t(l->n) * l->n * l->n * 3)
        return nullptr;
    return l;
}

} // namespace

std::shared_ptr<const Lut3d> lut(const std::string &chemin)
{
    static std::mutex verrou;
    static std::map<std::string, std::shared_ptr<const Lut3d>> cache;
    std::lock_guard<std::mutex> g(verrou);
    auto it = cache.find(chemin);
    if (it != cache.end())
        return it->second;
    auto l = lireLut(chemin);
    cache[chemin] = l;
    return l;
}

void Lut3d::appliquer(uint8_t *px, int pixels, double force) const
{
    if (n < 2 || force <= 0)
        return;
    // place de chaque valeur 0..255 dans la grille (une table par canal)
    float place[3][256];
    for (int k = 0; k < 3; ++k) {
        const double etendue = std::max(1e-6, max[k] - min[k]);
        for (int v = 0; v < 256; ++v)
            place[k][v] = float(std::clamp((v / 255.0 - min[k]) / etendue, 0.0, 1.0) * (n - 1));
    }
    const float f = float(std::clamp(force, 0.0, 1.0));
    const int n2 = n * n;
    const float *d = v.data();
    for (int i = 0; i < pixels; ++i, px += 4) {
        const float pr = place[0][px[0]], pv = place[1][px[1]], pb = place[2][px[2]];
        const int r0 = std::min(int(pr), n - 2), v0 = std::min(int(pv), n - 2), b0 = std::min(int(pb), n - 2);
        const float fr = pr - r0, fv = pv - v0, fb = pb - b0;
        float res[3];
        for (int k = 0; k < 3; ++k) {
            auto c = [&](int r, int g, int b) { return d[(size_t(b) * n2 + size_t(g) * n + r) * 3 + k]; };
            const float c00 = c(r0, v0, b0) * (1 - fr) + c(r0 + 1, v0, b0) * fr;
            const float c10 = c(r0, v0 + 1, b0) * (1 - fr) + c(r0 + 1, v0 + 1, b0) * fr;
            const float c01 = c(r0, v0, b0 + 1) * (1 - fr) + c(r0 + 1, v0, b0 + 1) * fr;
            const float c11 = c(r0, v0 + 1, b0 + 1) * (1 - fr) + c(r0 + 1, v0 + 1, b0 + 1) * fr;
            res[k] = (c00 * (1 - fv) + c10 * fv) * (1 - fb) + (c01 * (1 - fv) + c11 * fv) * fb;
        }
        for (int k = 0; k < 3; ++k) {
            const float nouveau = std::clamp(res[k], 0.0f, 1.0f) * 255;
            px[k] = uint8_t(std::lround(px[k] + (nouveau - px[k]) * f));
        }
    }
}

void Lut3d::appliquer(float *px, int pixels, double force) const
{
    if (n < 2 || force <= 0)
        return;
    const float f = float(std::clamp(force, 0.0, 1.0));
    for (int i = 0; i < pixels; ++i, px += 4) {
        // couleur ramenée sous le blanc, corrigée, puis sa lumière rendue ; hors du BT.709, l'écart est rendu aussi
        const float au = std::max({1.f, px[0] / 255, px[1] / 255, px[2] / 255});
        int c0[3];
        float r[3], sous[3], res[3];
        for (int k = 0; k < 3; ++k) {
            const float v = px[k] / 255 / au;
            sous[k] = std::min(0.f, v);
            const float p = float(std::clamp((std::max(0.f, v) - min[k]) / std::max(1e-6, max[k] - min[k]), 0.0, 1.0) * (n - 1));
            c0[k] = std::min(int(p), n - 2);
            r[k] = p - float(c0[k]);
        }
        const float *d = this->v.data() + ((size_t(c0[2]) * n + c0[1]) * n + c0[0]) * 3;
        const size_t pas[3] = {3, size_t(n) * 3, size_t(n) * n * 3};
        for (int k = 0; k < 3; ++k) {
            auto ligne = [&](const float *q) { return q[k] + (q[k + pas[0]] - q[k]) * r[0]; };
            auto carre = [&](const float *q) { const float a = ligne(q); return a + (ligne(q + pas[1]) - a) * r[1]; };
            const float a = carre(d);
            res[k] = std::clamp(a + (carre(d + pas[2]) - a) * r[2], 0.f, 1.f) + sous[k];
        }
        for (int k = 0; k < 3; ++k)
            px[k] += (res[k] * au * 255 - px[k]) * f;
    }
}

} // namespace couleurs
