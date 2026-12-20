// Copie allégée d'une vidéo transparente (titre de Pixane Motion, ProRes 4444, WebM…) : H.264 et MJPEG n'ont pas de
// transparence, elle est donc écrite en « Animation » (QuickTime RLE, 32 bits), très rapide à relire.
#pragma once

#include <string>

// « hauteur » : lignes de la copie. Sans le son. Écrit « progression n total » comme l'exportation.
bool copierTransparente(const std::string &source, const std::string &sortie, int hauteur, std::string &erreur);
