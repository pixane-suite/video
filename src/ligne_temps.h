// Ligne de temps : règle graduée, pistes V1 (vidéo) et A1 (son), clips, tête de lecture.
#pragma once

#include "moteur.h"

#include <QWidget>

class QScrollBar;

class LigneTemps : public QWidget
{
    Q_OBJECT
public:
    explicit LigneTemps(Moteur *moteur, QWidget *parent = nullptr);

    void zoomer(double facteur);
    void ajusterAuMontage();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;

private:
    int imageA(double x) const;      // image sous la position x (en pixels)
    double xDe(int image) const;     // position x d'une image
    int largeurUtile() const;
    void majDefilement();
    void suivreTete();

    Moteur *m_moteur;
    QScrollBar *m_defilement;
    QVector<ClipPose> m_clips;
    int m_tete = 0;
    double m_pixelsParImage = 2.0;
};
