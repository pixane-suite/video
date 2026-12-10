// Icônes vectorielles de la Suite Pixane (traits arrondis, couleur du thème) ; mêmes tracés que
// D:\retouche-ia\pixane\icones.py, plus les icônes propres à la vidéo.
#pragma once

#include <QIcon>
#include <QObject>
#include <QString>

namespace icones {

// « couleur » = couleur du trait, « accent » = couleur des parties marquées A dans les dessins.
QIcon icone(const QString &nom, const QString &couleur, const QString &accent, int taille = 24);

// Une icône de ce nom existe (dessin, ou commande des menus d'après son identifiant).
bool existe(const QString &nom);
// Pose son icône sur chaque commande des menus qui n'en a pas (cachée dans les menus, montrée dans la barre
// d'outils) ; à rappeler quand le thème change. Rend le nombre de commandes touchées.
int poserSurCommandes(QObject *fenetre);

// Avec les couleurs du thème actuel (texte et accent).
QIcon icone(const QString &nom, int taille = 24);

} // namespace icones
