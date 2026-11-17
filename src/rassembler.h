// « Rassembler le projet » : copie le projet et tous les fichiers qu'il utilise (clips et panneau MÉDIAS) dans un
// seul dossier (<dossier>\<nom>.pixvid + <dossier>\Médias\…), pour le déplacer, l'archiver ou le donner.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <functional>

namespace rassembler {

struct Bilan {
    bool fini = false;      // tout copié et projet écrit
    bool annule = false;
    int fichiers = 0;       // fichiers copiés
    qint64 octets = 0;
    QString projet;         // chemin du projet rassemblé
    QString erreur;
    QStringList manquants;  // fichiers introuvables (laissés de côté)
};

// Fichiers utilisés par le projet (sans doublon), et leur taille totale.
QStringList fichiers(const QJsonObject &projet, qint64 *taille = nullptr);

// Copie et écrit le projet. « avance(fait, total) » est appelé pendant la copie ; s'il renvoie false, tout
// s'arrête (les fichiers déjà copiés restent).
Bilan rassembler(const QJsonObject &projet, const QString &dossier, const QString &nom,
                 const std::function<bool(qint64, qint64)> &avance = {});

} // namespace rassembler
