// Cadre à la souris sur l'aperçu, pour le clip choisi (vidéo, image, titre, bandeau…) :
// - « Déplacer » : glisser le clip pour le placer où on veut, poignées des coins pour l'agrandir / le réduire ;
// - « Recadrer » : poignées des bords et des coins pour retirer des bords, glisser l'intérieur pour déplacer la découpe.
// Les valeurs vont dans les effets du clip (cadre : zoom, x, y ; recadrage : gauche, droite, haut, bas).
#pragma once

#include "moteur.h"

#include <QHash>
#include <QTimer>
#include <QWidget>

class EcranVideo;

class Cadreur : public QWidget
{
    Q_OBJECT
public:
    Cadreur(Moteur *moteur, EcranVideo *ecran);
    void setClip(int id);
    void setRecadrer(bool oui);
    bool recadrer() const { return m_recadrer; }

    // place du clip dans l'image du montage (fractions 0..1) : image entière du clip (avant recadrage) et partie
    // visible (après recadrage). Pour un titre : la partie occupée par le texte. Faux : pas de cadre à montrer.
    bool zones(QRectF &image, QRectF &visible) const;

signals:
    void recadrerChange(bool oui);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    enum Prise { Aucune, Interieur, G, D, H, B, HG, HD, BG, BD };
    bool actif() const;
    QRectF versEcran(const QRectF &f) const;
    Prise priseA(QPointF p) const;
    void majCurseur(Prise p);
    QRectF boiteTitre(const ClipPose &c) const;
    bool mouvementAnime(const Effets &e) const;
    void envoyer();
    void maj();

    Moteur *m_moteur;
    EcranVideo *m_ecran;
    int m_clip = 0;
    bool m_recadrer = false;
    // glisser
    Prise m_prise = Aucune;
    QPointF m_depart;
    Effets m_effetsDepart;
    QRectF m_imageDepart, m_visibleDepart;
    Effets m_enCours;
    bool m_aEnvoyer = false;
    QTimer m_envoi;
    mutable QHash<QString, QRectF> m_boites; // place du texte des titres
};
