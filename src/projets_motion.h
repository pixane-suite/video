// Projets Pixane Motion (.pixmot) dans Pixane Video : le projet est calculé par Pixane Motion (pixane-motion-export,
// installé avec lui) en ProRes 4444, avec la transparence et le son, dans le dossier de travail
// (travail\motion\<empreinte du .pixmot>\<nom>.mov) ; c'est ce fichier qui est posé sur la ligne de temps.
// Un .pixmot modifié a une nouvelle empreinte : « Mettre à jour depuis Pixane Motion » le recalcule.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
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
    bool vide() const { return reglages.isEmpty() && duree <= 0; }
};
// Ce que la composition active du projet laisse régler : valeurs publiées (nom, chemin, valeur), durée, début et
// fin protégés
struct Reglables {
    QJsonArray publiees;
    double duree = 0, protege_debut = 0, protege_fin = 0;
};
Reglables reglables(const QString &pixmot);
// fichier calculé pour cette version du projet et ces choix (existe ou non)
QString rendu(const QString &pixmot, const Choix &choix = {});
QString source(const QString &fichier);             // .pixmot d'origine d'un fichier calculé (vide sinon)
Choix choixDe(const QString &fichier);              // choix avec lesquels un fichier a été calculé
// Calcule le projet (fenêtre d'avancement, « Annuler ») ; renvoie le fichier calculé, ou vide (échec déjà expliqué
// à l'utilisateur, ou annulé). Déjà à jour : renvoyé tout de suite.
QString calculer(const QString &pixmot, QWidget *parent, const Choix &choix = {});
bool ouvrirDansMotion(const QString &pixmot);
// Modèles de titres enregistrés par Pixane Motion (Fichier > Enregistrer comme modèle de titre pour Pixane Video) :
// %LOCALAPPDATA%\Pixane\modeles-titres\<nom>.pixmot (+ vignette <nom>.png) ; PIXANE_MODELES_TITRES pour les essais.
QString dossierModeles();
QStringList modeles();                               // .pixmot du dossier, par nom

} // namespace projets_motion
