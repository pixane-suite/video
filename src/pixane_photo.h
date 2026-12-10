// Pixane Photo (logiciel de la Suite) : le trouver et lui donner une image à retoucher.
#pragma once

#include <QString>

namespace pixane_photo {

// Dossier d'installation (lu dans l'inscription de Windows), vide s'il n'est pas installé.
// Essais : variable PIXANE_PHOTO_DOSSIER.
QString dossier();
// Image que Pixane Photo sait ouvrir (d'après l'extension).
bool imageOuvrable(const QString &fichier);
// Ouvre le fichier dans Pixane Photo (une fenêtre déjà ouverte reçoit un nouvel onglet). Faux s'il est introuvable.
bool ouvrir(const QString &fichier);
// Page où le télécharger, quand il n'est pas installé.
QString pageTelechargement();

} // namespace pixane_photo
