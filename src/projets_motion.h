// Projets Pixane Motion (.pixmot) dans Pixane Video : le projet est calculé par Pixane Motion (pixane-motion-export,
// installé avec lui) en ProRes 4444, avec la transparence et le son, dans le dossier de travail
// (travail\motion\<empreinte du .pixmot>\<nom>.mov) ; c'est ce fichier qui est posé sur la ligne de temps.
// Un .pixmot modifié a une nouvelle empreinte : « Mettre à jour depuis Pixane Motion » le recalcule.
#pragma once

#include <QString>

class QWidget;

namespace projets_motion {

bool estProjet(const QString &fichier);             // .pixmot
QString dossierMotion();                            // dossier de Pixane Motion installé (vide : introuvable)
QString rendu(const QString &pixmot);               // fichier calculé pour cette version du projet (existe ou non)
QString source(const QString &fichier);             // .pixmot d'origine d'un fichier calculé (vide sinon)
// Calcule le projet (fenêtre d'avancement, « Annuler ») ; renvoie le fichier calculé, ou vide (échec déjà expliqué
// à l'utilisateur, ou annulé). Déjà à jour : renvoyé tout de suite.
QString calculer(const QString &pixmot, QWidget *parent);
bool ouvrirDansMotion(const QString &pixmot);

} // namespace projets_motion
