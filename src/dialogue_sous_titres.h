// Sous-titres > Sous-titres automatiques… : choix de la langue parlée et de la longueur des sous-titres, téléchargement
// du modèle s'il manque, puis calcul en arrière-plan (la fenêtre montre l'avancement et peut l'arrêter).
#pragma once

#include "sous_titres.h"

#include <QDialog>

class Moteur;
class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;

class DialogueSousTitres : public QDialog
{
    Q_OBJECT
public:
    DialogueSousTitres(Moteur *moteur, QWidget *parent = nullptr);
    int nombrePoses() const { return m_poses; } // sous-titres posés (0 si rien n'a été fait)
    QString langueTrouvee() const { return m_langueTrouvee; }

protected:
    void reject() override;

private:
    void majModele();
    void creer();
    void finir(const QVector<SousTitre> &st, const QString &langue);
    void occupe(bool oui);

    Moteur *m_moteur;
    TelechargementModele *m_telechargement;
    Transcription *m_transcription;
    QLabel *m_etatModele, *m_etape, *m_materiel;
    QPushButton *m_telecharger, *m_creer, *m_fermer;
    QComboBox *m_langue, *m_longueur;
    QCheckBox *m_karaoke;
    class BoutonCouleur *m_couleurTexte, *m_couleurChantee;
    QProgressBar *m_barre;
    int m_poses = 0;
    QString m_langueTrouvee;
};
