#pragma once
// Ce qui manquerait dans la vidéo exportée (signalé dans la fenêtre d'exportation, rien n'est bloqué).
#include <QStringList>

struct ControlePistes {
    bool aucunSon = false;     // aucun clip de son ne joue dans tout le montage
    QStringList coupees;       // pistes son coupées qui portent des clips (A1…)
    QStringList masquees;      // pistes image masquées qui portent des clips (V2…)
    QStringList videosSansSon; // vidéos visibles pendant lesquelles il n'y a aucun clip de son
    QStringList autresSons;    // fichiers à plusieurs pistes de son dont une seule est dans le montage : « clip.mkv (5.1) »
    bool operator==(const ControlePistes &) const = default;
};
