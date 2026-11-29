// Éditeur du visualiseur audio (dans le panneau PROPRIÉTÉS) : style, couleurs, nombre de barres, place, taille,
// sensibilité, son écouté ; petit aperçu animé avec une musique d'exemple. Chaque retouche est envoyée tout de suite.
#pragma once

#include "titres.h"

#include <QPair>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;
class QToolButton;

class EditeurVisualiseur : public QWidget
{
    Q_OBJECT
public:
    explicit EditeurVisualiseur(QWidget *parent = nullptr);
    // pistes audio proposées (id, nom) ; « Tout le son » est ajouté en tête
    void setPistes(const QVector<QPair<int, QString>> &pistes);
    void montrer(const Titre &titre); // sans émettre titreModifie
    Titre titre() const { return m_titre; }

signals:
    void titreModifie(const Titre &titre);

protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void lire();
    void placer(); // à gauche ou à droite : moins large, sinon il n'y a pas de place pour bouger
    void majChamps();
    void dessinerApercu();

    Titre m_titre;
    int m_largeurAvant = 0; // largeur à remettre au milieu (voir placer)
    bool m_maj = false;
    QComboBox *m_style, *m_piste;
    QPushButton *m_couleur, *m_couleur2;
    QSpinBox *m_barres;
    QSlider *m_largeur, *m_hauteur, *m_gain;
    QToolButton *m_positions[9];
    QLabel *m_apercu;
    QTimer *m_anime;
    double m_temps = 0;
};
