// « Avant / après » d'un texte ou d'un élément enlevé : la même zone du clip en grand, à la même image, avec et sans
// l'effacement ; « Éclaircir » montre les restes dans les parties sombres.
#pragma once

#include "texte_efface.h"

#include <QDialog>
#include <QImage>

class QLabel;
class QSlider;
class VueAvantApres;

class DialogueAvantApres : public QDialog
{
    Q_OBJECT
public:
    // t0 – t1 : partie du fichier utilisée par le clip (secondes) ; couches : résultats déjà calculés ; choisies : leurs zones
    DialogueAvantApres(const QString &source, double t0, double t1, double seconde, double ips,
                       const QVector<texteefface::Couche> &choisies, const QStringList &couches, QWidget *parent = nullptr);
    static QImage eclairci(const QImage &image, int force); // force : 0 (rien) à 100
    QWidget *vue() const;                                   // essais
    QImage imageAvant() const { return m_avant; }
    QImage imageApres() const { return m_apres; }

private:
    void charger();
    void montrer();

    QString m_source;
    QStringList m_couches;
    double m_t0 = 0, m_ips = 25;
    QImage m_avant, m_apres;
    VueAvantApres *m_vue = nullptr;
    QSlider *m_temps = nullptr, *m_clair = nullptr;
    QLabel *m_heure = nullptr, *m_etat = nullptr;
};
