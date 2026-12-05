// Panneau PROJET : le fichier du projet, et sous lui tous les fichiers qu'il utilise (panneau MÉDIAS et ligne de temps),
// avec leur type, leur durée, leur taille, leur dossier et le nombre de fois où ils sont utilisés.
#pragma once

#include "moteur.h"

#include <QHash>
#include <QWidget>

class Medias;
class QLabel;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

class PanneauProjet : public QWidget
{
    Q_OBJECT
public:
    PanneauProjet(Moteur *moteur, Medias *medias, QWidget *parent = nullptr);

    void setProjet(const QString &chemin, bool modifie); // chemin vide : pas encore enregistré
    void majIcones();
    void actualiser(); // tout de suite (sinon, un peu après chaque changement)

signals:
    void ajouterDemande(const QStringList &chemins);
    void montrerDemande(int clip); // montrer ce clip sur la ligne de temps
    void selection(const InfosMedia &infos);
    void enregistrerDemande();
    void reglagesMontageDemande(); // double-clic sur la ligne « Montage »

protected:
    void showEvent(QShowEvent *e) override;

private:
    struct Fichier {
        QString chemin;
        InfosMedia infos;
        int utilise = 0;    // fois sur la ligne de temps (image et son liés : une fois)
        int clip = 0;       // son premier clip
        bool media = false; // dans le panneau MÉDIAS
        bool present = true;
        qint64 octets = 0;
    };
    QVector<Fichier> lire();
    void menu(const QPoint &pos);
    QStringList choisis() const; // fichiers choisis (pas le projet)

    Moteur *m_moteur;
    Medias *m_medias;
    QLabel *m_resume;
    QTreeWidget *m_arbre;
    QTimer *m_attente;
    QString m_projet;
    bool m_modifie = false;
    QHash<QString, InfosMedia> m_connus; // fichiers de la ligne de temps qui ne sont pas dans MÉDIAS
    QHash<QString, int> m_clips;         // fichier -> son premier clip
    QString m_signature;                 // ce qui est affiché (rien à refaire si c'est pareil)
};
