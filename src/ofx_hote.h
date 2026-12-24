// Plugins OpenFX (effets d'autres éditeurs, gratuits ou achetés, installés par l'utilisateur) : Pixane Video sert
// d'« hôte » grâce à la bibliothèque HostSupport de l'OpenFX SDK (BSD-3). Sans Qt : aussi utilisé par pixane-export.
// Dossiers lus : variable OFX_PLUGIN_PATH (dossiers séparés par « ; », réglée par le logiciel) et le dossier standard
// de Windows (C:\Program Files\Common Files\OFX\Plugins). Images échangées en RGBA flottant (ou 8 bits si le plugin
// ne sait faire que ça), contexte « filtre ».
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ofx {

enum class Type { Reel, Entier, Case, Choix, Couleur, CouleurAlpha, Reel2D, Entier2D };

struct Parametre {
    std::string nom, libelle;
    Type type = Type::Reel;
    int dimensions = 1;        // nombre de valeurs (couleur : 3, 2D : 2…)
    double min = 0, max = 1;   // bornes d'affichage
    std::vector<double> defaut;
    std::vector<std::string> choix;
};

struct Plugin {
    std::string id;      // identifiant OpenFX (ex. net.sf.openfx.invertPlugin)
    std::string libelle; // nom affiché
    std::string groupe;  // classement donné par l'éditeur (ex. « Color »)
    std::vector<Parametre> parametres;
    int nombreValeurs() const;
};

// Plugins « filtre » trouvés (recherchés une seule fois ; rechercher() pour relire les dossiers).
const std::vector<Plugin> &plugins();
void rechercher();
const Plugin *plugin(const std::string &id);
std::vector<double> valeursParDefaut(const std::string &id);

// Applique le plugin à une image RGBA 8 bits (non prémultipliée). « valeurs » : toutes les valeurs des paramètres à la
// suite (voir Parametre::dimensions). temps en images. false si le plugin manque ou refuse.
bool appliquer(const std::string &id, uint8_t *px, int l, int h, const std::vector<double> &valeurs, double temps);
// La même en « float » (0 à 255 = normal, au-dessus = lumières HDR, resserrées pour le plugin puis rouvertes)
bool appliquer(const std::string &id, float *px, int l, int h, const std::vector<double> &valeurs, double temps);

// Préfixe des effets OpenFX dans la pile d'effets de Pixane (« ofx:identifiant »).
inline const char *PREFIXE = "ofx:";

} // namespace ofx
