// Import d'un montage exporté par un autre logiciel (Adobe Premiere Pro, DaVinci Resolve…) :
// - Final Cut Pro XML (« xmeml », Fichier > Exporter > Final Cut Pro XML dans Premiere) ;
// - EDL CMX 3600 (Fichier > Exporter > EDL).
// Les clips sont ajoutés au montage ouvert (une seule étape d'annulation). Le son d'une vidéo suit son image ;
// les sons seuls vont sur des pistes audio à part. Les fondus enchaînés deviennent des transitions « fondu ».
// Les effets, titres et changements de vitesse de l'autre logiciel ne sont pas repris.
#pragma once

#include <QString>
#include <QStringList>

class Moteur;

namespace importation {

struct Resultat {
    bool lu = false;            // fichier reconnu
    int clips = 0;              // clips posés
    int transitions = 0;
    QStringList manquants;      // fichiers introuvables
    int ignores = 0;            // éléments sans fichier (titres, générateurs) ou désactivés
    QString erreur;
};

// Lit le fichier (.xml ou .edl) et pose son contenu dans le montage, à partir de la position donnée.
// « medias » : fichiers déjà connus (panneau MÉDIAS), pour retrouver ceux d'une EDL qui ne donne que leur nom.
Resultat importer(const QString &fichier, Moteur &m, int position, const QStringList &medias = {});

} // namespace importation
