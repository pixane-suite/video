// Égaliseur, compresseur et plugins (VST3, CLAP) d'une piste audio (clic droit sur la piste) : 5 curseurs, réglages
// tout faits, compresseur, liste des plugins (réglés dans leur fenêtre, ouverte par pixane-plugins.exe). Les
// changements s'entendent tout de suite ; Annuler remet les réglages d'avant.
#pragma once

#include "moteur.h"

#include <QDateTime>
#include <QDialog>
#include <QHash>

class QComboBox;
class QLabel;
class QListWidget;
class QProcess;
class QPushButton;
class QSlider;

class DialogueSonPiste : public QDialog
{
    Q_OBJECT
public:
    DialogueSonPiste(Moteur *moteur, int piste, QWidget *parent = nullptr);

    struct Prereglage {
        QString nom;
        double bandes[5];
    };
    static QVector<Prereglage> prereglages();

    ~DialogueSonPiste() override;

protected:
    void reject() override;
    void accept() override;

private:
    void montrer(const SonPiste &s);
    void envoyer();
    Moteur *m_moteur;
    int m_piste;
    SonPiste m_avant;
    QSlider *m_curseurs[5];
    QLabel *m_valeurs[5];
    QComboBox *m_prereglage, *m_compresseur;
    bool m_maj = false;

    // plugins : liste, clés (fichiers d'état des fenêtres de réglage), fenêtres ouvertes
    void montrerPlugins(int choisi = -1);
    void ajouterPlugin();
    void reglerPlugin();
    bool lireEtats(); // états écrits par les fenêtres de réglage ; true si l'un a changé
    void fermerReglages();
    QVector<PluginSon> m_plugins;
    QStringList m_cles;
    QHash<QString, QProcess *> m_reglages;
    QHash<QString, QDateTime> m_dates;
    QListWidget *m_liste;
    QPushButton *m_regler, *m_retirer, *m_monter, *m_descendre;
};
