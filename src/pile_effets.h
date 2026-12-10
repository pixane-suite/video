// PROPRIÉTÉS > EFFETS AJOUTÉS : la pile d'effets Pixane d'un clip (lueur, VHS, tourbillon…), avec la galerie
// « Ajouter un effet… » (catégories, recherche, aperçu sur l'image du clip).
#pragma once

#include <QDialog>
#include <QImage>
#include <QWidget>

class Moteur;
class QLineEdit;
class QListWidget;
class QLabel;
class QComboBox;
class QVBoxLayout;

class DialogueEffets : public QDialog
{
    Q_OBJECT

public:
    // image : image du clip (aperçu de chaque effet dessus) ; peut être vide
    // son : effets du son seulement (clip de son)
    DialogueEffets(const QImage &image, QWidget *parent = nullptr, bool son = false);
    QString choisi() const { return m_choisi; }

private:
    void filtrer();
    QListWidget *m_liste;
    QLineEdit *m_recherche;
    QComboBox *m_categorie;
    QLabel *m_description;
    QString m_choisi;
};

class PileEffets : public QWidget
{
    Q_OBJECT

public:
    PileEffets(Moteur *moteur, QWidget *parent = nullptr);
    void montrer(int clip); // clip choisi (0 : aucun)
    void majPosition();     // tête de lecture déplacée : valeurs des réglages animés et boutons d'images clés
    bool aDesCles() const;  // au moins un réglage d'effet ajouté animé

private:
    void reconstruire();
    int imageCle() const; // image du fichier sous la tête de lecture
    void basculerCle(int index, int reglage);
    void ajouter();
    void changer(int index, int reglage, double valeur);
    void deplacer(int index, int sens); // -1 monter, +1 descendre, 0 supprimer
    void activer(int index, bool oui);
    Moteur *m_moteur;
    int m_clip = 0;
    QVBoxLayout *m_liste;
    QStringList m_forme; // ids affichés (reconstruire seulement si la pile change de forme)
    bool m_maj = false;
};
