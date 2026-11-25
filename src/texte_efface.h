// Enlever un texte d'un clip (titre, nom d'artiste, logo) : la partie du fichier utilisée par le clip est refaite en
// arrière-plan par pixane-ia.exe (voir ia_texte.cpp) ; seul ce qui change est gardé, dans le dossier de travail
// (travail\texte, fichier .texte) ; le filtre pixane_texte le recolle sur l'image à la lecture et à l'exportation.
// Le fichier d'origine n'est jamais modifié : retirer les zones rend l'image d'origine.
#pragma once

#include <QObject>
#include <QRectF>
#include <QString>
#include <QVector>

class QProcess;

namespace texteefface {

// Ce qu'il faut calculer pour un fichier et des zones (fractions de l'image) : la partie t0 – t1 (secondes du fichier).
struct Travail {
    QString source;
    QString fichier; // résultat (.texte)
    QVector<QRectF> zones;
    int mode = 0;    // 0 = lettres, 1 = bloc, 2 = rectangle
    double t0 = 0, t1 = 0;
};

QString nomMode(int mode); // « lettres », « bloc », « rectangle » (pour pixane-ia)
QString chemin(const QString &source, const QVector<QRectF> &zones, int mode); // qu'il existe ou non
// Le fichier existe et contient toutes les images de t0 à t1.
bool pret(const QString &fichier, double t0, double t1);

// Zones et image d'un fichier à une seconde (pixane-ia reperer) ; false si impossible (message dans « erreur »).
bool reperer(const QString &source, double seconde, QString &image, QVector<QRectF> &zones, QString &erreur);

} // namespace texteefface

class FileTextes : public QObject
{
    Q_OBJECT
public:
    explicit FileTextes(QObject *parent = nullptr);
    ~FileTextes() override;

    void demander(const texteefface::Travail &t); // rien s'il est fait, en cours ou en attente (même fichier)
    void toutArreter();
    int restantes() const;
    int pourcentEnCours() const { return m_pourcent; }
    bool attendu(const QString &fichier) const;

signals:
    void pret(const QString &fichier);
    void echec(const QString &fichier, const QString &erreur);
    void avance();

private:
    void suivante();
    void termine(int code);

    QVector<texteefface::Travail> m_file;
    texteefface::Travail m_actuel;
    QProcess *m_processus = nullptr;
    QString m_journal;
    int m_pourcent = 0;
};
