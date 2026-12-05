// Logo posé sur toute la vidéo exportée : choisir l'image, la placer à la souris (glisser) ou par une position toute
// faite (coins, bords, milieu) et un décalage en pixels, l'agrandir ou la rétrécir (coin en bas à droite, roulette,
// taille en %), son opacité et un fondu au début et à la fin. Place et largeur en fraction de l'image (0..1).
#pragma once

#include <QDialog>
#include <QImage>

class QComboBox;
class QDoubleSpinBox;
class QSpinBox;
class ZoneLogo;

struct ReglagesLogo {
    QString fichier;
    double x = 0.82, y = 0.05, largeur = 0.14; // fractions de l'image exportée
    int opacite = 100;                         // %
    double fondu = 0;                          // secondes, au début et à la fin
};

class DialogueLogo : public QDialog
{
    Q_OBJECT
public:
    // fond : image du montage ; taille : taille de l'image exportée (pour les pixels)
    DialogueLogo(const QImage &fond, QSize taille, const ReglagesLogo &r, QWidget *parent = nullptr);
    ReglagesLogo reglages() const;

private:
    void choisir();
    void majChamps();    // la zone a changé (souris) : les champs suivent
    void placer(int i);  // position toute faite
    ZoneLogo *m_zone;
    QSize m_tailleExport;
    QComboBox *m_position;
    QSpinBox *m_x, *m_y, *m_opacite;
    QDoubleSpinBox *m_taille, *m_fondu;
    bool m_maj = false;
};
