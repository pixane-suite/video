// Spectres des sons pour le visualiseur audio : 64 bandes, 60 valeurs par seconde, calculés dans un fil à part
// (un fichier à la fois) et gardés dans le dossier de travail (travail\spectres) pour les fois suivantes.
// Format du fichier : voir visu_dessin.h.
#pragma once

#include <QHash>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QStringList>

#include <atomic>
#include <functional>
#include <thread>

class Spectres : public QObject
{
    Q_OBJECT
public:
    static Spectres &instance();

    // Fichier du spectre s'il est prêt ; sinon vide (le calcul est alors lancé, signal « pret » à la fin).
    QString fichier(const QString &chemin);
    bool impossible(const QString &chemin); // pas de son lisible
    void oublier();  // dossier de travail vidé
    void arreter();  // à la fermeture du logiciel

    // Calcule et écrit le spectre (pour les essais, ou en direct) ; false si le fichier n'a pas de son lisible.
    static bool calculer(const QString &chemin, const QString &sortie, const std::atomic_bool &arret);
    static QString fichierCache(const QString &chemin);

signals:
    void pret(const QString &chemin);

private:
    Spectres() = default;
    ~Spectres() override;
    void travailler();

    QMutex m_verrou;
    QSet<QString> m_prets, m_impossibles;
    QStringList m_file;
    std::thread m_fil;
    bool m_filActif = false;
    std::atomic_bool m_arret{false};
};
