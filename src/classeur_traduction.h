// Fichier de traduction pour les traducteurs (même fichier dans Pixane Video et Pixane Motion, comme TwinPanel) :
// un classeur Excel .xlsx écrit et relu ici, sans bibliothèque en plus (un zip avec quelques fichiers XML), qui
// s'ouvre dans Excel, LibreOffice ou Google Sheets sans souci de séparateur ni d'accents. Trois colonnes : français,
// anglais, traduction ; le code de la langue est dans l'en-tête de la troisième : « … (nl — Nederlands) ».
// Un fichier .json (texte français -> traduction) est accepté aussi.
#pragma once

#include <QHash>
#include <QString>

namespace classeur {

// En-tête de la troisième colonne : « Traduction / Translation (nl — Nederlands) ».
QString entete(const QString &code);
// « pixane-video-nl.xlsx »
QString nomPropose(const QString &logiciel, const QString &code);

// Écrit le classeur : chaque texte anglais avec son français, et la traduction déjà faite s'il y en a une.
// Renvoie un message d'erreur, vide si tout va bien.
QString ecrire(const QString &chemin, const QString &code, const QString &feuille,
               const QHash<QString, QString> &anglais, const QHash<QString, QString> &existant);

struct Lu
{
    QString code;                  // vide : langue introuvable
    QHash<QString, QString> textes; // pas encore nettoyés
    QString erreur;                // vide si tout va bien
};
// Relit un fichier de traduction (.xlsx ou .json), quelle que soit la façon dont Excel ou LibreOffice l'a enregistré
// (textes partagés, en ligne ou mis en forme, colonnes vides sautées). Protections : taille, pas de DTD.
Lu lire(const QString &chemin);

// « … (nl — Nederlands) » -> « nl »
QString codeDeLEntete(const QString &entete);

} // namespace classeur
