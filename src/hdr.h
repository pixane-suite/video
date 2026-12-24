// HDR (HDR10 = courbe PQ, HLG) : ce que dit un fichier vidéo, et ce que le montage permet (24/12/2026).
// Une vidéo HDR coupée, déplacée ou superposée est exportée en HDR ; titres, photos et vidéos normales sont convertis en
// étant posés (hdr_normal.h) ; effets, fondus, transitions et modes de fusion sont calculés en lumières HDR (image de
// travail, filtres_pixane.cpp). Pas encore : texte enlevé et plugins OpenFX sur une vidéo HDR, HDR10 et HLG mélangés : le
// montage est alors refusé en HDR, avec la raison. « Convertir en HDR » : clip normal aux lumières étendues
// (hdr_etendre.h, Effets::lumieresHdr), calculé seulement à l'exportation HDR.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace hdr {

struct Infos {
    QString genre;     // « pq » (HDR10), « hlg », ou vide (normal)
    int bits = 0;      // profondeur de l'image (8, 10, 12…), 0 = inconnue
    QString mastering; // écran de référence, au format de pixane-export (voir proprietes), vide si absent
    int maxCll = 0, maxFall = 0; // luminosité maximale d'un point, moyenne maximale d'une image (nits), 0 = absentes
    bool operator==(const Infos &) const = default;
};
Infos lire(const QString &chemin); // retenu tant que le fichier ne change pas

QString nom(const QString &genre); // « HDR10 », « HLG », « SDR »

// Ce que le montage permet
struct Controle {
    QString genre;      // HDR commun à toutes ses vidéos HDR ; vide : aucune
    QStringList bloque; // ce qui empêche l'exportation en HDR (vide : possible)
    QString mastering;
    int maxCll = 0, maxFall = 0;
    bool converti = false; // aucune vidéo HDR : clips normaux « convertis en HDR » (hdr_etendre.h)
    bool possible() const { return !genre.isEmpty() && bloque.isEmpty(); }
    QStringList proprietes() const; // pour pixane-export : luminosité de référence reprise des fichiers
    QJsonObject json() const;
    static Controle depuis(const QJsonObject &o);
};

} // namespace hdr
