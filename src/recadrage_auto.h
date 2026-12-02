// Recadrage automatique : quand le montage change de format (vertical 9:16, carré 1:1, 4:5…), chaque clip remplit
// l'image et le cadre suit le sujet (personnes trouvées par l'IA, sinon ce qui bouge), comme un cadreur : il reste
// immobile tant que le sujet ne s'éloigne pas, puis glisse doucement.
#pragma once

#include "moteur.h"

#include <QString>
#include <QVector>
#include <functional>

namespace recadrageauto {

struct Point {
    double t = 0;        // secondes dans le fichier
    double x = 0.5, y = 0.5; // centre du sujet (0 à 1)
    double personne = 0; // part de l'image occupée par des personnes
    bool coupe = false;  // premier instant d'un nouveau plan (changement de plan juste avant)
};

QString cheminAnalyse(const QString &source); // dans le dossier de travail
QVector<Point> lire(const QString &source);   // vide si pas encore analysé

// Analyse d'un fichier par pixane-ia (gardée dans le dossier de travail). « avance » reçoit 0 à 100 et renvoie false
// pour arrêter. Fait rien si l'analyse existe déjà.
bool analyser(const QString &source, QString *erreur, const std::function<bool(int)> &avance);

// Chemin du cadre (centre du sujet, 0 à 1, dans le sens où l'image déborde) lissé comme par un cadreur.
QVector<Point> lisser(const QVector<Point> &points, bool horizontal);

// Effets du clip avec le cadrage « remplir » et des images clés sur x (image plus large que le montage) ou y (plus
// haute) qui suivent le sujet. k = agrandissement de « remplir » (Moteur::facteurCadrage) ; horizontal : sens où
// l'image déborde. Les images clés déjà posées sur x / y sont remplacées.
Effets recadrer(const Effets &e, const QVector<Point> &points, const ClipPose &clip, double ips, double k, bool horizontal);

} // namespace recadrageauto
