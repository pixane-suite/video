// Ligne de temps : règle graduée, pistes V2 (titres, incrustations), V1 (vidéo) et A1 (son), clips, transitions,
// tête de lecture.
// Souris : clic = choisir un clip / une transition ou placer la tête de lecture ; glisser un clip = le déplacer
// (aussi d'une piste à l'autre) ; glisser un bord = le rogner ; glisser une poignée ronde en haut d'un coin =
// régler le fondu ; Ctrl + molette = zoom. On peut déposer une transition (panneau TRANSITIONS) sur une coupe.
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
    int transitionChoisie() const { return m_transitionChoisie; }
    void choisir(int id);
    void choisirTransition(int id);
    bool magnetisme() const { return m_magnetisme; }
    void setMagnetisme(bool actif) { m_magnetisme = actif; }

signals:
    void selectionChangee(int id);
    void transitionChangee(int id);
    void transitionDeposee(int gauche, int droite, const QString &genre);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *) override;
    void leaveEvent(QEvent *) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dragLeaveEvent(QDragLeaveEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    enum class Geste { Aucun, Tete, Deplacer, RognerGauche, RognerDroite, FonduOuverture, FonduFermeture, Transition };
    struct Touche {
        int id = 0;
        Geste geste = Geste::Aucun;
    };

    int imageA(double x) const;      // image sous la position x (en pixels)
    double xDe(int image) const;     // position x d'une image
    int largeurUtile() const;
    void majDefilement();
    void suivreTete();
    double hautPiste(int rangee) const;        // rangée 0 = V2, 1 = V1, 2 = A1
    static int rangeeDe(int piste) { return piste == 1 ? 0 : 1; }
    int pisteA(double y) const;                // piste (0 = V1, 1 = V2) sous y, -1 si aucune
    QRectF rectClip(const ClipPose &c) const;
    QRectF rectTransition(const TransitionPose &t) const;
    QPointF poigneeFondu(const ClipPose &c, bool ouverture) const;
    Touche toucheA(const QPointF &p) const;  // ce qui se trouve sous la souris
    int aimanter(int image, int saufId, int *repere = nullptr) const; // colle aux repères proches
    const ClipPose *clip(int id) const;
    bool coupeSous(const QPointF &p, int &gauche, int &droite) const; // dépôt d'une transition

    Moteur *m_moteur;
    QScrollBar *m_defilement;
    QVector<ClipPose> m_clips;
    QVector<TransitionPose> m_transitions;
    int m_tete = 0;
    double m_pixelsParImage = 2.0;
    int m_selection = 0;
    int m_transitionChoisie = 0;
    bool m_magnetisme = true;

    // geste en cours
    Geste m_geste = Geste::Aucun;
    int m_idGeste = 0;
    int m_decalage = 0;     // déplacement : écart entre la souris et le début du clip (en images)
    int m_apercu = -1;      // déplacement : nouveau début ; rognage : nouvelle position du bord ; fondu : durée
    int m_pisteApercu = -1; // déplacement : piste visée
    int m_repere = -1;      // repère magnétique atteint (trait affiché)
    QPointF m_appui;
    bool m_bouge = false;
    int m_coupeVisee = -1;  // glisser-déposer d'une transition : position de la coupe visée
    int m_pisteVisee = -1;
};
