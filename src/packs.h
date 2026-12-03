// Packs Pixane : des LUT, des animations Lottie, des vidéos d'effets (avec ou sans transparence) et des modèles de
// titres, réunis par un utilisateur et partagés en un fichier « .pixpack » (un zip) ou un dossier. Pixane Video ne livre
// aucun pack : chacun ajoute les siens (Fichier > Packs Pixane…).
//
// Contenu : « pack.json » (facultatif : {"nom", "auteur", "licence", "description", "version"}) et des fichiers rangés
// où l'on veut, reconnus à leur extension : .cube (LUT), .json (Lottie, ou modèle de titre : description de modèle ou
// modèle enregistré par « Enregistrer comme modèle »), vidéos et images (.mp4, .mov, .webm, .mkv, .png…).
// Les packs sont copiés dans %LOCALAPPDATA%\Pixane\Pixane Video\packs\<nom>.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace packs {

struct Pack {
    QString dossier; // dossier installé
    QString nom, auteur, licence, description, version;
    QStringList luts, lotties, videos, titres; // chemins complets
    bool vide() const { return luts.isEmpty() && lotties.isEmpty() && videos.isEmpty() && titres.isEmpty(); }
};

QString racine();               // dossier des packs (essais avec PIXANE_REGLAGES : un dossier à part)
QVector<Pack> installes();      // triés par nom
Pack lire(const QString &dossier);
// Ajoute un pack (.pixpack / .zip, ou dossier) : copié dans racine() ; renvoie un message d'erreur, vide si réussi.
// « nomInstalle » : nom du pack ajouté. Un pack du même nom est remplacé.
QString installer(const QString &chemin, QString *nomInstalle = nullptr);
bool retirer(const QString &dossier);
// Fabrique un .pixpack avec les fichiers reconnus d'un dossier et la fiche donnée ; message d'erreur, vide si réussi.
QString creer(const QString &dossierSource, const QJsonObject &fiche, const QString &fichierPack);

enum class Genre { Aucun, Lut, Lottie, Video, Titre };
Genre genre(const QString &fichier); // d'après l'extension, et le contenu pour un .json
QJsonObject lireJson(const QString &fichier);

} // namespace packs
