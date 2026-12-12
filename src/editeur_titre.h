// Éditeur d'un titre (dans le panneau PROPRIÉTÉS) : modèle, texte, police, couleurs, contour, ombre, fond,
// position et animations. Chaque retouche est envoyée tout de suite (aperçu dans le moniteur).
#pragma once

#include "titres.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class ChampsModele;
class QFontComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QToolButton;

class EditeurTitre : public QWidget
{
    Q_OBJECT
public:
    explicit EditeurTitre(QWidget *parent = nullptr);
    void montrer(const Titre &titre); // sans émettre titreModifie
    Titre titre() const { return m_titre; }
    // pastille de couleur sur un bouton (aussi pour l'éditeur du visualiseur audio)
    static void peindreBouton(QPushButton *bouton, const QColor &couleur);
    static QSpinBox *casePart(QWidget *parent); // taille en % du titre ou de l'artiste d'un bandeau

signals:
    void titreModifie(const Titre &titre);

private:
    void lire();         // champs -> m_titre, puis signal
    void majChamps();    // m_titre -> champs
    void choisirCouleur(QPushButton *bouton, QColor &couleur, bool transparence);

    Titre m_titre;
    bool m_maj = false;
    QComboBox *m_modele;
    QPlainTextEdit *m_texte;
    QPlainTextEdit *m_sousTexte;
    QLabel *m_etiquetteSous;
    QFontComboBox *m_police;
    QSpinBox *m_taille;
    QToolButton *m_gras, *m_italique;
    QPushButton *m_couleur;
    QCheckBox *m_contour;
    QPushButton *m_couleurContour;
    QSpinBox *m_epaisseur;
    QCheckBox *m_ombre;
    QCheckBox *m_fond;
    QPushButton *m_couleurFond;
    QToolButton *m_positions[9];
    QWidget *m_grillePositions;
    QComboBox *m_entree, *m_sortie;
    QSpinBox *m_vitesse;
    QLabel *m_etiquetteVitesse;
    QWidget *m_ligneKaraoke;
    QCheckBox *m_karaoke;
    QPushButton *m_couleurChantee;
    // bandeau artiste et titre
    QFormLayout *m_formulaire;
    ChampsModele *m_champs; // modèles de titres
    QLabel *m_etiquetteTexte;
    QWidget *m_ligneContour;
    QLineEdit *m_annee;
    QComboBox *m_arrivee, *m_effet;
    QComboBox *m_arriveeTexte, *m_effetTexte;
    QPushButton *m_galerie; // arrivées et effets avec un aperçu animé
    QPushButton *m_couleurEffet;
    QWidget *m_ligneEffet;
    QWidget *m_ligneLogo;
    QPushButton *m_enleverLogo;
    QComboBox *m_styleClip;
    QPushButton *m_couleurClip2;
    QSpinBox *m_partTitre, *m_partArtiste;
    QPushButton *m_couleurArtiste, *m_couleurBarre, *m_couleurTranche, *m_couleurLisere;
};
