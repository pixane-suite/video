// Ligne de temps : règle graduée, pistes vidéo (V1, V2… de bas en haut) et audio (A1, A2…), clips, transitions,
// tête de lecture.
// Souris : clic = choisir un clip / une transition ou placer la tête de lecture ; glisser un clip = le déplacer
// (avec ses clips liés, aussi vers une autre piste) ; glisser un bord = rogner ; glisser une poignée ronde en haut
// d'un coin = régler le fondu ; glisser un bord d'une transition = changer sa durée ; roulette = zoom (Maj +
// roulette : défiler ; Ctrl + roulette : hauteur des pistes) ; clic droit sur le nom d'une piste = ajouter / supprimer des pistes. On peut y déposer un
// média (panneau MÉDIAS) ou une transition (panneau TRANSITIONS).
// Clips de son : forme d'onde, et ligne jaune du volume. Sur le clip choisi : glisser la ligne = monter / baisser le
// volume ; Ctrl + clic sur la ligne = ajouter un point ; glisser un point = le déplacer ; clic droit = le retirer.
#pragma once

#include "moteur.h"

#include <QWidget>

class QMenu;

class QScrollBar;

class LigneTemps : public QWidget
{
    Q_OBJECT
public:
    // couleurs des clips au choix (clic droit > Couleur) : nom et couleur ; la 0 = celle de leur genre
    static QVector<QPair<QString, QColor>> couleursClips();
    void menuClip(QMenu &menu, int id, int x); // menu du clic droit sur un clip
    static constexpr const char *TYPE_MEDIA = "application/x-pixane-media";
    // outils de la souris (barre au-dessus des pistes)
    enum class Outil { Selection, Rasoir, Decaler, Coupe, Contenu, Suite, Texte };
    Outil outil() const { return m_outil; }
    void setOutil(Outil o);
    explicit LigneTemps(Moteur *moteur, QWidget *parent = nullptr);

    double sourisX() const { return m_sourisX; } // souris au-dessus des clips (pixels), sinon -1
    void zoomer(double facteur, double ancreX = -1); // ancreX : position (pixels) qui reste en place
    void ajusterAuMontage();
    int selection() const { return m_selection; }
    // tous les clips choisis : le principal (selection(), ses réglages dans PROPRIÉTÉS) et ceux ajoutés par
    // Ctrl + clic ou Maj + clic
    QVector<int> selectionMultiple() const;
    QVector<int> groupeChoisi() const; // les clips choisis et tous leurs clips liés
    void fusionner(const QVector<int> &ids); // en un seul élément par piste (avec un message)
    void defusionner(int id);
    // Canaux des clips 5.1, 7.1… montrés sous les clips de cette piste (une ligne par canal).
    void deplierCanaux(int piste, bool oui);
    bool canauxDeplies(int piste) const { return m_depliees.contains(piste); }
    QRectF rectCanalDuClip(int id, int canal, const QString &partie = QString()) const; // « muet », « seul », « volume »
    int choisirPiste(int piste);       // tous les clips d'une piste ; renvoie leur nombre
    int transitionChoisie() const { return m_transitionChoisie; }
    void choisir(int id);
    void choisirTransition(int id);
    bool magnetisme() const { return m_magnetisme; }
    void setMagnetisme(bool actif) { m_magnetisme = actif; }
    int hauteurPistes() const { return m_hauteur; }  // en % (40 à 200)
    void setHauteurPistes(int pourcent);
    void editerMarqueur(int position); // nom et couleur (fenêtre)
    // places à l'écran (captures des tutoriels) ; vide si absent
    QRectF rectDuClip(int id) const;
    QRectF rectDeTransition(int id) const;
    QRectF rectTete() const;

    int pisteMemeGenre(int piste, bool video) const; // piste de même rang de l'autre genre

signals:
    void selectionChangee(int id);
    void outilChange(LigneTemps::Outil o);
    void titreDemande(int position);   // outil Texte : un titre à cette position
    void transitionChangee(int id);
    void transitionDeposee(int gauche, int droite, const QString &genre);
    void dureeTransitionDemandee(int id);      // double-clic sur une transition : taper sa durée
    void clipOuvert(int id);                   // double-clic sur un clip
    void effetDepose(int clip, const QString &effet, bool debut); // panneau EFFETS ; debut : moitié gauche du clip
    void message(const QString &texte);
    void rythmeDemande(int id); // marqueurs sur le rythme de la musique du clip
    void visualiseurDemande(int id); // visualiseur audio pour le son de ce clip
    void separationDemandee(int id, const QString &mode); // voix / musique : « sans_voix », « voix » ou « »
    // enlever un texte (IA) : 1 = un texte de plus (choisir les zones), 0 = remettre tous les textes, 2 = remettre le
    // dernier texte enlevé
    void mediaDepose(const QString &chemin, int debut, int piste); // média glissé depuis MÉDIAS, à poser
    void fichiersDeposes(const QStringList &fichiers, int debut, int piste); // depuis l'Explorateur de Windows
    void hdrDemande(const QVector<int> &ids); // « Convertir en HDR… »
    void texteDemande(int id, int action);
    void volumeEgaliseDemande(int id); // égaliser le volume de ce clip
    void montrerMedia(const QString &chemin); // le fichier du clip dans MÉDIAS
    void motionDemande(int id, int action); // Pixane Motion : 0 modifier, 1 mettre à jour, 2 revenir au clip d'origine
    void plansDemande(int id);         // couper le clip à chaque changement de plan
    void sonPisteDemande(int piste);   // égaliseur et compresseur d'une piste audio

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;
    void leaveEvent(QEvent *) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dragLeaveEvent(QDragLeaveEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    QVector<bool> m_apercuPrets, m_apercuCharges; // morceaux de l'aperçu calculé
    enum class Geste {
        Aucun, Tete, Deplacer, RognerGauche, RognerDroite, FonduOuverture, FonduFermeture, Transition,
        TransitionBord, TransitionCroix, BoutonPiste, VolumeLigne, VolumePoint, Marqueur, VerrouPiste, RognerDecalerG, RognerDecalerD,
        Coupe, Contenu, Suite, Deplier, CanalMuet, CanalSeul, CanalVolume, CanalLigne
    };
    struct Touche {
        int id = 0;
        Geste geste = Geste::Aucun;
        int point = -1;       // point de volume (image du fichier), ou canal (5.1…)
    };
    struct Rangee {           // une piste affichée
        PisteInfo piste;
        double haut = 0;      // y du haut (défilement compris)
        double hauteur = 0;
        double base = 0;      // hauteur des clips, sans les canaux développés dessous
    };
    struct Depot {            // média en train d'être glissé depuis MÉDIAS, ou fichiers depuis l'Explorateur
        QString chemin;
        int duree = 0;        // en images du montage
        bool video = false, son = false;
        int debut = -1;
        int piste = 0;
        QStringList fichiers; // glissés depuis l'Explorateur (« chemin » est le premier)
    };
    void entrerFichiers(const QStringList &fichiers);

    int imageA(double x) const;      // image sous la position x (en pixels)
    double xDe(int image) const;     // position x d'une image
    int largeurUtile() const;
    int hauteurTotale() const;       // hauteur totale des pistes
    double hauteurPiste(bool video) const;
    QSet<int> m_depliees;            // pistes dont les canaux sont développés
    double hauteurCanal() const;
    int canauxDeplies(const PisteInfo &p) const; // lignes ajoutées sous les clips de la piste
    struct Canal {                   // une ligne de canal : ses parties à l'écran
        QRectF ligne, muet, seul, nom, volume, db;
    };
    Canal rectCanal(const ClipPose &c, int canal) const;
    QRectF rectDeplier(const ClipPose &c) const; // « 5.1 ▾ », en bas à droite du clip ; vide sinon
    void menuCanal(QMenu &menu, int id, int canal);
    double dbDuCanal(const QRectF &curseur, double x) const;
    ReglageCanaux m_mix;             // en train d'être réglé
    void majDefilement();
    void majRangees();
    void suivreTete();
    const Rangee *rangee(int piste) const;
    int pisteA(double y) const;      // id de la piste sous y, 0 si aucune
    QRectF rectClip(const ClipPose &c) const;
    QRectF rectTransition(const TransitionPose &t) const;
    QRectF croixTransition(const QRectF &bande) const; // bouton × de la transition choisie (coin haut droit)
    QRectF rectBouton(const Rangee &r) const; // bouton œil / son dans l'en-tête
    QRectF rectVerrou(const Rangee &r) const; // cadenas dans l'en-tête
    bool estSurClip(Geste g) const;
    QPointF poigneeFondu(const ClipPose &c, bool ouverture) const;
    Touche toucheA(const QPointF &p) const;  // ce qui se trouve sous la souris
    int aimanter(int image, const QVector<int> &sauf, int *repere = nullptr) const; // colle aux repères proches
    const ClipPose *clip(int id) const;
    void vitesseEtDuree(int id);
    QVector<int> lies(int id) const;
    bool coupeSous(const QPointF &p, int &gauche, int &droite) const; // dépôt d'une transition
    // volume (clips de son) : position verticale d'un niveau en dB dans le clip, et l'inverse
    double yVolume(const QRectF &r, double db) const;
    double dbDeY(const QRectF &r, double y) const;
    int sourceA(const ClipPose &c, double x) const;     // image du fichier sous x
    double xDeSource(const ClipPose &c, int image) const;

    Moteur *m_moteur;
    QScrollBar *m_defilement;
    QScrollBar *m_defilementV;
    QVector<ClipPose> m_clips;
    QVector<TransitionPose> m_transitions;
    QVector<Marqueur> m_marqueurs;
    int marqueurA(double x) const; // position du marqueur sous x dans la règle, -1 sinon
    QVector<Rangee> m_rangees;       // de haut en bas : V… (la plus haute d'abord), puis A1, A2…
    int m_tete = 0;
    double m_pixelsParImage = 2.0;
    int m_selection = 0;
    QVector<int> m_autres;                    // clips choisis en plus (Ctrl / Maj + clic)
    QVector<int> groupeDeplace(int id) const; // le clip, ses liés, et toute la sélection s'il en fait partie
    int m_transitionChoisie = 0;
    bool m_magnetisme = true;
    int m_hauteur = 100;             // hauteur des pistes (%)

    Outil m_outil = Outil::Selection;
    int m_idCoupe2 = 0;      // déplacer une coupe : le clip de droite
    QVector<int> m_suite;    // tout ce qui suit : les clips décalés ensemble
    bool m_copie = false;    // déplacer avec Alt : une copie
    int m_glisse = 0;        // glisser le contenu / tout ce qui suit : décalage (images)
    double m_sourisX = -1;   // pour Ctrl++ / Ctrl+-
    int m_survolClip = 0;    // rasoir : clip sous la souris
    double m_survolX = -1;   // rasoir : trait de la coupe
    // geste en cours
    Geste m_geste = Geste::Aucun;
    int m_idGeste = 0;
    int m_decalage = 0;     // déplacement : écart entre la souris et le début du clip (en images)
    int m_apercu = -1;      // déplacement : nouveau début ; rognage : bord ; fondu / transition : durée
    int m_pisteApercu = 0;  // déplacement : piste visée
    int m_repere = -1;      // repère magnétique atteint (trait affiché)
    QPointF m_appui;
    bool m_bouge = false;
    int m_clipVise = 0;     // glisser-déposer d'un effet : clip visé
    int m_coupeVisee = -1;  // glisser-déposer d'une transition : position de la coupe visée
    int m_pisteVisee = 0;
    int m_pisteChoisie = 0; // dernière piste cliquée (en-tête, zone vide ou clip) : les titres y vont

public:
    int pisteChoisie() const { return m_pisteChoisie; }

private:
    void ouvrirDansPhoto(const QString &fichier);
    void imageVersPhoto(int id);
    Depot m_depot;
    // volume en train d'être réglé (aperçu pendant le geste)
    double m_volDb = 0;
    QMap<int, double> m_volPoints;
    int m_pointGeste = -1;
    double m_volDepartY = 0;
    QMap<int, double> m_volDepartPoints;
    double m_volDepartDb = 0;
};
