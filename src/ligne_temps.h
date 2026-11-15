// Ligne de temps : règle graduée, pistes V1 (vidéo) et A1 (son), clips, tête de lecture.
// Souris : clic = choisir un clip ou placer la tête de lecture ; glisser un clip = le déplacer ;
// glisser un bord = le rogner ; Ctrl + molette = zoom. Les bords s'aimantent (clips, tête de lecture, début).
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
    int selection() const { return m_selection; }
    void choisir(int id);
    bool magnetisme() const { return m_magnetisme; }
    void setMagnetisme(bool actif) { m_magnetisme = actif; }

signals:
    void selectionChangee(int id);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    enum class Geste { Aucun, Tete, Deplacer, RognerGauche, RognerDroite };
    struct Touche { int id = 0; Geste geste = Geste::Aucun; };

    int imageA(double x) const;      // image sous la position x (en pixels)
    double xDe(int image) const;     // position x d'une image
    int largeurUtile() const;
    void majDefilement();
    void suivreTete();
    QRectF rectClip(const ClipPose &c) const;
    Touche toucheA(const QPointF &p) const;  // ce qui se trouve sous la souris
    int aimanter(int image, int saufId, int *repere = nullptr) const; // colle aux repères proches
    const ClipPose *clip(int id) const;

    Moteur *m_moteur;
    QScrollBar *m_defilement;
    QVector<ClipPose> m_clips;
    int m_tete = 0;
    double m_pixelsParImage = 2.0;
    int m_selection = 0;
    bool m_magnetisme = true;

    // geste en cours
    Geste m_geste = Geste::Aucun;
    int m_idGeste = 0;
    int m_decalage = 0;     // déplacement : écart entre la souris et le début du clip (en images)
    int m_apercu = -1;      // déplacement : nouveau début ; rognage : nouvelle position du bord
    int m_repere = -1;      // repère magnétique atteint (trait affiché)
    QPointF m_appui;
    bool m_bouge = false;
};
