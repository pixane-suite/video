#include "visu_dessin.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#endif

namespace visu {

namespace {
constexpr double PI = 3.14159265358979323846;

FILE *ouvrirFichier(const std::string &chemin)
{
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, chemin.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1)
        MultiByteToWideChar(CP_UTF8, 0, chemin.c_str(), -1, w.data(), n);
    return _wfopen(w.c_str(), L"rb");
#else
    return std::fopen(chemin.c_str(), "rb");
#endif
}

// couleur posée sur un pixel avec une couverture a (0 à 1)
inline void poser(uint8_t *px, const float c[3], float a)
{
    if (a <= 0.003f)
        return;
    a = std::min(a, 1.0f);
    const float da = px[3] / 255.0f;
    const float oa = a + da * (1 - a);
    for (int k = 0; k < 3; ++k) {
        const float v = (c[k] * a + px[k] * da * (1 - a)) / std::max(oa, 1e-6f);
        px[k] = uint8_t(std::clamp(v + 0.5f, 0.0f, 255.0f));
    }
    px[3] = uint8_t(std::clamp(oa * 255.0f + 0.5f, 0.0f, 255.0f));
}

void couleurA(const Reglages &r, float f, float c[3])
{
    f = std::clamp(f, 0.0f, 1.0f);
    for (int k = 0; k < 3; ++k)
        c[k] = r.c1[k] + (r.c2[k] - r.c1[k]) * f;
}

// couverture d'un pixel [p, p+1[ par un intervalle [a, b[
inline float couverture(float p, float a, float b)
{
    return std::max(0.0f, std::min(p + 1, b) - std::max(p, a));
}

// valeurs des barres (n) d'après les bandes : moyenne des bandes de chaque barre, ou interpolation
std::vector<float> valeursBarres(const float *bandes, int n, float gain)
{
    std::vector<float> v(size_t(std::max(1, n)), 0.0f);
    for (int i = 0; i < n; ++i) {
        const double a = double(i) * BANDES / n, b = double(i + 1) * BANDES / n;
        double s = 0, poids = 0;
        if (b - a < 1) {
            const double m = (a + b) / 2 - 0.5;
            const int k = std::clamp(int(std::floor(m)), 0, BANDES - 1), k1 = std::min(k + 1, BANDES - 1);
            const double t = std::clamp(m - k, 0.0, 1.0);
            s = bandes[k] * (1 - t) + bandes[k1] * t;
            poids = 1;
        } else {
            for (int k = int(a); k < int(std::ceil(b)) && k < BANDES; ++k) {
                const double w = std::min<double>(k + 1, b) - std::max<double>(k, a);
                s += bandes[k] * w;
                poids += w;
            }
        }
        v[i] = std::clamp(float(s / std::max(poids, 1e-9)) * gain, 0.0f, 1.0f);
    }
    return v;
}
} // namespace

void zone(int position, double largeurPct, double hauteurPct, Reglages &r)
{
    const float l = float(std::clamp(largeurPct, 5.0, 100.0) / 100), h = float(std::clamp(hauteurPct, 5.0, 100.0) / 100);
    const int col = std::clamp(position, 0, 8) % 3, ligne = std::clamp(position, 0, 8) / 3;
    const float marge = 0.04f;
    r.l = l;
    r.h = h;
    r.cote = col - 1;
    r.x = col == 0 ? std::min(marge, 1 - l) : col == 1 ? (1 - l) / 2 : std::max(0.0f, 1 - l - marge);
    r.y = ligne == 0 ? std::min(marge, 1 - h) : ligne == 1 ? (1 - h) / 2 : std::max(0.0f, 1 - h - marge);
}

bool Spectre::lire(const std::string &cheminUtf8)
{
    FILE *f = ouvrirFichier(cheminUtf8);
    if (!f)
        return false;
    char marque[8];
    uint32_t b = 0, n = 0;
    double ps = 0;
    bool ok = std::fread(marque, 1, 8, f) == 8 && std::memcmp(marque, "PXSPEC01", 8) == 0 && std::fread(&b, 4, 1, f) == 1
              && std::fread(&ps, 8, 1, f) == 1 && std::fread(&n, 4, 1, f) == 1 && b > 0 && b <= 1024 && ps > 0;
    if (ok) {
        d.resize(size_t(b) * n);
        ok = std::fread(d.data(), 1, d.size(), f) == d.size();
    }
    std::fclose(f);
    if (!ok)
        return false;
    bandes = int(b);
    parSeconde = ps;
    pas = int(n);
    return true;
}

void Spectre::valeurs(double seconde, float *sortie) const
{
    if (pas <= 0 || seconde < 0)
        return;
    const double x = seconde * parSeconde;
    const int i = int(std::floor(x));
    if (i >= pas)
        return;
    const int j = std::min(i + 1, pas - 1);
    const float t = float(x - i);
    const uint8_t *a = d.data() + size_t(i) * bandes, *b = d.data() + size_t(j) * bandes;
    for (int k = 0; k < BANDES; ++k) {
        // bandes du fichier ramenées à BANDES (normalement les mêmes)
        const int s = bandes == BANDES ? k : std::min(bandes - 1, k * bandes / BANDES);
        const float v = (a[s] * (1 - t) + b[s] * t) / 255.0f;
        sortie[k] = std::max(sortie[k], v);
    }
}

std::shared_ptr<const Spectre> charger(const std::string &cheminUtf8)
{
    static std::mutex verrou;
    static std::map<std::string, std::shared_ptr<const Spectre>> deja;
    std::lock_guard<std::mutex> g(verrou);
    if (auto it = deja.find(cheminUtf8); it != deja.end())
        return it->second;
    auto s = std::make_shared<Spectre>();
    if (!s->lire(cheminUtf8))
        return nullptr; // pas gardé : le fichier peut arriver plus tard
    if (deja.size() > 64)
        deja.clear();
    deja[cheminUtf8] = s;
    return s;
}

void exemple(double t, float *bandes)
{
    for (int k = 0; k < BANDES; ++k) {
        const double f = double(k) / (BANDES - 1);
        double v = 0.85 - 0.45 * f;                                          // plus de grave que d'aigu
        v *= 0.55 + 0.45 * std::abs(std::sin(t * 2.1 + k * 0.37));           // mouvement
        v *= 0.75 + 0.25 * std::sin(t * 7.3 + k * 1.3);
        if (k < 6)
            v = std::max(v, 0.9 * std::pow(std::abs(std::sin(t * PI * 2)), 4)); // grosse caisse
        bandes[k] = float(std::clamp(v, 0.0, 1.0));
    }
}

void dessiner(uint8_t *rgba, int L, int H, const Reglages &r, const float *bandes)
{
    if (!rgba || L <= 0 || H <= 0)
        return;
    const int n = std::clamp(r.barres, 4, 256);
    const std::vector<float> v = valeursBarres(bandes, n, r.gain);
    const float X0 = r.x * L, Y0 = r.y * H, W = r.l * L, Hz = r.h * H;
    float c[3];
    auto pixel = [&](int x, int y) { return rgba + (size_t(y) * L + x) * 4; };

    if (r.style == Barres || r.style == Miroir) {
        const float pasX = W / n, largeur = std::max(1.0f, pasX * 0.72f);
        for (int i = 0; i < n; ++i) {
            const float xa = X0 + i * pasX + (pasX - largeur) / 2, xb = xa + largeur;
            const float hb = std::max(2.0f, v[i] * Hz);
            float ya, yb;
            if (r.style == Barres) {
                yb = Y0 + Hz;
                ya = yb - hb;
            } else {
                ya = Y0 + Hz / 2 - hb / 2;
                yb = ya + hb;
            }
            couleurA(r, n > 1 ? float(i) / (n - 1) : 0, c);
            for (int x = std::max(0, int(std::floor(xa))); x < std::min(L, int(std::ceil(xb))); ++x) {
                const float cx = couverture(float(x), xa, xb);
                for (int y = std::max(0, int(std::floor(ya))); y < std::min(H, int(std::ceil(yb))); ++y)
                    poser(pixel(x, y), c, cx * couverture(float(y), ya, yb));
            }
        }
    } else if (r.style == Onde) {
        const float bas = Y0 + Hz;
        for (int x = std::max(0, int(std::floor(X0))); x < std::min(L, int(std::ceil(X0 + W))); ++x) {
            const float u = std::clamp((x + 0.5f - X0) / W, 0.0f, 1.0f) * (n - 1);
            const int i = int(u), j = std::min(i + 1, n - 1);
            const float t = u - i, lisse = (1 - std::cos(t * float(PI))) / 2;
            const float val = v[i] * (1 - lisse) + v[j] * lisse;
            const float hb = std::max(2.0f, val * Hz), haut = bas - hb;
            couleurA(r, u / std::max(1, n - 1), c);
            const float cx = couverture(float(x), X0, X0 + W);
            for (int y = std::max(0, int(std::floor(haut))); y < std::min(H, int(std::ceil(bas))); ++y) {
                const float cy = couverture(float(y), haut, bas);
                // trait plein en haut, remplissage qui s'efface vers le bas
                const float d = (y + 0.5f - haut);
                const float a = d < 3 ? 1.0f : 0.15f + 0.6f * (1 - std::clamp(d / std::max(hb, 1.0f), 0.0f, 1.0f));
                poser(pixel(x, y), c, cx * cy * a);
            }
        }
    } else { // cercle : barres autour d'un rond, la moitié droite en miroir de la gauche
        const float R = std::min(W, Hz) / 2;
        const float cx0 = r.cote < 0 ? X0 + R : r.cote > 0 ? X0 + W - R : X0 + W / 2, cy0 = Y0 + Hz / 2;
        const float r0 = R * 0.45f, maxL = R - r0;
        const int xmin = std::max(0, int(cx0 - R - 2)), xmax = std::min(L, int(cx0 + R + 2));
        const int ymin = std::max(0, int(cy0 - R - 2)), ymax = std::min(H, int(cy0 + R + 2));
        const int demi = std::max(2, n / 2);
        for (int y = ymin; y < ymax; ++y)
            for (int x = xmin; x < xmax; ++x) {
                const float dx = x + 0.5f - cx0, dy = y + 0.5f - cy0;
                const float rr = std::sqrt(dx * dx + dy * dy);
                if (rr < r0 - 2 || rr > R + 1)
                    continue;
                const float a = float(std::abs(std::atan2(dx, -dy)) / PI); // 0 en haut, 1 en bas
                const float s = std::min(a * demi, demi - 0.001f);
                const int k = int(s);
                const float dans = s - k; // place dans la case de la barre (0 à 1)
                // largeur de la barre : 70 % de la case, bords adoucis (en pixels le long du cercle)
                const float caseP = float(PI) * rr / demi;
                const float distBord = (0.35f - std::abs(dans - 0.5f)) * caseP;
                const float ca = std::clamp(distBord + 0.5f, 0.0f, 1.0f);
                const float val = v[std::min(n - 1, k * n / demi)];
                const float lb = std::max(2.0f, val * maxL);
                const float cr = std::clamp(std::min(rr - r0, r0 + lb - rr) + 0.5f, 0.0f, 1.0f);
                couleurA(r, a, c);
                poser(pixel(x, y), c, ca * cr);
                // anneau fin au pied des barres
                const float anneau = std::clamp(1.5f - std::abs(rr - (r0 - 4)), 0.0f, 1.0f) * 0.7f;
                if (anneau > 0)
                    poser(pixel(x, y), c, anneau);
            }
    }
}

} // namespace visu
