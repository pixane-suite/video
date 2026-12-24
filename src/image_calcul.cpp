#include "image_calcul.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <thread>
#include <type_traits>
#include <vector>

namespace image {

namespace {

// moyenne glissante sur une ligne, les 4 canaux à la fois
void boite(const uint8_t *src, uint8_t *dst, int n, int r)
{
    const int largeur = 2 * r + 1;
    auto pixel = [&](int i) {
        int32_t v;
        std::memcpy(&v, src + size_t(std::clamp(i, 0, n - 1)) * 4, 4);
        const __m128i z = _mm_setzero_si128();
        return _mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(v), z), z);
    };
    __m128i somme = _mm_set1_epi32(largeur / 2); // arrondi
    for (int i = -r; i <= r; ++i)
        somme = _mm_add_epi32(somme, pixel(i));
    const __m128 inverse = _mm_set1_ps(1.0f / largeur), demi = _mm_set1_ps(0.5f);
    for (int i = 0; i < n; ++i) {
        const __m128i m = _mm_cvttps_epi32(_mm_mul_ps(_mm_add_ps(_mm_cvtepi32_ps(somme), demi), inverse));
        const int32_t v = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(m, m), m));
        std::memcpy(dst + size_t(i) * 4, &v, 4);
        somme = _mm_add_epi32(somme, _mm_sub_epi32(pixel(i + r + 1), pixel(i - r)));
    }
}

// la même chose de haut en bas, pour les octets a à b de chaque ligne (multiples de 16, sauf la fin) : toutes les
// colonnes avancent ensemble, ligne par ligne (bien plus rapide que colonne par colonne : la mémoire est lue de suite)
void boiteVerticale(const uint8_t *src, uint8_t *dst, int h, size_t pas, size_t a, size_t b, int r)
{
    const int largeur = 2 * r + 1;
    const size_t n = b - a;
    std::vector<int32_t> somme(n, largeur / 2);
    auto ligne = [&](int y) { return src + size_t(std::clamp(y, 0, h - 1)) * pas + a; };
    for (int y = -r; y <= r; ++y) {
        const uint8_t *l = ligne(y);
        for (size_t i = 0; i < n; ++i)
            somme[i] += l[i];
    }
    const float inv = 1.0f / largeur;
    const __m128 inverse = _mm_set1_ps(inv), demi = _mm_set1_ps(0.5f);
    const __m128i z = _mm_setzero_si128();
    for (int y = 0; y < h; ++y) {
        uint8_t *d = dst + size_t(y) * pas + a;
        const uint8_t *entre = ligne(y + r + 1), *sort = ligne(y - r);
        size_t i = 0;
        for (; i + 16 <= n; i += 16) {
            const __m128i e = _mm_loadu_si128(reinterpret_cast<const __m128i *>(entre + i));
            const __m128i s = _mm_loadu_si128(reinterpret_cast<const __m128i *>(sort + i));
            const __m128i d0 = _mm_sub_epi16(_mm_unpacklo_epi8(e, z), _mm_unpacklo_epi8(s, z));
            const __m128i d1 = _mm_sub_epi16(_mm_unpackhi_epi8(e, z), _mm_unpackhi_epi8(s, z));
            const __m128i ecart[4] = {_mm_srai_epi32(_mm_unpacklo_epi16(d0, d0), 16), _mm_srai_epi32(_mm_unpackhi_epi16(d0, d0), 16),
                                      _mm_srai_epi32(_mm_unpacklo_epi16(d1, d1), 16), _mm_srai_epi32(_mm_unpackhi_epi16(d1, d1), 16)};
            __m128i m[4];
            for (int k = 0; k < 4; ++k) {
                auto *q = reinterpret_cast<__m128i *>(somme.data() + i + size_t(k) * 4);
                const __m128i v = _mm_loadu_si128(q);
                m[k] = _mm_cvttps_epi32(_mm_mul_ps(_mm_add_ps(_mm_cvtepi32_ps(v), demi), inverse));
                _mm_storeu_si128(q, _mm_add_epi32(v, ecart[k]));
            }
            _mm_storeu_si128(reinterpret_cast<__m128i *>(d + i),
                             _mm_packus_epi16(_mm_packs_epi32(m[0], m[1]), _mm_packs_epi32(m[2], m[3])));
        }
        for (; i < n; ++i) {
            d[i] = uint8_t((float(somme[i]) + 0.5f) * inv);
            somme[i] += int(entre[i]) - int(sort[i]);
        }
    }
}

// Équipe de fils gardée en vie : en créer 16 à chaque effet de chaque image coûtait plus cher que certains effets.
// Celui qui demande un calcul y travaille aussi : plusieurs images à la fois (lecture) ne peuvent pas se bloquer.
class Equipe
{
public:
    static Equipe &commune()
    {
        static Equipe *e = new Equipe; // jamais détruite : les fils s'arrêtent avec le programme
        return *e;
    }
    void calculer(int parts, const std::function<void(int)> &f)
    {
        auto t = std::make_shared<Travail>();
        t->f = &f;
        t->parts = parts;
        {
            std::lock_guard<std::mutex> g(m_verrou);
            m_file.push_back(t);
        }
        m_reveil.notify_all();
        avancer(*t);
        {
            std::lock_guard<std::mutex> g(m_verrou);
            m_file.erase(std::remove(m_file.begin(), m_file.end(), t), m_file.end());
        }
        std::unique_lock<std::mutex> g(t->verrou);
        t->fini.wait(g, [&] { return t->faites == parts; });
    }

private:
    struct Travail {
        const std::function<void(int)> *f = nullptr;
        int parts = 0;
        std::atomic<int> suivante{0};
        int faites = 0; // protégé par « verrou »
        std::mutex verrou;
        std::condition_variable fini;
    };
    Equipe()
    {
        const int n = std::clamp(int(std::thread::hardware_concurrency()), 2, 16) - 1;
        for (int i = 0; i < n; ++i)
            std::thread([this] { travailler(); }).detach();
    }
    static void avancer(Travail &t)
    {
        int n = 0;
        for (int i; (i = t.suivante.fetch_add(1)) < t.parts; ++n)
            (*t.f)(i);
        if (!n)
            return;
        std::lock_guard<std::mutex> g(t.verrou);
        t.faites += n;
        if (t.faites == t.parts)
            t.fini.notify_all();
    }
    void travailler()
    {
        for (;;) {
            std::shared_ptr<Travail> t;
            {
                std::unique_lock<std::mutex> g(m_verrou);
                m_reveil.wait(g, [&] {
                    while (!m_file.empty() && m_file.front()->suivante.load() >= m_file.front()->parts)
                        m_file.pop_front(); // toutes ses parts sont prises
                    return !m_file.empty();
                });
                t = m_file.front();
            }
            avancer(*t);
        }
    }
    std::mutex m_verrou;
    std::condition_variable m_reveil;
    std::deque<std::shared_ptr<Travail>> m_file;
};

// f(a, b) sur [0, n[ partagé entre les cœurs du processeur (grandes images seulement)
template<class F>
void enParallele(int n, size_t pixels, F f)
{
    const int c = pixels < 200000 ? 1 : std::clamp(int(std::thread::hardware_concurrency()), 1, 16);
    if (c == 1 || n < 2) {
        f(0, n);
        return;
    }
    const int parts = std::min(n, 2 * c);
    Equipe::commune().calculer(parts, [&](int i) {
        f(int(int64_t(n) * i / parts), int(int64_t(n) * (i + 1) / parts));
    });
}

// Grande image de brouillon, gardée pour la suivante : la demander à Windows à chaque image coûtait cher en 4K.
class Brouillon
{
public:
    explicit Brouillon(size_t taille)
    {
        {
            std::lock_guard<std::mutex> g(verrou());
            auto &r = reserve();
            for (size_t i = 0; i < r.size(); ++i)
                if (r[i].size() == taille) {
                    m_v = std::move(r[i]);
                    r.erase(r.begin() + int(i));
                    return;
                }
        }
        m_v.resize(taille);
    }
    ~Brouillon()
    {
        std::lock_guard<std::mutex> g(verrou());
        auto &r = reserve();
        r.push_back(std::move(m_v));
        if (r.size() > 6) // la plus ancienne est rendue
            r.erase(r.begin());
    }
    Brouillon(const Brouillon &) = delete;
    Brouillon &operator=(const Brouillon &) = delete;
    uint8_t *data() { return m_v.data(); }

private:
    static std::mutex &verrou() { static auto *v = new std::mutex; return *v; }
    static std::vector<std::vector<uint8_t>> &reserve() { static auto *r = new std::vector<std::vector<uint8_t>>; return *r; }
    std::vector<uint8_t> m_v;
};

void flouBoite(uint8_t *px, int l, int h, int r, Brouillon &tmp)
{
    if (r <= 0)
        return;
    const size_t n = size_t(l) * h, pas = size_t(l) * 4;
    enParallele(h, n, [&](int a, int b) {
        for (int y = a; y < b; ++y)
            boite(px + size_t(y) * pas, tmp.data() + size_t(y) * pas, l, r);
    });
    enParallele((l + 15) / 16, n, [&](int a, int b) { // par paquets de 16 colonnes
        boiteVerticale(tmp.data(), px, h, pas, size_t(a) * 64, std::min(pas, size_t(b) * 64), r);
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

void poserPixels(uint8_t *o, const uint8_t *d, int n)
{
    const __m128i z = _mm_setzero_si128(), masqueA = _mm_set1_epi32(int(0xFF000000u)), b127 = _mm_set1_epi16(127),
                  b255 = _mm_set1_epi16(255), k = _mm_set1_epi16(short(0x8081));
    auto melange = [&](__m128i dd, __m128i oo) { // (d × a + o × (255 - a) + 127) / 255, en 16 bits
        const __m128i a = _mm_shufflehi_epi16(_mm_shufflelo_epi16(dd, 0xFF), 0xFF);
        const __m128i t = _mm_add_epi16(_mm_add_epi16(_mm_mullo_epi16(dd, a), _mm_mullo_epi16(oo, _mm_sub_epi16(b255, a))), b127);
        return _mm_srli_epi16(_mm_mulhi_epu16(t, k), 7);
    };
    int i = 0;
    while (i < n) {
        if (i + 4 <= n) {
            const __m128i D = _mm_loadu_si128(reinterpret_cast<const __m128i *>(d + size_t(i) * 4));
            const __m128i aD = _mm_and_si128(D, masqueA);
            if (_mm_movemask_epi8(_mm_cmpeq_epi32(aD, z)) == 0xFFFF) { // rien à poser
                i += 4;
                continue;
            }
            auto *po = reinterpret_cast<__m128i *>(o + size_t(i) * 4);
            if (_mm_movemask_epi8(_mm_cmpeq_epi32(aD, masqueA)) == 0xFFFF) { // opaque
                _mm_storeu_si128(po, D);
                i += 4;
                continue;
            }
            const __m128i O = _mm_loadu_si128(po);
            if (_mm_movemask_epi8(_mm_cmpeq_epi32(_mm_and_si128(O, masqueA), masqueA)) == 0xFFFF) { // dessous opaque
                const __m128i r = _mm_packus_epi16(melange(_mm_unpacklo_epi8(D, z), _mm_unpacklo_epi8(O, z)),
                                                   melange(_mm_unpackhi_epi8(D, z), _mm_unpackhi_epi8(O, z)));
                _mm_storeu_si128(po, _mm_or_si128(r, masqueA));
                i += 4;
                continue;
            }
        }
        for (const int fin = std::min(n, i + 4); i < fin; ++i) {
            const uint8_t *q = d + size_t(i) * 4;
            uint8_t *p = o + size_t(i) * 4;
            const int al = q[3];
            if (al == 0)
                continue;
            if (al == 255) {
                std::memcpy(p, q, 4);
                continue;
            }
            const int ao = p[3] * (255 - al) / 255, as = al + ao;
            for (int c = 0; c < 3; ++c)
                p[c] = uint8_t((q[c] * al + p[c] * ao + as / 2) / std::max(as, 1));
            p[3] = uint8_t(as);
        }
    }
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
        std::vector<uint32_t> somme(size_t(pl) * 4);
        const __m128i z = _mm_setzero_si128();
        for (int y = ya; y < yb; ++y) {
            std::fill(somme.begin(), somme.end(), 0u);
            const int j1 = std::min(h, y * f + f);
            for (int j = y * f; j < j1; ++j) {
                const uint8_t *p = px + size_t(j) * l * 4;
                for (int x = 0; x < pl; ++x) {
                    const int i1 = std::min(l, x * f + f);
                    __m128i t = z; // jusqu'à 8 pixels : tient en 16 bits
                    int i = x * f;
                    for (; i + 2 <= i1; i += 2, p += 8) {
                        const __m128i v = _mm_unpacklo_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(p)), z);
                        t = _mm_add_epi16(t, _mm_add_epi16(v, _mm_srli_si128(v, 8)));
                    }
                    for (; i < i1; ++i, p += 4) {
                        int32_t v;
                        std::memcpy(&v, p, 4);
                        t = _mm_add_epi16(t, _mm_unpacklo_epi8(_mm_cvtsi32_si128(v), z));
                    }
                    auto *q = reinterpret_cast<__m128i *>(&somme[size_t(x) * 4]);
                    _mm_storeu_si128(q, _mm_add_epi32(_mm_loadu_si128(q), _mm_unpacklo_epi16(t, z)));
                }
            }
            uint8_t *o = petit.data() + size_t(y) * pl * 4;
            for (int x = 0; x < pl; ++x, o += 4) {
                const uint32_t nb = uint32_t((j1 - y * f) * (std::min(l, x * f + f) - x * f));
                for (int k = 0; k < 4; ++k)
                    o[k] = uint8_t((somme[size_t(x) * 4 + k] + nb / 2) / nb);
            }
        }
        });
        flou(petit.data(), pl, ph, rayon / f);
        enParallele(h, size_t(l) * h, [&](int ya, int yb) {
        // retour à la taille : bilinéaire, d'abord entre les deux lignes voisines, puis le long de la ligne
        std::vector<int16_t> ligne(size_t(pl) * 4 + 4);
        const __m128i z = _mm_setzero_si128();
        for (int y = ya; y < yb; ++y) {
            const float fy = std::clamp((y + 0.5f) / f - 0.5f, 0.0f, float(ph - 1));
            const int y0 = int(fy), y1 = std::min(y0 + 1, ph - 1);
            const int ay = int((fy - y0) * 128 + 0.5f);
            const uint8_t *a = &petit[size_t(y0) * pl * 4], *b = &petit[size_t(y1) * pl * 4];
            for (int x = 0; x < pl * 4; ++x)
                ligne[size_t(x)] = int16_t(a[x] * (128 - ay) + b[x] * ay); // au plus 255 × 128 : tient en 16 bits signés
            for (int k = 0; k < 4; ++k)
                ligne[size_t(pl) * 4 + k] = ligne[size_t(pl - 1) * 4 + k];
            uint8_t *o = px + size_t(y) * l * 4;
            for (int x = 0; x < l; ++x, o += 4) {
                const float fx = std::clamp((x + 0.5f) / f - 0.5f, 0.0f, float(pl - 1));
                const int x0 = int(fx), ax = int((fx - x0) * 128 + 0.5f);
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i *>(&ligne[size_t(x0) * 4]));
                const __m128i w = _mm_set1_epi32((128 - ax) | (ax << 16));
                const __m128i m = _mm_srli_epi32(_mm_add_epi32(_mm_madd_epi16(_mm_unpacklo_epi16(v, _mm_srli_si128(v, 8)), w),
                                                               _mm_set1_epi32(8192)), 14);
                const int32_t r = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_packs_epi32(m, m), z));
                std::memcpy(o, &r, 4);
            }
        }
        });
        return;
    }
    // trois flous « boîte » de suite ≈ un flou gaussien
    const int r = std::max(1, int(std::lround(rayon / 1.7)));
    Brouillon tmp(size_t(l) * h * 4);
    for (int i = 0; i < 3; ++i)
        flouBoite(px, l, h, r, tmp);
}

void nettete(uint8_t *px, int l, int h, double force)
{
    if (force <= 0.001 || l < 3 || h < 3)
        return;
    Brouillon f(size_t(l) * h * 4), tmp(size_t(l) * h * 4);
    std::memcpy(f.data(), px, size_t(l) * h * 4);
    const int r = std::max(1, int(std::lround(h / 720.0)));
    flouBoite(f.data(), l, h, r, tmp);
    const int k = int(std::lround(force * 1.6 * 256));
    enParallele(h, size_t(l) * h, [&](int a, int b) {
        uint8_t *p = px + size_t(a) * l * 4;
        const uint8_t *q = f.data() + size_t(a) * l * 4;
        for (size_t i = size_t(b - a) * l; i; --i, p += 4, q += 4)
            for (int c = 0; c < 3; ++c) // la transparence ne change pas
                p[c] = uint8_t(std::clamp(p[c] + (((p[c] - q[c]) * k) >> 8), 0, 255));
    });
}

void vignette(uint8_t *px, int l, int h, double force)
{
    if (force <= 0.001)
        return;
    const double cx = l / 2.0, cy = h / 2.0, rayon = std::hypot(cx, cy);
    enParallele(h, size_t(l) * h, [&](int ya, int yb) {
    std::vector<uint16_t> facteur(static_cast<size_t>(l)); // une ligne à la fois
    for (int y = ya; y < yb; ++y) {
        const double dy = (y + 0.5 - cy) / rayon;
        for (int x = 0; x < (l + 1) / 2; ++x) { // la moitié droite est pareille
            const double dx = (x + 0.5 - cx) / rayon;
            const double d = std::sqrt(dx * dx + dy * dy); // 0 au centre, 1 dans les coins
            double t = std::clamp((d - 0.35) / 0.65, 0.0, 1.0);
            t = t * t * (3 - 2 * t);
            facteur[size_t(x)] = facteur[size_t(l - 1 - x)] = uint16_t(std::lround((1 - force * 0.85 * t) * 256));
        }
        uint8_t *p = px + size_t(y) * l * 4;
        for (int x = 0; x < l; ++x, p += 4)
            for (int k = 0; k < 3; ++k)
                p[k] = uint8_t((p[k] * facteur[size_t(x)]) >> 8);
    }
    });
}

void grain(uint8_t *px, int l, int h, double force, uint32_t graine)
{
    if (force <= 0.001)
        return;
    const int amplitude = int(std::lround(force * 48));
    // grain un peu plus gros que le pixel sur les grandes images (comme un film)
    const int pas = std::max(1, h / 1080);
    // un tirage à part pour chaque ligne de grains : les lignes se calculent en même temps, sur tous les cœurs
    enParallele((h + pas - 1) / pas, size_t(l) * h, [&](int a, int b) {
    for (int y = a * pas; y < b * pas; y += pas) {
        uint32_t g = (graine * 2654435761u) ^ (uint32_t(y + 1) * 2246822519u);
        g = (g ^ (g >> 15)) * 2654435769u;
        g = g ? g : 1;
        hasard(g);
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
    });
}

namespace {
template <class P>
void glitchDe(P *px, int l, int h, double force, uint32_t graine)
{
    if (force <= 0.001 || l < 8 || h < 8)
        return;
    uint32_t g = graine * 2246822519u + 7;
    hasard(g);
    // par moments seulement : plus la force est grande, plus c'est souvent et fort
    const double tirage = (hasard(g) % 1000) / 1000.0;
    const bool fort = tirage < 0.15 + 0.5 * force;
    const double k = fort ? force : force * 0.25;
    std::vector<P> ligne(size_t(l) * 4);
    // couleurs séparées : le rouge à gauche, le bleu à droite
    const int ecart = int(std::lround(k * h / 60.0));
    if (ecart > 0)
        for (int y = 0; y < h; ++y) {
            P *p = px + size_t(y) * l * 4;
            std::memcpy(ligne.data(), p, ligne.size() * sizeof(P));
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
            P *p = px + size_t(y) * l * 4;
            std::memcpy(ligne.data(), p, ligne.size() * sizeof(P));
            for (int x = 0; x < l; ++x)
                std::memcpy(p + size_t(x) * 4, ligne.data() + size_t(((x - dx) % l + l) % l) * 4, 3 * sizeof(P));
        }
    }
}
} // namespace
void glitch(uint8_t *px, int l, int h, double force, uint32_t graine) { glitchDe(px, l, h, force, graine); }
void glitch(float *px, int l, int h, double force, uint32_t graine) { glitchDe(px, l, h, force, graine); }

namespace {

// chrominance (Cb, Cr) d'une couleur, de -0,5 à 0,5 (BT.709)
inline void chroma(double r, double g, double b, double &cb, double &cr)
{
    const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    cb = (b - y) / 1.8556;
    cr = (r - y) / 1.5748;
}

template <class P>
P composante(double v) // 0 à 1 -> valeur de l'image
{
    if constexpr (std::is_same_v<P, float>)
        return float(v * 255);
    else
        return uint8_t(std::clamp(std::lround(v * 255), 0L, 255L));
}
inline uint8_t opacite(uint8_t v, double a) { return uint8_t(std::lround(v * a)); }
inline float opacite(float v, double a) { return float(v * a); }

inline double lisse(double a, double b, double x)
{
    if (b <= a)
        return x < a ? 0 : 1;
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

} // namespace

namespace {
template <class P>
void incrustationDe(P *px, int l, int h, uint32_t cle, double tolerance, double douceur, double debordement)
{
    double kb, kr;
    chroma(((cle >> 16) & 255) / 255.0, ((cle >> 8) & 255) / 255.0, (cle & 255) / 255.0, kb, kr);
    const double kn = std::hypot(kb, kr);
    if (kn < 0.02)
        return; // couleur grise : rien à enlever sans abîmer l'image
    const double ub = kb / kn, ur = kr / kn; // direction de la couleur du fond
    // distance (dans le plan des couleurs) en dessous de laquelle tout est transparent, puis passage doux
    const double d0 = kn * (0.15 + 0.75 * tolerance), d1 = d0 + kn * (0.02 + 0.8 * douceur);
    enParallele(h, size_t(l) * h, [&](int ya, int yb) {
    for (size_t i = size_t(ya) * l; i < size_t(yb) * l; ++i) {
        P *p = px + i * 4;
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
            p[0] = composante<P>(R);
            p[1] = composante<P>(G);
            p[2] = composante<P>(B);
        }
        p[3] = opacite(p[3], a);
    }
    });
}
} // namespace
void incrustation(uint8_t *px, int l, int h, uint32_t cle, double tolerance, double douceur, double debordement) { incrustationDe(px, l, h, cle, tolerance, douceur, debordement); }
void incrustation(float *px, int l, int h, uint32_t cle, double tolerance, double douceur, double debordement) { incrustationDe(px, l, h, cle, tolerance, douceur, debordement); }

namespace {
template <class P>
void masqueDe(P *px, int l, int h, int forme, double cx, double cy, double largeur, double hauteur, double douceur,
            bool inverse)
{
    if (forme <= 0 || l < 1 || h < 1)
        return;
    const double rx = std::max(0.5, largeur * l / 2), ry = std::max(0.5, hauteur * h / 2);
    const double x0 = cx * l, y0 = cy * h;
    const double bord = std::max(0.5, douceur * h * 0.25); // largeur du bord progressif, en pixels
    enParallele(h, size_t(l) * h, [&](int ya, int yb) {
    for (int y = ya; y < yb; ++y) {
        const double dy = y + 0.5 - y0;
        P *p = px + size_t(y) * l * 4;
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
                p[3] = opacite(p[3], a);
        }
    }
    });
}
} // namespace
void masque(uint8_t *px, int l, int h, int forme, double cx, double cy, double largeur, double hauteur, double douceur, bool inverse) { masqueDe(px, l, h, forme, cx, cy, largeur, hauteur, douceur, inverse); }
void masque(float *px, int l, int h, int forme, double cx, double cy, double largeur, double hauteur, double douceur, bool inverse) { masqueDe(px, l, h, forme, cx, cy, largeur, hauteur, douceur, inverse); }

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
    enParallele(nombre, size_t(nombre), [=](int debut, int fin) {
    uint8_t *o = dessous + size_t(debut) * 4;
    const uint8_t *d = dessus + size_t(debut) * 4;
    for (int i = debut; i < fin; ++i, o += 4, d += 4) {
        const int ab = d[3];
        if (ab == 0)
            continue;
        for (int c = 0; c < 3; ++c) {
            const int m = t[o[c] * 256 + d[c]];
            o[c] = uint8_t(o[c] + ((m - o[c]) * ab + 127) / 255);
        }
        o[3] = uint8_t(o[3] + ((255 - o[3]) * ab + 127) / 255);
    }
    });
}

// --- images « float » (vidéo HDR, voir image_calcul.h) : un pixel = 4 valeurs, calculées ensemble

namespace {
void boiteLigne(const float *src, float *dst, int n, int pasS, int r) // n pixels, pasS valeurs entre deux
{
    const __m128 inv = _mm_set1_ps(1.0f / (2 * r + 1));
    auto pixel = [&](int i) { return _mm_loadu_ps(src + size_t(std::clamp(i, 0, n - 1)) * pasS); };
    __m128 somme = _mm_setzero_ps();
    for (int i = -r; i <= r; ++i)
        somme = _mm_add_ps(somme, pixel(i));
    for (int i = 0; i < n; ++i) {
        _mm_storeu_ps(dst + size_t(i) * pasS, _mm_mul_ps(somme, inv));
        somme = _mm_add_ps(somme, _mm_sub_ps(pixel(i + r + 1), pixel(i - r)));
    }
}
void flouBoite(float *px, int l, int h, int r, std::vector<float> &tmp)
{
    if (r <= 0)
        return;
    const size_t pas = size_t(l) * 4;
    tmp.resize(pas * h);
    enParallele(h, size_t(l) * h, [&](int a, int b) {
        for (int y = a; y < b; ++y)
            boiteLigne(px + y * pas, tmp.data() + y * pas, l, 4, r);
    });
    // de haut en bas : toutes les colonnes d'un paquet avancent ensemble
    enParallele((l + 15) / 16, size_t(l) * h, [&](int a, int b) {
        const size_t d = size_t(a) * 64, n = std::min(pas, size_t(b) * 64) - d;
        std::vector<float> somme(n, 0.f);
        auto ligne = [&](int y) { return tmp.data() + size_t(std::clamp(y, 0, h - 1)) * pas + d; };
        for (int y = -r; y <= r; ++y) {
            const float *s = ligne(y);
            for (size_t i = 0; i < n; ++i)
                somme[i] += s[i];
        }
        const float inv = 1.0f / (2 * r + 1);
        for (int y = 0; y < h; ++y) {
            float *o = px + size_t(y) * pas + d;
            const float *entre = ligne(y + r + 1), *sort = ligne(y - r);
            for (size_t i = 0; i < n; ++i) {
                o[i] = somme[i] * inv;
                somme[i] += entre[i] - sort[i];
            }
        }
    });
}
} // namespace

void flou(float *px, int l, int h, double rayon)
{
    if (rayon < 0.5 || l < 2 || h < 2)
        return;
    const int f = std::clamp(int(rayon / 6), 1, 8); // mêmes étapes que l'image 8 bits
    if (f >= 2 && l / f >= 4 && h / f >= 4) {
        const int pl = (l + f - 1) / f, ph = (h + f - 1) / f;
        std::vector<float> petit(size_t(pl) * ph * 4);
        enParallele(ph, size_t(l) * h, [&](int ya, int yb) {
            for (int y = ya; y < yb; ++y)
                for (int x = 0; x < pl; ++x) {
                    const int j1 = std::min(h, y * f + f), i1 = std::min(l, x * f + f);
                    __m128 s = _mm_setzero_ps();
                    for (int j = y * f; j < j1; ++j)
                        for (int i = x * f; i < i1; ++i)
                            s = _mm_add_ps(s, _mm_loadu_ps(px + (size_t(j) * l + i) * 4));
                    _mm_storeu_ps(&petit[(size_t(y) * pl + x) * 4], _mm_mul_ps(s, _mm_set1_ps(1.0f / float((j1 - y * f) * (i1 - x * f)))));
                }
        });
        flou(petit.data(), pl, ph, rayon / f);
        enParallele(h, size_t(l) * h, [&](int ya, int yb) {
            auto entre = [](__m128 u, __m128 v, float t) { return _mm_add_ps(u, _mm_mul_ps(_mm_sub_ps(v, u), _mm_set1_ps(t))); };
            for (int y = ya; y < yb; ++y) {
                const float fy = std::clamp((y + 0.5f) / f - 0.5f, 0.0f, float(ph - 1));
                const int y0 = int(fy), y1 = std::min(y0 + 1, ph - 1);
                const float *a = &petit[size_t(y0) * pl * 4], *b = &petit[size_t(y1) * pl * 4];
                for (int x = 0; x < l; ++x) {
                    const float fx = std::clamp((x + 0.5f) / f - 0.5f, 0.0f, float(pl - 1));
                    const int x0 = int(fx), x1 = std::min(x0 + 1, pl - 1);
                    _mm_storeu_ps(px + (size_t(y) * l + x) * 4,
                                  entre(entre(_mm_loadu_ps(a + x0 * 4), _mm_loadu_ps(a + x1 * 4), fx - x0),
                                        entre(_mm_loadu_ps(b + x0 * 4), _mm_loadu_ps(b + x1 * 4), fx - x0), fy - y0));
                }
            }
        });
        return;
    }
    const int r = std::max(1, int(std::lround(rayon / 1.7)));
    std::vector<float> tmp;
    for (int i = 0; i < 3; ++i)
        flouBoite(px, l, h, r, tmp);
}

void nettete(float *px, int l, int h, double force)
{
    if (force <= 0.001 || l < 3 || h < 3)
        return;
    std::vector<float> f(px, px + size_t(l) * h * 4), tmp;
    flouBoite(f.data(), l, h, std::max(1, int(std::lround(h / 720.0))), tmp);
    const float k = float(force * 1.6);
    enParallele(h, size_t(l) * h, [&](int a, int b) {
        for (size_t i = size_t(a) * l * 4; i < size_t(b) * l * 4; i += 4)
            for (int c = 0; c < 3; ++c)
                px[i + c] = std::max(std::min(px[i + c], 0.f), px[i + c] + (px[i + c] - f[i + c]) * k); // jamais sous le noir
    });
}

void vignette(float *px, int l, int h, double force)
{
    if (force <= 0.001)
        return;
    const double cx = l / 2.0, cy = h / 2.0, rayon = std::hypot(cx, cy);
    enParallele(h, size_t(l) * h, [&](int ya, int yb) {
        for (int y = ya; y < yb; ++y)
            for (int x = 0; x < l; ++x) {
                double t = std::clamp((std::hypot(x + 0.5 - cx, y + 0.5 - cy) / rayon - 0.35) / 0.65, 0.0, 1.0);
                t = t * t * (3 - 2 * t);
                float *p = px + (size_t(y) * l + x) * 4;
                for (int k = 0; k < 3; ++k)
                    p[k] *= float(1 - force * 0.85 * t);
            }
    });
}

void grain(float *px, int l, int h, double force, uint32_t graine)
{
    if (force <= 0.001)
        return;
    const float amplitude = float(force * 48);
    const int pas = std::max(1, h / 1080);
    enParallele((h + pas - 1) / pas, size_t(l) * h, [&](int a, int b) {
        for (int y = a * pas; y < std::min(h, b * pas); y += pas) {
            uint32_t g = (graine * 2654435761u) ^ (uint32_t(y + 1) * 2246822519u); // les mêmes grains que l'aperçu
            g = (g ^ (g >> 15)) * 2654435769u;
            g = g ? g : 1;
            hasard(g);
            for (int x = 0; x < l; x += pas) {
                const float v = float(int((hasard(g) & 255) + (hasard(g) & 255)) - 255) * amplitude / 255;
                for (int yy = y; yy < std::min(h, y + pas); ++yy)
                    for (int xx = x; xx < std::min(l, x + pas); ++xx) {
                        float *p = px + (size_t(yy) * l + xx) * 4;
                        const float lu = (77 * p[0] + 150 * p[1] + 29 * p[2]) / 256; // pas de grain dans le noir pur
                        const float vv = v * std::clamp(lu, 0.f, 64.f) / 64;
                        for (int k = 0; k < 3; ++k)
                            p[k] = std::max(std::min(p[k], 0.f), p[k] + vv);
                    }
            }
        }
    });
}

void fusionner(float *dessous, const float *dessus, int nombre, int mode)
{
    mode = std::clamp(mode, 1, 9);
    enParallele(nombre, size_t(nombre), [=](int debut, int fin) {
        for (size_t i = size_t(debut) * 4; i < size_t(fin) * 4; i += 4) {
            const float ab = dessus[i + 3] / 255;
            if (ab <= 0)
                continue;
            for (int c = 0; c < 3; ++c) {
                // une composante négative (couleur plus vive que le BT.709) garde sa valeur là où le mode le permet
                const float sa = dessous[i + c] / 255, sb = dessus[i + c] / 255, a = std::max(0.f, sa), b = std::max(0.f, sb), na = std::min(0.f, sa);
                // modes de contraste : la lumière au-dessus du blanc (HDR) est mise de côté, puis rendue
                const float au = std::max(1.f, a), a1 = a / au, b1 = std::min(1.f, b);
                float r = b;
                switch (mode) {
                case 1: r = sa + b1 * std::max(0.f, 1 - a) + std::max(0.f, b - 1); break;
                case 2: r = sa + sb; break;
                case 3: r = sa * b; break;
                case 4: r = na + au * (a1 < 0.5f ? 2 * a1 * b1 : 1 - 2 * (1 - a1) * (1 - b1)); break;
                case 5: r = na + au * ((1 - 2 * b1) * a1 * a1 + 2 * b1 * a1); break;
                case 6: r = na + au * (b1 < 0.5f ? 2 * a1 * b1 : 1 - 2 * (1 - a1) * (1 - b1)); break;
                case 7: r = std::max(sa, sb); break;
                case 8: r = std::min(sa, sb); break;
                case 9: r = std::abs(a - b); break;
                }
                dessous[i + c] += (r * 255 - dessous[i + c]) * ab;
            }
            dessous[i + 3] += (255 - dessous[i + 3]) * ab;
        }
    });
}

} // namespace image
