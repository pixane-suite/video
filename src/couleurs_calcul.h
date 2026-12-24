// Calculs de l'étalonnage des couleurs, sans Qt : utilisés par le filtre pixane_couleur (logiciel et
// pixane-export) et par les réglages (dessin des courbes et des roues).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace couleurs {

// Une roue (ombres, tons moyens ou lumières) : point dans le cercle (x, y de -1 à 1 ; la direction donne la
// couleur, la distance la force) et niveau (-100 à 100 : plus sombre / plus clair).
struct Roue {
    double x = 0, y = 0, niveau = 0;
    bool neutre() const { return x * x + y * y < 1e-8 && niveau * niveau < 1e-8; }
    bool operator==(const Roue &) const = default;
};

// Décalage rouge / vert / bleu (somme nulle) pour un point de la roue ; la couleur dessinée à cet endroit de la
// roue est (0,5 + 0,5 × d) pour chaque canal.
void direction(double x, double y, double d[3]);

// Courbe : points (entrée, sortie) de 0 à 1, triés ; moins de deux points = droite (rien ne change).
using Courbe = std::vector<std::pair<double, double>>;
double courbe(const Courbe &c, double x);           // passe par tous les points, sans faire de bosses
void table(const Courbe &c, uint8_t sortie[256]);
Courbe lireCourbe(const char *texte);              // « x,y;x,y;… »
std::string ecrireCourbe(const Courbe &c);

// Réglages des roues -> une table par canal (appliquée après luminosité / contraste / température).
double roue(const Roue &ombres, const Roue &moyens, const Roue &lumieres, int canal, double x); // HDR : x peut dépasser 1
void tablesRoues(const Roue &ombres, const Roue &moyens, const Roue &lumieres, uint8_t sortie[3][256]);

// LUT 3D (fichier .cube) : lue une fois, gardée en mémoire.
struct Lut3d {
    int n = 0;
    std::vector<float> v; // n × n × n × 3, rouge le plus rapide (ordre du format .cube)
    double min[3] = {0, 0, 0}, max[3] = {1, 1, 1};
    void appliquer(uint8_t *px, int pixels, double force) const; // RGBA ; force de 0 à 1
    void appliquer(float *px, int pixels, double force) const;   // vidéo HDR : 255 = blanc, lumières au-dessus gardées
};
std::shared_ptr<const Lut3d> lut(const std::string &chemin); // nullptr si illisible

} // namespace couleurs
