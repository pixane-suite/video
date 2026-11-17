// Volume perçu d'un son selon la norme EBU R128 (libebur128, licence MIT) : « sonie » intégrée en LUFS, et crête.
// Sert à « Égaliser le volume » : chaque clip de son est réglé pour avoir le même volume perçu (par exemple
// -14 LUFS, la valeur de YouTube et des réseaux sociaux).
#pragma once

#include <QString>

#include <atomic>
#include <functional>

namespace sonie {

struct Mesure {
    bool ok = false;
    double lufs = 0;   // volume perçu (sonie intégrée)
    double crete = 0;  // échantillon le plus fort, en dB (0 = maximum)
};

// Mesure les images « debut » à « fin » (comprises) du fichier, comptées à ips_num / ips_den images par seconde.
// « avancement » reçoit 0 à 1 ; « arret » interrompt (résultat non ok).
Mesure mesurer(const QString &chemin, int debut, int fin, int ipsNum, int ipsDen, const std::atomic_bool &arret,
               const std::function<void(double)> &avancement = {});

// Cibles proposées (LUFS, nom montré).
struct Cible {
    double lufs;
    QString nom;
};
QList<Cible> cibles();

// Gain (dB) à donner au clip pour atteindre la cible sans dépasser -1 dB de crête ; « limite » : vrai si la crête
// a empêché d'atteindre la cible.
double gainPour(const Mesure &m, double cible, bool *limite = nullptr);

} // namespace sonie
