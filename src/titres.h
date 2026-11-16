// Titres de Pixane Video : dessinés par notre programme avec Qt (pas de module GPL de MLT), enregistrés en images
// QOI (format simple, sans perte, avec transparence, lu par FFmpeg) dans le dossier de travail, puis posés sur la
// piste V2 au-dessus de la vidéo.
//
// Modèles : titre centré, titre + sous-titre, bandeau (nom, lieu), encadré, générique qui défile, machine à écrire.
// Animations d'entrée et de sortie : aucune, fondu, glissement, zoom.
#pragma once

#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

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

// Image du titre telle qu'elle apparaît à une image donnée (pour les vignettes et les essais).
QImage apercu(const Titre &t, QSize taille, double ips, int duree, int image);

// Dossier des images de titres (dans le dossier de travail de Pixane Video).
QString dossierCache();

// Écrit une image au format QOI (https://qoiformat.org), RGBA, sans perte.
bool ecrireQoi(const QImage &image, const QString &chemin);

} // namespace titres
