// Particules (à l'essai) : neige, pluie, confettis, étincelles, braises, poussière, bulles, étoiles, dessinées sur une
// image RGBA (non prémultipliée). Chaque particule suit une trajectoire calculée d'après le temps : la même image à
// chaque fois (aperçu, aperçu calculé, exportation), sans rien garder d'une image à l'autre. Sans Qt (pixane-export).
#pragma once

#include <cstdint>

namespace particules {

enum Type { Neige, Pluie, Confettis, Etincelles, Braises, Poussiere, Bulles, Etoiles, NombreTypes };

struct Reglages {
    int type = Neige;
    uint32_t couleur = 0xFFFFFF, couleur2 = 0xFFB02E; // 0xRRGGBB
    double quantite = 50;  // 0 à 100
    double taille = 100;   // %
    double vitesse = 100;  // %
    double vent = 0;       // -100 (vers la gauche) à 100
};

const char *cle(int type);          // « neige », « pluie »… (projets, réglages du filtre)
int typeDe(const char *cle);        // -1 : inconnu

// t : secondes depuis le début du passage
void dessiner(uint8_t *rgba, int l, int h, double t, const Reglages &r);

} // namespace particules
