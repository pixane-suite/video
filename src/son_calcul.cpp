#include "son_calcul.h"

#include <algorithm>
#include <cmath>

namespace son {

void fft(std::vector<std::complex<float>> &x, const std::vector<std::complex<float>> &tournants, bool inverse)
{
    const size_t n = x.size();
    // permutation des bits
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(x[i], x[j]);
    }
    for (size_t taille = 2; taille <= n; taille <<= 1) {
        const size_t pas = n / taille;
        for (size_t i = 0; i < n; i += taille)
            for (size_t k = 0; k < taille / 2; ++k) {
                std::complex<float> w = tournants[k * pas];
                if (inverse)
                    w = std::conj(w);
                const std::complex<float> a = x[i + k], b = x[i + k + taille / 2] * w;
                x[i + k] = a + b;
                x[i + k + taille / 2] = a - b;
            }
    }
    if (inverse)
        for (auto &v : x)
            v /= float(n);
}

void Debruiteur::regler(int force, int canaux)
{
    force = std::clamp(force, 1, 3);
    if (force == m_force && int(m_canaux.size()) == canaux)
        return;
    m_force = force;
    // force : combien on retire (alpha) et ce qu'on laisse au minimum (plancher : évite le son « sous l'eau »)
    m_alpha = force == 1 ? 1.2 : force == 2 ? 1.8 : 2.6;
    m_plancher = force == 1 ? 0.35 : force == 2 ? 0.18 : 0.08;
    if (m_fenetre.empty()) {
        m_fenetre.resize(N);
        for (int i = 0; i < N; ++i) // racine de Hann : analyse et synthèse
            m_fenetre[size_t(i)] = float(std::sqrt(0.5 - 0.5 * std::cos(2 * 3.14159265358979 * i / N)));
        m_tournants.resize(N / 2);
        for (int k = 0; k < N / 2; ++k)
            m_tournants[size_t(k)] = std::polar(1.0f, float(-2 * 3.14159265358979 * k / N));
        m_fft.resize(N);
    }
    m_canaux.assign(size_t(std::max(1, canaux)), Canal{});
    for (Canal &c : m_canaux) {
        c.entree.assign(N, 0);
        c.sortie.assign(N, 0);
        c.lisse.assign(N / 2 + 1, 0);
        c.bruit.assign(N / 2 + 1, 0);
        c.gain.assign(N / 2 + 1, 1);
    }
}

void Debruiteur::reprendre()
{
    for (Canal &c : m_canaux) {
        std::fill(c.entree.begin(), c.entree.end(), 0.0f);
        std::fill(c.sortie.begin(), c.sortie.end(), 0.0f);
        c.attente.clear();
        c.fifo.clear();
        c.lu = 0;
    }
}

void Debruiteur::bloc(Canal &c)
{
    for (int i = 0; i < N; ++i)
        m_fft[size_t(i)] = c.entree[size_t(i)] * m_fenetre[size_t(i)];
    fft(m_fft, m_tournants, false);
    // la puissance de chaque bande, lissée ; le bruit suit le plus bas niveau (descend vite, remonte lentement :
    // environ 3 dB par seconde, pour suivre un bruit qui change sans prendre la voix pour du bruit)
    // au début, le bruit part de très bas et monte vite (20 dB par seconde pendant 3 s) : la voix du début n'est pas
    // prise pour du bruit
    const float montee = c.vus < 1125 ? 1.0124f : 1.0018f;
    for (int k = 0; k <= N / 2; ++k) {
        const float p = std::norm(m_fft[size_t(k)]);
        float &l = c.lisse[size_t(k)];
        l = c.vus == 0 ? p : 0.7f * l + 0.3f * p;
        float &b = c.bruit[size_t(k)];
        if (c.vus == 0)
            b = std::min(l, 1e-6f);
        else if (l < b)
            b = 0.85f * b + 0.15f * l;
        else
            b *= montee;
        double g = l > 1e-20f ? 1 - m_alpha * b / l : m_plancher;
        g = std::max(g, m_plancher);
        float &gs = c.gain[size_t(k)];
        gs = 0.5f * gs + 0.5f * float(g); // gain lissé dans le temps : pas de « bulles » de bruit
        m_fft[size_t(k)] *= gs;
        if (k > 0 && k < N / 2)
            m_fft[size_t(N - k)] = std::conj(m_fft[size_t(k)]);
    }
    ++c.vus;
    fft(m_fft, m_tournants, true);
    // addition des blocs qui se recouvrent (Hann au carré, recouvrement de 3/4 : la somme vaut 2)
    for (int i = 0; i < N; ++i)
        c.sortie[size_t(i)] += m_fft[size_t(i)].real() * m_fenetre[size_t(i)] * 0.5f;
    c.fifo.insert(c.fifo.end(), c.sortie.begin(), c.sortie.begin() + PAS);
    std::move(c.sortie.begin() + PAS, c.sortie.end(), c.sortie.begin());
    std::fill(c.sortie.end() - PAS, c.sortie.end(), 0.0f);
}

void Debruiteur::traiter(float *s, int n, int canaux)
{
    if (canaux != int(m_canaux.size()))
        regler(m_force > 0 ? m_force : 2, canaux);
    for (int k = 0; k < canaux; ++k) {
        Canal &c = m_canaux[size_t(k)];
        for (int i = 0; i < n; ++i) {
            c.attente.push_back(s[i * canaux + k]);
            if (int(c.attente.size()) == PAS) {
                std::move(c.entree.begin() + PAS, c.entree.end(), c.entree.begin());
                std::copy(c.attente.begin(), c.attente.end(), c.entree.end() - PAS);
                c.attente.clear();
                bloc(c);
            }
            // sortie retardée : ce qui est prêt, sinon du silence (tout début)
            float v = 0;
            if (c.lu < c.fifo.size())
                v = c.fifo[c.lu++];
            s[i * canaux + k] = v;
        }
        if (c.lu > 4096) { // la file ne grandit pas sans fin
            c.fifo.erase(c.fifo.begin(), c.fifo.begin() + std::ptrdiff_t(c.lu));
            c.lu = 0;
        }
    }
}

const double Egaliseur::FREQUENCES[Egaliseur::BANDES] = {80, 250, 1000, 4000, 12000};

void Egaliseur::regler(const double gains[BANDES], int compresseur, int frequence, int canaux)
{
    bool pareil = compresseur == m_compresseur && frequence == m_frequence && canaux == m_canaux;
    for (int b = 0; b < BANDES; ++b)
        pareil = pareil && gains[b] == m_gains[b];
    if (pareil)
        return;
    const bool garderEtats = frequence == m_frequence && canaux == m_canaux;
    m_compresseur = std::clamp(compresseur, 0, 3);
    m_frequence = std::max(8000, frequence);
    m_canaux = std::max(1, canaux);
    const double fs = m_frequence;
    for (int b = 0; b < BANDES; ++b) {
        m_gains[b] = gains[b];
        m_actifs[b] = std::abs(gains[b]) > 0.05;
        // filtres du « cookbook » de R. Bristow-Johnson : plateau en bas et en haut, cloche au milieu
        const double A = std::pow(10.0, gains[b] / 40), f = std::min(FREQUENCES[b], fs * 0.45);
        const double w = 2 * 3.14159265358979 * f / fs, cw = std::cos(w), sw = std::sin(w);
        Biquad q;
        double a0;
        if (b == 0 || b == BANDES - 1) {
            const double al = sw / 2 * std::sqrt(2.0), r = 2 * std::sqrt(A) * al;
            if (b == 0) {
                q.b0 = A * ((A + 1) - (A - 1) * cw + r);
                q.b1 = 2 * A * ((A - 1) - (A + 1) * cw);
                q.b2 = A * ((A + 1) - (A - 1) * cw - r);
                a0 = (A + 1) + (A - 1) * cw + r;
                q.a1 = -2 * ((A - 1) + (A + 1) * cw);
                q.a2 = (A + 1) + (A - 1) * cw - r;
            } else {
                q.b0 = A * ((A + 1) + (A - 1) * cw + r);
                q.b1 = -2 * A * ((A - 1) + (A + 1) * cw);
                q.b2 = A * ((A + 1) + (A - 1) * cw - r);
                a0 = (A + 1) - (A - 1) * cw + r;
                q.a1 = 2 * ((A - 1) - (A + 1) * cw);
                q.a2 = (A + 1) - (A - 1) * cw - r;
            }
        } else {
            const double al = sw / (2 * 1.0); // largeur : Q = 1
            q.b0 = 1 + al * A;
            q.b1 = -2 * cw;
            q.b2 = 1 - al * A;
            a0 = 1 + al / A;
            q.a1 = -2 * cw;
            q.a2 = 1 - al / A;
        }
        q.b0 /= a0;
        q.b1 /= a0;
        q.b2 /= a0;
        q.a1 /= a0;
        q.a2 /= a0;
        m_filtres[b] = q;
    }
    if (!garderEtats)
        m_etats.assign(size_t(BANDES) * 2 * m_canaux, 0.0);
    // compresseur : seuil (dB), rapport, rattrapage (le volume moyen reste à peu près le même)
    static const double seuils[4] = {0, -18, -22, -26}, rapports[4] = {1, 2, 3, 5};
    m_seuil = seuils[m_compresseur];
    m_rapport = rapports[m_compresseur];
    m_rattrapage = std::pow(10.0, (-m_seuil * (1 - 1 / m_rapport) * 0.5) / 20);
    m_attaque = std::exp(-1.0 / (0.010 * fs));
    m_relache = std::exp(-1.0 / (0.150 * fs));
}

void Egaliseur::reprendre()
{
    std::fill(m_etats.begin(), m_etats.end(), 0.0);
    m_enveloppe = 0;
}

void Egaliseur::traiter(float *s, int n, int canaux)
{
    if (canaux != m_canaux || m_etats.empty())
        return;
    // égaliseur : chaque bande active, forme « transposée directe II »
    for (int b = 0; b < BANDES; ++b) {
        if (!m_actifs[b])
            continue;
        const Biquad &q = m_filtres[b];
        for (int c = 0; c < canaux; ++c) {
            double &z1 = m_etats[(size_t(b) * canaux + c) * 2], &z2 = m_etats[(size_t(b) * canaux + c) * 2 + 1];
            for (int i = 0; i < n; ++i) {
                float &x = s[size_t(i) * canaux + c];
                const double y = q.b0 * x + z1;
                z1 = q.b1 * x - q.a1 * y + z2;
                z2 = q.b2 * x - q.a2 * y;
                x = float(y);
            }
        }
    }
    bool monte = m_compresseur > 0;
    for (int b = 0; b < BANDES; ++b)
        monte = monte || m_gains[b] > 0.05;
    if (!monte)
        return;
    for (int i = 0; i < n; ++i) {
        float *e = s + size_t(i) * canaux;
        double gain = 1;
        if (m_compresseur > 0) {
            double crete = 0;
            for (int c = 0; c < canaux; ++c)
                crete = std::max(crete, double(std::abs(e[c])));
            const double k = crete > m_enveloppe ? m_attaque : m_relache;
            m_enveloppe = crete + k * (m_enveloppe - crete);
            const double db = 20 * std::log10(std::max(m_enveloppe, 1e-9));
            const double au = db - m_seuil;
            gain = (au > 0 ? std::pow(10.0, -au * (1 - 1 / m_rapport) / 20) : 1.0) * m_rattrapage;
        }
        for (int c = 0; c < canaux; ++c) {
            double v = e[c] * gain;
            // limiteur doux au-dessus de 0,9 : pas de craquement si le son est monté
            if (std::abs(v) > 0.9)
                v = std::copysign(0.9 + 0.1 * std::tanh((std::abs(v) - 0.9) / 0.1), v);
            e[c] = float(v);
        }
    }
}

void Resonance::regler(int frequence, int canaux)
{
    if (frequence == m_frequence && canaux == int(m_canaux.size()))
        return;
    m_frequence = std::max(8000, frequence);
    m_canaux.assign(size_t(std::max(1, canaux)), {});
    static const double peignes[PEIGNES] = {0.0253, 0.0269, 0.0290, 0.0307, 0.0322, 0.0338, 0.0353, 0.0367};
    static const double passe[PASSE_TOUT] = {0.0126, 0.0100, 0.0077, 0.0051};
    double puissance = 0;
    for (size_t c = 0; c < m_canaux.size(); ++c)
        for (int k = 0; k < PEIGNES; ++k) {
            Ligne &l = m_canaux[c].peignes[k];
            const double d = peignes[k] + 0.00052 * double(c); // chaque côté un peu différent : écho large
            l.tampon.assign(size_t(std::max(1.0, d * m_frequence)), 0.0f);
            l.gain = float(std::pow(10.0, -3 * d / 1.6)); // -60 dB en 1,6 s
            if (c == 0)
                puissance += 1 / (1 - double(l.gain) * l.gain);
        }
    for (size_t c = 0; c < m_canaux.size(); ++c)
        for (int k = 0; k < PASSE_TOUT; ++k) {
            Ligne &l = m_canaux[c].passeTout[k];
            l.tampon.assign(size_t(std::max(1.0, (passe[k] + 0.00052 * double(c)) * m_frequence)), 0.0f);
            l.gain = 0.5f;
        }
    m_niveau = 1 / std::sqrt(puissance); // l'écho d'un son continu a le niveau de ce son
}

void Resonance::reprendre()
{
    for (Canal &c : m_canaux) {
        for (Ligne &l : c.peignes)
            std::fill(l.tampon.begin(), l.tampon.end(), 0.0f);
        for (Ligne &l : c.passeTout)
            std::fill(l.tampon.begin(), l.tampon.end(), 0.0f);
        c.bas = c.haut = c.haut2 = 0;
    }
}

void Resonance::traiter(float *s, int n, int canaux, double t0, double montee, double fin, double force)
{
    if (canaux != int(m_canaux.size()))
        return;
    const double pi2 = 6.283185307179586;
    const double aBas = 1 - std::exp(-pi2 * 180 / m_frequence), aHaut = 1 - std::exp(-pi2 * 4500 / m_frequence);
    auto lisse = [](double u) {
        u = std::clamp(u, 0.0, 1.0);
        return u * u * (3 - 2 * u);
    };
    for (int i = 0; i < n; ++i) {
        const double t = t0 + double(i) / m_frequence;
        const double g = force * 1.2 * m_niveau * std::clamp((t - montee) / 2.5, 0.0, 1.0) * lisse((fin - t) / 0.9);
        for (int k = 0; k < canaux; ++k) {
            Canal &c = m_canaux[size_t(k)];
            const double x = s[i * canaux + k];
            c.bas += aBas * (x - c.bas);
            c.haut += aHaut * (x - c.bas - c.haut);
            c.haut2 += aHaut * (c.haut - c.haut2);
            float somme = 0;
            for (Ligne &l : c.peignes) {
                const float y = l.tampon[l.i];
                l.tampon[l.i] = float(c.haut2) + y * l.gain + 1e-20f;
                l.i = l.i + 1 == l.tampon.size() ? 0 : l.i + 1;
                somme += y;
            }
            for (Ligne &l : c.passeTout) {
                const float y = l.tampon[l.i], v = somme + l.gain * y;
                l.tampon[l.i] = v;
                l.i = l.i + 1 == l.tampon.size() ? 0 : l.i + 1;
                somme = y - l.gain * v;
            }
            s[i * canaux + k] = float(x + g * somme);
        }
    }
}

} // namespace son
