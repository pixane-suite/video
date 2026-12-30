// Fenêtre principale de Pixane Video : menus et barre en haut, MÉDIAS à gauche, moniteur au centre,
// PROPRIÉTÉS à droite, LIGNE DE TEMPS en bas (disposition dans l'esprit de Pixane Photo).
#pragma once

#include <memory>

#include "aide.h"
#include "assistant.h"
#include "etiquettes.h"
#include "sauvegarde_auto.h"
#include "theme.h"

#include <QTime>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QMainWindow>
#include <QTimer>
#include <QSet>
#include <QPointer>

class FileExport;
class TitrePanneau;
class FileProxys;
class FileDetourage;
struct ClipPose;
class FileTextes;
class PleinEcran;
namespace modelesia {
struct Modele;
}
class LigneTemps;
class PanneauExports;
class PanneauTransitions;
class PanneauProjet;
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
    // captures des tutoriels : une action de l'assistant IA, sans serveur ni branchement ; vide, ou l'erreur
    QString jouerAssistant(const QString &nom, const QJsonObject &args);
    void essaiSinge();                       // crash test (singe.h)
    int essaiPanneaux(const QString &etape);  // essais (PIXANE_ESSAI_PANNEAUX)
    explicit Fenetre(QWidget *parent = nullptr);
    ~Fenetre() override;

    static constexpr const char *EXTENSION = ".pixvid"; // projets

    // Fichiers donnés au lancement (« Ouvrir avec Pixane Video ») : importés dans MÉDIAS.
    void importer(const QStringList &chemins);
    // fichiers .pixpack : ajoutés par la fenêtre Packs Pixane ; renvoie les autres fichiers
    QStringList ouvrirPacks(const QStringList &fichiers);
    // Au lancement : sauvegarde automatique à récupérer, projet (.pixvid) ou médias donnés.
    void demarrerAvec(const QStringList &arguments);
    bool fermee() const { return m_fermee; } // fermée pendant une question du démarrage : ne pas lancer la boucle du programme
    void ouvrirDemande(const QStringList &fichiers); // Pixane Video relancé : passer devant et ouvrir ces fichiers
    void essaiPoser(const QStringList &chemins) { ajouterALaLigneDeTemps(chemins); } // essais (PIXANE_ESSAI_POSER)
    int essaiAssistant(const QString &video, const QString &dossier); // outils de l'assistant IA : nb d'erreurs
    void oublierSessionAssistant(); // projet changé : son point de restauration ne vaut plus
    int essaiRouvrir(const QString &video, const QString &dossier); // essai de Ctrl+Z après fermeture : nb d'erreurs
    int essaiRetouche(const QString &video, const QString &dossier); // essai de « Modifier le montage » : nb d'erreurs
    int essaiLier(const QString &video); // essai de la sélection multiple et du lien (vrais clics) : nb d'erreurs
    int essaiDepot(const QStringList &fichiers, const QString &image); // fichiers de l'Explorateur sur la ligne de temps : nb d'erreurs
    int essaiQuitter(const QString &video, const QString &dossier); // fermeture pendant une exportation : nb d'erreurs
    int essaiBarre(const QString &image); // essai de la barre personnalisable (image de la fenêtre de choix) : nb d'erreurs

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    void creerActions();
    void creerMenus();
    void creerBarre();
    void creerPanneaux();
    void empilerPanneaux();
    TitrePanneau *titrePanneau(const char *nom) const;
    // fenetre_panneaux.cpp
    QStringList panneauxReplies() const;
    void retenirInterface();        // place de la fenêtre et des panneaux
    void ramenerPanneaux();         // panneau détaché hors de tout écran
    void surveillerPanneaux();
    void creerMenuDispositions(QMenu *affichage);
    void poserDisposition(const QByteArray &etat, const QStringList &replies);
    void dispositionDeDepart();
    void enregistrerDisposition(QString nom);
    QByteArray m_dispositionDefaut;
    void choisirTheme(theme::Mode mode);
    void majIcones();
    void ajouterTitre(const QString &modele);
    bool supprimerClips(const QVector<int> &ids, bool refermer, int *reste = nullptr); // une seule annulation
    void choisirModeleTitre();
    void choisirTitreMotion();
    // « Modifier dans Pixane Motion » (fenetre_motion.cpp)
    void clipMotion(int id, int action);         // 0 modifier, 1 mettre à jour, 2 revenir au clip d'origine
    void modifierDansMotion(int id);
    bool majClipMotion(const QString &projet);
    void retourDeMotion();                       // Pixane Video revient devant : un projet Motion du montage a-t-il changé ?
    QSet<QString> m_motionVus;                   // contenus déjà proposés pendant cette session
    bool m_motionOccupe = false, m_motionAttend = false;
    void reglerTitreMotion(int id); // clip calculé par Pixane Motion : sa fenêtre de réglage
    void avancerFleche(int sens);
    int dureeNouvelleTransition() const;      // en images
    void taperDureeTransition(int id);
    void modifierExport(int id);
    // barre d'outils personnalisable (barre_perso.h)
    QStringList m_barreDefaut, m_barreTexte;
    QAction *m_aPersonnaliserBarre = nullptr;
    void remplirBarre();
    void personnaliserBarre();             // ← / → : plus vite si la touche reste enfoncée
    QElapsedTimer m_flecheChrono;
    int m_flecheRepete = 0, m_flecheSens = 0;
    void poserTransition(const QString &genre); // sur la coupe la plus proche de la tête de lecture
    // panneau EFFETS : effet (ou « fondu:<genre> ») ajouté à un clip ; debut : fondu d'ouverture (sinon de fin)
    void appliquerEffet(int clip, const QString &effet, bool debut);
    void supprimerChoix();
    void ajouterALaLigneDeTemps(const QStringList &chemins);
    void poserMedia(const QString &chemin, int debut, int piste);
    void poserFichiers(const QStringList &fichiers, int debut, int piste); // glissés depuis l'Explorateur : importés puis posés
    void aPropos();
    void ajouterVisualiseur(int id); // pour ce clip (et son son lié), ou tout le son du montage
    void separerVoix(int id, const QString &mode); // voix / musique (IA) pour le son de ce clip
    // agrandir (IA, ×2 ou ×4) ou ralentir en douceur (IA, ×2, ×4, ×8) la partie utilisée d'un clip vidéo : une copie
    // est calculée, posée sur la piste du dessus au même endroit, et l'original est désactivé
    void ameliorerVideo(int id, bool ralentir, int facteur);
    void avantApres(const ClipPose &c); // clip dont un texte ou un élément est enlevé : les deux images côte à côte
    void enleverTexte(int id, int action); // enlever (IA) : 4 = avant / après, 1 = un texte de plus, 3 = un élément, 0 = tout remis, 2 = le dernier
    void egaliserVolume(int id); // même volume perçu (EBU R128) : ce clip et ses liés, sinon tous les sons
    void capturer();             // écran et webcam (pixane-capture.exe)
    void poserCapture(const QString &ecran, const QString &webcam, bool zoomSouris = false);
    void multicam();             // caler plusieurs caméras par le son, puis choisir la caméra montrée
    void formatMontage();        // format vertical / carré…, recadrage automatique sur le sujet
    void enregistrerVoixOff();   // micro -> WAV posé sur une piste de son libre
    void baisserSousLaVoix();    // ducking : la musique baisse quand on entend la voix
    void finSansVoix(int id); // fin douce sans la voix : modèle demandé, puis séparation
    void verifierSeparations();                   // lance les séparations attendues par des clips
    void guide(const QString &chapitre = QString()); // Aide > Guide ; F1 : sur les raccourcis
    QPointer<aide::FenetreGuide> m_guide;
    void tutoriels(); // Aide > Tutoriels
    QPointer<aide::FenetreGuide> m_fenetreTutos;
    QSet<QString> m_echecsSeparation; // fichiers dont la séparation a échoué (pas relancée toute seule)
    aide::MisesAJour *m_misesAJour = nullptr;
    void majEdition();
    void exporter();
    int echelleReglee() const;   // Affichage > Taille de l'interface (en %)
    int tailleIcones() const;    // Affichage > Taille des icônes des outils (en pixels)
    void changerEchelle(int pc);
    void changerTailleIcones(int n);
    void redemarrer();

    // projets (fenetre_projet.cpp)
    void creerProjet();
    void nouveauProjet();
    bool fermerProjet();                // faux si l'utilisateur annule (projet non enregistré)
    void reglagesMontage(bool nouveau); // taille et cadence du montage (au nouveau projet ou plus tard)
    void ouvrirProjet(const QString &chemin = QString());
    void rassemblerProjet();
    void marqueursRythme(int id);
    bool chargerProjet(const QString &chemin, bool recuperation);
    bool enregistrerProjet(bool sous);
    bool enregistrerVers(const QString &chemin); // sans fenêtre (menu après le choix du fichier, assistant IA)
    bool ecrireProjet(const QString &chemin, const QJsonObject &projet);
    bool demanderEnregistrer(); // false : l'utilisateur annule
    // Projets fermés (Fermer, Nouveau, Ouvrir…) : gardés pendant la session avec leur historique ; quand il n'y a plus
    // rien à annuler, Ctrl+Z rouvre le dernier tel qu'il était, puis ses propres annulations continuent
    struct ProjetFerme; // dans fenetre_projet.cpp
    QVector<std::shared_ptr<ProjetFerme>> m_fermes;
    QString nomProjetFerme() const; // nom du dernier projet fermé (texte d'« Annuler »)
    void garderProjetFerme();
    std::shared_ptr<ProjetFerme> instantaneProjet(); // le montage tel qu'il est, avec son historique (nul : rien à garder)
    bool rendreProjet(const ProjetFerme &p);         // le remet tel qu'il était
    // « Modifier le montage sur la ligne de temps » d'une exportation de la file (chrypox, 20/12/2026) : le montage
    // en cours est mis de côté, puis rendu tel quel après « Mettre à jour l'exportation » ou « Abandonner »
    struct Retouche; // dans fenetre_projet.cpp
    std::shared_ptr<Retouche> m_retouche;
    QWidget *m_barreRetouche = nullptr;
    class QLabel *m_texteRetouche = nullptr;
    void commencerRetouche(int id, const QString &fichier, const QString &prereglage, const QJsonObject &reglages);
    bool finirRetouche(bool mettreAJour); // faux : rien n'a changé (mise à jour impossible)
    void abandonnerRetouche();            // avec une question si le montage a été modifié
    bool sortirRetouche();                // avant de fermer ou d'ouvrir autre chose ; faux : l'utilisateur annule
    bool rouvrirProjetFerme();
    void annulerTout(); // Ctrl+Z : annule dans le montage, sinon rouvre le projet fermé
    QJsonObject projetVersJson(const QString &dossier) const;
    void ajouterRecent(const QString &chemin);
    void majRecents();
    void majTitre();
    void sauvegardeAuto();
    void garderInfos(const etiquettes::Infos &i); // artiste, titre, année, gardés dans le projet
    void infosVideo();                            // les écrire dans une vidéo déjà faite
    void notifierExport(const QString &fichier, bool reussi); // Préférences > Montage > Exportation
    void reprendreExports(); // au démarrage : exportations pas finies la dernière fois
    QStringList gardesTravail() const; // fichiers du dossier de travail du montage ouvert (menage.h)
    void notifierFileFinie(const QString &dernier, bool reussi, int reussis, int echecs); // + petite mélodie
    void notification(const QString &titre, const QString &texte, const QString &fichier, bool reussi);
    void eteindreOrdinateur();                                // case sous la liste des exportations
    bool m_fermee = false;
    bool m_questionMontage = false; // « Récupérer le montage ? » affichée : la sauvegarde automatique reste
    bool m_extinction = false;
    bool m_attenteFin = false; // fermeture demandée : le fichier en cours d'exportation se finit
    bool attendreFinExport();  // faux : rester ouvert (demandé, ou exportation en échec)
    void reglerSauvegardeAuto();
    void preferences();
    void couleursSousTitres(); // texte, contour, karaoké : tous les sous-titres de la piste choisie (ou de toutes)
    int m_ongletPreferences = -1; // onglet ouvert par preferences() (menu IA : l'onglet de l'IA)
    QString dossierProjets() const;
    QString fichierAuto();

    // pilotage par un assistant IA (fenetre_assistant.cpp)
    struct EtatAssistant;
    std::shared_ptr<EtatAssistant> m_assistantEtat;
    assistant::Serveur *m_assistant = nullptr;
    QVector<assistant::Outil> m_outilsAssistant;
    void creerAssistant();
    void creerOutilsAssistant();
    void majAssistant(); // serveur en marche selon Préférences > IA
    void arreterTextes(); // lien « Arrêter » de la pastille d'avancement
    void ouvrirClaudeCode(); // menu IA : coche la case et ouvre Claude Code déjà branché
    assistant::Reponse executerAssistant(const QString &nom, const QJsonObject &args);
    assistant::Reponse outilAssistant(const QString &nom, const QJsonObject &args);

    Moteur *m_moteur;
    Moniteur *m_moniteur;
    Medias *m_medias;
    QWidget *creerBarreOutils(); // outils de la souris, au-dessus des pistes
    QVector<QPair<QAction *, QString>> m_outils; // action, icône
    void couperAuxPlans(int id); // clic droit > Couper aux changements de plan
    LigneTemps *m_ligneTemps;
    ProprietesClip *m_proprietes;
    PanneauTransitions *m_transitions;
    class PanneauEffets *m_panneauEffets;
    QTimer m_minuterieVignettes;
    QString m_cleVignettes; // images montrées dans TRANSITIONS et EFFETS (vide : photos d'exemple)
    void majVignettesPanneaux();
    PanneauProjet *m_panneauProjet = nullptr;
    FileExport *m_exports;
    FileProxys *m_proxys = nullptr;
    class QLabel *m_etatProxys = nullptr;
    class QLabel *m_etatApercu = nullptr; // calcul de l'aperçu en cours
    FileDetourage *m_detourage = nullptr;
    class CacheApercu *m_cacheApercu = nullptr;
    class PanneauAngles *m_angles = nullptr;
    class QLabel *m_etatDetourage = nullptr;
    QStringList m_echecsDetourage;      // fichiers dont le calcul a échoué (pas relancé en boucle)
    bool m_refusModeleDetourage = false; // modèle refusé : ne pas redemander à chaque modification
    bool m_verifDetourage = false;
    void verifierDetourages();
    void convertirHdr(const QVector<int> &ids); // « Convertir en HDR… » : clips normaux choisis, ou tous
    void proposerHdr(); // première vidéo HDR du montage
    bool m_questionHdr = false;
    FileTextes *m_textes = nullptr;
    class QLabel *m_etatTextes = nullptr;
    class Occupation *m_occupation = nullptr;  // jauges CPU / GPU / mémoire (au milieu, en bas)
    class QLabel *m_etatAssistant = nullptr; // pastille « Assistant IA connecté » (en bas)
    QString m_clientAssistant;               // nom de l'assistant connecté (vide : en attente)
    QTime m_connexionAssistant, m_actionAssistant;
    QTime m_attenteAssistant;     // « Ouvrir Claude Code » : orange qui clignote jusqu'à la connexion (90 s au plus)
    QString m_problemeAssistant;  // rouge : pas de port libre, jeton refusé
    void majPastilleAssistant();
    QStringList m_echecsTextes; // résultats dont le calcul a échoué (pas relancé en boucle)
    void verifierTextes();
    // contrôle automatique d'un effacement fini (traces, texte resté hors de la partie) : prévient s'il faut revoir
    void signalerControle(const QString &fichier);
    // même chose en texte (temps de la ligne de temps), pour la fenêtre et pour l'assistant ; vide si rien à revoir
    QStringList resumeControle(const QString &fichier, double *premier = nullptr, bool anglais = false) const;
    bool telechargerModele(const modelesia::Modele &modele, const QString &question);
    bool modeleVoix51();   // 5.1 créé avec l'IA à l'exportation
    void ouvrirAjout51(); // piste 5.1 ajoutée à des vidéos finies
    class DialogueAjout51 *m_ajout51 = nullptr;
    QAction *m_aProxys = nullptr;
    void reglerProxys(); // copies allégées : réglage changé ou dossier de travail vidé
    PanneauExports *m_panneauExports;
    int m_numeroExport = 0;
    QToolBar *m_barre = nullptr;
    QLabel *m_etatProfil;
    theme::Mode m_mode = theme::Mode::Auto;
    QString m_signatureWindows;

    QAction *m_aInfosVideo;
    QAction *m_aImporter, *m_aImporterMontage, *m_aExporter, *m_aQuitter;
    QAction *m_aSousTitresAuto, *m_aImporterSrt, *m_aExporterSrt, *m_aRecherche, *m_aTraduire;
    void traduireSousTitres();
    class DialogueRecherche *m_recherche = nullptr;
    void rechercherParole();
    void sousTitresAuto();
    void importerSrt();
    void exporterSrt();
    void importerMontage();
    void exporterMontageXml(); // Final Cut Pro XML, pour un autre logiciel de montage
    QAction *m_aNouveau, *m_aOuvrir, *m_aEnregistrer, *m_aEnregistrerSous, *m_aPreferences, *m_aFermer;
    class QMenu *m_menuRecents = nullptr;
    class QTimer *m_autoSauvegarde = nullptr;
    QJsonObject m_infos;            // artiste, titre, année de l'exportation (gardés dans le projet)
    int m_calculsMotion = 0;        // projets Motion déjà suivis d'une sauvegarde automatique
    class QMediaDevices *m_sons = nullptr;
    QByteArray m_sonParDefaut;
    SauvegardeAuto m_fichierAuto;
    QString m_projet;            // chemin du projet ouvert (vide : pas encore enregistré)
    QString m_ouvertureProjet;   // projet en train de s'ouvrir (vide : aucun) : rien ne s'enregistre pendant ce temps
    bool m_ouvertureDemandee = false; // ouverture demandée par l'assistant, pas encore finie
    QAction *m_aCopier, *m_aColler, *m_aCollerEffets;
    void coller();
    QAction *m_aAnnuler, *m_aRetablir, *m_aCouper, *m_aSupprimer, *m_aSupprimerRefermer, *m_aMagnetisme;
    QAction *m_aTitre, *m_aTransition, *m_aDelier, *m_aLier = nullptr, *m_aFusionner = nullptr, *m_aDefusionner = nullptr, *m_aFiger, *m_aPisteVideo, *m_aPisteAudio;
    QAction *m_aLecture, *m_aPrec, *m_aSuiv, *m_aDebut, *m_aFin;
    QAction *m_aArriere, *m_aStop, *m_aAvant, *m_aPleinEcran;
    QPointer<PleinEcran> *m_pleinEcran = nullptr;
    void basculerPleinEcran();
    void toucheLecture(int touche);
    QAction *m_aZoomPlus, *m_aZoomMoins, *m_aAjuster;
    QAction *m_aThemeAuto, *m_aThemeClair, *m_aThemeSombre, *m_aBasculerTheme;
    QAction *m_aJournaux = nullptr;
    QAction *m_aRapport = nullptr;
    QAction *m_aAPropos, *m_aGuide, *m_aTutoriels, *m_aRaccourcis, *m_aChercherMaj, *m_aMajAuto;
    class Mesures *m_mesures = nullptr; // histogramme et vectorscope
    QElapsedTimer m_mesuresMontre;
};
