#include "image_calcul.h"
#include <mutex>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>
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

// f(a, b) sur [0, n[ partagé entre les cœurs du processeur (grandes images seulement)
template<class F>
void enParallele(int n, size_t pixels, F f)
{
    const int c = pixels < 200000 ? 1 : std::clamp(int(std::thread::hardware_concurrency()), 1, 16);
    if (c == 1) {
        f(0, n);
        return;
    }
    std::vector<std::thread> fils;
    const int part = (n + c - 1) / c;
    for (int i = 0; i < c; ++i)
        if (const int a = i * part, b = std::min(n, a + part); a < b)
            fils.emplace_back(f, a, b);
    for (auto &t : fils)
        t.join();
}

void flouBoite(uint8_t *px, int l, int h, int r, std::vector<uint8_t> &tmp)
{
    tmp.resize(size_t(l) * h * 4);
    const size_t n = size_t(l) * h;
    enParallele(h, n, [&](int a, int b) {
        for (int y = a; y < b; ++y)
            boite(px + size_t(y) * l * 4, tmp.data() + size_t(y) * l * 4, l, 4, r);
    });
    enParallele(l, n, [&](int a, int b) {
        for (int x = a; x < b; ++x)
            boite(tmp.data() + size_t(x) * 4, px + size_t(x) * 4, h, l * 4, r);
    });
}

uint32_t hasard(uint32_t &g)
{
    g ^= g << 13;
    g ^= g >> 17;
    g ^= g << 5;
    return g;
}

} // namespace

void parLignes(int n, size_t pixels, const std::function<void(int, int)> &f)
{
    enParallele(n, pixels, [&f](int a, int b) { f(a, b); });
}

void flou(uint8_t *px, int l, int h, double rayon)
{
    if (rayon < 0.5 || l < 2 || h < 2)
        return;
    // flou fort : calculé sur l'image réduite (f × f pixels moyennés), puis remise à la taille ; même résultat à l'œil
    // et bien moins de calcul (un flou de 40 pixels efface tous les détails qu'enlève la réduction)
    const int f = std::clamp(int(rayon / 6), 1, 8);
    if (f >= 2 && l / f >= 4 && h / f >= 4) {
        const int pl = (l + f - 1) / f, ph = (h + f - 1) / f;
        std::vector<uint8_t> petit(size_t(pl) * ph * 4);
        enParallele(ph, size_t(l) * h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < pl; ++x) {
                int somme[4] = {0, 0, 0, 0}, nb = 0;
                for (int j = y * f; j < std::min(h, y * f + f); ++j)
                    for (int i = x * f; i < std::min(l, x * f + f); ++i, ++nb) {
                        const uint8_t *p = px + (size_t(j) * l + i) * 4;
                        for (int k = 0; k < 4; ++k)
                            somme[k] += p[k];
                    }
                uint8_t *o = petit.data() + (size_t(y) * pl + x) * 4;
                for (int k = 0; k < 4; ++k)
                    o[k] = uint8_t((somme[k] + nb / 2) / std::max(nb, 1));
            }
        });
        flou(petit.data(), pl, ph, rayon / f);
        enParallele(h, size_t(l) * h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y) { // retour à la taille : bilinéaire
            const float fy = std::clamp((y + 0.5f) / f - 0.5f, 0.0f, float(ph - 1));
            const int y0 = int(fy), y1 = std::min(y0 + 1, ph - 1);
            const float ay = fy - y0;
            uint8_t *o = px + size_t(y) * l * 4;
            for (int x = 0; x < l; ++x, o += 4) {
                const float fx = std::clamp((x + 0.5f) / f - 0.5f, 0.0f, float(pl - 1));
                const int x0 = int(fx), x1 = std::min(x0 + 1, pl - 1);
                const float ax = fx - x0;
                const uint8_t *a = &petit[(size_t(y0) * pl + x0) * 4], *b = &petit[(size_t(y0) * pl + x1) * 4],
                              *c = &petit[(size_t(y1) * pl + x0) * 4], *d = &petit[(size_t(y1) * pl + x1) * 4];
                for (int k = 0; k < 4; ++k)
                    o[k] = uint8_t((a[k] * (1 - ax) + b[k] * ax) * (1 - ay) + (c[k] * (1 - ax) + d[k] * ax) * ay + 0.5f);
            }
        }
        });
        return;
    }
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

namespace {

// chrominance (Cb, Cr) d'une couleur, de -0,5 à 0,5 (BT.709)
inline void chroma(double r, double g, double b, double &cb, double &cr)
{
    const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    cb = (b - y) / 1.8556;
    cr = (r - y) / 1.5748;
}

inline double lisse(double a, double b, double x)
{
    if (b <= a)
        return x < a ? 0 : 1;
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

} // namespace

void incrustation(uint8_t *px, int l, int h, uint32_t cle, double tolerance, double douceur, double debordement)
{
    double kb, kr;
    chroma(((cle >> 16) & 255) / 255.0, ((cle >> 8) & 255) / 255.0, (cle & 255) / 255.0, kb, kr);
    const double kn = std::hypot(kb, kr);
    if (kn < 0.02)
        return; // couleur grise : rien à enlever sans abîmer l'image
    const double ub = kb / kn, ur = kr / kn; // direction de la couleur du fond
    // distance (dans le plan des couleurs) en dessous de laquelle tout est transparent, puis passage doux
    const double d0 = kn * (0.15 + 0.75 * tolerance), d1 = d0 + kn * (0.02 + 0.8 * douceur);
    const size_t n = size_t(l) * h;
    for (size_t i = 0; i < n; ++i) {
        uint8_t *p = px + i * 4;
        if (p[3] == 0)
            continue;
        const double r = p[0] / 255.0, g = p[1] / 255.0, b = p[2] / 255.0;
        double cb, cr;
        chroma(r, g, b, cb, cr);
        const double d = std::hypot(cb - kb, cr - kr);
        const double a = lisse(d0, d1, d);
        // reflet : la part de la couleur du fond dans ce pixel est retirée (la lumière ne change pas)
        double s = cb * ub + cr * ur;
        if (debordement > 0 && s > 0) {
            s *= debordement * (a < 1 ? 1.0 : std::min(1.0, 1.3 * (1 - d / (d1 + kn))));
            const double nb = cb - s * ub, nr = cr - s * ur;
            const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            const double R = y + 1.5748 * nr, B = y + 1.8556 * nb;
            const double G = (y - 0.2126 * R - 0.0722 * B) / 0.7152;
            p[0] = uint8_t(std::clamp(std::lround(R * 255), 0L, 255L));
            p[1] = uint8_t(std::clamp(std::lround(G * 255), 0L, 255L));
            p[2] = uint8_t(std::clamp(std::lround(B * 255), 0L, 255L));
        }
        p[3] = uint8_t(std::lround(p[3] * a));
    }
}

void masque(uint8_t *px, int l, int h, int forme, double cx, double cy, double largeur, double hauteur, double douceur,
            bool inverse)
{
    if (forme <= 0 || l < 1 || h < 1)
        return;
    const double rx = std::max(0.5, largeur * l / 2), ry = std::max(0.5, hauteur * h / 2);
    const double x0 = cx * l, y0 = cy * h;
    const double bord = std::max(0.5, douceur * h * 0.25); // largeur du bord progressif, en pixels
    for (int y = 0; y < h; ++y) {
        const double dy = y + 0.5 - y0;
        uint8_t *p = px + size_t(y) * l * 4;
        for (int x = 0; x < l; ++x, p += 4) {
            const double dx = x + 0.5 - x0;
            double d; // distance au bord, négative à l'intérieur (en pixels)
            if (forme == 1) {
                const double qx = std::abs(dx) - rx, qy = std::abs(dy) - ry;
                d = qx > 0 || qy > 0 ? std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) : std::max(qx, qy);
            } else {
                const double k = std::sqrt((dx / rx) * (dx / rx) + (dy / ry) * (dy / ry));
                d = (k - 1) * std::min(rx, ry);
            }
            double a = 1 - lisse(-bord / 2, bord / 2, d);
            if (inverse)
                a = 1 - a;
            if (a < 1)
                p[3] = uint8_t(std::lround(p[3] * a));
        }
    }
}

uint32_t couleurDuFond(const uint8_t *px, int l, int h)
{
    // teintes en 36 cases, pondérées par la vivacité ; pixels des bords seulement (le sujet est plutôt au centre)
    double poids[36] = {}, somme[36][3] = {};
    auto voir = [&](int x, int y) {
        const uint8_t *p = px + (size_t(y) * l + x) * 4;
        const int r = p[0], g = p[1], b = p[2];
        const int mx = std::max({r, g, b}), mn = std::min({r, g, b});
        if (mx < 40 || mx - mn < 40)
            return; // trop sombre ou trop gris
        double t;
        if (mx == r)
            t = std::fmod((g - b) / double(mx - mn) + 6, 6.0);
        else if (mx == g)
            t = (b - r) / double(mx - mn) + 2;
        else
            t = (r - g) / double(mx - mn) + 4;
        const int c = std::clamp(int(t * 6), 0, 35);
        const double w = (mx - mn) / 255.0;
        poids[c] += w;
        somme[c][0] += r * w;
        somme[c][1] += g * w;
        somme[c][2] += b * w;
    };
    const int bx = std::max(1, l / 8), by = std::max(1, h / 8);
    for (int y = 0; y < h; y += 2)
        for (int x = 0; x < l; x += 2)
            if (x < bx || x >= l - bx || y < by || y >= h - by)
                voir(x, y);
    int meilleure = -1;
    double total = 0, mieux = 0;
    for (int c = 0; c < 36; ++c) {
        const double v = poids[(c + 35) % 36] * 0.5 + poids[c] + poids[(c + 1) % 36] * 0.5;
        total += poids[c];
        if (v > mieux) {
            mieux = v;
            meilleure = c;
        }
    }
    if (meilleure < 0 || mieux < total * 0.25)
        return 0x00B140;
    const double w = poids[meilleure];
    if (w <= 0)
        return 0x00B140;
    auto composante = [&](int k) { return uint32_t(std::clamp(std::lround(somme[meilleure][k] / w), 0L, 255L)); };
    return composante(0) << 16 | composante(1) << 8 | composante(2);
}

void fusionner(uint8_t *dessous, const uint8_t *dessus, int nombre, int mode)
{
    // table du mélange pour chaque paire de valeurs (256 x 256) : calculée une fois par mode
    static std::vector<uint8_t> tables[10];
    static std::mutex verrou;
    mode = std::clamp(mode, 1, 9);
    {
        std::lock_guard<std::mutex> garde(verrou);
        std::vector<uint8_t> &t = tables[mode];
        if (t.empty()) {
            t.resize(256 * 256);
            for (int ia = 0; ia < 256; ++ia)
                for (int ib = 0; ib < 256; ++ib) {
                    const double a = ia / 255.0, b = ib / 255.0;
                    double r = b;
                    switch (mode) {
                    case 1: r = 1 - (1 - a) * (1 - b); break;
                    case 2: r = std::min(1.0, a + b); break;
                    case 3: r = a * b; break;
                    case 4: r = a < 0.5 ? 2 * a * b : 1 - 2 * (1 - a) * (1 - b); break;
                    case 5: r = (1 - 2 * b) * a * a + 2 * b * a; break;
                    case 6: r = b < 0.5 ? 2 * a * b : 1 - 2 * (1 - a) * (1 - b); break;
                    case 7: r = std::max(a, b); break;
                    case 8: r = std::min(a, b); break;
                    case 9: r = std::abs(a - b); break;
                    }
                    t[size_t(ia * 256 + ib)] = uint8_t(std::clamp(int(std::lround(r * 255)), 0, 255));
                }
        }
    }
    const uint8_t *t = tables[mode].data();
    for (int i = 0; i < nombre; ++i, dessous += 4, dessus += 4) {
        const int ab = dessus[3];
        if (ab == 0)
            continue;
        for (int c = 0; c < 3; ++c) {
            const int m = t[dessous[c] * 256 + dessus[c]];
            dessous[c] = uint8_t(dessous[c] + ((m - dessous[c]) * ab + 127) / 255);
        }
        dessous[3] = uint8_t(dessous[3] + ((255 - dessous[3]) * ab + 127) / 255);
    }
}

} // namespace image
