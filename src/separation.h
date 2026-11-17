// Séparation de la voix et de la musique d'un fichier (intelligence artificielle HT-Demucs, sur cet ordinateur).
// Calculée une fois par fichier, en arrière-plan, dans deux processus séparés : 1) le son du fichier est préparé
// (pixane-export, 44 100 Hz stéréo), 2) pixane-ia sépare la voix ; résultat gardé dans le dossier de travail
// (travail\voix\<empreinte>-voix.wav et -musique.wav). Un clip de son peut ensuite jouer « sans la voix » ou « la
// voix seule » (Moteur::separerSon) ; tant que ce n'est pas prêt, il joue le son d'origine.
#pragma once

#include <QObject>
#include <QStringList>

class QProcess;

class Separations : public QObject
{
    Q_OBJECT
public:
    static Separations &instance();

    // Fichier du son séparé (mode « sans_voix » ou « voix ») s'il est prêt, sinon vide.
    static QString fichier(const QString &source, const QString &mode);
    static bool prete(const QString &source);
    void demander(const QString &source); // ajoute le fichier à la file (s'il n'est pas déjà prêt)
    bool attendu(const QString &source) const { return m_file.contains(source); }
    void arreter();                       // fin du logiciel : le calcul en cours est abandonné

signals:
    void avancement(const QString &source, int pourcent);
    void pret(const QString &source);
    void echec(const QString &source, const QString &erreur);

private:
    Separations() = default;
    void suivant();
    void lireSortie();
    void termine(int code);

    QStringList m_file;      // en tête : le fichier en cours
    QProcess *m_processus = nullptr;
    int m_etape = 0;         // 1 : son préparé, 2 : séparation
    QString m_entree, m_journal;
};
