// Panneau PROPRIÉTÉS : selon ce qui est choisi, les informations d'un média, les réglages d'un clip (fondus
// d'ouverture et de fermeture), l'éditeur d'un titre, ou les réglages d'une transition.
#pragma once

#include "moteur.h" // Effets complet : voir effetsAnimables
#include "titres.h"

#include <QSet>
#include <QWidget>

#include <vector>


class CarteProp;
class EditeurTitre;
class QScrollArea;
class PileEffets;
class EditeurVisualiseur;
class EditeurParticules;
class Moteur;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSlider;
class QStackedWidget;
class QToolButton;
class QTimer;
struct InfosMedia;

class ProprietesClip : public QWidget
{
    Q_OBJECT
public:
    void allerCle(bool suivante); // tête de lecture sur l'image clé suivante / précédente du clip choisi
    explicit ProprietesClip(Moteur *moteur, QWidget *parent = nullptr);

    void montrerMedia(const InfosMedia &infos);
    void montrerClip(int id);
    void montrerTransition(int id);
    void vider();

signals:
    void supprimerTransitionDemande(int id);
    void motionDemande(int id, int action); // clip modifié dans Pixane Motion (voir LigneTemps::motionDemande)
    void titreMotionDemande(int id); // régler le titre Pixane Motion de ce clip
    void message(const QString &texte);
    void finSansVoixDemandee(int id); // fin douce : la voix à enlever demande le modèle de séparation

private:
    struct ReglageFondu {
        QDoubleSpinBox *duree;
        QComboBox *genre;
        QCheckBox *son;
        QComboBox *courbe; // son : forme du fondu
        // fin douce (fermeture) : ses options, montrées avec cette forme
        QDoubleSpinBox *sansVoix = nullptr, *relance = nullptr, *relanceA = nullptr, *silence = nullptr;
        class QSpinBox *resonance = nullptr;
        QWidget *ligneRelanceA = nullptr;
        class QFormLayout *forme;
    };
    ReglageFondu creerFondu(QWidget *parent, bool ouverture);
    void majClip();
    void majTransition();
    // cartes (voir carte_proprietes.h)
    void appliquerCartes();
    void montrerCarte(CarteProp *k);
    QVector<CarteProp *> m_cartes;
    QString m_ouverte;         // carte ouverte (retenue d'une fois à l'autre)
    QString m_filtre;          // « Chercher un réglage… »
    int m_clipCartes = 0;
    QSet<int> m_titresConnus, m_titresNouveaux; // titre ajouté : sa carte s'ouvre quand il est choisi
    void noterTitres();
    int m_nbAjoutes = 0;       // effets ajoutés du clip montré : un de plus, la carte Effets s'ouvre
    QScrollArea *m_zone = nullptr;
    QWidget *m_blocPlace = nullptr, *m_blocCouleurs = nullptr, *m_blocDetourage = nullptr;
    QPushButton *m_remise = nullptr;
    void envoyerFondu(bool ouverture);

    Moteur *m_moteur;
    QStackedWidget *m_pages;
    QLabel *m_infos;
    // page clip
    QLabel *m_titreClip;
    EditeurTitre *m_editeur;
    QWidget *m_blocClipMotion = nullptr;
    QWidget *m_blocMotion;    // clip calculé par Pixane Motion
    QPushButton *m_modifierMotion;
    QWidget *m_blocTitre;
    EditeurVisualiseur *m_editeurVisu;
    QWidget *m_blocVisu;
    EditeurParticules *m_editeurParticules;
    QWidget *m_blocParticules;
    Titre titreEnCours() const; // titre ou visualiseur en cours de retouche
    // volume (clips de son)
    QWidget *m_blocVolume;
    QDoubleSpinBox *m_volume;
    QSlider *m_curseurVolume;
    QLabel *m_noteVolume;
    QComboBox *m_debruitage;
    QComboBox *m_pisteSon;      // piste de son du fichier (cachée s'il n'y en a qu'une)
    QWidget *m_lignePisteSon;
    // vitesse (clips vidéo et son)
    QWidget *m_blocVitesse;
    QDoubleSpinBox *m_vitesse;
    QCheckBox *m_inverse;
    QLabel *m_noteVitesse;
    void envoyerVitesse();
    // effets (clips d'image) : chaque case est reliée à un réglage de la structure Effets
    QWidget *m_blocEffets;
    QWidget *m_blocPile;
    PileEffets *m_pile;
    QWidget *m_blocFin;
    QCheckBox *m_anime;
    QCheckBox *m_miroirH = nullptr, *m_miroirV = nullptr; // retourner l'image
    QCheckBox *m_detourer;
    QComboBox *m_cadrage;
    QLabel *m_noteDetourage;
    struct CaseEffet {
        QDoubleSpinBox *s;
        double Effets::*champ;
        QString nom;        // nom du réglage pour les images clés (vide : pas d'images clés)
        QToolButton *cle;   // ajouter / retirer une image clé à la tête de lecture
    };
    std::vector<CaseEffet> m_casesEffets;
    void envoyerEffets();
    // images clés
    QWidget *m_ligneCles;
    QComboBox *m_formeCle;
    int imageCle() const;            // image du fichier sous la tête de lecture (dans le clip)
    void basculerCle(const CaseEffet &c);
    void majCles(const struct ClipPose &c);
    // étalonnage
    QWidget *m_blocEtalonnage;
    class RoueCouleur *m_roues[3];
    class EditeurCourbe *m_courbe;
    QComboBox *m_canal;
    QLabel *m_nomLut;
    QSlider *m_forceLut;
    QPushButton *m_retirerLut;
    void envoyerEtalonnage();
    // fond vert et masque
    QWidget *m_blocIncruste;
    QCheckBox *m_incruster;
    QPushButton *m_couleurFond;
    QWidget *m_reglagesFond;
    QComboBox *m_masque;
    QComboBox *m_fusion;
    QCheckBox *m_masqueInverse;
    QWidget *m_reglagesMasque;
    void envoyerIncruste();
    void trouverCouleurFond();
    void balanceAuto();
    ReglageFondu m_ouverture, m_fermeture;
    int m_clip = 0;
    QTimer *m_attente;      // retouches de titre envoyées après une courte pause (le dessin prend du temps)
    // page transition
    QComboBox *m_genreTransition;
    QDoubleSpinBox *m_dureeTransition;
    QLabel *m_noteTransition;
    int m_transition = 0;
    bool m_maj = false;
};
