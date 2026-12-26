// Édition > Préférences, en onglets : affichage (thème, langue, tailles), aperçu, dossiers, sauvegarde automatique,
// intelligence artificielle. Tout est enregistré dans le registre (HKCU\Software\Pixane\Pixane Video).
#pragma once

#include "dossiers.h"
#include "theme.h"

#include <QDialog>
#include <QHash>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
namespace modelesia {
struct Modele;
}

class DialoguePreferences : public QDialog
{
    Q_OBJECT
public:
    explicit DialoguePreferences(QWidget *parent = nullptr);

    void appliquer();                 // enregistre les choix (appelé après OK)
    bool travailChange() const;       // le dossier de travail a changé (ou a été vidé)
    // Affichage : appliqué par la fenêtre (certains réglages demandent un redémarrage)
    theme::Mode modeTheme() const;
    QString langueChoisie() const;
    bool apparenceChangee() const; // police ou taille du texte changées (à appliquer avant appliquer())
    bool traductionChargee() const { return m_traductionChargee; } // traduction en essai chargée ou retirée
    int echelle() const;
    int icones() const;
    int hauteurPistes() const;

signals:
    void avantVider();                // le dossier de travail va être vidé
    void travailVide();               // le dossier de travail vient d'être vidé

private:
    QWidget *ligneDossier(dossiers::Genre g, const QString &titreChoix);
    void majPlace();
    void remplirLangues(const QString &choix);
    bool m_traductionChargee = false;
    QWidget *ligneModele(const QVector<modelesia::Modele> &modeles, const QString &nom); // un ou plusieurs fichiers

    QHash<int, QLineEdit *> m_champs; // par genre de dossier
    QComboBox *m_minutes;
    class QFontComboBox *m_police = nullptr;
    class QSpinBox *m_tailleTexte = nullptr;
    QComboBox *m_theme, *m_langue, *m_echelle, *m_icones, *m_hauteur;
    QComboBox *m_agrandi, *m_ecran, *m_langueParlee, *m_carte, *m_puissance;
    QCheckBox *m_affinerFlux = nullptr;
    QCheckBox *m_finitionVideo = nullptr;
    QCheckBox *m_finitionRapide = nullptr;
    QCheckBox *m_assistant = nullptr;
    QLineEdit *m_dossierClaude = nullptr;
    QCheckBox *m_notification = nullptr, *m_melodie = nullptr;
    QComboBox *m_lancer = nullptr;
    QCheckBox *m_garderFinies = nullptr, *m_menage = nullptr, *m_limiteApercu = nullptr;
    class QSpinBox *m_joursFinies = nullptr, *m_joursMenage = nullptr, *m_goApercu = nullptr;
    QComboBox *m_proxys;
    QComboBox *m_cadrage;
    QLabel *m_place;
    bool m_vide = false;
};
