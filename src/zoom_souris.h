// Zoom qui suit la souris (vidéos de tutoriel) : pendant la capture de l'écran, pixane-capture note la souris à chaque
// image dans « <vidéo>.souris » ; ici, les clics deviennent des images clés de zoom et de position : l'image s'agrandit
// en douceur un peu avant un clic, suit la souris, puis revient à l'image entière après le dernier clic proche.
#pragma once

#include "moteur.h"

#include <QString>

namespace zoomsouris {

QString fichier(const QString &video);   // « <vidéo>.souris »
bool disponible(const QString &video);   // la vidéo a des mouvements de souris notés, avec au moins un clic
int clics(const QString &video);         // nombre de clics notés

// Images clés « zoom », « x », « y » (images du fichier, à « ips » images par seconde) ; « agrandissement » en %
// (150 à 300). Vide si rien n'est noté.
QMap<QString, Cles> cles(const QString &video, double ips, int imagesFichier, double agrandissement = 180);

// Applique ces images clés aux effets d'un clip (remplace celles du zoom et de la position) ; retirer() les efface.
Effets appliquer(const Effets &e, const QMap<QString, Cles> &c);
Effets retirer(const Effets &e);
bool applique(const Effets &e); // le clip a déjà des images clés de zoom

} // namespace zoomsouris
