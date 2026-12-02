// Sous-titres > Traduire les sous-titres… : langue des sous-titres, langue voulue, modèle à télécharger (une fois),
// puis traduction en arrière-plan ; les sous-titres traduits sont posés sur une nouvelle piste (même style, mêmes
// temps), ceux d'origine peuvent être cachés.
#pragma once

#include "traduction.h"

#include <QDialog>

#include <functional>

class Moteur;
class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;

class DialogueTraduction : public QDialog
{
    Q_OBJECT
public:
    DialogueTraduction(Moteur *moteur, QWidget *parent = nullptr);
    // télécharge les fichiers qui manquent (avec avancement) ; false si refusé ou raté
    std::function<bool(const QVector<modelesia::Modele> &)> telecharger;
    int nombrePoses() const { return m_poses; }

protected:
    void reject() override;

private:
    void majCibles();
    void majModele();
    void traduire();
    void finir(const QStringList &traduits);

    Moteur *m_moteur;
    Traduction *m_traduction;
    QComboBox *m_source, *m_cible;
    QLabel *m_modele;
    QCheckBox *m_cacher;
    QProgressBar *m_barre;
    QPushButton *m_traduire;
    QVector<SousTitre> m_originaux;
    int m_poses = 0;
};
