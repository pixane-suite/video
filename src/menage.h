// Ménage du dossier de travail (Christophe, 21/12/2026), réglé dans Préférences > Dossiers : les fichiers refaits
// automatiquement (aperçu calculé, copies allégées, formes d'onde, vignettes, spectres) qui n'ont pas servi depuis un
// nombre de jours choisi sont effacés au démarrage, en arrière-plan ; l'aperçu calculé peut aussi avoir une taille
// maximale (les plus anciens partent d'abord). Les calculs de l'IA (textes enlevés, voix séparées, détourage, sous-titres)
// ne sont jamais touchés : longs à refaire.
#pragma once

#include <QStringList>

namespace menage {

bool actif();          // ménage des vieux fichiers (oui de base)
int jours();           // pas servis depuis… (30 de base)
bool limiteActive();   // taille maximale de l'aperçu calculé (non de base)
int limiteGo();        // en Go (20 de base)
void regler(bool actif, int jours, bool limite, int go);

// « gardes » : début du nom des fichiers du montage ouvert (empreintes des médias, morceaux de l'aperçu) : jamais
// effacés, et marqués comme servis aujourd'hui. Les deux tournent en arrière-plan, l'un après l'autre.
void lancer(const QStringList &gardes);
void toucher(const QStringList &gardes);

// le travail lui-même (sans thread) : pour les essais ; renvoie le nombre de fichiers effacés
int faire(const QString &travail, const QStringList &gardes, int jours, qint64 limiteApercu);

} // namespace menage
