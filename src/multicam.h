// Multicaméra : calage de plusieurs prises d'un même moment grâce à leur son (les applaudissements, la musique, les
// voix sont entendus par toutes les caméras). Le calcul se fait sur les crêtes du son (Ondes, 100 valeurs par
// seconde) : on cherche le décalage où les attaques (montées brusques du son) des deux prises se superposent le mieux
// (corrélation par transformée de Fourier, donc rapide même pour des heures).
#pragma once

#include <QByteArray>

namespace multicam {

struct Calage {
    int decalage = 0;       // en 1/100 s : la prise commence « decalage » après la référence (négatif : avant)
    double confiance = 0;   // hauteur du meilleur accord par rapport aux autres (> 6 : sûr)
    bool sur() const { return confiance >= 6; }
};

// pics : crêtes de Ondes::pics (100 par seconde)
Calage caler(const QByteArray &reference, const QByteArray &prise);

} // namespace multicam
