// Préférences > Affichage > Traduire dans une autre langue (même fichier dans Pixane Video et Pixane Motion, comme
// TwinPanel) : créer le classeur de traduction, le charger pour l'essayer, retirer les traductions en essai.
#pragma once

#include <QString>

#include <functional>

class QWidget;

namespace traduire {

// Le contenu, à placer dans une partie qui se déplie (Préférences > Affichage, comme TwinPanel) : « change » est
// appelé quand une traduction en essai est chargée (son code) ou retirée (code vide).
QWidget *panneau(QWidget *parent, const QString &logiciel, const std::function<void(const QString &)> &change);
// Le même contenu dans une petite fenêtre à part. Ouvre la fenêtre. Renvoie vrai si une traduction en essai a été chargée ou retirée (redémarrage à proposer) ;
// *code reçoit la langue chargée (inchangé si on a seulement retiré).
bool ouvrir(QWidget *parent, const QString &logiciel, QString *code);

} // namespace traduire
