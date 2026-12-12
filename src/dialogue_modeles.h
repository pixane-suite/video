// Fenêtre « Modèles de titres » : choisir un modèle, remplir ses champs, voir l'animation, l'ajouter au montage ou garder
// ses réglages sous un nom.
#pragma once

#include "modeles_titres.h"

#include <QDialog>
#include <QTimer>

#include <atomic>
#include <memory>
#include <vector>

class ChampsModele;
class QCheckBox;
class QComboBox;
class QFontComboBox;
class QLabel;
class QTreeWidget;
class QTreeWidgetItem;
class QPushButton;
class QSpinBox;
class QToolButton;

class DialogueModeles : public QDialog
{
    Q_OBJECT
public:
    // « nomVideo » : nom du clip sous la tête de lecture (« Artiste - Titre (année) » : champs remplis d'avance)
    DialogueModeles(const QString &nomVideo, QSize taille, double ips, QWidget *parent = nullptr);
    ~DialogueModeles() override;
    Titre titre() const { return m_titre; }
    void choisir(const QString &id);
    // Galerie pour un titre déjà posé : seulement ses arrivées et ses effets ; « Appliquer » au lieu d'« Ajouter ».
    void modifier(const Titre &t);

    void accept() override;

private:
    void remplirListe(const QString &choix);
    void vignettes(QTreeWidgetItem *categorie); // dessinées quand la catégorie s'ouvre
    void choisirLigne();
    void montrer();   // m_titre -> champs
    void lire();      // police, gras… -> m_titre
    void relancer();  // redessine l'animation en arrière-plan
    void image();
    void enregistrer();
    void enlever();

    struct Animation { // images dessinées en arrière-plan
        std::atomic<bool> arret{false};
        std::vector<QImage> images;
        std::vector<std::atomic<bool>> prete;
        QRect cadre; // partie montrée (zoom sur le titre), trouvée sur l'image du milieu
        explicit Animation(size_t n) : images(n), prete(n) {}
    };

    QVector<modeles::Entree> m_entrees;
    QString m_nomVideo;
    QSize m_taille;
    double m_ips;
    Titre m_titre;
    bool m_maj = false;
    std::shared_ptr<Animation> m_animation;
    int m_image = 0;
    QTimer m_lecture, m_attente;

    QTreeWidget *m_arbre;
    QTreeWidgetItem *m_arriveesLogo = nullptr, *m_effetsLogo = nullptr; // seulement s'il y a un logo
    QTreeWidgetItem *m_arriveesTexte = nullptr, *m_effetsTexte = nullptr; // pas pour nos styles de bandeau
    QTreeWidgetItem *m_animations = nullptr; // « Arrivées et sorties » : titres simples seulement
    void majCategories();
    bool m_edition = false;
    int m_indice = -1; // modèle choisi dans m_entrees
    QPushButton *m_ajouter, *m_garder;
    QLabel *m_apercu;
    ChampsModele *m_champs;
    QFontComboBox *m_police;
    QCheckBox *m_gras, *m_ombre;
    QCheckBox *m_zoom; // aperçu agrandi sur le titre
    QSpinBox *m_tailleTitre;
    QToolButton *m_positions[9];
    QWidget *m_grille;
    QLabel *m_etiquetteGrille;
    QPushButton *m_enlever;
};
