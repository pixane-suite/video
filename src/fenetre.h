// Fenêtre principale de Pixane Video : menus et barre en haut, MÉDIAS à gauche, moniteur au centre,
// PROPRIÉTÉS à droite, LIGNE DE TEMPS en bas (disposition dans l'esprit de Pixane Photo).
#pragma once

#include "theme.h"

#include <QMainWindow>

class FileExport;
class LigneTemps;
class PanneauExports;
class PanneauTransitions;
class ProprietesClip;
class Medias;
class Moniteur;
class Moteur;
class QAction;
class QLabel;
class QToolBar;
struct InfosMedia;

class Fenetre : public QMainWindow
{
    Q_OBJECT
public:
    explicit Fenetre(QWidget *parent = nullptr);
    ~Fenetre() override;

    // Fichiers donnés au lancement (« Ouvrir avec Pixane Video ») : importés dans MÉDIAS.
    void importer(const QStringList &chemins);

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    void creerActions();
    void creerMenus();
    void creerBarre();
    void creerPanneaux();
    void choisirTheme(theme::Mode mode);
    void majIcones();
    void ajouterTitre(const QString &modele);
    void poserTransition(const QString &genre); // sur la coupe la plus proche de la tête de lecture
    void supprimerChoix();
    void ajouterALaLigneDeTemps(const QString &chemin);
    void aPropos();
    void majEdition();
    void exporter();
    int echelleReglee() const;   // Affichage > Taille de l'interface (en %)
    int tailleIcones() const;    // Affichage > Taille des icônes des outils (en pixels)
    void changerEchelle(int pc);
    void changerTailleIcones(int n);
    void redemarrer();

    Moteur *m_moteur;
    Moniteur *m_moniteur;
    Medias *m_medias;
    LigneTemps *m_ligneTemps;
    ProprietesClip *m_proprietes;
    PanneauTransitions *m_transitions;
    FileExport *m_exports;
    PanneauExports *m_panneauExports;
    int m_numeroExport = 0;
    QToolBar *m_barre = nullptr;
    QLabel *m_etatProfil;
    theme::Mode m_mode = theme::Mode::Auto;
    QString m_signatureWindows;

    QAction *m_aImporter, *m_aExporter, *m_aQuitter;
    QAction *m_aAnnuler, *m_aRetablir, *m_aCouper, *m_aSupprimer, *m_aSupprimerRefermer, *m_aMagnetisme;
    QAction *m_aTitre, *m_aTransition, *m_aDelier, *m_aPisteVideo, *m_aPisteAudio;
    QAction *m_aLecture, *m_aPrec, *m_aSuiv, *m_aDebut, *m_aFin;
    QAction *m_aZoomPlus, *m_aZoomMoins, *m_aAjuster;
    QAction *m_aThemeAuto, *m_aThemeClair, *m_aThemeSombre, *m_aBasculerTheme;
    QAction *m_aAPropos;
};
