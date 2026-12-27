// Fenêtre « Exporter » (comme la page de rendu des grands logiciels) : préréglages à gauche (fournis et « mes
// préréglages »), à droite tous les réglages : fichier et format, vidéo (codec, calcul, taille, qualité), son.
#pragma once

#include "hdr.h"
#include "etiquettes.h"
#include "exportation.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <functional>
#include <memory>
#include <QSize>

struct ReglagesLogo;

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QWidget;
namespace Mlt {
class Profile;
class Producer;
}

class QFrame;

#include "controle_pistes.h"

class DialogueExport : public QDialog
{
    Q_OBJECT
public:
    // codecSon : codec (FFmpeg) du son d'origine s'il peut être recopié tel quel, vide sinon
    DialogueExport(QSize tailleMontage, double rapport, int dureeImages, double ips, const QString &codecSon,
                   QWidget *parent = nullptr);

    QString fichier() const;      // chemin complet du fichier à produire (suite d'images : modèle avec %05d)
    exportation::Reglages reglages() const;
    QString nomExport() const;    // pour la file : nom du préréglage ou « Personnalisé »
    QSize taille() const;         // taille de l'image exportée
    bool tailleDuMontage() const; // taille inchangée
    QStringList proprietes() const;

    ~DialogueExport() override;
    void accept() override;
    bool eventFilter(QObject *o, QEvent *e) override; // l'aperçu suit la taille de sa place
    void showEvent(QShowEvent *e) override;           // assez grand pour tout voir sans agrandir
    void setImageFond(const QImage &i) { m_fond = i; } // image du montage, pour placer le logo
    void setInfos(const etiquettes::Infos &i);        // artiste, titre, année proposés
    etiquettes::Infos infos() const;
    void setNom(const QString &nom);                   // nom proposé pour le fichier
    void setPistes(const ControlePistes &c);           // pistes coupées ou masquées, vidéos sans son : signalées
    // vidéos HDR du montage (« HDR10, comme l'original » proposé) ; prefere : le montage est réglé en HDR
    void setHdr(const hdr::Controle &c, bool prefere);
    void setFichierOrigine(const QString &chemin);     // pour « Comme le fichier d'origine »
    void setApercu(const QString &montage, int position); // montage enregistré (.mlt) : aperçu dans la fenêtre
    // fichiers des exportations pas finies de la file : un nom déjà pris est signalé (remplacer, renommer, annuler)
    void setFichiersEnFile(const QStringList &fichiers) { m_enFile = fichiers; }
    // « Modifier… » une exportation de la file : ses réglages et son fichier
    void modifierTache(const exportation::Reglages &r, const QString &fichier, const QString &prereglage);
    // « Modifier le montage sur la ligne de temps… » proposé (la ligne a une copie de son projet) ; après exec, vrai si
    // c'est ce bouton qui a fermé la fenêtre (les réglages sont alors appliqués à la fin de la modification)
    void setRetouche(bool possible);
    bool retoucheDemandee() const { return m_retoucheDemandee; }
    // 5.1 créé avec l'IA : demande son modèle s'il n'est pas là ; faux : refusé
    void setModeleVoix(const std::function<bool()> &f) { m_modeleVoix = f; }

private:
    QStringList m_enFile;
    class QPushButton *m_boutonRetouche = nullptr;
    bool m_retoucheDemandee = false;
    std::function<bool()> m_modeleVoix;
    QString nomLibre(const QString &nom) const; // « nom (2) »… ni dans la file ni sur le disque
    class QScrollArea *m_defile = nullptr;
    void ajusterTaille(); // grandit (jamais ne rétrécit) pour que tous les réglages se voient
    QImage m_fond;
    // aperçu : image du montage à l'instant du curseur, à la taille d'exportation, logo par-dessus
    std::shared_ptr<Mlt::Profile> m_profilApercu;
    std::shared_ptr<Mlt::Producer> m_apercu;
    QLabel *m_image = nullptr, *m_temps = nullptr;
    QSlider *m_curseur = nullptr;
    class QToolButton *m_lecture = nullptr;
    class QTimer *m_minuterieLecture = nullptr;
    QElapsedTimer m_horlogeLecture;
    int m_departLecture = 0;
    void lireOuPause();
    QImage m_trame, m_logoImage;
    void rendreApercu();
    void dessinerApercu();
    QString m_origine;
    class QPushButton *m_boutonOrigine = nullptr;
    QString m_logo;
    double m_logoX = 0.82, m_logoY = 0.05, m_logoL = 0.14, m_logoFondu = 0;
    int m_logoOpacite = 100;
    class QPushButton *m_boutonLogo = nullptr;
    class QComboBox *m_choixLogo = nullptr; // logos enregistrés
    void majLogo();
    ReglagesLogo logoActuel() const;
    void appliquerLogo(const ReglagesLogo &n);
    void reglerLogo(bool nouveau); // ouvre la fenêtre du logo
    void remplirListe(const QString &selection);
    void choisirPrereglage();
    void charger(const exportation::Reglages &r);
    hdr::Controle m_hdr;
    QComboBox *m_lumiere = nullptr;
    QCheckBox *m_dixBits = nullptr;
    QLabel *m_noteLumiere = nullptr;
    void majLumiere();            // ligne visible, choix possible, explication
    void choisirLumiere(const QString &lumiere);
    void majDixBits();
    void majFormat();             // codecs possibles pour le format
    void majCodec();              // lignes visibles selon le codec
    void change();                // un réglage a été modifié à la main
    void majResume();
    void enregistrerPrereglage();
    void supprimerPrereglage();

    QSize m_tailleMontage;
    double m_rapport;
    int m_duree;
    double m_ips;
    QString m_codecSon;
    bool m_chargement = false;

    QListWidget *m_liste;
    QPushButton *m_supprimer;
    QLabel *m_description;

    QLineEdit *m_nom;
    QLineEdit *m_artiste, *m_titre, *m_annee;
    QLineEdit *m_dossier;
    QComboBox *m_format;

    QWidget *m_blocVideo;
    QFormLayout *m_formVideo;
    QComboBox *m_codec;
    QComboBox *m_materiel;
    QComboBox *m_taille;
    QWidget *m_lignePerso;
    QSpinBox *m_largeur;
    QSpinBox *m_hauteur;
    QComboBox *m_mode;
    QComboBox *m_compression = nullptr;
    QWidget *m_ligneQualite;
    QSlider *m_qualite;
    QLabel *m_valeurQualite;
    QDoubleSpinBox *m_debit;
    QComboBox *m_variante;
    QLabel *m_notePerte;

    QWidget *m_blocSon;
    QFormLayout *m_formSon;
    QComboBox *m_son;
    QComboBox *m_debitSon;
    QComboBox *m_frequence;
    QComboBox *m_canaux;
    QComboBox *m_methode51;       // 5.1 créé à partir de la stéréo : méthode, force de l'arrière, pistes du fichier
    QWidget *m_ligneArriere;
    QSlider *m_arriere;
    QLabel *m_valeurArriere;
    QComboBox *m_pistes51;
    QLabel *m_note51;
    bool cree51() const;
    int canaux() const;           // 1, 2 ou 6
    QComboBox *m_sonie;
    QLabel *m_noteSon;

    QLabel *m_resume;
    // avertissements sous les réglages (rien n'est bloqué) : image plus petite que le montage, débit trop bas
    QFrame *m_alerteTaille, *m_alerteDebit, *m_alertePistes;
    QLabel *m_texteTaille, *m_texteDebit, *m_textePistes;
    ControlePistes m_pistes;
    QPushButton *m_boutonDebit;
    void majAlertes(const exportation::Reglages &r, QSize t);
};
