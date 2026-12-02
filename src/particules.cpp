#include "particules.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace particules {

namespace {

constexpr double PI = 3.14159265358979;
const char *const CLES[NombreTypes] = {"neige", "pluie", "confettis", "etincelles", "braises", "poussiere", "bulles", "etoiles"};
const int MAXIMUM[NombreTypes] = {700, 900, 320, 260, 160, 320, 70, 220}; // nombre de particules à 100 %

// nombre pseudo-aléatoire 0 à 1, toujours le même pour (particule, indice)
double hasard(uint32_t i, uint32_t k)
{
    uint32_t x = i * 0x9E3779B1u ^ (k + 0x7F4A7C15u) * 0x85EBCA77u;
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return (x & 0xFFFFFF) / double(0x1000000);
}

double frac(double v)
{
    return v - std::floor(v);
}

struct Couleur {
    double r, g, b;
};

Couleur couleurDe(uint32_t c)
{
    return {((c >> 16) & 255) / 255.0, ((c >> 8) & 255) / 255.0, (c & 255) / 255.0};
}

Couleur melange(Couleur a, Couleur b, double k)
{
    return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k};
}

// un point de couleur posé « par-dessus » (alpha non prémultiplié)
inline void poser(uint8_t *p, Couleur c, double a)
{
    if (a <= 0.002)
        return;
    a = std::min(1.0, a);
    const double ad = p[3] / 255.0, ao = a + ad * (1 - a);
    if (ao <= 0)
        return;
    const double cs[3] = {c.r, c.g, c.b};
    for (int k = 0; k < 3; ++k) {
        const double v = (cs[k] * a + p[k] / 255.0 * ad * (1 - a)) / ao;
        p[k] = uint8_t(std::clamp(int(v * 255 + 0.5), 0, 255));
    }
    p[3] = uint8_t(std::clamp(int(ao * 255 + 0.5), 0, 255));
}

struct Toile {
    uint8_t *px;
    int l, h;

    // disque : dur (bord adouci d'un pixel) ou doux (dégradé jusqu'au bord)
    void disque(double x, double y, double r, Couleur c, double a, bool doux)
    {
        if (r < 0.3 || a <= 0.002)
            return;
        const int x0 = std::max(0, int(std::floor(x - r - 1))), x1 = std::min(l - 1, int(std::ceil(x + r + 1)));
        const int y0 = std::max(0, int(std::floor(y - r - 1))), y1 = std::min(h - 1, int(std::ceil(y + r + 1)));
        for (int j = y0; j <= y1; ++j)
            for (int i = x0; i <= x1; ++i) {
                const double d = std::hypot(i + 0.5 - x, j + 0.5 - y);
                double k;
                if (doux) {
                    if (d >= r)
                        continue;
                    k = 1 - d / r;
                    k *= k;
                } else {
                    k = std::clamp(r - d + 0.5, 0.0, 1.0);
                }
                poser(px + (size_t(j) * l + i) * 4, c, a * k);
            }
    }

    // anneau (bulle)
    void anneau(double x, double y, double r, double e, Couleur c, double a)
    {
        const int x0 = std::max(0, int(x - r - 2)), x1 = std::min(l - 1, int(x + r + 2));
        const int y0 = std::max(0, int(y - r - 2)), y1 = std::min(h - 1, int(y + r + 2));
        for (int j = y0; j <= y1; ++j)
            for (int i = x0; i <= x1; ++i) {
                const double d = std::hypot(i + 0.5 - x, j + 0.5 - y);
                const double k = std::clamp(e / 2 + 0.5 - std::abs(d - r), 0.0, 1.0) + (d < r ? 0.08 : 0);
                poser(px + (size_t(j) * l + i) * 4, c, a * std::min(1.0, k));
            }
    }

    // rectangle tourné (confetti)
    void rectangle(double x, double y, double w, double hh, double angle, Couleur c, double a)
    {
        const double ca = std::cos(angle), sa = std::sin(angle), rr = std::hypot(w, hh) / 2 + 1;
        const int x0 = std::max(0, int(x - rr)), x1 = std::min(l - 1, int(x + rr));
        const int y0 = std::max(0, int(y - rr)), y1 = std::min(h - 1, int(y + rr));
        for (int j = y0; j <= y1; ++j)
            for (int i = x0; i <= x1; ++i) {
                const double dx = i + 0.5 - x, dy = j + 0.5 - y;
                const double u = dx * ca + dy * sa, v = -dx * sa + dy * ca;
                const double k = std::clamp(w / 2 - std::abs(u) + 0.5, 0.0, 1.0) * std::clamp(hh / 2 - std::abs(v) + 0.5, 0.0, 1.0);
                poser(px + (size_t(j) * l + i) * 4, c, a * k);
            }
    }

    // trait (goutte de pluie) : suite de petits disques
    void trait(double x0, double y0, double x1, double y1, double r, Couleur c, double a)
    {
        const double n = std::max(1.0, std::hypot(x1 - x0, y1 - y0));
        for (double s = 0; s <= n; s += 1)
            disque(x0 + (x1 - x0) * s / n, y0 + (y1 - y0) * s / n, r, c, a * (0.3 + 0.7 * s / n), false);
    }
};

} // namespace

const char *cle(int type)
{
    return CLES[std::clamp(type, 0, NombreTypes - 1)];
}

int typeDe(const char *c)
{
    if (!c)
        return -1;
    for (int i = 0; i < NombreTypes; ++i)
        if (std::strcmp(c, CLES[i]) == 0)
            return i;
    return -1;
}

void dessiner(uint8_t *rgba, int l, int h, double t, const Reglages &r)
{
    if (!rgba || l <= 0 || h <= 0)
        return;
    Toile toile{rgba, l, h};
    const int type = std::clamp(r.type, 0, NombreTypes - 1);
    const int n = int(std::lround(std::clamp(r.quantite, 0.0, 100.0) / 100 * MAXIMUM[type]));
    const double echelle = h / 1080.0 * std::clamp(r.taille, 10.0, 400.0) / 100; // tailles prévues pour 1080 lignes
    const double v = std::clamp(r.vitesse, 0.0, 500.0) / 100;
    const double vent = std::clamp(r.vent, -100.0, 100.0) / 100;
    const double tv = t * v; // temps « à la vitesse choisie »
    const Couleur c1 = couleurDe(r.couleur), c2 = couleurDe(r.couleur2);
    const Couleur vives[6] = {c1, c2, {0.98, 0.27, 0.36}, {0.25, 0.78, 0.98}, {0.99, 0.84, 0.2}, {0.45, 0.9, 0.45}};
    for (int i = 0; i < n; ++i) {
        const uint32_t u = uint32_t(i);
        const double r1 = hasard(u, 1), r2 = hasard(u, 2), r3 = hasard(u, 3), r4 = hasard(u, 4), r5 = hasard(u, 5);
        switch (type) {
        case Neige: {
            const double prof = 0.35 + 0.65 * r5; // les plus gros (proches) tombent plus vite
            const double y = frac(r1 + tv * (0.05 + 0.09 * prof)) * 1.1 - 0.05;
            const double x = frac(r2 + vent * 0.12 * tv * prof + 0.025 * std::sin(tv * (0.6 + r3) + 2 * PI * r4));
            toile.disque(x * l, y * h, (1.6 + 4.5 * prof) * echelle, c1, 0.55 + 0.45 * prof, true);
            break;
        }
        case Pluie: {
            const double prof = 0.4 + 0.6 * r5;
            const double vy = (1.3 + 0.9 * prof), vx = vent * 0.45;
            const double y = frac(r1 + tv * vy) * 1.2 - 0.1;
            const double x = frac(r2 + vx * tv);
            const double longueur = (18 + 30 * prof) * echelle;
            const double norme = std::hypot(vx * l, vy * h);
            const double dx = vx * l / norme * longueur, dy = vy * h / norme * longueur;
            toile.trait(x * l - dx, y * h - dy, x * l, y * h, (0.6 + 0.7 * prof) * echelle, c1, 0.25 + 0.3 * prof);
            break;
        }
        case Confettis: {
            const double y = frac(r1 + tv * (0.12 + 0.12 * r5)) * 1.1 - 0.05;
            const double x = frac(r2 + vent * 0.1 * tv + 0.03 * std::sin(tv * (1.2 + r3) + 2 * PI * r4));
            const double tour = tv * (2 + 4 * r3) + 2 * PI * r1;
            const double w = (7 + 5 * r4) * echelle, hh = (4 + 3 * r5) * echelle * std::max(0.15, std::abs(std::cos(tv * (3 + 3 * r2) + r4 * 6)));
            toile.rectangle(x * l, y * h, w, hh, tour, vives[i % 6], 0.95);
            break;
        }
        case Etincelles: {
            // une gerbe qui jaillit du bas : chaque étincelle naît, monte, retombe et s'éteint, puis renaît ailleurs
            const double duree = 1.1 + 0.8 * r5;
            const double depart = tv + r1 * duree;
            const uint32_t cycle = uint32_t(std::floor(depart / duree));
            const double age = frac(depart / duree) * duree;
            const double ox = 0.5 + (hasard(u, 10 + cycle) - 0.5) * 0.5;
            const double vx = (hasard(u, 20 + cycle) - 0.5) * 0.55 + vent * 0.25;
            const double vy = -(0.75 + 0.7 * hasard(u, 30 + cycle));
            const double x = ox + vx * age, y = 1.02 + vy * age + 0.55 * age * age;
            const double vie = 1 - age / duree;
            const Couleur c = melange(c1, c2, 1 - vie);
            toile.disque(x * l, y * h, 7 * echelle, c, 0.18 * vie, true); // lueur
            toile.disque(x * l, y * h, (1.3 + 1.2 * r3) * echelle, melange(c, {1, 1, 1}, 0.5), vie, false);
            break;
        }
        case Braises: {
            const double y = 1.05 - frac(r1 + tv * (0.05 + 0.08 * r5)) * 1.2;
            const double x = frac(r2 + vent * 0.08 * tv + 0.03 * std::sin(tv * (0.8 + r3) + 2 * PI * r4));
            const double eclat = 0.55 + 0.45 * std::sin(tv * (5 + 6 * r3) + 2 * PI * r2);
            const Couleur c = melange(c2, c1, r4);
            toile.disque(x * l, y * h, (9 + 8 * r5) * echelle, c, 0.12 * eclat, true);
            toile.disque(x * l, y * h, (1.5 + 2 * r5) * echelle, c, 0.85 * eclat, true);
            break;
        }
        case Poussiere: {
            const double x = frac(r1 + vent * 0.03 * tv + 0.02 * std::sin(tv * (0.2 + 0.3 * r3) + 2 * PI * r4));
            const double y = frac(r2 + 0.008 * tv + 0.02 * std::cos(tv * (0.15 + 0.3 * r4) + 2 * PI * r3));
            const double eclat = 0.25 + 0.35 * (0.5 + 0.5 * std::sin(tv * (0.7 + r5) + 2 * PI * r1));
            toile.disque(x * l, y * h, (1 + 2.2 * r5) * echelle, c1, eclat, true);
            break;
        }
        case Bulles: {
            const double y = 1.1 - frac(r1 + tv * (0.06 + 0.07 * r5)) * 1.25;
            const double x = frac(r2 + vent * 0.06 * tv + 0.025 * std::sin(tv * (1.4 + r3) + 2 * PI * r4));
            const double rr = (8 + 18 * r5) * echelle;
            toile.anneau(x * l, y * h, rr, 1.6 * echelle + 0.6, c1, 0.6);
            toile.disque(x * l - rr * 0.35, y * h - rr * 0.35, rr * 0.22, {1, 1, 1}, 0.7, true); // reflet
            break;
        }
        case Etoiles: {
            const double x = r1, y = r2;
            double eclat = std::sin(tv * (1.2 + 2.5 * r3) + 2 * PI * r4);
            eclat = eclat > 0 ? eclat * eclat * eclat : 0;
            if (eclat < 0.02)
                break;
            const double rr = (2 + 4 * r5) * echelle;
            const Couleur c = melange(c1, c2, r3 * 0.5);
            toile.disque(x * l, y * h, rr * 4, c, 0.15 * eclat, true);
            toile.trait(x * l - rr * 4, y * h, x * l + rr * 4, y * h, 0.5 * echelle + 0.4, c, 0.9 * eclat);
            toile.trait(x * l, y * h - rr * 4, x * l, y * h + rr * 4, 0.5 * echelle + 0.4, c, 0.9 * eclat);
            toile.disque(x * l, y * h, rr * 0.6, {1, 1, 1}, eclat, false);
            break;
        }
        }
    }
}

} // namespace particules
