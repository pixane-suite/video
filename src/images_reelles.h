#pragma once
// Nombre réel d'images d'une vidéo, à la cadence du montage (21/12/2026).
// MLT déduit la longueur de la durée du fichier : il compte souvent une image de trop (parfois deux). Sur cette image
// en trop, il montrait une image plus ancienne (un titre effacé revenait un instant à la fin du clip).
// Ici : temps de la dernière image lu à la fin du fichier (quelques paquets seulement, moins d'un dixième de seconde).
#include <QString>

namespace imagesreelles {

// images utilisables du fichier à la cadence ips (temps de la dernière image × ips, + 1) ; -1 : inconnu (pas de vidéo,
// fichier illisible) ; résultat gardé en mémoire pour chaque fichier (chemin, taille, date).
int compter(const QString &chemin, double ips);

// longueur donnée par MLT, ramenée au nombre réel s'il est plus petit
int corriger(const QString &chemin, double ips, int longueurMlt);

} // namespace imagesreelles
