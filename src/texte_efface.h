// Enlever un texte d'un clip (titre, nom d'artiste, logo) : la partie du fichier utilisée par le clip est refaite en
// arrière-plan par pixane-ia.exe (voir ia_texte.cpp) ; seul ce qui change est gardé, dans le dossier de travail
// (travail\texte, fichier .texte) ; le filtre pixane_texte le recolle sur l'image à la lecture et à l'exportation.
// Le fichier d'origine n'est jamais modifié : retirer les zones rend l'image d'origine.
#pragma once

#include <QImage>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QSet>
#include <QVector>

class QProcess;

namespace texteefface {

// Une couche : un texte enlevé (zones choisies en une fois et mode). Les couches s'ajoutent les unes après les autres
// (enlever un texte, puis un autre…) ; chacune est calculée sur l'image où les précédentes sont déjà enlevées.
struct Couche {
    QVector<QRectF> zones; // fractions de l'image
    int mode = 0;          // 0 = lettres, 1 = bloc, 2 = rectangle
    QImage pinceau;        // zone peinte à la main (gris, blanc = zone ; toute l'image, petite taille), ou vide
    double debut = -1;     // partie à traiter (secondes du fichier) ; -1 : depuis le début / jusqu'à la fin du clip
    double fin = -1;
    bool suite = false; // partie suivante de la couche d'avant (même élément, un peu plus tard) : elles se connaissent
    double suivi = -1; // élément qui bouge, suivi image par image : montré à cette seconde du fichier ; -1 : pas suivi
    bool fines = false; // suivi : parties fines comprises (cordes, fils) : toute la silhouette tendue autour de l'élément
    // Partie a – b du fichier réduite à celle de la couche ; false s'il n'en reste rien.
    bool limiter(double &a, double &b) const;
    bool operator==(const Couche &) const = default;
    bool vide() const; // ni rectangle ni zone peinte
};

// Ce qu'il faut calculer pour un fichier et des zones (fractions de l'image) : la partie t0 – t1 (secondes du fichier).
struct Travail {
    QString source;
    QString fichier; // résultat (.texte)
    QVector<QRectF> zones;
    int mode = 0;    // 0 = lettres, 1 = bloc, 2 = rectangle
    double t0 = 0, t1 = 0;
    QImage pinceau;    // zone peinte (voir Couche)
    QStringList avant; // résultats des couches précédentes (recollés avant le calcul)
    double debut = -1, fin = -1; // partie choisie (voir Couche)
    double suivi = -1;
    bool fines = false;
    QVector<Couche> interdits;   // parties suivantes de la série : rien n'y est pris comme décor
};

QString nomMode(int mode);
// Au moins 4 % de l'image (ou zone peinte) : le décor peut être redessiné en une seule image (ia_plaque.inc).
bool grandElement(const QVector<QRectF> &zones, const QImage &pinceau);
// Zone peinte <-> texte (PNG en base 64, pour le projet).
QString pinceauVersTexte(const QImage &pinceau);
QImage pinceauDepuisTexte(const QString &texte); // « lettres », « bloc », « rectangle » (pour pixane-ia)
QString chemin(const QString &source, const QVector<QRectF> &zones, int mode); // qu'il existe ou non (1re couche)
// Résultat de la couche n° « rang » (dépend aussi des couches d'avant).
QString chemin(const QString &source, const QVector<Couche> &couches, int rang);
// Élément suivi : fichier de ses masques (calculé ou non), et de quoi le demander à pixane-ia.
QString cheminMasques(const QString &source, const Couche &c);
QStringList commandeSuivi(const QString &source, const Couche &c, double t0, double t1, const QStringList &avant);
// Masque de l'élément suivi à une seconde du fichier (gris, blanc = élément) ; vide si pas calculé.
struct Suivi {
    int premiere = 0;
    double ips = 25;
    QSize taille;
    QVector<QByteArray> z;
    bool ouvrir(const QString &fichier);
    QImage masque(double seconde) const;
    int absents() const; // images où il n'est pas trouvé
};
// Parties qui suivent la couche n° « rang » dans la même série.
QVector<Couche> partiesSuivantes(const QVector<Couche> &couches, int rang);
// Le fichier existe et contient toutes les images de t0 à t1.
bool pret(const QString &fichier, double t0, double t1);

// Contrôle automatique fait par pixane-ia après l'effacement (fichier <résultat>.controle, voir ia_controle.inc) :
// endroits où il reste une trace, texte encore visible juste avant ou après la partie traitée (fondu pas couvert).
struct Controle {
    struct Passage {
        double debut = 0, fin = 0; // secondes du fichier
        double part = 0;           // part du texte encore visible (0,15 = 15 %)
    };
    bool lu = false;
    QVector<Passage> revoir, oubli;
    double immobile = 0; // contour des lettres resté en place sur toute la partie (rapport au décor ; 0 = non)
    bool aRevoir() const { return !revoir.isEmpty() || !oubli.isEmpty() || immobile > 0; }
};
Controle lireControle(const QString &fichier);

// Zones et image d'un fichier à une seconde (pixane-ia reperer) ; false si impossible (message dans « erreur »).
// « avant » : couches déjà calculées, recollées sur l'image (les textes déjà enlevés ne sont plus vus).
// « chercher » faux : l'image seulement (plus rapide).
bool reperer(const QString &source, double seconde, QString &image, QVector<QRectF> &zones, QString &erreur,
             const QStringList &avant = {}, bool chercher = true);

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
    // « Plus tard » : le calcul en cours se finit, les suivants attendent « Démarrer » (la nuit, par exemple) ; retenu
    // dans les réglages : un projet rouvert le lendemain attend toujours
    void remettre(bool plusTard);
    bool plusTard() const { return m_plusTard; }
    bool enCalcul() const { return m_processus || m_prepare; }
    int pourcentEnCours() const { return m_pourcent; }
    bool objetEnCours() const { return m_actuel.mode == 2; } // objet (rectangle), pas un texte
    bool attendu(const QString &fichier) const;
    // couche prête sans contrôle automatique (calculée avant le 21/12/2026) : le fait en arrière-plan (quelques secondes,
    // une fois par séance), sans prévenir
    void controlerAncien(const texteefface::Travail &t);

signals:
    void pret(const QString &fichier);
    void echec(const QString &fichier, const QString &erreur);
    void avance();

private:
    void suivante();
    void finition(const QStringList &arguments);
    void lancer(const QStringList &arguments);
    void termine(int code);

    QVector<texteefface::Travail> m_file;
    texteefface::Travail m_actuel;
    QProcess *m_processus = nullptr;
    bool m_prepare = false; // moteur IA en préparation (Flux Fill) avant le calcul
    bool m_plusTard = false;
    int m_generation = 0;   // change à chaque « Arrêter » : la préparation en cours est alors oubliée
    QString m_journal;
    int m_pourcent = 0;
    QSet<QString> m_controles; // contrôles d'anciennes couches déjà lancés
};
