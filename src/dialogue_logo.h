// Logo posé sur toute la vidéo exportée : choisir l'image, la placer à la souris (glisser), l'agrandir ou la
// rétrécir (coin en bas à droite, roulette ou curseur). Place et largeur en fraction de l'image (0..1).
#pragma once

#include <QDialog>
#include <QImage>

class QSlider;
class ZoneLogo;

class DialogueLogo : public QDialog
{
    Q_OBJECT
public:
    DialogueLogo(const QImage &fond, double rapport, const QString &logo, double x, double y, double l, QWidget *parent = nullptr);
    QString logo() const;
    double x() const;
    double y() const;
    double largeur() const;

private:
    void choisir();
    ZoneLogo *m_zone;
    QSlider *m_taille;
};
