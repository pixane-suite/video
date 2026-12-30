// Fenêtre principale : projets (Nouveau, Ouvrir, Enregistrer, récents) et sauvegarde automatique.
// Un projet est un fichier « .pixvid » en JSON : le montage (moteur), la liste des médias, la tête de lecture.
#include "fenetre.h"
#include "projets_motion.h"
#include <cstdio>
#include "journal_bord.h"

#include "cadrage.h"
#include "dialogue_montage.h"
#include "panneau_projet.h"
#include "rassembler.h"
#include "langue.h"
#include <QScopeGuard>
#include <QElapsedTimer>
#include <QTabWidget>
#include <QTimer>

#include <QProgressDialog>
#include <QStorageInfo>
#include "detourage.h"
#include "texte_efface.h"
#include "dossiers.h"
#include "exportation.h"
#include "etiquettes.h"

#include "ligne_temps.h"
#include "preferences.h"
#include "proxys.h"
#include "ondes.h"
#include "spectres.h"
#include "vignettes.h"
#include "medias.h"
#include "moteur.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QAudioDevice>
#include <QLocale>
#include <QMediaDevices>
#include <QMenu>
#include <QDockWidget>
#include <QMessageBox>
#include <QRegularExpression>
#include <QLabel>
#include <QPushButton>
#include <QSaveFile>
#include <QSet>
#include "menage.h"
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>

namespace {
constexpr int VERSION_FORMAT = 1;
constexpr int MAX_RECENTS = 10;

QString filtreProjets()
{
    return QObject::tr("Projets Pixane Video (*%1)").arg(Fenetre::EXTENSION);
}
} // namespace

void Fenetre::creerProjet()
{
    m_aNouveau = new QAction(tr("&Nouveau projet"), this);
    m_aNouveau->setShortcut(QKeySequence::New);
    connect(m_aNouveau, &QAction::triggered, this, &Fenetre::nouveauProjet);
    m_aFermer = new QAction(tr("&Fermer le projet"), this);
    m_aFermer->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W));
    m_aFermer->setToolTip(tr("Fermer le projet (Ctrl+Maj+W) : le montage et les médias sont vidés"));
    connect(m_aFermer, &QAction::triggered, this, &Fenetre::fermerProjet);
    m_aOuvrir = new QAction(tr("&Ouvrir un projet…"), this);
    m_aOuvrir->setShortcut(QKeySequence::Open);
    m_aOuvrir->setToolTip(tr("Ouvrir un projet (Ctrl+O)"));
    connect(m_aOuvrir, &QAction::triggered, this, [this] { ouvrirProjet(); });
    m_aEnregistrer = new QAction(tr("&Enregistrer"), this);
    m_aEnregistrer->setShortcut(QKeySequence::Save);
    m_aEnregistrer->setToolTip(tr("Enregistrer le projet (Ctrl+S)"));
    connect(m_aEnregistrer, &QAction::triggered, this, [this] { enregistrerProjet(false); });
    m_aEnregistrerSous = new QAction(tr("Enregistrer &sous…"), this);
    m_aEnregistrerSous->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    connect(m_aEnregistrerSous, &QAction::triggered, this, [this] { enregistrerProjet(true); });
    m_menuRecents = new QMenu(tr("Projets &récents"), this);
    m_aPreferences = new QAction(tr("&Préférences…"), this);
    m_aPreferences->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    m_aPreferences->setMenuRole(QAction::PreferencesRole);
    connect(m_aPreferences, &QAction::triggered, this, &Fenetre::preferences);
    connect(m_menuRecents, &QMenu::aboutToShow, this, &Fenetre::majRecents);

    connect(m_moteur, &Moteur::montageChange, this, &Fenetre::majTitre);
    // sauvegarde automatique : chaque minute si le montage a changé
    m_autoSauvegarde = new QTimer(this);
    connect(m_autoSauvegarde, &QTimer::timeout, this, &Fenetre::sauvegardeAuto);
    // un projet Pixane Motion vient d'être calculé et posé : sauvegardé tout de suite (long à refaire)
    connect(m_moteur, &Moteur::montageChange, this, [this] {
        if (m_calculsMotion == projets_motion::calculs() || !m_autoSauvegarde->isActive())
            return;
        m_calculsMotion = projets_motion::calculs();
        QTimer::singleShot(1000, this, &Fenetre::sauvegardeAuto);
    });
    // la sortie son de Windows change (casque branché, écran éteint) : la lecture suit. Pas au démarrage (plus rapide)
    QTimer::singleShot(4000, this, [this] {
        m_sons = new QMediaDevices(this);
        m_sonParDefaut = QMediaDevices::defaultAudioOutput().id();
        connect(m_sons, &QMediaDevices::audioOutputsChanged, this, [this] {
            const QByteArray id = QMediaDevices::defaultAudioOutput().id();
            if (id == m_sonParDefaut)
                return;
            m_sonParDefaut = id;
            jb::ecrire(jb::Partie::Programme, jb::Niveau::Info, "sortie son par défaut changée : lecture rouverte");
            m_moteur->relancerSon();
        });
    });
    reglerSauvegardeAuto();
    majTitre();
}

QString Fenetre::dossierProjets() const
{
    return dossiers::projets();
}

QString Fenetre::fichierAuto()
{
    return m_fichierAuto.fichier(dossiers::sauvegardes()); // à cette fenêtre seule
}

void Fenetre::majTitre()
{
    QString nom = m_projet.isEmpty() ? tr("Sans titre") : QFileInfo(m_projet).fileName();
    if (m_retouche)
        nom = tr("Montage de l'exportation");
    if (!m_ouvertureProjet.isEmpty()) { // pas le nom de l'ancien projet pendant que le nouveau arrive
        setWindowTitle(tr("Ouverture de %1…").arg(QFileInfo(m_ouvertureProjet).fileName()) + QStringLiteral(" – Pixane Video"));
        return;
    }
    setWindowTitle(QStringLiteral("%1%2 – Pixane Video").arg(nom, m_moteur->modifie() ? "*" : ""));
    m_aEnregistrer->setEnabled(m_moteur->modifie() || m_projet.isEmpty());
    if (m_panneauProjet) // pas encore créé au démarrage
        m_panneauProjet->setProjet(m_projet, m_moteur->modifie());
}

QJsonObject Fenetre::projetVersJson(const QString &dossier) const
{
    QJsonArray medias;
    for (const QString &c : m_medias->chemins())
        medias.append(QDir::fromNativeSeparators(c));
    QJsonObject o{{"format", "Pixane Video"},
                  {"version", VERSION_FORMAT},
                  {"logiciel", QApplication::applicationVersion()},
                  {"montage", m_moteur->versJson(dossier)},
                  {"medias", medias}};
    if (!m_infos.isEmpty())
        o["infos"] = m_infos;
    return o;
}

bool Fenetre::ecrireProjet(const QString &chemin, const QJsonObject &projet)
{
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    QSaveFile f(chemin); // écrit à côté puis remplace : jamais de projet à moitié écrit
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(projet).toJson(QJsonDocument::Indented));
    return f.commit();
}

bool Fenetre::enregistrerProjet(bool sous)
{
    if (!m_ouvertureProjet.isEmpty()) {
        statusBar()->showMessage(tr("Un projet est en train de s'ouvrir : enregistrez quand il est affiché."), 6000);
        return false;
    }
    QString chemin = m_projet;
    if (sous || chemin.isEmpty()) {
        const QString depart = chemin.isEmpty() ? dossierProjets() + "/" + tr("Mon film") + EXTENSION : chemin;
        QDir().mkpath(QFileInfo(depart).absolutePath());
        chemin = QFileDialog::getSaveFileName(this, tr("Enregistrer le projet"), depart, filtreProjets());
        if (chemin.isEmpty())
            return false;
        if (!chemin.endsWith(EXTENSION, Qt::CaseInsensitive))
            chemin += EXTENSION;
    }
    if (!enregistrerVers(chemin)) {
        QMessageBox::warning(this, tr("Enregistrer le projet"),
                             tr("Impossible d'écrire le fichier :\n%1").arg(QDir::toNativeSeparators(chemin)));
        return false;
    }
    return true;
}

bool Fenetre::enregistrerVers(const QString &chemin)
{
    if (!m_ouvertureProjet.isEmpty()) // le montage est déjà le nouveau, m_projet peut être encore l'ancien : il serait écrasé
        return false;
    if (!ecrireProjet(chemin, projetVersJson(QFileInfo(chemin).absolutePath())))
        return false;
    m_projet = chemin;
    m_moteur->marquerEnregistre();
    QFile::remove(fichierAuto()); // tout est enregistré
    ajouterRecent(chemin);
    majTitre();
    statusBar()->showMessage(tr("Projet enregistré : %1").arg(QFileInfo(chemin).fileName()), 4000);
    return true;
}

bool Fenetre::demanderEnregistrer()
{
    if (!m_moteur->modifie() || m_moteur->clips().isEmpty())
        return true;
    QMessageBox boite(QMessageBox::Question, QStringLiteral("Pixane Video"),
                      tr("Le projet « %1 » a été modifié.\nEnregistrer les modifications ?")
                          .arg(m_projet.isEmpty() ? tr("Sans titre") : QFileInfo(m_projet).fileName()),
                      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    boite.setDefaultButton(QMessageBox::Save);
    boite.button(QMessageBox::Save)->setText(tr("Enregistrer"));
    boite.button(QMessageBox::Discard)->setText(tr("Ne pas enregistrer"));
    const int r = boite.exec();
    if (r == QMessageBox::Save)
        return enregistrerProjet(false);
    return r == QMessageBox::Discard;
}

void Fenetre::nouveauProjet()
{
    if (!fermerProjet())
        return;
    reglagesMontage(true); // format du nouveau montage (« Automatique » : comme le premier clip)
}

void Fenetre::reglagesMontage(bool nouveau)
{
    m_moteur->pause();
    const bool vide = m_moteur->clips().isEmpty();
    DialogueMontage d(m_moteur->tailleImage(), m_moteur->ipsNum(), m_moteur->ipsDen(), vide && !m_moteur->profilFixe(),
                      vide, this);
    if (d.exec() != QDialog::Accepted)
        return;
    const QSize avant = m_moteur->tailleImage();
    if (!m_moteur->reglerMontage(d.taille(), d.ipsNum(), d.ipsDen(), d.automatique()))
        return;
    if (!vide && m_moteur->tailleImage() != avant) {
        m_medias->tailleMotion(); // titres de Pixane Motion : recalculés à la nouvelle taille, pas agrandis
        // clips déjà posés qui n'ont plus la taille du montage : demander comment les placer (comme à la pose)
        QVector<ClipPose> autres;
        QString premier;
        for (const ClipPose &c : m_moteur->clips())
            if (!c.estSon && !c.estTitre && !c.chemin.isEmpty() && m_moteur->tailleDifferente(c.chemin)) {
                autres << c;
                if (premier.isEmpty())
                    premier = c.chemin;
            }
        if (!autres.isEmpty()) {
            DialogueCadrage dc(*m_moteur, premier, this, int(autres.size()));
            if (dc.exec() == QDialog::Accepted) {
                m_moteur->commencerLot();
                bool change = false;
                for (const ClipPose &c : std::as_const(autres))
                    change |= m_moteur->reglerCadrage(c.id, dc.cle());
                m_moteur->finirLot(change ? tr("Taille des clips dans le montage") : QString());
            }
        }
    }
    if (d.automatique())
        statusBar()->showMessage(tr("Montage automatique : le premier clip vidéo posé décidera de la taille et de la "
                                    "cadence."),
                                 8000);
    else
        statusBar()->showMessage(tr("Montage en %1 × %2.").arg(d.taille().width()).arg(d.taille().height()), 8000);
    Q_UNUSED(nouveau)
}

struct Fenetre::ProjetFerme {
    QJsonObject json;
    Moteur::Historique historique;
    QString projet;
};

QString Fenetre::nomProjetFerme() const
{
    if (m_fermes.isEmpty())
        return {};
    return m_fermes.last()->projet.isEmpty() ? tr("Sans titre") : QFileInfo(m_fermes.last()->projet).fileName();
}

std::shared_ptr<Fenetre::ProjetFerme> Fenetre::instantaneProjet()
{
    Moteur::Historique h = m_moteur->historique();
    if (m_moteur->clips().isEmpty() && h.etat == 0 && m_projet.isEmpty() && m_medias->chemins().isEmpty())
        return {}; // rien à garder (montage vide jamais touché)
    QJsonObject o = projetVersJson(m_projet.isEmpty() ? QString() : QFileInfo(m_projet).absolutePath());
    o.insert("projet", QDir::fromNativeSeparators(m_projet));
    Moteur::refermer(h); // ses fichiers peuvent être effacés ou déplacés ; rouverts si on le rouvre
    return std::make_shared<ProjetFerme>(ProjetFerme{o, h, m_projet});
}

bool Fenetre::rendreProjet(const ProjetFerme &p)
{
    const QString fichier = dossiers::travail(QStringLiteral("projets-fermes")) + QStringLiteral("/rouvrir.pixvid");
    if (!ecrireProjet(fichier, p.json) || !chargerProjet(fichier, true)) {
        QFile::remove(fichier);
        return false;
    }
    QFile::remove(fichier);
    m_moteur->reprendreHistorique(p.historique); // ses annulations continuent ; « modifié » comme avant
    m_projet = p.projet;
    majTitre();
    majEdition();
    return true;
}

void Fenetre::garderProjetFerme()
{
    const auto p = instantaneProjet();
    if (!p)
        return;
    m_fermes << p;
    while (m_fermes.size() > 5) // les 5 derniers
        m_fermes.removeFirst();
    majEdition();
}

bool Fenetre::rouvrirProjetFerme()
{
    if (m_retouche || m_fermes.isEmpty() || !demanderEnregistrer())
        return false;
    const ProjetFerme p = *m_fermes.takeLast();
    if (!rendreProjet(p))
        return false;
    statusBar()->showMessage(tr("Projet fermé rouvert : %1")
                                 .arg(p.projet.isEmpty() ? tr("Sans titre") : QFileInfo(p.projet).fileName()),
                             5000);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Modifier le montage d'une exportation de la file sur la ligne de temps

struct Fenetre::Retouche {
    int id = 0;               // exportation de la file
    QString nom;              // son fichier, pour les messages
    QString fichier, prereglage;
    QJsonObject reglages;     // ceux de la fenêtre « Modifier », appliqués à la mise à jour
    std::shared_ptr<ProjetFerme> cote; // montage mis de côté (nul : il était vide)
    int etat = 0;             // numéro d'état juste après l'ouverture : pas de question si rien n'a changé
};

void Fenetre::commencerRetouche(int id, const QString &fichier, const QString &prereglage, const QJsonObject &reglages)
{
    const FileExport::Tache *t = m_exports->tache(id);
    if (m_retouche || !t)
        return;
    const QString copie = FileExport::projetDe(t->montage);
    if (!QFileInfo::exists(copie)) {
        QMessageBox::information(this, tr("Modifier le montage"),
                                 tr("Cette exportation a été ajoutée à la file avant cette nouveauté : son montage ne peut "
                                    "pas être rouvert sur la ligne de temps."));
        return;
    }
    m_moteur->pause();
    sauvegardeAuto(); // le montage en cours, s'il n'est pas enregistré : retrouvé même après une coupure de courant
    auto r = std::make_shared<Retouche>();
    r->id = id;
    r->nom = QFileInfo(t->fichier).fileName();
    r->fichier = fichier;
    r->prereglage = prereglage;
    r->reglages = reglages;
    r->cote = instantaneProjet();
    if (!chargerProjet(copie, true)) {
        if (r->cote)
            rendreProjet(*r->cote);
        return;
    }
    m_projet.clear(); // Ctrl+S demande un nom : jamais par-dessus le projet d'où vient ce montage
    r->etat = m_moteur->numeroEtat();
    m_retouche = r;
    m_texteRetouche->setText(tr("Vous modifiez le montage de l'exportation « %1 ». Votre montage en cours est mis de côté : "
                                "il revient tel quel à la fin.").arg(r->nom));
    m_barreRetouche->show();
    majTitre();
    majEdition();
    statusBar()->showMessage(tr("Montage de l'exportation ouvert : %1").arg(r->nom), 5000);
}

bool Fenetre::finirRetouche(bool mettreAJour)
{
    if (!m_retouche)
        return true;
    m_moteur->pause();
    const auto r = m_retouche;
    if (mettreAJour) {
        const FileExport::Tache *t = m_exports->tache(r->id);
        if (!t || !m_exports->modifiable(r->id)) {
            QMessageBox::warning(this, tr("Mettre à jour l'exportation"),
                                 tr("Cette exportation n'est plus dans la file. Exportez ce montage avec Fichier > Exporter…, "
                                    "ou abandonnez les changements."));
            return false;
        }
        if (m_moteur->duree() <= 0) {
            QMessageBox::warning(this, tr("Mettre à jour l'exportation"), tr("Le montage est vide."));
            return false;
        }
        exportation::Reglages reglages = exportation::Reglages::depuis(r->reglages);
        QJsonObject reglagesTache = r->reglages;
        QString note;
        Moteur::SonCopiable copie;
        if (reglages.son == QLatin1String("copie")) {
            copie = m_moteur->sonCopiable();
            if (!copie.possible) { // son retouché : il ne peut plus être recopié tel quel
                reglages.son = QStringLiteral("aac");
                const QJsonValue infos = reglagesTache.value("infos");
                reglagesTache = reglages.json();
                reglagesTache["infos"] = infos;
                note = tr(" Le son d'origine ne peut plus être recopié tel quel : il sera recalculé en AAC.");
            } else {
                reglagesTache["codec_copie"] = copie.codec;
            }
        }
        const hdr::Controle controleHdr = m_moteur->controleHdr();
        reglagesTache.remove("hdr");
        if (!controleHdr.genre.isEmpty())
            reglagesTache["hdr"] = controleHdr.json();
        if (!reglages.lumiere.isEmpty() && (!controleHdr.possible() || controleHdr.genre != reglages.lumiere)) {
            note += tr(" Le montage ne peut plus être exporté en %1 (%2) : il sera en couleurs normales.")
                        .arg(hdr::nom(reglages.lumiere), controleHdr.bloque.join(QStringLiteral(", ")));
            reglages.lumiere.clear();
            reglagesTache["lumiere"] = QString();
        }
        const QSize taille = exportation::tailleExport(m_moteur->tailleImage(), m_moteur->rapportAffichage(), reglages);
        const QString montage = t->montage, nouveau = t->montage + QStringLiteral(".nouveau");
        QFile::remove(nouveau);
        if (!m_moteur->enregistrerMontage(nouveau)
            || (taille != m_moteur->tailleImage() && !exportation::adapterTaille(nouveau, taille))) {
            QFile::remove(nouveau);
            QMessageBox::warning(this, tr("Mettre à jour l'exportation"), tr("Impossible de préparer l'exportation."));
            return false;
        }
        QFile::remove(montage);
        if (!QFile::rename(nouveau, montage)) {
            QMessageBox::warning(this, tr("Mettre à jour l'exportation"),
                                 tr("Impossible de remplacer le montage :\n%1").arg(QDir::toNativeSeparators(montage)));
            return false;
        }
        ecrireProjet(FileExport::projetDe(montage), projetVersJson(QString()));
        QStringList proprietes = exportation::proprietes(reglages, taille, m_moteur->ips());
        if (!reglages.lumiere.isEmpty())
            proprietes += controleHdr.proprietes();
        if (etiquettes::formatPossible(reglages.format))
            proprietes += etiquettes::proprietes(etiquettes::Infos::depuis(reglagesTache.value("infos").toObject()));
        if (reglages.son == QLatin1String("copie"))
            proprietes += exportation::proprietesCopie(copie.fichier, copie.entree, copie.duree, copie.debut);
        // nom montré dans la file : taille de l'image d'après ce montage-ci
        static const QRegularExpression dimensions(QStringLiteral("\\d+ × \\d+"));
        QString prereglage = r->prereglage;
        prereglage.replace(dimensions, QStringLiteral("%1 × %2").arg(taille.width()).arg(taille.height()));
        if (!m_exports->modifier(r->id, r->fichier, proprietes, prereglage, reglagesTache)) {
            QMessageBox::warning(this, tr("Mettre à jour l'exportation"), tr("Cette exportation ne peut plus être modifiée."));
            return false;
        }
        statusBar()->showMessage(tr("Exportation mise à jour : %1.").arg(QFileInfo(r->fichier).fileName()) + note, 8000);
    }
    // le montage mis de côté revient tel qu'il était
    m_retouche.reset();
    m_barreRetouche->hide();
    if (!r->cote || !rendreProjet(*r->cote)) {
        m_moteur->vider();
        m_medias->vider();
        m_infos = {};
        m_projet.clear();
        majTitre();
        majEdition();
    }
    return true;
}

void Fenetre::abandonnerRetouche()
{
    if (!m_retouche)
        return;
    if (m_moteur->numeroEtat() != m_retouche->etat
        && QMessageBox::question(this, tr("Abandonner les changements"),
                                 tr("Abandonner les changements faits au montage de l'exportation « %1 » ? L'exportation "
                                    "garde son montage d'avant.").arg(m_retouche->nom))
               != QMessageBox::Yes)
        return;
    finirRetouche(false);
}

bool Fenetre::sortirRetouche()
{
    if (!m_retouche)
        return true;
    if (m_extinction) // personne devant l'écran : les changements vont dans l'exportation (gardée pour plus tard)
        return finirRetouche(true) || finirRetouche(false);
    QMessageBox boite(QMessageBox::Question, QStringLiteral("Pixane Video"),
                      tr("Vous modifiez le montage de l'exportation « %1 ».").arg(m_retouche->nom), QMessageBox::NoButton, this);
    boite.setInformativeText(tr("Votre montage mis de côté revient ensuite tel quel."));
    auto *maj = boite.addButton(tr("Mettre à jour l'exportation"), QMessageBox::AcceptRole);
    auto *abandon = boite.addButton(tr("Abandonner les changements"), QMessageBox::DestructiveRole);
    boite.addButton(QMessageBox::Cancel);
    boite.setDefaultButton(maj);
    boite.exec();
    if (boite.clickedButton() == maj)
        return finirRetouche(true);
    if (boite.clickedButton() == abandon)
        return finirRetouche(false);
    return false;
}

int Fenetre::essaiRetouche(const QString &video, const QString &dossier)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
        erreurs += !ok;
    };
    auto image = [this] { // le clip d'image du montage ouvert
        for (const ClipPose &c : m_moteur->clips())
            if (!c.estSon)
                return c;
        return ClipPose{};
    };
    auto contenu = [](const QString &f) {
        QFile x(f);
        return x.open(QIODevice::ReadOnly) ? x.readAll() : QByteArray();
    };
    ajouterALaLigneDeTemps({video});
    verifier(image().id && m_moteur->deplacer(image().id, 50), "clip posé à 50");
    // ajout à la file, comme « Exporter » (montage non enregistré)
    const QString montage = dossiers::travail(QStringLiteral("exports")) + QStringLiteral("/essai-retouche.mlt");
    const exportation::Reglages r = exportation::prereglage(QStringLiteral("famille")).r;
    const QSize taille = exportation::tailleExport(m_moteur->tailleImage(), m_moteur->rapportAffichage(), r);
    verifier(m_moteur->enregistrerMontage(montage) && (taille == m_moteur->tailleImage() || exportation::adapterTaille(montage, taille))
                 && ecrireProjet(FileExport::projetDe(montage), projetVersJson(QString())),
             "montage de l'exportation et copie de son projet");
    const QString sortie = dossier + QStringLiteral("/essai-retouche.mp4");
    const int ex = m_exports->ajouter(sortie, montage, exportation::proprietes(r, taille, m_moteur->ips()), QStringLiteral("Famille"), r.json());
    verifier(m_exports->tache(ex) && m_exports->tache(ex)->etat == FileExport::Etat::Attente, "exportation en attente dans la file");
    const QByteArray avant = contenu(montage);

    m_moteur->deplacer(image().id, 80); // on continue à monter, sans enregistrer
    const int etatEnCours = m_moteur->numeroEtat();
    commencerRetouche(ex, sortie, QStringLiteral("Famille"), r.json());
    verifier(m_retouche && m_barreRetouche->isVisibleTo(this) && image().debut == 50,
             QStringLiteral("Modifier le montage : celui de l'exportation (clip à %1, attendu 50)").arg(image().debut));
    verifier(windowTitle().startsWith(tr("Montage de l'exportation")), "titre de la fenêtre : montage de l'exportation");
    for (int i = 0; i < 20; ++i)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    grab().save(dossier + QStringLiteral("/retouche.png")); // la barre au-dessus de l'aperçu
    verifier(!rouvrirProjetFerme() && m_retouche, "Ctrl+Z ne rouvre pas d'autre projet pendant la modification");
    m_moteur->deplacer(image().id, 120);
    verifier(finirRetouche(true) && !m_retouche && !m_barreRetouche->isVisibleTo(this), "Mettre à jour l'exportation");
    verifier(image().debut == 80 && m_moteur->modifie() && m_moteur->numeroEtat() == etatEnCours,
             QStringLiteral("montage mis de côté rendu tel quel (clip à %1, attendu 80 ; non enregistré)").arg(image().debut));
    verifier(m_moteur->annuler() && image().debut == 50, "son historique continue (Ctrl+Z : clip à 50)");
    m_moteur->retablir();
    verifier(contenu(montage) != avant && m_exports->tache(ex) && m_exports->tache(ex)->etat == FileExport::Etat::Attente,
             "le montage de l'exportation a changé, elle attend toujours");
    QSize t2;
    double rapport = 0, ips = 0;
    int duree = 0;
    const bool profil = exportation::profilMontage(montage, &t2, &rapport, &ips, &duree);
    verifier(profil && t2 == taille && duree > 0,
             QStringLiteral("profil du montage de la ligne : %1 × %2, %3 images").arg(t2.width()).arg(t2.height()).arg(duree));

    // abandon : rien ne change
    const QByteArray apres = contenu(montage);
    commencerRetouche(ex, sortie, QStringLiteral("Famille"), r.json());
    verifier(m_retouche && image().debut == 120, QStringLiteral("rouvert avec la mise à jour (clip à %1, attendu 120)").arg(image().debut));
    m_moteur->deplacer(image().id, 200);
    verifier(finirRetouche(false) && image().debut == 80 && contenu(montage) == apres, "Abandonner : exportation inchangée, montage rendu");

    // montage en cours vide : rendu vide
    m_moteur->marquerEnregistre();
    verifier(fermerProjet() && m_moteur->clips().isEmpty(), "montage fermé (vide)");
    commencerRetouche(ex, sortie, QStringLiteral("Famille"), r.json());
    verifier(m_retouche && image().debut == 120, "rouvert depuis un montage vide");
    verifier(finirRetouche(false) && m_moteur->clips().isEmpty() && m_projet.isEmpty(), "rendu vide");

    // file enregistrée (.pixfile) : la copie du projet suit le montage, et revient en rouvrant la file
    const QString pixfile = dossier + QStringLiteral("/essai-retouche.pixfile");
    QString erreur;
    verifier(m_exports->enregistrerFile(pixfile, &erreur), QStringLiteral("file enregistrée %1").arg(erreur));
    const QStringList copies = QDir(dossier + QStringLiteral("/essai-retouche-montages")).entryList({QStringLiteral("*.pixvid")});
    verifier(copies.size() == 1, QStringLiteral("copie du projet à côté de la file (%1)").arg(copies.size()));
    // retirée de la file : montage et copie effacés
    m_exports->annuler(ex);
    m_exports->retirer(ex);
    verifier(!QFileInfo::exists(montage) && !QFileInfo::exists(FileExport::projetDe(montage)), "ligne retirée : montage et copie effacés");
    const int n = m_exports->ouvrirFile(pixfile, &erreur);
    int rouverte = 0;
    for (int i = 1; i < ex + 10 && !rouverte; ++i)
        if (const FileExport::Tache *t = m_exports->tache(i); t && i != ex && t->fichier == sortie)
            rouverte = i;
    verifier(n == 1 && rouverte && QFileInfo::exists(FileExport::projetDe(m_exports->tache(rouverte)->montage)),
             "file rouverte : la copie du projet est revenue");
    if (rouverte) {
        commencerRetouche(rouverte, sortie, QStringLiteral("Famille"), r.json());
        verifier(m_retouche && image().debut == 120, "file rouverte : montage modifiable (clip à 120)");
        finirRetouche(false);
        m_exports->annuler(rouverte);
        m_exports->retirer(rouverte);
    }
    m_moteur->marquerEnregistre();
    QFile::remove(pixfile);
    QDir(dossier + QStringLiteral("/essai-retouche-montages")).removeRecursively();
    return erreurs;
}

int Fenetre::essaiRouvrir(const QString &video, const QString &dossier)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const char *quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", quoi);
        erreurs += !ok;
    };
    ajouterALaLigneDeTemps({video});
    const int id = m_moteur->clips().isEmpty() ? 0 : m_moteur->clips().first().id;
    verifier(id && m_moteur->deplacer(id, 50), "clip posé puis déplacé");
    const QString chemin = dossier + QStringLiteral("/essai-rouvrir.pixvid");
    verifier(ecrireProjet(chemin, projetVersJson(dossier)), "projet enregistré");
    m_projet = chemin;
    m_moteur->marquerEnregistre();
    m_moteur->deplacer(id, 80); // modification enregistrée nulle part
    m_moteur->marquerEnregistre(); // (pas de question « Enregistrer ? » pendant l'essai)
    verifier(fermerProjet() && m_moteur->clips().isEmpty() && m_projet.isEmpty(), "projet fermé : montage vide");
    QFile::remove(video + QStringLiteral(".x")); // reste d'un essai interrompu : Windows refuserait le renommage
    bool libre = false; // une vignette ou une forme d'onde peut finir de se calculer : 5 secondes au plus
    QElapsedTimer attente;
    attente.start();
    while (!(libre = QFile::rename(video, video + QStringLiteral(".x"))) && attente.elapsed() < 5000)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    std::printf("        fichier libre après %d ms\n", int(attente.elapsed()));
    verifier(libre && QFile::rename(video + QStringLiteral(".x"), video), "projet fermé : son fichier n'est plus tenu par Pixane Video");
    verifier(m_aAnnuler->isEnabled() && m_aAnnuler->text().contains(QStringLiteral("essai-rouvrir")),
             "Annuler propose de rouvrir le projet fermé");
    annulerTout();
    verifier(m_moteur->clips().size() >= 1 && m_moteur->clip(id).debut == 80 && m_projet == chemin,
             "Ctrl+Z : projet rouvert tel qu'il était (clip à 80, même fichier)");
    const bool parti = QFile::rename(video, video + QStringLiteral(".x"));
    if (parti)
        QFile::rename(video + QStringLiteral(".x"), video);
    verifier(!parti, "projet rouvert : son fichier est de nouveau protégé");
    annulerTout();
    verifier(m_moteur->clip(id).debut == 50, "Ctrl+Z suivant : ses propres annulations continuent (clip à 50)");
    m_moteur->marquerEnregistre();
    fermerProjet(); // ce que fait « Nouveau projet » avant de demander le format (fenêtre évitée pendant l'essai)
    verifier(m_moteur->clips().isEmpty(), "fermé de nouveau : vide");
    annulerTout();
    verifier(m_moteur->clips().size() >= 1 && m_moteur->clip(id).debut == 50,
             "Ctrl+Z : rouvert à l'endroit de son historique où on l'avait laissé (clip à 50)");
    m_moteur->marquerEnregistre();
    QFile::remove(chemin);
    return erreurs;
}

void Fenetre::annulerTout()
{
    if (m_moteur->peutAnnuler())
        m_moteur->annuler();
    else
        rouvrirProjetFerme();
}

bool Fenetre::fermerProjet()
{
    if (!sortirRetouche() || !demanderEnregistrer())
        return false;
    garderProjetFerme();
    oublierSessionAssistant();
    m_moteur->pause();
    m_moteur->vider();
    m_medias->vider();
    m_infos = {};
    m_projet.clear();
    QFile::remove(fichierAuto());
    majTitre();
    return true;
}

bool Fenetre::chargerProjet(const QString &chemin, bool recuperation)
{
    jb::ecrire(jb::Partie::Projet, jb::Niveau::Info, "ouvrir le %s%s", jb::pseudonyme("projet", chemin.toLower().toStdString()).c_str(), recuperation ? " (récupération)" : "");
    jb::Chrono chrono("ouverture du projet", 5000);
    QFile f(chemin);
    QJsonParseError erreur{};
    const QJsonDocument doc = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll(), &erreur)
                                                         : QJsonDocument();
    const QJsonObject o = doc.object();
    if (o.value("format").toString() != QLatin1String("Pixane Video")) {
        QMessageBox::warning(this, tr("Ouvrir un projet"),
                             tr("Ce fichier n'est pas un projet Pixane Video, ou il est abîmé :\n%1")
                                 .arg(QDir::toNativeSeparators(chemin)));
        return false;
    }
    if (o.value("version").toInt() > VERSION_FORMAT)
        QMessageBox::information(this, tr("Ouvrir un projet"),
                                 tr("Ce projet vient d'une version plus récente de Pixane Video (%1) : certains "
                                    "réglages peuvent manquer.")
                                     .arg(o.value("logiciel").toString()));
    // le projet d'origine (pour une sauvegarde automatique récupérée)
    const QString projet = recuperation ? o.value("projet").toString() : chemin;
    const QString dossier = QFileInfo(projet.isEmpty() ? chemin : projet).absolutePath();

    if (!recuperation)
        garderProjetFerme(); // le projet remplacé reste rouvrable par Ctrl+Z
    m_ouvertureProjet = projet.isEmpty() ? chemin : projet;
    auto finOuverture = qScopeGuard([this] {
        m_ouvertureProjet.clear();
        majTitre();
    });
    majTitre();
    oublierSessionAssistant();
    m_moteur->pause();
    m_medias->vider();
    QStringList medias;
    for (const QJsonValue &v : o.value("medias").toArray())
        if (QFileInfo::exists(v.toString()))
            medias << v.toString();
    QJsonObject montage = o.value("montage").toObject();
    projets_motion::retrouver(montage, this, false, dossier); // titres de Pixane Motion dont le fichier calculé a été effacé
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QStringList manquants;
    const bool ok = m_moteur->depuisJson(montage, dossier, &manquants);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        m_moteur->vider();
        m_projet.clear(); // le montage est vide : il ne doit pas s'enregistrer dans l'ancien projet
        m_infos = {};
        finOuverture.dismiss();
        m_ouvertureProjet.clear();
        majTitre();
        QMessageBox::warning(this, tr("Ouvrir un projet"), tr("Le projet est abîmé : impossible de le lire."));
        return false;
    }
    m_projet = projet; // tout de suite : MÉDIAS peut mettre longtemps à se remplir
    m_infos = o.value("infos").toObject();
    m_medias->importer(medias);
    if (recuperation)
        m_moteur->marquerNonEnregistre(); // à enregistrer : la sauvegarde automatique n'est pas le projet
    else
        ajouterRecent(chemin);
    m_ligneTemps->ajusterAuMontage();
    finOuverture.dismiss();
    m_ouvertureProjet.clear();
    majTitre();
    if (!manquants.isEmpty()) {
        manquants.sort();
        QMessageBox::warning(
            this, tr("Ouvrir un projet"),
            tr("%n fichier(s) introuvable(s) : leurs clips ont été retirés du montage.\n"
               "(Si les fichiers ont été déplacés, remettez-les à leur place puis rouvrez le projet sans l'enregistrer.)",
               nullptr, int(manquants.size()))
                + "\n\n" + manquants.mid(0, 15).join('\n') + (manquants.size() > 15 ? "\n…" : ""));
    }
    return true;
}

void Fenetre::ouvrirProjet(const QString &cheminDonne)
{
    if (!sortirRetouche() || !demanderEnregistrer())
        return;
    QString chemin = cheminDonne;
    if (chemin.isEmpty()) {
        const QString depart = m_projet.isEmpty() ? dossierProjets() : QFileInfo(m_projet).absolutePath();
        chemin = QFileDialog::getOpenFileName(this, tr("Ouvrir un projet"), depart, filtreProjets());
        if (chemin.isEmpty())
            return;
    }
    if (chargerProjet(chemin, false)) {
        QFile::remove(fichierAuto());
        menage::toucher(gardesTravail()); // ses fichiers de travail ont servi aujourd'hui
    }
}

void Fenetre::rassemblerProjet()
{
    if (!sortirRetouche())
        return;
    m_moteur->pause();
    const QJsonObject projet = projetVersJson(QString());
    qint64 taille = 0;
    const QStringList l = rassembler::fichiers(projet, &taille);
    if (l.isEmpty()) {
        QMessageBox::information(this, tr("Rassembler le projet"), tr("Le projet n'utilise encore aucun fichier."));
        return;
    }
    const QString nom = m_projet.isEmpty() ? tr("Mon film") : QFileInfo(m_projet).completeBaseName();
    const QString dossier = QFileDialog::getExistingDirectory(
        this, tr("Rassembler le projet : dossier où tout copier"), dossierProjets());
    if (dossier.isEmpty())
        return;
    const QString cible = QDir(dossier).filePath(nom);
    if (QMessageBox::question(this, tr("Rassembler le projet"),
                              tr("Copier le projet et ses %n fichier(s) (%1) dans :\n%2\n\n"
                                 "Les fichiers d'origine ne sont pas touchés.", nullptr, int(l.size()))
                                  .arg(QLocale().formattedDataSize(taille), QDir::toNativeSeparators(cible)))
        != QMessageBox::Yes)
        return;
    if (QStorageInfo(dossier).bytesAvailable() < taille) {
        QMessageBox::warning(this, tr("Rassembler le projet"),
                             tr("Pas assez de place sur ce disque (%1 nécessaires).")
                                 .arg(QLocale().formattedDataSize(taille)));
        return;
    }
    QProgressDialog progression(tr("Copie des fichiers…"), tr("Annuler"), 0, 1000, this);
    progression.setWindowTitle(tr("Rassembler le projet"));
    progression.setWindowModality(Qt::WindowModal);
    progression.setMinimumDuration(0);
    const rassembler::Bilan b = rassembler::rassembler(projet, cible, nom + EXTENSION, [&](qint64 fait, qint64 total) {
        progression.setValue(total > 0 ? int(fait * 1000 / total) : 0);
        QCoreApplication::processEvents();
        return !progression.wasCanceled();
    });
    progression.close();
    if (b.annule)
        return;
    if (!b.fini) {
        QMessageBox::warning(this, tr("Rassembler le projet"), b.erreur);
        return;
    }
    QString texte = tr("%n fichier(s) copié(s) (%1) avec le projet :\n%2", nullptr, b.fichiers)
                        .arg(QLocale().formattedDataSize(b.octets), QDir::toNativeSeparators(b.projet));
    if (!b.manquants.isEmpty())
        texte += QStringLiteral("\n\n") + tr("Introuvables (laissés de côté) :") + QLatin1Char('\n')
                 + b.manquants.mid(0, 10).join(QLatin1Char('\n'));
    texte += QStringLiteral("\n\n") + tr("Ouvrir le projet rassemblé ?");
    if (QMessageBox::question(this, tr("Rassembler le projet"), texte) == QMessageBox::Yes && demanderEnregistrer())
        chargerProjet(b.projet, false);
}

void Fenetre::ajouterRecent(const QString &chemin)
{
    QSettings r;
    QStringList l = r.value("projets/recents").toStringList();
    const QString propre = QDir::fromNativeSeparators(QFileInfo(chemin).absoluteFilePath());
    l.removeAll(propre);
    l.prepend(propre);
    r.setValue("projets/recents", l.mid(0, MAX_RECENTS));
}

void Fenetre::majRecents()
{
    m_menuRecents->clear();
    QStringList l = QSettings().value("projets/recents").toStringList();
    for (const QString &c : std::as_const(l)) {
        auto *a = m_menuRecents->addAction(QFileInfo(c).fileName(), this, [this, c] { ouvrirProjet(c); });
        a->setToolTip(QDir::toNativeSeparators(c));
        a->setStatusTip(QDir::toNativeSeparators(c));
        a->setEnabled(QFileInfo::exists(c));
    }
    if (l.isEmpty())
        m_menuRecents->addAction(tr("(aucun)"))->setEnabled(false);
    else {
        m_menuRecents->addSeparator();
        m_menuRecents->addAction(tr("Vider la liste"), this, [] { QSettings().remove("projets/recents"); });
    }
}

void Fenetre::preferences()
{
    DialoguePreferences d(this);
    if (auto *onglets = d.findChild<QTabWidget *>(); onglets && m_ongletPreferences >= 0)
        onglets->setCurrentIndex(std::min(m_ongletPreferences, onglets->count() - 1));
    // vider le dossier de travail efface aussi les copies allégées : arrêter celle en cours d'abord
    connect(&d, &DialoguePreferences::avantVider, m_proxys, &FileProxys::toutArreter);
    connect(&d, &DialoguePreferences::avantVider, m_detourage, &FileDetourage::toutArreter);
    connect(&d, &DialoguePreferences::avantVider, m_textes, &FileTextes::toutArreter);
    connect(&d, &DialoguePreferences::travailVide, this, [this] {
        m_moteur->oublierTitres();
        reglerProxys();
    });
    if (d.exec() != QDialog::Accepted)
        return;
    const bool travail = d.travailChange();
    const QString modeProxys = proxys::mode();
    const bool apparence = d.apparenceChangee();
    d.appliquer();
    majAssistant();
    // affichage : thème, icônes et pistes tout de suite ; langue et taille de l'interface au redémarrage
    if (d.modeTheme() != m_mode || apparence)
        choisirTheme(d.modeTheme()); // la police et la taille du texte suivent le thème, tout de suite
    if (d.icones() != tailleIcones())
        changerTailleIcones(d.icones());
    m_ligneTemps->setHauteurPistes(d.hauteurPistes());
    QSettings reglages;
    const bool nouvelleLangue = d.langueChoisie() != reglages.value("langue", langue::AUTO).toString()
                                || d.traductionChargee();
    const bool nouvelleEchelle = d.echelle() != echelleReglee();
    if (nouvelleLangue)
        reglages.setValue("langue", d.langueChoisie());
    if (nouvelleEchelle)
        reglages.setValue("echelle_interface", d.echelle());
    if ((nouvelleLangue || nouvelleEchelle)
        && QMessageBox::question(this, QStringLiteral("Pixane Video"),
                                 tr("La langue ou la taille de l'interface changera au prochain démarrage de Pixane "
                                    "Video.\n\nRedémarrer maintenant ?"))
               == QMessageBox::Yes) {
        QTimer::singleShot(0, this, &Fenetre::redemarrer);
        return;
    }
    if (travail) {
        m_moteur->oublierTitres(); // les titres sont refaits dans le nouveau dossier
        reglerProxys();
    } else if (proxys::mode() != modeProxys) {
        reglerProxys();
    }
    reglerSauvegardeAuto();
    statusBar()->showMessage(tr("Préférences enregistrées."), 3000);
}

void Fenetre::reglerProxys()
{
    // dossier de travail vidé ou changé : masques de détourage à refaire
    m_detourage->toutArreter();
    m_echecsDetourage.clear();
    m_textes->toutArreter();
    m_echecsTextes.clear();
    m_moteur->actualiser();
    verifierDetourages();
    verifierTextes();
    m_proxys->toutArreter();
    m_moteur->oublierProxys();
    Ondes::instance().oublier(); // formes d'onde : relues ou refaites
    Spectres::instance().oublier(); // spectres du visualiseur audio : pareil
    Vignettes::instance().oublier();
    m_medias->reemettre(); // copies redemandées selon le réglage (celles déjà faites resservent)
}

void Fenetre::reglerSauvegardeAuto()
{
    // Préférences : toutes les 1, 2, 5 ou 10 minutes, ou jamais (0)
    const int minutes = QSettings().value("projets/sauvegarde_minutes", 1).toInt();
    if (minutes > 0)
        m_autoSauvegarde->start(minutes * 60 * 1000);
    else
        m_autoSauvegarde->stop();
}

void Fenetre::sauvegardeAuto()
{
    // montage d'une exportation en modification : la sauvegarde garde le montage mis de côté (faite juste avant)
    if (m_retouche || !m_ouvertureProjet.isEmpty() || !m_moteur->modifie() || m_moteur->clips().isEmpty())
        return;
    QJsonObject o = projetVersJson(m_projet.isEmpty() ? QString() : QFileInfo(m_projet).absolutePath());
    o.insert("projet", QDir::fromNativeSeparators(m_projet));
    o.insert("date", QDateTime::currentDateTime().toString(Qt::ISODate));
    if (ecrireProjet(fichierAuto(), o))
        statusBar()->showMessage(tr("Sauvegarde automatique faite."), 2000);
}

void Fenetre::ouvrirDemande(const QStringList &fichiers)
{
    if (isMinimized())
        setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    raise();
    activateWindow();
    if (QApplication::activeModalWidget()) // une question ou un réglage est ouvert : on ne change rien dessous
        return;
    if (!m_ouvertureProjet.isEmpty()) { // un autre projet s'ouvre : après lui
        QTimer::singleShot(500, this, [this, fichiers] { ouvrirDemande(fichiers); });
        return;
    }
    QStringList medias;
    QString projet;
    for (const QString &f : fichiers) {
        if (!QFileInfo::exists(f))
            continue;
        if (!f.endsWith(EXTENSION, Qt::CaseInsensitive))
            medias << f;
        else if (projet.isEmpty())
            projet = f;
    }
    if (!projet.isEmpty() && QFileInfo(projet) != QFileInfo(m_projet) && sortirRetouche() && demanderEnregistrer())
        chargerProjet(projet, false);
    medias = ouvrirPacks(medias);
    if (!medias.isEmpty())
        m_medias->importer(medias);
}

void Fenetre::demarrerAvec(const QStringList &arguments)
{
    if (QSettings().value("maj_auto", false).toBool() && qEnvironmentVariableIsEmpty("PIXANE_CAPTURE"))
        QTimer::singleShot(8000, this, [this] { m_misesAJour->chercher(true); });
    // un projet donné au lancement (double-clic sur un .pixvid) est ouvert ; les autres fichiers vont dans MÉDIAS
    QStringList medias;
    QString projet;
    for (const QString &a : arguments) {
        if (!a.endsWith(EXTENSION, Qt::CaseInsensitive))
            medias << a;
        else if (projet.isEmpty())
            projet = a;
    }

    // Pixane Video ne s'est pas fermé normalement : proposer la sauvegarde automatique
    const QString autoSauve = fichierAuto();
    if (QFileInfo::exists(autoSauve)) {
        const QString quand = QLocale().toString(QFileInfo(autoSauve).lastModified(), QLocale::ShortFormat);
        m_questionMontage = true;
        const auto r = QMessageBox::question(
            this, QStringLiteral("Pixane Video"),
            tr("Pixane Video ne s'est pas fermé normalement.\n"
               "Récupérer le montage sauvegardé automatiquement (%1) ?")
                .arg(quand),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        m_questionMontage = false;
        if (m_fermee) // fermé sans réponse (mise à jour, arrêt de Windows) : la question revient au prochain démarrage
            return;
        if (r == QMessageBox::Yes && chargerProjet(autoSauve, true)) {
            projet.clear(); // le montage récupéré passe avant
        } else if (r == QMessageBox::No) {
            QFile::remove(autoSauve);
        }
    }
    if (!projet.isEmpty())
        chargerProjet(projet, false);
    medias = ouvrirPacks(medias);
    if (!medias.isEmpty())
        m_medias->importer(medias);
    reprendreExports();
    menage::lancer(gardesTravail()); // vieux fichiers du dossier de travail (Préférences > Dossiers)
}

// début du nom des fichiers du dossier de travail qui servent au montage ouvert (copies allégées, formes d'onde,
// vignettes, spectres : empreinte du média ; aperçu calculé : ses morceaux), protégés par le ménage
QStringList Fenetre::gardesTravail() const
{
    const QStringList importes = m_medias->chemins();
    QSet<QString> medias(importes.begin(), importes.end());
    for (const ClipPose &c : m_moteur->clipsDeplies())
        if (!c.chemin.isEmpty())
            medias.insert(c.chemin);
    QStringList r;
    for (const QString &m : std::as_const(medias))
        if (QFileInfo::exists(m))
            r << dossiers::empreinte(m);
    for (int k = 0; k < m_moteur->nombreMorceaux(); ++k)
        if (const QString f = m_moteur->fichierMorceau(k); !f.isEmpty())
            r << QFileInfo(f).fileName();
    return r;
}

void Fenetre::reprendreExports()
{
    // exportations pas finies la dernière fois (coupure du PC, plantage, ou « reprendre au prochain démarrage »)
    const QStringList listes = FileExport::listesInterrompues(dossiers::travail(QStringLiteral("exports")));
    int n = 0;
    for (const QString &l : listes)
        n += FileExport::nombreDansListe(l);
    if (n == 0) { // seulement des lignes finies gardées (Préférences > Montage) : remises sans question
        for (const QString &l : listes)
            m_exports->reprendre(l, false);
        return;
    }
    const auto r = QMessageBox::question(
        this, QStringLiteral("Pixane Video"),
        tr("%n exportation(s) n'ont pas été terminées la dernière fois.\n"
           "Les reprendre ? (Celle qui était en cours recommence depuis le début.)", nullptr, n),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (m_fermee) // fermé sans réponse : les listes restent, la question revient au prochain démarrage
        return;
    for (const QString &l : listes) {
        m_exports->reprendre(l, r == QMessageBox::Yes); // « Non » : les lignes finies gardées reviennent quand même
    }
    if (r == QMessageBox::Yes) {
        m_exports->demarrer(); // « Oui, les reprendre » : lancées à la main
        if (auto *dock = findChild<QDockWidget *>("dock_exports")) {
            dock->show();
            dock->raise();
        }
    }
}
