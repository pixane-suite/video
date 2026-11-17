// Édition > Préférences : dossiers (projets, exportations, sauvegardes automatiques, travail) et fréquence de la
// sauvegarde automatique. Tout est enregistré dans le registre (HKCU\Software\Pixane\Pixane Video).
#pragma once

#include "dossiers.h"

#include <QDialog>
#include <QHash>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class TelechargementModele;

class DialoguePreferences : public QDialog
{
    Q_OBJECT
public:
    explicit DialoguePreferences(QWidget *parent = nullptr);

    void appliquer();                 // enregistre les choix (appelé après OK)
    bool travailChange() const;       // le dossier de travail a changé (ou a été vidé)

signals:
    void avantVider();                // le dossier de travail va être vidé
    void travailVide();               // le dossier de travail vient d'être vidé

private:
    QWidget *ligneDossier(dossiers::Genre g, const QString &titreChoix);
    void majPlace();
    void majModele();

    QHash<int, QLineEdit *> m_champs; // par genre de dossier
    QComboBox *m_minutes;
    QComboBox *m_proxys;
    QLabel *m_place;
    QLabel *m_etatModele;
    QPushButton *m_boutonModele;
    TelechargementModele *m_telechargement;
    bool m_vide = false;
};
