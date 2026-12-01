// Logo en relief des titres, avec plusieurs arrivées et plusieurs effets autour de lui. Arrivée « relief » : n'importe quel logo à fond transparent est empilé en couches (sa tranche),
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
    QString arrivee;      // relief (vide), pirouette, bascule, rebond, roulade, morceaux, trace
    double opaciteLisere = 1; // réglé par dessiner : transparence du liseré (les effets gardent sa couleur, pleine)
    QString effet;        // particules (vide), onde, etincelles, confettis, rayons, poussiere, reflet, aucun
};

// « f » : 0 = avant l'arrivée, 47 et plus = de face, immobile. La sortie est l'entrée jouée à l'envers.
void dessiner(QPainter &p, const Reglages &r, double f);

} // namespace logo3d
