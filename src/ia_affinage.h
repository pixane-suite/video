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
    bool entiere = false;     // rendre toute l'image du moteur, pas seulement le trou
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

// Outils d'échange avec le moteur (servent aussi à la finition vidéo, ia_video.inc)
std::string requete(const Adresse &a, const wchar_t *methode, const std::wstring &chemin, const std::string &corps = {},
                    const std::wstring &entetes = {}, int *statut = nullptr);
std::string valeur(const std::string &json, const std::string &cle, size_t depuis = 0);
std::wstring large(const std::string &s);
cv::Mat dePng(const std::string &data);
extern Adresse servi; // moteur qui a reçu un travail (libéré par liberer())

// Moteur commun à la Suite (Pixane Photo peut être ouvert en même temps) : avant un gros calcul, attendre que le moteur
// ait fini le travail d'un autre logiciel, puis faire de la place en mémoire vive si besoin (voir ia_affinage.cpp).
void preparer(const Adresse &a, double besoinGo);
bool occupe(const Adresse &a);
double placeManquante(double besoinGo, double carteGo, double libre);

} // namespace affinage
