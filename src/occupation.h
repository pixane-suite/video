// Occupation du PC dans la barre d'état (au milieu) : jauges en couleur du processeur, de la carte graphique, de la
// mémoire vidéo et de la mémoire. Mesurées une fois par seconde dans un fil à part (compteurs de Windows : marche avec
// les cartes NVIDIA, AMD et Intel). Vert jusqu'à 60 %, orange jusqu'à 85 %, rouge au-delà. Masquable : Affichage >
// Afficher l'occupation du PC (réglage « affichage/occupation »).
#pragma once

#include <QString>
#include <QThread>
#include <QWidget>

namespace occupation {

struct Mesure {
    double processeur = -1;      // % (‑1 : inconnu)
    double carte = -1;           // % du moteur de la carte le plus occupé (3D, calcul, vidéo…)
    double memoireVideo = -1;    // octets utilisés sur la carte principale
    double memoireVideoTotale = 0;
    double memoire = -1;         // octets utilisés
    double memoireTotale = 0;
    QString nomCarte;
};

bool affichee();
void setAffichee(bool oui);

} // namespace occupation

class MesureurOccupation;

class Occupation : public QWidget
{
    Q_OBJECT
public:
    explicit Occupation(QWidget *parent = nullptr);
    ~Occupation() override;
    QSize sizeHint() const override;
    void montrer(bool oui); // démarre ou arrête les mesures

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void recevoir(const occupation::Mesure &m);
    QThread m_fil;
    MesureurOccupation *m_mesureur = nullptr;
    occupation::Mesure m_mesure;
};
