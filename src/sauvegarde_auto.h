// Fichier de sauvegarde automatique de cette fenêtre : chaque Pixane Video ouvert a le sien (sauvegarde-auto.pixvid,
// sauvegarde-auto-2.pixvid…), gardé par un verrou (.verrou) tant qu'il tourne. Un fichier sans verrou vient d'un
// programme qui ne s'est pas fermé normalement : il est pris en premier, pour être proposé au démarrage.
#pragma once

#include <QString>

#include <memory>

class QLockFile;

class SauvegardeAuto
{
public:
    SauvegardeAuto();
    ~SauvegardeAuto();

    // dans « dossier » ; toujours le même tant que le dossier ne change pas
    QString fichier(const QString &dossier);

private:
    std::unique_ptr<QLockFile> m_verrou;
    QString m_dossier, m_fichier;
};
