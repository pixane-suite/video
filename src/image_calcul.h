// Effets d'image sans Qt (filtre MLT pixane_style) : flou, netteté, vignette, grain, glitch. Images RGBA 8 bits.
// Les tailles suivent la hauteur de l'image : le rendu est le même dans l'aperçu réduit et à l'exportation.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace image {

// f(début, fin) sur des tranches de 0..n, en plusieurs fils si l'image est assez grande (pixels)
void parLignes(int n, size_t pixels, const std::function<void(int, int)> &f);

// n pixels RGBA « d » posés sur « o » selon leur transparence
void poserPixels(uint8_t *o, const uint8_t *d, int n);

void flou(uint8_t *px, int l, int h, double rayon);            // rayon en pixels (flou gaussien approché)
void nettete(uint8_t *px, int l, int h, double force);         // force 0 à 1
void vignette(uint8_t *px, int l, int h, double force);        // bords assombris, force 0 à 1
void grain(uint8_t *px, int l, int h, double force, uint32_t graine); // grain de film qui change à chaque image
void glitch(uint8_t *px, int l, int h, double force, uint32_t graine); // bandes décalées, couleurs séparées

// Fond vert (ou d'une autre couleur) rendu transparent. cle = couleur du fond (0xRRGGBB) ; tolerance, douceur et
// debordement de 0 à 1 (debordement : retire le reflet de la couleur du fond sur les bords et les cheveux).
void incrustation(uint8_t *px, int l, int h, uint32_t cle, double tolerance, double douceur, double debordement);

// Masque : ne garde que l'intérieur d'un rectangle (forme 1) ou d'une ellipse (forme 2). Centre et taille en fractions
// de l'image ; douceur 0 à 1 (bord progressif) ; inverse : garde l'extérieur.
void masque(uint8_t *px, int l, int h, int forme, double cx, double cy, double largeur, double hauteur, double douceur,
            bool inverse);

// Couleur du fond la plus probable (fond vert ou bleu) : couleur vive la plus présente sur les bords de l'image.
// Renvoie 0x00B140 (vert) si rien de net. Image RGBA.
uint32_t couleurDuFond(const uint8_t *px, int l, int h);

// Mode de fusion (Effets::fusion, 1 à 9) : « dessus » (RGBA non prémultiplié, même taille) posé sur « dessous ».
// 1 écran, 2 addition, 3 produit, 4 incrustation, 5 lumière douce, 6 lumière crue, 7 éclaircir, 8 assombrir,
// 9 différence. L'opacité du dessus (son alpha) dose le mélange.
void fusionner(uint8_t *dessous, const uint8_t *dessus, int nombre, int mode);

// Les mêmes calculs pour une vidéo HDR exportée en HDR : images « float », 255 = blanc normal, les lumières HDR au-dessus
// (et un peu moins de 0 pour une couleur plus vive que le BT.709) ; opacité 0 à 255.
void flou(float *px, int l, int h, double rayon);
void nettete(float *px, int l, int h, double force);
void vignette(float *px, int l, int h, double force);
void grain(float *px, int l, int h, double force, uint32_t graine);
void glitch(float *px, int l, int h, double force, uint32_t graine);
void incrustation(float *px, int l, int h, uint32_t cle, double tolerance, double douceur, double debordement);
void masque(float *px, int l, int h, int forme, double cx, double cy, double largeur, double hauteur, double douceur, bool inverse);
void fusionner(float *dessous, const float *dessus, int nombre, int mode);

} // namespace image
