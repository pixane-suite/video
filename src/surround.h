// 5.1 créé à partir d'un son stéréo (pixane-export), et fichier à deux pistes de son.
//
// Tout ce qui part au centre et à l'arrière est retiré des enceintes avant : le mélange en stéréo fait par un appareil
// 2.0 (avant + 0,707 × centre + 0,707 × arrière, caisson ignoré) redonne le son d'origine.
//   simple : le son commun à gauche et à droite (la voix, souvent) va au centre, l'ambiance à l'arrière ;
//   ia     : la voix séparée (HT-Demucs, pixane-ia) va au centre, une partie des instruments à l'arrière.
// N'utilise que FFmpeg (LGPL).
#pragma once

#include <functional>
#include <string>

struct ReglagesSurround {
    std::string codec = "ac3";    // codec FFmpeg de la piste 5.1
    int debit = 448;              // kb/s
    double arriere = 0.5;         // force de l'arrière, 0 à 1
    bool stereoDefaut = false;    // piste lue d'office : la stéréo, sinon le 5.1
    bool stereo = true;           // garder aussi la stéréo d'origine
    std::string codecStereo = "aac";
    int debitStereo = 320;
};

// Son stéréo -> 5.1 (six canaux en flottants, 48 000 Hz, dans « sortie »). « voix » et « autres » : sons séparés par
// l'IA, vides pour le calcul simple. « crete » : la plus forte valeur écrite.
bool creerSurround(const std::string &son, const std::string &voix, const std::string &autres, double arriere,
                   const std::string &sortie, double &crete, std::string &erreur,
                   const std::function<void(double)> &avance = {});

// Son -> WAV 16 bits stéréo 44 100 Hz, pour pixane-ia.
bool sonPourIa(const std::string &son, const std::string &sortie, std::string &erreur);

// Image de « video » (recopiée), piste 5.1 (« mix ») et stéréo (« son »), encodées, dans « sortie ».
bool assemblerSurround(const std::string &video, const std::string &mix, double crete, const std::string &son,
                       const ReglagesSurround &r, const std::string &sortie, const std::string &format,
                       const std::string &movflags, std::string &erreur);

// Vidéo finie : ajoute une piste 5.1 (« mix », qui commence à « debut » secondes) sans rien réencoder d'autre : image, sons,
// sous-titres, chapitres et informations sont recopiés. Le fichier écrit est ensuite relu : image et sons doivent être
// identiques à ceux de l'original. « avance » : 0 à 1.
bool ajouterSurround(const std::string &video, const std::string &mix, double crete, double debut, const ReglagesSurround &r,
                     const std::string &sortie, const std::string &format, const std::string &movflags, std::string &erreur,
                     const std::function<void(double)> &avance);

// Ce que contient une vidéo finie : canaux de son les plus nombreux (0 : pas de son), début du son choisi, durée.
struct VideoFinie {
    bool lisible = false, image = false;
    int canaux = 0;
    double debut = 0, duree = 0;
};
VideoFinie lireVideoFinie(const std::string &fichier);
