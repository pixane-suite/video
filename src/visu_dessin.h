// Visualiseur audio : dessin des barres (ou cercle, onde) d'après le spectre du son. Sans Qt : utilisé par le filtre
// MLT « pixane_visualiseur » dans le logiciel ET dans pixane-export.exe, et par l'aperçu de l'éditeur.
//
// Spectre d'un fichier (calculé une fois par spectres.cpp, gardé dans travail\spectres) : fichier « PXSPEC01 »,
// puis bandes (uint32), valeurs par seconde (double), nombre de pas (uint32), puis pas × bandes octets (0 à 255,
// déjà lissés : montée immédiate, descente douce).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace visu {

constexpr int BANDES = 64;       // du grave (40 Hz) à l'aigu (11 kHz environ), réparties comme l'oreille (logarithme)
constexpr int PAR_SECONDE = 60;  // pas d'analyse

enum Style { Barres = 0, Miroir = 1, Cercle = 2, Onde = 3 };

struct Reglages {
    int style = Barres;
    uint8_t c1[3] = {0xA7, 0x8B, 0xFA}; // couleur à gauche (violet de la Suite)
    uint8_t c2[3] = {0x4F, 0x7C, 0xFF}; // couleur à droite (bleu)
    float x = 0.05f, y = 0.6f, l = 0.9f, h = 0.35f; // zone, en fraction de l'image
    int cote = 0; // cercle : contre la gauche (-1) ou la droite (1) de sa zone, 0 = au milieu
    int barres = 48;
    float gain = 1.0f;
};

// Zone d'après une place de la grille 0 à 8 (haut gauche… bas droite) et une taille en % de l'image.
void zone(int position, double largeurPct, double hauteurPct, Reglages &r);

struct Spectre {
    int bandes = 0;
    double parSeconde = PAR_SECONDE;
    int pas = 0;
    std::vector<uint8_t> d;
    bool lire(const std::string &cheminUtf8);
    // valeurs (0 à 1) des bandes à un instant (en secondes du fichier) ; ajoutées par « maximum » dans sortie
    void valeurs(double seconde, float *sortie) const;
};
// Spectre gardé en mémoire (lu une fois) ; nullptr si le fichier manque ou est illisible.
std::shared_ptr<const Spectre> charger(const std::string &cheminUtf8);

// Dessine sur une image RGBA (L × H) : les couleurs se posent par-dessus ce qui y est (transparence gérée).
void dessiner(uint8_t *rgba, int L, int H, const Reglages &r, const float *bandes /* BANDES valeurs, 0 à 1 */);

// Valeurs de démonstration (aperçu de l'éditeur, vignettes) : une forme de musique qui bouge avec « t » secondes.
void exemple(double t, float *bandes);

} // namespace visu
