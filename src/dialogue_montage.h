// Réglages du montage : taille de l'image et cadence, choisies dans des préréglages (HD, 4K, réseaux sociaux…) ou à la
// main ; « Automatique » laisse le premier clip vidéo posé décider (montage vide seulement). La cadence ne change que
// sur un montage vide (positions et durées comptées en images).
#pragma once

#include <QDialog>
#include <QSize>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QTreeWidget;

class DialogueMontage : public QDialog
{
    Q_OBJECT
public:
    DialogueMontage(QSize taille, int ipsNum, int ipsDen, bool automatique, bool vide, QWidget *parent = nullptr);
    QSize taille() const;
    int ipsNum() const;
    int ipsDen() const;
    bool automatique() const;

private:
    void choisi();      // un préréglage est choisi
    void majTexte();    // description
    void majEtat();
    QTreeWidget *m_arbre;
    QCheckBox *m_auto;
    QSpinBox *m_largeur, *m_hauteur;
    QComboBox *m_ips;
    QLabel *m_description;
    bool m_vide;
    bool m_remplir = false;
};
