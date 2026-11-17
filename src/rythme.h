// Rythme d'une musique : tempo (battements par minute) et instants des temps, pour poser des marqueurs et caler les
// coupes sur la musique. Méthode de D. Ellis (2007) : force des attaques (flux spectral), tempo par
// autocorrélation, puis suivi des temps par programmation dynamique. Tout est calculé sur cet ordinateur.
#pragma once

#include <QString>
#include <QVector>

#include <atomic>
#include <functional>

namespace rythme {

struct Resultat {
    bool valide = false;
    double bpm = 0;
    QVector<double> temps;   // secondes du fichier, un par temps
    int premierDuTemps = 0;  // indice (0 à 3) du premier temps fort probable (début des mesures à 4 temps)
};

constexpr int PAR_SECONDE = 100; // résolution de l'analyse (10 ms)

// Attaques : une valeur par 1/100 s, à partir d'échantillons mono à « frequence » Hz.
QVector<float> attaques(const QVector<float> &mono, int frequence);
// Tempo et temps à partir des attaques ; « energie » (une valeur par 1/100 s, facultative) sert à trouver les
// temps forts (sinon : les attaques).
Resultat suivre(const QVector<float> &attaques, const QVector<float> &energie = {});
// Lit le son du fichier (de « debut » à « fin » secondes ; fin <= 0 : jusqu'au bout) et l'analyse.
// « avance » (0 à 100) peut renvoyer false pour arrêter.
Resultat analyser(const QString &chemin, double debut = 0, double fin = 0,
                  const std::function<bool(int)> &avance = {});

} // namespace rythme
