// Styles du bandeau artiste et titre dessinés par nous (en plus des deux barres d'origine, voir titres.cpp) :
//  - « vinyle » : la pochette (logo) se pose, un disque en sort et tourne, les lettres montent une par une ;
//  - « onde »   : un point de lumière trace une onde sonore et découvre les textes ; le logo bat au bout ;
//  - « pixels » : des pixels colorés s'assemblent pour former le bandeau, puis il repart en pixels.
// Dessiné avec Qt seulement. Mesures pour une image de 1080 lignes, temps en 25es de seconde.
#pragma once

#include <QImage>
#include <QSize>
#include <QString>

struct Titre;

namespace bandeaux {

bool connu(const QString &style);            // un de nos styles (vide ou inconnu : les barres)
double dureeEntree(const QString &style);
double dureeSortie(const QString &style);
double periode(const QString &style);        // mouvement continu : secondes avant de se répéter (0 = immobile)

// « f » : temps depuis le début ; « s » : temps depuis le début de la sortie (négatif : pas encore) ;
// « phase » : où en est le mouvement continu (0 à 1).
QImage dessiner(const Titre &t, QSize taille, double f, double s, double phase);

} // namespace bandeaux
