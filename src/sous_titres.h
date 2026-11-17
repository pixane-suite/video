// Sous-titres : création automatique (reconnaissance de la parole par pixane-ia.exe, modèle Whisper), fichiers
// .srt (importer, exporter). Les sous-titres sont des titres « Sous-titre (paroles) » posés sur une piste vidéo à
// eux : on les corrige comme n'importe quel titre, et ils sont incrustés dans la vidéo exportée (sauf si leur piste
// est cachée).
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVector>

class Moteur;
class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QProcess;
class QCryptographicHash;

struct SousTitre {
    int debut = 0;   // en images, sur la ligne de temps
    int fin = 0;     // première image après le sous-titre
    QString texte;
    bool operator==(const SousTitre &s) const = default;
};

namespace soustitres {

// Modèle de reconnaissance de la parole : Whisper large-v3-turbo (OpenAI, licence MIT), version ggml de whisper.cpp,
// rangé dans le dossier commun de la suite : %LOCALAPPDATA%\Pixane\modeles.
QString dossierModeles();
QString cheminModele();
bool modeleInstalle();
qint64 tailleModele();     // octets à télécharger
QString urlModele();
QString empreinteModele(); // SHA-256 attendu

// Langues proposées pour la parole (code ISO, nom dans sa langue) ; « auto » = détectée. Whisper en connaît 99 :
// la liste peut grandir sans rien changer d'autre.
struct Langue {
    QString code;
    QString nom;
};
QVector<Langue> langues();

// Fichiers .srt (SubRip) : temps convertis selon la cadence du montage.
QVector<SousTitre> lireSrt(const QString &fichier, double ips, QString *erreur = nullptr);
bool ecrireSrt(const QString &fichier, const QVector<SousTitre> &st, double ips);

// Lit le résultat de pixane-ia.exe (temps en millisecondes) ; « decalage » : image du montage du début du son.
QVector<SousTitre> lireResultat(const QString &fichierJson, double ips, QString *langue = nullptr);

QString programme(); // chemin de pixane-ia.exe

} // namespace soustitres

// Téléchargement du modèle (une seule fois ; reprise impossible : fichier .part effacé si on annule).
class TelechargementModele : public QObject
{
    Q_OBJECT
public:
    explicit TelechargementModele(QObject *parent = nullptr);
    ~TelechargementModele() override;
    void demarrer();
    void annuler();
    bool enCours() const { return m_reponse != nullptr; }

signals:
    void progression(qint64 recu, qint64 total);
    void fini(bool reussi, const QString &erreur);

private:
    void finir(bool reussi, const QString &erreur);

    QNetworkAccessManager *m_reseau = nullptr;
    QNetworkReply *m_reponse = nullptr;
    QFile *m_fichier = nullptr;
    QCryptographicHash *m_empreinte = nullptr;
};

// Création des sous-titres d'un montage : 1) le son du montage est extrait (pixane-export.exe), 2) la parole est
// reconnue (pixane-ia.exe). Tout se passe dans des processus séparés.
class Transcription : public QObject
{
    Q_OBJECT
public:
    explicit Transcription(QObject *parent = nullptr);
    ~Transcription() override;
    // langue : code ISO ou « auto » ; lettres : longueur maximale d'une ligne (0 = phrases entières)
    bool demarrer(Moteur &moteur, const QString &langue, int lettres);
    void annuler();
    bool enCours() const;

signals:
    void etape(const QString &texte);
    void progression(int pourcent);               // ensemble des deux étapes
    void materiel(const QString &nom);            // carte graphique ou processeur utilisé
    void fini(const QVector<SousTitre> &st, const QString &langue);
    void echec(const QString &erreur);

private:
    void lancerReconnaissance();
    void lireSortie();
    void termine(int code);

    QProcess *m_processus = nullptr;
    int m_etape = 0; // 1 : son, 2 : reconnaissance
    QString m_dossier, m_son, m_resultat, m_langue;
    int m_lettres = 42;
    double m_ips = 25;
    QString m_journal;
    bool m_annule = false;
};
