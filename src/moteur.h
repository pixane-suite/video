// Lien avec MLT : le montage (une « tractor » avec ses pistes), la lecture et l'aperçu.
// Le montage est tenu ici sous forme d'une liste de clips (fichier, entrée, sortie, position) ; la piste MLT est
// reconstruite à chaque modification, ce qui rend Annuler / Rétablir simple et sûr.
#pragma once

#include <QImage>
#include <QSize>
#include <QObject>
#include <QString>
#include <QVector>

#include <memory>

namespace Mlt {
class Consumer;
class Event;
class Playlist;
class Producer;
class Profile;
class Tractor;
class Transition;
} // namespace Mlt

// Ce que l'on sait d'un fichier après l'avoir ouvert.
struct InfosMedia {
    bool valide = false;
    QString chemin;
    QString nom;
    QString genre;        // "video", "image" ou "son"
    int duree = 0;        // en images
    double ips = 0;       // images par seconde du fichier
    int largeur = 0, hauteur = 0;
    QString codecVideo, codecAudio;
    QImage vignette;
};

// Un clip posé sur la ligne de temps (ce que la ligne de temps affiche).
struct ClipPose {
    int id = 0;           // identifiant stable (survit aux modifications)
    QString nom;
    int debut = 0;        // en images, sur la ligne de temps
    int entree = 0;       // première image utilisée dans le fichier
    int sortie = 0;       // dernière image utilisée dans le fichier
    int dureeSource = 0;  // nombre d'images du fichier
    int duree() const { return sortie - entree + 1; }
    int fin() const { return debut + duree(); } // première image après le clip
};

class Moteur : public QObject
{
    Q_OBJECT
public:
    explicit Moteur(QObject *parent = nullptr);
    ~Moteur() override;

    // À appeler une seule fois, au démarrage ; false si MLT n'a pas pu démarrer.
    static bool demarrer();
    static void arreter();

    // Ouvre un fichier pour en lire les infos et fabriquer une vignette (sans le poser sur la ligne de temps).
    InfosMedia analyser(const QString &chemin, QSize tailleVignette = QSize(160, 90));

    // --- montage (piste V1). Chaque modification peut être annulée.
    int ajouterALaFin(const QString &chemin);           // id du clip, 0 si le fichier ne peut pas être lu
    bool deplacer(int id, int debut);                   // écrase ce qui se trouve à la nouvelle place
    bool rogner(int id, bool gauche, int position);     // bord gauche ou droit amené à « position »
    int rognageAutorise(int id, bool gauche, int position) const; // position corrigée (source, voisins)
    bool couperA(int position);                         // coupe le clip sous la position en deux
    bool supprimer(int id, bool refermer);              // refermer : les clips suivants reculent
    bool annuler();
    bool retablir();
    bool peutAnnuler() const;
    bool peutRetablir() const;
    QString texteAnnuler() const;
    QString texteRetablir() const;

    QVector<ClipPose> clipsV1() const;
    int clipA(int position) const;                      // id du clip sous la position, 0 si aucun
    int duree() const;          // durée totale du montage, en images
    int position() const;
    double ips() const;
    QString descriptionProfil() const;
    double rapportAffichage() const; // largeur / hauteur de l'image affichée
    bool enLecture() const;
    QSize tailleImage() const;  // taille de l'image du montage (largeur × hauteur)

    // Enregistre le montage dans un fichier MLT XML (lu par pixane-export.exe pour l'exportation).
    bool enregistrerMontage(const QString &chemin);

public slots:
    void lire();
    void pause();
    void lireOuPause();
    void allerA(int image);
    void avancer(int images);

signals:
    void imagePrete(const QImage &image, int position);
    void montageChange();
    void lectureChangee(bool enLecture);

public:
    // Appelé par MLT (fil de lecture) quand une image est prête à être montrée.
    void imageDeMlt(void *trame);

private:
    struct Clip {
        int id = 0;
        std::shared_ptr<Mlt::Producer> source;
        QString nom;
        int debut = 0, entree = 0, sortie = 0, dureeSource = 0;
        int duree() const { return sortie - entree + 1; }
        int fin() const { return debut + duree(); }
    };
    struct Etat {
        QVector<Clip> clips;
        QString action; // ce qui a été fait pour arriver à cet état (« Couper », « Déplacer »…)
    };

    void demarrerSortie();
    void rafraichir();
    void reconstruire();                         // piste MLT V1 <- m_clips
    void memoriser(const QString &action);      // à appeler APRÈS une modification de m_clips
    int indexDe(int id) const;
    void liberer(int debut, int fin, int saufId); // écrase [debut, fin[ (sauf le clip saufId)
    void trier();

    std::unique_ptr<Mlt::Profile> m_profil;
    std::unique_ptr<Mlt::Tractor> m_tracteur;
    std::unique_ptr<Mlt::Producer> m_noir;
    std::unique_ptr<Mlt::Playlist> m_fond;
    std::unique_ptr<Mlt::Playlist> m_pisteV1;
    std::unique_ptr<Mlt::Playlist> m_pisteA1;
    std::unique_ptr<Mlt::Transition> m_mixage;
    std::unique_ptr<Mlt::Consumer> m_sortie;
    std::unique_ptr<Mlt::Event> m_ecoute;
    bool m_profilFixe = false;
    int m_position = 0;

    QVector<Clip> m_clips;      // triés par début, sans chevauchement
    QVector<Etat> m_historique; // m_historique[m_etat] == état actuel
    int m_etat = 0;
    int m_prochainId = 1;
};
