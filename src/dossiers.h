// Dossiers de Pixane Video, réglables dans Édition > Préférences (enregistrés dans le registre, clés « dossiers/… »).
#pragma once

#include <QSet>
#include <QString>

namespace dossiers {

enum class Genre { Projets, Travail, Exportations, Sauvegardes, PluginsOfx, PluginsAudio };

QString defaut(Genre g);              // dossier proposé de base
QString dossier(Genre g);             // dossier réglé (ou celui de base), sans le créer
void regler(Genre g, const QString &chemin); // vide : revenir au dossier de base

QString projets();                    // Documents\Pixane Video
QString exportations();               // Vidéos (le dernier dossier choisi pour un export)
QString sauvegardes();                // %LOCALAPPDATA%\Pixane\Pixane Video\sauvegardes
// Dossier de travail (%LOCALAPPDATA%\Pixane\Pixane Video\travail) : images des titres, motifs des transitions,
// montages envoyés à l'exportation ; plus tard les fichiers allégés (proxys). « sous » : sous-dossier, créé au besoin.
QString travail(const QString &sous = QString());
// Plugins OpenFX : dossier réglé (%LOCALAPPDATA%\Pixane\Plugins OpenFX de base) mis dans la variable OFX_PLUGIN_PATH
// (lue par ofx_hote, héritée par pixane-export), en plus du dossier standard de Windows. À appeler au démarrage et
// après un changement dans les Préférences.
void reglerPluginsOfx();

// Nom court tiré du chemin, de la taille et de la date d'un fichier (copies allégées, formes d'onde) :
// un fichier remplacé a un nouveau nom.
QString empreinte(const QString &fichier);

qint64 taille(const QString &chemin); // place prise par un dossier (octets)
bool vider(const QString &chemin, const QSet<QString> &garder = {});    // efface le contenu d'un dossier (pas le dossier)

} // namespace dossiers
