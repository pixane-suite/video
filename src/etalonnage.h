// Réglages de l'étalonnage des couleurs (panneau PROPRIÉTÉS) : roues des ombres, tons moyens et lumières ;
// éditeur de courbes ; fenêtre des mesures (histogramme et vectorscope de l'aperçu).
#pragma once

#include "couleurs_calcul.h"

#include <QImage>
#include <QWidget>

class QSlider;

// Une roue de couleur : on tire le point vers une couleur (double clic : retour au centre), et un curseur pour le
// niveau (plus sombre / plus clair).
class RoueCouleur : public QWidget
{
    Q_OBJECT
public:
    RoueCouleur(const QString &nom, QWidget *parent = nullptr);
    void montrer(const couleurs::Roue &r); // sans signal
    couleurs::Roue roue() const { return m_roue; }

signals:
    void modifiee();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void resizeEvent(QResizeEvent *) override;

private:
    QRectF cercle() const;
    void placer(QPointF p);
    QString m_nom;
    couleurs::Roue m_roue;
    QSlider *m_niveau;
    QImage m_fond;
    bool m_maj = false;
};

// Courbes : luminance, rouge, vert, bleu. Clic : ajouter un point ou le prendre ; tirer ; clic droit ou double
// clic sur un point : l'enlever.
class EditeurCourbe : public QWidget
{
    Q_OBJECT
public:
    explicit EditeurCourbe(QWidget *parent = nullptr);
    void montrer(const couleurs::Courbe courbes[4]); // sans signal
    const couleurs::Courbe &courbe(int canal) const { return m_courbes[canal]; }
    void choisirCanal(int canal);
    void remettre(); // le canal choisi redevient une droite
    QSize sizeHint() const override { return {240, 200}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int l) const override { return l * 3 / 4; }

signals:
    void modifiee();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    QRectF zone() const;
    QPointF versEcran(double x, double y) const;
    std::pair<double, double> depuisEcran(QPointF p) const;
    int pointA(QPointF p) const;
    couleurs::Courbe &actuelle();
    couleurs::Courbe m_courbes[4];
    int m_canal = 0;
    int m_tire = -1;
};

// Mesures de l'image de l'aperçu : histogramme (rouge, vert, bleu, luminance) et vectorscope.
class Mesures : public QWidget
{
    Q_OBJECT
public:
    explicit Mesures(QWidget *parent = nullptr);
    void montrer(const QImage &image);
    QSize sizeHint() const override { return {560, 300}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QImage m_histo, m_vecteurs;
};
