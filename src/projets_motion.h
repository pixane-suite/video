// Projets Pixane Motion (.pixmot) dans Pixane Video : le projet est calculé par Pixane Motion (pixane-motion-export,
// installé avec lui) en ProRes 4444, avec la transparence et le son, dans le dossier de travail
// (travail\motion\<empreinte du .pixmot>\<nom>.mov) ; c'est ce fichier qui est posé sur la ligne de temps.
// Un .pixmot modifié a une nouvelle empreinte : « Mettre à jour depuis Pixane Motion » le recalcule.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QStringList>

class QWidget;

namespace projets_motion {

bool estProjet(const QString &fichier);             // .pixmot
QString dossierMotion();                            // dossier de Pixane Motion installé (vide : introuvable)
// Valeurs publiées choisies dans Pixane Video (par nom) et durée voulue (0 : celle de la composition)
struct Choix {
    QJsonObject reglages;
    double duree = 0;
    double echelle = 1; // titre calculé plus grand que sa composition (montage en 4K…) : voir echelle()
    bool vide() const { return reglages.isEmpty() && duree <= 0; }
};
// Ce que la composition active du projet laisse régler : valeurs publiées (nom, chemin, valeur), durée, début et
// fin protégés
struct Reglables {
    QJsonArray publiees;
    double duree = 0, protege_debut = 0, protege_fin = 0;
    double ips = 30;
    int largeur = 1920, hauteur = 1080;
};
Reglables reglables(const QString &pixmot);
// Échelle de calcul pour qu'un titre soit net dans un montage de cette taille (n'importe laquelle) : 2 pour une composition
// 1080p dans un montage 4K. Jamais sous 1 ; « cadrage » : celui du clip (« », « remplir », « origine » = un pixel pour un pixel).
double echelle(const QString &pixmot, QSize montage, const QString &cadrage = {});
enum class Genre { Texte, Image, Police, Couleur, Nombres };
Genre genre(const QString &chemin);                 // d'après le chemin d'une valeur publiée
// Choix pour un titre neuf : options gardées de la dernière fois (garderOptions), et l'artiste, le titre et l'année lus
// dans le nom de la vidéo quand le modèle publie des textes qui portent ces noms
Choix choixNeuf(const QString &pixmot, const QString &nomVideo);
void garderOptions(const QString &pixmot, const Choix &choix); // tout sauf les textes et la durée (<modèle>.options)
// fichier calculé pour cette version du projet et ces choix (existe ou non)
QString rendu(const QString &pixmot, const Choix &choix = {});
QString source(const QString &fichier);             // .pixmot d'origine d'un fichier calculé (vide sinon)
Choix choixDe(const QString &fichier);              // choix avec lesquels un fichier a été calculé
// Calcule le projet (fenêtre d'avancement, « Annuler ») ; renvoie le fichier calculé, ou vide (échec déjà expliqué
// à l'utilisateur, ou annulé). Déjà à jour : renvoyé tout de suite.
// « muet » : aucun message à fermer (file d'exportation, la nuit) ; la fenêtre d'avancement reste.
QString calculer(const QString &pixmot, QWidget *parent, const Choix &choix = {}, bool muet = false);
int calculs(); // projets calculés depuis le lancement (une sauvegarde automatique suit chacun)
bool ouvrirDansMotion(const QString &pixmot);

// « Modifier dans Pixane Motion » : projet neuf autour d'un clip vidéo du montage. La composition a la taille de la vidéo et
// la cadence du montage ; elle montre la partie visible du clip, plus une marge avant et après (transitions, rognage),
// signalée par deux marqueurs. La vidéo d'origine n'est que lue.
struct ClipVideo {
    QString fichier, nom;
    QSize taille, affichee;                          // du fichier, et redressée (téléphone tourné, pixels non carrés)
    double ips = 25, ipsFichier = 25;                // du montage, du fichier
    int entree = 0, sortie = 0, dureeSource = 1;     // images du fichier, à la cadence du montage
    int marge = 25;
    int bits = 8;
    bool son = false;
};
// Écrit <dossier>/<nom>.pixmot (« nom (2) » s'il existe) ; vide : impossible. « decalage » : image du fichier montrée au début.
QString creerPourClip(const ClipVideo &c, const QString &dossier, int *decalage);
QString contenu(const QString &pixmot);              // empreinte du contenu (vide : fichier absent)
// Modèles de titres enregistrés par Pixane Motion (Fichier > Enregistrer comme modèle de titre pour Pixane Video) :
// %LOCALAPPDATA%\Pixane\modeles-titres\<nom>.pixmot (+ vignette <nom>.png) ; PIXANE_MODELES_TITRES pour les essais.
QString dossierModeles();
QStringList modeles();                               // .pixmot du dossier, par nom
QPixmap vignette(const QString &pixmot);             // rangée dans le modèle, sinon <nom>.png
QString ajouterModele(const QString &fichier);       // copié dans le dossier (remplace le même nom) ; vide : pas un projet Motion
bool enleverModele(const QString &pixmot);           // avec sa vignette et ses options

// Projet Pixane Video : ce qu'il faut pour refaire un fichier calculé (modèle et choix) ; vide si ce n'en est pas un
QJsonObject versJson(const QString &fichier);
// Montage relu : les fichiers calculés qui manquent (dossier de travail vidé) sont refaits, leurs chemins remis
void retrouver(QJsonObject &montage, QWidget *parent, bool muet = false, const QString &dossier = {}); // dossier : celui du projet

} // namespace projets_motion
