// Lien avec MLT : le montage (une « tractor » avec ses pistes), la lecture et l'aperçu.
// Le montage est tenu ici sous forme de listes (clips, transitions) ; les pistes MLT sont reconstruites à chaque
// modification, ce qui rend Annuler / Rétablir simple et sûr.
//
// Pistes MLT : 0 = fond noir, 1 = V1 (vidéos, images, sons), 2 = V2 (titres, incrustations), 3 = A1 (réservée).
// V1 et V2 sont superposées au fond par la transition « affine » (gère la transparence).
#pragma once

#include "titres.h"

#include <QHash>
#include <QImage>
#include <QObject>
#include <QSize>
#include <QString>
#include <QVector>

#include <memory>

namespace Mlt {
class Consumer;
class Event;
class Filter;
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

// Fondu d'ouverture ou de fermeture d'un clip.
struct Fondu {
    int duree = 0;                         // en images (0 = pas de fondu)
    QString genre = QStringLiteral("noir"); // noir, blanc, transparent
    bool son = true;                       // le son suit le fondu
    bool operator==(const Fondu &f) const { return duree == f.duree && genre == f.genre && son == f.son; }
};

// Un clip posé sur la ligne de temps (ce que la ligne de temps affiche).
struct ClipPose {
    int id = 0;           // identifiant stable (survit aux modifications)
    QString nom;
    int piste = 0;        // 0 = V1, 1 = V2
    int debut = 0;        // en images, sur la ligne de temps
    int entree = 0;       // première image utilisée dans le fichier
    int sortie = 0;       // dernière image utilisée dans le fichier
    int dureeSource = 0;  // nombre d'images du fichier
    bool estTitre = false;
    bool estImage = false;
    Titre titre;
    Fondu ouverture, fermeture;
    int duree() const { return sortie - entree + 1; }
    int fin() const { return debut + duree(); } // première image après le clip
};

// Transition entre deux clips voisins de la même piste.
struct TransitionPose {
    int id = 0;
    int gauche = 0, droite = 0;   // clips de part et d'autre de la coupe
    QString genre;
    int duree = 0;                // durée voulue
    // calculé : partie réellement jouée (limitée par les images disponibles en plus dans les fichiers)
    int debut = 0;
    int dureeEffective = 0;
    int piste = 0;
    int coupe = 0;                // position de la coupe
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

    // --- montage. Chaque modification peut être annulée.
    int ajouterALaFin(const QString &chemin);           // sur V1 ; id du clip, 0 si le fichier ne peut pas être lu
    int ajouterTitre(const Titre &titre, int position); // sur V2, à la position donnée ; id du clip
    bool modifierTitre(int id, const Titre &titre);     // les retouches rapprochées comptent pour une seule étape
    bool deplacer(int id, int debut, int piste = -1);   // écrase ce qui se trouve à la nouvelle place
    bool rogner(int id, bool gauche, int position);     // bord gauche ou droit amené à « position »
    int rognageAutorise(int id, bool gauche, int position) const; // position corrigée (source, voisins)
    bool couperA(int position, int idPrefere = 0);      // coupe le clip choisi (ou ceux) sous la position
    bool supprimer(int id, bool refermer);              // refermer : les clips suivants reculent
    bool reglerFondu(int id, bool ouverture, const Fondu &fondu);
    int fonduMaximum(int id) const;                     // durée de fondu possible (en images)

    // transitions
    int ajouterTransition(int gauche, int droite, const QString &genre, int duree); // id, 0 si impossible
    // coupe entre deux clips voisins la plus proche de « position » (à moins de distanceMax images) : true si trouvée
    bool coupePres(int position, int piste, int &gauche, int &droite, int distanceMax = 1 << 30) const;
    bool modifierTransition(int id, const QString &genre, int duree);
    bool supprimerTransition(int id);
    QVector<TransitionPose> transitions() const;
    const TransitionPose *transition(int id) const;

    bool annuler();
    bool retablir();
    bool peutAnnuler() const;
    bool peutRetablir() const;
    QString texteAnnuler() const;
    QString texteRetablir() const;

    QVector<ClipPose> clips() const;                    // tous les clips (V1 puis V2)
    QVector<ClipPose> clipsV1() const;
    ClipPose clip(int id) const;
    int clipA(int position, int piste = -1) const;      // id du clip sous la position (V2 d'abord), 0 si aucun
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
        int piste = 0;
        int debut = 0, entree = 0, sortie = 0, dureeSource = 0;
        bool estTitre = false, estImage = false;
        Titre titre;
        Fondu ouverture, fermeture;
        int duree() const { return sortie - entree + 1; }
        int fin() const { return debut + duree(); }
    };
    struct Trans {
        int id = 0, gauche = 0, droite = 0;
        QString genre;
        int duree = 0;
    };
    struct Etat {
        QVector<Clip> clips;
        QVector<Trans> transitions;
        QString action;  // ce qui a été fait pour arriver à cet état (« Couper », « Déplacer »…)
        QString fusion;  // retouches successives du même objet : une seule étape
    };

    void demarrerSortie();
    void rafraichir();
    void reconstruire();                         // pistes MLT <- m_clips, m_transitions
    void memoriser(const QString &action, const QString &fusion = QString()); // APRÈS une modification
    void nettoyerTransitions();                  // retire les transitions dont les clips ne se touchent plus
    QVector<TransitionPose> calculerTransitions() const;
    int indexDe(int id) const;
    void liberer(int piste, int debut, int fin, int saufId); // écrase [debut, fin[ sur une piste (sauf saufId)
    void trier();
    const Clip *voisin(const Clip &c, bool gauche) const;
    std::shared_ptr<Mlt::Producer> producteurTitre(const Clip &c, int avant, int apres);
    int imagesEnPlus(const Clip &c, bool avant) const; // images disponibles avant l'entrée / après la sortie
    static ClipPose versPose(const Clip &c);

    std::unique_ptr<Mlt::Profile> m_profil;
    std::unique_ptr<Mlt::Tractor> m_tracteur;
    std::unique_ptr<Mlt::Producer> m_noir;
    std::unique_ptr<Mlt::Playlist> m_fond;
    std::unique_ptr<Mlt::Playlist> m_pistes[2]; // V1, V2
    std::unique_ptr<Mlt::Playlist> m_pisteA1;
    std::vector<std::unique_ptr<Mlt::Transition>> m_melanges; // superposition et son des pistes
    std::vector<std::unique_ptr<Mlt::Filter>> m_filtres[2];   // fondus posés sur V1 / V2
    std::unique_ptr<Mlt::Consumer> m_sortie;
    std::unique_ptr<Mlt::Event> m_ecoute;
    bool m_profilFixe = false;
    int m_position = 0;
    qint64 m_derniereFusion = 0;

    QVector<Clip> m_clips;      // triés par début, sans chevauchement sur une même piste
    QVector<Trans> m_transitions;
    QVector<Etat> m_historique; // m_historique[m_etat] == état actuel
    int m_etat = 0;
    int m_prochainId = 1;
    QHash<QString, std::shared_ptr<Mlt::Producer>> m_titresPrets; // producteurs de titres déjà fabriqués
};
