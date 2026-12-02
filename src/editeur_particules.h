// Réglages des particules (à l'essai) dans le panneau PROPRIÉTÉS : sorte, quantité, taille, vitesse, vent, couleurs.
#pragma once

#include "titres.h"

#include <QWidget>

class QComboBox;
class QPushButton;
class QSlider;

class EditeurParticules : public QWidget
{
    Q_OBJECT
public:
    explicit EditeurParticules(QWidget *parent = nullptr);
    void montrer(const Titre &titre); // sans émettre titreModifie
    Titre titre() const { return m_titre; }

    // couleurs conseillées pour une sorte de particules
    static void couleursDe(const QString &sorte, QColor &c1, QColor &c2);

signals:
    void titreModifie(const Titre &titre);

private:
    void lire();
    Titre m_titre;
    bool m_maj = false;
    QComboBox *m_sorte;
    QSlider *m_quantite, *m_taille, *m_vitesse, *m_vent;
    QPushButton *m_couleur, *m_couleur2;
};
