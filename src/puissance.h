// Puissance laissée à l'IA : minimum, normal, maximum. Un seul choix pour toute la Suite Pixane, dans un petit fichier du
// dossier commun (%LOCALAPPDATA%\Pixane\moteur\puissance) : le gardien du moteur commun l'applique au moteur
// (ressources/gardien_moteur.py), et Pixane Video à son propre programme de calcul (pixane-ia.exe).
#pragma once

#include <QString>

namespace puissance {
QString choix();                     // « auto », « minimum », « normal », « maximum »
void regler(const QString &niveau);  // appliqué tout de suite, même pendant un calcul
QString conseille();                 // niveau de « auto » sur cet ordinateur (même règle que le gardien)
void demarrer();                     // surveille les pixane-ia lancés par ce programme, jusqu'à sa fermeture
}
