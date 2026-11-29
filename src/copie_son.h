// Après l'encodage (pixane-export) : recopier le son d'origine sans le réencoder, et vérifier le fichier produit.
// N'utilise que FFmpeg (LGPL).
#pragma once

#include <string>

// Un morceau du fichier d'origine : « duree » secondes à partir de « entree », posées à « debut » dans le montage.
struct MorceauSon {
    double entree = 0, duree = 0, debut = 0;
};

// Réunit l'image de « video » (recopiée) et le son de « source » (recopié) dans « sortie ». « format » et « movflags » :
// comme ceux de l'encodage (mp4, mov, matroska…). false : impossible (message dans « erreur »).
bool copierSon(const std::string &video, const std::string &source, const MorceauSon &morceau, const std::string &sortie,
               const std::string &format, const std::string &movflags, std::string &erreur);

// Le fichier contient-il une piste de son utilisable ? (un encodeur de son qui refuse ses réglages laisse une piste vide)
bool aDuSon(const std::string &fichier);
