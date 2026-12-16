// Préférences > Affichage > Traduire dans une autre langue (même fichier dans Pixane Video et Pixane Motion, comme
// TwinPanel) : créer le classeur de traduction, le charger pour l'essayer, retirer les traductions en essai.
#pragma once

#include <QString>

class QWidget;

namespace traduire {

// Ouvre la fenêtre. Renvoie vrai si une traduction en essai a été chargée ou retirée (redémarrage à proposer) ;
// *code reçoit la langue chargée (inchangé si on a seulement retiré).
bool ouvrir(QWidget *parent, const QString &logiciel, QString *code);

} // namespace traduire
