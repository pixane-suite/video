// Panneau MÉDIAS : les fichiers importés (vignettes), à poser sur la ligne de temps.
#pragma once

#include "moteur.h"
#include "projets_motion.h"

#include <QHash>
#include <QWidget>

class QListWidget;
class QListWidgetItem;
class QPushButton;
class QToolButton;

class Medias : public QWidget
{
    Q_OBJECT
public:
    explicit Medias(Moteur *moteur, QWidget *parent = nullptr);

    // Importe des fichiers ; renvoie le nombre de fichiers refusés (illisibles).
    // titre de Pixane Motion calculé à la taille du montage (net en 4K…) ; chemin : fichier déjà posé, pour son cadrage
    projets_motion::Choix aLaTaille(const QString &motion, projets_motion::Choix choix, const QString &chemin = {}) const;
    void tailleMotion(); // montage qui a changé de taille : ses titres de Pixane Motion sont recalculés
    int importer(const QStringList &chemins);
    void choisirFichiers();
    void majIcones();
    void setAffichage(const QString &mode); // "petit", "moyen", "grand" ou "liste"
    QStringList chemins() const;            // médias importés, dans l'ordre
    InfosMedia infos(const QString &chemin) const;
    void retirer(const QStringList &chemins);
    QStringList inutilises() const; // médias absents de la ligne de temps
    void retirerInutilises();       // les retire de la liste (les fichiers restent sur le disque)
    bool montrer(const QString &chemin); // le choisit et le fait voir dans la liste
    static QByteArray donneesGlisser(const InfosMedia &infos, const QString &chemin); // pour la ligne de temps
    void vider();
    void reemettre();                       // signal « importe » de nouveau pour chaque média (copies allégées)

    static QString filtreFichiers();

    // textes, logo, couleurs… du titre ; « clip » : seulement lui (0 : tous ceux qui montrent ce fichier)
    void reglerMotion(const QString &chemin, const QString &motion, int clip = 0);

signals:
    void ajouterDemande(const QStringList &chemins);
    void selection(const InfosMedia &infos);
    void message(const QString &texte);
    void importe(const InfosMedia &infos);  // un fichier vient d'être importé
    void change();                          // liste modifiée

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    QIcon iconeDe(const InfosMedia &infos) const;
    static QString marqueLumiere(const InfosMedia &infos);
    QString texteDe(const InfosMedia &infos) const; // texte sous la vignette ou dans la liste
    void majMotion(const QString &chemin, const QString &motion); // projet Pixane Motion recalculé

    Moteur *m_moteur;
    QListWidget *m_liste;
    QPushButton *m_importer;
    QPushButton *m_ajouter;
    QToolButton *m_affichage;
    QString m_mode = QStringLiteral("moyen");
    QHash<QString, InfosMedia> m_infos; // par chemin
};
