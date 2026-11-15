// Icônes vectorielles de la Suite Pixane (traits arrondis, couleur du thème) ; mêmes tracés que
// D:\retouche-ia\pixane\icones.py, plus les icônes propres à la vidéo.
#pragma once

#include <QIcon>
#include <QString>

namespace icones {

// « couleur » = couleur du trait, « accent » = couleur des parties marquées A dans les dessins.
QIcon icone(const QString &nom, const QString &couleur, const QString &accent, int taille = 24);

// Avec les couleurs du thème actuel (texte et accent).
QIcon icone(const QString &nom, int taille = 24);

} // namespace icones
