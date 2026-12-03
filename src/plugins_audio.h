// Plugins audio VST3 / CLAP connus de Pixane Video : dossiers où les chercher, recherche (un fichier à la fois par
// pixane-plugins.exe : un plugin qui plante est seulement laissé de côté), liste gardée d'une fois à l'autre.
#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

namespace pluginsaudio {

struct Plugin {
    QString genre, chemin, id, nom, editeur, categorie;
};

QStringList dossiers();   // VST3 et CLAP de Windows (communs et de l'utilisateur), dossier des Préférences, CLAP_PATH
QStringList fichiers();   // fichiers / dossiers .vst3 et fichiers .clap trouvés dans ces dossiers
QString programme();      // pixane-plugins.exe
QVector<Plugin> connus(); // liste gardée de la dernière recherche
bool chercheUneFois();    // une recherche a déjà été faite
// Cherche les effets de chaque fichier ; « avancement » (fait, total, fichier) renvoie false pour arrêter.
QVector<Plugin> chercher(const std::function<bool(int, int, const QString &)> &avancement = {});

} // namespace pluginsaudio
