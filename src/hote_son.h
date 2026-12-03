// Hôte des plugins audio VST3 (kit de Steinberg, MIT) et CLAP (MIT), sans Qt : utilisé par le filtre MLT
// « pixane_plugins » (dans Pixane Video et pixane-export) et par pixane-plugins.exe (recherche des plugins et fenêtre de
// réglage, dans un processus à part : un plugin qui plante n'emporte pas le logiciel).
// Seuls les effets sont pris (pas les instruments). Le son passe en blocs de nombres flottants, canaux entrelacés.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hoteson {

struct Description {
    std::string genre;  // « vst3 » ou « clap »
    std::string chemin; // fichier .clap, ou fichier / dossier .vst3 (UTF-8)
    std::string id;     // identifiant de la classe (VST3 : UID en texte ; CLAP : id du plugin)
    std::string nom, editeur, categorie;
};

// effets que contient un fichier de plugin (le charge : à faire dans pixane-plugins.exe)
std::vector<Description> decrire(const std::string &chemin, std::string *erreur = nullptr);

struct Parametre {
    uint32_t id = 0;
    std::string nom, unite;
    double valeur = 0, defaut = 0; // 0 à 1
    int pas = 0;                   // nombre de crans (0 : continu)
};

class Instance
{
public:
    virtual ~Instance() = default;
    // plugin prêt à traiter le son (fréquence, canaux, bloc le plus long)
    static std::unique_ptr<Instance> creer(const std::string &genre, const std::string &chemin, const std::string &id,
                                           double frequence, int canaux, int blocMax, std::string *erreur = nullptr);

    virtual bool chargerEtat(const std::string &octets) = 0;
    virtual std::string etat() = 0;
    virtual void traiter(float *entrelace, int echantillons, int canaux) = 0; // en place ; échantillons <= blocMax
    virtual void reprendre() = 0;                                             // après un saut : mémoires vidées

    virtual std::vector<Parametre> parametres() = 0;
    virtual void reglerParametre(uint32_t id, double normalise) = 0;
    virtual std::string texte(uint32_t id, double normalise) = 0;

    virtual bool aFenetre() = 0;
    virtual bool ouvrirFenetre(void *hwnd, int &largeur, int &hauteur) = 0; // pixels de l'écran
    virtual void fermerFenetre() = 0;
    virtual void tache() {} // appelé souvent sur le fil principal (réglages venus de la fenêtre du plugin, etc.)

    std::function<void(int, int)> redimensionner; // le plugin veut une autre taille de fenêtre
    std::function<void()> modifie;                // un réglage a changé dans la fenêtre du plugin
};

std::unique_ptr<Instance> creerVst3(const std::string &chemin, const std::string &id, double frequence, int canaux,
                                    int blocMax, std::string *erreur);
std::unique_ptr<Instance> creerClap(const std::string &chemin, const std::string &id, double frequence, int canaux,
                                    int blocMax, std::string *erreur);
std::vector<Description> decrireVst3(const std::string &chemin, std::string *erreur);
std::vector<Description> decrireClap(const std::string &chemin, std::string *erreur);

std::string base64(const std::string &octets);
std::string debase64(const std::string &texte);

// Liste de plugins d'une piste pour le filtre MLT : une ligne par plugin, « genre \t chemin \t id \t état en base64 »
struct Element {
    std::string genre, chemin, id, etat; // état : octets
};
std::string ecrireListe(const std::vector<Element> &l);
std::vector<Element> lireListe(const std::string &texte);

} // namespace hoteson
