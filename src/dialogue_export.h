// Fenêtre « Exporter » (comme la page de rendu des grands logiciels) : préréglages à gauche (fournis et « mes
// préréglages »), à droite tous les réglages : fichier et format, vidéo (codec, calcul, taille, qualité), son.
#pragma once

#include "exportation.h"

#include <QDialog>
#include <QImage>
#include <QSize>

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

    void accept() override;
    void setImageFond(const QImage &i) { m_fond = i; } // image du montage, pour placer le logo

private:
    QImage m_fond;
    QString m_logo;
    double m_logoX = 0.82, m_logoY = 0.05, m_logoL = 0.14;
    class QPushButton *m_boutonLogo = nullptr;
    void majLogo();
    void remplirListe(const QString &selection);
    void choisirPrereglage();
    void charger(const exportation::Reglages &r);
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
    QComboBox *m_sonie;
    QLabel *m_noteSon;

    QLabel *m_resume;
};
