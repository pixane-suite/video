// Textes animés lettre par lettre (arrivées) et effets sur le texte en place. Sert aux titres simples, aux modèles de
// titres et au bandeau artiste et titre. Dessiné avec Qt seulement.
#pragma once

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPointF>
#include <QString>
#include <QVector>

namespace texteanime {

struct Ligne {
    QString texte;
    QFont police;
    QPointF place;     // début de la ligne de base
    double echelle = 1; // taille dessinée / taille de la police
};

struct Style {
    QColor couleur = Qt::white, couleurEffet = QColor(0x4F, 0x7C, 0xFF);
    double ombreDouce = 0;   // décalage de l'ombre (titres simples), 0 = aucune
    double bordSombre = 0;   // épaisseur du bord sombre (modèles), 0 = aucun
    QColor couleurBord = QColor(0, 0, 0, 170);
    double contour = 0;      // épaisseur du contour, 0 = aucun
    QColor couleurContour = Qt::black;
};

struct Anim {
    QString arrivee;   // monte, tombe, pivote, lettres, vague, machine, flou, eparpille, decode, mots, contour (vide : aucune)
    double a = 1;      // avancement de l'arrivée (0 à 1 ; la sortie : de 1 à 0)
    QString effet;     // reflet, lueur, degrade, souligne, relief, neon, neon_deux, neon_cadre (vide : aucun)
    double phase = 0;  // voir phase()
    double force = 1;  // l'effet s'en va à la sortie (1 à 0)
};

bool separable(const QString &texte); // les lettres peuvent être dessinées une par une (pas l'arabe, l'hindi…)
bool estArrivee(const QString &genre); // une arrivée lettre par lettre (et pas une animation du bloc entier)

constexpr double SECONDES_ARRIVEE = 1.3, SECONDES_SORTIE = 1.0;

// Où en est un effet à l'image « i » d'un clip dont le texte est arrivé à l'image « i0 » : deux images de même phase sont
// identiques (elles ne sont dessinées qu'une fois).
double phase(const QString &effet, int i, int i0, double ips);

void dessiner(QPainter &p, const QVector<Ligne> &lignes, const Style &style, const Anim &anim);

// Lumière douce autour d'une forme (néon des bandeaux) ; « taille » : grandeur de la lumière, « trait » : épaisseur du tube
// (0 = forme pleine).
void lumiere(QPainter &p, const QPainterPath &forme, const QColor &couleur, double force, double taille, double trait = 0);

} // namespace texteanime
