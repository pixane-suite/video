// Effets Pixane ajoutés à un clip (pile d'effets, filtre MLT pixane_pile) : calculs sans Qt, aussi utilisés par
// pixane-export. Images RGBA 8 bits ; les tailles suivent la hauteur de l'image (même rendu dans l'aperçu réduit et à
// l'exportation). Les noms affichés (français / anglais) sont dans effets_noms.cpp.
#pragma once

#include <utility>

#include <cstdint>
#include <string>
#include <vector>

namespace effets {

struct Reglage {
    const char *cle;
    double min, max, defaut;
    int choix = 0; // > 0 : liste de choix (0 à choix-1) au lieu d'un curseur
};

struct Definition {
    const char *id;
    const char *categorie; // lumiere, flou, deformation, style, retro
    std::vector<Reglage> reglages;
};

const std::vector<Definition> &catalogue();
const Definition *definition(const std::string &id);
std::vector<double> valeursParDefaut(const std::string &id); // aussi pour « ofx:… »
bool estOfx(const std::string &id);                      // effet d'un plugin OpenFX (voir ofx_hote.h)
bool estSon(const std::string &id);                      // effet du son (« son_… », catégorie « son »)

// Effet du son -> filtres de FFmpeg (module avformat de MLT : « avfilter.<nom> », réglages « av.<clé> »), dans l'ordre.
struct FiltreSon {
    std::string nom;
    std::vector<std::pair<std::string, std::string>> reglages;
};
std::vector<FiltreSon> filtresSon(const std::string &id, const std::vector<double> &valeurs);

// Applique l'effet « id » (valeurs dans l'ordre de ses réglages ; manquantes = par défaut). temps en secondes (effets
// qui bougent), graine : change à chaque image (bruit, poussière…). Renvoie false si l'effet est inconnu.
bool appliquer(const std::string &id, uint8_t *px, int l, int h, const std::vector<double> &valeurs, double temps,
               uint32_t graine);
// La même chose sur une vidéo HDR : 255 = blanc normal, les lumières HDR vont au-dessus. Pas les plugins OpenFX (8 bits).
bool appliquer(const std::string &id, float *px, int l, int h, const std::vector<double> &valeurs, double temps,
               uint32_t graine);

// Pile écrite dans une propriété MLT : « id v1 v2 …;id v1 … » (effets désactivés non écrits).
struct Element {
    std::string id;
    std::vector<double> valeurs;
};
std::vector<Element> lirePile(const std::string &texte);
std::string ecrirePile(const std::vector<Element> &pile);

} // namespace effets
