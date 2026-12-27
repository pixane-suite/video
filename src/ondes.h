// Formes d'onde des sons : crête du son de chaque fichier, 100 valeurs par seconde (0 à 255), calculées dans un
// fil à part (un fichier à la fois) et gardées dans le dossier de travail (travail\ondes) pour les fois suivantes.
#pragma once

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <atomic>
#include <thread>

class Ondes : public QObject
{
    Q_OBJECT
public:
    static constexpr int PAR_SECONDE = 100;
    static Ondes &instance();

    // Crêtes d'un fichier ; vide si elles ne sont pas encore prêtes (le calcul est alors lancé).
    QByteArray pics(const QString &chemin);
    // Crêtes de chaque canal (5.1, 7.1…) ; vide si elles ne sont pas encore prêtes.
    QVector<QByteArray> picsCanaux(const QString &chemin);
    bool impossible(const QString &chemin); // pas de son lisible dans ce fichier
    void oublier();          // dossier de travail vidé : tout est à refaire
    void arreter();          // à la fermeture du logiciel

signals:
    void pretes(const QString &chemin);

private:
    Ondes() = default;
    ~Ondes() override;
    void travailler();
    static QByteArray calculer(const QString &chemin, const std::atomic_bool &arret);

    QMutex m_verrou;
    QHash<QString, QByteArray> m_pics;
    QHash<QString, QVector<QByteArray>> m_canaux;
    QSet<QString> m_impossibles;   // fichiers sans son lisible
    QStringList m_file;
    std::thread m_fil;
    bool m_filActif = false;
    std::atomic_bool m_arret{false};
};
