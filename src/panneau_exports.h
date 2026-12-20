// Panneau EXPORTATIONS : la file d'exportation, avec la progression, le temps restant, Annuler et Ouvrir.
#pragma once

#include <QHash>
#include <QWidget>

class FileExport;
class QCheckBox;
class QLabel;
class QProgressBar;
class QToolButton;
class QVBoxLayout;

class PanneauExports : public QWidget
{
    Q_OBJECT
public:
    explicit PanneauExports(FileExport *file, QWidget *parent = nullptr);
    void majIcones();

    // Ouvre l'Explorateur avec le fichier sélectionné.
    static void montrerDansExplorateur(const QString &fichier);

signals:
    void exportTermine(const QString &fichier, bool reussi); // pour la notification de Windows
    void eteindreDemande(); // case « Éteindre l'ordinateur… » cochée et plus rien dans la file
    void fileFinie(const QString &dernier, bool reussi, int reussis, int echecs); // plus rien dans la file
    void modifierDemande(int id); // « Modifier… » : la fenêtre d'exportation avec ses réglages

private:
    struct Ligne {
        QWidget *cadre;
        QLabel *nom, *etat;
        QProgressBar *barre;
        QToolButton *ouvrir, *fermer, *pause, *modifier, *refaire;
        QString couleur; // couleur de l'état déjà posée
    };
    void ajouter(int id);
    void maj(int id);
    void retirer(int id);
    void majVide();

    FileExport *m_file;
    QVBoxLayout *m_liste;
    QLabel *m_vide, *m_gardee;
    QHash<int, Ligne> m_lignes;
    int m_lotReussis = 0, m_lotEchecs = 0; // depuis que la file s'est remplie
    QHash<int, int> m_etats; // état précédent de chaque tâche (pour voir celles qui viennent de finir)
    QCheckBox *m_eteindre;
    QToolButton *m_toutPause, *m_arreter, *m_enregistrer, *m_ouvrirFile;
    void majBarre();
    void demanderPause(int id);  // 0 : toute la file ; propose de finir d'abord le fichier en cours
    void demanderRefaire(int id);
    void demanderArret(int id);  // celle qui a commencé ; propose de finir d'abord ce fichier
    void demanderArretFile();    // toute la file, qui attendra « Démarrer »
    void demanderRetrait(int id); // croix d'une exportation pas commencée
};
