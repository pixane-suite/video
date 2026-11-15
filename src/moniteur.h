// Moniteur : l'image du montage et les boutons de lecture.
#pragma once

#include <QImage>
#include <QWidget>

class Moteur;
class QLabel;
class QToolButton;

// Zone d'image : garde les proportions du montage, fond « canevas » du thème.
class EcranVideo : public QWidget
{
    Q_OBJECT
public:
    explicit EcranVideo(QWidget *parent = nullptr);
    void montrer(const QImage &image, double rapport);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QImage m_image;
    double m_rapport = 16.0 / 9.0;
};

class Moniteur : public QWidget
{
    Q_OBJECT
public:
    explicit Moniteur(Moteur *moteur, QWidget *parent = nullptr);
    void majIcones();

private:
    void majTemps(int position);

    Moteur *m_moteur;
    EcranVideo *m_ecran;
    QLabel *m_temps;
    QLabel *m_total;
    QToolButton *m_debut, *m_prec, *m_lecture, *m_suiv, *m_fin;
};
