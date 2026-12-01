// Barre de titre d'un panneau : flèche et nom (un clic replie ou déplie le panneau), détacher, fermer.
// Replié, il ne reste que la barre : les panneaux empilés au même endroit prennent la place.
#pragma once

#include <QWidget>

class QDockWidget;
class QMainWindow;
class QToolButton;

class TitrePanneau : public QWidget {
    Q_OBJECT
public:
    TitrePanneau(QMainWindow *fenetre, QDockWidget *panneau);

    bool replie() const { return m_replie; }
    void replier(bool oui);
    void majIcones();
    QSize minimumSizeHint() const override;

    // Après un changement de disposition : hauteurs des panneaux repliés (tous ceux de la fenêtre).
    static void accorder(QMainWindow *fenetre);

private:
    QMainWindow *m_fenetre;
    QDockWidget *m_panneau;
    QWidget *m_contenu;
    QToolButton *m_fleche, *m_detacher, *m_fermer;
    bool m_replie = false;
    int m_hauteur = 0; // avant d'être replié
};
