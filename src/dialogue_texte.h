// Fenêtre « Enlever un texte (IA) » / « Enlever un élément (IA) » : image du clip (zoom à la roulette) avec les textes
// trouvés encadrés ; l'utilisateur garde ceux à enlever, trace ses rectangles ou peint, et choisit le début et la fin
// de la partie à traiter.
#pragma once

#include "texte_efface.h"

#include <QDialog>

#include <functional>
#include <QStringList>

class BarrePartie;
class QCheckBox;
class QComboBox;
class QLabel;
class QProcess;
class QPushButton;
class QSlider;
class VueZones;

class DialogueTexte : public QDialog
{
    Q_OBJECT
public:
    // t0 – t1 : partie du fichier utilisée par le clip (secondes) ; seconde : image montrée d'abord ; ips : images par
    // seconde du montage ; deja : ce qui est déjà enlevé (montré en gris) ; couches : résultats déjà calculés (recollés
    // sur l'image) ; element : enlever un élément (pas de recherche de texte) ; garde : choix de départ ; depart : début
    // de la partie suivante (ses cadres sont ceux de « garde »), -1 = premier passage
    DialogueTexte(const QString &source, double t0, double t1, double seconde, double ips,
                  const QVector<texteefface::Couche> &deja, const QStringList &couches, bool element,
                  const texteefface::Couche &garde, double depart, QWidget *parent = nullptr);

    ~DialogueTexte() override;
    std::function<bool(QWidget *)> demanderSuivi; // modèle du suivi : le télécharger si besoin ; faux = refusé
    texteefface::Couche choix() const;
    // plusieurs textes cochés dans « Chercher dans tout le clip » : une couche chacun (vide : voir choix())
    QVector<texteefface::Couche> plusieurs() const { return m_plusieurs; }
    void chercherPartout(); // lance (ou arrête) la recherche dans tout le clip
    bool suite() const { return m_suite; } // « Enlever et passer à la partie suivante »
    QWidget *vue() const; // l'image (essais)

private:
    void charger(bool chercher);
    void majPartie();
    void majSuivi(); // bouton, texte, masque montré
    void voirSuivi();
    void oublierSuivi(); // le choix a changé : le suivi montré n'est plus le bon
    void proposer(const QString &sortie); // textes trouvés dans tout le clip
    double temps(int image) const { return m_t0 + image / m_ips; }
    static QString heure(double seconde);

    QString m_source;
    QStringList m_couches;
    QVector<texteefface::Couche> m_deja;
    double m_t0 = 0, m_t1 = 0, m_ips = 25;
    bool m_element = false, m_suite = false;
    int m_debut = 0, m_fin = 0; // images de la partie, comptées depuis t0
    VueZones *m_vue = nullptr;
    QSlider *m_temps = nullptr;
    BarrePartie *m_barre = nullptr;
    QLabel *m_heure = nullptr;
    QLabel *m_partie = nullptr;
    QLabel *m_etat = nullptr;
    QComboBox *m_mode = nullptr;
    QPushButton *m_suivante = nullptr;
    QCheckBox *m_suivre = nullptr;
    QCheckBox *m_fines = nullptr;
    QPushButton *m_voir = nullptr;
    QProcess *m_calcul = nullptr;
    QProcess *m_balayage = nullptr; // recherche dans tout le clip
    QPushButton *m_partout = nullptr;
    QVector<texteefface::Couche> m_plusieurs;
    texteefface::Suivi m_suivi; // masques montrés (vide : rien)
    int m_reference = -1;       // image où l'élément est montré (depuis t0), -1 : pas encore
    bool m_autreImage = false;  // des zones tracées sur plusieurs images
};
