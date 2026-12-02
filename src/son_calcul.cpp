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

} // namespace son
