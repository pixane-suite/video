// Fenêtre « Installer le moteur IA » : sans moteur sur l'ordinateur, installe celui de la Suite Pixane (ComfyUI + Flux Fill) ;
// avec un moteur déjà là (installé par Pixane Photo, ComfyUI Desktop…), n'ajoute que ce qui manque à Pixane Video.
#pragma once

#include "installation_moteur.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTreeWidget;
class QWidget;

class DialogueMoteur : public QDialog
{
    Q_OBJECT
public:
    explicit DialogueMoteur(QWidget *parent = nullptr);

    void reject() override;

private:
    void analyser();
    void montrer(const QVector<installmoteur::Element> &elements, bool complet);
    void actualiser();
    void commencer();

    QLabel *m_intro, *m_place, *m_vitesse;
    QTreeWidget *m_liste;
    QWidget *m_ligneDossier;
    QLineEdit *m_dossier;
    QCheckBox *m_accepte;
    QLabel *m_lien;
    QProgressBar *m_barre;
    QPushButton *m_installer, *m_fermer;
    QVector<installmoteur::Element> m_elements;
    QVector<installmoteur::Element> m_tous; // avec l'IA vidéo (m_video décide)
    QCheckBox *m_video = nullptr;
    bool m_complet = false;
    QString m_python;
    installmoteur::Installation *m_travail = nullptr;
};
