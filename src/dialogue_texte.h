// Fenêtre « Enlever un texte (IA) » : image du clip avec les textes trouvés encadrés ; l'utilisateur garde ceux à
// enlever, en retire, ou trace ses propres rectangles ; il choisit aussi ce qui est enlevé (lettres, bloc, rectangle).
#pragma once

#include <QDialog>
#include <QImage>
#include <QRectF>
#include <QStringList>
#include <QVector>

class QComboBox;
class QLabel;
class QSlider;
class VueZones;

class DialogueTexte : public QDialog
{
    Q_OBJECT
public:
    // t0 – t1 : partie du fichier utilisée par le clip (secondes) ; seconde : image montrée d'abord ; deja : zones des
    // textes déjà enlevés (montrées en gris) ; couches : leurs résultats déjà calculés (recollés sur l'image montrée)
    DialogueTexte(const QString &source, double t0, double t1, double seconde, const QVector<QRectF> &deja,
                  const QImage &dejaPeint, const QStringList &couches, int mode, QWidget *parent = nullptr);

    QVector<QRectF> zones() const; // le nouveau texte à enlever
    QImage pinceau() const;        // zone peinte (gris, blanc = zone), vide si rien n'est peint
    int mode() const;

private:
    void charger(double seconde, bool ajouterTrouves);

    QString m_source;
    QStringList m_couches;
    QVector<QRectF> m_deja;
    double m_t0 = 0, m_t1 = 0;
    VueZones *m_vue = nullptr;
    QSlider *m_temps = nullptr;
    QLabel *m_heure = nullptr;
    QLabel *m_etat = nullptr;
    QComboBox *m_mode = nullptr;
};
