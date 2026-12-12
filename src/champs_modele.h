// Champs d'un modèle de titre, créés d'après sa description : textes, logo, couleurs. Sert à la fenêtre « Modèles de
// titres » et au panneau PROPRIÉTÉS.
#pragma once

#include "titres.h"

#include <QHash>
#include <QWidget>

class QComboBox;
class QFormLayout;
class QLineEdit;
class QPushButton;
class QSpinBox;

class ChampsModele : public QWidget
{
    Q_OBJECT
public:
    explicit ChampsModele(QWidget *parent = nullptr);
    void montrer(const Titre &titre); // sans émettre modifie
    Titre titre() const { return m_titre; }

signals:
    void modifie();

private:
    void construire();

    Titre m_titre;
    QString m_forme; // champs montrés (la même forme : les cases sont gardées, la frappe continue)
    QFormLayout *m_formulaire;
    QHash<QString, QLineEdit *> m_textes;
    QHash<QString, QComboBox *> m_choix;
    QHash<QString, QSpinBox *> m_parts;
    QHash<QString, QPushButton *> m_couleurs, m_enlever;
};
