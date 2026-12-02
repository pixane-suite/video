// Traitements du son sans Qt (filtres MLT pixane_debruit, pixane_egaliseur, pixane_compresseur) : utilisés par le
// logiciel et par pixane-export.
#pragma once

#include <complex>
#include <vector>

namespace son {

// Réduction du bruit de fond (souffle, ronflement, ventilateur) : le bruit est mesuré en continu dans chaque bande de
// fréquences (là où le son est le plus faible), puis retiré. Retard : environ 10 ms.
class Debruiteur
{
public:
    void regler(int force, int canaux);      // force 1 (un peu) à 3 (beaucoup)
    void traiter(float *s, int n, int canaux); // échantillons entrelacés, modifiés sur place
    void reprendre();                        // après un saut dans le montage : les tampons repartent de zéro

private:
    static constexpr int N = 512, PAS = 128;
    struct Canal {
        std::vector<float> entree, sortie, attente, fifo;
        std::vector<float> lisse, bruit, gain;
        size_t lu = 0;   // échantillons de « fifo » déjà rendus
        int vus = 0;     // blocs traités (le bruit est appris sur les premiers)
    };
    void bloc(Canal &c);
    std::vector<Canal> m_canaux;
    std::vector<float> m_fenetre;
    std::vector<std::complex<float>> m_tournants, m_fft;
    double m_alpha = 1.8, m_plancher = 0.18;
    int m_force = 0;
};

// Transformée de Fourier (taille puissance de 2), sur place ; inverse : divisée par n.
void fft(std::vector<std::complex<float>> &x, const std::vector<std::complex<float>> &tournants, bool inverse);

} // namespace son
