// L'ordinateur ne se met pas en veille pendant un long calcul (exportation, effacement par l'IA) lancé puis laissé seul,
// la nuit par exemple. L'écran, lui, peut s'éteindre. Sans effet dès que plus rien ne calcule.
#pragma once

#include <QSet>
#include <QString>

namespace veille {
void empecher(const QString &qui, bool oui); // « qui » : « export », « texte »…
bool empechee();
} // namespace veille
