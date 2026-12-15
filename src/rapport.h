// Aide > Préparer un rapport pour l'auteur (le même dans les trois logiciels de la Suite, voir pixane/rapport.py de
// Pixane Photo) : avis de la personne, description du PC et journaux dans un .zip sur le Bureau ; rien n'est envoyé.
#pragma once

class QString;
class QWidget;

namespace rapport {

void preparer(QWidget *parent, const QString &logiciel, const QString &version);
// le .zip seul (essais) : message d'erreur, ou vide
QString fabriquer(const QString &zip, const QString &logiciel, const QString &version, const QString &avis);

} // namespace rapport
