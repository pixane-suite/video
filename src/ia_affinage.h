// Ce que LaMa invente, redessiné à pleine définition par Flux Fill dans le moteur IA de la Suite (ComfyUI, déjà
// installé pour Pixane Photo). Voir ia_affinage.cpp.
#pragma once

#include <cstdint>
#include <string>

#include <opencv2/core.hpp>

namespace affinage {

struct Adresse {
    std::wstring hote = L"127.0.0.1";
    unsigned short port = 0;
    std::string modele;       // fichier Flux Fill
    bool gguf = false;        // modèle compressé (extension ComfyUI-GGUF)
    double force = 0.6;
    bool actif() const { return port != 0 && !modele.empty(); }
};

// « port|modèle|gguf ou complet|force » (donné par Pixane Video : « affiner=… »), ou PIXANE_AFFINER si vide (essais)
Adresse lire(const std::string &texte);

// bgr : zone autour du trou, déjà remplie par LaMa ; trous : 255 = inventé. Rend l'image affinée (vide si erreur :
// moteur absent, modèle manquant…).
cv::Mat affiner(const Adresse &a, const cv::Mat &bgr, const cv::Mat &trous, uint64_t graine);

// demande au moteur de décharger ses modèles (seulement s'il a servi)
void liberer();

extern Adresse adresse; // celle de la ligne de commande

} // namespace affinage
