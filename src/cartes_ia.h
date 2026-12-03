// Préférences > Intelligence artificielle > Carte graphique : liste des cartes et choix transmis à pixane-ia.
#pragma once

#include <QStringList>

namespace cartesia {
QStringList noms();      // cartes graphiques de l'ordinateur
QString automatique();   // celle choisie en automatique (le plus de mémoire vidéo)
QString choix();         // réglage « ia/carte » : vide = automatique, « processeur », ou nom de la carte
void appliquer();        // range le choix dans PIXANE_CARTE (lu par pixane-ia, lancé ensuite)
} // namespace cartesia
