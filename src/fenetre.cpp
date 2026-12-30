#include "dialogue_moteur.h"
#include "pastille_moteur.h"
#include "fenetre.h"
#include "autres_logiciels.h"
#include "rapport.h"
#include "avant_apres.h"
#include "veille.h"
#include "dialogue_titre_motion.h"
#include "projets_motion.h"
#include <QStorageInfo>
#include <QSaveFile>
#include <QPainter>
#include <QDesktopServices>
#include <QListWidget>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QMouseEvent>
#include "journal_bord.h"
#include "occupation.h"
#include "journal_bord_qt.h"

extern "C" {
#include <framework/mlt_version.h>
}
#include <QFrame>

#include "polices_chaud.h"
#include "etalonnage.h"
#include "voix_off.h"
#include "dossiers.h"
#include "proxys.h"
#include "ondes.h"
#include "separation.h"
#include <atomic>
#include <cstring>
#include <thread>
#include "volume_r128.h"
#include "ducking.h"
#include <QDialog>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QSet>
#include <QShortcut>
#include <QComboBox>
#include <QFormLayout>
#include <QDialogButtonBox>
#include "spectres.h"
#include "vignettes.h"
#include "vignettes_panneaux.h"
#include "vumetre.h"
#include "export_montage.h"
#include "import_montage.h"
#include "installation_polices.h"
#include "dialogue_sous_titres.h"
#include "recherche_parole.h"
#include "dialogue_traduction.h"
#include "dialogue_packs.h"
#include <QClipboard>
#include <QInputDialog>
#include <QProgressBar>
#include <QProgressDialog>
#include "rythme.h"
#include <QPointer>
#include <QScreen>
#include "detourage.h"
#include "dialogue_bandeau.h"
#include "dialogue_modeles.h"
#include "dialogue_texte.h"
#include "texte_efface.h"
#include "modeles_ia.h"
#include <QEventLoop>
#include <QProgressDialog>
#include "sous_titres.h"

#include "cadrage.h"
#include "dialogue_ajout51.h"
#include "dialogue_export.h"
#include "exportation.h"
#include "icones.h"
#include "panneau_exports.h"
#include "panneau_projet.h"
#include "bouton_couleur.h"
#include "ecran_essais.h"
#include "effets_image.h"
#include "panneau_effets.h"
#include "panneau_transitions.h"
#include "proprietes_clip.h"
#include "titres.h"
#include "transitions.h"
#include "langue.h"
#include "ligne_temps.h"
#include "medias.h"
#include "moniteur.h"
#include "cadreur.h"
#include "moteur.h"
#include "recadrage_auto.h"
#include "capture.h"
#include "cache_apercu.h"
#include "fenetres_travail.h"
#include "zoom_souris.h"
#include "multicam.h"
#include "dialogue_multicam.h"
#include "dialogue_son_piste.h"
#include "temps.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include "titre_panneau.h"
#include "dialogue_hdr.h"
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QProcess>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <windows.h>
#include <mmsystem.h>
#include <QStandardPaths>
#include <QLabel>
#include <QLocale>
#include <QMenuBar>
#include <QMenu>
#include <QToolButton>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include "barre_perso.h"
#include <cstdio>
#include "langue.h"
#include <QVBoxLayout>

#include <cmath>

Fenetre::Fenetre(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Pixane Video"));
    setWindowIcon(QIcon(QStringLiteral(":/pixane-video.svg")));
    resize(1400, 860);
    setDockNestingEnabled(true);

    QSettings reglages;
    m_mode = theme::modeDepuisNom(reglages.value("affichage/theme", "auto").toString());

    m_moteur = new Moteur(this);
    m_moniteur = new Moniteur(m_moteur, this);
    connect(m_moniteur, &Moniteur::pleinEcranDemande, this, [this] { basculerPleinEcran(); });
    auto *centre = new QWidget(this);
    auto *pile = new QVBoxLayout(centre);
    pile->setContentsMargins(0, 0, 0, 0);
    pile->setSpacing(0);
    { // barre du montage d'une exportation en cours de modification (au-dessus de l'aperçu)
        m_barreRetouche = new QFrame(centre);
        m_barreRetouche->setObjectName("barre_retouche");
        m_barreRetouche->setStyleSheet(QStringLiteral("QFrame#barre_retouche { border: none; border-left: 4px solid #F59E0B; }"));
        auto *h = new QHBoxLayout(m_barreRetouche);
        h->setContentsMargins(12, 6, 8, 6);
        m_texteRetouche = new QLabel(m_barreRetouche);
        m_texteRetouche->setWordWrap(true);
        auto *maj = new QPushButton(tr("Mettre à jour l'exportation"), m_barreRetouche);
        maj->setObjectName("principal");
        auto *abandon = new QPushButton(tr("Abandonner les changements"), m_barreRetouche);
        h->addWidget(m_texteRetouche, 1);
        h->addWidget(maj);
        h->addWidget(abandon);
        connect(maj, &QPushButton::clicked, this, [this] { finirRetouche(true); });
        connect(abandon, &QPushButton::clicked, this, &Fenetre::abandonnerRetouche);
        m_barreRetouche->hide();
        pile->addWidget(m_barreRetouche);
    }
    auto *ligneApercu = new QWidget(centre);
    pile->addWidget(ligneApercu, 1);
    auto *v = new QHBoxLayout(ligneApercu);
    v->setContentsMargins(4, 4, 4, 4);
    v->addWidget(m_moniteur, 1);
    // indicateur de niveau du son, à droite de l'aperçu
    auto *vu = new VuMetre(centre);
    v->addWidget(vu);
    connect(m_moteur, &Moteur::niveauSon, vu, &VuMetre::niveaux, Qt::QueuedConnection);
    connect(m_moteur, &Moteur::lectureChangee, vu, [vu](bool lecture) {
        if (!lecture)
            vu->silence();
    });
    setCentralWidget(centre);

    creerActions();
    creerProjet();
    creerMenus();
    creerBarre();
    creerPanneaux();
    creerAssistant(); // pilotage par un assistant IA (Préférences > IA, décoché par défaut)

    m_etatProfil = new QLabel(this);
    m_etatProfil->setObjectName("pastille_etat");
    m_etatProfil->setToolTip(tr("Taille de l'image et cadence du montage (choisies d'après le premier clip vidéo)"));
    m_etatProfil->setText(tr("Montage vide"));
    statusBar()->addPermanentWidget(m_etatProfil);
    connect(m_moteur, &Moteur::montageChange, this, [this] { m_etatProfil->setText(m_moteur->descriptionProfil()); });
    connect(m_moteur, &Moteur::montageChange, this, &Fenetre::proposerHdr);

    // copies allégées des grosses vidéos (proxys), faites en arrière-plan pour un aperçu fluide
    m_proxys = new FileProxys(this);
    m_etatProxys = new QLabel(this);
    m_etatProxys->setObjectName("pastille_etat");
    m_etatProxys->setToolTip(tr("Pixane Video fabrique des copies allégées des grosses vidéos (4K…) pour que l'aperçu "
                                "reste fluide. L'exportation utilise toujours les originaux."));
    m_etatProxys->hide();
    statusBar()->insertPermanentWidget(0, m_etatProxys);
    connect(m_medias, &Medias::importe, m_proxys, &FileProxys::demander);
    connect(m_proxys, &FileProxys::prete, m_moteur, &Moteur::ajouterProxy);
    connect(m_proxys, &FileProxys::avance, this, [this] {
        const int n = m_proxys->restantes();
        m_etatProxys->setVisible(n > 0);
        m_etatProxys->setText(tr("Copies allégées : %n à faire (%1 %)", nullptr, n).arg(m_proxys->pourcentEnCours()));
    });
    m_moteur->setProxysActifs(m_aProxys->isChecked());
    // média retiré : sa copie allégée en cours tient le fichier pour rien
    auto oublierCopies = [this] { m_proxys->garderSeulement(m_medias->chemins() + m_moteur->fichiersDuMontage()); };
    connect(m_medias, &Medias::change, m_proxys, oublierCopies);
    connect(m_moteur, &Moteur::fichiersLiberes, m_proxys, oublierCopies);
    connect(m_moteur, &Moteur::fichiersAbsents, this, [this](const QStringList &l) {
        QStringList noms;
        for (const QString &c : l)
            noms << QFileInfo(c).fileName();
        statusBar()->showMessage(tr("Fichier introuvable, clip enlevé : %1").arg(noms.join(QStringLiteral(", "))), 8000);
    });

    // polices installées pendant que Pixane Video tourne : chargées tout de suite (listes « Police »)
    connect(new SurveillancePolices(this), &SurveillancePolices::nouvelles, this, [this](const QStringList &f) {
        statusBar()->showMessage(tr("Nouvelle police disponible : %1").arg(f.join(QStringLiteral(", "))), 8000);
    });

    // détourage des personnes : masques calculés en arrière-plan
    m_detourage = new FileDetourage(this);
    m_cacheApercu = new CacheApercu(m_moteur, this);
    // pastille dans la barre d'état (le calcul tourne souvent : pas de messages qui recouvrent les autres)
    m_etatApercu = new QLabel(this);
    m_etatApercu->setObjectName("pastille_etat");
    m_etatApercu->setToolTip(tr("Pixane Video calcule en tâche de fond les passages lourds du montage, pour une lecture "
                                "fluide : trait orange sous la règle = passage à calculer, trait vert = prêt. Rien ne "
                                "change dans l'exportation. Pour l'arrêter : décocher Montage > Calculer l'aperçu des "
                                "passages chargés."));
    m_etatApercu->hide();
    statusBar()->insertPermanentWidget(0, m_etatApercu);
    connect(m_cacheApercu, &CacheApercu::avance, this, [this](const QString &t) {
        m_etatApercu->setText(t);
        m_etatApercu->setVisible(!t.isEmpty());
        if (!t.isEmpty() && m_cacheApercu->restants() == 0) // « tous prêts » : effacé un peu plus tard
            QTimer::singleShot(6000, m_etatApercu, [this, t] {
                if (m_etatApercu->text() == t)
                    m_etatApercu->hide();
            });
    });
    // les copies allégées d'abord : le calcul part d'elles (bien plus rapide qu'avec les originaux 4K)
    // et jamais pendant une exportation : elle passe avant (chrypox, 06/12/2026 : export de Coolio ralenti)
    auto attente = [this] { m_cacheApercu->setEnAttente(m_proxys->restantes() > 0 || (m_exports->occupe() && !m_exports->attendDemarrage())); };
    connect(m_proxys, &FileProxys::avance, m_cacheApercu, attente);
    connect(m_exports, &FileExport::tacheAjoutee, m_cacheApercu, attente);
    connect(m_exports, &FileExport::tacheChangee, m_cacheApercu, attente);
    connect(m_exports, &FileExport::tacheRetiree, m_cacheApercu, attente);
    attente();
    // calcul automatique (chrypox, 06/12/2026) : coché d'origine, gardé dans les réglages
    if (QSettings().value("apercu_calcule/auto", true).toBool())
        m_cacheApercu->demarrer();
    m_etatDetourage = new QLabel(this);
    m_etatDetourage->setObjectName("pastille_etat");
    m_etatDetourage->setToolTip(tr("Pixane Video calcule la découpe des personnes (effet « Détourer la personne »)."));
    m_etatDetourage->hide();
    statusBar()->insertPermanentWidget(0, m_etatDetourage);
    connect(m_detourage, &FileDetourage::avance, this, [this] {
        const int n = m_detourage->restantes();
        m_etatDetourage->setVisible(n > 0);
        m_etatDetourage->setText(tr("Détourage : %n à faire (%1 %)", nullptr, n).arg(m_detourage->pourcentEnCours()));
    });
    connect(m_detourage, &FileDetourage::pret, this, [this] { m_moteur->actualiser(); });
    connect(m_detourage, &FileDetourage::echec, this, [this](const QString &source, const QString &erreur) {
        m_echecsDetourage << source;
        QMessageBox::warning(this, tr("Détourer la personne"),
                             tr("Le détourage de « %1 » a échoué.").arg(QFileInfo(source).fileName())
                                 + QStringLiteral("\n") + erreur);
    });
    connect(m_moteur, &Moteur::montageChange, this, &Fenetre::verifierDetourages);

    // textes enlevés (IA) : calculés en arrière-plan
    m_textes = new FileTextes(this);
    m_etatTextes = new QLabel(this);
    m_etatTextes->setObjectName("pastille_etat");
    m_etatTextes->setToolTip(tr("Pixane Video enlève un texte ou un objet d'un clip. « Plus tard » : le calcul en cours se finit, les suivants "
                               "attendent « Démarrer », même après une fermeture (projet enregistré). « Arrêter » met fin à tout."));
    m_etatTextes->setTextFormat(Qt::RichText);
    m_etatTextes->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    m_etatTextes->hide();
    connect(m_etatTextes, &QLabel::linkActivated, this, [this](const QString &lien) {
        if (lien == QLatin1String("arreter"))
            arreterTextes();
        else
            m_textes->remettre(lien == QLatin1String("plustard"));
    });
    statusBar()->insertPermanentWidget(0, m_etatTextes);
    connect(m_textes, &FileTextes::avance, this, [this] {
        int n = m_textes->restantes();
        m_etatTextes->setVisible(n > 0);
        if (n > 0) { // les couches suivantes d'un même clip attendent les premières : comptées aussi
            int aFaire = 0;
            for (const auto &t : m_moteur->textesAEnlever())
                aFaire += !m_echecsTextes.contains(t.fichier) && !texteefface::pret(t.fichier, t.t0, t.t1);
            n = std::max(n, aFaire);
        }
        veille::empecher(QStringLiteral("texte"), m_textes->enCalcul());
        const QString etat = !m_textes->enCalcul() ? tr("Effacements : %n en attente", nullptr, n)
                                                   : (m_textes->objetEnCours() ? tr("Objet à enlever : %n à faire (%1 %)", nullptr, n)
                                                                               : tr("Texte à enlever : %n à faire (%1 %)", nullptr, n))
                                                         .arg(m_textes->pourcentEnCours());
        const auto lien = [](const char *cle, const QString &texte) {
            return QStringLiteral(" &nbsp;<a href=\"%1\">%2</a>").arg(QLatin1String(cle), texte.toHtmlEscaped());
        };
        QString liens = m_textes->plusTard() ? lien("demarrer", tr("Démarrer"))
                                               : lien("plustard", tr("Plus tard"));
        m_etatTextes->setText(etat.toHtmlEscaped() + liens + lien("arreter", tr("Arrêter")));
    });
    connect(m_textes, &FileTextes::pret, this, [this](const QString &fichier) {
        m_moteur->actualiser();
        verifierTextes(); // couche suivante, calculée sur l'image où celle-ci est enlevée
        signalerControle(fichier);
    });
    connect(m_textes, &FileTextes::echec, this, [this](const QString &fichier, const QString &erreur) {
        m_echecsTextes << fichier;
        QMessageBox::warning(this, tr("Enlever un texte (IA)"), tr("Le calcul a échoué.") + QLatin1Char('\n') + erreur);
    });
    connect(m_moteur, &Moteur::montageChange, this, &Fenetre::verifierTextes);

    // moteur IA de la Suite (comme dans Pixane Photo) : pastille en bas, clic = installer ce qui manque
    auto *pastille = new PastilleMoteur(this);
    pastille->setObjectName("pastille_etat");
    statusBar()->addWidget(pastille); // à gauche, comme dans Pixane Photo
    connect(pastille, &PastilleMoteur::clic, this, [this] {
        const QString e = moteuria::Moteur::instance().etatCourant();
        if (e == QLatin1String("absent") || e == QLatin1String("incomplet")) {
            DialogueMoteur d(this);
            d.exec();
        }
    });
    connect(&moteuria::Moteur::instance(), &moteuria::Moteur::changement, pastille, &PastilleMoteur::peindre);
    pastille->peindre();
    moteuria::Moteur::instance().surveiller();
    // occupation du PC au milieu de la barre du bas (masquable dans Affichage)
    m_occupation = new Occupation(this);
    statusBar()->addWidget(m_occupation, 1);
    m_occupation->montrer(occupation::affichee());

    restoreGeometry(reglages.value("fenetre/geometrie").toByteArray());
    // disposition enregistrée par une version où MÉDIAS, TRANSITIONS et PROJET étaient en onglets : pas relue, les
    // sortir des onglets ferait planter Qt ; la nouvelle (empilés) la remplace
    if (reglages.value("fenetre/panneaux_empiles").toBool())
        restoreState(reglages.value("fenetre/etat").toByteArray());
    else
        reglages.setValue("fenetre/panneaux_empiles", true);
    for (const char *nom : {"dock_medias", "dock_projet", "dock_transitions", "dock_effets"})
        if (auto *t = titrePanneau(nom))
            t->replier(reglages.value(QStringLiteral("fenetre/replie_") + QLatin1String(nom),
                                      qstrcmp(nom, "dock_medias") != 0).toBool());
    surveillerPanneaux();

    // en mode automatique, suivre le thème et la couleur d'accent de Windows
    m_signatureWindows = theme::signatureWindows();
    auto *veille = new QTimer(this);
    connect(veille, &QTimer::timeout, this, [this] {
        const QString s = theme::signatureWindows();
        if (s != m_signatureWindows) {
            m_signatureWindows = s;
            choisirTheme(m_mode);
        }
    });
    veille->start(2000);
    majIcones();
    majEdition();
}

Fenetre::~Fenetre()
{
    // les files en arrière-plan s'arrêtent en étant détruites et préviennent encore : plus personne ici pour écouter
    if (m_proxys) {
        m_proxys->disconnect(this);
        m_proxys->disconnect(m_cacheApercu); // (la file des exportations, lue en réponse, est déjà détruite : plantage)
    }
    if (m_detourage)
        m_detourage->disconnect(this);
    if (m_textes)
        m_textes->disconnect(this);
}

void Fenetre::majEdition()
{
    // « Annuler : Couper un clip »… et boutons grisés quand il n'y a rien à faire
    m_aAnnuler->setEnabled(m_moteur->peutAnnuler() || !m_fermes.isEmpty());
    if (m_moteur->peutAnnuler())
        m_aAnnuler->setText(tr("Annuler : %1").arg(m_moteur->texteAnnuler()));
    else if (!m_fermes.isEmpty())
        m_aAnnuler->setText(tr("Annuler : rouvrir le projet fermé (%1)").arg(nomProjetFerme()));
    else
        m_aAnnuler->setText(tr("Annuler", "édition"));
    m_aRetablir->setEnabled(m_moteur->peutRetablir());
    m_aRetablir->setText(m_moteur->peutRetablir() ? tr("Rétablir : %1").arg(m_moteur->texteRetablir())
                                                  : tr("Rétablir"));
    const bool choisi = m_ligneTemps->selection() != 0;
    m_aSupprimer->setEnabled(choisi || m_ligneTemps->transitionChoisie() != 0);
    m_aSupprimerRefermer->setEnabled(choisi);
    m_aCopier->setEnabled(choisi);
    m_aColler->setEnabled(m_moteur->peutColler());
    m_aCollerEffets->setEnabled(choisi && m_moteur->peutColler());
    m_aTransition->setEnabled(m_moteur->duree() > 0);
    m_aCouper->setEnabled(m_moteur->duree() > 0);
    m_aFusionner->setEnabled(choisi);
    bool fusionne = false;
    for (int l : m_moteur->lies(m_ligneTemps->selection()))
        fusionne = fusionne || m_moteur->clip(l).fusionne();
    m_aDefusionner->setEnabled(fusionne);
    m_aDelier->setEnabled(choisi && m_moteur->lies(m_ligneTemps->selection()).size() > 1);
}

void Fenetre::importer(const QStringList &chemins)
{
    JB_INFO("importer %lld fichier(s)", qlonglong(chemins.size()));
    if (jb::detail())
        for (const QString &c : chemins) // détail : la sorte et la taille, jamais le nom
            JB_DETAIL("fichier importé : .%s, %.1f Mo", QFileInfo(c).suffix().toLower().toUtf8().constData(), QFileInfo(c).size() / 1048576.0);
    if (const QStringList reste = ouvrirPacks(chemins); !reste.isEmpty())
        m_medias->importer(reste);
}

QStringList Fenetre::ouvrirPacks(const QStringList &fichiers)
{
    QStringList reste, packsRecus;
    for (const QString &f : fichiers)
        (f.endsWith(QLatin1String(".pixpack"), Qt::CaseInsensitive) ? packsRecus : reste) << f;
    if (!packsRecus.isEmpty()) {
        DialoguePacks d(this);
        d.importer = [this](const QStringList &f) { m_medias->importer(f); };
        d.show();
        for (const QString &p : std::as_const(packsRecus))
            d.ajouter(p);
        d.exec();
    }
    return autres_logiciels::trier(this, reste);
}

void Fenetre::importerMontage()
{
    const QString fichier = QFileDialog::getOpenFileName(
        this, tr("Importer un montage"), dossiers::projets(),
        tr("Montages (*.xml *.edl);;Final Cut Pro XML (*.xml);;EDL CMX 3600 (*.edl)"));
    if (fichier.isEmpty())
        return;
    m_moteur->pause();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    // posé après la fin du montage actuel (au début s'il est vide)
    const auto r = importation::importer(fichier, *m_moteur, m_moteur->duree(), m_medias->chemins());
    QApplication::restoreOverrideCursor();
    if (!r.erreur.isEmpty() && r.clips == 0) {
        QMessageBox::warning(this, tr("Importer un montage"), r.erreur);
        return;
    }
    // les fichiers du montage rejoignent MÉDIAS
    QStringList fichiers;
    for (const ClipPose &c : m_moteur->clipsDeplies())
        if (!c.chemin.isEmpty() && !fichiers.contains(c.chemin) && !m_medias->chemins().contains(c.chemin))
            fichiers << c.chemin;
    if (!fichiers.isEmpty())
        m_medias->importer(fichiers);
    QString texte = tr("%n clip(s) importé(s)", nullptr, r.clips);
    if (r.transitions)
        texte += QStringLiteral(", ") + tr("%n fondu(s) enchaîné(s)", nullptr, r.transitions);
    texte += QStringLiteral(".");
    if (r.ignores)
        texte += QStringLiteral("\n\n") + tr("%n élément(s) sans fichier (titres, générateurs…) ou désactivé(s) "
                                              "ne sont pas repris.", nullptr, r.ignores);
    if (!r.manquants.isEmpty())
        texte += QStringLiteral("\n\n") + tr("Fichiers introuvables (copiez-les à côté du montage importé, ou "
                                              "importez-les d'abord dans MÉDIAS) :")
                 + QStringLiteral("\n• ") + r.manquants.mid(0, 12).join(QStringLiteral("\n• "));
    texte += QStringLiteral("\n\n") + tr("Les effets, titres et changements de vitesse de l'autre logiciel ne "
                                          "sont pas repris.");
    QMessageBox::information(this, tr("Importer un montage"), texte);
}

void Fenetre::exporterMontageXml()
{
    const QString titre = tr("Exporter vers un autre logiciel");
    const QString nom = m_projet.isEmpty() ? tr("Montage") : QFileInfo(m_projet).completeBaseName();
    QString fichier = QFileDialog::getSaveFileName(this, titre, QDir(dossiers::exportations()).filePath(nom + QStringLiteral(".xml")),
                                                   tr("Final Cut Pro XML (*.xml)"));
    if (fichier.isEmpty())
        return;
    if (!fichier.endsWith(QLatin1String(".xml"), Qt::CaseInsensitive))
        fichier += QStringLiteral(".xml");
    m_moteur->pause();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    exportmontage::Plan plan = exportmontage::preparer(*m_moteur, fichier);
    QApplication::restoreOverrideCursor();
    if (!plan.elements.isEmpty()) {
        const qint64 libre = QStorageInfo(QFileInfo(fichier).absolutePath()).bytesAvailable();
        QMessageBox q(QMessageBox::Question, titre,
                      tr("%n élément(s) n'existe(nt) que dans Pixane Video (titres, effets, vitesse, sons traités…).", nullptr,
                         int(plan.elements.size())), QMessageBox::NoButton, this);
        q.setInformativeText(tr("Pixane Video peut les calculer en vidéos ProRes et en sons WAV, à côté du fichier XML. L'image et le "
                                "son restent justes, mais ces éléments ne sont plus modifiables dans l'autre logiciel.")
                             + QStringLiteral("\n\n")
                             + tr("Place demandée : %1 au plus ; libre : %2.").arg(QLocale().formattedDataSize(plan.octets, 1), QLocale().formattedDataSize(libre, 1)));
        QPushButton *oui = q.addButton(tr("Calculer"), QMessageBox::AcceptRole);
        QPushButton *non = q.addButton(tr("Sans ces éléments"), QMessageBox::ActionRole);
        q.addButton(QMessageBox::Cancel);
        oui->setEnabled(plan.octets < libre);
        q.setDefaultButton(plan.octets < libre ? oui : non);
        q.exec();
        if (q.clickedButton() == non)
            plan = exportmontage::preparer(*m_moteur, fichier, false);
        else if (q.clickedButton() != oui)
            return;
    }
    QProgressDialog avancement(this);
    avancement.setWindowTitle(titre);
    avancement.setWindowModality(Qt::WindowModal);
    avancement.setMinimumDuration(0);
    avancement.setAutoClose(false);
    avancement.setAutoReset(false);
    const int n = int(plan.elements.size());
    avancement.setRange(0, std::max(1, n * 1000));
    for (int i = 0; i < n; ++i) {
        avancement.setLabelText(tr("Calcul de l'élément %1 sur %2 : %3").arg(i + 1).arg(n).arg(QFileInfo(plan.elements[i].fichier).completeBaseName()));
        QString erreur;
        const bool ok = exportmontage::calculer(plan.elements[i], [&](double part) {
            if (part >= 0)
                avancement.setValue(i * 1000 + int(part * 999));
            QApplication::processEvents();
            return !avancement.wasCanceled();
        }, &erreur);
        if (!ok) {
            avancement.close();
            if (!erreur.isEmpty())
                QMessageBox::warning(this, titre, erreur);
            else
                statusBar()->showMessage(tr("Exportation arrêtée. Les éléments déjà calculés restent dans leur dossier."), 8000);
            return;
        }
    }
    avancement.close();
    QSaveFile f(fichier); // écrit en dernier : il ne cite que des fichiers prêts
    if (!f.open(QIODevice::WriteOnly) || f.write(plan.xml) != plan.xml.size() || !f.commit()) {
        QMessageBox::warning(this, titre, tr("Impossible d'écrire « %1 ».").arg(QDir::toNativeSeparators(fichier)));
        return;
    }
    QString texte = tr("Montage exporté : %1").arg(QDir::toNativeSeparators(fichier)) + QStringLiteral("\n\n")
                    + tr("%n clip(s) modifiable(s)", nullptr, plan.clips);
    if (n)
        texte += QStringLiteral(", ") + tr("%n élément(s) calculé(s)", nullptr, n);
    texte += QStringLiteral(".");
    if (plan.ecartes)
        texte += QStringLiteral("\n") + tr("%n élément(s) laissé(s) de côté.", nullptr, plan.ecartes);
    if (plan.sansEffets)
        texte += QStringLiteral("\n") + tr("%n clip(s) sans leurs effets.", nullptr, plan.sansEffets);
    if (plan.fusions)
        texte += QStringLiteral("\n") + tr("%n mode(s) de fusion à remettre dans l'autre logiciel.", nullptr, plan.fusions);
    if (!plan.peuLus.isEmpty())
        texte += QStringLiteral("\n\n") + tr("Beaucoup de logiciels ne lisent pas ces fichiers ; convertissez-les en MP4 ou MOV :")
                 + QStringLiteral("\n• ") + plan.peuLus.mid(0, 12).join(QStringLiteral("\n• "));
    texte += QStringLiteral("\n\n") + tr("Gardez vos vidéos et vos sons à la même place : le fichier XML les cite, il ne les contient pas.");
    QMessageBox::information(this, titre, texte);
}

void Fenetre::ouvrirAjout51()
{
    if (!m_ajout51) {
        m_ajout51 = new DialogueAjout51(this);
        m_ajout51->modeleVoix = [this] { return modeleVoix51(); };
    }
    m_ajout51->show();
    m_ajout51->raise();
    m_ajout51->activateWindow();
}

bool Fenetre::modeleVoix51()
{
    return telechargerModele(modelesia::demucs(),
                             tr("Séparer la voix demande un modèle d'intelligence artificielle (HT-Demucs de Meta, licence MIT, %1). Il est "
                                "téléchargé une seule fois ; ensuite, le calcul se fait sur cet ordinateur. Télécharger maintenant ?")
                                 .arg(QLocale().formattedDataSize(modelesia::demucs().taille, 0)));
}

bool Fenetre::telechargerModele(const modelesia::Modele &modele, const QString &question)
{
    if (modelesia::installe(modele))
        return true;
    if (!question.isEmpty() // vide : déjà demandé (plusieurs fichiers)
        && QMessageBox::question(this, tr("Intelligence artificielle"), question) != QMessageBox::Yes)
        return false;
    TelechargementModele telechargement(modele);
    QProgressDialog avancement(tr("Téléchargement du modèle…"), tr("Annuler"), 0, 1000, this);
    avancement.setWindowModality(Qt::WindowModal);
    avancement.setMinimumDuration(0);
    QEventLoop boucle;
    bool reussi = false;
    QString erreur;
    connect(&telechargement, &TelechargementModele::progression, &avancement, [&](qint64 recu, qint64 total) {
        avancement.setValue(total > 0 ? int(recu * 1000 / total) : 0);
    });
    connect(&telechargement, &TelechargementModele::fini, &boucle, [&](bool ok, const QString &e) {
        reussi = ok;
        erreur = e;
        boucle.quit();
    });
    connect(&avancement, &QProgressDialog::canceled, &telechargement, &TelechargementModele::annuler);
    telechargement.demarrer();
    if (telechargement.enCours())
        boucle.exec();
    if (!reussi && !erreur.isEmpty())
        QMessageBox::warning(this, tr("Intelligence artificielle"),
                             tr("Le téléchargement a échoué :") + QStringLiteral("\n") + erreur);
    return reussi;
}

// Première vidéo HDR posée dans un montage : le montage passe-t-il en HDR ? Demandé une fois ; le choix se change dans
// Exporter. Fenêtre non bloquante (un assistant IA peut aussi poser des clips).
void Fenetre::proposerHdr()
{
    if (m_questionHdr || !m_moteur->lumiere().isEmpty())
        return;
    QString genre;
    const auto liste = m_moteur->clips();
    for (const ClipPose &c : liste) {
        if (c.estSon || c.estTitre || c.estImage || c.chemin.isEmpty())
            continue;
        const InfosMedia i = m_medias->infos(c.chemin); // déjà lu à l'importation
        genre = i.valide ? i.lumiere : hdr::lire(c.chemin).genre;
        if (!genre.isEmpty())
            break;
    }
    if (genre.isEmpty())
        return;
    m_questionHdr = true;
    const QString nom = hdr::nom(genre);
    auto *q = new QMessageBox(QMessageBox::Question, tr("Vidéo HDR"), tr("Cette vidéo est en %1.").arg(nom), QMessageBox::NoButton, this);
    q->setObjectName("question_hdr");
    q->setAttribute(Qt::WA_DeleteOnClose);
    q->setInformativeText(tr("Passer le montage en %1 garde toute sa lumière à l'exportation, pour un écran ou une télé HDR. "
                             "L'aperçu montre la version en couleurs normales.\n\n"
                             "Rester en normal : le fichier se lit partout ; les lumières et les couleurs sont ramenées en normal.\n\n"
                             "Ce choix se change dans la fenêtre Exporter.").arg(nom));
    QPushButton *oui = q->addButton(tr("Passer en %1").arg(nom), QMessageBox::AcceptRole);
    q->addButton(tr("Rester en normal"), QMessageBox::RejectRole);
    q->setDefaultButton(oui);
    connect(q, &QMessageBox::finished, this, [this, q, oui, genre] {
        m_questionHdr = false;
        m_moteur->reglerLumiere(q->clickedButton() == oui ? genre : QStringLiteral("sdr"));
    });
    q->open();
}

void Fenetre::convertirHdr(const QVector<int> &ids)
{
    QVector<int> choisis, tous;
    const auto liste = m_moteur->clips();
    for (const ClipPose &c : liste) {
        if (c.estSon || c.estTitre || c.fusionne() || c.chemin.isEmpty() || (!c.estImage && !hdr::lire(c.chemin).genre.isEmpty()))
            continue;
        tous << c.id;
        bool choisi = ids.contains(c.id);
        for (int l : m_moteur->lies(c.id))
            choisi = choisi || ids.contains(l); // son choisi : son image
        if (choisi)
            choisis << c.id;
    }
    if (choisis.isEmpty()) {
        statusBar()->showMessage(tr("Choisissez une vidéo ou une photo normale (un clip déjà en HDR n'a pas besoin de conversion)."), 8000);
        return;
    }
    DialogueHdr d(m_moteur->clip(choisis.first()).effets.lumieresHdr, int(choisis.size()), int(tous.size()), this);
    if (d.exec() != QDialog::Accepted)
        return;
    int n = 0;
    m_moteur->commencerLot();
    for (int id : d.tous() ? tous : choisis) {
        Effets e = m_moteur->clip(id).effets;
        e.lumieresHdr = d.nits();
        n += m_moteur->reglerEffets(id, e) ? 1 : 0;
    }
    m_moteur->finirLot(n ? (d.nits() ? tr("Convertir en HDR") : tr("Remettre en normal")) : QString());
    if (d.nits() && m_moteur->lumiere() == QLatin1String("sdr"))
        m_moteur->reglerLumiere(QString()); // le HDR est de nouveau proposé à l'exportation
    statusBar()->showMessage(d.nits() ? tr("%1 clip(s) converti(s) : choisissez HDR10 dans Exporter.").arg(n)
                                      : tr("%1 clip(s) remis en normal.").arg(n), 8000);
}

void Fenetre::verifierDetourages()
{
    if (m_verifDetourage)
        return;
    QStringList manquants;
    for (const QString &f : m_moteur->fichiersDetoures())
        if (!detourage::pret(f) && !m_detourage->attendu(f) && !m_echecsDetourage.contains(f))
            manquants << f;
    if (manquants.isEmpty())
        return;
    m_verifDetourage = true;
    if (!modelesia::installe(modelesia::modnet())) {
        if (m_refusModeleDetourage
            || !telechargerModele(modelesia::modnet(),
                                  tr("Le détourage a besoin du modèle MODNet (%1, licence Apache 2.0), téléchargé une "
                                     "seule fois depuis Hugging Face. Ensuite, le calcul se fait sur cet ordinateur. "
                                     "Télécharger maintenant ?")
                                      .arg(QLocale().formattedDataSize(modelesia::modnet().taille, 0)))) {
            m_refusModeleDetourage = true;
            m_verifDetourage = false;
            return;
        }
    }
    for (const QString &f : std::as_const(manquants))
        m_detourage->demander(f);
    m_verifDetourage = false;
}

void Fenetre::verifierTextes()
{
    if (!modelesia::installe(modelesia::reperageTexte()) || !modelesia::installe(modelesia::lama()))
        return; // demandés au moment de choisir les zones
    const auto travaux = m_moteur->textesAEnlever();
    for (const auto &t : travaux) {
        if (texteefface::pret(t.fichier, t.t0, t.t1)) {
            m_textes->controlerAncien(t);
            continue;
        }
        if (m_textes->attendu(t.fichier) || m_echecsTextes.contains(t.fichier))
            continue;
        if (t.suivi >= 0 && !modelesia::installes(modelesia::suivi()))
            continue; // projet d'un autre ordinateur : boutons des Préférences
        // une couche attend que les précédentes soient faites (elle est calculée sur l'image déjà nettoyée)
        bool precedentes = true;
        for (const QString &a : t.avant)
            for (const auto &x : travaux) // chacune a sa propre partie du fichier
                if (x.fichier == a)
                    precedentes = precedentes && texteefface::pret(a, x.t0, x.t1);
        if (precedentes)
            m_textes->demander(t);
    }
}

QStringList Fenetre::resumeControle(const QString &fichier, double *premier, bool anglais) const
{
    const texteefface::Controle k = texteefface::lireControle(fichier);
    QStringList r;
    if (!k.lu || !k.aRevoir())
        return r;
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    // clip qui utilise ce résultat : secondes du fichier -> temps de la ligne de temps
    ClipPose clip;
    bool trouve = false;
    for (const ClipPose &c : m_moteur->clips()) {
        for (int i = 0; i < c.effets.textes.size() && !trouve; ++i)
            if (texteefface::chemin(c.chemin, c.effets.textes, i) == fichier) {
                clip = c;
                trouve = true;
            }
        if (trouve)
            break;
    }
    auto montage = [&](double s) -> double {
        if (!trouve)
            return -1;
        int meilleur = -1;
        double ecart = 1e9;
        for (int i = clip.entree; i <= clip.sortie; ++i) {
            const double e = std::abs(clip.imageFichier(i) / ips - s);
            if (e < ecart) {
                ecart = e;
                meilleur = i;
            }
        }
        return meilleur >= 0 && ecart <= 1.5 / ips ? (clip.debut + meilleur - clip.entree) / ips : -1;
    };
    auto temps = [&](double s) {
        const double t = montage(s);
        if (t < 0)
            return anglais ? QStringLiteral("%1 s in the file").arg(s, 0, 'f', 2)
                           : tr("%1 s dans le fichier").arg(QLocale().toString(s, 'f', 2));
        if (anglais)
            return QStringLiteral("%1 s").arg(t, 0, 'f', 2);
        const int m = int(t / 60);
        return QStringLiteral("%1:%2").arg(m).arg(QLocale().toString(t - 60 * m, 'f', 2).rightJustified(5, QLatin1Char('0')));
    };
    bool premierFixe = false;
    auto noter = [&](double s) {
        if (premier && !premierFixe && montage(s) >= 0) {
            *premier = montage(s);
            premierFixe = true;
        }
    };
    for (const auto &p : k.oubli) {
        noter(p.debut);
        r << (anglais ? QStringLiteral("text still visible just outside the part, %1 to %2 (about %3 % of it): extend the "
                                       "start or end of the part (ai_remove_text start/end) and run it again")
                            .arg(temps(p.debut), temps(p.fin))
                            .arg(int(std::lround(100 * std::min(1.0, p.part))))
                      : tr("Le texte est encore visible juste à côté de la partie traitée, de %1 à %2 (environ %3 %) : "
                           "allongez le début ou la fin de la partie.")
                            .arg(temps(p.debut), temps(p.fin))
                            .arg(int(std::lround(100 * std::min(1.0, p.part)))));
    }
    for (const auto &p : k.revoir) {
        noter(p.debut);
        r << (anglais ? QStringLiteral("trace of the text left from %1 to %2 (about %3 % of it)")
                            .arg(temps(p.debut), temps(p.fin))
                            .arg(int(std::lround(100 * std::min(1.0, p.part))))
                      : tr("Une trace du texte reste visible de %1 à %2 (environ %3 %).")
                            .arg(temps(p.debut), temps(p.fin))
                            .arg(int(std::lround(100 * std::min(1.0, p.part)))));
    }
    if (k.immobile > 0)
        r << (anglais ? QStringLiteral("the outline of the letters stays in place during the whole part (ghost)")
                      : tr("Le contour des lettres reste visible, immobile, pendant toute la partie."));
    return r;
}

void Fenetre::signalerControle(const QString &fichier)
{
    double premier = -1;
    const QStringList l = resumeControle(fichier, &premier);
    if (l.isEmpty())
        return;
    JB_INFO("enlever un texte : contrôle, à revoir : %s", qUtf8Printable(l.join(QLatin1Char(' '))));
    // fenêtre non bloquante : l'assistant IA peut continuer (il reçoit la même chose par ai_removal_status)
    auto *b = new QMessageBox(QMessageBox::Information, tr("Enlever un texte (IA)"),
                              tr("Effacement fini. Le contrôle automatique conseille de vérifier :") + QStringLiteral("\n\n• ")
                                  + l.join(QStringLiteral("\n• ")),
                              QMessageBox::NoButton, this);
    b->setAttribute(Qt::WA_DeleteOnClose);
    b->setWindowModality(Qt::NonModal);
    QPushButton *voir = premier >= 0 ? b->addButton(tr("Voir l'endroit"), QMessageBox::AcceptRole) : nullptr;
    b->addButton(QMessageBox::Close);
    connect(b, &QMessageBox::buttonClicked, this, [this, voir, premier](QAbstractButton *x) {
        if (voir && x == voir)
            m_moteur->allerA(int(std::lround(premier * (m_moteur->ips() > 0 ? m_moteur->ips() : 25))));
    });
    b->show();
}

void Fenetre::arreterTextes()
{
    if (m_textes->restantes() == 0)
        return;
    if (QMessageBox::question(this, tr("Enlever un texte (IA)"),
                              tr("Arrêter le calcul en cours (et ceux qui attendent) ?\n\nLes clips gardent leur texte ou "
                                 "leur élément. Pour recommencer, par exemple sur une partie plus courte, rouvrez « Enlever "
                                 "un texte » ou « Enlever un élément » sur le clip (menu IA)."))
        != QMessageBox::Yes)
        return;
    // pas relancés tout seuls : seulement quand on rouvre la fenêtre de l'effacement (m_echecsTextes vidé)
    for (const auto &t : m_moteur->textesAEnlever())
        if (!texteefface::pret(t.fichier, t.t0, t.t1))
            m_echecsTextes << t.fichier;
    m_textes->toutArreter();
    JB_INFO("enlever un texte : calcul arrêté par l'utilisateur");
    statusBar()->showMessage(tr("Calcul arrêté."), 6000);
}

void Fenetre::avantApres(const ClipPose &c)
{
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const double a = c.imageFichier(c.entree) / ips, b = c.imageFichier(c.sortie) / ips;
    QStringList faites;
    QVector<texteefface::Couche> montrees;
    for (int k = 0; k < c.effets.textes.size(); ++k) {
        double x = std::min(a, b), y = std::max(a, b);
        if (!c.effets.textes[k].limiter(x, y))
            continue;
        const QString f = texteefface::chemin(c.chemin, c.effets.textes, k);
        if (!texteefface::pret(f, x, y))
            break; // les suivantes sont calculées sur celle-ci
        faites << f;
        montrees << c.effets.textes[k];
    }
    if (faites.isEmpty()) {
        QMessageBox::information(this, tr("Avant / après"), tr("Rien n'est encore enlevé sur ce clip : le calcul n'est pas fini."));
        return;
    }
    m_moteur->pause();
    const int pos = m_moteur->position();
    const double seconde = pos >= c.debut && pos < c.fin() ? c.imageFichier(c.entree + pos - c.debut) / ips : std::min(a, b);
    DialogueAvantApres(c.chemin, a, b, seconde, ips, montrees, faites, this).exec();
}

void Fenetre::enleverTexte(int id, int action)
{
    const ClipPose c = m_moteur->clip(id);
    if (!id || c.estSon || c.estTitre || c.estImage || c.chemin.isEmpty())
        return;
    Effets e = c.effets;
    const bool element = action == 3;
    if (action == 4) {
        avantApres(c);
        return;
    }
    if (action != 1 && !element) { // 0 : tous les textes remis ; 2 : le dernier
        if (action == 2 && !e.textes.isEmpty()) { // toutes les parties de la dernière série
            while (e.textes.size() > 1 && e.textes.last().suite)
                e.textes.removeLast();
            e.textes.removeLast();
        }
        else
            e.textes.clear();
        m_moteur->reglerEffets(id, e);
        return;
    }
    const qint64 taille = modelesia::reperageTexte().taille + modelesia::lama().taille;
    for (const auto &m : {modelesia::reperageTexte(), modelesia::lama()})
        if (!telechargerModele(m, tr("Enlever un texte ou un élément demande deux modèles d'intelligence artificielle (%1 en tout, "
                                     "licence Apache 2.0) : PP-OCRv4 pour trouver le texte et LaMa pour refaire ce qui "
                                     "est caché. Ils sont téléchargés une seule fois ; ensuite, le calcul se fait sur "
                                     "cet ordinateur. Télécharger maintenant ?")
                                      .arg(QLocale().formattedDataSize(taille, 0))))
            return;
    m_moteur->pause();
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const double a = c.imageFichier(c.entree) / ips, b = c.imageFichier(c.sortie) / ips;
    // image montrée d'abord : celle sous la tête de lecture si elle est dans le clip, sinon le début du clip
    const int pos = m_moteur->position();
    const double seconde = pos >= c.debut && pos < c.fin() ? c.imageFichier(c.entree + pos - c.debut) / ips
                                                          : std::min(a, b) + std::min(1.0, std::abs(b - a) / 2);
    // une partie après l'autre (« Partie suivante ») : la fenêtre revient, les cadres gardés, à la suite
    double depart = -1;
    texteefface::Couche garde;
    while (true) {
        // déjà enlevés : montrés en gris, et recollés sur l'image (s'ils sont calculés) ; le nouveau s'y ajoute
        QStringList faites;
        bool toutesFaites = true;
        for (int k = 0; k < e.textes.size(); ++k) {
            double x = std::min(a, b), y = std::max(a, b);
            if (!e.textes[k].limiter(x, y))
                continue;
            const QString f = texteefface::chemin(c.chemin, e.textes, k);
            toutesFaites = toutesFaites && texteefface::pret(f, x, y);
            if (toutesFaites)
                faites << f;
        }
        if (depart < 0) // par défaut, le dernier choix fait sur ce clip
            garde.mode = element ? 2 : e.textes.isEmpty() ? 0 : e.textes.last().mode;
        DialogueTexte d(c.chemin, a, b, depart >= 0 ? depart : seconde, ips, e.textes, faites, element, garde, depart, this);
        d.demanderSuivi = [this](QWidget *parent) {
            const auto modeles = modelesia::suivi();
            if (modelesia::installes(modeles))
                return true;
            if (QMessageBox::question(parent, tr("Intelligence artificielle"),
                                      tr("Suivre un élément demande le modèle SAM 2.1 (Meta, %1, licence Apache 2.0), "
                                         "téléchargé une seule fois depuis Hugging Face. Ensuite, le calcul se fait sur "
                                         "cet ordinateur. Télécharger maintenant ?")
                                          .arg(QLocale().formattedDataSize(modelesia::taille(modeles), 0)))
                != QMessageBox::Yes)
                return false;
            for (const auto &m : modeles)
                if (!telechargerModele(m, QString()))
                    return false;
            return true;
        };
        if (d.exec() != QDialog::Accepted)
            break; // les parties déjà choisies sont gardées
        const auto plusieurs = d.plusieurs(); // textes cochés dans la liste de tout le clip
        if (!plusieurs.isEmpty()) {
            double total = 0;
            for (const auto &p : plusieurs) {
                double x = std::min(a, b), y = std::max(a, b);
                total += p.limiter(x, y) ? y - x : 0;
            }
            QMessageBox q(QMessageBox::Question, tr("Enlever un texte (IA)"),
                          tr("Enlever %n texte(s) ?", nullptr, int(plusieurs.size())), QMessageBox::NoButton, this);
            q.setInformativeText(tr("%1 s de vidéo à refaire en tout, souvent plus d'une minute de calcul par seconde. « Plus tard » "
                                    "garde ces effacements en attente : cliquez « Démarrer » en bas de la fenêtre, le soir par exemple "
                                    "(enregistrez le projet).")
                                     .arg(QLocale().toString(total, 'f', 0)));
            auto *maintenant = q.addButton(tr("Maintenant"), QMessageBox::AcceptRole);
            auto *tard = q.addButton(tr("Plus tard"), QMessageBox::AcceptRole);
            q.addButton(tr("Revenir"), QMessageBox::RejectRole);
            q.exec();
            if (q.clickedButton() != maintenant && q.clickedButton() != tard)
                continue;
            m_textes->remettre(q.clickedButton() == tard);
            e.textes += plusieurs;
            break;
        }
        if (m_textes->plusTard() && m_textes->restantes() == 0)
            m_textes->remettre(false); // plus rien n'attendait : un nouvel effacement part tout de suite
        garde = d.choix();
        // partie longue : prévenir avant un calcul de plusieurs dizaines de minutes
        {
            double x = std::min(a, b), y = std::max(a, b);
            if (garde.limiter(x, y) && y - x > 10) {
                const auto heure = [](double s) {
                    const int t = int(std::lround(s));
                    return QStringLiteral("%1:%2").arg(t / 60).arg(t % 60, 2, 10, QLatin1Char('0'));
                };
                QMessageBox q(QMessageBox::Question, tr("Enlever un texte (IA)"),
                              tr("La partie à traiter dure %1 (de %2 à %3 du clip).").arg(heure(y - x), heure(x), heure(y)),
                              QMessageBox::NoButton, this);
                q.setInformativeText(tr("Le calcul peut être très long : souvent plus d'une minute par seconde de vidéo. Pour "
                                        "une seule image ou un court passage, revenez et réglez « Début ici » et « Fin ici ». "
                                        "Un calcul lancé peut être arrêté en bas à droite."));
                auto *lancer = q.addButton(tr("Lancer quand même"), QMessageBox::AcceptRole);
                q.addButton(tr("Revenir"), QMessageBox::RejectRole);
                q.exec();
                if (q.clickedButton() != lancer)
                    continue; // la fenêtre revient avec ce qui a été choisi
            }
        }
        garde.suite = depart >= 0;
        e.textes << garde;
        if (!d.suite())
            break;
        depart = garde.fin + 1 / ips;
    }
    if (e == c.effets)
        return;
    m_echecsTextes.clear(); // on réessaie
    m_moteur->reglerEffets(id, e);
    statusBar()->showMessage(element ? tr("L'élément est enlevé en arrière-plan (avancement en bas à droite) ; le clip "
                                              "le garde en attendant.")
                                         : tr("Le texte est enlevé en arrière-plan (avancement en bas à droite) ; le clip "
                                              "garde son texte en attendant."),
                                 8000);
    verifierTextes();
}

void Fenetre::toucheLecture(int touche)
{
    const double v = m_moteur->vitesseLecture();
    switch (touche) {
    case Qt::Key_J:
        m_moteur->lireVitesse(v >= 0 ? -1 : std::max(-8.0, v * 2));
        break;
    case Qt::Key_K:
        m_moteur->pause();
        break;
    case Qt::Key_L:
        m_moteur->lireVitesse(v <= 0 ? 1 : std::min(8.0, v * 2));
        break;
    case Qt::Key_Space:
        m_moteur->lireOuPause();
        break;
    case Qt::Key_Left:
        avancerFleche(-1);
        break;
    case Qt::Key_Right:
        avancerFleche(1);
        break;
    case Qt::Key_Home:
    case Qt::Key_Up:
        m_moteur->allerA(0);
        break;
    case Qt::Key_End:
    case Qt::Key_Down:
        m_moteur->allerA(m_moteur->duree() - 1);
        break;
    default:
        break;
    }
}

// durée des nouvelles transitions (réglée dans PROPRIÉTÉS d'une transition : « Pour les nouvelles transitions aussi »)
int Fenetre::dureeNouvelleTransition() const
{
    const double s = QSettings().value("transitions/duree", 1.0).toDouble();
    return std::max(2, int(std::lround(std::clamp(s, 0.1, 30.0) * m_moteur->ips())));
}

// double-clic sur une transition : sa durée tapée (secondes, images ou temps)
void Fenetre::taperDureeTransition(int id)
{
    const TransitionPose *t = m_moteur->transition(id);
    if (!t)
        return;
    m_moteur->pause();
    const QString genre = t->genre;
    const double ips = m_moteur->ips();
    QString texte = QLocale().toString(t->duree / ips, 'f', 2);
    for (;;) {
        bool ok = false;
        texte = QInputDialog::getText(this, tr("Durée de la transition"),
                                      tr("Durée : en secondes (« 1,5 »), en images (« 12 i ») ou en temps (« 1:12 » = "
                                         "1 seconde et 12 images) :"),
                                      QLineEdit::Normal, texte, &ok);
        if (!ok)
            return;
        const int images = temps::duree(texte, ips);
        if (images >= 2) {
            if (!m_moteur->modifierTransition(id, genre, images))
                statusBar()->showMessage(tr("Durée trop longue pour ces deux clips : la transition garde sa durée."), 6000);
            m_ligneTemps->choisirTransition(id);
            return;
        }
        QMessageBox::information(this, tr("Durée de la transition"), tr("Durée illisible ou trop courte (2 images au moins)."));
    }
}

// ← / → : une image ; touche gardée enfoncée : de plus en plus vite (2 images, 1/5 de seconde, 1/2 seconde, 1 seconde
// par pas) pour parcourir vite une longue vidéo
void Fenetre::avancerFleche(int sens)
{
    const bool suite = m_flecheSens == sens && m_flecheChrono.isValid() && m_flecheChrono.elapsed() < 250;
    m_flecheRepete = suite ? m_flecheRepete + 1 : 0;
    m_flecheSens = sens;
    m_flecheChrono.restart();
    const int ips = std::max(1, int(std::lround(m_moteur->ips())));
    int pas = 1;
    if (m_flecheRepete >= 60)
        pas = ips;
    else if (m_flecheRepete >= 30)
        pas = std::max(1, ips / 2);
    else if (m_flecheRepete >= 12)
        pas = std::max(1, ips / 5);
    else if (m_flecheRepete >= 4)
        pas = 2;
    m_moteur->avancer(sens * pas);
}

void Fenetre::basculerPleinEcran()
{
    if (!m_pleinEcran)
        m_pleinEcran = new QPointer<PleinEcran>;
    if (*m_pleinEcran) {
        (*m_pleinEcran)->close();
        return;
    }
    QSettings reglages;
    const bool fenetre = reglages.value("apercu/agrandi", "plein").toString() == QLatin1String("fenetre");
    auto *ecran = new PleinEcran(m_moteur, fenetre);
    *m_pleinEcran = ecran;
    // l'écran choisi dans les Préférences ; sinon un autre écran que celui de la fenêtre, s'il y en a un
    QScreen *cible = nullptr;
    const QString nom = reglages.value("apercu/ecran").toString();
    for (QScreen *s : QGuiApplication::screens())
        if (!nom.isEmpty() && s->name() == nom)
            cible = s;
    if (QScreen *s = ecranEssais()) // essais : jamais sur l'écran principal
        cible = s;
    if (!cible) {
        cible = screen();
        for (QScreen *s : QGuiApplication::screens())
            if (s != screen()) {
                cible = s;
                break;
            }
    }
    connect(ecran, &PleinEcran::fermer, ecran, &QWidget::close);
    connect(ecran, &PleinEcran::touche, this, &Fenetre::toucheLecture);
    if (fenetre) {
        // fenêtre à part : sa place et sa taille de la dernière fois, sinon les 2/3 de l'écran choisi
        if (!ecran->restoreGeometry(reglages.value("apercu/geometrie").toByteArray())) {
            const QRect g = cible->availableGeometry();
            ecran->resize(g.width() * 2 / 3, g.height() * 2 / 3);
            ecran->move(g.center() - ecran->rect().center());
        }
        ecran->show();
    } else {
        ecran->setScreen(cible);
        ecran->setGeometry(cible->geometry());
        ecran->showFullScreen();
    }
    ecran->activateWindow();
    m_moteur->allerA(m_moteur->position()); // image tout de suite
}

void Fenetre::ajouterVisualiseur(int id)
{
    m_moteur->pause();
    Titre t = titres::parDefaut(QStringLiteral("visualiseur"));
    int debut = 0, fin = 0;
    // le clip choisi (son, ou vidéo avec son lié) : sa durée et sa piste audio ; sinon tout le son du montage
    int son = 0;
    for (int l : m_moteur->lies(id))
        if (m_moteur->clip(l).estSon)
            son = l;
    if (son) {
        const ClipPose c = m_moteur->clip(son);
        debut = c.debut;
        fin = c.fin();
        t.pisteSon = c.piste;
    } else if (!m_moteur->etendueSon(debut, fin)) {
        QMessageBox::information(this, tr("Visualiseur audio"),
                                 tr("Il n'y a pas encore de son dans le montage : posez d'abord une musique (ou une "
                                    "vidéo avec du son) sur la ligne de temps."));
        return;
    }
    const int v = m_moteur->ajouterVisualiseur(t, debut, fin);
    if (!v)
        return;
    m_ligneTemps->choisir(v);
    statusBar()->showMessage(tr("Visualiseur audio ajouté : réglez son style et ses couleurs dans le panneau "
                                "PROPRIÉTÉS."),
                             8000);
}

void Fenetre::baisserSousLaVoix()
{
    m_moteur->pause();
    QVector<PisteInfo> audio;
    for (const PisteInfo &p : m_moteur->pistes())
        if (!p.video)
            audio << p;
    if (audio.size() < 2) {
        QMessageBox::information(this, tr("Baisser la musique sous la voix"),
                                 tr("Il faut deux pistes audio : une pour la voix (par exemple le son de la vidéo), une "
                                    "pour la musique."));
        return;
    }
    QSettings reglages;
    QDialog d(this);
    d.setWindowTitle(tr("Baisser la musique sous la voix"));
    auto *f = new QFormLayout(&d);
    auto *voix = new QComboBox(&d);
    auto *musique = new QComboBox(&d);
    for (const PisteInfo &p : std::as_const(audio)) {
        voix->addItem(tr("Piste %1").arg(p.nom), p.id);
        musique->addItem(tr("Piste %1").arg(p.nom), p.id);
    }
    voix->setCurrentIndex(0);
    musique->setCurrentIndex(int(audio.size()) - 1);
    auto *baisse = new QSpinBox(&d);
    baisse->setRange(3, 40);
    baisse->setSuffix(tr(" dB"));
    baisse->setValue(reglages.value("ducking/baisse", 12).toInt());
    baisse->setToolTip(tr("12 dB : la musique reste audible sous la voix ; 20 dB et plus : presque coupée"));
    auto *remontee = new QDoubleSpinBox(&d);
    remontee->setRange(0.1, 3);
    remontee->setSingleStep(0.1);
    remontee->setDecimals(1);
    remontee->setSuffix(tr(" s"));
    remontee->setValue(reglages.value("ducking/remontee", 0.8).toDouble());
    remontee->setToolTip(tr("Temps pour que la musique revienne après la voix"));
    f->addRow(tr("La voix est sur"), voix);
    f->addRow(tr("La musique est sur"), musique);
    f->addRow(tr("Baisser la musique de"), baisse);
    f->addRow(tr("Remontée"), remontee);
    auto *note = new QLabel(tr("Des points de volume sont posés sur la musique : on peut ensuite les retoucher sur la "
                               "ligne de temps, ou tout annuler."),
                            &d);
    note->setWordWrap(true);
    note->setObjectName("discret");
    f->addRow(note);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    f->addRow(boutons);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    if (voix->currentData() == musique->currentData()) {
        QMessageBox::information(this, d.windowTitle(), tr("Choisissez deux pistes différentes."));
        return;
    }
    reglages.setValue("ducking/baisse", baisse->value());
    reglages.setValue("ducking/remontee", remontee->value());
    QVector<ClipPose> clipsVoix, clipsMusique;
    for (const ClipPose &c : m_moteur->clipsDeplies()) {
        if (c.estSon && c.piste == voix->currentData().toInt())
            clipsVoix << c;
        if (c.estSon && c.piste == musique->currentData().toInt())
            clipsMusique << c;
    }
    if (clipsVoix.isEmpty() || clipsMusique.isEmpty()) {
        QMessageBox::information(this, d.windowTitle(), tr("Une des deux pistes est vide."));
        return;
    }

    // moments de parole, cherchés en arrière-plan
    const double ips = m_moteur->ips();
    QVector<QPoint> zones;
    std::atomic_bool arret = false, fini = false;
    std::atomic<int> avancement = 0;
    std::thread fil([&] {
        zones = ducking::zonesVoix(clipsVoix, ips, arret, [&](double a) { avancement = int(a * 1000); });
        fini = true;
    });
    QProgressDialog attente(tr("Recherche des moments où l'on entend la voix…"), tr("Annuler"), 0, 1000, this);
    attente.setWindowTitle(d.windowTitle());
    attente.setWindowModality(Qt::WindowModal);
    attente.setMinimumDuration(300);
    while (!fini) {
        attente.setValue(avancement);
        if (attente.wasCanceled())
            arret = true;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    fil.join();
    attente.close();
    if (arret)
        return;
    if (zones.isEmpty()) {
        QMessageBox::information(this, d.windowTitle(), tr("Aucune voix n'a été entendue sur cette piste."));
        return;
    }
    QMap<int, QMap<int, double>> points;
    const int descente = std::max(1, int(std::lround(0.25 * ips)));
    const int rem = std::max(1, int(std::lround(remontee->value() * ips)));
    for (const ClipPose &c : std::as_const(clipsMusique))
        points.insert(c.id, ducking::pointsBaisses(c, zones, baisse->value(), descente, rem));
    if (m_moteur->reglerPointsVolumes(points, tr("Baisser la musique sous la voix")))
        statusBar()->showMessage(tr("Musique baissée pendant %n passage(s) de voix.", nullptr, int(zones.size())), 8000);
    else
        statusBar()->showMessage(tr("La voix ne passe jamais pendant la musique : rien à baisser."), 8000);
}

void Fenetre::egaliserVolume(int id)
{
    m_moteur->pause();
    // les clips : le son du clip choisi (et de ses liés), sinon tous les sons des pistes audio non coupées
    QVector<ClipPose> clips;
    for (int l : m_moteur->lies(id))
        if (const ClipPose c = m_moteur->clip(l); c.estSon)
            clips << c;
    const bool tous = clips.isEmpty();
    if (tous) {
        QSet<int> muettes;
        for (const PisteInfo &p : m_moteur->pistes())
            if (!p.video && p.muette)
                muettes.insert(p.id);
        for (const ClipPose &c : m_moteur->clips())
            if (c.estSon && !muettes.contains(c.piste) && !c.fusionne()) // (le son d'un élément fusionné a déjà ses réglages)
                clips << c;
    }
    if (clips.isEmpty()) {
        QMessageBox::information(this, tr("Égaliser le volume"), tr("Il n'y a pas de son dans le montage."));
        return;
    }
    QStringList noms;
    const auto cibles = sonie::cibles();
    for (const auto &c : cibles)
        noms << c.nom;
    QSettings reglages;
    const int avant = std::clamp(reglages.value("volume/cible", 0).toInt(), 0, int(cibles.size()) - 1);
    bool ok = false;
    const QString question = tous ? tr("Volume voulu pour les %n clips de son du montage :", nullptr, int(clips.size()))
                                  : tr("Volume voulu pour ce clip :");
    const QString pris = QInputDialog::getItem(this, tr("Égaliser le volume"), question, noms, avant, false, &ok);
    if (!ok)
        return;
    const int choix = std::max(0, int(noms.indexOf(pris)));
    reglages.setValue("volume/cible", choix);
    const double cible = cibles[choix].lufs;

    // mesure en arrière-plan (fenêtre d'avancement, Annuler possible)
    struct Travail {
        QString chemin;
        int debut, fin;
    };
    QVector<Travail> travaux;
    for (const ClipPose &c : std::as_const(clips)) {
        const QString separe = c.separation.isEmpty() ? QString() : Separations::fichier(c.refSon(), c.separation);
        int a = int(std::lround(c.imageFichier(c.entree))), b = int(std::lround(c.imageFichier(c.sortie)));
        if (a > b)
            std::swap(a, b);
        travaux << Travail{separe.isEmpty() ? c.refSon() : separe, a, b};
    }
    QVector<sonie::Mesure> mesures(travaux.size());
    std::atomic_bool arret = false, fini = false;
    std::atomic<int> avancement = 0;
    const int ipsNum = int(std::lround(m_moteur->ips() * 1000));
    std::thread fil([&] {
        for (int i = 0; i < travaux.size() && !arret; ++i)
            mesures[i] = sonie::mesurer(travaux[i].chemin, travaux[i].debut, travaux[i].fin, ipsNum, 1000, arret,
                                         [&, i](double a) { avancement = int((i + a) * 1000 / travaux.size()); });
        fini = true;
    });
    QProgressDialog attente(tr("Mesure du volume de chaque clip…"), tr("Annuler"), 0, 1000, this);
    attente.setWindowTitle(tr("Égaliser le volume"));
    attente.setWindowModality(Qt::WindowModal);
    attente.setMinimumDuration(300);
    while (!fini) {
        attente.setValue(avancement);
        if (attente.wasCanceled())
            arret = true;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    fil.join();
    attente.close();
    if (arret)
        return;

    QMap<int, double> volumes;
    int limites = 0, muets = 0;
    for (int i = 0; i < clips.size(); ++i) {
        if (!mesures[i].ok) {
            ++muets;
            continue;
        }
        bool limite = false;
        double g = sonie::gainPour(mesures[i], cible, &limite);
        if (g > Moteur::VOLUME_MAX) {
            g = Moteur::VOLUME_MAX;
            limite = true;
        }
        limites += limite;
        volumes.insert(clips[i].id, g);
    }
    m_moteur->reglerVolumes(volumes);
    QString texte = tr("%n clip(s) réglé(s) à %1 LUFS.", nullptr, int(volumes.size())).arg(cible);
    if (limites)
        texte += QLatin1Char('\n')
                 + tr("%n clip(s) trop faible(s) : monté(s) au plus fort possible sans saturer.", nullptr, limites);
    if (muets)
        texte += QLatin1Char('\n') + tr("%n clip(s) presque silencieux, laissé(s) tel(s) quel(s).", nullptr, muets);
    statusBar()->showMessage(texte.section(QLatin1Char('\n'), 0, 0), 8000);
    if (limites || muets)
        QMessageBox::information(this, tr("Égaliser le volume"), texte);
}

void Fenetre::separerVoix(int id, const QString &mode)
{
    if (!mode.isEmpty() && !modelesia::installe(modelesia::demucs())
        && !telechargerModele(modelesia::demucs(),
                              tr("Séparer la voix et la musique demande le modèle HT-Demucs (%1, licence MIT), "
                                 "téléchargé une seule fois depuis Hugging Face. Ensuite, le calcul se fait sur cet "
                                 "ordinateur. Télécharger maintenant ?")
                                  .arg(QLocale().formattedDataSize(modelesia::demucs().taille, 0))))
        return;
    for (int l : m_moteur->lies(id))
        if (const ClipPose c = m_moteur->clip(l); c.estSon)
            m_echecsSeparation.remove(c.chemin); // on réessaie
    if (!m_moteur->separerSon(id, mode))
        return;
    if (!mode.isEmpty())
        statusBar()->showMessage(tr("Séparation de la voix et de la musique en arrière-plan (environ une minute et demie "
                                    "pour une chanson de 3 min 30) ; le son d'origine est joué en attendant."),
                                 8000);
    verifierSeparations();
}

void Fenetre::finSansVoix(int id)
{
    if (!modelesia::installe(modelesia::demucs())
        && !telechargerModele(modelesia::demucs(),
                              tr("Séparer la voix et la musique demande le modèle HT-Demucs (%1, licence MIT), "
                                 "téléchargé une seule fois depuis Hugging Face. Ensuite, le calcul se fait sur cet "
                                 "ordinateur. Télécharger maintenant ?")
                                  .arg(QLocale().formattedDataSize(modelesia::demucs().taille, 0)))) {
        Fondu f = m_moteur->clip(id).fermeture;
        f.sansVoix = 0;
        m_moteur->reglerFondu(id, false, f);
        return;
    }
    const ClipPose c = m_moteur->clip(id);
    m_echecsSeparation.remove(c.chemin); // on réessaie
    if (!c.chemin.isEmpty() && !Separations::prete(c.refSon()))
        statusBar()->showMessage(tr("Séparation de la voix et de la musique en arrière-plan (environ une minute et demie "
                                    "pour une chanson de 3 min 30) ; le son d'origine est joué en attendant."),
                                 8000);
    verifierSeparations();
}

void Fenetre::verifierSeparations()
{
    if (!modelesia::installe(modelesia::demucs()))
        return;
    for (const QString &f : m_moteur->sonsASeparer())
        if (!Separations::instance().attendu(f) && !m_echecsSeparation.contains(f))
            Separations::instance().demander(f);
}

void Fenetre::marqueursRythme(int id)
{
    const ClipPose c = m_moteur->clip(id);
    if (!id || c.estTitre || c.estImage || c.chemin.isEmpty()) {
        QMessageBox::information(this, tr("Rythme de la musique"),
                                 tr("Choisissez d'abord un clip de son ou de vidéo avec de la musique."));
        return;
    }
    const QStringList choix = {tr("Tous les temps (premiers temps des mesures en rouge)"), tr("Un temps sur deux"),
                               tr("Un marqueur par mesure (4 temps)")};
    bool ok = false;
    const QString pris = QInputDialog::getItem(this, tr("Rythme de la musique"), tr("Marqueurs à poser :"), choix, 0,
                                               false, &ok);
    if (!ok)
        return;
    const int mode = int(choix.indexOf(pris));
    m_moteur->pause();
    // partie du fichier utilisée par le clip (en secondes du fichier)
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const double a = c.imageFichier(c.entree) / ips, b = c.imageFichier(c.sortie + 1) / ips;
    QProgressDialog progression(tr("Écoute de la musique…"), tr("Annuler"), 0, 100, this);
    progression.setWindowTitle(tr("Rythme de la musique"));
    progression.setWindowModality(Qt::WindowModal);
    progression.setMinimumDuration(0);
    const rythme::Resultat r = rythme::analyser(c.refSon(), std::min(a, b), std::max(a, b), [&](int pc) {
        progression.setValue(pc);
        QCoreApplication::processEvents();
        return !progression.wasCanceled();
    });
    const bool annule = progression.wasCanceled(); // avant close(), qui compte comme une annulation
    progression.close();
    if (annule)
        return;
    if (!r.valide) {
        QMessageBox::warning(this, tr("Rythme de la musique"),
                             tr("Aucun rythme trouvé dans ce clip (pas de son, ou musique sans temps marqués)."));
        return;
    }
    // temps du fichier -> images du montage (le clip peut être ralenti, accéléré ou à l'envers)
    QVector<Marqueur> l;
    int k = 0;
    for (int s = c.entree; s <= c.sortie && k < r.temps.size(); ++s) {
        const double t0 = c.imageFichier(s) / ips, t1 = c.imageFichier(s + 1) / ips;
        for (int i = 0; i < r.temps.size(); ++i) {
            const double t = r.temps[i];
            if (t < std::min(t0, t1) || t >= std::max(t0, t1))
                continue;
            const bool fort = (i - r.premierDuTemps) % 4 == 0 && i >= r.premierDuTemps;
            const bool garder = mode == 0 || (mode == 1 && (i - r.premierDuTemps) % 2 == 0) || (mode == 2 && fort);
            if (garder && i >= (mode == 0 ? 0 : r.premierDuTemps % (mode == 1 ? 2 : 4)))
                l << Marqueur{c.debut + s - c.entree, QString(), fort && mode == 0 ? 1 : 0};
            ++k;
        }
    }
    const int n = m_moteur->ajouterMarqueurs(l, tr("Marqueurs sur le rythme"));
    statusBar()->showMessage(tr("Tempo : %1 battements par minute ; %n marqueur(s) posé(s).", nullptr, n)
                                 .arg(QLocale().toString(r.bpm, 'f', 1)),
                             8000);
}

void Fenetre::coller()
{
    m_moteur->pause();
    const QVector<int> poses = m_moteur->coller(m_moteur->position());
    if (!poses.isEmpty())
        m_ligneTemps->choisir(poses.first());
}

void Fenetre::sousTitresAuto()
{
    if (m_moteur->duree() <= 0) {
        QMessageBox::information(this, tr("Sous-titres automatiques"),
                                 tr("Le montage est vide : posez d'abord une vidéo qui parle."));
        return;
    }
    DialogueSousTitres d(m_moteur, this);
    if (d.exec() == QDialog::Accepted && d.nombrePoses() > 0)
        statusBar()->showMessage(tr("%n sous-titre(s) ajouté(s) sur une nouvelle piste. Double-clic sur un "
                                    "sous-titre pour le corriger.", nullptr, d.nombrePoses()),
                                 8000);
}

void Fenetre::traduireSousTitres()
{
    m_moteur->pause();
    if (m_moteur->sousTitres().isEmpty()) {
        QMessageBox::information(this, tr("Traduire les sous-titres"),
                                 tr("Le montage n'a pas de sous-titres : créez-les d'abord (Sous-titres > Sous-titres "
                                    "automatiques, ou Importer des sous-titres)."));
        return;
    }
    DialogueTraduction d(m_moteur, this);
    d.telecharger = [this](const QVector<modelesia::Modele> &fichiers) {
        for (const auto &m : fichiers)
            if (!telechargerModele(m, QString()))
                return false;
        return true;
    };
    if (d.exec() == QDialog::Accepted && d.nombrePoses() > 0)
        statusBar()->showMessage(tr("%n sous-titre(s) traduit(s) sur une nouvelle piste.", nullptr, d.nombrePoses()), 8000);
}

void Fenetre::rechercherParole()
{
    m_moteur->pause();
    if (!m_recherche)
        m_recherche = new DialogueRecherche(m_moteur, this); // fenêtre qui reste ouverte à côté du montage
    m_recherche->preparer();
    m_recherche->show();
    m_recherche->raise();
    m_recherche->activateWindow();
}

void Fenetre::importerSrt()
{
    const QString fichier = QFileDialog::getOpenFileName(this, tr("Importer des sous-titres"), dossiers::projets(),
                                                         tr("Sous-titres SubRip (*.srt)"));
    if (fichier.isEmpty())
        return;
    QString erreur;
    const QVector<SousTitre> st = soustitres::lireSrt(fichier, m_moteur->ips(), &erreur);
    if (st.isEmpty()) {
        QMessageBox::warning(this, tr("Importer des sous-titres"), erreur);
        return;
    }
    m_moteur->pause();
    m_moteur->ajouterSousTitres(st, titres::parDefaut(QStringLiteral("legende")));
    statusBar()->showMessage(tr("%n sous-titre(s) ajouté(s) sur une nouvelle piste.", nullptr, int(st.size())), 6000);
}

void Fenetre::exporterSrt()
{
    const QVector<SousTitre> st = m_moteur->sousTitres();
    if (st.isEmpty()) {
        QMessageBox::information(this, tr("Exporter les sous-titres"),
                                 tr("Le montage n'a pas de sous-titres (titres « Sous-titre (paroles) » sur une piste "
                                    "visible)."));
        return;
    }
    const QString nom = m_projet.isEmpty() ? tr("Sous-titres") : QFileInfo(m_projet).completeBaseName();
    const QString fichier = QFileDialog::getSaveFileName(this, tr("Exporter les sous-titres"),
                                                         QDir(dossiers::exportations()).filePath(nom + QStringLiteral(".srt")),
                                                         tr("Sous-titres SubRip (*.srt)"));
    if (fichier.isEmpty())
        return;
    if (!soustitres::ecrireSrt(fichier, st, m_moteur->ips()))
        QMessageBox::warning(this, tr("Exporter les sous-titres"), tr("Impossible d'écrire le fichier."));
    else
        statusBar()->showMessage(tr("%n sous-titre(s) enregistré(s) dans %1", nullptr, int(st.size()))
                                     .arg(QDir::toNativeSeparators(fichier)),
                                 6000);
}

void Fenetre::creerActions()
{
    m_aImporter = new QAction(tr("&Importer des médias…"), this);
    m_aImporter->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    connect(m_aImporter, &QAction::triggered, this, [this] { m_medias->choisirFichiers(); });
    m_aImporterMontage = new QAction(tr("Importer un montage (Premiere : XML, EDL)…"), this);
    m_aImporterMontage->setToolTip(tr("Reprendre un montage exporté par Adobe Premiere Pro ou un autre logiciel "
                                      "(Final Cut Pro XML ou EDL)"));
    connect(m_aImporterMontage, &QAction::triggered, this, &Fenetre::importerMontage);
    m_aInfosVideo = new QAction(tr("Artiste, titre et année d'une vidéo…"), this);
    m_aInfosVideo->setToolTip(tr("Écrire l'artiste, le titre et l'année dans une copie d'une vidéo déjà faite, sans la "
                                 "refaire"));
    connect(m_aInfosVideo, &QAction::triggered, this, &Fenetre::infosVideo);
    m_aSousTitresAuto = new QAction(tr("Sous-titres &automatiques…"), this);
    m_aSousTitresAuto->setToolTip(tr("Écrire la parole du montage en sous-titres (intelligence artificielle, sur cet "
                                     "ordinateur)"));
    connect(m_aSousTitresAuto, &QAction::triggered, this, &Fenetre::sousTitresAuto);
    m_aTraduire = new QAction(tr("&Traduire les sous-titres…"), this);
    m_aTraduire->setToolTip(tr("Traduire les sous-titres du montage dans une autre langue (sur cet ordinateur)"));
    connect(m_aTraduire, &QAction::triggered, this, &Fenetre::traduireSousTitres);
    m_aRecherche = new QAction(tr("&Rechercher dans ce qui est dit…"), this);
    m_aRecherche->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
    m_aRecherche->setToolTip(tr("Trouver un mot ou une phrase dite dans le montage, et y aller (Ctrl+F)"));
    connect(m_aRecherche, &QAction::triggered, this, &Fenetre::rechercherParole);
    m_aImporterSrt = new QAction(tr("&Importer des sous-titres (.srt)…"), this);
    connect(m_aImporterSrt, &QAction::triggered, this, &Fenetre::importerSrt);
    m_aExporterSrt = new QAction(tr("&Exporter les sous-titres (.srt)…"), this);
    m_aExporterSrt->setToolTip(tr("Fichier de sous-titres à envoyer avec la vidéo (YouTube…), sans les incruster"));
    connect(m_aExporterSrt, &QAction::triggered, this, &Fenetre::exporterSrt);
    m_aExporter = new QAction(tr("&Exporter…"), this);
    m_aExporter->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
    m_aExporter->setToolTip(tr("Exporter le montage en fichier vidéo : MP4, MKV, WebM (Ctrl+M)"));
    connect(m_aExporter, &QAction::triggered, this, &Fenetre::exporter);
    m_aQuitter = new QAction(tr("&Quitter"), this);
    m_aQuitter->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
    connect(m_aQuitter, &QAction::triggered, this, &QWidget::close);

    // édition
    m_aAnnuler = new QAction(tr("Annuler", "édition"), this);
    m_aAnnuler->setShortcut(QKeySequence::Undo);
    connect(m_aAnnuler, &QAction::triggered, this, &Fenetre::annulerTout);
    m_aRetablir = new QAction(tr("Rétablir"), this);
    m_aRetablir->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Y), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)});
    connect(m_aRetablir, &QAction::triggered, m_moteur, &Moteur::retablir);
    m_aCouper = new QAction(tr("Couper à la tête de lecture"), this);
    m_aCouper->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_K), QKeySequence(Qt::Key_S)});
    m_aCouper->setToolTip(tr("Couper le clip en deux à la tête de lecture (Ctrl+K ou S)"));
    connect(m_aCouper, &QAction::triggered, this, [this] {
        m_moteur->pause();
        if (!m_moteur->couperA(m_moteur->position()))
            statusBar()->showMessage(tr("Place la tête de lecture sur un clip pour le couper."), 4000);
    });
    m_aCopier = new QAction(tr("Copier"), this);
    m_aCopier->setShortcut(QKeySequence::Copy);
    m_aCopier->setToolTip(tr("Copier le clip choisi (et son image ou son son lié) (Ctrl+C)"));
    connect(m_aCopier, &QAction::triggered, this, [this] {
        if (m_moteur->copier(m_ligneTemps->selection())) {
            statusBar()->showMessage(tr("Clip copié : Ctrl+V le colle à la tête de lecture."), 3000);
            majEdition();
        }
    });
    m_aColler = new QAction(tr("Coller"), this);
    m_aColler->setShortcut(QKeySequence::Paste);
    m_aColler->setToolTip(tr("Coller le clip copié à la tête de lecture, sur les mêmes pistes (Ctrl+V)"));
    connect(m_aColler, &QAction::triggered, this, &Fenetre::coller);
    m_aCollerEffets = new QAction(tr("Coller les effets"), this);
    m_aCollerEffets->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_V));
    m_aCollerEffets->setToolTip(tr("Donner au clip choisi les effets, le volume et les fondus du clip copié "
                                   "(Ctrl+Alt+V)"));
    connect(m_aCollerEffets, &QAction::triggered, this, [this] {
        if (!m_moteur->collerEffets(m_ligneTemps->selection()))
            statusBar()->showMessage(tr("Rien à coller : le clip copié n'est pas du même genre (image ou son)."), 4000);
    });
    m_aSupprimer = new QAction(tr("Supprimer le clip"), this);
    m_aSupprimer->setShortcut(QKeySequence::Delete);
    m_aSupprimer->setToolTip(tr("Retirer le clip choisi en laissant un espace vide (Suppr)"));
    connect(m_aSupprimer, &QAction::triggered, this, &Fenetre::supprimerChoix);
    m_aSupprimerRefermer = new QAction(tr("Supprimer et refermer l'espace"), this);
    m_aSupprimerRefermer->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Delete));
    m_aSupprimerRefermer->setToolTip(tr("Retirer le clip choisi ; les clips suivants reculent (Maj+Suppr)"));
    connect(m_aSupprimerRefermer, &QAction::triggered, this,
            [this] {
                int reste = 0;
                if (supprimerClips(m_ligneTemps->selectionMultiple(), true, &reste) && reste > 0)
                    statusBar()->showMessage(tr("L'espace n'est pas entièrement refermé : un autre clip est dans le "
                                                "chemin (l'image et le son restent ensemble)."),
                                             8000);
            });
    m_aTitre = new QAction(tr("Ajouter un titre"), this);
    m_aTitre->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
    m_aTitre->setToolTip(tr("Ajouter un titre à la tête de lecture, sur la piste choisie (V2 sinon) ou la première libre au-dessus (Ctrl+T)"));
    connect(m_aTitre, &QAction::triggered, this, [this] { ajouterTitre(QStringLiteral("centre")); });
    m_aProxys = new QAction(tr("Aperçu avec les copies allégées"), this);
    m_aProxys->setCheckable(true);
    m_aProxys->setChecked(QSettings().value("proxys/actifs", true).toBool());
    m_aProxys->setToolTip(tr("L'aperçu lit les copies allégées des grosses vidéos (plus fluide). Décocher pour voir "
                             "les originaux. L'exportation utilise toujours les originaux."));
    connect(m_aProxys, &QAction::toggled, this, [this](bool actif) {
        QSettings().setValue("proxys/actifs", actif);
        m_moteur->setProxysActifs(actif);
    });
    m_aTransition = new QAction(tr("Ajouter une transition"), this);
    m_aTransition->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    m_aTransition->setToolTip(tr("Fondu enchaîné sur la coupe la plus proche de la tête de lecture (Ctrl+D)"));
    connect(m_aTransition, &QAction::triggered, this,
            [this] { poserTransition(transitions::genres().first().cle); });
    m_aPisteVideo = new QAction(icones::icone("ajouter"), tr("Ajouter une piste vidéo"), this);
    connect(m_aPisteVideo, &QAction::triggered, this, [this] { m_moteur->ajouterPiste(true); });
    m_aPisteAudio = new QAction(icones::icone("ajouter"), tr("Ajouter une piste audio"), this);
    connect(m_aPisteAudio, &QAction::triggered, this, [this] { m_moteur->ajouterPiste(false); });
    m_aDelier = new QAction(tr("Délier l'image et le son"), this);
    m_aDelier->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
    m_aDelier->setToolTip(tr("Séparer l'image et le son du clip choisi, pour les déplacer seuls (Ctrl+L)"));
    connect(m_aDelier, &QAction::triggered, this, [this] { m_moteur->delier(m_ligneTemps->selection()); });
    m_aLier = new QAction(tr("Lier les clips choisis"), this);
    m_aLier->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    m_aLier->setToolTip(tr("Relier les clips choisis (Ctrl + clic pour en choisir plusieurs), par exemple une image et "
                           "un son : ils se déplacent, se coupent et se rognent ensemble (Ctrl+Maj+L)"));
    connect(m_aLier, &QAction::triggered, this, [this] {
        const QVector<int> choisis = m_ligneTemps->selectionMultiple();
        if (std::any_of(choisis.begin(), choisis.end(), [this](int id) { return m_moteur->clipVerrouille(id); }))
            statusBar()->showMessage(tr("Un des clips choisis est sur une piste verrouillée : cliquez sur son cadenas, puis recommencez."), 6000);
        else if (!m_moteur->lier(choisis))
            statusBar()->showMessage(tr("Choisis au moins deux clips (Ctrl + clic) pour les lier."), 4000);
        else
            statusBar()->showMessage(tr("%n clips liés : ils bougent ensemble (Ctrl+L pour les délier).", nullptr, int(m_ligneTemps->groupeChoisi().size())), 4000);
    });
    m_aFusionner = new QAction(tr("Fusionner les clips choisis"), this);
    m_aFusionner->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
    m_aFusionner->setToolTip(tr("Les clips choisis d'une piste deviennent un seul élément, à déplacer, couper, rogner ou "
                                "transformer d'un bloc ; rien n'est perdu : Défusionner les remet (Ctrl+G)"));
    connect(m_aFusionner, &QAction::triggered, this, [this] { m_ligneTemps->fusionner(m_ligneTemps->selectionMultiple()); });
    m_aDefusionner = new QAction(tr("Défusionner"), this);
    m_aDefusionner->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G));
    m_aDefusionner->setToolTip(tr("Remettre les clips d'origine d'un élément fusionné (Ctrl+Maj+G)"));
    connect(m_aDefusionner, &QAction::triggered, this, [this] { m_ligneTemps->defusionner(m_ligneTemps->selection()); });
    m_aFiger = new QAction(tr("Figer l'image"), this);
    m_aFiger->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F));
    m_aFiger->setToolTip(tr("À partir de la tête de lecture, le clip vidéo montre une seule image ; le son continue "
                            "(Maj+F)"));
    connect(m_aFiger, &QAction::triggered, this, [this] {
        m_moteur->pause();
        if (!m_moteur->figerImage(m_moteur->position(), m_ligneTemps->selection()))
            statusBar()->showMessage(tr("Place la tête de lecture sur un clip vidéo pour figer son image."), 4000);
    });
    m_aMagnetisme = new QAction(tr("Magnétisme"), this);
    m_aMagnetisme->setCheckable(true);
    m_aMagnetisme->setShortcut(QKeySequence(Qt::Key_N));
    m_aMagnetisme->setToolTip(tr("Les clips s'aimantent aux autres clips et à la tête de lecture (N)"));

    // J / K / L : arrière, arrêt, avant ; plusieurs appuis = plus vite (2×, 4×, 8×)
    m_aArriere = new QAction(tr("Lire en arrière (J)"), this);
    m_aArriere->setShortcut(Qt::Key_J);
    connect(m_aArriere, &QAction::triggered, this, [this] { toucheLecture(Qt::Key_J); });
    m_aStop = new QAction(tr("Arrêter (K)"), this);
    m_aStop->setShortcut(Qt::Key_K);
    connect(m_aStop, &QAction::triggered, this, [this] { toucheLecture(Qt::Key_K); });
    m_aAvant = new QAction(tr("Lire en avant, plus vite à chaque appui (L)"), this);
    m_aAvant->setShortcut(Qt::Key_L);
    connect(m_aAvant, &QAction::triggered, this, [this] { toucheLecture(Qt::Key_L); });
    m_aPleinEcran = new QAction(tr("Aperçu agrandi"), this);
    m_aPleinEcran->setShortcut(Qt::Key_F11);
    m_aPleinEcran->setToolTip(tr("L'aperçu en plein écran ou dans une fenêtre à part (au choix dans les Préférences) ; "
                                 "Échap pour revenir (F11, double-clic sur l'aperçu)"));
    connect(m_aPleinEcran, &QAction::triggered, this, &Fenetre::basculerPleinEcran);
    m_aLecture = new QAction(tr("Lecture / pause"), this);
    m_aLecture->setShortcut(Qt::Key_Space);
    connect(m_aLecture, &QAction::triggered, m_moteur, &Moteur::lireOuPause);
    m_aPrec = new QAction(tr("Image précédente"), this);
    m_aPrec->setShortcut(Qt::Key_Left);
    connect(m_aPrec, &QAction::triggered, m_moteur, [this] { avancerFleche(-1); });
    m_aSuiv = new QAction(tr("Image suivante"), this);
    m_aSuiv->setShortcut(Qt::Key_Right);
    connect(m_aSuiv, &QAction::triggered, m_moteur, [this] { avancerFleche(1); });
    {
        auto *a = new QAction(tr("Une seconde en arrière"), this);
        a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Left));
        connect(a, &QAction::triggered, m_moteur, [this] { m_moteur->avancer(-std::max(1, int(std::lround(m_moteur->ips())))); });
        addAction(a);
        a = new QAction(tr("Une seconde en avant"), this);
        a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Right));
        connect(a, &QAction::triggered, m_moteur, [this] { m_moteur->avancer(std::max(1, int(std::lround(m_moteur->ips())))); });
        addAction(a);
    }
    m_aDebut = new QAction(tr("Aller au début"), this);
    m_aDebut->setShortcuts({QKeySequence(Qt::Key_Home), QKeySequence(Qt::Key_Up)});
    connect(m_aDebut, &QAction::triggered, m_moteur, [this] { m_moteur->allerA(0); });
    m_aFin = new QAction(tr("Aller à la fin"), this);
    m_aFin->setShortcuts({QKeySequence(Qt::Key_End), QKeySequence(Qt::Key_Down)});
    connect(m_aFin, &QAction::triggered, m_moteur, [this] { m_moteur->allerA(m_moteur->duree() - 1); });

    m_aZoomPlus = new QAction(tr("Zoom avant sur la ligne de temps"), this);
    m_aZoomPlus->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Plus), QKeySequence(Qt::CTRL | Qt::Key_Equal)});
    m_aZoomMoins = new QAction(tr("Zoom arrière sur la ligne de temps"), this);
    m_aZoomMoins->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Minus));
    for (QAction *a : {m_aZoomPlus, m_aZoomMoins}) // permis aussi pendant un calcul
        a->setProperty(FenetresTravail::LIBRE, true);
    m_aAjuster = new QAction(tr("Voir tout le montage"), this);
    m_aAjuster->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));

    auto *groupe = new QActionGroup(this);
    m_aThemeAuto = new QAction(tr("Comme Windows"), groupe);
    m_aThemeClair = new QAction(tr("Clair"), groupe);
    m_aThemeSombre = new QAction(tr("Sombre"), groupe);
    for (auto *a : groupe->actions())
        a->setCheckable(true);
    (m_mode == theme::Mode::Clair ? m_aThemeClair : m_mode == theme::Mode::Sombre ? m_aThemeSombre : m_aThemeAuto)
        ->setChecked(true);
    connect(m_aThemeAuto, &QAction::triggered, this, [this] { choisirTheme(theme::Mode::Auto); });
    connect(m_aThemeClair, &QAction::triggered, this, [this] { choisirTheme(theme::Mode::Clair); });
    connect(m_aThemeSombre, &QAction::triggered, this, [this] { choisirTheme(theme::Mode::Sombre); });
    m_aBasculerTheme = new QAction(tr("Basculer clair / sombre"), this);
    connect(m_aBasculerTheme, &QAction::triggered, this, [this] {
        choisirTheme(theme::courantes().sombre ? theme::Mode::Clair : theme::Mode::Sombre);
    });

    m_aJournaux = new QAction(tr("&Journal de fonctionnement…"), this);
    m_aJournaux->setToolTip(tr("Ce que fait le logiciel, ses erreurs et ses plantages, jour par jour (gardé 60 jours, rien de personnel, rien n'est envoyé) ; mode dépannage et « Signaler un bug »."));
    connect(m_aJournaux, &QAction::triggered, this, [this] {
        jb::Logiciel lg;
        lg.nom = QStringLiteral("Pixane Video");
        lg.version = QStringLiteral(PIXANE_VERSION);
        lg.depot = QStringLiteral("pixane-suite/video");
        lg.fichiers = {QStringLiteral("Pixane Video"), QStringLiteral("pixane-export"), QStringLiteral("pixane-ia")};
        lg.environnement = [] {
            QList<QPair<QString, QString>> e;
            e.append({tr("Langue"), QLocale().name()});
            e.append({tr("Taille de l'interface"), QStringLiteral("%1 %").arg(QSettings().value("echelle_interface", 100).toInt())});
            e.append({tr("Moteur vidéo"), QStringLiteral("MLT %1").arg(QString::fromLatin1(mlt_version_get_string()))});
            return e;
        };
        lg.reglages = [] { return jb::reglagesSimples(); };
        jb::ouvrirFenetre(this, lg);
    });
    m_aRapport = new QAction(tr("Préparer un &rapport pour l'auteur…"), this);
    m_aRapport->setToolTip(tr("Un fichier .zip sur le Bureau, avec votre avis, la description du PC et les journaux : à envoyer vous-même si vous le voulez (rien n'est envoyé tout seul)."));
    connect(m_aRapport, &QAction::triggered, this, [this] { rapport::preparer(this, QStringLiteral("Pixane Video"), QStringLiteral(PIXANE_VERSION)); });
    m_aAPropos = new QAction(tr("À &propos de Pixane Video"), this);
    connect(m_aAPropos, &QAction::triggered, this, &Fenetre::aPropos);
    m_aGuide = new QAction(tr("Guide de Pixane Video"), this);
    connect(m_aGuide, &QAction::triggered, this, [this] { guide(); });
    m_aTutoriels = new QAction(tr("Tutoriels"), this);
    connect(m_aTutoriels, &QAction::triggered, this, &Fenetre::tutoriels);
    m_aRaccourcis = new QAction(tr("Raccourcis"), this);
    m_aRaccourcis->setShortcut(Qt::Key_F1);
    connect(m_aRaccourcis, &QAction::triggered, this, [this] { guide(tr("Raccourcis")); });
    m_misesAJour = new aide::MisesAJour(this);
    m_aChercherMaj = new QAction(tr("Rechercher une mise à jour…"), this);
    connect(m_aChercherMaj, &QAction::triggered, this, [this] { m_misesAJour->chercher(false); });
    m_aMajAuto = new QAction(tr("Vérifier les mises à jour au démarrage"), this);
    m_aMajAuto->setCheckable(true);
    m_aMajAuto->setChecked(QSettings().value("maj_auto", false).toBool());
    connect(m_aMajAuto, &QAction::toggled, this, [](bool v) { QSettings().setValue("maj_auto", v); });
}

void Fenetre::creerMenus()
{
    auto *m = menuBar()->addMenu(tr("&Fichier"));
    m->addActions({m_aNouveau, m_aOuvrir});
    m->addMenu(m_menuRecents);
    m->addSeparator();
    m->addActions({m_aEnregistrer, m_aEnregistrerSous, m_aFermer});
    {
        auto *a = m->addAction(tr("Rassembler le projet…"));
        a->setToolTip(tr("Copier le projet et tous ses fichiers dans un seul dossier (pour le déplacer ou "
                         "l'archiver)"));
        connect(a, &QAction::triggered, this, &Fenetre::rassemblerProjet);
    }
    m->addSeparator();
    m->addAction(m_aImporter);
    m->addAction(m_aImporterMontage);
    m->addAction(m_aInfosVideo);
    connect(m->addAction(tr("Ajouter une police…")), &QAction::triggered, this, [this] {
        if (const QString t = installpolices::demander(this); !t.isEmpty())
            statusBar()->showMessage(t, 12000);
    });
    {
        QAction *packs = m->addAction(tr("Packs Pixane…"));
        packs->setToolTip(tr("LUT, animations, vidéos d'effets et modèles de titres ajoutés ou partagés en packs"));
        connect(packs, &QAction::triggered, this, [this] {
            DialoguePacks d(this);
            d.importer = [this](const QStringList &f) { importer(f); };
            d.exec();
        });
    }
    m->addAction(m_aExporter);
    {
        QAction *a = m->addAction(tr("Ajouter un 5.1 à des vidéos finies…"), this, &Fenetre::ouvrirAjout51);
        a->setToolTip(tr("Une piste 5.1 en plus, créée à partir de la stéréo, sans réencoder l'image ni le son d'origine"));
    }
    {
        QAction *a = m->addAction(tr("Exporter vers un autre logiciel (XML)…"), this, &Fenetre::exporterMontageXml);
        a->setToolTip(tr("Le montage, encore modifiable, en Final Cut Pro XML : Adobe Premiere Pro, DaVinci Resolve…"));
        connect(m, &QMenu::aboutToShow, a, [this, a] { a->setEnabled(m_moteur->duree() > 0); });
    }
    m->addSeparator();
    m->addAction(m_aQuitter);

    m = menuBar()->addMenu(tr("&Édition"));
    m->addActions({m_aAnnuler, m_aRetablir});
    m->addSeparator();
    m->addActions({m_aCopier, m_aColler, m_aCollerEffets});
    m->addSeparator();
    m->addActions({m_aCouper, m_aSupprimer, m_aSupprimerRefermer});
    m->addSeparator();
    m->addAction(m_aMagnetisme);
    m->addSeparator();
    m->addAction(m_aPreferences);

    m = menuBar()->addMenu(tr("&Montage"));
    m->addAction(m_aTitre);
    {
        auto *a = m->addAction(tr("Modèles de titres…"));
        a->setToolTip(tr("Titres animés prêts à remplir : votre logo, vos couleurs, vos textes"));
        connect(a, &QAction::triggered, this, &Fenetre::choisirModeleTitre);
        a = m->addAction(tr("Titres de Pixane Motion…"));
        a->setToolTip(tr("Titres enregistrés dans Pixane Motion comme modèles : posés à la tête de lecture"));
        connect(a, &QAction::triggered, this, &Fenetre::choisirTitreMotion);
    }
    auto *mt = m->addMenu(tr("Ajouter un titre"));
    for (const auto &modele : titres::modeles())
        connect(mt->addAction(modele.nom), &QAction::triggered, this,
                [this, cle = modele.cle] { ajouterTitre(cle); });
    {
        auto *a = m->addAction(tr("Calculer l'aperçu des passages chargés"));
        a->setCheckable(true);
        a->setChecked(QSettings().value("apercu_calcule/auto", true).toBool());
        a->setToolTip(tr("Les passages lourds (effets, titres, transitions, plusieurs couches) sont calculés en tâche "
                         "de fond pour une lecture fluide ; trait vert sous la règle = prêt, orange = à calculer"));
        connect(a, &QAction::toggled, this, [this](bool oui) {
            QSettings().setValue("apercu_calcule/auto", oui);
            if (oui) {
                m_cacheApercu->demarrer();
                statusBar()->showMessage(tr("Calcul de l'aperçu lancé : %n passage(s) chargé(s) à calculer.", nullptr,
                                            m_cacheApercu->restants()), 6000);
            } else {
                m_cacheApercu->arreter();
            }
        });
        auto *eff = m->addAction(tr("Effacer l'aperçu calculé"));
        connect(eff, &QAction::triggered, this, [this] {
            const double mo = CacheApercu::tailleDossier() / 1048576.0;
            m_cacheApercu->effacer();
            statusBar()->showMessage(tr("Aperçu calculé effacé (%1 Mo libérés).").arg(QLocale().toString(mo, 'f', 0)), 6000);
        });
        m->addSeparator();
    }
    {
        auto *a = m->addAction(tr("Capturer l'écran ou la webcam…"));
        a->setToolTip(tr("Enregistrer l'écran (tutoriels, jeux), la webcam et le micro ; posés à la tête de lecture"));
        connect(a, &QAction::triggered, this, &Fenetre::capturer);
    }
    {
        auto *a = m->addAction(tr("Ajouter des particules (essai)"));
        a->setToolTip(tr("Neige, pluie, confettis, étincelles, braises, poussière, bulles, étoiles : sur une piste "
                         "au-dessus du montage, à la tête de lecture (réglages dans PROPRIÉTÉS)"));
        connect(a, &QAction::triggered, this, [this] {
            const int debut = m_moteur->position();
            const int ips = std::max(1, int(std::lround(m_moteur->ips() > 0 ? m_moteur->ips() : 25)));
            // jusqu'à la fin du montage (au moins 10 s)
            const int fin = std::max(debut + 10 * ips, m_moteur->duree());
            const int id = m_moteur->ajouterParticules(titres::parDefaut(QStringLiteral("particules")), debut, fin);
            if (id)
                m_ligneTemps->choisir(id);
        });
    }
    {
        auto *a = m->addAction(tr("Multicaméra (caler par le son)…"));
        a->setToolTip(tr("Plusieurs caméras ou téléphones qui ont filmé le même moment : calées par leur son, puis "
                         "choix de la caméra montrée pendant la lecture (touches 1 à 9)"));
        connect(a, &QAction::triggered, this, &Fenetre::multicam);
        auto *panneau = m->addAction(tr("Panneau des caméras"));
        panneau->setToolTip(tr("Les images de chaque caméra à la tête de lecture ; un clic montre cette caméra"));
        connect(panneau, &QAction::triggered, this, [this] {
            if (!m_moteur->nombreAngles()) {
                statusBar()->showMessage(tr("Pas de multicaméra dans ce montage : Montage > Multicaméra (caler par le son)…"), 6000);
                return;
            }
            if (!m_angles)
                m_angles = new PanneauAngles(m_moteur, this);
            m_angles->show();
            m_angles->raise();
        });
        // touches 1 à 9 : changer de caméra à la tête de lecture (seulement s'il y a une multicaméra)
        for (int k = 1; k <= 9; ++k) {
            auto *r = new QShortcut(QKeySequence(Qt::Key_0 + k), this);
            r->setContext(Qt::WindowShortcut);
            connect(r, &QShortcut::activated, this, [this, k] {
                if (k <= m_moteur->nombreAngles())
                    m_moteur->basculerAngle(k, m_moteur->position());
            });
        }
    }
    {
        auto *a = m->addAction(tr("Réglages du montage…"));
        a->setToolTip(tr("Taille de l'image et cadence (images par seconde) du montage"));
        connect(a, &QAction::triggered, this, [this] { reglagesMontage(false); });
    }
    {
        auto *a = m->addAction(tr("Format du montage et recadrage automatique…"));
        a->setToolTip(tr("Passer le montage en vertical (9:16), carré (1:1)… : chaque clip remplit l'image et le "
                         "cadre suit la personne"));
        connect(a, &QAction::triggered, this, &Fenetre::formatMontage);
    }
    {
        auto *a = m->addAction(tr("Enregistrer une voix off…"));
        a->setToolTip(tr("Parler au micro pendant que le montage défile ; la voix est posée sur une piste de son"));
        connect(a, &QAction::triggered, this, &Fenetre::enregistrerVoixOff);
    }
    {
        auto *a = m->addAction(tr("Baisser la musique sous la voix…"));
        a->setToolTip(tr("La musique baisse toute seule quand quelqu'un parle (points de volume posés sur la "
                         "musique, retouchables)"));
        connect(a, &QAction::triggered, this, &Fenetre::baisserSousLaVoix);
    }
    {
        auto *a = m->addAction(tr("Égaliser le volume…"));
        a->setToolTip(tr("Donner à tous les sons (ou au clip choisi) le même volume perçu, mesuré selon la norme EBU "
                         "R128 : plus de son trop fort ou trop faible d'un clip à l'autre"));
        connect(a, &QAction::triggered, this, [this] { egaliserVolume(m_ligneTemps->selection()); });
    }
    {
        auto *a = m->addAction(tr("Ajouter un visualiseur audio"));
        a->setToolTip(tr("Barres qui bougent avec la musique, sur une nouvelle piste au-dessus de la vidéo (pour le "
                         "clip choisi, ou tout le son du montage)"));
        connect(a, &QAction::triggered, this, [this] { ajouterVisualiseur(m_ligneTemps->selection()); });
    }
    m->addSeparator();
    m->addAction(m_aTransition);
    auto *mtr = m->addMenu(tr("Transition sur la coupe la plus proche"));
    for (const auto &g : transitions::genres())
        connect(mtr->addAction(g.nom), &QAction::triggered, this, [this, cle = g.cle] { poserTransition(cle); });
    m->addSeparator();
    m->addAction(m_aLier);
    m->addAction(m_aDelier);
    m->addAction(m_aFusionner);
    m->addAction(tr("Convertir en HDR…"), this, [this] { convertirHdr(m_ligneTemps->selectionMultiple()); })
        ->setToolTip(tr("Vidéos et photos normales : lumières plus fortes dans un fichier HDR10"));
    m->addAction(m_aDefusionner);
    m->addAction(m_aFiger);
    {
        auto *prec = m->addAction(tr("Image clé précédente"), QKeySequence(Qt::ALT | Qt::Key_Left), this,
                                  [this] { m_proprietes->allerCle(false); });
        prec->setToolTip(tr("Tête de lecture sur l'image clé précédente du clip choisi (Alt+←)"));
        auto *suiv = m->addAction(tr("Image clé suivante"), QKeySequence(Qt::ALT | Qt::Key_Right), this,
                                  [this] { m_proprietes->allerCle(true); });
        suiv->setToolTip(tr("Tête de lecture sur l'image clé suivante du clip choisi (Alt+→)"));
    }
    m->addSeparator();
    {
        // marqueurs : M pose, Maj+M / Ctrl+Maj+M vont au suivant / précédent
        auto *mm = m->addMenu(tr("Marqueurs"));
        auto *a = mm->addAction(tr("Ajouter un marqueur"));
        a->setShortcut(Qt::Key_M);
        a->setToolTip(tr("Poser un marqueur à la tête de lecture (M) ; double-clic sur le marqueur pour le nommer"));
        connect(a, &QAction::triggered, this, [this] {
            const int pos = m_moteur->position();
            if (!m_moteur->ajouterMarqueur(pos))
                m_ligneTemps->editerMarqueur(pos); // déjà un marqueur ici : le modifier
        });
        a = mm->addAction(tr("Marqueur suivant"));
        a->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_M));
        connect(a, &QAction::triggered, this, [this] {
            const int pos = m_moteur->marqueurSuivant(m_moteur->position());
            if (pos >= 0) {
                m_moteur->pause();
                m_moteur->allerA(pos);
            }
        });
        a = mm->addAction(tr("Marqueur précédent"));
        a->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_M));
        connect(a, &QAction::triggered, this, [this] {
            const int pos = m_moteur->marqueurPrecedent(m_moteur->position());
            if (pos >= 0) {
                m_moteur->pause();
                m_moteur->allerA(pos);
            }
        });
        a = mm->addAction(tr("Marqueurs sur le rythme de la musique…"));
        a->setToolTip(tr("Trouver les temps de la musique du clip choisi et y poser des marqueurs (pour couper en "
                         "rythme)"));
        connect(a, &QAction::triggered, this, [this] { marqueursRythme(m_ligneTemps->selection()); });
        mm->addSeparator();
        a = mm->addAction(tr("Copier les chapitres pour YouTube"));
        a->setToolTip(tr("Liste « 0:00 Nom » des marqueurs, à coller dans la description de la vidéo"));
        connect(a, &QAction::triggered, this, [this] {
            if (m_moteur->marqueurs().isEmpty()) {
                statusBar()->showMessage(tr("Pas de marqueur : posez-en avec la touche M."), 4000);
                return;
            }
            QGuiApplication::clipboard()->setText(m_moteur->chapitres());
            statusBar()->showMessage(tr("Chapitres copiés : collez-les dans la description de la vidéo."), 4000);
        });
        a = mm->addAction(tr("Supprimer tous les marqueurs"));
        connect(a, &QAction::triggered, this, [this] { m_moteur->supprimerMarqueurs(); });
    }
    m->addSeparator();
    m->addActions({m_aPisteVideo, m_aPisteAudio});

    m = menuBar()->addMenu(tr("&Sous-titres"));
    m->addAction(m_aSousTitresAuto);
    m->addAction(m_aTraduire);
    m->addAction(m_aRecherche);
    m->addAction(tr("Couleurs des sous-titres…"), this, &Fenetre::couleursSousTitres)
        ->setToolTip(tr("Couleur du texte, du contour et des mots dits (karaoké) de tous les sous-titres d'un coup"));
    m->addSeparator();
    m->addActions({m_aImporterSrt, m_aExporterSrt});

    m = menuBar()->addMenu(tr("&Lecture"));
    m->addActions({m_aLecture, m_aPrec, m_aSuiv});
    m->addSeparator();
    m->addActions({m_aArriere, m_aStop, m_aAvant});
    m->addSeparator();
    m->addAction(m_aPleinEcran);
    m->addSeparator();
    m->addActions({m_aDebut, m_aFin});

    m = menuBar()->addMenu(tr("&Affichage"));
    m_aPersonnaliserBarre = m->addAction(tr("Personnaliser la barre d'outils…"), this, [this] { personnaliserBarre(); });
    m_aPersonnaliserBarre->setToolTip(tr("Choisir les commandes de la barre du haut (aussi par clic droit sur la barre)"));
    m->addSeparator();
    m->addAction(m_aProxys);
    m->addAction(tr("Histogramme et vectorscope"), this, [this] {
        if (!m_mesures) { // fenêtre d'outil à côté de la fenêtre principale, suit l'aperçu
            m_mesures = new Mesures(this);
            m_mesures->setWindowFlag(Qt::Tool);
            m_mesures->resize(m_mesures->sizeHint());
            connect(m_moteur, &Moteur::imagePrete, m_mesures, [this](const QImage &image) {
                if (m_mesuresMontre.elapsed() < 120 && m_mesuresMontre.isValid()) // pas plus de 8 fois par seconde
                    return;
                m_mesuresMontre.start();
                m_mesures->montrer(image);
            });
        }
        m_mesures->show();
        m_mesures->raise();
        m_moteur->allerA(m_moteur->position()); // une image tout de suite
    });
    auto *aOccupation = m->addAction(tr("Afficher l'occupation du PC"));
    aOccupation->setCheckable(true);
    aOccupation->setChecked(occupation::affichee());
    aOccupation->setToolTip(tr("Jauges du processeur, de la carte graphique et de la mémoire, en bas de la fenêtre"));
    connect(aOccupation, &QAction::toggled, this, [this](bool oui) {
        occupation::setAffichee(oui);
        m_occupation->montrer(oui);
    });
    auto *aMesImages = m->addAction(tr("Vignettes avec mes images"));
    aMesImages->setCheckable(true);
    aMesImages->setChecked(vignettes_panneaux::mesImages());
    aMesImages->setToolTip(tr("Panneaux TRANSITIONS et EFFETS : montrer les transitions et les effets sur les images du "
                              "montage au lieu des photos d'exemple"));
    connect(aMesImages, &QAction::toggled, this, [this](bool oui) {
        vignettes_panneaux::setMesImages(oui);
        majVignettesPanneaux();
    });
    m->addSeparator();
    auto *mh = m->addMenu(tr("Hauteur des pistes"));
    for (const auto &[pc, nom] : {std::pair{60, tr("Petite")}, std::pair{100, tr("Moyenne")}, std::pair{150, tr("Grande")}}) {
        auto *a = mh->addAction(nom, this, [this, pc] { m_ligneTemps->setHauteurPistes(pc); });
        a->setCheckable(true);
        connect(mh, &QMenu::aboutToShow, a, [this, a, pc] { a->setChecked(m_ligneTemps->hauteurPistes() == pc); });
    }
    m->addSeparator();
    auto *t = m->addMenu(tr("Thème"));
    t->addActions({m_aThemeAuto, m_aThemeClair, m_aThemeSombre});
    auto *l = m->addMenu(tr("Langue"));
    auto *groupeLangue = new QActionGroup(this);
    const QString reglageLangue = QSettings().value("langue", langue::AUTO).toString();
    QStringList choix = {langue::AUTO};
    QHash<QString, QString> libelles;
    for (const langue::Info &info : langue::disponibles()) {
        choix << info.code;
        libelles.insert(info.code, langue::libelle(info));
    }
    for (const QString &code : choix) {
        auto *a = l->addAction(code == langue::AUTO ? tr("Comme Windows") : libelles.value(code));
        a->setCheckable(true);
        a->setChecked(code == reglageLangue || (code == langue::AUTO && !langue::codes().contains(reglageLangue)));
        connect(l, &QMenu::aboutToShow, a, [a, code] {
            const QString r = QSettings().value("langue", langue::AUTO).toString();
            a->setChecked(code == r || (code == langue::AUTO && !langue::codes().contains(r)));
        });
        groupeLangue->addAction(a);
        connect(a, &QAction::triggered, this, [this, code] {
            QSettings().setValue("langue", code);
            QMessageBox::information(this, tr("Langue"),
                                     tr("La nouvelle langue sera utilisée au prochain démarrage de Pixane Video."));
        });
    }
    // taille de toute l'interface (au prochain démarrage) et des icônes de la barre d'outils (tout de suite)
    auto *e = m->addMenu(tr("Taille de l'interface"));
    auto *groupeEchelle = new QActionGroup(this);
    const int echelle = echelleReglee();
    for (int pc : {75, 85, 100, 115, 125, 150, 200}) {
        const QString texte = pc == 75    ? tr("%1 % (très compacte)").arg(pc)
                              : pc == 85  ? tr("%1 % (compacte, petits écrans)").arg(pc)
                              : pc == 100 ? tr("%1 % (normale)").arg(pc)
                                          : QStringLiteral("%1 %").arg(pc);
        auto *a = e->addAction(texte);
        a->setCheckable(true);
        a->setChecked(pc == echelle);
        connect(e, &QMenu::aboutToShow, a, [this, a, pc] { a->setChecked(pc == echelleReglee()); });
        groupeEchelle->addAction(a);
        connect(a, &QAction::triggered, this, [this, pc] { changerEchelle(pc); });
    }
    auto *ic = m->addMenu(tr("Taille des icônes des outils"));
    auto *groupeIcones = new QActionGroup(this);
    const int icones = tailleIcones();
    const QList<QPair<int, QString>> tailles = {
        {18, tr("Petites")}, {22, tr("Normales")}, {28, tr("Grandes")}, {36, tr("Très grandes")}};
    for (const auto &[n, texte] : tailles) {
        auto *a = ic->addAction(texte);
        a->setCheckable(true);
        a->setChecked(n == icones);
        connect(ic, &QMenu::aboutToShow, a, [this, a, n = n] { a->setChecked(n == tailleIcones()); });
        groupeIcones->addAction(a);
        connect(a, &QAction::triggered, this, [this, n] { changerTailleIcones(n); });
    }
    m->addSeparator();
    m->addActions({m_aZoomPlus, m_aZoomMoins, m_aAjuster});
    m->addSeparator();
    m->setObjectName("menu_affichage"); // les panneaux s'ajoutent dans creerPanneaux()

    // IA : toutes les fonctions d'intelligence artificielle réunies (comme dans Pixane Photo) ; elles agissent sur le
    // clip choisi de la ligne de temps (ou son clip lié du bon genre)
    m = menuBar()->addMenu(tr("&IA"));
    m->setObjectName("menu_ia");
    m->setToolTipsVisible(true);
    {
        // clip d'image (vidéo d'un fichier) et clip de son du clip choisi
        auto clipImage = [this] {
            const int id = m_ligneTemps->selection();
            for (int l : id ? m_moteur->lies(id) : QVector<int>{}) {
                const ClipPose c = m_moteur->clip(l);
                if (!c.estSon && !c.estTitre && !c.estImage && !c.chemin.isEmpty())
                    return l;
            }
            const ClipPose c = m_moteur->clip(id);
            return id && !c.estSon && !c.estTitre && !c.estImage && !c.chemin.isEmpty() ? id : 0;
        };
        auto clipSon = [this] {
            const int id = m_ligneTemps->selection();
            if (id && m_moteur->clip(id).estSon)
                return id;
            for (int l : id ? m_moteur->lies(id) : QVector<int>{})
                if (m_moteur->clip(l).estSon)
                    return l;
            return 0;
        };
        m->addAction(m_aSousTitresAuto);
        m->addAction(m_aTraduire);
        m->addAction(m_aRecherche);
        m->addSeparator();
        auto *texte = m->addAction(tr("Enlever un texte (IA)…"), this, [this, clipImage] { enleverTexte(clipImage(), 1); });
        texte->setToolTip(tr("Efface un texte incrusté dans l'image du clip choisi (logo, sous-titres gravés…)"));
        auto *element = m->addAction(tr("Enlever un élément (IA)…"), this, [this, clipImage] { enleverTexte(clipImage(), 3); });
        element->setToolTip(tr("Efface un objet ou une personne de l'image du clip choisi ; l'IA le suit s'il bouge"));
        auto *remettre = m->addAction(tr("Remettre l'image d'origine (textes et éléments)"), this,
                                      [this, clipImage] { enleverTexte(clipImage(), 0); });
        auto *detourer = m->addAction(tr("Détourer la personne (IA)"));
        detourer->setCheckable(true);
        detourer->setToolTip(tr("Garde la ou les personnes du clip choisi et rend le reste transparent"));
        connect(detourer, &QAction::triggered, this, [this, clipImage](bool oui) {
            if (const int id = clipImage()) {
                Effets e = m_moteur->clip(id).effets;
                e.detourer = oui;
                m_moteur->reglerEffets(id, e);
            }
        });
        auto *format = m->addAction(tr("Format du montage et recadrage automatique…"), this, &Fenetre::formatMontage);
        format->setToolTip(tr("Vertical (9:16), carré… : le cadre de chaque clip suit la personne"));
        auto *ameliorer = m->addMenu(tr("Agrandir ou ralentir (IA)"));
        ameliorer->setToolTipsVisible(true);
        for (int f : {2, 4})
            ameliorer->addAction(tr("Agrandir ×%1 (IA)…").arg(f), this, [this, clipImage, f] { ameliorerVideo(clipImage(), false, f); })
                ->setToolTip(tr("Image %1 fois plus grande et plus nette : pour une vieille vidéo ou une petite vidéo dans un "
                                "montage plus grand").arg(f));
        ameliorer->addSeparator();
        for (int f : {2, 4, 8})
            ameliorer->addAction(tr("Ralenti fluide ×%1 (IA)…").arg(f), this, [this, clipImage, f] { ameliorerVideo(clipImage(), true, f); })
                ->setToolTip(tr("%1 fois plus lent, avec des images inventées entre les vraies (pas de saccade)").arg(f));
        m->addSeparator();
        auto *sansVoix = m->addAction(tr("Enlever la voix (garder la musique)"), this,
                                      [this, clipSon] { separerVoix(clipSon(), QStringLiteral("sans_voix")); });
        auto *voix = m->addAction(tr("Garder seulement la voix"), this,
                                  [this, clipSon] { separerVoix(clipSon(), QStringLiteral("voix")); });
        auto *origine = m->addAction(tr("Son d'origine"), this, [this, clipSon] { separerVoix(clipSon(), QString()); });
        for (QAction *a : {sansVoix, voix, origine}) {
            a->setCheckable(true);
            a->setToolTip(tr("Voix et musique (IA) du son du clip choisi"));
        }
        m->addSeparator();
        m->addAction(tr("Ouvrir Claude Code (piloter Pixane Video)"), this, &Fenetre::ouvrirClaudeCode)
            ->setToolTip(tr("Ouvre Claude Code dans un terminal, déjà branché à Pixane Video : demandez-lui le montage en "
                            "quelques mots"));
        m->addSeparator();
        m->addAction(tr("Installer le moteur IA…"), this, [this] {
            DialogueMoteur d(this);
            d.exec();
        })->setToolTip(tr("Moteur IA de la Suite Pixane (ComfyUI et Flux Fill) : redessine net le décor inventé quand on "
                          "enlève un élément"));
        m->addAction(tr("Réglages de l'IA…"), this, [this] {
            m_ongletPreferences = 5; // onglet « Intelligence artificielle »
            preferences();
            m_ongletPreferences = -1;
        });
        // grisé sans clip qui convienne ; cases cochées selon le clip
        connect(m, &QMenu::aboutToShow, this, [=, this] {
            const int img = clipImage(), son = clipSon();
            for (QAction *a : {texte, element, detourer})
                a->setEnabled(img);
            ameliorer->setEnabled(img);
            remettre->setEnabled(img && !m_moteur->clip(img).effets.textes.isEmpty());
            detourer->setChecked(img && m_moteur->clip(img).effets.detourer);
            const QString sep = son ? m_moteur->clip(son).separation : QString();
            for (QAction *a : {sansVoix, voix, origine})
                a->setEnabled(son);
            sansVoix->setChecked(son && sep == QLatin1String("sans_voix"));
            voix->setChecked(son && sep == QLatin1String("voix"));
            origine->setChecked(son && sep.isEmpty());
        });
    }

    m = menuBar()->addMenu(tr("&Aide"));
    m->addAction(m_aGuide);
    m->addAction(m_aTutoriels);
    m->addAction(m_aRaccourcis);
    m->addSeparator();
    m->addAction(m_aChercherMaj);
    m->addAction(m_aMajAuto);
    m->addSeparator();
    m->addAction(m_aJournaux);
    m->addAction(m_aRapport);
    m->addAction(m_aAPropos);
}

void Fenetre::creerBarre()
{
    auto *b = new QToolBar(tr("Barre d'outils"), this);
    m_barre = b;
    b->setObjectName("barre_principale");
    b->setMovable(false);
    b->setIconSize(QSize(tailleIcones(), tailleIcones()));
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    // barre personnalisable : commandes des menus nommées (identifiant en français, le même dans toutes les langues)
    DialogueBarre::nommer(menuBar(), langue::francais);
    icones::poserSurCommandes(this);
    for (QAction *a : {m_aTitre, m_aImporter, m_aExporter, m_aTransition}) // hors des menus : identifiant à part
        if (a->objectName().isEmpty())
            a->setObjectName(QStringLiteral("Barre/") + langue::francais(a->text().remove(QLatin1Char('&'))));
    const QString sep = DialogueBarre::SEPARATEUR;
    m_barreDefaut = QStringList{m_aOuvrir->objectName(), m_aEnregistrer->objectName(), sep,
                                m_aImporter->objectName(), m_aExporter->objectName(), sep,
                                m_aAnnuler->objectName(), m_aRetablir->objectName(), sep,
                                m_aCouper->objectName(), m_aSupprimer->objectName(), m_aMagnetisme->objectName(), sep,
                                m_aTitre->objectName(), m_aTransition->objectName(), sep,
                                m_aZoomMoins->objectName(), m_aZoomPlus->objectName(), m_aAjuster->objectName()};
    m_barreTexte.clear(); // icônes seules, le nom dans la bulle (chrypox, 10/12/2026)
    b->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(b, &QToolBar::customContextMenuRequested, this, [this, b](const QPoint &p) {
        QMenu menu(this);
        menu.addAction(m_aPersonnaliserBarre);
        menu.exec(b->mapToGlobal(p));
    });
    addToolBar(Qt::TopToolBarArea, b);
    remplirBarre();
}

void Fenetre::remplirBarre()
{
    const QStringList ids = QSettings().value("barre/commandes", m_barreDefaut).toStringList();
    DialogueBarre::remplir(m_barre, menuBar(), ids, m_barreTexte);
    auto *ressort = new QWidget(m_barre);
    ressort->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_barre->addWidget(ressort);
    m_barre->addAction(m_aBasculerTheme);
    if (auto *bouton = qobject_cast<QToolButton *>(m_barre->widgetForAction(m_aBasculerTheme)))
        bouton->setToolButtonStyle(Qt::ToolButtonIconOnly);
}

int Fenetre::essaiLier(const QString &video)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qUtf8Printable(quoi));
        erreurs += !ok;
    };
    // quatre morceaux d'une vidéo avec son (huit clips) et un titre au-dessus
    const int v = m_moteur->ajouterALaFin(video);
    const int duree = m_moteur->clip(v).duree();
    for (int k = 1; k < 4; ++k)
        m_moteur->couperA(duree * k / 4);
    Titre titre;
    titre.texte = QStringLiteral("Essai");
    const int idTitre = m_moteur->ajouterTitre(titre, duree / 8);
    m_ligneTemps->ajusterAuMontage();
    QApplication::processEvents();
    QVector<int> images, sons;
    for (const ClipPose &c : m_moteur->clipsV1()) {
        images << c.id;
        for (int l : m_moteur->lies(c.id))
            if (m_moteur->clip(l).estSon)
                sons << l;
    }
    verifier(images.size() == 4 && sons.size() == 4 && idTitre, QStringLiteral("montage d'essai : 4 images, 4 sons, 1 titre"));
    if (erreurs)
        return erreurs;
    auto clic = [&](int id, double x, double y, Qt::KeyboardModifiers m) {
        const QRectF r = m_ligneTemps->rectDuClip(id);
        const QPointF p(r.left() + r.width() * x, r.top() + r.height() * y);
        for (auto genre : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            QMouseEvent e(genre, p, m_ligneTemps->mapToGlobal(p), Qt::LeftButton,
                          genre == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, m);
            QApplication::sendEvent(m_ligneTemps, &e);
        }
    };
    auto choisis = [&] { return int(m_ligneTemps->selectionMultiple().size()); };
    auto etat = m_moteur->versJson(QDir::tempPath());
    clic(images[0], 0.5, 0.6, {});
    clic(images[1], 0.5, 0.6, Qt::ControlModifier);
    clic(images[2], 0.004, 0.6, Qt::ControlModifier); // tout au bord (zone pour rogner)
    clic(images[3], 0.996, 0.6, Qt::ShiftModifier);
    clic(idTitre, 0.5, 0.6, Qt::ControlModifier);
    verifier(choisis() == 5, QStringLiteral("Ctrl / Maj + clic, bords compris : %1 clips choisis sur 5").arg(choisis()));
    verifier(m_moteur->versJson(QDir::tempPath()) == etat, QStringLiteral("choisir ne change pas le montage"));
    m_ligneTemps->choisir(images[3]); // ce que fait le clic droit sur l'un d'eux
    verifier(choisis() == 5 && m_ligneTemps->selection() == images[3], QStringLiteral("clic droit sur un clip choisi : %1 choisis").arg(choisis()));
    m_ligneTemps->choisir(sons[1]); // clic droit sur le son lié d'un clip choisi
    verifier(m_ligneTemps->groupeChoisi().size() == 9, QStringLiteral("clic droit sur un son lié : groupe de %1").arg(m_ligneTemps->groupeChoisi().size()));
    m_aLier->trigger();
    verifier(m_moteur->lies(images[0]).size() == 9, QStringLiteral("tout est lié : %1 clips sur 9").arg(m_moteur->lies(images[0]).size()));
    m_moteur->annuler();
    verifier(m_moteur->lies(images[0]).size() == 2, QStringLiteral("Ctrl+Z : liens d'avant remis"));
    m_ligneTemps->choisir(0);
    clic(images[0], 0.5, 0.6, {});
    clic(images[1], 0.5, 0.6, Qt::ControlModifier);
    clic(images[1], 0.5, 0.6, Qt::ControlModifier);
    verifier(choisis() == 1 && m_ligneTemps->selection() == images[0], QStringLiteral("2e Ctrl + clic : clip retiré du choix"));
    const int piste = m_moteur->clip(images[0]).piste;
    verifier(m_ligneTemps->choisirPiste(piste) == 4 && choisis() == 4, QStringLiteral("tous les clips de la piste choisis"));
    m_aLier->trigger();
    verifier(m_moteur->lies(images[2]).size() == 8, QStringLiteral("piste entière liée, sons compris : %1").arg(m_moteur->lies(images[2]).size()));
    m_moteur->annuler();
    m_moteur->verrouillerPiste(piste, true);
    m_ligneTemps->choisirPiste(piste);
    m_aLier->trigger();
    verifier(m_moteur->lies(images[0]).size() == 2 && statusBar()->currentMessage().contains(QStringLiteral("verrouill")),
             QStringLiteral("piste verrouillée : rien de lié, et c'est dit"));
    // fusionner, par les commandes du menu
    m_moteur->verrouillerPiste(piste, false);
    m_moteur->supprimer(images[1], false); // un espace au milieu
    m_ligneTemps->choisirPiste(piste);
    m_aFusionner->trigger();
    const int element = m_moteur->clipsDe(piste).first().id;
    verifier(m_moteur->clipsDe(piste).size() == 1 && m_moteur->clip(element).morceaux.size() == 3 && m_ligneTemps->selection() == element
                 && m_aDefusionner->isEnabled(),
             QStringLiteral("fusionner tous les clips de la piste : un seul élément, choisi"));
    if (const QString png = qEnvironmentVariable("PIXANE_CAPTURE"); !png.isEmpty()) {
        resize(1500, 950);
        m_ligneTemps->ajusterAuMontage();
        QElapsedTimer t;
        for (t.start(); t.elapsed() < 4000;) // vignettes et formes d'onde
            QApplication::processEvents(QEventLoop::AllEvents, 50);
        grab().save(png);
    }
    m_aDefusionner->trigger();
    verifier(m_moteur->clipsDe(piste).size() == 3 && !m_aDefusionner->isEnabled(), QStringLiteral("défusionner : les 3 clips remis"));
    return erreurs;
}

int Fenetre::essaiBarre(const QString &image)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qUtf8Printable(quoi));
        erreurs += !ok;
    };
    if (qEnvironmentVariableIsSet("PIXANE_LISTE_IDS")) // toutes les commandes des menus, avec ou sans icône
        for (QAction *a : findChildren<QAction *>())
            if (!a->objectName().isEmpty() && !a->menu() && !a->property("pixane_copie").toBool())
                std::printf("ID %s\t%s\t%s\n", a->icon().isNull() ? "sans" : "avec", qUtf8Printable(a->objectName()),
                            qUtf8Printable(a->text()));
    QStringList sansIcone; // chaque commande des menus a son icône (chrypox, 10/12/2026)
    for (QAction *a : findChildren<QAction *>())
        if (!a->objectName().isEmpty() && !a->objectName().startsWith(QLatin1String("_q_")) && !a->menu()
            && !a->property("pixane_copie").toBool() && a->icon().isNull())
            sansIcone << a->objectName();
    verifier(sansIcone.isEmpty(), QStringLiteral("commandes sans icône : %1 %2").arg(sansIcone.size())
                                      .arg(sansIcone.join(QStringLiteral(" ; "))));
    if (const QString planche = qEnvironmentVariable("PIXANE_PLANCHE"); !planche.isEmpty()) {
        // planche de toutes les icônes des commandes, pour les vérifier à l'œil
        QList<QAction *> l;
        for (QAction *a : findChildren<QAction *>())
            if (a->property("pixane_icone_cmd").toBool())
                l << a;
        const int col = 4, lw = 330, lh = 40;
        QImage img(col * lw, (int(l.size()) + col - 1) / col * lh, QImage::Format_RGB32);
        img.fill(palette().color(QPalette::Window));
        QPainter p(&img);
        p.setPen(palette().color(QPalette::WindowText));
        for (int i = 0; i < l.size(); ++i) {
            const int x = i % col * lw, y = i / col * lh;
            p.drawPixmap(x + 4, y + 4, l[i]->icon().pixmap(32, 32));
            p.drawText(QRect(x + 42, y, lw - 44, lh), Qt::AlignVCenter | Qt::TextWordWrap,
                       l[i]->objectName().section(QLatin1Char('/'), -1));
        }
        p.end();
        img.save(planche);
    }
    int trouves = 0, attendus = 0;
    for (const QString &id : std::as_const(m_barreDefaut))
        if (id != DialogueBarre::SEPARATEUR) {
            ++attendus;
            trouves += DialogueBarre::trouver(menuBar(), id) != nullptr;
            std::printf("        %s\n", qUtf8Printable(id));
        }
    verifier(attendus == 14 && trouves == attendus, QStringLiteral("barre par défaut : %1 commandes sur %2 retrouvées")
                                                        .arg(trouves).arg(attendus));
    // ajouter « Lier les clips choisis » et « Exporter », retirer le reste : la barre suit, puis retour au défaut
    QStringList l{m_aLier->objectName(), DialogueBarre::SEPARATEUR, m_aExporter->objectName()};
    QSettings().setValue("barre/commandes", l);
    remplirBarre();
    int n = 0;
    for (QAction *a : m_barre->actions())
        n += a == m_aLier || a == m_aExporter;
    verifier(n == 2 && m_barre->actions().size() == 5, // 2 commandes, séparateur, ressort, thème
             QStringLiteral("barre personnalisée : %1 actions").arg(m_barre->actions().size()));
    if (!image.isEmpty()) {
        DialogueBarre d(menuBar(), l, m_barreDefaut, this);
        d.show();
        QApplication::processEvents();
        d.grab().save(image);
        grab().save(QString(image).replace(QStringLiteral(".png"), QStringLiteral("-fenetre.png")));
    }
    QSettings().remove("barre/commandes");
    remplirBarre();
    verifier(m_barre->actions().size() > 15, "retour à la barre par défaut");
    return erreurs;
}

void Fenetre::personnaliserBarre()
{
    DialogueBarre::nommer(menuBar(), langue::francais); // commandes ajoutées depuis (récents, extensions…)
    icones::poserSurCommandes(this);
    QSettings r;
    DialogueBarre d(menuBar(), r.value("barre/commandes", m_barreDefaut).toStringList(), m_barreDefaut, this);
    if (d.exec() != QDialog::Accepted)
        return;
    if (d.choisis() == m_barreDefaut)
        r.remove("barre/commandes");
    else
        r.setValue("barre/commandes", d.choisis());
    remplirBarre();
}

TitrePanneau *Fenetre::titrePanneau(const char *nom) const
{
    auto *dock = findChild<QDockWidget *>(QLatin1String(nom));
    return dock ? qobject_cast<TitrePanneau *>(dock->titleBarWidget()) : nullptr;
}

// MÉDIAS, PROJET et TRANSITIONS l'un au-dessus de l'autre, à gauche
void Fenetre::empilerPanneaux()
{
    for (const char *nom : {"dock_medias", "dock_projet", "dock_transitions", "dock_effets"}) {
        auto *dock = findChild<QDockWidget *>(QLatin1String(nom));
        if (!dock)
            continue;
        removeDockWidget(dock);
        addDockWidget(Qt::LeftDockWidgetArea, dock, Qt::Vertical);
        dock->show();
    }
}

void Fenetre::creerPanneaux()
{
    // la ligne de temps prend toute la largeur en bas
    setCorner(Qt::BottomLeftCorner, Qt::BottomDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
    auto *affichage = menuBar()->findChild<QMenu *>("menu_affichage");

    m_medias = new Medias(m_moteur, this);
    auto *dock = new QDockWidget(tr("MÉDIAS"), this);
    dock->setObjectName("dock_medias");
    dock->setWidget(m_medias);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    affichage->addAction(dock->toggleViewAction());
    connect(m_medias, &Medias::ajouterDemande, this, &Fenetre::ajouterALaLigneDeTemps);
    connect(m_medias, &Medias::message, this, [this](const QString &t) { statusBar()->showMessage(t, 5000); });
    new TitrePanneau(this, dock);

    m_transitions = new PanneauTransitions(this);
    dock = new QDockWidget(tr("TRANSITIONS"), this);
    dock->setObjectName("dock_transitions");
    dock->setWidget(m_transitions);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    new TitrePanneau(this, dock);
    auto *dockTransitions = dock;
    connect(m_transitions, &PanneauTransitions::appliquer, this, &Fenetre::poserTransition);

    m_panneauEffets = new PanneauEffets(this);
    dock = new QDockWidget(tr("EFFETS"), this);
    dock->setObjectName("dock_effets");
    dock->setWidget(m_panneauEffets);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    new TitrePanneau(this, dock);
    auto *dockEffets = dock;
    connect(m_panneauEffets, &PanneauEffets::appliquer, this,
            [this](const QString &effet) { appliquerEffet(m_ligneTemps->selection(), effet, false); });

    m_panneauProjet = new PanneauProjet(m_moteur, m_medias, this);
    dock = new QDockWidget(tr("PROJET"), this);
    dock->setObjectName("dock_projet");
    dock->setWidget(m_panneauProjet);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    new TitrePanneau(this, dock);
    affichage->addAction(dock->toggleViewAction());
    affichage->addAction(dockTransitions->toggleViewAction());
    affichage->addAction(dockEffets->toggleViewAction());
    empilerPanneaux();
    connect(m_panneauProjet, &PanneauProjet::ajouterDemande, this, &Fenetre::ajouterALaLigneDeTemps);
    connect(m_panneauProjet, &PanneauProjet::enregistrerDemande, this, [this] { enregistrerProjet(false); });
    connect(m_panneauProjet, &PanneauProjet::reglagesMontageDemande, this, [this] { reglagesMontage(false); });
    connect(m_panneauProjet, &PanneauProjet::montrerDemande, this, [this](int id) {
        for (const ClipPose &c : m_moteur->clips())
            if (c.id == id) {
                m_moteur->allerA(c.debut);
                m_ligneTemps->choisir(id);
            }
    });

    m_proprietes = new ProprietesClip(m_moteur, this);
    connect(m_panneauProjet, &PanneauProjet::selection, m_proprietes, &ProprietesClip::montrerMedia);
    connect(m_medias, &Medias::selection, m_proprietes, &ProprietesClip::montrerMedia);
    connect(m_proprietes, &ProprietesClip::supprimerTransitionDemande, m_moteur, &Moteur::supprimerTransition);
    connect(m_proprietes, &ProprietesClip::finSansVoixDemandee, this, &Fenetre::finSansVoix, Qt::QueuedConnection);
    connect(m_proprietes, &ProprietesClip::message, this, [this](const QString &t) { statusBar()->showMessage(t, 5000); });
    dock = new QDockWidget(tr("PROPRIÉTÉS"), this);
    dock->setObjectName("dock_proprietes");
    dock->setWidget(m_proprietes);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    affichage->addAction(dock->toggleViewAction());

    m_exports = new FileExport(this);
    const auto veiller = [this] { veille::empecher(QStringLiteral("export"), m_exports->calcule()); };
    connect(m_exports, &FileExport::tacheChangee, this, veiller);
    connect(m_exports, &FileExport::tacheRetiree, this, veiller);
    m_exports->activerListe(dossiers::travail(QStringLiteral("exports")));
    m_exports->activerFileAuto(dossiers::sauvegardes() + QStringLiteral("/exportations"));
    m_panneauExports = new PanneauExports(m_exports, this);
    connect(m_panneauExports, &PanneauExports::modifierDemande, this, &Fenetre::modifierExport);
    connect(m_panneauExports, &PanneauExports::exportTermine, this, &Fenetre::notifierExport);
    connect(m_panneauExports, &PanneauExports::fileFinie, this, &Fenetre::notifierFileFinie);
    connect(m_panneauExports, &PanneauExports::eteindreDemande, this, &Fenetre::eteindreOrdinateur);
    auto *dockProprietes = dock;
    dock = new QDockWidget(tr("EXPORTATIONS"), this);
    dock->setObjectName("dock_exports");
    dock->setWidget(m_panneauExports);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    tabifyDockWidget(dockProprietes, dock);
    dockProprietes->raise();
    affichage->addAction(dock->toggleViewAction());

    m_ligneTemps = new LigneTemps(m_moteur, this);
    connect(m_ligneTemps, &LigneTemps::rythmeDemande, this, &Fenetre::marqueursRythme);
    connect(m_ligneTemps, &LigneTemps::visualiseurDemande, this, &Fenetre::ajouterVisualiseur);
    connect(m_ligneTemps, &LigneTemps::separationDemandee, this, &Fenetre::separerVoix);
    // après la fin du glisser-déposer : une question peut être posée
    connect(m_ligneTemps, &LigneTemps::mediaDepose, this, &Fenetre::poserMedia, Qt::QueuedConnection);
    connect(m_ligneTemps, &LigneTemps::fichiersDeposes, this, &Fenetre::poserFichiers, Qt::QueuedConnection);
    connect(m_ligneTemps, &LigneTemps::texteDemande, this, &Fenetre::enleverTexte);
    connect(m_ligneTemps, &LigneTemps::hdrDemande, this, &Fenetre::convertirHdr);
    connect(m_ligneTemps, &LigneTemps::volumeEgaliseDemande, this, &Fenetre::egaliserVolume);
    connect(m_ligneTemps, &LigneTemps::sonPisteDemande, this, [this](int piste) {
        DialogueSonPiste d(m_moteur, piste, this);
        d.exec();
    });
    connect(m_moteur, &Moteur::montageChange, this, &Fenetre::verifierSeparations);
    connect(&Separations::instance(), &Separations::avancement, this, [this](const QString &f, int pc) {
        statusBar()->showMessage(tr("Séparation de la voix et de la musique (%1) : %2 %")
                                     .arg(QFileInfo(f).fileName())
                                     .arg(pc),
                                 5000);
    });
    connect(&Separations::instance(), &Separations::pret, this, [this](const QString &f) {
        statusBar()->showMessage(tr("Voix et musique séparées : %1").arg(QFileInfo(f).fileName()), 8000);
    });
    connect(&Separations::instance(), &Separations::echec, this, [this](const QString &f, const QString &e) {
        m_echecsSeparation.insert(f);
        QMessageBox::warning(this, tr("Voix et musique"),
                             tr("La séparation de la voix et de la musique de « %1 » n'a pas pu se faire.\n\n%2")
                                 .arg(QFileInfo(f).fileName(), e));
    });
    dock = new QDockWidget(tr("LIGNE DE TEMPS"), this);
    dock->setObjectName("dock_ligne_temps");
    {   // la barre des outils au-dessus des pistes, puis les pistes
        auto *boite = new QWidget(this);
        auto *v = new QVBoxLayout(boite);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(0);
        v->addWidget(creerBarreOutils());
        v->addWidget(m_ligneTemps, 1);
        dock->setWidget(boite);
    }
    connect(m_ligneTemps, &LigneTemps::titreDemande, this, [this](int position) {
        m_moteur->allerA(position);
        ajouterTitre(QStringLiteral("centre"));
    });
    addDockWidget(Qt::BottomDockWidgetArea, dock);
    affichage->addAction(dock->toggleViewAction());
    connect(m_aZoomPlus, &QAction::triggered, m_ligneTemps, [this] { m_ligneTemps->zoomer(1.25, m_ligneTemps->sourisX()); });
    connect(m_aZoomMoins, &QAction::triggered, m_ligneTemps, [this] { m_ligneTemps->zoomer(0.8, m_ligneTemps->sourisX()); });
    connect(m_aAjuster, &QAction::triggered, m_ligneTemps, &LigneTemps::ajusterAuMontage);
    m_aMagnetisme->setChecked(QSettings().value("ligne_temps/magnetisme", true).toBool());
    m_ligneTemps->setMagnetisme(m_aMagnetisme->isChecked());
    connect(m_aMagnetisme, &QAction::toggled, this, [this](bool actif) {
        m_ligneTemps->setMagnetisme(actif);
        QSettings().setValue("ligne_temps/magnetisme", actif);
    });
    connect(m_ligneTemps, &LigneTemps::selectionChangee, this, &Fenetre::majEdition);
    connect(m_ligneTemps, &LigneTemps::selectionChangee, m_moniteur->cadreur(), &Cadreur::setClip);
    connect(m_ligneTemps, &LigneTemps::montrerMedia, this, [this](const QString &chemin) {
        if (!m_medias->montrer(chemin))
            statusBar()->showMessage(tr("Ce fichier n'est plus dans MÉDIAS."), 6000);
    });
    connect(m_ligneTemps, &LigneTemps::motionDemande, this, &Fenetre::clipMotion);
    connect(m_proprietes, &ProprietesClip::motionDemande, this, &Fenetre::clipMotion);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState e) {
        if (e == Qt::ApplicationActive)
            QTimer::singleShot(400, this, &Fenetre::retourDeMotion);
    });
    connect(m_ligneTemps, &LigneTemps::plansDemande, this, &Fenetre::couperAuxPlans);
    connect(m_ligneTemps, &LigneTemps::transitionChangee, this, &Fenetre::majEdition);
    auto montrerProprietes = [this] {
        if (auto *d = findChild<QDockWidget *>("dock_proprietes")) {
            d->show();
            d->raise();
        }
    };
    connect(m_ligneTemps, &LigneTemps::selectionChangee, this, [this, montrerProprietes](int id) {
        m_proprietes->montrerClip(id);
        if (id)
            montrerProprietes();
    });
    connect(m_ligneTemps, &LigneTemps::transitionChangee, this, [this, montrerProprietes](int id) {
        m_proprietes->montrerTransition(id);
        if (id)
            montrerProprietes();
    });
    connect(m_ligneTemps, &LigneTemps::effetDepose, this, &Fenetre::appliquerEffet);
    connect(m_ligneTemps, &LigneTemps::dureeTransitionDemandee, this, &Fenetre::taperDureeTransition);
    connect(m_ligneTemps, &LigneTemps::clipOuvert, this, &Fenetre::reglerTitreMotion, Qt::QueuedConnection);
    connect(m_proprietes, &ProprietesClip::titreMotionDemande, this, &Fenetre::reglerTitreMotion);
    connect(m_ligneTemps, &LigneTemps::transitionDeposee, this,
            [this](int gauche, int droite, const QString &genre) {
                const int id = m_moteur->ajouterTransition(gauche, droite, genre, dureeNouvelleTransition());
                if (id)
                    m_ligneTemps->choisirTransition(id);
            });
    connect(m_moteur, &Moteur::montageChange, this, &Fenetre::majEdition);
    // images du montage dans TRANSITIONS et EFFETS (si choisi) : après un court repos, jamais pendant la lecture
    m_minuterieVignettes.setSingleShot(true);
    m_minuterieVignettes.setInterval(400);
    connect(&m_minuterieVignettes, &QTimer::timeout, this, &Fenetre::majVignettesPanneaux);
    const auto relancer = [this] {
        if (vignettes_panneaux::mesImages())
            m_minuterieVignettes.start();
    };
    connect(m_moteur, &Moteur::montageChange, this, relancer);
    connect(m_moteur, &Moteur::imagePrete, this, relancer);
    connect(m_moteur, &Moteur::lectureChangee, this, relancer);
    connect(m_ligneTemps, &LigneTemps::selectionChangee, this, relancer);
    connect(&Vignettes::instance(), &Vignettes::pretes, this, relancer);
    for (QWidget *w : {static_cast<QWidget *>(m_transitions), static_cast<QWidget *>(m_panneauEffets)})
        if (auto *d = qobject_cast<QDockWidget *>(w->parentWidget()))
            connect(d, &QDockWidget::visibilityChanged, this, relancer);
    relancer();
    connect(m_ligneTemps, &LigneTemps::message, this, [this](const QString &t) { statusBar()->showMessage(t, 5000); });

    resizeDocks({findChild<QDockWidget *>("dock_medias"), findChild<QDockWidget *>("dock_proprietes")}, {360, 340},
                Qt::Horizontal);
    resizeDocks({findChild<QDockWidget *>("dock_ligne_temps")}, {240}, Qt::Vertical);
    creerMenuDispositions(affichage);
}

void Fenetre::choisirTheme(theme::Mode mode)
{
    m_mode = mode;
    QSettings().setValue("affichage/theme", theme::nomMode(mode));
    (mode == theme::Mode::Clair ? m_aThemeClair : mode == theme::Mode::Sombre ? m_aThemeSombre : m_aThemeAuto)
        ->setChecked(true);
    theme::appliquer(*qApp, mode);
    majIcones();
    update();
}

QWidget *Fenetre::creerBarreOutils()
{
    auto *barre = new QWidget(this);
    barre->setObjectName("barre_outils_pistes");
    auto *h = new QHBoxLayout(barre);
    const int marge = fontMetrics().height() / 4;
    h->setContentsMargins(marge * 2, marge, marge * 2, marge);
    h->setSpacing(marge);
    auto *nom = new QLabel(tr("Outil :"), barre);
    nom->setObjectName("discret");
    h->addWidget(nom);
    auto *groupe = new QActionGroup(this);
    groupe->setExclusive(true);
    struct Def {
        LigneTemps::Outil outil;
        QString icone, texte, aide;
        Qt::Key touche;
    };
    const QVector<Def> defs = {
        {LigneTemps::Outil::Selection, "fleche", tr("Sélection"), tr("Choisir, déplacer et rogner les clips"), Qt::Key_V},
        {LigneTemps::Outil::Rasoir, "rasoir", tr("Rasoir"), tr("Couper un clip là où on clique (Maj : toutes les pistes)"), Qt::Key_R},
        {LigneTemps::Outil::Decaler, "decaler", tr("Rogner et décaler"),
         tr("Rogner un clip par un bord : la suite de la piste avance ou recule, sans laisser de trou"), Qt::Key_D},
        {LigneTemps::Outil::Coupe, "coupe_roulante", tr("Déplacer une coupe"),
         tr("Glisser la coupe entre deux clips qui se touchent : l'un s'allonge, l'autre raccourcit"), Qt::Key_X},
        {LigneTemps::Outil::Contenu, "contenu", tr("Glisser le contenu"),
         tr("Le clip reste à sa place et garde sa durée ; on y voit un autre passage du fichier"), Qt::Key_G},
        {LigneTemps::Outil::Suite, "suite", tr("Tout ce qui suit"),
         tr("Déplacer d'un coup tout ce qui commence après le clic, pour faire de la place (Maj : une seule piste)"), Qt::Key_A},
        {LigneTemps::Outil::Texte, "texte", tr("Texte"), tr("Cliquer sur la ligne de temps pour y poser un titre"), Qt::Key_T},
    };
    QMenu *menuOutils = nullptr;
    for (QAction *a : menuBar()->actions())
        if (a->menu() && a->text() == tr("&Édition")) {
            a->menu()->addSeparator();
            menuOutils = a->menu()->addMenu(tr("Outil de la souris"));
        }
    for (const Def &d : defs) {
        auto *a = new QAction(icones::icone(d.icone), d.texte, this);
        a->setCheckable(true);
        a->setChecked(d.outil == LigneTemps::Outil::Selection);
        a->setShortcut(QKeySequence(d.touche));
        a->setToolTip(QStringLiteral("%1 (%2)\n%3").arg(d.texte, QKeySequence(d.touche).toString(QKeySequence::NativeText), d.aide));
        groupe->addAction(a);
        addAction(a); // le raccourci marche partout dans la fenêtre
        connect(a, &QAction::triggered, this, [this, o = d.outil] { m_ligneTemps->setOutil(o); });
        m_outils << qMakePair(a, d.icone);
        if (menuOutils)
            menuOutils->addAction(a);
        auto *b = new QToolButton(barre);
        b->setDefaultAction(a);
        b->setAutoRaise(true);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        const int c = fontMetrics().height() * 6 / 5;
        b->setIconSize(QSize(c, c));
        h->addWidget(b);
        if (d.outil == LigneTemps::Outil::Selection) { // séparation : la sélection, puis les outils de montage
            auto *trait = new QFrame(barre);
            trait->setFrameShape(QFrame::VLine);
            trait->setObjectName("discret");
            h->addWidget(trait);
        }
    }
    connect(m_ligneTemps, &LigneTemps::outilChange, this, [this](LigneTemps::Outil o) {
        const int k = int(o);
        if (k >= 0 && k < m_outils.size())
            m_outils[k].first->setChecked(true);
    });
    h->addStretch();
    return barre;
}

void Fenetre::majIcones()
{
    for (const auto &o : std::as_const(m_outils))
        o.first->setIcon(icones::icone(o.second));
    m_aImporter->setIcon(icones::icone("importer"));
    m_aOuvrir->setIcon(icones::icone("ouvrir"));
    m_aEnregistrer->setIcon(icones::icone("enregistrer"));
    m_aExporter->setIcon(icones::icone("exporter"));
    m_panneauExports->majIcones();
    icones::poserSurCommandes(this); // icônes des commandes dans les couleurs du thème
    if (m_barre && !m_barreDefaut.isEmpty())
        remplirBarre();
    m_aZoomPlus->setIcon(icones::icone("zoom_plus"));
    m_aZoomMoins->setIcon(icones::icone("zoom_moins"));
    m_aAjuster->setIcon(icones::icone("ajuster"));
    m_aAnnuler->setIcon(icones::icone("annuler"));
    m_aRetablir->setIcon(icones::icone("retablir"));
    m_aCouper->setIcon(icones::icone("couper"));
    m_aSupprimer->setIcon(icones::icone("supprimer"));
    m_aMagnetisme->setIcon(icones::icone("aimant"));
    m_aTitre->setIcon(icones::icone("titre"));
    m_aTransition->setIcon(icones::icone("transition"));
    m_aPisteVideo->setIcon(icones::icone("ajouter"));
    m_aPisteAudio->setIcon(icones::icone("ajouter"));
    m_aLecture->setIcon(icones::icone("lecture"));
    m_aBasculerTheme->setIcon(icones::icone(theme::courantes().sombre ? "soleil" : "lune"));
    m_moniteur->majIcones();
    m_medias->majIcones();
    m_panneauProjet->majIcones();
    for (auto *t : findChildren<TitrePanneau *>())
        t->majIcones();
    m_ligneTemps->update();
}

void Fenetre::ajouterTitre(const QString &modele)
{
    m_moteur->pause();
    Titre titre = titres::parDefaut(modele);
    if (titre.estClip()) { // bandeau artiste et titre : demander l'artiste, le titre et l'année
        QString nom;
        for (const ClipPose &c : m_moteur->clips()) // vidéo sous la tête de lecture : son nom remplit les champs
            if (!c.estTitre && c.debut <= m_moteur->position() && m_moteur->position() <= c.fin())
                nom = QFileInfo(c.chemin).completeBaseName();
        DialogueBandeau d(nom, m_moteur->tailleImage(), this);
        if (d.exec() != QDialog::Accepted)
            return;
        titre = d.titre();
    }
    const int id = m_moteur->ajouterTitre(titre, m_moteur->position(), m_ligneTemps->pisteChoisie());
    if (!id)
        return;
    m_ligneTemps->choisir(id);
    if (titre.estClip())
        statusBar()->showMessage(tr("Bandeau ajouté sur la piste %1 ; ses réglages sont dans le panneau PROPRIÉTÉS.").arg(m_moteur->piste(m_moteur->clip(id).piste).nom), 6000);
    else
        statusBar()->showMessage(tr("Titre ajouté sur la piste %1 : écrivez le texte dans le panneau PROPRIÉTÉS.").arg(m_moteur->piste(m_moteur->clip(id).piste).nom), 6000);
}

void Fenetre::capturer()
{
    m_moteur->pause();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const capture::Appareils a = capture::lister();
    QApplication::restoreOverrideCursor();
    DialogueCapture d(a, this);
    if (d.exec() != QDialog::Accepted)
        return;
    const capture::Choix c = d.choix();
    auto *barre = new BarreCapture(c, QDir(dossiers::projets()).filePath(tr("Captures")), nullptr);
    const bool reduire = c.cacher && !c.ecran.isEmpty();
    const bool zoom = c.zoomSouris && !c.ecran.isEmpty();
    connect(barre, &BarreCapture::fini, this, [this, reduire, zoom](const QString &ecran, const QString &webcam, const QString &erreur) {
        if (reduire)
            showNormal();
        raise();
        activateWindow();
        if (!erreur.isEmpty())
            QMessageBox::warning(this, tr("Capture"), erreur);
        poserCapture(ecran, webcam, zoom);
    });
    if (reduire)
        showMinimized();
    barre->demarrer();
}

void Fenetre::poserCapture(const QString &ecran, const QString &webcam, bool zoomSouris)
{
    if (ecran.isEmpty() && webcam.isEmpty())
        return;
    const int debut = m_moteur->position();
    // une piste vidéo où rien n'est posé après la tête de lecture (la durée n'est connue qu'une fois posé), à partir
    // de V(depuis + 1) ; sinon une nouvelle, au-dessus
    auto pisteLibre = [this, debut](int depuis) {
        for (int r = depuis;; ++r) {
            const int p = m_moteur->pisteVideo(r);
            if (!p)
                return std::pair{m_moteur->ajouterPiste(true), r};
            bool libre = true;
            for (const ClipPose &c : m_moteur->clips())
                if (c.piste == p && c.fin() > debut)
                    libre = false;
            if (libre)
                return std::pair{p, r};
        }
    };
    m_moteur->commencerLot();
    int rang = 0, idEcran = 0, idCamera = 0;
    if (!ecran.isEmpty()) {
        const auto [p, r] = pisteLibre(0);
        idEcran = m_moteur->poser(ecran, debut, p);
        rang = r + 1;
        if (idEcran && zoomSouris && zoomsouris::disponible(ecran)) {
            const ClipPose c = m_moteur->clip(idEcran);
            const InfosMedia infos = m_moteur->analyser(ecran, QSize(16, 9));
            const auto k = zoomsouris::cles(ecran, infos.ips > 0 ? infos.ips : 30, c.dureeSource);
            if (!k.isEmpty())
                m_moteur->reglerEffets(idEcran, zoomsouris::appliquer(c.effets, k));
        }
    }
    if (!webcam.isEmpty()) {
        const auto [p, r] = pisteLibre(rang);
        idCamera = m_moteur->poser(webcam, debut, p);
        if (idCamera && idEcran) { // en petit dans le coin en bas à droite, par-dessus l'écran
            Effets e = m_moteur->clip(idCamera).effets;
            e.zoom = 28;
            e.x = 33;
            e.y = 33;
            m_moteur->reglerEffets(idCamera, e);
        }
    }
    m_moteur->finirLot(tr("Poser la capture"));
    QStringList fichiers;
    for (const QString &f : {ecran, webcam})
        if (!f.isEmpty())
            fichiers << f;
    m_medias->importer(fichiers);
    if (idEcran || idCamera)
        m_ligneTemps->choisir(idEcran ? idEcran : idCamera);
    statusBar()->showMessage(tr("Capture posée à la tête de lecture ; fichiers dans %1").arg(QFileInfo(fichiers.first()).absolutePath()), 10000);
}

void Fenetre::multicam()
{
    m_moteur->pause();
    // les vidéos de MÉDIAS et celles du montage (pas les images ni les sons seuls)
    static const QSet<QString> pasVideo = {"jpg", "jpeg", "png", "bmp", "tif", "tiff", "webp", "tga", "psd", "qoi",
                                           "mp3", "wav", "flac", "m4a", "aac", "ogg", "oga", "opus", "wma", "aif",
                                           "aiff", "ac3", "eac3", "dts", "mka", "alac", "ape", "wv", "pixtitre"};
    QStringList videos;
    for (const QString &c : m_medias->chemins())
        if (!videos.contains(c) && !pasVideo.contains(QFileInfo(c).suffix().toLower()))
            videos << c;
    for (const ClipPose &c : m_moteur->clipsDeplies())
        if (!c.chemin.isEmpty() && !videos.contains(c.chemin) && !pasVideo.contains(QFileInfo(c.chemin).suffix().toLower()))
            videos << c.chemin;
    if (videos.size() < 2) {
        QMessageBox::information(this, tr("Multicaméra"),
                                 tr("Importez d'abord dans MÉDIAS au moins deux vidéos du même moment (une par caméra)."));
        return;
    }
    DialogueMulticam d(videos, this);
    if (d.exec() != QDialog::Accepted)
        return;
    const QStringList fichiers = d.fichiers();
    if (fichiers.size() < 2)
        return;
    // le son de chaque prise (formes d'onde, gardées pour la suite)
    QProgressDialog attente(tr("Écoute du son des caméras…"), tr("Annuler"), 0, int(fichiers.size()), this);
    attente.setWindowModality(Qt::WindowModal);
    attente.setMinimumDuration(300);
    QVector<QByteArray> pics(fichiers.size());
    for (int k = 0; k < fichiers.size(); ++k) {
        attente.setValue(k);
        while (pics[k].isEmpty() && !Ondes::instance().impossible(fichiers[k])) {
            pics[k] = Ondes::instance().pics(fichiers[k]);
            if (pics[k].isEmpty())
                QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
            if (attente.wasCanceled())
                return;
        }
    }
    attente.setValue(int(fichiers.size()));
    // calage de chaque prise sur la première qui a du son
    int reference = -1;
    for (int k = 0; k < fichiers.size() && reference < 0; ++k)
        if (!pics[k].isEmpty())
            reference = k;
    QVector<int> departs(fichiers.size(), 0);
    QStringList doutes;
    for (int k = 0; k < fichiers.size(); ++k) {
        if (k == reference)
            continue;
        const multicam::Calage c = reference >= 0 ? multicam::caler(pics[reference], pics[k]) : multicam::Calage{};
        departs[k] = c.decalage;
        if (!c.sur())
            doutes << tr("caméra %1 (%2)").arg(k + 1).arg(QFileInfo(fichiers[k]).fileName());
    }
    const int resultat = m_moteur->poserMulticam(fichiers, departs, d.son(), m_moteur->position());
    if (!resultat) {
        QMessageBox::warning(this, tr("Multicaméra"), tr("Les prises n'ont pas pu être posées."));
        return;
    }
    if (!doutes.isEmpty())
        QMessageBox::information(this, tr("Multicaméra"),
                                 tr("Calage peu sûr pour : %1.\nLeur son ressemble trop peu à celui des autres (pas de son, "
                                    "ou trop de bruit). Vérifiez-les et déplacez-les à la main si besoin.").arg(doutes.join(QStringLiteral(", "))));
    if (!m_angles)
        m_angles = new PanneauAngles(m_moteur, this);
    m_angles->show();
    m_angles->raise();
    statusBar()->showMessage(tr("Multicaméra posée : lancez la lecture et appuyez sur 1 à %1 pour choisir la caméra montrée.")
                                 .arg(std::min<qsizetype>(9, fichiers.size())), 12000);
}

void Fenetre::formatMontage()
{
    m_moteur->pause();
    const QSize actuelle = m_moteur->tailleImage();
    const int base = std::max(720, std::min(actuelle.width(), actuelle.height())); // le petit côté est gardé
    struct Format {
        QString nom;
        int l, h;
    };
    const QVector<Format> formats = {
        {tr("Vertical 9:16 (TikTok, Reels, Shorts, stories)"), 9, 16}, {tr("Carré 1:1"), 1, 1},
        {tr("Portrait 4:5 (publication Instagram, Facebook)"), 4, 5},  {tr("Paysage 16:9 (YouTube, télévision)"), 16, 9}};
    QDialog d(this);
    d.setWindowTitle(tr("Format du montage"));
    auto *v = new QVBoxLayout(&d);
    v->addWidget(new QLabel(tr("Format actuel : %1 × %2").arg(actuelle.width()).arg(actuelle.height()), &d));
    auto *choix = new QComboBox(&d);
    for (const Format &f : formats) {
        const QSize t = f.l <= f.h ? QSize(base, base * f.h / f.l) : QSize(base * f.l / f.h, base);
        choix->addItem(QStringLiteral("%1 — %2 × %3").arg(f.nom).arg(t.width() / 2 * 2).arg(t.height() / 2 * 2), t);
    }
    v->addWidget(choix);
    auto *suivre = new QCheckBox(tr("Recadrer chaque clip sur son sujet (IA)"), &d);
    suivre->setChecked(true);
    v->addWidget(suivre);
    auto *note = new QLabel(tr("Chaque vidéo et chaque image remplit la nouvelle image ; le cadre suit les personnes "
                               "(ou ce qui bouge), immobile tant qu'elles restent au centre. Le résultat est fait "
                               "d'images clés sur la position, retouchables dans PROPRIÉTÉS. Les titres ne changent "
                               "pas. Pour revenir : rouvrir cette fenêtre et choisir l'ancien format."),
                            &d);
    note->setWordWrap(true);
    note->setObjectName("discret");
    v->addWidget(note);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    v->addWidget(boutons);
    d.resize(fontMetrics().averageCharWidth() * 70, d.sizeHint().height());
    if (d.exec() != QDialog::Accepted)
        return;
    const QSize taille = choix->currentData().toSize();
    m_moteur->changerFormat(taille);
    if (!suivre->isChecked()) {
        statusBar()->showMessage(tr("Montage en %1 × %2.").arg(taille.width()).arg(taille.height()), 8000);
        return;
    }
    // clips d'image : vidéos et photos (pas les titres ni les sons)
    QVector<ClipPose> clips;
    QStringList fichiers;
    for (const ClipPose &c : m_moteur->clips())
        if (!c.estSon && !c.estTitre && !c.chemin.isEmpty()) {
            clips << c;
            if (!fichiers.contains(c.chemin))
                fichiers << c.chemin;
        }
    QProgressDialog attente(tr("Recherche du sujet dans les clips…"), tr("Annuler"), 0, 100 * int(fichiers.size()), this);
    attente.setWindowTitle(tr("Recadrage automatique"));
    attente.setWindowModality(Qt::WindowModal);
    attente.setMinimumDuration(300);
    QString erreur;
    for (int i = 0; i < fichiers.size(); ++i) {
        attente.setLabelText(tr("Recherche du sujet : %1 (%2 / %3)")
                                 .arg(QFileInfo(fichiers[i]).fileName()).arg(i + 1).arg(fichiers.size()));
        const bool ok = recadrageauto::analyser(fichiers[i], &erreur, [&](int pc) {
            if (pc >= 0)
                attente.setValue(100 * i + pc);
            QCoreApplication::processEvents();
            return !attente.wasCanceled();
        });
        if (attente.wasCanceled())
            return;
        if (!ok)
            break;
    }
    attente.close();
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const double rm = double(taille.width()) / taille.height();
    int faits = 0;
    m_moteur->commencerLot();
    for (const ClipPose &c : std::as_const(clips)) {
        const QSizeF t = m_moteur->tailleAffichee(c.chemin);
        if (t.isEmpty())
            continue;
        const double rs = t.width() / t.height();
        const double k = m_moteur->facteurCadrage(QStringLiteral("remplir"), c.chemin);
        const Effets e = recadrageauto::recadrer(c.effets, recadrageauto::lire(c.chemin), c, ips, k, rs > rm);
        if (m_moteur->reglerEffets(c.id, e))
            ++faits;
    }
    m_moteur->finirLot(tr("Recadrage automatique"));
    if (!erreur.isEmpty())
        QMessageBox::warning(this, tr("Recadrage automatique"), erreur);
    statusBar()->showMessage(tr("Montage en %1 × %2 ; %n clip(s) recadré(s) sur leur sujet.", nullptr, faits)
                                 .arg(taille.width()).arg(taille.height()), 10000);
}

void Fenetre::couperAuxPlans(int id)
{
    const ClipPose c = m_moteur->clip(id);
    if (c.id != id || c.estSon || c.estTitre || c.estImage || c.chemin.isEmpty())
        return;
    m_moteur->pause();
    QProgressDialog attente(tr("Recherche des changements de plan…"), tr("Annuler"), 0, 100, this);
    attente.setWindowTitle(tr("Couper aux changements de plan"));
    attente.setWindowModality(Qt::WindowModal);
    attente.setMinimumDuration(300);
    QString erreur;
    // même analyse que le recadrage automatique (gardée : la deuxième fois, c'est immédiat)
    const bool ok = recadrageauto::analyser(c.chemin, &erreur, [&](int pc) {
        if (pc >= 0)
            attente.setValue(pc);
        QCoreApplication::processEvents();
        return !attente.wasCanceled();
    });
    attente.close();
    if (attente.wasCanceled())
        return;
    if (!ok) {
        QMessageBox::warning(this, tr("Couper aux changements de plan"), erreur);
        return;
    }
    // temps du fichier -> image de la ligne de temps
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    QVector<int> coupes;
    for (const recadrageauto::Point &p : recadrageauto::lire(c.chemin)) {
        if (!p.coupe)
            continue;
        // image du clip (vitesse comprise) qui montre ce temps du fichier
        for (int k = 1; k < c.duree(); ++k)
            if (c.imageFichier(c.entree + k) / ips >= p.t - 1e-6) {
                coupes << c.debut + k;
                break;
            }
    }
    std::sort(coupes.begin(), coupes.end());
    coupes.erase(std::unique(coupes.begin(), coupes.end()), coupes.end());
    if (coupes.isEmpty()) {
        statusBar()->showMessage(tr("Aucun changement de plan trouvé dans ce clip."), 8000);
        return;
    }
    m_moteur->commencerLot();
    int faites = 0;
    // de la fin vers le début : chaque coupe laisse le morceau de gauche avec le même identifiant
    for (int i = int(coupes.size()) - 1; i >= 0; --i)
        faites += m_moteur->couperA(coupes[i], id) ? 1 : 0;
    m_moteur->finirLot(tr("Couper aux changements de plan"));
    statusBar()->showMessage(tr("%n coupe(s) aux changements de plan.", nullptr, faites), 8000);
}

void Fenetre::enregistrerVoixOff()
{
    m_moteur->pause();
    DialogueVoixOff d(m_moteur, QDir(dossiers::projets()).filePath(tr("Voix off")), this);
    if (d.exec() != QDialog::Accepted || d.fichier().isEmpty())
        return;
    const int debut = d.debut();
    const int fin = debut + std::max(1, int(std::ceil(d.secondes() * (m_moteur->ips() > 0 ? m_moteur->ips() : 25))));
    // une piste de son où rien ne gêne, sinon une nouvelle
    int piste = 0;
    for (const PisteInfo &p : m_moteur->pistes()) {
        if (p.video || piste)
            continue;
        bool libre = true;
        for (const ClipPose &c : m_moteur->clips())
            if (c.piste == p.id && c.debut < fin && c.fin() > debut)
                libre = false;
        if (libre)
            piste = p.id;
    }
    if (!piste)
        piste = m_moteur->ajouterPiste(false);
    const int id = m_moteur->poser(d.fichier(), debut, piste);
    if (!id) {
        QMessageBox::warning(this, tr("Voix off"), tr("La voix enregistrée n'a pas pu être posée (%1).").arg(d.fichier()));
        return;
    }
    m_medias->importer({d.fichier()});
    m_ligneTemps->choisir(id);
    statusBar()->showMessage(tr("Voix off posée sur la piste %1 ; fichier : %2").arg(m_moteur->piste(piste).nom, d.fichier()), 8000);
}

void Fenetre::choisirModeleTitre()
{
    m_moteur->pause();
    QString nom;
    for (const ClipPose &c : m_moteur->clips()) // vidéo sous la tête de lecture : son nom remplit l'artiste et le titre
        if (!c.estTitre && c.debut <= m_moteur->position() && m_moteur->position() <= c.fin())
            nom = QFileInfo(c.chemin).completeBaseName();
    DialogueModeles d(nom, m_moteur->tailleImage(), m_moteur->ips(), this);
    if (d.exec() != QDialog::Accepted)
        return;
    const int id = m_moteur->ajouterTitre(d.titre(), m_moteur->position(), m_ligneTemps->pisteChoisie());
    if (!id)
        return;
    m_ligneTemps->choisir(id);
    statusBar()->showMessage(tr("Titre ajouté sur la piste %1 ; ses réglages sont dans le panneau PROPRIÉTÉS.").arg(m_moteur->piste(m_moteur->clip(id).piste).nom), 6000);
}

// Titres de Pixane Motion : les modèles (dossier commun de la Suite), en vignettes ; celui choisi est réglé (textes, logo,
// couleurs, aperçu), calculé par Pixane Motion et posé à la tête de lecture.
void Fenetre::choisirTitreMotion()
{
    m_moteur->pause();
    QDialog d(this);
    d.setWindowTitle(tr("Titres de Pixane Motion"));
    auto *v = new QVBoxLayout(&d);
    auto *liste = new QListWidget;
    liste->setViewMode(QListView::IconMode);
    liste->setResizeMode(QListView::Adjust);
    liste->setMovement(QListView::Static);
    const int l = fontMetrics().horizontalAdvance(QLatin1Char('M')) * 14;
    liste->setIconSize(QSize(l, l * 9 / 16));
    liste->setGridSize(QSize(l + 16, l * 9 / 16 + fontMetrics().height() * 2 + 8));
    liste->setWordWrap(true);
    liste->setMinimumSize(l * 3 + 60, l + 40);
    auto *aide = new QLabel;
    aide->setWordWrap(true);
    auto remplir = [liste, aide](const QString &choisi) {
        liste->clear();
        for (const QString &f : projets_motion::modeles()) {
            auto *it = new QListWidgetItem(QIcon(projets_motion::vignette(f)), QFileInfo(f).completeBaseName(), liste);
            it->setData(Qt::UserRole, f);
            it->setToolTip(QDir::toNativeSeparators(f));
            if (f == choisi)
                liste->setCurrentItem(it);
        }
        aide->setText(liste->count() ? tr("Double-cliquez sur un titre pour le régler et le poser à la tête de lecture.")
                                     : tr("Aucun titre pour l'instant. « Ajouter un modèle… » prend un fichier .pixmot reçu ou "
                                          "téléchargé ; dans Pixane Motion : Fichier > Enregistrer comme modèle de titre pour "
                                          "Pixane Video."));
    };
    remplir({});
    v->addWidget(aide);
    v->addWidget(liste, 1);
    auto *gestion = new QHBoxLayout;
    auto *ajouter = new QPushButton(tr("Ajouter un modèle…"));
    auto *copie = new QPushButton(tr("Enregistrer une copie…"));
    copie->setToolTip(tr("Un seul fichier, avec ses images dedans : à donner à quelqu'un ou à garder"));
    auto *enlever = new QPushButton(tr("Enlever"));
    for (auto *b : {ajouter, copie, enlever})
        gestion->addWidget(b);
    gestion->addStretch();
    v->addLayout(gestion);
    auto *boutons = new QDialogButtonBox;
    QPushButton *poser = boutons->addButton(tr("Régler et poser…"), QDialogButtonBox::AcceptRole);
    QPushButton *dossier = boutons->addButton(tr("Ouvrir le dossier"), QDialogButtonBox::ActionRole);
    boutons->addButton(QDialogButtonBox::Close);
    v->addWidget(boutons);
    auto maj = [liste, poser, copie, enlever] {
        for (auto *b : {poser, copie, enlever})
            b->setEnabled(liste->currentItem());
    };
    maj();
    connect(liste, &QListWidget::currentItemChanged, &d, maj);
    connect(liste, &QListWidget::itemDoubleClicked, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(dossier, &QPushButton::clicked, &d, [] {
        QDir().mkpath(projets_motion::dossierModeles());
        QDesktopServices::openUrl(QUrl::fromLocalFile(projets_motion::dossierModeles()));
    });
    connect(ajouter, &QPushButton::clicked, &d, [&d, remplir] {
        const QString f = QFileDialog::getOpenFileName(&d, tr("Ajouter un modèle de titre"), QString(), tr("Modèles Pixane Motion (*.pixmot)"));
        if (f.isEmpty())
            return;
        const QString cible = QDir(projets_motion::dossierModeles()).filePath(QFileInfo(f).fileName());
        if (QFileInfo::exists(cible) && QFileInfo(cible) != QFileInfo(f)
            && QMessageBox::question(&d, tr("Ajouter un modèle de titre"), tr("« %1 » existe déjà. Le remplacer ?").arg(QFileInfo(f).completeBaseName()))
                   != QMessageBox::Yes)
            return;
        const QString n = projets_motion::ajouterModele(f);
        if (n.isEmpty())
            QMessageBox::warning(&d, tr("Ajouter un modèle de titre"), tr("Ce fichier n'est pas un projet Pixane Motion, ou il ne se lit pas."));
        else
            remplir(n);
    });
    connect(copie, &QPushButton::clicked, &d, [&d, liste] {
        const QString f = liste->currentItem()->data(Qt::UserRole).toString();
        const QString n = QFileDialog::getSaveFileName(&d, tr("Enregistrer une copie"), QFileInfo(f).fileName(), tr("Modèles Pixane Motion (*.pixmot)"));
        if (n.isEmpty() || QFileInfo(n) == QFileInfo(f))
            return;
        QFile s(f);
        QSaveFile c(n);
        if (!s.open(QIODevice::ReadOnly) || !c.open(QIODevice::WriteOnly) || c.write(s.readAll()) != s.size() || !c.commit())
            QMessageBox::warning(&d, tr("Enregistrer une copie"), tr("Impossible d'écrire « %1 ».").arg(QDir::toNativeSeparators(n)));
    });
    connect(enlever, &QPushButton::clicked, &d, [&d, liste, remplir] {
        const QString f = liste->currentItem()->data(Qt::UserRole).toString();
        if (QMessageBox::question(&d, tr("Enlever le modèle"),
                                  tr("Enlever « %1 » de cet ordinateur ? Les titres déjà posés restent dans les montages, mais ne "
                                     "pourront plus être modifiés.").arg(QFileInfo(f).completeBaseName()))
                == QMessageBox::Yes
            && projets_motion::enleverModele(f))
            remplir({});
    });
    // essai : PIXANE_TITRES_MOTION=<png> : image de la fenêtre, puis le premier titre posé (sans ses réglages)
    const QString essai = qEnvironmentVariable("PIXANE_TITRES_MOTION");
    if (!essai.isEmpty())
        QTimer::singleShot(800, &d, [&d, liste, essai] {
            liste->setCurrentRow(0);
            d.grab().save(essai);
            d.accept();
        });
    if (d.exec() != QDialog::Accepted || !liste->currentItem())
        return;
    const QString pixmot = liste->currentItem()->data(Qt::UserRole).toString();
    QString nom;
    for (const ClipPose &c : m_moteur->clips()) // vidéo sous la tête de lecture : son nom remplit l'artiste, le titre, l'année
        if (!c.estTitre && projets_motion::source(c.chemin).isEmpty() && c.debut <= m_moteur->position() && m_moteur->position() <= c.fin())
            nom = QFileInfo(c.chemin).completeBaseName();
    projets_motion::Choix choix = projets_motion::choixNeuf(pixmot, nom);
    if (essai.isEmpty()) {
        DialogueTitreMotion reglages(pixmot, choix, true, this);
        if (reglages.exec() != QDialog::Accepted)
            return;
        choix = reglages.choix();
    }
    const QString f = projets_motion::calculer(pixmot, this, m_medias->aLaTaille(pixmot, choix));
    if (f.isEmpty())
        return;
    m_medias->importer({f});
    // piste : celle choisie si c'est une piste vidéo, sinon V2 ; on monte jusqu'à une piste libre à cet endroit (le titre
    // ne recouvre pas un clip déjà posé) ; aucune : la plus haute
    const int debut = m_moteur->position();
    const int fin = debut + std::max(1, int(std::lround((choix.duree > 0 ? choix.duree : projets_motion::reglables(pixmot).duree) * m_moteur->ips())));
    QVector<int> video;
    for (int r = 0; m_moteur->pisteVideo(r); ++r)
        video << m_moteur->pisteVideo(r);
    int depart = video.indexOf(m_ligneTemps->pisteChoisie());
    if (depart < 0)
        depart = std::min<int>(1, int(video.size()) - 1);
    int piste = video.value(int(video.size()) - 1);
    for (int k = std::max(0, depart); k < video.size(); ++k) {
        bool libre = !m_moteur->pisteVerrouillee(video[k]);
        for (const ClipPose &c : m_moteur->clips())
            libre = libre && !(c.piste == video[k] && c.debut < fin && c.fin() > debut);
        if (libre) {
            piste = video[k];
            break;
        }
    }
    poserMedia(f, debut, piste);
    statusBar()->showMessage(tr("Titre de Pixane Motion posé. Pour changer ses textes et ses couleurs : double-clic sur lui."), 8000);
}

void Fenetre::reglerTitreMotion(int id)
{
    const QString chemin = m_moteur->clip(id).chemin, motion = projets_motion::source(chemin);
    if (!m_moteur->clip(id).motion.vide()) { // clip vidéo modifié dans Pixane Motion : son projet s'ouvre
        modifierDansMotion(id);
        return;
    }
    if (motion.isEmpty())
        return;
    m_moteur->pause();
    if (!QFileInfo::exists(motion))
        statusBar()->showMessage(tr("Le modèle de ce titre n'est plus sur cet ordinateur."), 6000);
    else
        m_medias->reglerMotion(chemin, motion, id);
}

void Fenetre::appliquerEffet(int clip, const QString &effet, bool debut)
{
    if (!clip || effet.isEmpty()) {
        statusBar()->showMessage(tr("Choisissez d'abord un clip sur la ligne de temps (ou glissez l'effet dessus)."), 6000);
        return;
    }
    const ClipPose c = m_moteur->clip(clip);
    if (effet.startsWith(QLatin1String(transitions::PREFIXE_SON))) {
        // transition du son : sur le clip de son (le clip visé ou son son lié) ; une coupe avec un autre son au
        // même bord : fondu croisé ; sinon fondu de fin (ou de début) avec la forme choisie
        const int courbe = effet.mid(int(std::strlen(transitions::PREFIXE_SON))).toInt();
        const int r = m_moteur->poserTransitionSon(clip, courbe, debut);
        if (!r) {
            statusBar()->showMessage(tr("Cette transition du son se pose sur un clip qui a du son."), 6000);
            return;
        }
        if (r > 0) {
            m_ligneTemps->choisirTransition(r);
            return;
        }
        m_ligneTemps->choisir(-r);
        if (auto *d = findChild<QDockWidget *>("dock_proprietes")) {
            d->show();
            d->raise();
        }
        return;
    }
    const bool fondu = effet.startsWith(QLatin1String(PanneauEffets::PREFIXE_FONDU));
    const bool son = !fondu && effets::estSon(effet.toStdString());
    // clip qui reçoit l'effet : le clip visé, ou son clip lié du bon genre (image <-> son)
    int cible = 0;
    const bool veutSon = son;
    if (c.estSon == veutSon && !(c.estTitre && !fondu))
        cible = clip;
    else
        for (int l : m_moteur->lies(clip))
            if (m_moteur->clip(l).estSon == veutSon && !m_moteur->clip(l).estTitre)
                cible = l;
    if (fondu && c.estTitre)
        cible = clip;
    if (!cible) {
        statusBar()->showMessage(son ? tr("Cet effet du son se pose sur un clip de son (piste A).")
                                     : fondu ? tr("Ce fondu se pose sur un clip vidéo, une image ou un titre.")
                                             : tr("Cet effet de l'image se pose sur un clip vidéo ou une image."),
                                 6000);
        return;
    }
    const ClipPose t = m_moteur->clip(cible);
    if (fondu) {
        Fondu f = debut ? t.ouverture : t.fermeture;
        f.genre = effet.mid(int(std::strlen(PanneauEffets::PREFIXE_FONDU)));
        if (f.duree <= 0)
            f.duree = std::max(1, int(std::lround(m_moteur->ips())));
        f.duree = std::min(f.duree, std::max(1, t.duree() / 2));
        m_moteur->reglerFondu(cible, debut, f);
    } else {
        Effets e = t.effets;
        EffetAjoute a;
        a.id = effet;
        for (double x : effets::valeursParDefaut(effet.toStdString()))
            a.valeurs << x;
        e.pile << a;
        m_moteur->reglerEffets(cible, e);
    }
    m_ligneTemps->choisir(cible);
    if (auto *d = findChild<QDockWidget *>("dock_proprietes")) {
        d->show();
        d->raise();
    }
}

void Fenetre::couleursSousTitres()
{
    if (m_moteur->pistesSousTitres().isEmpty()) {
        QMessageBox::information(this, tr("Couleurs des sous-titres"),
                                 tr("Le montage n'a pas encore de sous-titres (Sous-titres > Sous-titres automatiques…)."));
        return;
    }
    // piste du sous-titre choisi, sinon toutes
    const ClipPose choisi = m_moteur->clip(m_ligneTemps->selection());
    const int piste = choisi.estTitre && choisi.titre.modele == QLatin1String("legende") ? choisi.piste : 0;
    Titre style = m_moteur->styleSousTitres();
    if (piste)
        style = choisi.titre;
    QDialog d(this);
    d.setWindowTitle(tr("Couleurs des sous-titres"));
    auto *v = new QVBoxLayout(&d);
    auto *note = new QLabel(piste ? tr("Tous les sous-titres de la piste %1.").arg(m_moteur->piste(piste).nom)
                                  : tr("Tous les sous-titres du montage."),
                            &d);
    note->setObjectName("discret");
    v->addWidget(note);
    auto *f = new QFormLayout;
    auto *texte = new BoutonCouleur(style.couleur, &d);
    auto *contour = new BoutonCouleur(style.couleurContour, &d);
    auto *chantee = new BoutonCouleur(style.couleurChantee, &d);
    f->addRow(tr("Texte"), texte);
    f->addRow(tr("Contour"), contour);
    f->addRow(tr("Mots dits (karaoké)"), chantee);
    v->addLayout(f);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    v->addWidget(boutons);
    if (d.exec() != QDialog::Accepted)
        return;
    const int n = m_moteur->reglerCouleursSousTitres(piste, texte->couleur(), contour->couleur(), chantee->couleur());
    statusBar()->showMessage(tr("%n sous-titre(s) changé(s).", nullptr, n), 5000);
}

// TRANSITIONS : les deux clips de la coupe la plus proche de la tête de lecture ; EFFETS : le clip choisi. Les images
// viennent des vignettes de la ligne de temps, déjà calculées : rien à relire dans les fichiers.
void Fenetre::majVignettesPanneaux()
{
    const bool mes = vignettes_panneaux::mesImages();
    if (mes && m_moteur->enLecture())
        return;
    QString cle;
    QImage avant, apres, effet;
    if (mes) {
        auto image = [&](int id, int position) {
            const ClipPose c = m_moteur->clip(id);
            if (!id || c.chemin.isEmpty() || c.estSon || c.estTitre)
                return QImage();
            const Vignettes::Bande b = Vignettes::instance().bande(c.chemin, c.estImage);
            if (!b.valide())
                return QImage(); // en calcul : « pretes » rappellera
            const int k = std::clamp(position - c.debut, 0, std::max(0, c.duree() - 1));
            const double s = c.imageFichier(c.entree + k) / m_moteur->ips();
            cle += QStringLiteral("%1@%2|").arg(c.chemin).arg(b.pas > 0 ? int(std::lround(s / b.pas)) : 0);
            return b.a(s);
        };
        int gauche = 0, droite = 0;
        if (m_moteur->coupePres(m_moteur->position(), -1, gauche, droite)) {
            avant = image(gauche, m_moteur->clip(gauche).fin() - 1);
            cle += QLatin1Char('/');
            apres = image(droite, m_moteur->clip(droite).debut);
        }
        cle += QLatin1Char('#');
        int choisi = m_ligneTemps->selection();
        if (choisi && m_moteur->clip(choisi).estSon)
            for (int l : m_moteur->lies(choisi))
                if (!m_moteur->clip(l).estSon)
                    choisi = l;
        effet = image(choisi, m_moteur->position());
    }
    const QString cleT = cle.section(QLatin1Char('#'), 0, 0), cleE = cle.section(QLatin1Char('#'), 1);
    if (cleT != m_cleVignettes.section(QLatin1Char('#'), 0, 0))
        m_transitions->montrer(avant, apres);
    if (cleE != m_cleVignettes.section(QLatin1Char('#'), 1))
        m_panneauEffets->montrer(effet);
    m_cleVignettes = cle;
}

void Fenetre::poserTransition(const QString &genre)
{
    if (genre.startsWith(QLatin1String(transitions::PREFIXE_SON))) { // transition du son : fin du clip choisi
        appliquerEffet(m_ligneTemps->selection(), genre, false);
        return;
    }
    int gauche = 0, droite = 0;
    if (!m_moteur->coupePres(m_moteur->position(), -1, gauche, droite)) {
        QMessageBox::information(this, tr("Transition"),
                                 tr("Il faut deux clips qui se touchent sur la même piste (par exemple après avoir "
                                    "coupé un clip avec Ctrl+K)."));
        return;
    }
    const int id = m_moteur->ajouterTransition(gauche, droite, genre, dureeNouvelleTransition());
    if (id)
        m_ligneTemps->choisirTransition(id);
}

void Fenetre::supprimerChoix()
{
    if (m_ligneTemps->transitionChoisie())
        m_moteur->supprimerTransition(m_ligneTemps->transitionChoisie());
    else if (m_ligneTemps->selection())
        supprimerClips(m_ligneTemps->selectionMultiple(), false);
}

bool Fenetre::supprimerClips(const QVector<int> &ids, bool refermer, int *reste)
{
    if (ids.size() <= 1)
        return !ids.isEmpty() && m_moteur->supprimer(ids.first(), refermer, reste);
    // plusieurs clips choisis : une seule étape d'annulation ; les plus à droite d'abord (refermer l'espace d'un
    // clip ne déplace pas les suivants à supprimer)
    QVector<ClipPose> clips;
    for (int id : ids)
        clips << m_moteur->clip(id);
    std::sort(clips.begin(), clips.end(), [](const ClipPose &a, const ClipPose &b) { return a.debut > b.debut; });
    m_moteur->commencerLot();
    bool fait = false;
    int total = 0;
    for (const ClipPose &c : std::as_const(clips)) {
        int r = 0;
        if (m_moteur->supprimer(c.id, refermer, &r)) // un clip lié déjà supprimé avec son partenaire : refusé
            fait = true;
        total += r;
    }
    m_moteur->finirLot(fait ? tr("Supprimer des clips") : QString());
    if (reste)
        *reste = total;
    return fait;
}

void Fenetre::ajouterALaLigneDeTemps(const QStringList &chemins)
{
    QString deja; // une seule question pour tous les fichiers posés ensemble
    for (const QString &chemin : chemins) {
        QString cle;
        if (!cadrage::pour(*m_moteur, chemin, this, cle, &deja))
            return;
        if (!m_moteur->ajouterALaFin(chemin, cle))
            QMessageBox::warning(this, tr("Ligne de temps"), tr("Impossible de lire ce fichier :\n%1").arg(chemin));
    }
}

void Fenetre::poserMedia(const QString &chemin, int debut, int piste)
{
    QString cle;
    if (!cadrage::pour(*m_moteur, chemin, this, cle))
        return;
    if (const int id = m_moteur->poser(chemin, debut, piste, cle))
        m_ligneTemps->choisir(id);
    else
        statusBar()->showMessage(tr("Impossible de lire ce fichier."), 5000);
}

void Fenetre::poserFichiers(const QStringList &deposes, int debut, int piste)
{
    activateWindow(); // le glissement venait d'une autre fenêtre
    const QStringList fichiers = autres_logiciels::trier(this, deposes);
    if (fichiers.isEmpty())
        return;
    m_medias->importer(fichiers);
    const QStringList presents = m_medias->chemins();
    int videoA = debut, sonA = debut, premier = 0, refuses = 0;
    QString deja; // une seule question pour tous les fichiers posés ensemble
    m_moteur->commencerLot();
    for (const QString &f : fichiers) {
        QString chemin = f;
        if (projets_motion::estProjet(f)) { // MÉDIAS contient la vidéo calculée
            chemin.clear();
            for (const QString &p : presents)
                if (QFileInfo(projets_motion::source(p)) == QFileInfo(f))
                    chemin = p;
        }
        const InfosMedia i = m_medias->infos(chemin);
        if (!i.valide) {
            ++refuses;
            continue;
        }
        QString cle;
        if (!cadrage::pour(*m_moteur, chemin, this, cle, &deja))
            break;
        // l'un après l'autre ; un son parmi des vidéos va sur la piste audio de même rang (et l'inverse)
        const bool son = i.genre == QLatin1String("son");
        const int id = m_moteur->poser(chemin, son ? sonA : videoA, m_ligneTemps->pisteMemeGenre(piste, !son), cle);
        if (!id) {
            ++refuses;
            continue;
        }
        const int fin = m_moteur->clip(id).fin();
        if (son)
            sonA = fin;
        else
            videoA = fin;
        if (!son && !i.codecAudio.isEmpty()) // le son d'une vidéo occupe aussi la piste audio
            sonA = std::max(sonA, fin);
        if (!premier)
            premier = id;
    }
    m_moteur->finirLot(premier ? tr("Poser des fichiers") : QString());
    if (premier)
        m_ligneTemps->choisir(premier);
    if (refuses)
        statusBar()->showMessage(tr("%n fichier(s) impossible(s) à poser.", nullptr, refuses), 6000);
}

int Fenetre::essaiDepot(const QStringList &fichiers, const QString &image)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qUtf8Printable(quoi));
        erreurs += !ok;
    };
    // fichiers : vidéo avec son, image, son, vidéo d'une autre taille
    auto deposer = [&](const QStringList &l, QPointF p, Qt::DropActions actions, bool poser, Qt::DropAction *action = nullptr) {
        QMimeData m;
        QList<QUrl> u;
        for (const QString &f : l)
            u << QUrl::fromLocalFile(f);
        m.setUrls(u);
        QElapsedTimer t;
        t.start();
        QDragEnterEvent entree(p.toPoint(), actions, &m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(m_ligneTemps, &entree);
        std::printf("        entrée : %lld ms\n", t.elapsed());
        QDragMoveEvent bouge(p.toPoint(), actions, &m, Qt::LeftButton, Qt::NoModifier);
        bouge.ignore();
        QApplication::sendEvent(m_ligneTemps, &bouge);
        const bool accepte = entree.isAccepted() && bouge.isAccepted();
        if (poser) {
            QDropEvent lache(p, actions, &m, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(m_ligneTemps, &lache);
            if (action)
                *action = lache.dropAction();
            for (int i = 0; i < 20; ++i)
                QApplication::processEvents(QEventLoop::AllEvents, 20);
        } else if (image.isEmpty() || !accepte) {
            QDragLeaveEvent sort;
            QApplication::sendEvent(m_ligneTemps, &sort);
        }
        return accepte;
    };
    QSettings().setValue("montage/cadrage", QStringLiteral("ajuster"));
    const int v1 = m_moteur->pisteVideo(0), a1 = m_moteur->pisteAudio(0);
    const double bas = m_ligneTemps->height() - 30;
    verifier(!deposer({QCoreApplication::applicationFilePath()}, {400, 60}, Qt::CopyAction, false), QStringLiteral("un programme (.exe) est refusé"));
    Qt::DropAction action = Qt::IgnoreAction;
    // tout en bas, sous les pistes : la vidéo va quand même sur V1, son son sur A1 ; « déplacer » proposé par l'Explorateur
    verifier(deposer({fichiers[0]}, {260, bas}, Qt::MoveAction | Qt::CopyAction, true, &action), QStringLiteral("vidéo acceptée sous les pistes"));
    verifier(action == Qt::CopyAction, QStringLiteral("toujours une copie, jamais un déplacement du fichier"));
    auto clips = [&](int piste) { return m_moteur->clipsDe(piste); };
    verifier(clips(v1).size() == 1 && clips(a1).size() == 1, QStringLiteral("vidéo sur V1 et son sur A1"));
    verifier(m_medias->chemins() == QStringList{QFileInfo(fichiers[0]).absoluteFilePath()}, QStringLiteral("aussi dans MÉDIAS"));
    verifier(!clips(v1).isEmpty() && m_ligneTemps->groupeChoisi().contains(clips(v1).first().id), QStringLiteral("clip posé choisi"));
    m_moteur->annuler();
    verifier(clips(v1).isEmpty() && clips(a1).isEmpty(), QStringLiteral("Ctrl+Z : enlevé"));
    m_moteur->retablir();
    // son au-dessus d'une piste vidéo : va sur la piste audio
    const int n = int(clips(a1).size());
    m_ligneTemps->ajusterAuMontage();
    const QRectF r = m_ligneTemps->rectDuClip(clips(v1).first().id);
    deposer({fichiers[2]}, {r.right() + 40, r.center().y()}, Qt::CopyAction, true);
    verifier(int(clips(a1).size()) == n + 1 && clips(v1).size() == 1, QStringLiteral("son lâché sur V1 : posé sur A1"));
    m_moteur->annuler();
    // plusieurs à la fois, à la suite
    if (!image.isEmpty()) {
        deposer(fichiers, {r.right() + 60, r.center().y()}, Qt::CopyAction, false);
        m_ligneTemps->grab().save(image);
        QDragLeaveEvent sort;
        QApplication::sendEvent(m_ligneTemps, &sort);
    }
    deposer(fichiers, {r.right() + 3, r.center().y()}, Qt::CopyAction, true);
    auto l = clips(v1);
    std::sort(l.begin(), l.end(), [](const ClipPose &a, const ClipPose &b) { return a.debut < b.debut; });
    bool suite = l.size() == 4;
    for (int i = 1; suite && i < l.size(); ++i)
        suite = l[i].debut == l[i - 1].fin();
    verifier(suite, QStringLiteral("4 fichiers : 3 sur la piste vidéo, l'un contre l'autre (%1 clips)").arg(l.size()));
    auto s = clips(a1);
    std::sort(s.begin(), s.end(), [](const ClipPose &a, const ClipPose &b) { return a.debut < b.debut; });
    bool libres = true;
    for (int i = 1; i < s.size(); ++i)
        libres = libres && s[i].debut >= s[i - 1].fin();
    verifier(s.size() >= 3 && libres, QStringLiteral("sons sur la piste audio, sans se recouvrir (%1)").arg(s.size()));
    verifier(m_medias->chemins().size() == 4, QStringLiteral("4 fichiers dans MÉDIAS, sans double"));
    if (!image.isEmpty()) {
        m_ligneTemps->ajusterAuMontage();
        QApplication::processEvents();
        m_ligneTemps->grab().save(QString(image).replace(QStringLiteral(".png"), QStringLiteral("-apres.png")));
    }
    m_moteur->annuler();
    verifier(clips(v1).size() == 1, QStringLiteral("un seul Ctrl+Z enlève les 4"));
    // depuis MÉDIAS, comme avant
    {
        QMimeData m;
        m.setData(QString::fromLatin1(LigneTemps::TYPE_MEDIA), Medias::donneesGlisser(m_medias->infos(m_medias->chemins().first()), m_medias->chemins().first()));
        const QPointF p(r.right() + 40, r.center().y());
        QDragEnterEvent entree(p.toPoint(), Qt::CopyAction, &m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(m_ligneTemps, &entree);
        QDragMoveEvent bouge(p.toPoint(), Qt::CopyAction, &m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(m_ligneTemps, &bouge);
        QDropEvent lache(p, Qt::CopyAction, &m, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(m_ligneTemps, &lache);
        QApplication::processEvents();
        verifier(clips(v1).size() == 2, QStringLiteral("glisser depuis MÉDIAS : marche toujours"));
        m_moteur->annuler();
    }
    m_moteur->verrouillerPiste(v1, true);
    verifier(!deposer({fichiers[0]}, {r.right() + 40, r.center().y()}, Qt::CopyAction, false), QStringLiteral("piste verrouillée : refusé"));
    return erreurs;
}

void Fenetre::aPropos()
{
    aide::APropos d(this);
    connect(&d, &aide::APropos::guideDemande, this, [this] { guide(); });
    d.exec();
}

void Fenetre::guide(const QString &chapitre)
{
    // refaite si le thème a changé depuis (couleurs de la page)
    if (m_guide && m_guide->sombre() != theme::courantes().sombre)
        m_guide->deleteLater();
    if (!m_guide || m_guide->sombre() != theme::courantes().sombre) {
        m_guide = new aide::FenetreGuide(this);
        m_guide->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_guide->ouvrir(chapitre);
}

void Fenetre::tutoriels()
{
    // refaite si le thème a changé depuis (couleurs de la page)
    if (m_fenetreTutos && m_fenetreTutos->sombre() != theme::courantes().sombre) {
        m_fenetreTutos->deleteLater();
        m_fenetreTutos = nullptr;
    }
    if (!m_fenetreTutos) {
        m_fenetreTutos = new aide::FenetreGuide(this, true);
        m_fenetreTutos->setAttribute(Qt::WA_DeleteOnClose);
    }
    m_fenetreTutos->ouvrir();
}

int Fenetre::echelleReglee() const
{
    bool ok = false;
    const int pc = QSettings().value("echelle_interface", 100).toInt(&ok);
    return ok ? pc : 100;
}

int Fenetre::tailleIcones() const
{
    const int n = QSettings().value("taille_icones", 22).toInt();
    return (n == 18 || n == 22 || n == 28 || n == 36) ? n : 22;
}

void Fenetre::changerEchelle(int pc)
{
    // Affichage > Taille de l'interface : textes, icônes, boutons et panneaux ensemble, au prochain démarrage
    if (pc == echelleReglee())
        return;
    QSettings().setValue("echelle_interface", pc);
    QString question = tr("La nouvelle taille de l'interface (%1 %) sera utilisée au prochain démarrage de "
                          "Pixane Video.\n\nRedémarrer maintenant ?")
                           .arg(pc);
    if (QMessageBox::question(this, QStringLiteral("Pixane Video"), question) == QMessageBox::Yes)
        redemarrer();
}

void Fenetre::changerTailleIcones(int n)
{
    // Affichage > Taille des icônes des outils : la barre d'outils, tout de suite
    QSettings().setValue("taille_icones", n);
    m_barre->setIconSize(QSize(n, n));
    for (auto *bouton : m_barre->findChildren<QToolButton *>())
        bouton->setIconSize(QSize(n, n));
}

void Fenetre::redemarrer()
{
    // fermeture normale (avec les questions habituelles), puis relance du programme
    if (!close())
        return;
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("/relance")});
}

void Fenetre::exporter()
{
    if (m_moteur->duree() <= 0) {
        QMessageBox::information(this, tr("Exporter le montage"),
                                 tr("Le montage est vide : posez d'abord un clip sur la ligne de temps."));
        return;
    }
    m_moteur->pause();
    QApplication::setOverrideCursor(Qt::WaitCursor); // premier essai des cartes graphiques (environ 1 s chacun)
    exportation::nvencDisponible();
    exportation::qsvDisponible();
    QApplication::restoreOverrideCursor();
    const auto copiable = m_moteur->sonCopiable();
    const hdr::Controle controleHdr = m_moteur->controleHdr();
    DialogueExport d(m_moteur->tailleImage(), m_moteur->rapportAffichage(), m_moteur->duree(), m_moteur->ips(),
                     copiable.possible ? copiable.codec : QString(), this);
    d.setModeleVoix([this] { return modeleVoix51(); });
    d.setImageFond(m_moniteur->ecran()->image());
    d.setFichiersEnFile(m_exports->fichiersEnFile());
    d.setPistes(m_moteur->controlePistes());
    { // nom proposé : le fichier le plus présent dans le montage (souvent le clip d'origine), sinon le projet
        ClipPose principal = m_moteur->clipPrincipal();
        if (!principal.motion.vide()) // modifié dans Pixane Motion : le nom de la vidéo d'origine
            principal.chemin = principal.motion.origine;
        if (!principal.chemin.isEmpty())
            d.setNom(QFileInfo(principal.chemin).completeBaseName());
        else if (!m_projet.isEmpty())
            d.setNom(QFileInfo(m_projet).completeBaseName());
        if (!principal.chemin.isEmpty() && !principal.estSon && !principal.estImage)
            d.setFichierOrigine(principal.chemin);
        d.setHdr(controleHdr, m_moteur->veutHdr(controleHdr));
        // artiste, titre, année : ceux du projet, sinon ceux du fichier d'origine ou de son nom
        if (!m_infos.isEmpty())
            d.setInfos(etiquettes::Infos::depuis(m_infos));
        else if (!principal.chemin.isEmpty())
            d.setInfos(etiquettes::proposer(principal.chemin));
    }
    // aperçu dans la fenêtre : le montage tel qu'il est maintenant
    const QString apercu = dossiers::travail(QStringLiteral("exports"))
                           + QStringLiteral("/apercu-%1.mlt").arg(QCoreApplication::applicationPid());
    if (m_moteur->enregistrerMontage(apercu))
        d.setApercu(apercu, m_moteur->position());
    const bool accepte = d.exec() == QDialog::Accepted;
    QFile::remove(apercu);
    if (!accepte)
        return;

    garderInfos(d.infos());
    if (!controleHdr.genre.isEmpty() && !d.reglages().video.isEmpty() && controleHdr.possible())
        m_moteur->reglerLumiere(d.reglages().lumiere.isEmpty() ? QStringLiteral("sdr") : d.reglages().lumiere);
    // le montage est enregistré tel qu'il est maintenant : on peut continuer à monter pendant l'export
    const QString dossier = dossiers::travail(QStringLiteral("exports"));
    const QString montage =
        dossier + QStringLiteral("/export-%1-%2.mlt").arg(QCoreApplication::applicationPid()).arg(++m_numeroExport);
    if (!m_moteur->enregistrerMontage(montage)
        || (!d.tailleDuMontage() && !exportation::adapterTaille(montage, d.taille()))) {
        QMessageBox::warning(this, tr("Exporter le montage"), tr("Impossible de préparer l'exportation."));
        return;
    }
    ecrireProjet(FileExport::projetDe(montage), projetVersJson(QString())); // pour « Modifier le montage »
    QStringList proprietes = d.proprietes();
    if (d.reglages().son == QLatin1String("copie"))
        proprietes += exportation::proprietesCopie(copiable.fichier, copiable.entree, copiable.duree, copiable.debut);
    QJsonObject reglagesTache = d.reglages().json();
    reglagesTache["infos"] = d.infos().json();
    if (d.reglages().son == QLatin1String("copie"))
        reglagesTache["codec_copie"] = copiable.codec;
    if (!controleHdr.genre.isEmpty())
        reglagesTache["hdr"] = controleHdr.json(); // pour « Modifier… » plus tard, quel que soit le montage ouvert
    const int id = m_exports->ajouter(d.fichier(), montage, proprietes, d.nomExport(), reglagesTache);
    if (auto *dock = findChild<QDockWidget *>("dock_exports")) {
        dock->show();
        dock->raise();
    }
    // la file attend « Démarrer » (première exportation, ou liste finie) : la lancer tout de suite ? (chrypox, 21/12/2026)
    if (m_exports->attendDemarrage()) {
        const QString choix = QSettings().value(QStringLiteral("export/lancer"), QStringLiteral("demander")).toString();
        bool lancer = choix == QLatin1String("toujours");
        if (choix == QLatin1String("demander")) {
            QMessageBox q(QMessageBox::Question, tr("Exporter le montage"),
                          tr("Exportation ajoutée à la file : %1\n\nLancer la liste d'exportation maintenant ?")
                              .arg(QFileInfo(d.fichier()).fileName()),
                          QMessageBox::NoButton, this);
            QPushButton *oui = q.addButton(tr("Démarrer"), QMessageBox::AcceptRole);
            q.addButton(tr("Plus tard"), QMessageBox::RejectRole);
            q.setDefaultButton(oui);
            auto *plus = new QCheckBox(tr("Ne plus poser la question (réglable dans Préférences > Montage)"), &q);
            q.setCheckBox(plus);
            q.exec();
            lancer = q.clickedButton() == oui;
            if (plus->isChecked())
                QSettings().setValue(QStringLiteral("export/lancer"), lancer ? QStringLiteral("toujours") : QStringLiteral("jamais"));
        }
        if (lancer && m_exports->attendDemarrage())
            m_exports->demarrer(id);
    }
    statusBar()->showMessage((m_exports->attendDemarrage() ? tr("Exportation ajoutée à la file : %1. Cliquez sur « Démarrer » "
                                                                "dans EXPORTATIONS pour la lancer.")
                                                           : tr("Exportation ajoutée à la file : %1"))
                                 .arg(QFileInfo(d.fichier()).fileName()), 8000);
}

void Fenetre::garderInfos(const etiquettes::Infos &i)
{
    const QJsonObject o = i.vide() ? QJsonObject() : i.json();
    if (o == m_infos)
        return;
    m_infos = o;
    if (!m_projet.isEmpty())
        m_moteur->marquerNonEnregistre();
    majTitre();
}

void Fenetre::infosVideo()
{
    QSettings r;
    const QString f = QFileDialog::getOpenFileName(this, tr("Choisir une vidéo"),
                                                   r.value("infos_video/dossier", dossiers::exportations()).toString(),
                                                   tr("Vidéos et sons (*.mp4 *.m4v *.mov *.mkv *.webm *.avi *.m4a *.mp3 *.flac *.opus *.ogg *.mka)"));
    if (f.isEmpty())
        return;
    r.setValue("infos_video/dossier", QFileInfo(f).absolutePath());
    DialogueEtiquettes(f, this).exec();
}

// « Modifier… » une exportation de la file : la fenêtre d'exportation avec ses réglages ; le montage enregistré au moment
// de l'ajout est gardé (les changements faits depuis dans le montage n'y sont pas)
void Fenetre::modifierExport(int id)
{
    const FileExport::Tache *t = m_exports->tache(id);
    if (!t || !m_exports->modifiable(id))
        return;
    const QString montage = t->montage;
    const QString ancien = t->fichier;
    // taille, cadence et durée : celles du montage de cette ligne, pas du montage ouvert (qui peut être un autre)
    QSize tailleMontage = m_moteur->tailleImage();
    double rapport = m_moteur->rapportAffichage(), ips = m_moteur->ips();
    int duree = m_moteur->duree();
    exportation::profilMontage(montage, &tailleMontage, &rapport, &ips, &duree);
    // son recopié : seulement s'il l'était déjà (ses repères viennent de ce montage-là)
    const exportation::Reglages avant = exportation::Reglages::depuis(t->reglages);
    QStringList copie;
    for (const QString &p : t->proprietes)
        if (p.startsWith(QLatin1String("copier_")))
            copie << p;
    QString codecCopie;
    if (avant.son == QLatin1String("copie") && !copie.isEmpty())
        codecCopie = t->reglages.value("codec_copie").toString(m_moteur->sonCopiable().codec);
    DialogueExport d(tailleMontage, rapport, std::max(1, duree), ips, codecCopie, this);
    d.setModeleVoix([this] { return modeleVoix51(); });
    d.setRetouche(QFileInfo::exists(FileExport::projetDe(montage)) && !m_retouche);
    d.setImageFond(m_moniteur->ecran()->image());
    QStringList autres = m_exports->fichiersEnFile();
    autres.removeAll(QDir::cleanPath(ancien));
    d.setFichiersEnFile(autres);
    const QJsonObject hdrTache = t->reglages.value("hdr").toObject();
    d.setHdr(hdr::Controle::depuis(hdrTache), false);
    d.modifierTache(exportation::Reglages::depuis(t->reglages), ancien, t->prereglage);
    d.setInfos(etiquettes::Infos::depuis(t->reglages["infos"].toObject()));
    d.setApercu(montage, m_moteur->position());
    if (d.exec() != QDialog::Accepted || !m_exports->tache(id))
        return;
    if (d.retoucheDemandee()) { // les réglages choisis sont appliqués à la fin de la modification du montage
        QJsonObject reglagesTache = d.reglages().json();
        reglagesTache["infos"] = d.infos().json();
        commencerRetouche(id, d.fichier(), d.nomExport(), reglagesTache);
        return;
    }
    if (!d.tailleDuMontage() && !exportation::adapterTaille(montage, d.taille())) {
        QMessageBox::warning(this, tr("Modifier l'exportation"), tr("Impossible de préparer l'exportation."));
        return;
    }
    QStringList proprietes = d.proprietes();
    if (d.reglages().son == QLatin1String("copie"))
        proprietes += copie;
    QJsonObject reglagesTache = d.reglages().json();
    reglagesTache["infos"] = d.infos().json();
    if (!codecCopie.isEmpty())
        reglagesTache["codec_copie"] = codecCopie;
    if (!hdrTache.isEmpty())
        reglagesTache["hdr"] = hdrTache;
    if (!m_exports->modifier(id, d.fichier(), proprietes, d.nomExport(), reglagesTache))
        QMessageBox::warning(this, tr("Modifier l'exportation"), tr("Cette exportation ne peut plus être modifiée."));
    else
        statusBar()->showMessage(tr("Exportation modifiée : %1").arg(QFileInfo(d.fichier()).fileName()), 5000);
}

void Fenetre::notifierExport(const QString &fichier, bool reussi)
{
    const QString nom = QFileInfo(fichier).fileName();
    if (reussi)
        notification(tr("Exportation finie"), nom, fichier, true);
    else
        notification(tr("Échec de l'exportation"), nom, fichier, false);
}

namespace {
// petite mélodie de fin (trois notes qui montent, son de cloche doux), fabriquée ici : aucun fichier à livrer
const QByteArray &melodieFin()
{
    static const QByteArray wav = [] {
        const int frequence = 44100;
        struct Note { double hz, debut, duree; };
        const Note notes[] = {{783.99, 0.00, 0.9}, {987.77, 0.16, 0.9}, {1174.66, 0.32, 1.3}}; // sol, si, ré
        const int n = int(frequence * 1.7);
        QVector<float> s(n, 0.f);
        for (const Note &no : notes)
            for (int i = int(no.debut * frequence); i < n && i < int((no.debut + no.duree) * frequence); ++i) {
                const double t = double(i) / frequence - no.debut;
                const double env = std::min(1.0, t / 0.008) * std::exp(-t * 4.5);
                s[i] += float(env * (std::sin(2 * 3.14159265358979 * no.hz * t) + 0.25 * std::sin(4 * 3.14159265358979 * no.hz * t)));
            }
        QByteArray d;
        auto u32 = [&d](quint32 v) { d.append(reinterpret_cast<const char *>(&v), 4); };
        auto u16 = [&d](quint16 v) { d.append(reinterpret_cast<const char *>(&v), 2); };
        d += "RIFF"; u32(36 + n * 2); d += "WAVEfmt "; u32(16); u16(1); u16(1); u32(frequence); u32(frequence * 2); u16(2); u16(16);
        d += "data"; u32(n * 2);
        for (float v : s)
            u16(quint16(qint16(std::clamp(v * 0.28f, -1.f, 1.f) * 32767)));
        return d;
    }();
    return wav;
}
} // namespace

void Fenetre::notifierFileFinie(const QString &dernier, bool reussi, int reussis, int echecs)
{
    if (QSettings().value("export/melodie", true).toBool())
        PlaySoundW(reinterpret_cast<LPCWSTR>(melodieFin().constData()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    QString texte;
    if (reussis + echecs <= 1)
        texte = QFileInfo(dernier).fileName();
    else if (echecs == 0)
        texte = tr("%n fichier(s) exporté(s).", nullptr, reussis);
    else
        texte = tr("%1 réussie(s), %2 en échec.").arg(reussis).arg(echecs);
    notification(echecs ? tr("Exportations finies, avec des erreurs") : tr("Toutes les exportations sont finies"), texte,
                 dernier, reussi);
}

void Fenetre::notification(const QString &titre, const QString &texte, const QString &fichier, bool reussi)
{
    if (!QSettings().value("export/notification", true).toBool() || !QSystemTrayIcon::isSystemTrayAvailable())
        return;
    // petite icône le temps de la notification (Windows l'exige pour en montrer une)
    auto *icone = new QSystemTrayIcon(windowIcon(), this);
    icone->setToolTip(QStringLiteral("Pixane Video"));
    icone->show();
    connect(icone, &QSystemTrayIcon::messageClicked, this, [fichier, reussi] {
        if (reussi)
            PanneauExports::montrerDansExplorateur(fichier);
    });
    connect(icone, &QSystemTrayIcon::activated, this, [this] {
        showNormal();
        raise();
        activateWindow();
    });
    icone->showMessage(titre, texte, reussi ? QSystemTrayIcon::Information : QSystemTrayIcon::Warning, 10000);
    QTimer::singleShot(60000, icone, &QObject::deleteLater);
}

void Fenetre::eteindreOrdinateur()
{
    // une minute pour changer d'avis
    QMessageBox boite(QMessageBox::Information, QStringLiteral("Pixane Video"), QString(), QMessageBox::NoButton, this);
    auto *annuler = boite.addButton(tr("Ne pas éteindre"), QMessageBox::RejectRole);
    auto *maintenant = boite.addButton(tr("Éteindre maintenant"), QMessageBox::AcceptRole);
    int reste = qEnvironmentVariableIsSet("PIXANE_ESSAI_EXTINCTION") ? 5 : 60; // essais : plus court
    auto texte = [&] {
        boite.setText(tr("Toutes les exportations sont finies.\nL'ordinateur s'éteint dans %n seconde(s).", nullptr, reste));
    };
    texte();
    QTimer horloge;
    connect(&horloge, &QTimer::timeout, &boite, [&] {
        if (--reste <= 0) {
            boite.done(QMessageBox::Accepted);
            return;
        }
        texte();
    });
    horloge.start(1000);
    if (windowState() & Qt::WindowMinimized)
        showNormal();
    raise();
    activateWindow();
    boite.exec();
    if (boite.clickedButton() == annuler)
        return;
    Q_UNUSED(maintenant);
    // le montage non enregistré reste dans la sauvegarde automatique (proposé au prochain démarrage)
    m_extinction = true;
    if (!close()) {
        m_extinction = false;
        return;
    }
    if (const QString essai = qEnvironmentVariable("PIXANE_ESSAI_EXTINCTION"); !essai.isEmpty()) { // essais : pas d'extinction
        QFile f(essai);
        if (f.open(QIODevice::WriteOnly))
            f.write("extinction demandee\n");
        return;
    }
    QProcess::startDetached(QStringLiteral("shutdown.exe"), {QStringLiteral("/s"), QStringLiteral("/t"), QStringLiteral("5")});
}

bool Fenetre::attendreFinExport()
{
    const int id = m_exports->enCours();
    if (!id) // fini pendant la question d'enregistrement
        return true;
    const bool suivantes = !m_exports->finitPuisArrete(); // la file devait continuer
    m_exports->arreterFile(true);
    QDialog d(this);
    d.setWindowTitle(QStringLiteral("Pixane Video"));
    auto *v = new QVBoxLayout(&d);
    auto *texte = new QLabel(&d);
    auto *barre = new QProgressBar(&d);
    barre->setRange(0, 1000);
    barre->setTextVisible(false);
    auto *detail = new QLabel(&d);
    detail->setObjectName("discret");
    auto *boutons = new QDialogButtonBox(&d);
    auto *rester = boutons->addButton(tr("Ne plus quitter"), QDialogButtonBox::RejectRole);
    auto *maintenant = boutons->addButton(tr("Quitter maintenant"), QDialogButtonBox::DestructiveRole);
    maintenant->setToolTip(tr("Le fichier commencé est effacé ; l'exportation sera proposée au prochain démarrage"));
    v->addWidget(texte);
    v->addWidget(barre);
    v->addWidget(detail);
    v->addWidget(boutons);
    connect(rester, &QPushButton::clicked, &d, &QDialog::reject);
    connect(maintenant, &QPushButton::clicked, &d, &QDialog::accept);
    auto maj = [&] {
        const auto *t = m_exports->tache(id);
        if (!t || m_exports->enCours() != id) {
            d.done(t && t->etat == FileExport::Etat::Erreur ? QDialog::Rejected : QDialog::Accepted);
            return;
        }
        texte->setText(tr("Pixane Video se fermera dès que « %1 » sera fini.").arg(QFileInfo(t->fichier).fileName()));
        barre->setValue(t->total > 0 ? int(1000LL * t->image / t->total) : 0);
        const QString reste = m_exports->tempsRestant(*t);
        detail->setText(reste.isEmpty() ? QStringLiteral(" ") : tr("reste %1").arg(reste));
    };
    connect(m_exports, &FileExport::tacheChangee, &d, maj);
    maj();
    m_attenteFin = true;
    const bool quitter = d.exec() == QDialog::Accepted;
    m_attenteFin = false;
    if (quitter)
        return true;
    if (m_exports->enCours() == id && suivantes) // on reste : la file continue comme avant
        m_exports->demarrer();
    if (auto *dock = findChild<QDockWidget *>("dock_exports")) { // en échec : la raison est dans le panneau
        dock->show();
        dock->raise();
    }
    return false;
}

// Essai (PIXANE_ESSAI_QUITTER) : fermer pendant une exportation, avec de vrais boutons ; images dans « dossier ».
int Fenetre::essaiQuitter(const QString &video, const QString &dossier)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const char *quoi) {
        std::printf("%s  %s\n", ok ? "ok    " : "ERREUR", quoi);
        std::fflush(stdout);
        erreurs += ok ? 0 : 1;
    };
    QDir().mkpath(dossier);
    for (int n = 0; n < 4; ++n)
        m_moteur->ajouterALaFin(video);
    const exportation::Reglages r = exportation::prereglage(QStringLiteral("youtube")).r;
    const QSize taille = exportation::tailleExport(m_moteur->tailleImage(), m_moteur->rapportAffichage(), r);
    QVector<int> ids;
    QStringList noms;
    for (int n = 0; n < 3; ++n) {
        noms << dossier + QStringLiteral("/quitter_%1.mp4").arg(n);
        QFile::remove(noms[n]);
        const QString montage = dossier + QStringLiteral("/quitter_%1.mlt").arg(n);
        m_moteur->enregistrerMontage(montage);
        exportation::adapterTaille(montage, taille);
        ids << m_exports->ajouter(noms[n], montage, exportation::proprietes(r, taille, m_moteur->ips()), QStringLiteral("Essai"), r.json());
    }
    if (auto *dock = findChild<QDockWidget *>("dock_exports")) {
        dock->show();
        dock->raise();
    }
    // clique les boutons voulus, un par fenêtre, dans l'ordre
    QStringList aCliquer;
    int image = 0;
    QWidget *derniere = nullptr;
    QTimer clics;
    connect(&clics, &QTimer::timeout, this, [&] {
        QWidget *w = QApplication::activeModalWidget();
        if (!w || w == derniere || aCliquer.isEmpty())
            return;
        for (QPushButton *b : w->findChildren<QPushButton *>())
            if (b->text().remove(QLatin1Char('&')) == aCliquer.first()) {
                w->grab().save(dossier + QStringLiteral("/fenetre_%1.png").arg(++image));
                derniere = w;
                aCliquer.removeFirst();
                QTimer::singleShot(0, b, &QPushButton::click);
                return;
            }
    });
    clics.start(50);
    auto fermer = [&](const QStringList &boutons) {
        aCliquer = boutons;
        derniere = nullptr;
        return close();
    };
    auto attendre = [&](const std::function<bool()> &fait) {
        for (QElapsedTimer c = [] { QElapsedTimer x; x.start(); return x; }(); !fait() && c.elapsed() < 60000;)
            QApplication::processEvents(QEventLoop::AllEvents, 20);
        return fait();
    };
    m_exports->demarrer();
    verifier(attendre([&] { return m_exports->tache(ids[0])->image > 3; }), "l'exportation avance");
    m_panneauExports->grab().save(dossier + QStringLiteral("/panneau.png"));
    const QString finir = tr("Finir le fichier en cours, puis quitter"), sans = tr("Ne pas enregistrer");
    verifier(!fermer({finir, sans, tr("Ne plus quitter")}) && aCliquer.isEmpty(), "« Ne plus quitter » : la fenêtre reste ouverte");
    verifier(m_exports->calcule() && !m_exports->finitPuisArrete(), "la file continue comme avant");
    m_exports->toutPauser(true); // en pause : « finir » la reprend
    verifier(m_exports->enPause(), "file en pause");
    const int enCours = m_exports->enCours();
    const QString fini = m_exports->tache(enCours)->fichier;
    const QString liste = dossiers::travail(QStringLiteral("exports")) + QStringLiteral("/liste-%1.json").arg(QCoreApplication::applicationPid());
    verifier(fermer({finir, sans}) && aCliquer.isEmpty(), "« Finir, puis quitter » : fermé tout seul");
    verifier(m_exports->tache(enCours)->etat == FileExport::Etat::Fini && QFileInfo(fini).size() > 1000, "le fichier en cours est fini");
    int autres = 0;
    for (int n = 0; n < 3; ++n)
        autres += m_exports->tache(ids[n])->etat == FileExport::Etat::Attente && !QFileInfo::exists(noms[n]) ? 1 : 0;
    verifier(autres > 0 && FileExport::nombreDansListe(liste) == autres, "les suivantes sont gardées pour le prochain démarrage");
    FileExport::oublierListe(liste);
    return erreurs;
}

void Fenetre::closeEvent(QCloseEvent *e)
{
    if (m_attenteFin && !m_extinction) { // déjà en train d'attendre la fin du fichier
        e->ignore();
        return;
    }
    if (!sortirRetouche()) { // montage d'une exportation en cours de modification : d'abord le rendre ou l'abandonner
        e->ignore();
        return;
    }
    // exportations pas finies : finir le fichier en cours (chrypox, 20/12/2026), les reprendre au prochain démarrage (liste gardée) ou tout arrêter ; appliqué
    // seulement une fois la fermeture sûre (après la question d'enregistrement du montage)
    int choixExports = 0; // 0 : rien en cours ; 1 : reprendre plus tard ; 2 : tout arrêter ; 3 : finir, puis quitter
    if (m_exports->occupe()) {
        QMessageBox boite(QMessageBox::Question, QStringLiteral("Pixane Video"),
                          tr("Des exportations ne sont pas terminées."), QMessageBox::NoButton, this);
        QPushButton *finir = nullptr;
        if (const auto *t = m_exports->tache(m_exports->enCours())) {
            boite.setInformativeText(tr("Finir : « %1 » se termine, puis Pixane Video se ferme tout seul. Les exportations "
                                        "suivantes seront proposées au prochain démarrage.\n"
                                        "Les deux autres choix effacent le fichier commencé.")
                                         .arg(QFileInfo(t->fichier).fileName()));
            finir = boite.addButton(tr("Finir le fichier en cours, puis quitter"), QMessageBox::AcceptRole);
        }
        auto *plusTard = boite.addButton(tr("Quitter et reprendre au prochain démarrage"), QMessageBox::AcceptRole);
        auto *arreter = boite.addButton(tr("Quitter et tout arrêter"), QMessageBox::DestructiveRole);
        boite.addButton(QMessageBox::Cancel);
        boite.setDefaultButton(finir ? finir : plusTard);
        for (QAbstractButton *x : boite.buttons()) { // quatre boutons longs : sans cela, serrés et coupés
            x->ensurePolished();
            x->setMinimumWidth(x->sizeHint().width() + x->fontMetrics().averageCharWidth() * 3);
        }
        boite.exec();
        if (finir && boite.clickedButton() == finir) {
            choixExports = 3;
        } else if (boite.clickedButton() == plusTard) {
            choixExports = 1;
        } else if (boite.clickedButton() == arreter) {
            choixExports = 2;
        } else {
            e->ignore();
            return;
        }
    }
    if (m_ajout51 && !m_extinction && !m_ajout51->quitterPossible()) {
        e->ignore();
        return;
    }
    bool garderAuto = false;
    if (m_extinction && m_moteur->modifie()) { // extinction demandée : pas de question, la sauvegarde auto garde tout
        sauvegardeAuto();
        garderAuto = true;
    } else if (!demanderEnregistrer()) {
        e->ignore();
        return;
    }
    if (choixExports == 3 && !attendreFinExport()) {
        e->ignore();
        return;
    }
    if (choixExports == 1 || (choixExports == 3 && m_exports->occupe()))
        m_exports->garderPourPlusTard();
    else if (choixExports == 2)
        m_exports->toutArreter();
    Ondes::instance().arreter();
    Spectres::instance().arreter();
    Separations::instance().arreter();
    Vignettes::instance().arreter();
    if (!garderAuto && !m_questionMontage)
        QFile::remove(fichierAuto()); // fermeture normale : rien à récupérer au prochain lancement
    retenirInterface();
    m_moteur->pause();
    m_fermee = true;
    // une question du démarrage encore affichée disparaît avec la fenêtre mais retenait le programme, invisible (20/12/2026)
    for (QWidget *w : QApplication::topLevelWidgets())
        if (auto *q = qobject_cast<QMessageBox *>(w); q && q->isVisible() && q->parentWidget() == this)
            q->done(0);
    e->accept();
}

void Fenetre::ameliorerVideo(int id, bool ralentir, int facteur)
{
    m_moteur->pause();
    const ClipPose c = m_moteur->clip(id);
    if (!id || c.estSon || c.estTitre || c.estImage || c.chemin.isEmpty()) {
        QMessageBox::information(this, tr("Intelligence artificielle"), tr("Choisissez d'abord un clip vidéo sur la ligne de temps."));
        return;
    }
    if (std::abs(c.vitesse - 1) > 1e-6 || c.inverse || c.figee >= 0) {
        QMessageBox::information(this, tr("Intelligence artificielle"),
                                 tr("Remettez d'abord ce clip à sa vitesse normale (100 %, sans marche arrière ni image figée)."));
        return;
    }
    const modelesia::Modele modele = ralentir ? modelesia::ralenti() : modelesia::agrandissement();
    if (!telechargerModele(modele, tr("Cette fonction a besoin du modèle %1 (%2 Mo), téléchargé une seule fois. Ensuite, le "
                                      "calcul se fait sur cet ordinateur. Télécharger maintenant ?")
                                       .arg(ralentir ? QStringLiteral("RIFE 4.25 (MIT)") : QStringLiteral("Real-ESRGAN (BSD-3)"))
                                       .arg(modele.taille / 1048576)))
        return;
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const double debut = c.entree / ips, fin = (c.sortie + 1) / ips;
    const QString dossier = QDir(dossiers::projets()).filePath(tr("IA"));
    QDir().mkpath(dossier);
    const QString base = QFileInfo(c.chemin).completeBaseName();
    const QString genre = ralentir ? tr("ralenti x%1").arg(facteur) : tr("agrandie x%1").arg(facteur);
    const QString sortie = QDir(dossier).filePath(QStringLiteral("%1 - %2 (%3-%4).mkv").arg(base, genre).arg(c.entree).arg(c.sortie));
    if (!QFileInfo::exists(sortie)) {
        QProcess p;
        p.setProgram(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"));
        p.setArguments({QStringLiteral("ameliorer"), c.chemin, sortie + QStringLiteral(".part.mkv"),
                        ralentir ? QStringLiteral("ralentir") : QStringLiteral("agrandir"), QString::number(facteur),
                        modelesia::chemin(modele), QString::number(debut, 'f', 4), QString::number(fin, 'f', 4)});
        QProgressDialog avancement(ralentir ? tr("Ralenti fluide de « %1 »…").arg(base) : tr("Agrandissement de « %1 »…").arg(base),
                                   tr("Arrêter"), 0, 100, this);
        avancement.setWindowModality(Qt::WindowModal);
        avancement.setMinimumDuration(0);
        avancement.setValue(0);
        p.start();
        if (!p.waitForStarted(10000)) {
            QMessageBox::warning(this, tr("Intelligence artificielle"), tr("Le programme de calcul (pixane-ia.exe) ne démarre pas."));
            return;
        }
        QByteArray reste;
        QString erreur, materiel;
        QElapsedTimer depuis;
        depuis.start();
        while (p.state() != QProcess::NotRunning) {
            p.waitForReadyRead(15); // court : l'aperçu reste consultable pendant le calcul
            QCoreApplication::processEvents();
            reste += p.readAllStandardOutput();
            int n;
            while ((n = int(reste.indexOf('\n'))) >= 0) {
                const QByteArray l = reste.left(n).trimmed();
                reste.remove(0, n + 1);
                if (l.startsWith("progression ")) {
                    const int v = l.mid(12).toInt();
                    avancement.setValue(v);
                    if (v > 2) {
                        const qint64 restant = depuis.elapsed() * (100 - v) / v / 1000;
                        avancement.setLabelText((ralentir ? tr("Ralenti fluide de « %1 »…") : tr("Agrandissement de « %1 »…")).arg(base)
                                                + QLatin1Char('\n') + materiel
                                                + tr("Encore environ %1 min.").arg(std::max<qint64>(1, (restant + 59) / 60)));
                    }
                } else if (l.startsWith("materiel ")) {
                    materiel = l.startsWith("materiel carte") ? tr("Calcul par la carte graphique. ") : tr("Calcul par le processeur (lent). ");
                } else if (l.startsWith("erreur")) {
                    erreur = QString::fromUtf8(l.mid(7));
                }
            }
            if (avancement.wasCanceled()) {
                QFile stop(sortie + QStringLiteral(".part.mkv.stop"));
                if (stop.open(QIODevice::WriteOnly))
                    stop.close();
                p.waitForFinished(20000);
                if (p.state() != QProcess::NotRunning)
                    p.kill();
                p.waitForFinished(3000);
                QFile::remove(sortie + QStringLiteral(".part.mkv"));
                QFile::remove(sortie + QStringLiteral(".part.mkv.stop"));
                statusBar()->showMessage(tr("Calcul arrêté."), 5000);
                return;
            }
        }
        avancement.setValue(100);
        if (p.exitCode() != 0 || !QFileInfo::exists(sortie + QStringLiteral(".part.mkv"))) {
            QFile::remove(sortie + QStringLiteral(".part.mkv"));
            JB_ERREUR("agrandir / ralentir : %s", qUtf8Printable(erreur));
            QMessageBox::warning(this, tr("Intelligence artificielle"), tr("Le calcul n'a pas abouti.") + (erreur.isEmpty() ? QString() : QStringLiteral("\n") + erreur));
            return;
        }
        QFile::rename(sortie + QStringLiteral(".part.mkv"), sortie);
    }
    // posé au même endroit, sur une piste du dessus libre ; l'original (et son son) désactivé
    const ClipPose actuel = m_moteur->clip(id);
    int rang = 0;
    for (int r = 0;; ++r) {
        const int p = m_moteur->pisteVideo(r);
        if (!p)
            break;
        if (p == actuel.piste)
            rang = r + 1;
    }
    m_moteur->commencerLot();
    int piste = 0;
    const int longueur = actuel.duree() * (ralentir ? facteur : 1);
    for (int r = rang;; ++r) {
        const int p = m_moteur->pisteVideo(r);
        if (!p) {
            piste = m_moteur->ajouterPiste(true);
            break;
        }
        bool libre = true;
        for (const ClipPose &o : m_moteur->clips())
            if (o.piste == p && o.fin() > actuel.debut && o.debut < actuel.debut + longueur)
                libre = false;
        if (libre) {
            piste = p;
            break;
        }
    }
    const int nouveau = piste ? m_moteur->poser(sortie, actuel.debut, piste) : 0;
    if (nouveau) {
        Effets e = actuel.effets; // couleurs, recadrage… gardés ; la taille suit d'elle-même (même cadre)
        e.textes.clear();
        e.detourer = false;
        m_moteur->reglerEffets(nouveau, e);
        m_moteur->reglerActif(id, false);
    }
    m_moteur->finirLot(ralentir ? tr("Ralenti fluide (IA)") : tr("Agrandir (IA)"));
    m_medias->importer({sortie});
    if (nouveau) {
        m_ligneTemps->choisir(nouveau);
        statusBar()->showMessage(tr("Nouvelle version posée sur la piste %1 ; l'original est désactivé en dessous (clic droit > "
                                    "Activer le clip pour le retrouver). Fichier : %2")
                                     .arg(m_moteur->piste(piste).nom, QDir::toNativeSeparators(sortie)), 12000);
    }
}
