// Logo en relief du bandeau artiste et titre : n'importe quel logo à fond transparent est empilé en couches (sa tranche),
// posé à plat, puis la caméra monte au-dessus de lui jusqu'à le voir de face ; particules et trait autour du logo.
// Dessiné avec Qt seulement. Mesures pour une image de 1080 lignes, temps en 25es de seconde.
#pragma once

#include <QByteArray>
#include <QColor>
#include <QPainter>
#include <QSizeF>

namespace logo3d {

struct Reglages {
    QByteArray logo;      // image (PNG)
    QColor tranche, lisere, particules;
    QSizeF zone;          // place du logo vu de face
    QPointF centre;
    double k = 1;         // pixels de l'image pour une unité de « zone »
};

// « f » : 0 = avant l'arrivée, 47 et plus = de face, immobile. La sortie est l'entrée jouée à l'envers.
void dessiner(QPainter &p, const Reglages &r, double f);

} // namespace logo3d
