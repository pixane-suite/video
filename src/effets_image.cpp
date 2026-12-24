#include "effets_image.h"

#include "image_calcul.h"
#include "ofx_hote.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <functional>
#include <sstream>
#include <thread>
#include <type_traits>

namespace effets {

namespace {

constexpr double PI = 3.14159265358979323846;

// Chaque effet est écrit une fois pour deux sortes d'images : « uint8_t » (cas courant) et « float » (vidéo HDR exportée en
// HDR). Même échelle : 0 à 255 ; en « float » les lumières HDR dépassent 255 et rien n'est arrondi ni coupé au blanc.
template <class P>
using Image = std::vector<P>;
template <class P>
constexpr bool FIN = std::is_same_v<P, float>;

// lignes réparties sur les cœurs du processeur
void parallele(int h, const std::function<void(int, int)> &f)
{
    if (h < 64)
        f(0, h);
    else
        image::parLignes(h, size_t(h) * 4000, f); // l'équipe de fils commune (image_calcul)
}

inline uint8_t u8(double v) { return uint8_t(std::clamp(v, 0.0, 255.0) + 0.5); }
template <class P>
inline P borne(double v)
{
    if constexpr (FIN<P>)
        return float(v);
    else
        return u8(v);
}
template <class P>
inline P arrondi(double v)
{
    if constexpr (FIN<P>)
        return float(v);
    else
        return uint8_t(v + 0.5);
}
template <class P>
inline double lum(const P *p, double r = 0.299, double v = 0.587, double b = 0.114)
{
    if constexpr (FIN<P>) // couleur plus vive que le BT.709 : sa composante négative ne doit pas assombrir le gris
        return r * std::max(0.f, p[0]) + v * std::max(0.f, p[1]) + b * std::max(0.f, p[2]);
    else
        return r * p[0] + v * p[1] + b * p[2];
}
inline double lisse(double a, double b, double x)
{
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

uint32_t hasard(uint32_t &g)
{
    g ^= g << 13;
    g ^= g >> 17;
    g ^= g << 5;
    return g;
}
double hasard01(uint32_t &g) { return (hasard(g) & 0xFFFFFF) / double(0x1000000); }

// teinte (degrés) -> couleur vive
void couleurTeinte(double teinte, double rgb[3])
{
    const double h = std::fmod(std::fmod(teinte, 360) + 360, 360) / 60;
    const double x = 1 - std::abs(std::fmod(h, 2) - 1);
    const int i = int(h);
    const double t[6][3] = {{1, x, 0}, {x, 1, 0}, {0, 1, x}, {0, x, 1}, {x, 0, 1}, {1, 0, x}};
    for (int k = 0; k < 3; ++k)
        rgb[k] = t[std::clamp(i, 0, 5)][k];
}

// pixel (x, y) avec interpolation, bords prolongés
template <class P>
inline void echantillon(const P *src, int l, int h, double x, double y, double out[4])
{
    x = std::clamp(x, 0.0, l - 1.0);
    y = std::clamp(y, 0.0, h - 1.0);
    const int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, l - 1), y1 = std::min(y0 + 1, h - 1);
    const double fx = x - x0, fy = y - y0;
    const P *a = src + (size_t(y0) * l + x0) * 4, *b = src + (size_t(y0) * l + x1) * 4,
                  *c = src + (size_t(y1) * l + x0) * 4, *d = src + (size_t(y1) * l + x1) * 4;
    for (int k = 0; k < 4; ++k)
        out[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + d[k] * fx) * fy;
}

// déformation : chaque pixel prend la couleur de source(x, y) ; « dehors » = transparent hors de l'image
template <class P>
void deformer(P *px, int l, int h, const std::function<bool(double, double, double &, double &)> &source)
{
    const Image<P> src(px, px + size_t(l) * h * 4);
    parallele(h, [&](int y0, int y1) {
        double c[4];
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < l; ++x) {
                P *d = px + (size_t(y) * l + x) * 4;
                double sx, sy;
                if (!source(x, y, sx, sy)) {
                    d[0] = d[1] = d[2] = 0;
                    d[3] = 255;
                    continue;
                }
                echantillon(src.data(), l, h, sx, sy, c);
                for (int k = 0; k < 4; ++k)
                    d[k] = arrondi<P>(c[k]);
            }
    });
}

// « écran » : éclaircit sans dépasser le blanc
// (HDR : la lumière au-dessus du blanc s'ajoute)
template <class P>
inline P ecran(double a, double b)
{
    if constexpr (FIN<P>)
        return float(a + std::clamp(b, 0.0, 255.0) * std::max(0.0, 1 - a / 255) + std::max(0.0, b - 255));
    else
        return u8(255 - (255 - a) * (255 - std::clamp(b, 0.0, 255.0)) / 255);
}

// parties claires seulement (au-dessus du seuil, 0 à 1), assombries progressivement
template <class P>
Image<P> partiesClaires(const P *px, int l, int h, double seuil)
{
    Image<P> b(size_t(l) * h * 4);
    const double s = seuil * 255;
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        const P *p = px + i * 4;
        const double f = s >= 254.9 ? 0 : std::clamp((lum(p) - s) / (255 - s), 0.0, 1.0);
        for (int k = 0; k < 3; ++k)
            b[i * 4 + k] = P(p[k] * f);
        b[i * 4 + 3] = 255;
    }
    });
    return b;
}

// ---------------------------------------------------------------- lumière

template <class P>
void lueur(P *px, int l, int h, const double *v)
{
    Image<P> b = partiesClaires(px, l, h, v[0] / 100);
    image::flou(b.data(), l, h, std::max(1.0, v[1] / 100 * h / 8));
    const double k = v[2] / 100;
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l * 4; i < size_t(yb) * l * 4; i += 4)
        for (int c = 0; c < 3; ++c)
            px[i + c] = ecran<P>(px[i + c], b[i + c] * k * 2.4);
    });
}

template <class P>
void diffusion(P *px, int l, int h, const double *v)
{
    Image<P> b(px, px + size_t(l) * h * 4);
    image::flou(b.data(), l, h, std::max(1.0, v[1] / 100 * h / 12));
    const double f = v[0] / 100;
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l * 4; i < size_t(yb) * l * 4; i += 4)
        for (int c = 0; c < 3; ++c)
            px[i + c] = borne<P>(px[i + c] * (1 - f) + ecran<P>(px[i + c], b[i + c]) * f);
    });
}

template <class P>
void fuite(P *px, int l, int h, const double *v, double t)
{
    double c1[3], c2[3];
    couleurTeinte(v[0], c1);
    couleurTeinte(v[0] + 35, c2);
    const double force = v[1] / 100, vit = v[2] / 100, taille = 0.15 + v[3] / 100 * 0.7;
    // deux taches de lumière qui glissent lentement le long des bords
    const double a = t * vit * 0.6;
    const double x1 = 0.05 + 0.3 * (0.5 + 0.5 * std::sin(a)), y1 = 0.1 + 0.5 * (0.5 + 0.5 * std::sin(a * 0.7 + 1));
    const double x2 = 0.95 - 0.25 * (0.5 + 0.5 * std::sin(a * 0.8 + 2)), y2 = 0.9 - 0.4 * (0.5 + 0.5 * std::sin(a * 0.5 + 3));
    const double r = taille * std::max(l, h), r2 = r * 0.8;
    parallele(h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                const double d1 = std::hypot(x - x1 * l, y - y1 * h) / r, d2 = std::hypot(x - x2 * l, y - y2 * h) / r2;
                const double e1 = std::exp(-d1 * d1 * 3.5) * force, e2 = std::exp(-d2 * d2 * 3.5) * force * 0.7;
                P *p = px + (size_t(y) * l + x) * 4;
                for (int k = 0; k < 3; ++k)
                    p[k] = ecran<P>(p[k], 255 * (c1[k] * e1 + c2[k] * e2) * 1.2);
            }
    });
}

template <class P>
void rayons(P *px, int l, int h, const double *v)
{
    // calculé en demi-taille (plus rapide), puis ajouté
    const int dl = std::max(1, l / 2), dh = std::max(1, h / 2);
    Image<P> b = partiesClaires(px, l, h, v[4] / 100);
    Image<P> petit(size_t(dl) * dh * 4);
    parallele(dh, [&](int ya, int yb) {
    for (int y = ya; y < yb; ++y)
        for (int x = 0; x < dl; ++x)
            std::memcpy(&petit[(size_t(y) * dl + x) * 4], &b[(size_t(std::min(h - 1, y * 2)) * l + std::min(l - 1, x * 2)) * 4], 4 * sizeof(P));
    });
    const double cx = v[0] / 100 * dl, cy = v[1] / 100 * dh, longueur = v[2] / 100 * 0.9, k = v[3] / 100;
    constexpr int N = 32;
    Image<P> r(size_t(dl) * dh * 4);
    parallele(dh, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < dl; ++x) {
                double s[3] = {0, 0, 0};
                for (int i = 0; i < N; ++i) {
                    const double f = 1 - longueur * i / N;
                    const int sx = std::clamp(int(cx + (x - cx) * f), 0, dl - 1), sy = std::clamp(int(cy + (y - cy) * f), 0, dh - 1);
                    const P *q = &petit[(size_t(sy) * dl + sx) * 4];
                    const double poids = 1 - double(i) / N;
                    for (int c = 0; c < 3; ++c)
                        s[c] += q[c] * poids;
                }
                for (int c = 0; c < 3; ++c)
                    r[(size_t(y) * dl + x) * 4 + c] = borne<P>(s[c] / N * 4.5);
            }
    });
    image::flou(r.data(), dl, dh, 1.5);
    parallele(h, [&](int ya, int yb) {
        double c[4];
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                echantillon(r.data(), dl, dh, x / 2.0, y / 2.0, c);
                P *p = px + (size_t(y) * l + x) * 4;
                for (int q = 0; q < 3; ++q)
                    p[q] = ecran<P>(p[q], c[q] * k);
            }
    });
}

template <class P>
void halo(P *px, int l, int h, const double *v)
{
    const double lx = v[0] / 100 * l, ly = v[1] / 100 * h, k = v[2] / 100;
    double teinte[3];
    couleurTeinte(v[3], teinte);
    const double cx = l / 2.0, cy = h / 2.0, u = h / 100.0;
    struct Reflet {
        double t, rayon, force;
        double c[3];
        bool anneau;
    };
    // reflets sur la ligne qui passe par la lumière et le centre de l'image
    std::vector<Reflet> reflets = {
        {0.35, 4, 0.35, {0.6, 0.8, 1}, false}, {0.6, 9, 0.25, {teinte[0], teinte[1], teinte[2]}, false},
        {1.15, 3, 0.4, {1, 0.7, 0.4}, false},  {1.45, 14, 0.18, {0.5, 1, 0.6}, false},
        {1.8, 22, 0.22, {teinte[0], teinte[1], teinte[2]}, true}, {2.1, 6, 0.3, {0.7, 0.6, 1}, false}};
    parallele(h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                double a[3] = {0, 0, 0};
                const double d = std::hypot(x - lx, y - ly) / u;
                const double coeur = std::exp(-d * d / 18) + 0.35 * std::exp(-d / 12);
                const double trait = std::exp(-std::pow((y - ly) / u, 2) * 1.5) * std::exp(-std::abs(x - lx) / (u * 45));
                for (int c = 0; c < 3; ++c)
                    a[c] += coeur * (0.75 + 0.25 * teinte[c]) + trait * (0.5 + 0.5 * teinte[c]) * 0.7;
                for (const Reflet &r : reflets) {
                    const double rx = lx + (cx - lx) * r.t, ry = ly + (cy - ly) * r.t;
                    const double dr = std::hypot(x - rx, y - ry) / (r.rayon * u);
                    const double f = r.anneau ? std::exp(-std::pow((dr - 1) * 8, 2)) : lisse(1.0, 0.8, dr) * (0.6 + 0.4 * dr);
                    for (int c = 0; c < 3; ++c)
                        a[c] += f * r.force * r.c[c];
                }
                P *p = px + (size_t(y) * l + x) * 4;
                for (int c = 0; c < 3; ++c)
                    p[c] = ecran<P>(p[c], a[c] * 255 * k);
            }
    });
}

// ---------------------------------------------------------------- flou

// place d'un échantillon : (x × xx + y × xy + x0, x × yx + y × yy + y0)
struct Pas {
    float xx, xy, x0, yx, yy, y0;
};

// moyenne de plusieurs échantillons le long d'un chemin, pour chaque pixel (calcul en entiers, 4 places à la fois)
void flouChemin(uint8_t *px, int l, int h, std::vector<Pas> pas)
{
    if (l < 2 || h < 2)
        return;
    const Image<uint8_t> src(px, px + size_t(l) * h * 4);
    const int N = int(pas.size());
    while (pas.size() % 4)
        pas.push_back(pas.back());
    parallele(h, [&, N](int ya, int yb) {
        const __m128i z = _mm_setzero_si128(), m127 = _mm_set1_epi32(127);
        const __m128 zero = _mm_setzero_ps(), maxX = _mm_set1_ps(l - 1.01f), maxY = _mm_set1_ps(h - 1.01f), k128 = _mm_set1_ps(128);
        const int groupes = int(pas.size()) / 4;
        std::vector<__m128> ax(groupes), bx(groupes), ay(groupes), by(groupes);
        for (int g = 0; g < groupes; ++g) {
            const Pas *p = &pas[size_t(g) * 4];
            ax[g] = _mm_setr_ps(p[0].xx, p[1].xx, p[2].xx, p[3].xx);
            ay[g] = _mm_setr_ps(p[0].yx, p[1].yx, p[2].yx, p[3].yx);
        }
        const float inverse = 1.0f / (16384.0f * N);
        const __m128 inv = _mm_set1_ps(inverse), demi = _mm_set1_ps(0.5f);
        for (int y = ya; y < yb; ++y) {
            for (int g = 0; g < groupes; ++g) {
                const Pas *p = &pas[size_t(g) * 4];
                bx[g] = _mm_setr_ps(y * p[0].xy + p[0].x0, y * p[1].xy + p[1].x0, y * p[2].xy + p[2].x0, y * p[3].xy + p[3].x0);
                by[g] = _mm_setr_ps(y * p[0].yy + p[0].y0, y * p[1].yy + p[1].y0, y * p[2].yy + p[2].y0, y * p[3].yy + p[3].y0);
            }
            uint8_t *d = px + size_t(y) * l * 4;
            for (int x = 0; x < l; ++x, d += 4) {
                const __m128 xs = _mm_set1_ps(float(x));
                __m128i somme = z;
                for (int g = 0; g < groupes; ++g) {
                    const __m128 X = _mm_min_ps(_mm_max_ps(_mm_add_ps(_mm_mul_ps(xs, ax[g]), bx[g]), zero), maxX);
                    const __m128 Y = _mm_min_ps(_mm_max_ps(_mm_add_ps(_mm_mul_ps(xs, ay[g]), by[g]), zero), maxY);
                    const __m128i Xi = _mm_cvttps_epi32(_mm_mul_ps(X, k128)), Yi = _mm_cvttps_epi32(_mm_mul_ps(Y, k128));
                    alignas(16) int xe[4], ye[4], fx[4], fy[4];
                    _mm_store_si128(reinterpret_cast<__m128i *>(xe), _mm_srli_epi32(Xi, 7));
                    _mm_store_si128(reinterpret_cast<__m128i *>(ye), _mm_srli_epi32(Yi, 7));
                    _mm_store_si128(reinterpret_cast<__m128i *>(fx), _mm_and_si128(Xi, m127));
                    _mm_store_si128(reinterpret_cast<__m128i *>(fy), _mm_and_si128(Yi, m127));
                    for (int i = 0, n = std::min(4, N - g * 4); i < n; ++i) {
                        const uint8_t *a = src.data() + (size_t(ye[i]) * l + size_t(xe[i])) * 4, *b = a + size_t(l) * 4;
                        const __m128i p0 = _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(a)), z);
                        const __m128i p1 = _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(b)), z);
                        const __m128i v = _mm_add_epi16(_mm_mullo_epi16(p0, _mm_set1_epi16(short(128 - fy[i]))),
                                                        _mm_mullo_epi16(p1, _mm_set1_epi16(short(fy[i]))));
                        somme = _mm_add_epi32(somme, _mm_madd_epi16(_mm_unpacklo_epi16(v, _mm_srli_si128(v, 8)),
                                                                    _mm_set1_epi32((128 - fx[i]) | (fx[i] << 16))));
                    }
                }
                const __m128i m = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_cvtepi32_ps(somme), inv), demi));
                const int32_t r = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(m, m), m));
                std::memcpy(d, &r, 4);
            }
        }
    });
}


// la même chose pour une image « float » (HDR)
void flouChemin(float *px, int l, int h, const std::vector<Pas> &pas)
{
    if (l < 2 || h < 2)
        return;
    const Image<float> src(px, px + size_t(l) * h * 4);
    const __m128 inv = _mm_set1_ps(1.0f / float(pas.size()));
    parallele(h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                __m128 somme = _mm_setzero_ps();
                for (const Pas &p : pas) {
                    const float X = std::clamp(x * p.xx + y * p.xy + p.x0, 0.0f, l - 1.01f), Y = std::clamp(x * p.yx + y * p.yy + p.y0, 0.0f, h - 1.01f);
                    const int xe = int(X), ye = int(Y);
                    const __m128 fx = _mm_set1_ps(X - xe), fy = _mm_set1_ps(Y - ye);
                    const float *a = src.data() + (size_t(ye) * l + xe) * 4, *b = a + size_t(l) * 4;
                    auto entre = [](__m128 u, __m128 v, __m128 f) { return _mm_add_ps(u, _mm_mul_ps(_mm_sub_ps(v, u), f)); };
                    somme = _mm_add_ps(somme, entre(entre(_mm_loadu_ps(a), _mm_loadu_ps(a + 4), fx), entre(_mm_loadu_ps(b), _mm_loadu_ps(b + 4), fx), fy));
                }
                _mm_storeu_ps(px + (size_t(y) * l + x) * 4, _mm_mul_ps(somme, inv));
            }
    });
}

template <class P>
void flouDirection(P *px, int l, int h, const double *v)
{
    const double a = v[0] * PI / 180, longueur = v[1] / 100 * h / 6;
    if (longueur < 1)
        return;
    const int N = std::clamp(int(longueur), 4, 40);
    const double dx = std::cos(a) * longueur, dy = std::sin(a) * longueur;
    std::vector<Pas> pas;
    for (int i = 0; i < N; ++i) {
        const double f = double(i) / (N - 1) - 0.5;
        pas.push_back({1, 0, float(dx * f), 0, 1, float(dy * f)});
    }
    flouChemin(px, l, h, std::move(pas));
}

template <class P>
void flouRadial(P *px, int l, int h, const double *v)
{
    const double cx = v[0] / 100 * l, cy = v[1] / 100 * h, force = v[2] / 100 * 0.3;
    if (force <= 0.001)
        return;
    const int N = 28;
    std::vector<Pas> pas;
    for (int i = 0; i < N; ++i) {
        const double f = 1 - force * i / (N - 1);
        pas.push_back({float(f), 0, float(cx * (1 - f)), 0, float(f), float(cy * (1 - f))});
    }
    flouChemin(px, l, h, std::move(pas));
}

template <class P>
void flouTournant(P *px, int l, int h, const double *v)
{
    const double cx = v[0] / 100 * l, cy = v[1] / 100 * h, angle = v[2] / 100 * 25 * PI / 180;
    if (angle <= 0.0005)
        return;
    const int N = 28;
    std::vector<Pas> pas;
    for (int i = 0; i < N; ++i) {
        const double a = angle * (double(i) / (N - 1) - 0.5), c = std::cos(a), s = std::sin(a);
        pas.push_back({float(c), float(-s), float(cx - cx * c + cy * s), float(s), float(c), float(cy - cx * s - cy * c)});
    }
    flouChemin(px, l, h, std::move(pas));
}

template <class P>
void tiltShift(P *px, int l, int h, const double *v)
{
    Image<P> b(px, px + size_t(l) * h * 4);
    image::flou(b.data(), l, h, std::max(1.0, v[2] / 100 * h / 40));
    const double centre = v[0] / 100 * h, demi = v[1] / 100 * h / 2, fondu = h * 0.12, sat = 1 + v[3] / 100;
    parallele(h, [&](int ya, int yb) {
    for (int y = ya; y < yb; ++y) {
        const double f = lisse(demi, demi + fondu, std::abs(y - centre));
        for (int x = 0; x < l; ++x) {
            P *p = px + (size_t(y) * l + x) * 4;
            const P *q = &b[(size_t(y) * l + x) * 4];
            double c[3];
            for (int k = 0; k < 3; ++k)
                c[k] = p[k] * (1 - f) + q[k] * f;
            const double g = 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
            for (int k = 0; k < 3; ++k)
                p[k] = borne<P>(g + (c[k] - g) * sat);
        }
    }
    });
}

// ---------------------------------------------------------------- déformation

template <class P>
void vague(P *px, int l, int h, const double *v, double t)
{
    const double amp = v[0] / 100 * h / 20, lg = std::max(4.0, v[1] / 100 * h / 2), vit = v[2] / 100 * 6;
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        sx = x + amp * std::sin(y / lg * 2 * PI + t * vit);
        sy = y + amp * 0.5 * std::sin(x / lg * 2 * PI + t * vit * 0.8);
        return true;
    });
}

template <class P>
void ondulation(P *px, int l, int h, const double *v, double t)
{
    const double cx = v[0] / 100 * l, cy = v[1] / 100 * h, amp = v[2] / 100 * h / 40, lg = std::max(4.0, v[3] / 100 * h / 4),
                 vit = v[4] / 100 * 8;
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        const double dx = x - cx, dy = y - cy, d = std::hypot(dx, dy);
        const double dep = amp * std::sin(d / lg * 2 * PI - t * vit) * std::exp(-d / (h * 0.8));
        sx = d > 0 ? x + dx / d * dep : x;
        sy = d > 0 ? y + dy / d * dep : y;
        return true;
    });
}

template <class P>
void tourbillon(P *px, int l, int h, const double *v)
{
    const double cx = v[0] / 100 * l, cy = v[1] / 100 * h, angle = v[2] * PI / 180, rayon = std::max(1.0, v[3] / 100 * h * 0.8);
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        const double dx = x - cx, dy = y - cy, d = std::hypot(dx, dy);
        const double f = d < rayon ? std::pow(1 - d / rayon, 2) : 0;
        const double a = angle * f, c = std::cos(a), s = std::sin(a);
        sx = cx + dx * c - dy * s;
        sy = cy + dx * s + dy * c;
        return true;
    });
}

template <class P>
void fisheye(P *px, int l, int h, const double *v)
{
    const double k = v[0] / 100 * 0.6, cx = l / 2.0, cy = h / 2.0, r = std::hypot(cx, cy);
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        const double dx = (x - cx) / r, dy = (y - cy) / r, d2 = dx * dx + dy * dy;
        // bombé (k > 0) : le centre grossit ; creusé (k < 0)
        const double f = k >= 0 ? (1 - k * 0.5) + k * 0.5 * d2 : 1 - k * 0.6 * (1 - d2) * 0.5 + k * 0.3;
        const double g = k >= 0 ? f : (1 + k * 0.25) / (1 + k * 0.25 * (1 - d2) * 1.5);
        sx = cx + dx * r * g;
        sy = cy + dy * r * g;
        return sx >= -0.5 && sy >= -0.5 && sx <= l - 0.5 && sy <= h - 0.5;
    });
}

template <class P>
void miroir(P *px, int l, int h, const double *v)
{
    const int mode = int(v[0]);
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        sx = x;
        sy = y;
        if ((mode == 0 || mode == 3) && x >= l / 2.0)
            sx = l - 1 - x; // la moitié gauche reflétée à droite
        if (mode == 1 && x < l / 2.0)
            sx = l - 1 - x;
        if ((mode == 2 || mode == 3) && y >= h / 2.0)
            sy = h - 1 - y;
        return true;
    });
}

template <class P>
void kaleidoscope(P *px, int l, int h, const double *v)
{
    const int n = std::max(2, int(v[0]));
    const double rot = v[1] * PI / 180, part = 2 * PI / n, cx = l / 2.0, cy = h / 2.0;
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        const double dx = x - cx, dy = y - cy, d = std::hypot(dx, dy);
        double a = std::atan2(dy, dx) - rot;
        a = std::fmod(std::fmod(a, part) + part, part);
        if (a > part / 2)
            a = part - a;
        a += rot;
        sx = cx + d * std::cos(a);
        sy = cy + d * std::sin(a);
        return true;
    });
}

// bruit doux (somme de sinus) : -1 à 1
double bruitDoux(double t, double graine)
{
    return (std::sin(t * 1.7 + graine) + 0.6 * std::sin(t * 3.1 + graine * 2.3) + 0.3 * std::sin(t * 6.3 + graine * 4.1)) / 1.9;
}

template <class P>
void tremblement(P *px, int l, int h, const double *v, double t)
{
    const double force = v[0] / 100, vit = 0.5 + v[1] / 100 * 6;
    const double dx = bruitDoux(t * vit, 1) * force * h * 0.03, dy = bruitDoux(t * vit, 7) * force * h * 0.03;
    const double a = bruitDoux(t * vit, 13) * force * 1.5 * PI / 180, zoom = 1 + force * 0.08;
    const double cx = l / 2.0, cy = h / 2.0, c = std::cos(a), s = std::sin(a);
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        const double ux = (x - cx) / zoom, uy = (y - cy) / zoom;
        sx = cx + ux * c - uy * s + dx;
        sy = cy + ux * s + uy * c + dy;
        return true;
    });
}

template <class P>
void chaleur(P *px, int l, int h, const double *v, double t)
{
    const double amp = v[0] / 100 * h / 120, taille = std::max(2.0, v[2] / 100 * h / 8), vit = v[1] / 100 * 5;
    deformer(px, l, h, [&](double x, double y, double &sx, double &sy) {
        const double a = x / taille, b = y / taille;
        sx = x + amp * (std::sin(b * 2.1 + t * vit) + 0.5 * std::sin(a * 3.7 + b * 1.3 - t * vit * 1.3));
        sy = y + amp * (std::sin(a * 1.9 - t * vit * 1.1) + 0.5 * std::sin(b * 4.3 + a * 0.7 + t * vit));
        return true;
    });
}

// ---------------------------------------------------------------- style

template <class P>
void pixeliser(P *px, int l, int h, const double *v)
{
    const int c = std::max(2, int(v[0] / 100 * h / 8));
    for (int by = 0; by < h; by += c)
        for (int bx = 0; bx < l; bx += c) {
            const int ex = std::min(l, bx + c), ey = std::min(h, by + c);
            std::conditional_t<FIN<P>, double, long> s[4] = {0, 0, 0, 0};
            for (int y = by; y < ey; ++y)
                for (int x = bx; x < ex; ++x)
                    for (int k = 0; k < 4; ++k)
                        s[k] += px[(size_t(y) * l + x) * 4 + k];
            const long n = long(ex - bx) * (ey - by);
            for (int y = by; y < ey; ++y)
                for (int x = bx; x < ex; ++x)
                    for (int k = 0; k < 4; ++k)
                        px[(size_t(y) * l + x) * 4 + k] = P(s[k] / n);
        }
}

template <class P>
void demiTeinte(P *px, int l, int h, const double *v)
{
    const double c = std::max(3.0, v[0] / 100 * h / 20);
    const bool couleur = v[1] > 0.5;
    Image<P> moy(px, px + size_t(l) * h * 4);
    image::flou(moy.data(), l, h, c / 2);
    const double a = PI / 4, ca = std::cos(a), sa = std::sin(a);
    parallele(h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                // grille tournée de 45°
                const double u = (x * ca + y * sa) / c, w = (-x * sa + y * ca) / c;
                const double cu = std::floor(u) + 0.5, cw = std::floor(w) + 0.5;
                const double centreX = (cu * ca - cw * sa) * c, centreY = (cu * sa + cw * ca) * c;
                double m[4];
                echantillon(moy.data(), l, h, centreX, centreY, m);
                const double sombre = std::clamp(1 - (0.299 * m[0] + 0.587 * m[1] + 0.114 * m[2]) / 255, 0.0, 1.0);
                const double r = std::sqrt(sombre) * 0.75, d = std::hypot(u - cu, w - cw);
                const double encre = lisse(r + 0.06, r - 0.06, d);
                P *p = px + (size_t(y) * l + x) * 4;
                for (int k = 0; k < 3; ++k) {
                    const double e = couleur ? m[k] * 0.85 : 20;
                    p[k] = borne<P>(250 * (1 - encre) + e * encre);
                }
            }
    });
}

// contours (Sobel sur la luminance), 0 à ~1
template <class P>
std::vector<float> contours(const P *px, int l, int h)
{
    std::vector<float> g(size_t(l) * h), e(size_t(l) * h, 0);
    parallele(h, [&](int ya, int yb) {
        for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i)
            g[i] = float(lum(px + i * 4) / 255);
    });
    parallele(h, [&](int ya, int yb) {
        for (int y = std::max(1, ya); y < std::min(h - 1, yb); ++y)
            for (int x = 1; x < l - 1; ++x) {
                auto G = [&](int dx, int dy) { return g[size_t(y + dy) * l + x + dx]; };
                const float gx = -G(-1, -1) - 2 * G(-1, 0) - G(-1, 1) + G(1, -1) + 2 * G(1, 0) + G(1, 1);
                const float gy = -G(-1, -1) - 2 * G(0, -1) - G(1, -1) + G(-1, 1) + 2 * G(0, 1) + G(1, 1);
                e[size_t(y) * l + x] = std::sqrt(gx * gx + gy * gy);
            }
    });
    return e;
}

template <class P>
void bd(P *px, int l, int h, const double *v)
{
    const int niveaux = std::max(2, int(v[0]));
    const double trait = v[1] / 100;
    Image<P> lisse_(px, px + size_t(l) * h * 4);
    image::flou(lisse_.data(), l, h, std::max(1.0, h / 400.0));
    Image<P> ref = lisse_;
    image::flou(ref.data(), l, h, std::max(1.0, h / 500.0));
    std::vector<float> e = contours(ref.data(), l, h);
    const double seuil = 0.45 - trait * 0.33;
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        P *p = px + i * 4;
        const P *q = &lisse_[i * 4];
        // aplats : couleurs réduites à quelques niveaux, saturées
        const double g = std::max(1.0, lum(q));
        const double gq = (std::floor(g / 256 * niveaux) + 0.5) / niveaux * 255; // luminosité en paliers
        for (int k = 0; k < 3; ++k) {
            const double c = g + (q[k] - g) * 1.25;
            p[k] = borne<P>(c * gq / g);
        }
        const double noir = trait > 0 ? lisse(seuil, seuil + 0.15, e[i]) : 0;
        for (int k = 0; k < 3; ++k)
            p[k] = borne<P>(p[k] * (1 - noir) + 15 * noir);
    }
    });
}

template <class P>
void crayon(P *px, int l, int h, const double *v)
{
    const double force = v[0] / 100;
    const bool couleur = v[1] > 0.5;
    Image<P> inv(size_t(l) * h * 4);
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        const P g = std::clamp<P>(borne<P>(lum(px + i * 4)), 0, 255);
        inv[i * 4] = inv[i * 4 + 1] = inv[i * 4 + 2] = P(255 - g);
        inv[i * 4 + 3] = 255;
    }
    });
    image::flou(inv.data(), l, h, std::max(1.5, h / 180.0));
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        P *p = px + i * 4;
        const double g = lum(p), b = inv[i * 4];
        double s = b >= 255 ? 255 : std::min(255.0, g * 255 / (255 - b)); // « densité couleur - » (dessin)
        s = 255 - (255 - s) * 1.3;
        for (int k = 0; k < 3; ++k) {
            const double cible = couleur ? std::clamp(s / 255 * (p[k] * 0.6 + 255 * 0.4), 0.0, 255.0) : s;
            p[k] = borne<P>(p[k] * (1 - force) + cible * force);
        }
    }
    });
}

template <class P>
void posteriser(P *px, int l, int h, const double *v)
{
    const int n = std::max(2, int(v[0]));
    auto palier = [n](double v) { return std::round(v / 255.0 * (n - 1)) / (n - 1) * 255; };
    uint8_t table[256];
    for (int i = 0; i < 256; ++i)
        table[i] = u8(palier(i));
    parallele(h, [&](int ya, int yb) {
        for (size_t i = size_t(ya) * l * 4; i < size_t(yb) * l * 4; i += 4)
            for (int k = 0; k < 3; ++k)
                if constexpr (FIN<P>)
                    px[i + k] = float(palier(px[i + k]));
                else
                    px[i + k] = table[px[i + k]];
    });
}

template <class P>
void relief(P *px, int l, int h, const double *v)
{
    const double force = v[0] / 100, a = v[1] * PI / 180;
    const double d = std::max(1.0, h / 540.0);
    const double dx = std::cos(a) * d, dy = std::sin(a) * d;
    const Image<P> src(px, px + size_t(l) * h * 4);
    parallele(h, [&](int ya, int yb) {
        double c1[4], c2[4];
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                echantillon(src.data(), l, h, x - dx, y - dy, c1);
                echantillon(src.data(), l, h, x + dx, y + dy, c2);
                const double e = 128 + (0.299 * (c1[0] - c2[0]) + 0.587 * (c1[1] - c2[1]) + 0.114 * (c1[2] - c2[2])) * 2.5;
                P *p = px + (size_t(y) * l + x) * 4;
                for (int k = 0; k < 3; ++k)
                    p[k] = borne<P>(p[k] * (1 - force) + e * force);
            }
    });
}

template <class P>
void contoursNeon(P *px, int l, int h, const double *v)
{
    const double k = v[0] / 100, garder = v[2] / 100;
    double c[3];
    couleurTeinte(v[1], c);
    Image<P> ref(px, px + size_t(l) * h * 4);
    image::flou(ref.data(), l, h, std::max(1.0, h / 600.0));
    std::vector<float> e = contours(ref.data(), l, h);
    Image<P> trait(size_t(l) * h * 4);
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        const double f = lisse(0.08, 0.5, e[i]);
        for (int q = 0; q < 3; ++q)
            trait[i * 4 + q] = borne<P>(255 * f * (0.35 + 0.65 * c[q]));
        trait[i * 4 + 3] = 255;
    }
    });
    Image<P> lueur_ = trait;
    image::flou(lueur_.data(), l, h, std::max(2.0, h / 120.0));
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        P *p = px + i * 4;
        for (int q = 0; q < 3; ++q) {
            const double fond = p[q] * garder;
            p[q] = ecran<P>(ecran<P>(fond, trait[i * 4 + q] * k), lueur_[i * 4 + q] * k * 2.2);
        }
    }
    });
}

// peinture à l'huile (filtre de Kuwahara) : pour chaque pixel, la moyenne du quart le plus uni autour de lui
template <class P>
void peinture(P *px, int l, int h, const double *v)
{
    const int r = std::clamp(int(v[0] * h / 1080.0 + 0.5), 1, 30);
    const size_t L = size_t(l) + 1;
    using S32 = std::conditional_t<FIN<P>, double, uint32_t>;
    using S64 = std::conditional_t<FIN<P>, double, uint64_t>;
    std::vector<S32> S[3];
    for (auto &s : S)
        s.assign(L * (h + 1), 0);
    std::vector<S64> S2(L * (h + 1), 0);
    std::vector<S32> SL(L * (h + 1), 0);
    for (int y = 0; y < h; ++y) {
        S32 ligne[3] = {0, 0, 0}, ll = 0;
        S64 l2 = 0;
        for (int x = 0; x < l; ++x) {
            const P *p = px + (size_t(y) * l + x) * 4;
            for (int k = 0; k < 3; ++k) {
                ligne[k] += p[k];
                S[k][(y + 1) * L + x + 1] = S[k][y * L + x + 1] + ligne[k];
            }
            const S32 g = S32(lum(p));
            ll += g;
            l2 += S64(g) * g;
            SL[(y + 1) * L + x + 1] = SL[y * L + x + 1] + ll;
            S2[(y + 1) * L + x + 1] = S2[y * L + x + 1] + l2;
        }
    }
    parallele(h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                double meilleur = 1e300;
                double choix[3] = {0, 0, 0};
                for (int q = 0; q < 4; ++q) {
                    const int x0 = std::max(0, (q & 1) ? x : x - r), x1 = std::min(l - 1, (q & 1) ? x + r : x);
                    const int y0 = std::max(0, (q & 2) ? y : y - r), y1 = std::min(h - 1, (q & 2) ? y + r : y);
                    const double n = double(x1 - x0 + 1) * (y1 - y0 + 1);
                    auto somme = [&](auto &t) {
                        return double(t[(y1 + 1) * L + x1 + 1]) - double(t[y0 * L + x1 + 1]) - double(t[(y1 + 1) * L + x0])
                               + double(t[y0 * L + x0]);
                    };
                    const double m = somme(SL) / n, var = somme(S2) / n - m * m;
                    if (var < meilleur) {
                        meilleur = var;
                        for (int k = 0; k < 3; ++k)
                            choix[k] = somme(S[k]) / n;
                    }
                }
                P *p = px + (size_t(y) * l + x) * 4;
                for (int k = 0; k < 3; ++k)
                    p[k] = borne<P>(choix[k]);
            }
    });
}

// ---------------------------------------------------------------- rétro

template <class P>
void decalageRvb(P *px, int l, int h, const double *v)
{
    const double d = v[0] / 100 * h / 40, a = v[1] * PI / 180;
    const double dx = std::cos(a) * d, dy = std::sin(a) * d;
    const Image<P> src(px, px + size_t(l) * h * 4);
    parallele(h, [&](int ya, int yb) {
        double c[4];
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                P *p = px + (size_t(y) * l + x) * 4;
                echantillon(src.data(), l, h, x - dx, y - dy, c);
                p[0] = borne<P>(c[0]);
                echantillon(src.data(), l, h, x + dx, y + dy, c);
                p[2] = borne<P>(c[2]);
            }
    });
}

template <class P>
void vhs(P *px, int l, int h, const double *v, double t, uint32_t graine)
{
    const double f = v[0] / 100;
    const double u = h / 480.0;
    uint32_t g = graine * 2654435761u + 17;
    // bande de « tracking » qui descend lentement
    const double bande = std::fmod(t * 0.13, 1.4) - 0.2, hb = 0.06;
    const Image<P> src(px, px + size_t(l) * h * 4);
    std::vector<double> decalLigne(h);
    for (int y = 0; y < h; ++y) {
        const double yy = double(y) / h;
        const double dans = std::exp(-std::pow((yy - bande) / hb, 2));
        decalLigne[y] = (hasard01(g) - 0.5) * u * 2 * f + dans * (hasard01(g) * 18 - 4) * u * f
                        + (yy > 0.96 ? (hasard01(g) * 25) * u * f : 0); // bas de l'image qui se tord
    }
    parallele(h, [&](int ya, int yb) {
        uint32_t gg = graine * 2246822519u + uint32_t(ya) * 3266489917u + 1;
        double c[4], cr[4], cb[4];
        for (int y = ya; y < yb; ++y) {
            const double dl = decalLigne[y], yy = double(y) / h;
            const double dans = std::exp(-std::pow((yy - bande) / hb, 2));
            const double ligne = (y / std::max(1, int(u * 2))) % 2 ? 1 - 0.12 * f : 1;
            for (int x = 0; x < l; ++x) {
                echantillon(src.data(), l, h, x - dl, y, c);
                // couleurs qui bavent vers la droite et se décalent
                echantillon(src.data(), l, h, x - dl - 4 * u * f, y, cr);
                echantillon(src.data(), l, h, x - dl + 3 * u * f, y, cb);
                double r = c[0] * (1 - f * 0.6) + cr[0] * f * 0.6, gr = c[1], b = c[2] * (1 - f * 0.6) + cb[2] * f * 0.6;
                const double y_ = 0.299 * r + 0.587 * gr + 0.114 * b;
                const double sat = 1 - 0.25 * f;
                r = y_ + (r - y_) * sat;
                gr = y_ + (gr - y_) * sat;
                b = y_ + (b - y_) * sat;
                const double bruit = (hasard01(gg) - 0.5) * 40 * f + dans * (hasard01(gg) > 0.85 ? 120 * f : 0);
                P *p = px + (size_t(y) * l + x) * 4;
                p[0] = borne<P>((r + bruit) * ligne + 8 * f);
                p[1] = borne<P>((gr + bruit) * ligne);
                p[2] = borne<P>((b + bruit) * ligne + 12 * f);
            }
        }
    });
}

template <class P>
void vieuxFilm(P *px, int l, int h, const double *v, double t, uint32_t graine)
{
    const double f = v[0] / 100, sepia = v[1] / 100;
    uint32_t g = graine * 2654435761u + 5;
    const double scintille = 1 + (hasard01(g) - 0.5) * 0.16 * f;
    const double saut = (hasard01(g) < 0.08 ? (hasard01(g) - 0.5) * h * 0.02 : 0) * f;
    // rayures : changent lentement (toutes les quelques images)
    uint32_t gr = uint32_t(t * 3) * 747796405u + 11;
    const int nRayures = int(hasard01(gr) * 3 * f + 0.5);
    double rayX[3], rayC[3];
    for (int i = 0; i < 3; ++i) {
        rayX[i] = hasard01(gr) * l;
        rayC[i] = hasard01(gr) < 0.5 ? -60 : 60;
    }
    const Image<P> src(px, px + size_t(l) * h * 4);
    const double cx = l / 2.0, cy = h / 2.0, rmax = std::hypot(cx, cy);
    parallele(h, [&](int ya, int yb) {
        double c[4];
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                echantillon(src.data(), l, h, x, y + saut, c);
                const double gy = 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
                double r = c[0] + ((FIN<P> ? gy * 1.07 + 18 : std::min(255.0, gy * 1.07 + 18)) - c[0]) * sepia;
                double gg = c[1] + (gy * 0.95 + 6 - c[1]) * sepia;
                double b = c[2] + (gy * 0.72 - c[2]) * sepia;
                const double vg = 1 - f * 0.55 * std::pow(std::hypot(x - cx, y - cy) / rmax, 2.2);
                double k = scintille * vg;
                for (int i = 0; i < nRayures; ++i) {
                    const double d = std::abs(x - rayX[i]) / std::max(1.0, h / 900.0);
                    if (d < 1.5) {
                        r += rayC[i] * (1 - d / 1.5);
                        gg += rayC[i] * (1 - d / 1.5);
                        b += rayC[i] * (1 - d / 1.5);
                    }
                }
                P *p = px + (size_t(y) * l + x) * 4;
                p[0] = borne<P>(r * k);
                p[1] = borne<P>(gg * k);
                p[2] = borne<P>(b * k);
            }
    });
    // poussières : quelques taches sombres ou claires
    const int n = int(f * 14 * hasard01(g));
    for (int i = 0; i < n; ++i) {
        const double x0 = hasard01(g) * l, y0 = hasard01(g) * h, rr = (0.6 + hasard01(g) * 2.5) * h / 720;
        const double c = hasard01(g) < 0.7 ? 20 : 235;
        for (int y = std::max(0, int(y0 - rr - 1)); y < std::min(h, int(y0 + rr + 2)); ++y)
            for (int x = std::max(0, int(x0 - rr - 1)); x < std::min(l, int(x0 + rr + 2)); ++x) {
                const double a = lisse(rr, rr * 0.5, std::hypot(x - x0, y - y0));
                P *p = px + (size_t(y) * l + x) * 4;
                for (int k = 0; k < 3; ++k)
                    p[k] = borne<P>(p[k] * (1 - a) + c * a);
            }
    }
}

template <class P>
void crt(P *px, int l, int h, const double *v)
{
    const double lignes = v[0] / 100, courbe = v[1] / 100 * 0.18, masque = v[2] / 100;
    const double cx = l / 2.0, cy = h / 2.0;
    const Image<P> src(px, px + size_t(l) * h * 4);
    const double pas = std::max(2.0, h / 240.0);
    parallele(h, [&](int ya, int yb) {
        double c[4];
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                const double ux = (x - cx) / cx, uy = (y - cy) / cy;
                const double k = 1 + courbe * (ux * ux + uy * uy);
                const double sx = cx + ux * k * cx, sy = cy + uy * k * cy;
                P *p = px + (size_t(y) * l + x) * 4;
                if (sx < 0 || sy < 0 || sx > l - 1 || sy > h - 1) {
                    p[0] = p[1] = p[2] = 0;
                    p[3] = 255;
                    continue;
                }
                echantillon(src.data(), l, h, sx, sy, c);
                const double ligne = 1 - lignes * 0.45 * (0.5 + 0.5 * std::cos(sy / pas * 2 * PI));
                const int col = int(x / std::max(1.0, pas / 2)) % 3;
                const double bord = lisse(1.02, 0.85, std::max(std::abs(ux * k), std::abs(uy * k)));
                for (int q = 0; q < 3; ++q) {
                    const double m = q == col ? 1 + 0.25 * masque : 1 - 0.3 * masque;
                    p[q] = borne<P>(c[q] * 1.08 * ligne * m * (0.25 + 0.75 * bord));
                }
            }
    });
}

template <class P>
void duotone(P *px, int l, int h, const double *v)
{
    double a[3], b[3];
    couleurTeinte(v[0], a);
    couleurTeinte(v[1], b);
    const double force = v[2] / 100;
    for (int k = 0; k < 3; ++k) {
        a[k] = 30 + a[k] * 90;  // ombres : couleur sombre
        b[k] = 150 + b[k] * 105; // lumières : couleur claire
    }
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        P *p = px + i * 4;
        const double t = lisse(0.02, 0.98, lum(p) / 255);
        for (int k = 0; k < 3; ++k)
            p[k] = borne<P>(p[k] * (1 - force) + (a[k] * (1 - t) + b[k] * t) * force);
    }
    });
}

template <class P>
void noirBlancFilm(P *px, int l, int h, const double *v)
{
    const double contraste = 1 + v[0] / 100 * 0.8;
    // filtre de couleur devant l'objectif (comme en photo argentique)
    static const double poids[5][3] = {{0.299, 0.587, 0.114}, {0.7, 0.25, 0.05}, {0.45, 0.45, 0.1}, {0.15, 0.7, 0.15}, {0.1, 0.25, 0.65}};
    const double *w = poids[std::clamp(int(v[1]), 0, 4)];
    parallele(h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        P *p = px + i * 4;
        double g = lum(p, w[0], w[1], w[2]) / 255;
        const double au = FIN<P> ? std::max(1.0, g) : 1.0; // lumière au-dessus du blanc (HDR) : gardée
        g = 0.5 + (g / au - 0.5) * contraste;
        g = lisse(-0.05, 1.05, g); // courbe en S douce
        p[0] = p[1] = p[2] = borne<P>(g * au * 255);
    }
    });
}

// ---------------------------------------------------------------- catalogue

const std::vector<Definition> CATALOGUE = {
    // lumière
    {"lueur", "lumiere", {{"seuil", 0, 100, 45}, {"rayon", 0, 100, 35}, {"intensite", 0, 200, 120}}},
    {"diffusion", "lumiere", {{"force", 0, 100, 50}, {"rayon", 0, 100, 40}}},
    {"fuite", "lumiere", {{"teinte", 0, 360, 25}, {"force", 0, 100, 60}, {"vitesse", 0, 100, 30}, {"taille", 0, 100, 30}}},
    {"rayons", "lumiere", {{"x", 0, 100, 50}, {"y", 0, 100, 30}, {"longueur", 0, 100, 55}, {"intensite", 0, 200, 120}, {"seuil", 0, 100, 50}}},
    {"halo", "lumiere", {{"x", 0, 100, 25}, {"y", 0, 100, 25}, {"intensite", 0, 200, 100}, {"teinte", 0, 360, 35}}},
    // flou
    {"flou_direction", "flou", {{"angle", 0, 360, 0}, {"longueur", 0, 100, 30}}},
    {"flou_radial", "flou", {{"x", 0, 100, 50}, {"y", 0, 100, 50}, {"force", 0, 100, 40}}},
    {"flou_tournant", "flou", {{"x", 0, 100, 50}, {"y", 0, 100, 50}, {"force", 0, 100, 40}}},
    {"tilt_shift", "flou", {{"position", 0, 100, 55}, {"largeur", 0, 100, 25}, {"flou", 0, 100, 60}, {"saturation", 0, 100, 30}}},
    // déformation
    {"vague", "deformation", {{"amplitude", 0, 100, 30}, {"longueur", 0, 100, 40}, {"vitesse", 0, 100, 30}}},
    {"ondulation", "deformation", {{"x", 0, 100, 50}, {"y", 0, 100, 50}, {"amplitude", 0, 100, 40}, {"longueur", 0, 100, 30}, {"vitesse", 0, 100, 40}}},
    {"tourbillon", "deformation", {{"x", 0, 100, 50}, {"y", 0, 100, 50}, {"angle", -720, 720, 180}, {"rayon", 0, 100, 50}}},
    {"fisheye", "deformation", {{"force", -100, 100, 60}}},
    {"miroir", "deformation", {{"mode", 0, 3, 0, 4}}},
    {"kaleidoscope", "deformation", {{"segments", 2, 16, 6}, {"rotation", 0, 360, 0}}},
    {"tremblement", "deformation", {{"force", 0, 100, 30}, {"vitesse", 0, 100, 50}}},
    {"chaleur", "deformation", {{"force", 0, 100, 40}, {"vitesse", 0, 100, 40}, {"taille", 0, 100, 30}}},
    // style
    {"pixeliser", "style", {{"taille", 0, 100, 20}}},
    {"demi_teinte", "style", {{"taille", 0, 100, 35}, {"couleurs", 0, 1, 1, 2}}},
    {"bd", "style", {{"niveaux", 2, 8, 5}, {"traits", 0, 100, 60}}},
    {"crayon", "style", {{"force", 0, 100, 100}, {"couleurs", 0, 1, 0, 2}}},
    {"posteriser", "style", {{"niveaux", 2, 16, 6}}},
    {"relief", "style", {{"force", 0, 100, 80}, {"angle", 0, 360, 135}}},
    {"contours_neon", "style", {{"intensite", 0, 200, 100}, {"teinte", 0, 360, 190}, {"fond", 0, 100, 15}}},
    {"peinture", "style", {{"pinceau", 1, 20, 10}}},
    // rétro
    {"vhs", "retro", {{"force", 0, 100, 70}}},
    {"vieux_film", "retro", {{"force", 0, 100, 70}, {"sepia", 0, 100, 70}}},
    {"crt", "retro", {{"lignes", 0, 100, 60}, {"courbure", 0, 100, 40}, {"masque", 0, 100, 40}}},
    {"decalage_rvb", "retro", {{"decalage", 0, 100, 30}, {"angle", 0, 360, 0}}},
    {"duotone", "retro", {{"ombres", 0, 360, 260}, {"lumieres", 0, 360, 40}, {"force", 0, 100, 100}}},
    {"noir_blanc", "retro", {{"contraste", 0, 100, 40}, {"filtre", 0, 4, 2, 5}}},
    // son (clips de son) : filtres de FFmpeg (LGPL), voir filtresSon()
    {"son_echo", "son", {{"delai", 50, 1500, 350}, {"force", 0, 100, 40}}},
    {"son_salle", "son", {{"taille", 0, 100, 50}, {"force", 0, 100, 35}}},
    {"son_telephone", "son", {}},
    {"son_radio", "son", {{"force", 0, 100, 50}}},
    {"son_graves", "son", {{"gain", -20, 20, 6}}},
    {"son_aigus", "son", {{"gain", -20, 20, 6}}},
    {"son_infrabasses", "son", {{"force", 0, 100, 50}}},
    {"son_clarte", "son", {{"force", 0, 100, 50}}},
    {"son_sifflantes", "son", {{"force", 0, 100, 50}}},
    {"son_compresseur", "son", {{"seuil", -40, 0, -18}, {"rapport", 1, 20, 4}}},
    {"son_stereo", "son", {{"largeur", 0, 100, 50}}},
    {"son_chorus", "son", {{"force", 0, 100, 50}}},
    {"son_flanger", "son", {{"profondeur", 0, 100, 40}, {"vitesse", 1, 100, 20}}},
    {"son_phaser", "son", {{"vitesse", 1, 100, 30}}},
    {"son_tremolo", "son", {{"vitesse", 1, 200, 50}, {"profondeur", 0, 100, 50}}},
    {"son_vibrato", "son", {{"vitesse", 1, 200, 50}, {"profondeur", 0, 100, 50}}},
    {"son_tourne", "son", {{"vitesse", 1, 100, 20}}},
    {"son_abime", "son", {{"bits", 2, 16, 6}, {"force", 0, 100, 60}}},
};

} // namespace

const std::vector<Definition> &catalogue() { return CATALOGUE; }

const Definition *definition(const std::string &id)
{
    for (const Definition &d : CATALOGUE)
        if (id == d.id)
            return &d;
    return nullptr;
}

std::vector<double> valeursParDefaut(const std::string &id)
{
    std::vector<double> v;
    if (estOfx(id))
        return ofx::valeursParDefaut(id.substr(std::strlen(ofx::PREFIXE)));
    if (const Definition *d = definition(id))
        for (const Reglage &r : d->reglages)
            v.push_back(r.defaut);
    return v;
}

bool estOfx(const std::string &id) { return id.rfind(ofx::PREFIXE, 0) == 0; }

bool estSon(const std::string &id) { return id.rfind("son_", 0) == 0; }

std::vector<FiltreSon> filtresSon(const std::string &id, const std::vector<double> &valeurs)
{
    const Definition *d = definition(id);
    if (!d || !estSon(id))
        return {};
    std::vector<double> v = valeursParDefaut(id);
    for (size_t i = 0; i < v.size() && i < valeurs.size(); ++i)
        v[i] = std::clamp(valeurs[i], d->reglages[i].min, d->reglages[i].max);
    auto n = [](double x, int dec = 3) {
        std::ostringstream o;
        o.imbue(std::locale::classic());
        o.setf(std::ios::fixed);
        o.precision(dec);
        o << x;
        return o.str();
    };
    auto un = [](const char *filtre, std::vector<std::pair<std::string, std::string>> p) {
        return FiltreSon{filtre, std::move(p)};
    };
    const std::string &e = id;
    if (e == "son_echo") // une répétition, puis d'autres de plus en plus faibles
        return {un("aecho", {{"in_gain", "0.9"}, {"out_gain", "0.85"},
                             {"delays", n(v[0], 0) + "|" + n(v[0] * 2, 0)},
                             {"decays", n(v[1] / 100 * 0.8) + "|" + n(v[1] / 100 * 0.4)}})};
    if (e == "son_salle") { // réverbération : échos rapprochés qui dépendent de la taille de la salle
        const double t = 0.4 + v[0] / 100 * 1.6, f = v[1] / 100;
        return {un("aecho", {{"in_gain", "0.9"}, {"out_gain", "0.8"},
                             {"delays", n(23 * t, 0) + "|" + n(37 * t, 0) + "|" + n(53 * t, 0) + "|" + n(71 * t, 0) + "|"
                                            + n(97 * t, 0) + "|" + n(131 * t, 0)},
                             {"decays", n(0.55 * f) + "|" + n(0.48 * f) + "|" + n(0.41 * f) + "|" + n(0.34 * f) + "|"
                                            + n(0.26 * f) + "|" + n(0.18 * f)}})};
    }
    if (e == "son_telephone")
        return {un("highpass", {{"f", "350"}}), un("lowpass", {{"f", "3200"}}), un("highpass", {{"f", "350"}}),
                un("lowpass", {{"f", "3200"}})};
    if (e == "son_radio")
        return {un("highpass", {{"f", "500"}}), un("lowpass", {{"f", "4500"}}),
                un("acrusher", {{"bits", "10"}, {"mix", n(v[0] / 100 * 0.6)}, {"mode", "log"}})};
    if (e == "son_graves")
        return {un("bass", {{"g", n(v[0], 1)}, {"f", "120"}})};
    if (e == "son_aigus")
        return {un("treble", {{"g", n(v[0], 1)}, {"f", "4000"}})};
    if (e == "son_infrabasses")
        return {un("asubboost", {{"boost", n(1 + v[0] / 100 * 5, 2)}, {"cutoff", "90"}})};
    if (e == "son_clarte")
        return {un("aexciter", {{"amount", n(v[0] / 100 * 4, 2)}, {"freq", "3000"}})};
    if (e == "son_sifflantes")
        return {un("deesser", {{"i", n(v[0] / 100, 2)}})};
    if (e == "son_compresseur")
        return {un("acompressor", {{"threshold", n(std::pow(10.0, v[0] / 20), 5)}, {"ratio", n(v[1], 1)},
                                   {"makeup", n(std::pow(10.0, -v[0] / 20 * (1 - 1 / v[1]) / 2), 3)}})};
    if (e == "son_stereo")
        return {un("extrastereo", {{"m", n(1 + v[0] / 100 * 2, 2)}})};
    if (e == "son_chorus") {
        const double f = v[0] / 100;
        return {un("chorus", {{"in_gain", "0.6"}, {"out_gain", "0.9"}, {"delays", "45|60"},
                              {"decays", n(0.5 * f) + "|" + n(0.4 * f)}, {"speeds", "0.25|0.4"}, {"depths", "2|2.3"}})};
    }
    if (e == "son_flanger")
        return {un("flanger", {{"depth", n(v[0] / 10, 2)}, {"speed", n(v[1] / 10, 2)}})};
    if (e == "son_phaser")
        return {un("aphaser", {{"speed", n(v[0] / 50, 2)}})};
    if (e == "son_tremolo")
        return {un("tremolo", {{"f", n(v[0] / 10, 2)}, {"d", n(v[1] / 100, 2)}})};
    if (e == "son_vibrato")
        return {un("vibrato", {{"f", n(v[0] / 10, 2)}, {"d", n(v[1] / 100, 2)}})};
    if (e == "son_tourne")
        return {un("apulsator", {{"hz", n(v[0] / 40, 2)}, {"amount", "1"}})};
    if (e == "son_abime")
        return {un("acrusher", {{"bits", n(v[0], 0)}, {"samples", n(1 + v[1] / 100 * 15, 1)}, {"mix", "1"}, {"mode", "lin"}})};
    return {};
}

namespace {
template <class P>
bool appliquerA(const std::string &id, P *px, int l, int h, const std::vector<double> &valeurs, double t, uint32_t graine)
{
    const Definition *d = definition(id);
    if (!d || !px || l < 4 || h < 4)
        return false;
    std::vector<double> v = valeursParDefaut(id);
    for (size_t i = 0; i < v.size() && i < valeurs.size(); ++i)
        v[i] = std::clamp(valeurs[i], d->reglages[i].min, d->reglages[i].max);
    const double *w = v.data();
    const std::string &e = id;
    if (e == "lueur") lueur(px, l, h, w);
    else if (e == "diffusion") diffusion(px, l, h, w);
    else if (e == "fuite") fuite(px, l, h, w, t);
    else if (e == "rayons") rayons(px, l, h, w);
    else if (e == "halo") halo(px, l, h, w);
    else if (e == "flou_direction") flouDirection(px, l, h, w);
    else if (e == "flou_radial") flouRadial(px, l, h, w);
    else if (e == "flou_tournant") flouTournant(px, l, h, w);
    else if (e == "tilt_shift") tiltShift(px, l, h, w);
    else if (e == "vague") vague(px, l, h, w, t);
    else if (e == "ondulation") ondulation(px, l, h, w, t);
    else if (e == "tourbillon") tourbillon(px, l, h, w);
    else if (e == "fisheye") fisheye(px, l, h, w);
    else if (e == "miroir") miroir(px, l, h, w);
    else if (e == "kaleidoscope") kaleidoscope(px, l, h, w);
    else if (e == "tremblement") tremblement(px, l, h, w, t);
    else if (e == "chaleur") chaleur(px, l, h, w, t);
    else if (e == "pixeliser") pixeliser(px, l, h, w);
    else if (e == "demi_teinte") demiTeinte(px, l, h, w);
    else if (e == "bd") bd(px, l, h, w);
    else if (e == "crayon") crayon(px, l, h, w);
    else if (e == "posteriser") posteriser(px, l, h, w);
    else if (e == "relief") relief(px, l, h, w);
    else if (e == "contours_neon") contoursNeon(px, l, h, w);
    else if (e == "peinture") peinture(px, l, h, w);
    else if (e == "vhs") vhs(px, l, h, w, t, graine);
    else if (e == "vieux_film") vieuxFilm(px, l, h, w, t, graine);
    else if (e == "crt") crt(px, l, h, w);
    else if (e == "decalage_rvb") decalageRvb(px, l, h, w);
    else if (e == "duotone") duotone(px, l, h, w);
    else if (e == "noir_blanc") noirBlancFilm(px, l, h, w);
    else return false;
    return true;
}
} // namespace

bool appliquer(const std::string &id, uint8_t *px, int l, int h, const std::vector<double> &valeurs, double t, uint32_t graine)
{
    if (estOfx(id)) // plugin OpenFX (temps en images, à 25 images / s comme déclaré au plugin)
        return ofx::appliquer(id.substr(std::strlen(ofx::PREFIXE)), px, l, h, valeurs, t * 25);
    return appliquerA(id, px, l, h, valeurs, t, graine);
}

bool appliquer(const std::string &id, float *px, int l, int h, const std::vector<double> &valeurs, double t, uint32_t graine)
{
    if (estOfx(id))
        return ofx::appliquer(id.substr(std::strlen(ofx::PREFIXE)), px, l, h, valeurs, t * 25);
    return appliquerA(id, px, l, h, valeurs, t, graine);
}

std::vector<Element> lirePile(const std::string &texte)
{
    std::vector<Element> pile;
    std::stringstream tout(texte);
    std::string morceau;
    while (std::getline(tout, morceau, ';')) {
        std::istringstream m(morceau);
        m.imbue(std::locale::classic());
        Element e;
        if (!(m >> e.id))
            continue;
        double x;
        while (m >> x)
            e.valeurs.push_back(x);
        pile.push_back(std::move(e));
    }
    return pile;
}

std::string ecrirePile(const std::vector<Element> &pile)
{
    std::ostringstream o;
    o.imbue(std::locale::classic());
    for (size_t i = 0; i < pile.size(); ++i) {
        if (i)
            o << ';';
        o << pile[i].id;
        for (double x : pile[i].valeurs)
            o << ' ' << x;
    }
    return o.str();
}

} // namespace effets
