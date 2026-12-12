// Fenêtres de travail et fenêtres d'attente (demandes de Christophe, 12/12/2026) :
// - boutons réduire / agrandir / fermer sur toutes les fenêtres de réglages, sans toucher à chacune ;
// - pendant un calcul, l'aperçu et la ligne de temps restent consultables (zoom, déplacement, défilement) ; ce qui
//   modifie le montage attend la fin.
#pragma once

#include <QObject>
#include <QPointer>

class QDialog;
class QMainWindow;
class QProgressDialog;

class FenetresTravail : public QObject
{
    Q_OBJECT
public:
    static void installer();                       // une fois, au démarrage
    static constexpr char LIBRE[] = "pixane_consultation"; // propriété d'une QAction permise pendant un calcul
    static void essayer(QMainWindow *f, const QString &rapport); // essais, puis ferme le programme

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    using QObject::QObject;
    void preparer(QDialog *d);
    void placer();
    bool bloquer(QObject *o, QEvent *e);

    QPointer<QProgressDialog> m_attente;           // fenêtre d'attente affichée par-dessus la fenêtre principale
    QPointer<QMainWindow> m_principale;
};
