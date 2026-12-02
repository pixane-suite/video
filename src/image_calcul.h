// Effets d'image sans Qt (filtre MLT pixane_style) : flou, netteté, vignette, grain, glitch. Images RGBA 8 bits.
// Les tailles suivent la hauteur de l'image : le rendu est le même dans l'aperçu réduit et à l'exportation.
#pragma once

#include <cstdint>

namespace image {

void flou(uint8_t *px, int l, int h, double rayon);            // rayon en pixels (flou gaussien approché)
void nettete(uint8_t *px, int l, int h, double force);         // force 0 à 1
void vignette(uint8_t *px, int l, int h, double force);        // bords assombris, force 0 à 1
void grain(uint8_t *px, int l, int h, double force, uint32_t graine); // grain de film qui change à chaque image
void glitch(uint8_t *px, int l, int h, double force, uint32_t graine); // bandes décalées, couleurs séparées

} // namespace image
