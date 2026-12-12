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
    // particules (modèle « particules », à l'essai, voir particules.h) : « style » = sorte (neige…), « couleur » et
    // « couleur2 », « taille » et « vitesse » en %, quantité 0 à 100, vent -100 à 100
    int quantite = 50, vent = 0;
    bool estParticules() const { return modele == QLatin1String("particules"); }
    // karaoké (sous-titres) : les mots se colorent dans « couleurChantee » au moment où ils sont dits. « mots » :
    // début (x) et fin (y) de chaque mot, en images depuis le début du clip tel qu'il a été posé (la moitié de sa
    // durée source) ; vide ou ne correspondant plus au texte : les mots sont répartis sur la durée du clip.
    bool karaoke = false;
    QColor couleurChantee = QColor(0xFF, 0xD2, 0x4A);
    QVector<QPoint> mots;

    // bandeau artiste et titre (modèle « clip ») : « texte » = titre, « sousTexte » = artiste, « couleur » = titre.
    // Le logo est gardé dans le titre lui-même (image PNG) : le projet peut être déplacé sans le perdre.
    QString annee;
    QByteArray logo;
    QColor couleurArtiste = Qt::white;
    QColor couleurBarre = QColor(0x4F, 0x7C, 0xFF);
    QColor couleurTranche = QColor(0xC6, 0xC3, 0xC6); // épaisseur du logo
    QColor couleurLisere = Qt::white;                 // contour du logo
    QString styleClip;                                // vide : les deux barres ; vinyle, onde, pixels (bandeaux_clip.h)
    QColor couleurClip2 = QColor(0xA7, 0x8B, 0xFA);   // deuxième couleur de ces styles (la première : couleurBarre)
    // taille du titre (et de l'année) et de l'artiste, chacune à part, en % de celle du style
    static constexpr int PART_MIN = 50, PART_MAX = 200;
    int partTitre = 100, partArtiste = 100;
    bool estClip() const { return modele == QLatin1String("clip"); }

    // arrivée du logo et effet autour de lui (vide : ceux du modèle), voir logo3d.h
    QString arriveeLogo, effetLogo;

    // lettres animées (voir texte_anime.h) : arrivée du texte des modèles et du bandeau (vide : celle du modèle ; titres
    // simples : « entree » et « sortie »), effet sur le texte en place (vide : aucun)
    QString arriveeTexte, effetTexte;
    QColor couleurEffet = QColor(0xFF, 0xB0, 0x2E);

    // modèle de titre (modele « modele », voir modeles_titres.h) : sa description et ce que l'utilisateur y a mis ;
    // « texte » = premier champ, « taille » en % (100 = taille du modèle)
    QJsonObject definition, valeurs;
    bool estModele() const { return modele == QLatin1String("modele"); }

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
QString nomTitre(const Titre &t); // nom montré sur le clip

// Bandeau artiste et titre : logo, couleurs, police et taille gardés pour le prochain bandeau.
void garderOptionsClip(const Titre &t);
// Styles du bandeau artiste et titre (clé, nom montré). Changer de style garde les couleurs choisies par l'utilisateur ;
// celles du style d'avant, jamais touchées, deviennent celles du nouveau.
QVector<Modele> stylesClip();
void reglerStyleClip(Titre &t, const QString &style);
// Logo d'exemple des titres (celui de Pixane Photo), tant que l'utilisateur n'a pas mis le sien ou enlevé celui-ci.
QByteArray logoExemple();
// Logo réduit et enregistré en PNG, prêt à mettre dans un titre (vide si l'image est vide).
QByteArray logoPng(const QImage &image);
// « Artiste - Titre (2015) o 1080p » : artiste, titre et année lus dans le nom d'une vidéo.
void lireNomClip(const QString &nom, QString &artiste, QString &titre, QString &annee);

// Arrivées du logo et effets proposés (clé, nom montré) ; le premier (clé vide) = ceux du modèle.
QVector<Modele> arriveesLogo();
QVector<Modele> effetsLogo();

// Lettres animées : arrivées (la première, clé vide = celle du modèle) et effets sur le texte (clé vide = aucun).
QVector<Modele> arriveesTexte();
QVector<Modele> effetsTexte();

// Sortes de particules (clé, nom montré).
QVector<Modele> sortesParticules();

// Styles du visualiseur audio (clé, nom montré).
QVector<Modele> stylesVisualiseur();

// Animations proposées (clé, nom montré).
QVector<Modele> animations();

// Durée conseillée d'un nouveau titre (en images) ; pour le générique : le temps de tout faire défiler.
int dureeConseillee(const Titre &t, QSize taille, double ips);

// Un morceau du titre sur la ligne de temps : une image fixe qui dure « duree » images.
struct Morceau {
    QString fichier;
    int duree = 1;
};
// Générique et texte défilant : le texte est dessiné une seule fois, en entier, dans un fichier « .defile » (tuiles
// compressées) ; le filtre pixane_defile le fait glisser à la lecture et à l'exportation.
struct Defilement {
    QString fichier;
    bool horizontal = false;   // texte défilant (vers la gauche) ; sinon générique (vers le haut)
    double depart = 0;         // place du texte à la première image (pixels)
    double pas = 0;            // pixels par image
    double bandeY = 0, bandeH = 0; // bandeau fixe sur toute la largeur (texte défilant avec fond), 0 = aucun
    QColor bande;
};
bool defile(const Titre &t); // générique ou texte défilant
Defilement preparerDefilement(const Titre &t, QSize taille, double ips);
// Découpe un titre de « duree » images en images à montrer (entrée animée, image fixe, sortie animée…).
// Les images manquantes sont dessinées et enregistrées dans le dossier de travail (les autres sont réutilisées).
// « debutMontage » : place du titre sur la ligne de temps (temps qui défile des modèles).
QVector<Morceau> preparer(const Titre &t, QSize taille, double ips, int duree, int debutMontage = 0);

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
