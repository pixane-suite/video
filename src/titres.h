// Titres de Pixane Video : dessinés par notre programme avec Qt (pas de module GPL de MLT), enregistrés en images
// QOI (format simple, sans perte, avec transparence, lu par FFmpeg) dans le dossier de travail, puis posés sur la
// piste V2 au-dessus de la vidéo.
//
// Modèles : titre centré, titre + sous-titre, bandeau (nom, lieu), encadré, générique qui défile, machine à écrire.
// Animations d'entrée et de sortie : aucune, fondu, glissement, zoom.
#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QJsonObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

namespace visu {
struct Reglages;
}

struct Titre {
    QString modele = QStringLiteral("centre");
    QString texte;
    QString sousTexte;
    QString police = QStringLiteral("Segoe UI");
    int taille = 96;               // hauteur des lettres, en pixels pour une image de 1080 lignes
    bool gras = true;
    bool italique = false;
    QColor couleur = Qt::white;
    bool contour = false;
    QColor couleurContour = Qt::black;
    int epaisseurContour = 6;      // en pixels pour 1080 lignes
    bool ombre = true;
    bool fond = false;
    QColor couleurFond = QColor(0, 0, 0, 170);
    int position = 4;              // 0 à 8 : haut gauche, haut, haut droite, gauche, centre, droite, bas gauche…
    QString entree = QStringLiteral("fondu");  // aucune, fondu, glisser, zoom
    QString sortie = QStringLiteral("fondu");
    int vitesse = 100;             // générique : pixels par seconde (1080 lignes) ; machine : lettres par seconde ×10
    // visualiseur audio (modèle « visualiseur ») : barres dessinées d'après le son ; « couleur » = couleur de
    // gauche, « position » = place dans l'image
    QString style = QStringLiteral("barres"); // barres, miroir, cercle, onde
    QColor couleur2 = QColor(0x4F, 0x7C, 0xFF);
    int barres = 48;
    int largeurZone = 90;          // % de la largeur de l'image
    int hauteurZone = 30;          // % de la hauteur
    int gain = 100;                // %
    int pisteSon = 0;              // id de la piste audio écoutée ; 0 = tout le son du montage
    bool estVisualiseur() const { return modele == QLatin1String("visualiseur"); }
    // karaoké (sous-titres) : les mots se colorent dans « couleurChantee » au moment où ils sont dits. « mots » :
    // début (x) et fin (y) de chaque mot, en images depuis le début du clip tel qu'il a été posé (la moitié de sa
    // durée source) ; vide ou ne correspondant plus au texte : les mots sont répartis sur la durée du clip.
    bool karaoke = false;
    QColor couleurChantee = QColor(0xFF, 0xD2, 0x4A);
    QVector<QPoint> mots;

    QJsonObject versJson() const;
    static Titre depuisJson(const QJsonObject &o);
    bool operator==(const Titre &autre) const { return versJson() == autre.versJson(); }
};

namespace titres {

struct Modele {
    QString cle;
    QString nom;
};
QVector<Modele> modeles();
Titre parDefaut(const QString &modele);
QString nomModele(const QString &cle);

// Styles du visualiseur audio (clé, nom montré).
QVector<Modele> stylesVisualiseur();

// Animations proposées (clé, nom montré).
QVector<Modele> animations();

// Durée conseillée d'un nouveau titre (en images) ; pour le générique : le temps de tout faire défiler.
int dureeConseillee(const Titre &t, QSize taille, double ips);

// Un morceau du titre sur la ligne de temps : une image fixe qui dure « duree » images, ou une suite d'images
// (générique qui défile) : fichiers « motif » numérotés de 0 à duree - 1.
struct Morceau {
    QString fichier;
    QString motif;   // non vide : suite d'images (ex. « …/g%05d.qoi »)
    int duree = 1;
};
// Découpe un titre de « duree » images en images à montrer (entrée animée, image fixe, sortie animée…).
// Les images manquantes sont dessinées et enregistrées dans le dossier de travail (les autres sont réutilisées).
QVector<Morceau> preparer(const Titre &t, QSize taille, double ips, int duree);

// Réglages de dessin du visualiseur audio d'après le titre.
void reglagesVisualiseur(const Titre &t, visu::Reglages &r);

// Titre de clip prêt à dessiner : temps des mots du karaoké ramenés au début du clip (après un rognage ou une coupe,
// « decalage » = images retirées au début depuis la pose).
Titre decale(const Titre &t, int decalage);

// Image du titre telle qu'elle apparaît à une image donnée (pour les vignettes et les essais). Visualiseur : avec une musique d'exemple.
QImage apercu(const Titre &t, QSize taille, double ips, int duree, int image);

// Dossier des images de titres (dans le dossier de travail de Pixane Video).
QString dossierCache();

// Écrit une image au format QOI (https://qoiformat.org), RGBA, sans perte.
bool ecrireQoi(const QImage &image, const QString &chemin);

} // namespace titres
