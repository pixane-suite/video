// Indicateur de niveau du son (à droite de l'aperçu) : deux barres (gauche, droite) graduées de -60 à 0 dB,
// vertes, jaunes au-dessus de -12 dB, rouges au-dessus de -3 dB ; la crête reste affichée un instant.
#pragma once

#include <QElapsedTimer>
#include <QWidget>

class QTimer;

class VuMetre : public QWidget
{
    Q_OBJECT
public:
    explicit VuMetre(QWidget *parent = nullptr);
    QSize sizeHint() const override;

public slots:
    void niveaux(double gauche, double droite); // crêtes (1 = maximum)
    void silence();

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void avancer();
    double m_db[2] = {-90, -90};    // niveau affiché
    double m_crete[2] = {-90, -90}; // crête retenue
    qint64 m_creteDepuis[2] = {0, 0};
    QElapsedTimer m_horloge;
    qint64 m_dernier = 0;
    QTimer *m_minuterie;
};
