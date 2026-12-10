// Moniteur : l'image du montage et les boutons de lecture.
#pragma once

#include <QImage>
#include <QWidget>

class Moteur;
class Cadreur;
class QLabel;
class QToolButton;

// Zone d'image : garde les proportions du montage, fond « canevas » du thème. Roulette : zoom à l'endroit de la souris ;
// agrandie, l'image se déplace en la glissant ; un clic sur le pourcentage la remet entière.
class EcranVideo : public QWidget
{
    Q_OBJECT
public:
    explicit EcranVideo(QWidget *parent = nullptr);
    void montrer(const QImage &image, double rapport);
    void setFondNoir(bool noir) { m_noir = noir; }
    double zoom() const { return m_zoom; }
    void zoomer(double facteur, QPointF souris);
    void imageEntiere();
    const QImage &image() const { return m_image; }
    QRectF cadre() const;       // l'image à l'écran (avec le zoom)

signals:
    void doubleClic();

protected:
    void paintEvent(QPaintEvent *) override;
    void wheelEvent(QWheelEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    QRectF cadreEntier() const; // image entière, centrée
    QRectF pastille() const;    // pourcentage, en haut à droite
    QString texteZoom() const;
    void borner();

    QImage m_image;
    double m_rapport = 16.0 / 9.0;
    bool m_noir = false;
    double m_zoom = 1;       // 1 = image entière
    QPointF m_decalage;      // du centre de l'image, en pixels de l'écran
    QPointF m_glisse;
    bool m_enGlisse = false;
};

// Aperçu agrandi : en plein écran ou dans une fenêtre à part (sur le 2e écran s'il y en a un) : Échap, F11 ou double-clic pour revenir ; Espace, J, K,
// L et les flèches marchent comme dans la fenêtre.
class PleinEcran : public EcranVideo
{
    Q_OBJECT
public:
    // fenetre : fenêtre à part (cadre, déplaçable, redimensionnable) au lieu du plein écran
    explicit PleinEcran(Moteur *moteur, bool fenetre = false, QWidget *parent = nullptr);

signals:
    void fermer();
    void touche(int touche);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;

private:
    bool m_fenetre = false;
};

class Moniteur : public QWidget
{
    Q_OBJECT
public:
    explicit Moniteur(Moteur *moteur, QWidget *parent = nullptr);
    void majIcones();
    EcranVideo *ecran() const { return m_ecran; }
    Cadreur *cadreur() const { return m_cadreur; }

signals:
    void pleinEcranDemande();

private:
    void majTemps(int position);

    Moteur *m_moteur;
    EcranVideo *m_ecran;
    Cadreur *m_cadreur;
    QToolButton *m_recadrer;
    class QComboBox *m_qualite = nullptr;
    QLabel *m_temps;
    class QLineEdit *m_saisie = nullptr; // temps tapé au clavier (clic sur le temps)
    void saisirTemps();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QLabel *m_total;
    QToolButton *m_debut, *m_prec, *m_lecture, *m_suiv, *m_fin;
};
