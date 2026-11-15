// Panneau MÉDIAS : les fichiers importés (vignettes), à poser sur la ligne de temps.
#pragma once

#include "moteur.h"

#include <QHash>
#include <QWidget>

class QListWidget;
class QListWidgetItem;
class QPushButton;

class Medias : public QWidget
{
    Q_OBJECT
public:
    explicit Medias(Moteur *moteur, QWidget *parent = nullptr);

    // Importe des fichiers ; renvoie le nombre de fichiers refusés (illisibles).
    int importer(const QStringList &chemins);
    void choisirFichiers();
    void majIcones();

    static QString filtreFichiers();

signals:
    void ajouterDemande(const QString &chemin);
    void selection(const InfosMedia &infos);
    void message(const QString &texte);

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    QIcon iconeDe(const InfosMedia &infos) const;

    Moteur *m_moteur;
    QListWidget *m_liste;
    QPushButton *m_importer;
    QPushButton *m_ajouter;
    QHash<QString, InfosMedia> m_infos; // par chemin
};
