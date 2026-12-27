#include "rythme.h"
#include "pistes_son.h"

#include "audio_mlt.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>
#include <numeric>

namespace rythme {

namespace {
constexpr double PI = 3.14159265358979323846;

// FFT radix 2, en place (taille puissance de 2)
void fft(std::vector<std::complex<float>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * PI / double(len);
        const std::complex<float> wl(float(std::cos(ang)), float(std::sin(ang)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}
} // namespace

QVector<float> attaques(const QVector<float> &mono, int frequence)
{
    // fenêtres de ~46 ms toutes les 10 ms ; flux spectral (hausses du spectre en décibels), bandes jusqu'à 8 kHz
    const int pas = std::max(1, frequence / PAR_SECONDE);
    int taille = 1;
    while (taille < frequence * 46 / 1000)
        taille <<= 1;
    const int n = int(mono.size()) / pas;
    QVector<float> o(n, 0.0f);
    if (n < 2)
        return o;
    std::vector<float> hann(taille);
    for (int i = 0; i < taille; ++i)
        hann[i] = float(0.5 - 0.5 * std::cos(2 * PI * i / taille));
    const int bins = std::min(taille / 2, int(8000.0 * taille / frequence));
    std::vector<float> avant(bins, 0.0f), db(bins);
    std::vector<std::complex<float>> buf(taille);
    for (int f = 0; f < n; ++f) {
        const int centre = f * pas;
        for (int i = 0; i < taille; ++i) {
            const int k = centre - taille + pas + i; // fenêtre qui finit à cet instant : pas d'avance
            buf[i] = (k >= 0 && k < mono.size()) ? mono[k] * hann[i] : 0.0f;
        }
        fft(buf);
        float flux = 0;
        for (int b = 1; b < bins; ++b) {
            db[b] = 20.0f * std::log10(std::max(1e-6f, std::abs(buf[b])));
            if (f > 0)
                flux += std::max(0.0f, db[b] - avant[b]);
        }
        std::copy(db.begin(), db.end(), avant.begin());
        o[f] = flux / bins;
    }
    // sans la moyenne glissante (1 s) ; écart type 1
    QVector<float> r(n);
    const int demi = PAR_SECONDE / 2;
    double somme = 0;
    std::vector<double> cumul(n + 1, 0.0);
    for (int i = 0; i < n; ++i)
        cumul[i + 1] = cumul[i] + o[i];
    for (int i = 0; i < n; ++i) {
        const int a = std::max(0, i - demi), b = std::min(n, i + demi + 1);
        r[i] = std::max(0.0f, o[i] - float((cumul[b] - cumul[a]) / (b - a)));
        somme += double(r[i]) * r[i];
    }
    const float ecart = float(std::sqrt(somme / n));
    if (ecart > 0)
        for (float &v : r)
            v /= ecart;
    return r;
}

Resultat suivre(const QVector<float> &o, const QVector<float> &energie)
{
    Resultat res;
    const int n = int(o.size());
    if (n < PAR_SECONDE * 3)
        return res;
    // tempo : autocorrélation des attaques, pondérée autour de 120 bpm (log-gaussienne, comme Ellis)
    const int lagMin = PAR_SECONDE * 60 / 200, lagMax = PAR_SECONDE * 60 / 50;
    std::vector<double> ac(lagMax + 2, 0.0);
    for (int lag = lagMin - 1; lag <= lagMax + 1; ++lag) {
        double s = 0;
        for (int i = lag; i < n; ++i)
            s += double(o[i]) * o[i - lag];
        ac[lag] = s / (n - lag);
    }
    auto poids = [](double lag) {
        const double bpm = 60.0 * PAR_SECONDE / lag;
        const double x = std::log2(bpm / 120.0) / 1.0;
        return std::exp(-0.5 * x * x);
    };
    // un pic d'autocorrélation renforcé par ses multiples (tempo et demi-tempo)
    int meilleur = lagMin;
    double maxi = -1;
    for (int lag = lagMin; lag <= lagMax; ++lag) {
        double s = ac[lag];
        if (2 * lag <= lagMax + 1)
            s += 0.5 * ac[2 * lag];
        const double v = s * poids(lag);
        if (v > maxi) {
            maxi = v;
            meilleur = lag;
        }
    }
    if (maxi <= 0)
        return res;
    // tempo très rapide (contretemps marqués : reggaeton, house…) et demi-tempo bien présent : on garde le
    // demi-tempo, plus utile pour couper en rythme
    if (60.0 * PAR_SECONDE / meilleur > 150 && 2 * meilleur + 1 <= lagMax + 1 && ac[2 * meilleur] > 0.4 * ac[meilleur])
        meilleur *= 2;
    // période affinée (parabole sur trois points)
    double periode = meilleur;
    {
        const double a = ac[meilleur - 1], b = ac[meilleur], c = ac[meilleur + 1];
        const double d = a - 2 * b + c;
        if (d < 0)
            periode += std::clamp(0.5 * (a - c) / d, -0.5, 0.5);
    }
    res.bpm = 60.0 * PAR_SECONDE / periode;

    // suivi des temps (programmation dynamique) : C(t) = O(t) + max (C(τ) - α log²((t-τ)/P))
    constexpr double alpha = 100.0;
    std::vector<double> c(n);
    std::vector<int> prec(n, -1);
    for (int t = 0; t < n; ++t) {
        double best = 0;
        int arg = -1;
        const int a = t - int(std::round(2 * periode)), b = t - int(std::round(periode / 2));
        for (int tau = std::max(0, a); tau <= b; ++tau) {
            const double l = std::log((t - tau) / periode);
            const double v = c[tau] - alpha * l * l;
            if (arg < 0 || v > best) {
                best = v;
                arg = tau;
            }
        }
        c[t] = o[t] + (arg >= 0 ? best : 0);
        prec[t] = arg;
    }
    // départ : le meilleur score dans la dernière période
    int t = n - 1;
    double fin = -1e300;
    for (int i = std::max(0, n - int(std::round(periode))); i < n; ++i)
        if (c[i] > fin) {
            fin = c[i];
            t = i;
        }
    QVector<double> temps;
    while (t >= 0) {
        temps.prepend(double(t) / PAR_SECONDE);
        t = prec[t];
    }
    // temps fort : la phase (sur 4) où le son est le plus fort juste après le temps
    const QVector<float> &force = energie.size() == n ? energie : o;
    auto forceA = [&](double t) {
        const int c = int(std::lround(t * PAR_SECONDE));
        float m = 0;
        for (int k = std::max(0, c - 2); k <= std::min(n - 1, c + 5); ++k)
            m = std::max(m, force[k]);
        return double(m);
    };
    double fort = -1;
    for (int phase = 0; phase < 4; ++phase) {
        double s = 0;
        int nb = 0;
        for (int i = phase; i < temps.size(); i += 4, ++nb)
            s += forceA(temps[i]);
        s /= std::max(1, nb);
        if (s > fort) {
            fort = s;
            res.premierDuTemps = phase;
        }
    }
    res.temps = temps;
    res.valide = temps.size() >= 2;
    return res;
}

Resultat analyser(const QString &chemin, double debut, double fin, const std::function<bool(int)> &avance)
{
    // le son, par tranches de 1/100 s (comme les formes d'onde), mis en mono et ramené à 12 kHz
    Mlt::Profile profil;
    profil.set_frame_rate(PAR_SECONDE, 1);
    profil.set_width(16);
    profil.set_height(16);
    Mlt::Producer p(profil, "avformat", pistesson::fichier(chemin).toUtf8().constData());
    pistesson::choisir(p, pistesson::piste(chemin));
    if (!p.is_valid() || p.get_int("audio_index") < 0)
        return {};
    p.set("video_index", -1);
    const int total = p.get_length();
    const int i0 = std::clamp(int(debut * PAR_SECONDE), 0, std::max(0, total - 1));
    const int i1 = fin > 0 ? std::clamp(int(fin * PAR_SECONDE), i0 + 1, total) : total;
    constexpr int FREQUENCE = 48000, REDUCTION = 4;
    QVector<float> mono;
    mono.reserve((i1 - i0) * FREQUENCE / PAR_SECONDE / REDUCTION + 16);
    float accu = 0;
    int nAccu = 0, frequenceReelle = 0;
    std::vector<float> s;
    for (int i = i0; i < i1; ++i) {
        if (avance && (i - i0) % 200 == 0 && !avance(int(80.0 * (i - i0) / std::max(1, i1 - i0))))
            return {};
        p.seek(i);
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        if (!f)
            break;
        // le lecteur rend le son dans son format et à sa fréquence d'origine (pas de conversion ici)
        int frequence = frequenceReelle > 0 ? frequenceReelle : FREQUENCE, canaux = 2;
        int echantillons = mlt_audio_calculate_frame_samples(PAR_SECONDE, frequence, i);
        if (!sonEnFlottants(*f, frequence, canaux, echantillons, s)) {
            for (int k = 0; k < echantillons / REDUCTION; ++k)
                mono << 0.0f;
            continue;
        }
        if (frequenceReelle <= 0)
            frequenceReelle = frequence;
        for (int k = 0; k < echantillons; ++k) {
            float v = 0;
            for (int ca = 0; ca < canaux; ++ca)
                v += s[size_t(k) * canaux + ca];
            accu += v / canaux;
            if (++nAccu == REDUCTION) {
                mono << accu / REDUCTION;
                accu = 0;
                nAccu = 0;
            }
        }
    }
    if (avance && !avance(85))
        return {};
    const int frequenceMono = (frequenceReelle > 0 ? frequenceReelle : FREQUENCE) / REDUCTION;
    const QVector<float> att = attaques(mono, frequenceMono);
    // énergie (moyenne des carrés) par 1/100 s
    QVector<float> energie(att.size(), 0.0f);
    const int pas = std::max(1, frequenceMono / PAR_SECONDE);
    for (int k = 0; k < energie.size(); ++k) {
        double e = 0;
        for (int j = k * pas; j < std::min<int>(int(mono.size()), (k + 1) * pas); ++j)
            e += double(mono[j]) * mono[j];
        energie[k] = float(e / pas);
    }
    Resultat r = suivre(att, energie);
    for (double &t : r.temps)
        t += double(i0) / PAR_SECONDE;
    if (avance)
        avance(100);
    return r;
}

} // namespace rythme
