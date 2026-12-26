// Fenêtre « Enlever un texte (IA) » : recherche des textes dans tout le clip (pixane-ia balayer) et liste des textes
// trouvés, avec leur image, leur début et leur fin : ceux qui sont cochés sont enlevés en une fois.
#pragma once

#include <QDialog>
#include <QRectF>
#include <QString>
#include <QVector>

class QListWidget;

namespace texteefface {

struct Trouve {
    double debut = 0, fin = 0; // secondes du fichier
    QRectF zone;               // fractions de l'image
    QString image;             // vignette (jpg)
};
// Lignes « texte <début> <fin> <x0> <y0> <x1> <y1> <image.jpg> » de pixane-ia.
QVector<Trouve> lireTrouves(const QString &sortie);

} // namespace texteefface

class DialogueTextesTrouves : public QDialog
{
    Q_OBJECT
public:
    // t0 : début du clip dans le fichier (les temps sont montrés depuis le début du clip)
    DialogueTextesTrouves(const QVector<texteefface::Trouve> &textes, double t0, QWidget *parent = nullptr);
    QVector<int> coches() const;
    int aMontrer() const { return m_montrer; } // « Montrer » : celui-là, dans la fenêtre d'effacement ; -1 : aucun
    void cocher(int i, bool oui);              // essais

private:
    QListWidget *m_liste = nullptr;
    int m_montrer = -1;
};
