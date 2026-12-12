// Bandeau artiste et titre : fenêtre montrée au moment de l'ajout. On y écrit l'artiste, le titre et l'année ; les
// options (logo, couleurs, police) sont gardées pour le bandeau suivant.
#pragma once

#include "titres.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QTimer>

class QCheckBox;
class QComboBox;
class QFontComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QWidget;

namespace logo {
// Demande un fichier de logo (PNG, SVG, JPEG, WebP… ou AI / PDF) ; renvoie le logo prêt à mettre dans le titre (vide :
// rien n'a été choisi, ou le fichier ne se lit pas : l'utilisateur en est averti).
QByteArray choisir(QWidget *parent);
QImage lire(const QString &chemin); // image nulle si le fichier ne se lit pas
}

class DialogueBandeau : public QDialog
{
    Q_OBJECT
public:
    // « nomVideo » : nom du clip sous la tête de lecture (« Artiste - Titre (année) » : champs remplis d'avance)
    DialogueBandeau(const QString &nomVideo, QSize taille, QWidget *parent = nullptr);
    Titre titre() const { return m_titre; }

    void accept() override;

private:
    void lire();
    void majApercu();               // image fixe, et les boutons
    void dessinerApercu(int image); // sur 180 images
    void jouer();                   // l'animation entière une fois, puis l'image fixe
    void majStyle();                // réglages qui servent au style choisi
    bool eventFilter(QObject *o, QEvent *e) override;
    void showEvent(QShowEvent *e) override;

    Titre m_titre;
    QSize m_taille;
    QLabel *m_apercu;
    QLineEdit *m_artiste, *m_nom, *m_annee;
    QPushButton *m_choisirLogo, *m_enleverLogo;
    QLabel *m_etatLogo;
    QPushButton *m_couleurs[6];
    QLabel *m_nomsCouleurs[6];
    QComboBox *m_style;
    QSpinBox *m_partTitre, *m_partArtiste;
    QLabel *m_origine;
    QWidget *m_ligneArriveeLogo, *m_ligneArriveeTexte;
    QFormLayout *m_options;
    QTimer m_lecture;
    QElapsedTimer m_depuis;
    QFontComboBox *m_police;
    QCheckBox *m_gras, *m_ombre;
    QComboBox *m_arrivee, *m_effet, *m_arriveeTexte, *m_effetTexte;
    QPushButton *m_couleurEffet;
};
