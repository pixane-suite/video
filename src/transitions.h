// Transitions entre deux clips voisins et fondus d'ouverture / de fermeture.
// Les volets utilisent la transition « luma » de MLT (LGPL) avec des motifs en dégradé de gris dessinés par
// Pixane Video (fichiers PGM 16 bits dans le dossier de travail) ; glissements et zoom : transition « affine ».
#pragma once

#include <QImage>
#include <QSize>
#include <QString>
#include <QVector>

namespace Mlt {
class Profile;
class Transition;
} // namespace Mlt

namespace transitions {

struct Genre {
    QString cle;
    QString nom;
};

// Transitions proposées (la première est celle par défaut : fondu enchaîné).
QVector<Genre> genres();
QString nom(const QString &cle);

// Genres de fondus d'ouverture et de fermeture : noir, blanc, transparence.
QVector<Genre> genresFondu();
// fondu croisé du son (transition sur une piste audio) : « fondu » gain constant, « puissance » puissance constante
QVector<Genre> genresSon();
// transitions du son des panneaux (glissées sur un clip de son ou une coupe) : « sonfondu:0 » gain constant,
// « sonfondu:1 » puissance constante, « sonfondu:2 » exponentiel, « sonfondu:3 » fin douce
constexpr const char *PREFIXE_SON = "sonfondu:";
QVector<Genre> transitionsSon();
QString aideTransitionSon();

// Fabrique la transition MLT (image) pour « duree » images ; taille = taille de l'image du montage.
// Pour « noir » et « blanc », il faut en plus un fondu sur la piste (voir couleurPassage).
Mlt::Transition *creer(Mlt::Profile &profil, const QString &cle, int duree, QSize taille);

// Passage par une couleur (« noir », « blanc ») : couleur #rrggbb, sinon vide.
QString couleurPassage(const QString &cle);

// Motif d'une transition en volet (fichier PGM), dessiné s'il n'existe pas encore ; vide pour les autres.
QString motif(const QString &cle);

// Petite image d'aperçu de la transition (panneau TRANSITIONS).
QImage apercu(const QString &cle, QSize taille);

// La transition de « a » vers « b » (même taille) à l'avancement t (0 à 1), comme au rendu : vignettes animées.
QImage image(const QString &cle, const QImage &a, const QImage &b, double t);
// Image arrêtée qui résume la transition (fondus : de gauche à droite).
QImage resume(const QString &cle, const QImage &a, const QImage &b);

} // namespace transitions
