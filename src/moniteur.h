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
    void setFondNoir(bool noir) { m_noir = noir; }

signals:
    void doubleClic();

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override { emit doubleClic(); }

private:
    QImage m_image;
    double m_rapport = 16.0 / 9.0;
    bool m_noir = false;
};

// Aperçu en plein écran (sur le 2e écran s'il y en a un) : Échap, F11 ou double-clic pour revenir ; Espace, J, K,
// L et les flèches marchent comme dans la fenêtre.
class PleinEcran : public EcranVideo
{
    Q_OBJECT
public:
    explicit PleinEcran(Moteur *moteur, QWidget *parent = nullptr);

signals:
    void fermer();
    void touche(int touche);

protected:
    void keyPressEvent(QKeyEvent *e) override;
};

class Moniteur : public QWidget
{
    Q_OBJECT
public:
    explicit Moniteur(Moteur *moteur, QWidget *parent = nullptr);
    void majIcones();
    EcranVideo *ecran() const { return m_ecran; }

signals:
    void pleinEcranDemande();

private:
    void majTemps(int position);

    Moteur *m_moteur;
    EcranVideo *m_ecran;
    QLabel *m_temps;
    QLabel *m_total;
    QToolButton *m_debut, *m_prec, *m_lecture, *m_suiv, *m_fin;
};
