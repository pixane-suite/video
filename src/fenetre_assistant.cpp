// Fenêtre principale : pilotage par un assistant IA (voir assistant.h). Les commandes passent par les mêmes fonctions
// que la souris : tout est dans l'historique (Ctrl+Z). Au premier changement d'une session, un point de restauration est
// pris ; le panneau « Changements de l'assistant » les liste, avec « Garder » et « Tout refuser ».
#include "fenetre.h"
#include "autres_logiciels.h"

#include "assistant.h"
#include "pastille_couleur.h"
#include "dossiers.h"
#include "journal_bord.h"
#include "exportation.h"
#include "ligne_temps.h"
#include "medias.h"
#include "modeles_ia.h"
#include "moniteur.h"
#include "moteur.h"
#include "texte_efface.h"
#include "titres.h"
#include "transitions.h"

#include <QApplication>
#include <QBuffer>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QListWidget>
#include <QDesktopServices>
#include <QMessageBox>
#include <QUrl>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

struct Fenetre::EtatAssistant {
    bool session = false;
    Moteur::Instantane point; // montage au début de la session
    QDockWidget *dock = nullptr;
    QListWidget *liste = nullptr;
    QLabel *etat = nullptr;
    QPushButton *garder = nullptr, *refuser = nullptr;
};

namespace {

QJsonObject schema(const QJsonObject &proprietes, const QStringList &requis = {})
{
    QJsonObject s{{"type", "object"}, {"properties", proprietes}};
    if (!requis.isEmpty())
        s.insert("required", QJsonArray::fromStringList(requis));
    return s;
}
QJsonObject nombre(const QString &d) { return QJsonObject{{"type", "number"}, {"description", d}}; }
QJsonObject entier(const QString &d) { return QJsonObject{{"type", "integer"}, {"description", d}}; }
QJsonObject texte(const QString &d) { return QJsonObject{{"type", "string"}, {"description", d}}; }
QJsonObject booleen(const QString &d) { return QJsonObject{{"type", "boolean"}, {"description", d}}; }

QString json(const QJsonValue &v)
{
    return QString::fromUtf8(v.isArray() ? QJsonDocument(v.toArray()).toJson(QJsonDocument::Indented)
                                         : QJsonDocument(v.toObject()).toJson(QJsonDocument::Indented));
}

// réglages d'image modifiables par l'assistant (nom, membre, minimum, maximum)
struct ReglageEffet {
    const char *nom;
    double Effets::*membre;
    double mini, maxi;
};
const ReglageEffet REGLAGES_EFFETS[] = {
    {"luminosite", &Effets::luminosite, -100, 100}, {"contraste", &Effets::contraste, -100, 100},
    {"saturation", &Effets::saturation, 0, 200},    {"temperature", &Effets::temperature, -100, 100},
    {"teinte", &Effets::teinte, -100, 100},         {"flou", &Effets::flou, 0, 100},
    {"nettete", &Effets::nettete, 0, 100},          {"vignette", &Effets::vignette, 0, 100},
    {"grain", &Effets::grain, 0, 100},              {"debruit", &Effets::debruit, 0, 100},
    {"zoom", &Effets::zoom, 10, 1000},              {"x", &Effets::x, -100, 100},
    {"y", &Effets::y, -100, 100},                   {"rotation", &Effets::rotation, -360, 360},
    {"opacite", &Effets::opacite, 0, 100},
    // ajoutés le 21/12/2026 : recadrage, Ken Burns (fin du clip), glitch, fond vert, masque, force de la LUT
    {"gauche", &Effets::gauche, 0, 95},             {"droite", &Effets::droite, 0, 95},
    {"haut", &Effets::haut, 0, 95},                 {"bas", &Effets::bas, 0, 95},
    {"zoomFin", &Effets::zoomFin, 10, 1000},        {"xFin", &Effets::xFin, -100, 100},
    {"yFin", &Effets::yFin, -100, 100},             {"glitch", &Effets::glitch, 0, 100},
    {"tolerance", &Effets::tolerance, 0, 100},      {"douceurFond", &Effets::douceurFond, 0, 100},
    {"reflet", &Effets::reflet, 0, 100},            {"masqueX", &Effets::masqueX, -50, 150},
    {"masqueY", &Effets::masqueY, -50, 150},        {"masqueL", &Effets::masqueL, 1, 300},
    {"masqueH", &Effets::masqueH, 1, 300},          {"masqueDouceur", &Effets::masqueDouceur, 0, 100},
    {"forceLut", &Effets::forceLut, 0, 100},
};

} // namespace

void Fenetre::creerAssistant()
{
    m_assistantEtat = std::make_shared<EtatAssistant>();
    connect(m_moteur, &Moteur::fichiersLiberes, this, [this] { // fichiers retirés : pas tenus par le point de restauration
        m_moteur->refermer(m_assistantEtat->point);
    });
    auto &e = *m_assistantEtat;
    e.dock = new QDockWidget(tr("Changements de l'assistant"), this);
    e.dock->setObjectName("dock_assistant");
    auto *w = new QWidget(e.dock);
    auto *l = new QVBoxLayout(w);
    e.etat = new QLabel(w);
    e.etat->setWordWrap(true);
    e.etat->setObjectName("discret");
    e.liste = new QListWidget(w);
    e.garder = new QPushButton(tr("Garder"), w);
    e.garder->setToolTip(tr("Garde tous les changements de l'assistant (Ctrl+Z annule toujours le dernier)"));
    e.refuser = new QPushButton(tr("Tout refuser"), w);
    e.refuser->setToolTip(tr("Remet le montage comme il était avant le premier changement de l'assistant (Ctrl+Z "
                             "rétablit les changements refusés)"));
    auto *boutons = new QHBoxLayout;
    boutons->addWidget(e.garder);
    boutons->addWidget(e.refuser);
    boutons->addStretch(1);
    l->addWidget(e.etat);
    l->addWidget(e.liste, 1);
    l->addLayout(boutons);
    e.dock->setWidget(w);
    addDockWidget(Qt::RightDockWidgetArea, e.dock);
    e.dock->hide();
    const auto finir = [this] {
        auto &e = *m_assistantEtat;
        e.session = false;
        e.liste->clear();
        e.garder->setEnabled(false);
        e.refuser->setEnabled(false);
        e.etat->setText(tr("Aucun changement en attente. Le prochain changement de l'assistant prendra un nouveau point "
                           "de restauration."));
    };
    connect(e.garder, &QPushButton::clicked, this, finir);
    connect(e.refuser, &QPushButton::clicked, this, [this, finir] {
        m_moteur->pause();
        m_moteur->restaurer(m_assistantEtat->point, tr("Refuser les changements de l'assistant"));
        statusBar()->showMessage(tr("Montage remis comme avant l'assistant (Ctrl+Z pour retrouver ses changements)."), 8000);
        finir();
    });
    finir();
    creerOutilsAssistant();
    majAssistant();
}

void Fenetre::majAssistant()
{
    JB_INFO("assistant : %s", assistant::actif() ? "activé" : "désactivé (Préférences > IA)");
    if (!assistant::actif()) {
        if (m_assistant)
            m_assistant->arreter();
        majPastilleAssistant();
        return;
    }
    if (!m_assistant) {
        m_assistant = new assistant::Serveur(this);
        m_assistant->outils = m_outilsAssistant;
        m_assistant->instructions = QStringLiteral(
            "You are controlling Pixane Video, a video editor open on the user's computer. Times are in seconds. Call "
            "read_timeline first to get track names (V1, V2 = video, A1, A2 = audio) and clip ids, and again after "
            "changes. Every change is in the editor's undo history (Ctrl+Z) and listed in the panel \"Changements de "
            "l'assistant\" where the user can keep or refuse them all. Files must be given as full Windows paths. Automatic "
            "subtitles open a window for the user to confirm. To erase a text, logo or element from a clip, use "
            "ai_remove_text (find_text finds the text by itself), then ai_removal_status, then view_frame at several "
            "times. WAY OF WORKING: always use Pixane Video's own tools first and check the result with view_frame. Only "
            "if it is still not clean enough (try other zones, mode block or rectangle, or a shorter part), you may do "
            "better with your own means on this computer (for example ffmpeg or a Python script), write the result to a "
            "new video file and bring it back with import_media / place_clip, so that it stays in the editor and can be "
            "undone; tell the user what you did and why. Never change or delete the user's original files. Answer the "
            "user in their language.");
        m_assistant->executer = [this](const QString &nom, const QJsonObject &a) { return executerAssistant(nom, a); };
        connect(m_assistant, &assistant::Serveur::presence, this, [this](int n) {
            if (n > 0) {
                m_problemeAssistant.clear();
                if (!m_connexionAssistant.isValid())
                    m_connexionAssistant = QTime::currentTime();
            } else {
                m_connexionAssistant = QTime(); // la prochaine connexion aura sa propre heure
            }
            majPastilleAssistant();
        });
        connect(m_assistant, &assistant::Serveur::refuse, this, [this] {
            m_problemeAssistant = tr("Une demande a été refusée (clé fausse) : relancez l'assistant.");
            majPastilleAssistant();
        });
        connect(m_assistant, &assistant::Serveur::connecte, this, [this](const QString &client) {
            m_clientAssistant = assistant::nomClient(client);
            m_connexionAssistant = QTime::currentTime();
            statusBar()->showMessage(tr("Un assistant IA est connecté à Pixane Video (%1).").arg(m_clientAssistant), 8000);
            majPastilleAssistant();
        });
    }
    if (!m_assistant->demarrer()) {
        m_problemeAssistant = tr("L'assistant IA ne peut pas être branché : aucun port libre sur cet ordinateur.");
        statusBar()->showMessage(m_problemeAssistant, 8000);
    } else if (m_problemeAssistant.contains(QLatin1String("port"))) {
        m_problemeAssistant.clear();
    }
    majPastilleAssistant();
}

void Fenetre::majPastilleAssistant()
{
    if (!m_etatAssistant) {
        m_etatAssistant = new QLabel(this);
        m_etatAssistant->setObjectName("pastille_etat");
        statusBar()->insertPermanentWidget(0, m_etatAssistant);
    }
    if (!assistant::actif()) {
        m_etatAssistant->hide();
        return;
    }
    m_etatAssistant->show();
    const QString heure = QStringLiteral("HH:mm");
    const bool present = m_assistant && m_assistant->presents() > 0;
    if (present)
        m_attenteAssistant = QTime();
    const bool attente = !present && m_attenteAssistant.isValid() && m_attenteAssistant.secsTo(QTime::currentTime()) < 90;
    if (!m_problemeAssistant.isEmpty() && !present) {
        m_etatAssistant->setText(tr("Assistant IA : problème"));
        m_etatAssistant->setToolTip(m_problemeAssistant);
        pastille::colorer(m_etatAssistant, pastille::Etat::Rouge);
    } else if (present) {
        m_etatAssistant->setText(tr("Assistant IA connecté : %1").arg(m_clientAssistant.isEmpty() ? tr("assistant") : m_clientAssistant));
        m_etatAssistant->setToolTip(
            (m_connexionAssistant.isValid() ? tr("Connecté à %1.").arg(m_connexionAssistant.toString(heure)) : QString())
            + (m_actionAssistant.isValid() ? QStringLiteral(" ") + tr("Dernière action à %1.").arg(m_actionAssistant.toString(heure))
                                           : QString())
            + QStringLiteral("\n") + tr("Ses changements sont dans le panneau « Changements de l'assistant » (Garder / Tout refuser)."));
        pastille::colorer(m_etatAssistant, pastille::Etat::Vert);
    } else if (attente) {
        m_etatAssistant->setText(tr("Assistant IA : connexion…"));
        m_etatAssistant->setToolTip(tr("Claude Code démarre et se branche à Pixane Video."));
        pastille::colorer(m_etatAssistant, pastille::Etat::Orange, true);
        QTimer::singleShot(91000, this, [this] { majPastilleAssistant(); }); // plus orange après 90 s
    } else {
        m_etatAssistant->setText(tr("Assistant IA : non connecté"));
        m_etatAssistant->setToolTip(tr("Pixane Video est prêt à être piloté : ouvrez Claude Code (menu IA) ou votre assistant. "
                                       "Un assistant déjà ouvert se rebranche à sa prochaine demande."));
        pastille::colorer(m_etatAssistant, pastille::Etat::Gris);
    }
}

void Fenetre::ouvrirClaudeCode()
{
    if (!assistant::actif()) {
        assistant::setActif(true); // la case des Préférences, qui reste modifiable
        majAssistant();
    }
    const assistant::Branchement b = assistant::ouvrirClaudeCode(assistant::dossierClaudeCode());
    if (b.ok) {
        m_attenteAssistant = QTime::currentTime();
        majPastilleAssistant();
        statusBar()->showMessage(tr("Claude Code s'ouvre, déjà branché à Pixane Video : décrivez-lui le montage voulu."), 10000);
        return;
    }
    QMessageBox boite(QMessageBox::Warning, tr("Ouvrir Claude Code"), b.message, QMessageBox::Close, this);
    if (assistant::trouverClaudeCode().isEmpty()) {
        boite.setInformativeText(tr("Claude Code est l'assistant IA d'Anthropic (compte Claude nécessaire). Après son "
                                    "installation, revenez ici : rien d'autre à régler."));
        auto *installer = boite.addButton(tr("Page d'installation de Claude Code"), QMessageBox::ActionRole);
        boite.exec();
        if (boite.clickedButton() == installer)
            QDesktopServices::openUrl(QUrl(QStringLiteral("https://claude.com/claude-code")));
        return;
    }
    boite.exec();
}

void Fenetre::oublierSessionAssistant()
{
    if (m_assistantEtat && m_assistantEtat->session)
        m_assistantEtat->garder->click(); // « Tout refuser » remettrait le montage d'un autre projet
}

int Fenetre::essaiAssistant(const QString &video, const QString &dossier)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const QString &quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
        erreurs += !ok;
    };
    auto outil = [this](const char *nom, const QJsonObject &a = {}) { return executerAssistant(QLatin1String(nom), a); };
    auto lire = [&] { return QJsonDocument::fromJson(outil("read_timeline").texte.toUtf8()).object(); };
    auto image = [this] {
        for (const ClipPose &c : m_moteur->clips())
            if (!c.estSon)
                return c;
        return ClipPose{};
    };
    {   // dossier de Claude Code : au départ celui des projets, puis celui choisi
        const QString depart = assistant::dossierClaudeCode();
        assistant::setDossierClaudeCode(dossier + "/claude");
        const QString choisi = assistant::dossierClaudeCode();
        assistant::setDossierClaudeCode({});
        verifier(depart == dossiers::projets() && choisi == QDir::cleanPath(dossier + "/claude") && assistant::dossierClaudeCode() == depart,
                 "dossier de Claude Code réglable");
    }
    ajouterALaLigneDeTemps({video});
    const int id = image().id;
    verifier(id && lire().value("edit").toObject().value("unsaved_changes").toBool(), "montage modifié : unsaved_changes vrai");
    assistant::Reponse r = outil("undo");
    verifier(r.erreur && image().id == id, "undo refusé : le clip a été posé par l'utilisateur");
    r = outil("move_clip", {{"clip_id", id}, {"start", 2.0}});
    const int apres = image().debut;
    verifier(!r.erreur && apres > 0, "clip déplacé par l'assistant");
    verifier(!outil("undo").erreur && image().debut == 0, "undo : son propre changement défait");
    verifier(outil("undo").erreur && image().id == id, "undo suivant refusé");
    verifier(!outil("redo").erreur && image().debut == apres, "redo : son changement refait");
    m_moteur->deplacer(id, apres + 30); // l'utilisateur travaille en même temps
    verifier(outil("undo").erreur && image().debut == apres + 30, "changement de l'utilisateur après le sien : undo refusé");
    m_moteur->annuler();
    m_moteur->annuler();
    m_moteur->annuler();
    verifier(m_moteur->clips().isEmpty(), "Ctrl+Z de l'utilisateur défait tout, comme avant");
    verifier(outil("redo").erreur, "redo refusé : ce changement était à l'utilisateur");
    m_moteur->retablir();

    const QString a = dossier + QStringLiteral("/essai-a.pixvid"), b = dossier + QStringLiteral("/essai-b.pixvid");
    verifier(outil("open_project", {{"file", a}}).erreur, "open_project : fichier absent refusé");
    verifier(!outil("save_project", {{"file", a}}).erreur && !lire().value("edit").toObject().value("unsaved_changes").toBool(),
             "enregistré : unsaved_changes faux");
    QFile::remove(b);
    QFile::copy(a, b);
    outil("move_clip", {{"clip_id", id}, {"start", 1.0}});
    verifier(outil("open_project", {{"file", b}}).erreur && m_projet == a, "open_project refusé : projet pas enregistré");
    m_medias->importer({video});
    outil("save_project");
    QFile::remove(b); // le projet b garde le clip à 1 s et MÉDIAS ; a : le clip ailleurs
    QFile::copy(a, b);
    outil("move_clip", {{"clip_id", id}, {"start", 0.0}});
    outil("save_project");
    verifier(m_assistantEtat->session, "session en cours");
    // une demande de l'assistant arrive pendant l'ouverture (MÉDIAS se remplit) : jamais le nouveau montage dans l'ancien fichier
    auto contenu = [](const QString &f) {
        QFile x(f);
        return x.open(QIODevice::ReadOnly) ? x.readAll() : QByteArray();
    };
    const QByteArray ancien = contenu(a);
    int pendant = 0;
    bool ecrit = false, lu = false, ctrlS = false;
    const auto lien = connect(m_medias, &Medias::importe, this, [&] {
        ++pendant;
        ecrit |= !outil("save_project").erreur;
        lu |= !outil("read_timeline").erreur;
        ctrlS |= enregistrerProjet(false);
    });
    verifier(!outil("open_project", {{"file", b}}).erreur, "open_project accepté");
    QElapsedTimer t;
    t.start();
    while (m_projet != b && t.elapsed() < 10000)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    verifier(m_projet == b && image().debut > 0 && !m_assistantEtat->session,
             "autre projet ouvert (clip à sa place), « Tout refuser » ne garde rien de l'ancien");
    disconnect(lien);
    verifier(pendant > 0, "une demande est bien arrivée pendant l'ouverture");
    verifier(!ecrit, "pendant l'ouverture : save_project refusé");
    verifier(!lu, "pendant l'ouverture : read_timeline refusé (il montrerait un mélange des deux projets)");
    verifier(!ctrlS, "pendant l'ouverture : Ctrl+S refusé");
    verifier(!ancien.isEmpty() && contenu(a) == ancien, "pendant l'ouverture : l'ancien projet n'est pas réécrit");
    verifier(!outil("save_project").erreur && contenu(a) == ancien, "après l'ouverture : enregistrer marche de nouveau");

    const QSize taille = m_moteur->tailleImage();
    r = outil("view_frame", {{"time", 1.0}});
    const QImage petite = QImage::fromData(r.png);
    verifier(!r.erreur && petite.width() <= 960, QStringLiteral("view_frame entière : %1 x %2").arg(petite.width()).arg(petite.height()));
    t.restart();
    r = outil("view_frame", {{"time", 1.0}, {"x", taille.width() / 2}, {"y", taille.height() / 2}, {"width", 400}, {"height", 300}});
    const QImage zone = QImage::fromData(r.png);
    verifier(!r.erreur && zone.size() == QSize(400, 300), QStringLiteral("view_frame zone à 100 % : %1 x %2 en %3 ms")
                                                                .arg(zone.width()).arg(zone.height()).arg(t.elapsed()));
    zone.save(dossier + QStringLiteral("/zone.png"));
    petite.save(dossier + QStringLiteral("/entiere.png"));
    // même endroit que dans l'image entière : couleurs moyennes proches
    const double k = double(petite.width()) / taille.width();
    const QColor c1 = zone.scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixelColor(0, 0);
    const QColor c2 = petite.copy(int(taille.width() / 2 * k), int(taille.height() / 2 * k), int(400 * k), int(300 * k))
                          .scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).pixelColor(0, 0);
    verifier(std::abs(c1.red() - c2.red()) < 12 && std::abs(c1.green() - c2.green()) < 12 && std::abs(c1.blue() - c2.blue()) < 12,
             QStringLiteral("même endroit et mêmes couleurs (%1 / %2)").arg(c1.name(), c2.name()));
    verifier(outil("view_frame", {{"x", 99999}, {"width", 100}, {"height", 100}}).erreur, "zone hors de l'image refusée");
    m_moteur->marquerEnregistre();
    QFile::remove(a);
    QFile::remove(b);
    return erreurs;
}

QString Fenetre::jouerAssistant(const QString &nom, const QJsonObject &args)
{
    const assistant::Reponse r = executerAssistant(nom, args);
    return r.erreur ? r.texte : QString();
}

assistant::Reponse Fenetre::executerAssistant(const QString &nom, const QJsonObject &a)
{
    m_actionAssistant = QTime::currentTime();
    majPastilleAssistant();
    bool modifie = false;
    for (const auto &o : m_outilsAssistant)
        if (o.nom == nom)
            modifie = o.modifie;
    if (m_ouvertureDemandee || !m_ouvertureProjet.isEmpty()) // le montage et le nom du projet ne vont pas encore ensemble
        return assistant::Reponse::echec(QStringLiteral("A project is still opening. Nothing was done: call this tool again in a few seconds."));
    auto &e = *m_assistantEtat;
    const Moteur::Instantane avant = m_moteur->instantane();
    const int numero = m_moteur->numeroEtat();
    // une fenêtre de Pixane est ouverte (réglages, question) : elle se sert du projet tel qu'il est
    if (const QWidget *fen = QApplication::activeModalWidget(); fen && modifie)
        return assistant::Reponse::echec(QStringLiteral("A window is open in Pixane Video: \"%1\". Nothing was done: ask the user to close it, then call this tool again.")
                                  .arg(fen->windowTitle()));
    const bool nouvelle = modifie && !e.session;
    assistant::Reponse r;
    m_moteur->assistantAgit(modifie);
    try {
        r = outilAssistant(nom, a);
    } catch (...) {
        r = assistant::Reponse::echec(QStringLiteral("Internal error in Pixane Video."));
    }
    m_moteur->assistantAgit(false);
    if (modifie && m_moteur->numeroEtat() != numero) {
        if (nouvelle) {
            e.session = true;
            e.point = avant;
            e.liste->clear();
        }
        auto *item = new QListWidgetItem(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm  "))
                                         + m_moteur->texteAnnuler());
        item->setToolTip(r.texte.left(400));
        e.liste->addItem(item);
        e.liste->scrollToBottom();
        e.garder->setEnabled(true);
        e.refuser->setEnabled(true);
        e.etat->setText(tr("%n changement(s) de l'assistant. « Tout refuser » remet le montage comme avant le premier.",
                           nullptr, e.liste->count()));
        e.dock->show();
        e.dock->raise();
    }
    return r;
}

void Fenetre::creerOutilsAssistant()
{
    using assistant::Outil;
    QStringList genres;
    for (const auto &g : transitions::genres())
        genres << g.cle;
    QStringList modelesTitres;
    for (const auto &m : titres::modeles())
        modelesTitres << m.cle;
    QStringList prereglages;
    for (const auto &p : exportation::prereglages() + exportation::mesPrereglages())
        prereglages << p.cle;
    QJsonObject effets{{"clip_id", entier("Clip id (video or image clip)")}};
    for (const auto &r : REGLAGES_EFFETS)
        effets.insert(QLatin1String(r.nom), nombre(QStringLiteral("%1 to %2").arg(r.mini).arg(r.maxi)));
    effets.insert("miroir", entier("Flip: 0 none, 1 left-right, 2 top-bottom, 3 both"));
    effets.insert("lumieresHdr", entier("Convert an SDR clip to HDR: brightest highlights in nits (0 = off, 400 soft, 600 normal, "
                                        "1000 strong). Only visible in an HDR10 export, not in the preview"));
    effets.insert("gauche", nombre("Crop: % of the picture removed on the left (0 to 95; also droite, haut, bas)"));
    effets.insert("anime", booleen("Ken Burns: true = the frame moves from zoom / x / y (start of the clip) to zoomFin / "
                                   "xFin / yFin (end of the clip)"));
    effets.insert("fusion", entier(QStringLiteral("Blend mode with the tracks below: %1")
                                       .arg([] {
                                           QStringList l;
                                           const QStringList m = modesFusion();
                                           for (int i = 0; i < m.size(); ++i)
                                               l << QStringLiteral("%1 %2").arg(i).arg(m[i]);
                                           return l.join(QStringLiteral(", "));
                                       }())));
    effets.insert("incruster", booleen("Green screen: make the background colour transparent (couleurFond, tolerance, "
                                       "douceurFond, reflet)"));
    effets.insert("couleurFond", texte("Green screen colour #RRGGBB (default #00B140)"));
    effets.insert("masque", entier("Mask: 0 none, 1 rectangle, 2 ellipse (masqueX, masqueY: centre in %; masqueL, "
                                   "masqueH: size in %; masqueDouceur; masqueInverse)"));
    effets.insert("masqueInverse", booleen("Mask: keep the outside instead of the inside"));
    effets.insert("lut", texte("3D LUT file (.cube, full path; \"\" none), strength forceLut 0 to 100"));
    effets.insert("detourer", booleen("AI: keep only the person(s), the rest becomes transparent (computed in the "
                                      "background)"));
    effets.insert("cadrage", texte("Size in the edit: \"\" fit, \"remplir\" fill, \"origine\" original size"));

    m_outilsAssistant = {
        Outil{"read_timeline", "Read the whole edit: size, frame rate, duration, playhead, project file and whether it has unsaved "
              "changes, tracks, clips (id, track, start, "
              "end, source in/out, file, kind, volume, speed, changed effects, title text), transitions and markers.", {}, false},
        Outil{"list_media", "List the media files imported in the MEDIA panel (with duration, size and kind).", {}, false},
        Outil{"import_media", "Import files into the MEDIA panel (videos, images, sounds), without placing them.",
              schema({{"files", QJsonObject{{"type", "array"}, {"items", QJsonObject{{"type", "string"}}},
                                            {"description", "Full paths"}}}}, {"files"}), false},
        Outil{"place_clip", "Place a media file on the timeline. Without 'start', it goes at the end of V1 (and its sound "
              "on A1). A video file on a video track also places its sound on the audio track of the same rank.",
              schema({{"file", texte("Full path")}, {"start", nombre("Seconds on the timeline")},
                      {"track", texte("Track name (V1, V2, A1…); new tracks: add_track")},
                      {"framing", texte("Different size than the edit: \"\" fit (default), \"remplir\" fill, \"origine\" original size")}},
                     {"file"}), true},
        Outil{"add_track", "Add an empty video or audio track; returns its name.",
              schema({{"video", booleen("true: video track, false: audio track")}}, {"video"}), true},
        Outil{"cut", "Cut at a time: the given clip (and its linked clips), or every clip under that time.",
              schema({{"time", nombre("Seconds")}, {"clip_id", entier("Optional clip id")}}, {"time"}), true},
        Outil{"trim", "Move the start or the end edge of a clip (and its linked clips) to a time on the timeline.",
              schema({{"clip_id", entier("Clip id")}, {"edge", texte("\"start\" or \"end\"")},
                      {"time", nombre("Seconds on the timeline: new start, or new end (first frame after the clip)")},
                      {"ripple", booleen("true: following clips move to close or open the gap")}},
                     {"clip_id", "edge", "time"}), true},
        Outil{"move_clip", "Move a clip (and its linked clips) to a new start time, optionally to another track. What is "
              "already there is overwritten.",
              schema({{"clip_id", entier("Clip id")}, {"start", nombre("Seconds")}, {"track", texte("Track name")}},
                     {"clip_id", "start"}), true},
        Outil{"delete_clip", "Delete a clip and its linked clips.",
              schema({{"clip_id", entier("Clip id")}, {"close_gap", booleen("true: following clips move back")}},
                     {"clip_id"}), true},
        Outil{"unlink_clip", "Separate the picture and the sound of a clip.", schema({{"clip_id", entier("Clip id")}}, {"clip_id"}), true},
        Outil{"add_title", QStringLiteral("Add a title (text over the video) on a free video track above. Models: %1.")
                               .arg(modelesTitres.join(QStringLiteral(", "))),
              schema({{"text", texte("Main text")}, {"subtext", texte("Second line (some models)")},
                      {"start", nombre("Seconds (default: playhead)")}, {"duration", nombre("Seconds")},
                      {"model", texte("Model key (default: centre)")}, {"color", texte("#RRGGBB")},
                      {"size", entier("Letter height in pixels for a 1080-line picture (default 96)")},
                      {"place", entier("0 to 8: top-left, top, top-right, left, centre, right, bottom-left, bottom, bottom-right")},
                      {"font", texte("Font name")}},
                     {"text"}), true},
        Outil{"edit_title", "Change the text, colour, size or place of an existing title clip.",
              schema({{"clip_id", entier("Title clip id")}, {"text", texte("Main text")}, {"subtext", texte("Second line")},
                      {"color", texte("#RRGGBB")}, {"size", entier("Letter height (1080 lines)")},
                      {"place", entier("0 to 8")}, {"font", texte("Font name")}},
                     {"clip_id"}), true},
        Outil{"add_transition", QStringLiteral("Add a transition between two clips that touch on the same track (cut them "
                                               "first). Kinds: %1.").arg(genres.join(QStringLiteral(", "))),
              schema({{"time", nombre("Seconds: the nearest cut to this time is used")},
                      {"kind", texte("Transition kind (default: the first)")}, {"duration", nombre("Seconds (default 1)")}},
                     {"time"}), true},
        Outil{"delete_transition", "Delete a transition.", schema({{"transition_id", entier("Transition id")}}, {"transition_id"}), true},
        Outil{"set_fade", "Fade in or fade out a clip (picture: to black, white or transparent; sound: volume). For a sound clip, shape "
             "chooses the curve; \"soft\" with where=out is the gentle ending (5 s or more), with its options.",
              schema({{"clip_id", entier("Clip id")}, {"where", texte("\"in\" or \"out\"")},
                      {"duration", nombre("Seconds (0: no fade)")}, {"kind", texte("noir, blanc or transparent")},
                      {"shape", texte("Sound clip: linear, constant_power, exponential or soft")},
                      {"no_voice", nombre("soft, out: remove the voice (AI) over the last N seconds of the clip (0: no)")},
                      {"boost_db", nombre("soft, out: raise the volume by N dB (0 to 12) to make up for a sudden drop in the music")},
                      {"boost_at", nombre("soft, out: where the boost starts, in seconds before the end of the clip")},
                      {"resonance", nombre("soft, out: light echo that dies away, 0 to 100 (50 is natural)")},
                      {"silence", nombre("soft, out: seconds of black and silence after the clip, if it ends the edit (0 to 10)")}},
                     {"clip_id", "where", "duration"}), true},
        Outil{"set_volume", "Volume of a sound clip in dB (-60 to +12), constant over the clip.",
              schema({{"clip_id", entier("Sound clip id, or its linked video clip")}, {"db", nombre("Decibels")}},
                     {"clip_id", "db"}), true},
        Outil{"set_speed", "Speed of a clip: 0.1 to 10 (0.5 = slow motion), optionally reversed.",
              schema({{"clip_id", entier("Clip id")}, {"speed", nombre("Speed factor")}, {"reverse", booleen("Play backwards")}},
                     {"clip_id", "speed"}), true},
        Outil{"set_effects", "Picture settings of a video or image clip. Only the given ones change. Neutral values: "
              "luminosite 0, contraste 0, saturation 100, temperature 0, teinte 0, flou 0, nettete 0, vignette 0, grain 0, "
              "debruit 0, zoom 100, x 0, y 0, rotation 0, opacite 100, miroir 0, lumieresHdr 0, gauche / droite / haut / bas 0 (crop), "
              "anime false (Ken Burns), glitch 0, fusion 0, incruster false (green screen), masque 0, lut \"\", "
              "detourer false, cadrage \"\".",
              schema(effets, {"clip_id"}), true},
        Outil{"add_marker", "Add a marker on the timeline (also used for YouTube chapters).",
              schema({{"time", nombre("Seconds")}, {"name", texte("Marker name")}}, {"time"}), true},
        Outil{"undo", "Undo your own last change. Refused when the last change was made by the user (or by a computation "
              "that ended after your call): ask them.", {}, true},
        Outil{"redo", "Redo your own last undone change.", {}, true},
        Outil{"go_to", "Move the playhead to a time.", schema({{"time", nombre("Seconds")}}, {"time"}), false},
        Outil{"view_frame", "See the picture of the edit at a time (with effects and titles), as a small PNG image (960 x 540 "
              "at most); or a region at 100 %, computed at full size from the original files, to check a small detail such "
              "as the rest of an erased title.",
              schema({{"time", nombre("Seconds (default: playhead)")}, {"x", entier("Region: left, in pixels of the edit")},
                      {"y", entier("Region: top")}, {"width", entier("Region: width (at most 1920)")},
                      {"height", entier("Region: height (at most 1080)")}}), false},
        Outil{"export", QStringLiteral("Add the edit to the export queue. The queue does not start by itself: the user presses Start in the "
                                           "EXPORTS panel, or pass start=true when the user asked to launch the export now. Presets: %1.")
                            .arg(prereglages.join(QStringLiteral(", "))),
              schema({{"preset", texte("Preset key (default: youtube)")},
                      {"file", texte("Full path of the video to write (default: in the exports folder, named after the first clip)")},
                      {"start", QJsonObject{{"type", "boolean"}, {"description", "Start the export queue now (default: false)"}}}}),
              false},
        Outil{"open_tool", "Open a window for the user (heavy AI tools ask the user to confirm): \"subtitles\" (automatic "
              "subtitles), \"remove_text\" / \"remove_element\" (AI: erase a text, or an object or person that the AI "
              "follows, from a video clip; needs clip_id), \"export\" (export window with all the settings), "
              "\"loudness\" (same perceived volume, EBU R128: the clip_id's sound, or all sounds), \"ducking\" (music "
              "lowered under the voice), \"format\" (vertical / square edit, automatic reframing on the subject), "
              "\"multicam\" (sync several cameras by their sound), \"beat_markers\" (markers on the beat of a music "
              "clip, needs clip_id), \"visualizer\" (audio visualizer for clip_id, or all the sound), \"voice_over\" "
              "(record the microphone), \"capture\" (screen and webcam recording), \"edit_settings\" (size and frame "
              "rate of the edit).",
              schema({{"tool", texte("subtitles, remove_text, remove_element, export, loudness, ducking, format, multicam, "
                                     "beat_markers, visualizer, voice_over, capture or edit_settings")},
                      {"clip_id", entier("For the tools that work on a clip")}}, {"tool"}), false},
        Outil{"set_track", "Hide a video track or mute an audio track (or show / unmute it).",
              schema({{"track", texte("Track name (V1, A2…)")}, {"hidden", booleen("Video track hidden")},
                      {"muted", booleen("Audio track muted")}}, {"track"}), true},
        Outil{"delete_track", "Delete a track and its clips (at least one video track and one audio track always stay).",
              schema({{"track", texte("Track name")}}, {"track"}), true},
        Outil{"enable_clip", "Turn a clip (and its linked clips) off or on: an off clip stays on the timeline but is not "
              "seen nor heard.", schema({{"clip_id", entier("Clip id")}, {"enabled", booleen("true: on")}},
                                        {"clip_id", "enabled"}), true},
        Outil{"set_edit_format", "Size and frame rate of the edit (e.g. 1920 x 1080 at 25, 1080 x 1920 vertical). The frame "
              "rate can only change while the edit is empty (set it before placing clips).",
              schema({{"width", entier("Pixels")}, {"height", entier("Pixels")},
                      {"fps", nombre("Frames per second: 23.976, 24, 25, 29.97, 30, 50, 59.94, 60")}}), true},
        Outil{"open_project", "Open a project (.pixvid) instead of the current one. Refused when the current project has unsaved "
              "changes: ask the user, or save it with save_project.",
              schema({{"file", texte("Full path of the .pixvid file")}}, {"file"}), false},
        Outil{"save_project", "Save the project (.pixvid). Without file: in its current file (the project must have "
              "been saved once).", schema({{"file", texte("Full path of the .pixvid file (optional)")}}), false},
        Outil{"ai_separate_voice", "AI (HT-Demucs): keep only the voice, or only the music, of a clip's sound; "
              "\"original\" gives back the full sound. Computed in the background (about 1.5 min for 3.5 min of "
              "sound; the first time, the user may be asked to download the model).",
              schema({{"clip_id", entier("Sound clip, or its linked video clip")},
                      {"keep", texte("voice, music or original")}}, {"clip_id", "keep"}), true},
        Outil{"ai_enhance_clip", "AI: make the used part of a video clip bigger and sharper (upscale x2 or x4), or a "
              "smooth slow motion (x2, x4, x8). A copy is computed and placed on the track above; the original is "
              "turned off. Takes a while; the user follows the progress in Pixane Video.",
              schema({{"clip_id", entier("Video clip id")}, {"action", texte("upscale or slow_motion")},
                      {"factor", entier("upscale: 2 or 4; slow_motion: 2, 4 or 8")}}, {"clip_id", "action", "factor"}),
              true},
        Outil{"ai_remove_text", "AI: erase a text (title, artist name, logo, subtitle) or an element (object, person) "
              "from a video clip, with Pixane Video's own engine: real background taken from the other frames, then "
              "LaMa / Flux Fill for what is never seen. Computed in the background (often more than a minute per "
              "second of video): follow it with ai_removal_status, then check the result with view_frame at several "
              "times. Each call adds one layer; several texts = several calls (or several zones). undo removes it.",
              schema({{"clip_id", entier("Video clip id")},
                      {"what", texte("text (default) or element (an object or a person; use track if it moves)")},
                      {"zones", QJsonObject{{"type", "array"},
                                            {"description", "Rectangles around what to erase, in % of the clip's picture "
                                                            "(0 to 100): [{\"x\":..,\"y\":..,\"width\":..,\"height\":..}]. "
                                                            "A little larger than the text or element."},
                                            {"items", QJsonObject{{"type", "object"}}}}},
                      {"find_text", booleen("Find the text automatically (OCR) at the time \"at\" instead of zones")},
                      {"at", nombre("Timeline time (seconds) where the text or element is well visible (find_text, "
                                    "track); default: start")},
                      {"mode", texte("letters (only the letters: default for text), block (the whole text block) or "
                                     "rectangle (everything in the zones: default for an element)")},
                      {"start", nombre("Timeline time where the part to treat begins (default: start of the clip)")},
                      {"end", nombre("Timeline time where it ends (default: end of the clip)")},
                      {"track", booleen("element: it moves, follow it frame by frame (SAM 2.1; its shadow is "
                                        "included)")},
                      {"fine_parts", booleen("track: include thin parts (strings, wires)")}},
                     {"clip_id"}),
              true},
        Outil{"ai_removal_status", "Progress of the text / element removals of a clip (ai_remove_text): for each "
              "layer, ready, computing, waiting or failed.",
              schema({{"clip_id", entier("Video clip id")}}, {"clip_id"})},
    };
}

assistant::Reponse Fenetre::outilAssistant(const QString &nom, const QJsonObject &a)
{
    using assistant::Reponse;
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const auto images = [ips](double s) { return int(std::lround(s * ips)); };
    const auto secondes = [ips](int i) { return std::round(i / ips * 1000) / 1000; };
    const auto pisteNommee = [this](const QString &n) {
        for (const PisteInfo &p : m_moteur->pistes())
            if (p.nom.compare(n.trimmed(), Qt::CaseInsensitive) == 0)
                return p.id;
        return 0;
    };
    const auto clipExiste = [this](int id) { return id > 0 && m_moteur->clip(id).id == id; };
    const int clipId = a.value("clip_id").toInt();
    if (a.contains("clip_id") && !clipExiste(clipId))
        return Reponse::echec(QStringLiteral("No clip with id %1: call read_timeline.").arg(clipId));
    if (m_moteur->enLecture())
        m_moteur->pause();

    if (nom == QLatin1String("read_timeline")) {
        QJsonObject o;
        o.insert("edit", QJsonObject{{"width", m_moteur->tailleImage().width()}, {"height", m_moteur->tailleImage().height()},
                                     {"fps", ips}, {"duration", secondes(m_moteur->duree())},
                                     {"playhead", secondes(m_moteur->position())},
                                     {"project", m_projet.isEmpty() ? QString() : QDir::toNativeSeparators(m_projet)},
                                     {"unsaved_changes", m_moteur->modifie()}});
        QHash<int, QString> nomsPistes;
        QJsonArray pistes;
        for (const PisteInfo &p : m_moteur->pistes()) {
            nomsPistes.insert(p.id, p.nom);
            QJsonObject po{{"name", p.nom}, {"video", p.video}};
            if (p.masquee)
                po.insert("hidden", true);
            if (p.muette)
                po.insert("muted", true);
            if (p.verrouillee)
                po.insert("locked", true);
            pistes << po;
        }
        o.insert("tracks", pistes);
        QJsonArray clips;
        const Effets neutre;
        for (const ClipPose &c : m_moteur->clips()) {
            QJsonObject co{{"id", c.id}, {"track", nomsPistes.value(c.piste)}, {"start", secondes(c.debut)},
                           {"end", secondes(c.fin())}, {"name", c.nom},
                           {"kind", c.estTitre ? "title" : c.estSon ? "sound" : c.estImage ? "image" : "video"}};
            if (!c.chemin.isEmpty()) {
                co.insert("file", QDir::toNativeSeparators(c.chemin));
                co.insert("source_in", secondes(c.entree));
                co.insert("source_length", secondes(c.dureeSource));
            }
            if (c.fusionne())
                co.insert("merged_clips", int(c.morceaux.size()));
            if (c.lien)
                co.insert("link", c.lien);
            if (c.estTitre) {
                co.insert("text", c.titre.texte);
                if (!c.titre.sousTexte.isEmpty())
                    co.insert("subtext", c.titre.sousTexte);
                co.insert("model", c.titre.modele);
            }
            if (c.estSon && c.volumeDb != 0)
                co.insert("volume_db", c.volumeDb);
            if (c.vitesse != 1 || c.inverse)
                co.insert("speed", c.inverse ? -c.vitesse : c.vitesse);
            if (!c.actif)
                co.insert("disabled", true);
            if (c.ouverture.duree)
                co.insert("fade_in", secondes(c.ouverture.duree));
            if (c.fermeture.duree)
                co.insert("fade_out", secondes(c.fermeture.duree));
            if (c.estSon && c.fermeture.duree && c.fermeture.courbe == Fondu::DOUCE)
                co.insert("fade_out_shape", "soft");
            QJsonObject ef;
            for (const auto &r : REGLAGES_EFFETS)
                if (c.effets.*r.membre != neutre.*r.membre)
                    ef.insert(QLatin1String(r.nom), c.effets.*r.membre);
            if (c.effets.miroir)
                ef.insert("miroir", c.effets.miroir);
            if (c.effets.lumieresHdr)
                ef.insert("lumieresHdr", c.effets.lumieresHdr);
            if (c.effets.anime)
                ef.insert("anime", true);
            if (c.effets.fusion)
                ef.insert("fusion", c.effets.fusion);
            if (c.effets.incruster)
                ef.insert("incruster", true);
            if (c.effets.masque)
                ef.insert("masque", c.effets.masque);
            if (!c.effets.lut.isEmpty())
                ef.insert("lut", c.effets.lut);
            if (c.effets.detourer)
                ef.insert("detourer", true);
            if (!c.effets.cadrage.isEmpty())
                ef.insert("cadrage", c.effets.cadrage);
            if (!ef.isEmpty())
                co.insert("effects", ef);
            clips << co;
        }
        o.insert("clips", clips);
        QJsonArray trans;
        for (const TransitionPose &t : m_moteur->transitions())
            trans << QJsonObject{{"id", t.id}, {"kind", t.genre}, {"left_clip", t.gauche}, {"right_clip", t.droite},
                                 {"start", secondes(t.debut)}, {"duration", secondes(t.dureeEffective)}};
        o.insert("transitions", trans);
        QJsonArray marq;
        for (const Marqueur &m : m_moteur->marqueurs())
            marq << QJsonObject{{"time", secondes(m.position)}, {"name", m.nom}};
        o.insert("markers", marq);
        return Reponse::ok(json(o));
    }
    if (nom == QLatin1String("list_media")) {
        QJsonArray l;
        for (const QString &c : m_medias->chemins()) {
            const InfosMedia i = m_medias->infos(c);
            l << QJsonObject{{"file", QDir::toNativeSeparators(c)}, {"kind", i.genre},
                             {"duration", i.ips > 0 ? std::round(i.duree / i.ips * 100) / 100 : 0.0},
                             {"width", i.largeur}, {"height", i.hauteur}};
        }
        return Reponse::ok(json(l));
    }
    if (nom == QLatin1String("import_media")) {
        QStringList f, absents;
        for (const QJsonValue &v : a.value("files").toArray()) {
            const QString c = QDir::fromNativeSeparators(v.toString());
            (QFileInfo::exists(c) ? f : absents) << c;
        }
        const int refuses = f.isEmpty() ? 0 : m_medias->importer(f);
        QString t = QStringLiteral("%1 file(s) imported.").arg(f.size() - refuses);
        if (refuses)
            t += QStringLiteral(" %1 unreadable.").arg(refuses);
        for (const QString &c : std::as_const(f))
            if (const QString r = autres_logiciels::conseil(c); !r.isEmpty())
                t += QStringLiteral(" %1: %2").arg(QFileInfo(c).fileName(), r);
        if (!absents.isEmpty())
            t += QStringLiteral(" Not found: %1").arg(absents.join(QStringLiteral(", ")));
        return f.size() - refuses > 0 ? Reponse::ok(t) : Reponse::echec(t);
    }
    if (nom == QLatin1String("place_clip")) {
        const QString f = QDir::fromNativeSeparators(a.value("file").toString());
        if (!QFileInfo::exists(f))
            return Reponse::echec(QStringLiteral("File not found: %1").arg(a.value("file").toString()));
        const QString cadrage = a.value("framing").toString();
        int id = 0;
        if (!a.contains("start") && !a.contains("track")) {
            id = m_moteur->ajouterALaFin(f, cadrage);
        } else {
            const int piste = a.contains("track") ? pisteNommee(a.value("track").toString()) : m_moteur->pisteVideo(0);
            if (!piste)
                return Reponse::echec(QStringLiteral("Unknown track: %1").arg(a.value("track").toString()));
            id = m_moteur->poser(f, images(a.value("start").toDouble(secondes(m_moteur->position()))), piste, cadrage);
        }
        if (!id)
            return Reponse::echec(QStringLiteral("This file could not be read."));
        m_medias->importer({f});
        m_ligneTemps->choisir(id);
        const ClipPose c = m_moteur->clip(id);
        return Reponse::ok(QStringLiteral("Clip %1 placed from %2 s to %3 s (linked clips: %4).")
                               .arg(id).arg(secondes(c.debut)).arg(secondes(c.fin())).arg(m_moteur->lies(id).size() - 1));
    }
    if (nom == QLatin1String("add_track")) {
        const int id = m_moteur->ajouterPiste(a.value("video").toBool(true));
        return id ? Reponse::ok(QStringLiteral("Track %1 added.").arg(m_moteur->piste(id).nom))
                  : Reponse::echec(QStringLiteral("Track not added."));
    }
    if (nom == QLatin1String("cut"))
        return m_moteur->couperA(images(a.value("time").toDouble()), clipId)
                   ? Reponse::ok(QStringLiteral("Cut at %1 s.").arg(a.value("time").toDouble()))
                   : Reponse::echec(QStringLiteral("Nothing to cut at this time (no clip, or a locked track)."));
    if (nom == QLatin1String("trim")) {
        const QString bord = a.value("edge").toString();
        if (bord != QLatin1String("start") && bord != QLatin1String("end"))
            return Reponse::echec(QStringLiteral("edge must be \"start\" or \"end\"."));
        const bool gauche = bord == QLatin1String("start");
        const int pos = images(a.value("time").toDouble());
        const bool ok = a.value("ripple").toBool() ? m_moteur->rognerDecaler(clipId, gauche, pos)
                                                   : m_moteur->rogner(clipId, gauche, pos);
        const ClipPose c = m_moteur->clip(clipId);
        return ok ? Reponse::ok(QStringLiteral("Clip %1 now from %2 s to %3 s.").arg(clipId).arg(secondes(c.debut)).arg(secondes(c.fin())))
                  : Reponse::echec(QStringLiteral("Not trimmed (limit of the source file, a neighbour clip, or a locked track)."));
    }
    if (nom == QLatin1String("move_clip")) {
        int piste = -1;
        if (a.contains("track") && !(piste = pisteNommee(a.value("track").toString())))
            return Reponse::echec(QStringLiteral("Unknown track: %1").arg(a.value("track").toString()));
        return m_moteur->deplacer(clipId, std::max(0, images(a.value("start").toDouble())), piste)
                   ? Reponse::ok(QStringLiteral("Clip %1 moved to %2 s.").arg(clipId).arg(secondes(m_moteur->clip(clipId).debut)))
                   : Reponse::echec(QStringLiteral("Not moved (locked track, or wrong kind of track)."));
    }
    if (nom == QLatin1String("delete_clip")) {
        int reste = 0;
        return m_moteur->supprimer(clipId, a.value("close_gap").toBool(), &reste)
                   ? Reponse::ok(QStringLiteral("Clip %1 deleted.").arg(clipId))
                   : Reponse::echec(QStringLiteral("Not deleted (locked track)."));
    }
    if (nom == QLatin1String("unlink_clip"))
        return m_moteur->delier(clipId) ? Reponse::ok(QStringLiteral("Picture and sound separated."))
                                        : Reponse::echec(QStringLiteral("This clip is not linked."));
    const auto reglerTitre = [](Titre &t, const QJsonObject &a) {
        if (a.contains("text"))
            t.texte = a.value("text").toString();
        if (a.contains("subtext"))
            t.sousTexte = a.value("subtext").toString();
        if (a.contains("color") && QColor(a.value("color").toString()).isValid())
            t.couleur = QColor(a.value("color").toString());
        if (a.contains("size"))
            t.taille = std::clamp(a.value("size").toInt(), 8, 600);
        if (a.contains("place"))
            t.position = std::clamp(a.value("place").toInt(), 0, 8);
        if (a.contains("font"))
            t.police = a.value("font").toString();
    };
    if (nom == QLatin1String("add_title")) {
        const QString modele = a.value("model").toString(QStringLiteral("centre"));
        bool connu = false;
        for (const auto &m : titres::modeles())
            connu = connu || m.cle == modele;
        if (!connu)
            return Reponse::echec(QStringLiteral("Unknown title model: %1").arg(modele));
        Titre t = titres::parDefaut(modele);
        reglerTitre(t, a);
        m_moteur->commencerLot();
        const int pos = a.contains("start") ? images(a.value("start").toDouble()) : m_moteur->position();
        const int id = m_moteur->ajouterTitre(t, std::max(0, pos));
        if (id && a.contains("duration"))
            m_moteur->rogner(id, false, m_moteur->clip(id).debut + std::max(1, images(a.value("duration").toDouble())));
        m_moteur->finirLot(tr("Ajouter un titre"));
        if (!id)
            return Reponse::echec(QStringLiteral("Title not added."));
        m_ligneTemps->choisir(id);
        const ClipPose c = m_moteur->clip(id);
        return Reponse::ok(QStringLiteral("Title %1 added on %2 from %3 s to %4 s.").arg(id).arg(m_moteur->piste(c.piste).nom)
                               .arg(secondes(c.debut)).arg(secondes(c.fin())));
    }
    if (nom == QLatin1String("edit_title")) {
        ClipPose c = m_moteur->clip(clipId);
        if (!c.estTitre)
            return Reponse::echec(QStringLiteral("Clip %1 is not a title.").arg(clipId));
        reglerTitre(c.titre, a);
        return m_moteur->modifierTitre(clipId, c.titre) ? Reponse::ok(QStringLiteral("Title %1 changed.").arg(clipId))
                                                        : Reponse::echec(QStringLiteral("Nothing changed."));
    }
    if (nom == QLatin1String("add_transition")) {
        int gauche = 0, droite = 0;
        if (!m_moteur->coupePres(images(a.value("time").toDouble()), -1, gauche, droite, images(2)))
            return Reponse::echec(QStringLiteral("No cut between two touching clips near this time (cut a clip first)."));
        QString genre = a.value("kind").toString();
        bool connu = genre.isEmpty();
        for (const auto &g : transitions::genres())
            connu = connu || g.cle == genre;
        if (!connu)
            return Reponse::echec(QStringLiteral("Unknown transition kind: %1").arg(genre));
        if (genre.isEmpty())
            genre = transitions::genres().value(0).cle;
        const int id = m_moteur->ajouterTransition(gauche, droite, genre, std::max(1, images(a.value("duration").toDouble(1))));
        return id ? Reponse::ok(QStringLiteral("Transition %1 added between clips %2 and %3.").arg(id).arg(gauche).arg(droite))
                  : Reponse::echec(QStringLiteral("Transition not possible here."));
    }
    if (nom == QLatin1String("delete_transition"))
        return m_moteur->supprimerTransition(a.value("transition_id").toInt()) ? Reponse::ok(QStringLiteral("Transition deleted."))
                                                                               : Reponse::echec(QStringLiteral("No such transition."));
    if (nom == QLatin1String("set_fade")) {
        const bool ouverture = a.value("where").toString() == QLatin1String("in");
        Fondu f = ouverture ? m_moteur->clip(clipId).ouverture : m_moteur->clip(clipId).fermeture;
        f.duree = std::clamp(images(a.value("duration").toDouble()), 0, m_moteur->fonduMaximum(clipId));
        if (a.contains("kind"))
            f.genre = a.value("kind").toString();
        const QStringList formes{QStringLiteral("linear"), QStringLiteral("constant_power"), QStringLiteral("exponential"), QStringLiteral("soft")};
        const bool options = a.contains("no_voice") || a.contains("boost_db") || a.contains("boost_at") || a.contains("resonance") || a.contains("silence");
        if ((a.contains("shape") || options) && !m_moteur->clip(clipId).estSon)
            return Reponse::echec(QStringLiteral("shape and its options are for a sound clip: give the id of the sound clip."));
        if (a.contains("shape")) {
            const int forme = int(formes.indexOf(a.value("shape").toString()));
            if (forme < 0)
                return Reponse::echec(QStringLiteral("shape must be one of: %1.").arg(formes.join(QStringLiteral(", "))));
            f.courbe = forme;
        }
        if (options && (f.courbe != Fondu::DOUCE || ouverture))
            return Reponse::echec(QStringLiteral("These options need shape \"soft\" and where \"out\"."));
        if (a.contains("no_voice"))
            f.sansVoix = std::max(0, images(a.value("no_voice").toDouble()));
        if (a.contains("boost_db"))
            f.relance = std::clamp(a.value("boost_db").toDouble(), 0.0, 12.0);
        if (a.contains("boost_at"))
            f.relanceA = std::max(0, images(a.value("boost_at").toDouble()));
        if (a.contains("resonance"))
            f.resonance = std::clamp(int(std::lround(a.value("resonance").toDouble())), 0, 100);
        if (a.contains("silence"))
            f.silence = std::clamp(images(a.value("silence").toDouble()), 0, images(10));
        if (f.sansVoix > 0 && !modelesia::installe(modelesia::demucs()))
            return Reponse::echec(QStringLiteral("no_voice needs the voice separation model: ask the user to install it (AI menu, remove the voice)."));
        const bool fait = m_moteur->reglerFondu(clipId, ouverture, f);
        if (fait && f.sansVoix > 0)
            verifierSeparations();
        return fait
                   ? Reponse::ok(QStringLiteral("Fade set to %1 s.").arg(secondes(f.duree)))
                   : Reponse::echec(QStringLiteral("Fade not changed."));
    }
    if (nom == QLatin1String("set_volume")) {
        int son = clipId;
        if (!m_moteur->clip(son).estSon)
            for (int l : m_moteur->lies(clipId))
                if (m_moteur->clip(l).estSon)
                    son = l;
        if (!m_moteur->clip(son).estSon)
            return Reponse::echec(QStringLiteral("This clip has no sound."));
        const double db = std::clamp(a.value("db").toDouble(), Moteur::VOLUME_MIN, Moteur::VOLUME_MAX);
        return m_moteur->reglerVolume(son, db, {}) ? Reponse::ok(QStringLiteral("Volume of clip %1: %2 dB.").arg(son).arg(db))
                                                   : Reponse::echec(QStringLiteral("Volume not changed."));
    }
    if (nom == QLatin1String("set_speed")) {
        const double v = std::clamp(a.value("speed").toDouble(1), Moteur::VITESSE_MIN, Moteur::VITESSE_MAX);
        return m_moteur->reglerVitesse(clipId, v, a.value("reverse").toBool())
                   ? Reponse::ok(QStringLiteral("Speed of clip %1: %2.").arg(clipId).arg(v))
                   : Reponse::echec(QStringLiteral("Speed not changed."));
    }
    if (nom == QLatin1String("set_effects")) {
        const ClipPose c = m_moteur->clip(clipId);
        if (c.estSon || c.estTitre)
            return Reponse::echec(QStringLiteral("Effects are for video and image clips."));
        Effets e = c.effets;
        for (const auto &r : REGLAGES_EFFETS)
            if (a.contains(QLatin1String(r.nom)))
                e.*r.membre = std::clamp(a.value(QLatin1String(r.nom)).toDouble(), r.mini, r.maxi);
        if (a.contains("miroir"))
            e.miroir = std::clamp(a.value("miroir").toInt(), 0, 3);
        if (a.contains("lumieresHdr")) {
            const int n = a.value("lumieresHdr").toInt();
            e.lumieresHdr = n > 0 ? std::clamp(n, 203, 1000) : 0;
        }
        if (a.contains("anime"))
            e.anime = a.value("anime").toBool();
        if (a.contains("fusion"))
            e.fusion = std::clamp(a.value("fusion").toInt(), 0, int(modesFusion().size()) - 1);
        if (a.contains("incruster"))
            e.incruster = a.value("incruster").toBool();
        if (a.contains("couleurFond")) {
            const QColor q(a.value("couleurFond").toString());
            if (!q.isValid())
                return Reponse::echec(QStringLiteral("couleurFond must look like #RRGGBB."));
            e.couleurFond = int(q.rgb() & 0xFFFFFF);
        }
        if (a.contains("masque"))
            e.masque = std::clamp(a.value("masque").toInt(), 0, 2);
        if (a.contains("masqueInverse"))
            e.masqueInverse = a.value("masqueInverse").toBool();
        if (a.contains("lut")) {
            const QString lut = a.value("lut").toString();
            if (!lut.isEmpty() && !QFileInfo::exists(lut))
                return Reponse::echec(QStringLiteral("LUT file not found: %1").arg(lut));
            e.lut = lut;
        }
        if (a.contains("detourer"))
            e.detourer = a.value("detourer").toBool();
        const bool cadrage = a.contains("cadrage");
        const QString nouveauCadrage = a.value("cadrage").toString();
        if (cadrage && !QStringList{QString(), QStringLiteral("remplir"), QStringLiteral("origine")}.contains(nouveauCadrage))
            return Reponse::echec(QStringLiteral("cadrage must be \"\", \"remplir\" or \"origine\"."));
        bool change = m_moteur->reglerEffets(clipId, e);
        if (cadrage && m_moteur->clip(clipId).effets.cadrage != nouveauCadrage)
            change = m_moteur->reglerCadrage(clipId, nouveauCadrage) || change;
        return change ? Reponse::ok(QStringLiteral("Effects of clip %1 changed.").arg(clipId))
                      : Reponse::echec(QStringLiteral("Nothing changed."));
    }
    if (nom == QLatin1String("add_marker"))
        return m_moteur->ajouterMarqueur(std::max(0, images(a.value("time").toDouble())), a.value("name").toString())
                   ? Reponse::ok(QStringLiteral("Marker added."))
                   : Reponse::echec(QStringLiteral("There is already a marker at this time."));
    if (nom == QLatin1String("undo")) {
        const QString t = m_moteur->texteAnnuler();
        if (m_moteur->peutAnnuler() && !m_moteur->annulableParAssistant())
            return Reponse::echec(QStringLiteral("Not undone: the last change (%1) is not one of yours. Ask the user, who can press "
                                                 "Ctrl+Z.").arg(t));
        return m_moteur->annuler() ? Reponse::ok(QStringLiteral("Undone: %1").arg(t)) : Reponse::echec(QStringLiteral("Nothing to undo."));
    }
    if (nom == QLatin1String("redo")) {
        const QString t = m_moteur->texteRetablir();
        if (m_moteur->peutRetablir() && !m_moteur->retablissableParAssistant())
            return Reponse::echec(QStringLiteral("Not redone: this change (%1) is not one of yours.").arg(t));
        return m_moteur->retablir() ? Reponse::ok(QStringLiteral("Redone: %1").arg(t)) : Reponse::echec(QStringLiteral("Nothing to redo."));
    }
    if (nom == QLatin1String("go_to")) {
        m_moteur->allerA(std::clamp(images(a.value("time").toDouble()), 0, std::max(0, m_moteur->duree() - 1)));
        return Reponse::ok(QStringLiteral("Playhead at %1 s.").arg(secondes(m_moteur->position())));
    }
    if (nom == QLatin1String("view_frame")) {
        if (m_moteur->duree() <= 0)
            return Reponse::echec(QStringLiteral("The edit is empty."));
        const int pos = std::clamp(a.contains("time") ? images(a.value("time").toDouble()) : m_moteur->position(), 0,
                                   m_moteur->duree() - 1);
        if (a.contains("width") || a.contains("height") || a.contains("x") || a.contains("y")) {
            const QRect tout(QPoint(0, 0), m_moteur->tailleImage());
            const int x = a.value("x").toInt(), y = a.value("y").toInt();
            const QRect zone = QRect(x, y, std::min(1920, a.value("width").toInt(960)), std::min(1080, a.value("height").toInt(540)))
                                   .intersected(tout);
            if (zone.isEmpty())
                return Reponse::echec(QStringLiteral("This region is outside the picture (%1 x %2).").arg(tout.width()).arg(tout.height()));
            QApplication::setOverrideCursor(Qt::WaitCursor);
            const QImage entiere = m_moteur->imageDuMontage(pos);
            QApplication::restoreOverrideCursor();
            if (entiere.isNull())
                return Reponse::echec(QStringLiteral("The picture could not be computed."));
            Reponse r = Reponse::ok(QStringLiteral("Picture at %1 s, region %2,%3 %4 x %5 at 100 % (edit: %6 x %7).")
                                        .arg(secondes(pos)).arg(zone.x()).arg(zone.y()).arg(zone.width()).arg(zone.height())
                                        .arg(tout.width()).arg(tout.height()));
            QBuffer b(&r.png);
            b.open(QIODevice::WriteOnly);
            entiere.copy(zone).save(&b, "PNG");
            return r;
        }
        QImage image;
        QEventLoop boucle;
        QTimer delai;
        delai.setSingleShot(true);
        connect(&delai, &QTimer::timeout, &boucle, &QEventLoop::quit);
        const auto lien = connect(m_moteur, &Moteur::imagePrete, &boucle, [&](const QImage &i, int p) {
            if (p == pos) {
                image = i;
                boucle.quit();
            }
        });
        delai.start(8000);
        m_moteur->allerA(pos);
        if (image.isNull())
            boucle.exec();
        disconnect(lien);
        if (image.isNull() && m_moteur->position() == pos)
            image = m_moniteur->ecran()->image();
        if (image.isNull())
            return Reponse::echec(QStringLiteral("The picture was not ready in time."));
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        image.scaled(QSize(960, 540), Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&b, "PNG");
        Reponse r = Reponse::ok(QStringLiteral("Picture at %1 s.").arg(secondes(pos)));
        r.png = png;
        return r;
    }
    if (nom == QLatin1String("export")) {
        if (m_moteur->duree() <= 0)
            return Reponse::echec(QStringLiteral("The edit is empty."));
        const QString cle = a.value("preset").toString(QStringLiteral("youtube"));
        bool connu = false;
        for (const auto &p : exportation::prereglages() + exportation::mesPrereglages())
            connu = connu || p.cle == cle;
        if (!connu)
            return Reponse::echec(QStringLiteral("Unknown preset: %1").arg(cle));
        const exportation::Prereglage p = exportation::prereglage(cle);
        QString fichier = QDir::fromNativeSeparators(a.value("file").toString());
        if (fichier.isEmpty()) {
            QString base = m_projet.isEmpty() ? QStringLiteral("montage") : QFileInfo(m_projet).completeBaseName();
            for (const ClipPose &c : m_moteur->clips())
                if (!c.estTitre && !c.estSon && !c.chemin.isEmpty()) {
                    base = QFileInfo(c.chemin).completeBaseName();
                    break;
                }
            const QString dossier = dossiers::exportations();
            fichier = dossier + QLatin1Char('/') + base + QLatin1Char('.') + exportation::extension(p.r);
            for (int n = 2; QFileInfo::exists(fichier); ++n)
                fichier = dossier + QLatin1Char('/') + base + QStringLiteral("_%1.").arg(n) + exportation::extension(p.r);
        }
        if (!QDir().mkpath(QFileInfo(fichier).absolutePath()))
            return Reponse::echec(QStringLiteral("Folder not writable: %1").arg(QFileInfo(fichier).absolutePath()));
        const QString montage = dossiers::travail(QStringLiteral("exports"))
                                + QStringLiteral("/export-%1-%2.mlt").arg(QCoreApplication::applicationPid()).arg(++m_numeroExport);
        const QSize taille = exportation::tailleExport(m_moteur->tailleImage(), m_moteur->rapportAffichage(), p.r);
        if (!m_moteur->enregistrerMontage(montage)
            || (taille != m_moteur->tailleImage() && !exportation::adapterTaille(montage, taille)))
            return Reponse::echec(QStringLiteral("The export could not be prepared."));
        exportation::Reglages r = p.r;
        if (r.son == QLatin1String("copie"))
            r.son = QStringLiteral("aac");
        // montage réglé en HDR : exporté en HDR s'il le peut, sinon l'assistant le dit
        const hdr::Controle controleHdr = m_moteur->controleHdr();
        QString noteHdr;
        const bool prereglageHdr = !r.lumiere.isEmpty();
        r.lumiere.clear();
        if ((m_moteur->veutHdr(controleHdr) || prereglageHdr) && !r.video.isEmpty()) {
            if (controleHdr.possible())
                r = exportation::enHdr(r, controleHdr.genre);
            noteHdr = r.lumiere.isEmpty() ? QStringLiteral("\nWarning: this export is SDR, not HDR: %1.")
                                                .arg(controleHdr.possible() ? QStringLiteral("this format cannot hold HDR") : QStringLiteral("no HDR clip in the edit (see lumieresHdr in set_effects)"))
                                          : QStringLiteral("\nExported in %1.").arg(hdr::nom(r.lumiere));
        }
        QJsonObject reglagesTache = r.json();
        if (!controleHdr.genre.isEmpty())
            reglagesTache["hdr"] = controleHdr.json();
        const int idExport = m_exports->ajouter(fichier, montage, exportation::proprietes(r, taille, ips)
                                                    + (r.lumiere.isEmpty() ? QStringList() : controleHdr.proprietes()), p.nom, reglagesTache);
        if (a.value("start").toBool())
            m_exports->demarrer(idExport);
        if (auto *dock = findChild<QDockWidget *>("dock_exports")) {
            dock->show();
            dock->raise();
        }
        // ce qui manquera dans le fichier : l'assistant le dit à l'utilisateur
        const ControlePistes pistes = m_moteur->controlePistes();
        const QString separateur = QStringLiteral(", ");
        QString alertes = noteHdr;
        if (!r.son.isEmpty()) {
            if (pistes.aucunSon)
                alertes += QStringLiteral("\nWarning: no sound plays in the edit, the exported file will be silent.");
            if (!pistes.coupees.isEmpty())
                alertes += QStringLiteral("\nWarning: muted audio tracks, not exported: %1.").arg(pistes.coupees.join(separateur));
            if (!pistes.aucunSon && !pistes.videosSansSon.isEmpty() && !r.video.isEmpty())
                alertes += QStringLiteral("\nWarning: videos without any sound: %1.").arg(pistes.videosSansSon.join(separateur));
            if (!pistes.autresSons.isEmpty())
                alertes += QStringLiteral("\nWarning: these files have several audio tracks and only the one in brackets is exported: %1.").arg(pistes.autresSons.join(separateur));
        }
        if (!r.video.isEmpty() && !pistes.masquees.isEmpty())
            alertes += QStringLiteral("\nWarning: hidden video tracks, not exported: %1.").arg(pistes.masquees.join(separateur));
        return Reponse::ok(QStringLiteral("Export added to the queue (%1, %2×%3): %4").arg(p.nom).arg(taille.width())
                               .arg(taille.height()).arg(QDir::toNativeSeparators(fichier))
                           + (m_exports->attendDemarrage()
                                  ? QStringLiteral("\nNot started: the user must press Start in the EXPORTS panel.")
                                  : QString())
                           + alertes);
    }
    if (nom == QLatin1String("open_tool")) {
        const QString outil = a.value("tool").toString();
        if (outil == QLatin1String("subtitles"))
            QTimer::singleShot(0, this, &Fenetre::sousTitresAuto);
        else if (outil == QLatin1String("export"))
            QTimer::singleShot(0, this, &Fenetre::exporter);
        else if (outil == QLatin1String("remove_text") || outil == QLatin1String("remove_element")) {
            if (!clipExiste(clipId) || m_moteur->clip(clipId).estSon || m_moteur->clip(clipId).estTitre)
                return Reponse::echec(QStringLiteral("%1 needs the id of a video clip.").arg(outil));
            const int action = outil == QLatin1String("remove_text") ? 1 : 3;
            QTimer::singleShot(0, this, [this, clipId, action] { enleverTexte(clipId, action); });
        } else if (outil == QLatin1String("loudness"))
            QTimer::singleShot(0, this, [this, clipId] { egaliserVolume(clipId); });
        else if (outil == QLatin1String("ducking"))
            QTimer::singleShot(0, this, &Fenetre::baisserSousLaVoix);
        else if (outil == QLatin1String("format"))
            QTimer::singleShot(0, this, &Fenetre::formatMontage);
        else if (outil == QLatin1String("multicam"))
            QTimer::singleShot(0, this, &Fenetre::multicam);
        else if (outil == QLatin1String("voice_over"))
            QTimer::singleShot(0, this, &Fenetre::enregistrerVoixOff);
        else if (outil == QLatin1String("capture"))
            QTimer::singleShot(0, this, &Fenetre::capturer);
        else if (outil == QLatin1String("edit_settings"))
            QTimer::singleShot(0, this, [this] { reglagesMontage(false); });
        else if (outil == QLatin1String("visualizer"))
            QTimer::singleShot(0, this, [this, clipId] { ajouterVisualiseur(clipId); });
        else if (outil == QLatin1String("beat_markers")) {
            if (!clipExiste(clipId))
                return Reponse::echec(QStringLiteral("beat_markers needs the id of a music clip."));
            QTimer::singleShot(0, this, [this, clipId] { marqueursRythme(clipId); });
        } else
            return Reponse::echec(QStringLiteral("Unknown tool: %1").arg(outil));
        raise();
        activateWindow();
        return Reponse::ok(QStringLiteral("The window is open for the user in Pixane Video; wait for them to confirm."));
    }
    if (nom == QLatin1String("set_track") || nom == QLatin1String("delete_track")) {
        const int p = pisteNommee(a.value("track").toString());
        if (!p)
            return Reponse::echec(QStringLiteral("No track called %1 (read_timeline: tracks).").arg(a.value("track").toString()));
        if (nom == QLatin1String("delete_track"))
            return m_moteur->supprimerPiste(p) ? Reponse::ok(QStringLiteral("Track deleted."))
                                               : Reponse::echec(QStringLiteral("This track cannot be deleted (it is the last video or audio track)."));
        PisteInfo info;
        for (const PisteInfo &q : m_moteur->pistes())
            if (q.id == p)
                info = q;
        const bool masquee = a.contains("hidden") ? a.value("hidden").toBool() : info.masquee;
        const bool muette = a.contains("muted") ? a.value("muted").toBool() : info.muette;
        return m_moteur->reglerPiste(p, masquee, muette) ? Reponse::ok(QStringLiteral("Track %1 changed.").arg(info.nom))
                                                         : Reponse::echec(QStringLiteral("Nothing changed."));
    }
    if (nom == QLatin1String("enable_clip"))
        return m_moteur->reglerActif(clipId, a.value("enabled").toBool())
                   ? Reponse::ok(QStringLiteral("Clip %1 %2.").arg(clipId).arg(a.value("enabled").toBool() ? "on" : "off"))
                   : Reponse::echec(QStringLiteral("Nothing changed."));
    if (nom == QLatin1String("set_edit_format")) {
        QSize t = m_moteur->tailleImage();
        if (a.contains("width"))
            t.setWidth(a.value("width").toInt());
        if (a.contains("height"))
            t.setHeight(a.value("height").toInt());
        if (t.width() < 16 || t.height() < 16 || t.width() > 8192 || t.height() > 8192 || t.width() % 2 || t.height() % 2)
            return Reponse::echec(QStringLiteral("Width and height must be even numbers between 16 and 8192."));
        int num = m_moteur->ipsNum(), den = m_moteur->ipsDen();
        if (a.contains("fps")) {
            const double f = a.value("fps").toDouble();
            if (f < 1 || f > 240)
                return Reponse::echec(QStringLiteral("fps must be between 1 and 240."));
            const double ntsc = std::round(f) * 1000 / 1001; // 23.976, 29.97, 59.94
            if (std::abs(f - ntsc) < 0.01 && std::abs(f - std::round(f)) > 0.01)
                num = int(std::round(f)) * 1000, den = 1001;
            else
                num = int(std::lround(f * 1000)), den = 1000;
            if (num % den == 0)
                num /= den, den = 1;
            if (int64_t(num) * m_moteur->ipsDen() != int64_t(m_moteur->ipsNum()) * den && !m_moteur->clips().isEmpty())
                return Reponse::echec(QStringLiteral("The frame rate can only change while the edit is empty (now %1 fps). "
                                                     "The size can change at any time.").arg(ips));
        }
        if (t == m_moteur->tailleImage() && int64_t(num) * m_moteur->ipsDen() == int64_t(m_moteur->ipsNum()) * den)
            return Reponse::ok(QStringLiteral("The edit is already %1 x %2 at %3 fps.").arg(t.width()).arg(t.height()).arg(ips));
        return m_moteur->reglerMontage(t, num, den, false)
                   ? Reponse::ok(QStringLiteral("Edit: %1 x %2 at %3 fps.").arg(t.width()).arg(t.height()).arg(double(num) / den))
                   : Reponse::echec(QStringLiteral("Nothing changed."));
    }
    if (nom == QLatin1String("open_project")) {
        const QString chemin = QDir::fromNativeSeparators(a.value("file").toString());
        if (!chemin.endsWith(QStringLiteral(".pixvid"), Qt::CaseInsensitive) || !QFileInfo(chemin).isFile())
            return Reponse::echec(QStringLiteral("Project not found (a .pixvid file is needed): %1").arg(QDir::toNativeSeparators(chemin)));
        if (m_retouche)
            return Reponse::echec(QStringLiteral("The user is changing the edit of an export: ask them to finish it first."));
        if (m_moteur->modifie() && !m_moteur->clips().isEmpty())
            return Reponse::echec(QStringLiteral("Not opened: the current project (%1) has unsaved changes. Ask the user, or use save_project.")
                                      .arg(m_projet.isEmpty() ? QStringLiteral("never saved") : QDir::toNativeSeparators(m_projet)));
        // les messages (fichiers introuvables, projet abîmé) attendraient un clic : la réponse part d'abord
        m_ouvertureDemandee = true;
        QTimer::singleShot(200, this, [this, chemin] {
            m_ouvertureDemandee = false; // la suite est couverte par m_ouvertureProjet
            ouvrirProjet(chemin);
        });
        return Reponse::ok(QStringLiteral("Opening %1. A big project can take up to a minute: the tools answer that it is still "
                                          "opening until it is ready. Then call read_timeline to see the edit; the user may have a message to answer "
                                          "if files are missing.").arg(QDir::toNativeSeparators(chemin)));
    }
    if (nom == QLatin1String("save_project")) {
        QString chemin = a.value("file").toString();
        if (chemin.isEmpty())
            chemin = m_projet;
        if (chemin.isEmpty())
            return Reponse::echec(QStringLiteral("The project has never been saved: give file (full path ending in .pixvid)."));
        if (!chemin.endsWith(QStringLiteral(".pixvid"), Qt::CaseInsensitive))
            chemin += QStringLiteral(".pixvid");
        if (!QFileInfo(QFileInfo(chemin).absolutePath()).isDir())
            return Reponse::echec(QStringLiteral("Folder not found: %1").arg(QFileInfo(chemin).absolutePath()));
        return enregistrerVers(chemin) ? Reponse::ok(QStringLiteral("Project saved: %1").arg(QDir::toNativeSeparators(chemin)))
                                       : Reponse::echec(QStringLiteral("Could not write %1.").arg(QDir::toNativeSeparators(chemin)));
    }
    if (nom == QLatin1String("ai_separate_voice")) {
        const QString garder = a.value("keep").toString();
        const QString mode = garder == QLatin1String("voice")   ? QStringLiteral("voix")
                             : garder == QLatin1String("music") ? QStringLiteral("sans_voix")
                                                                : QString();
        if (mode.isEmpty() && garder != QLatin1String("original"))
            return Reponse::echec(QStringLiteral("keep must be voice, music or original."));
        bool son = false;
        for (int l : m_moteur->lies(clipId))
            son = son || m_moteur->clip(l).estSon;
        if (!son)
            return Reponse::echec(QStringLiteral("This clip has no sound."));
        const int avant = m_moteur->numeroEtat();
        separerVoix(clipId, mode);
        const bool fait = m_moteur->numeroEtat() != avant;
        return fait ? Reponse::ok(mode.isEmpty() ? QStringLiteral("Full sound given back.")
                                                 : QStringLiteral("Separation asked: computed in the background; the "
                                                                  "full sound plays until it is ready."))
                    : Reponse::echec(QStringLiteral("Not done (model not downloaded, or nothing to change)."));
    }
    if (nom == QLatin1String("ai_enhance_clip")) {
        const ClipPose c = m_moteur->clip(clipId);
        if (c.estSon || c.estTitre || c.estImage)
            return Reponse::echec(QStringLiteral("ai_enhance_clip needs a video clip."));
        const bool ralentir = a.value("action").toString() == QLatin1String("slow_motion");
        if (!ralentir && a.value("action").toString() != QLatin1String("upscale"))
            return Reponse::echec(QStringLiteral("action must be upscale or slow_motion."));
        const int f = a.value("factor").toInt();
        if (ralentir ? (f != 2 && f != 4 && f != 8) : (f != 2 && f != 4))
            return Reponse::echec(QStringLiteral("factor must be 2 or 4 (upscale), 2, 4 or 8 (slow_motion)."));
        QTimer::singleShot(0, this, [this, clipId, ralentir, f] { ameliorerVideo(clipId, ralentir, f); });
        raise();
        activateWindow();
        return Reponse::ok(QStringLiteral("Started in Pixane Video (progress shown there). When it is done, the copy is on "
                                          "the track above and the original is off: call read_timeline later."));
    }
    if (nom == QLatin1String("ai_remove_text") || nom == QLatin1String("ai_removal_status")) {
        const ClipPose c = m_moteur->clip(clipId);
        if (!clipExiste(clipId) || c.estSon || c.estTitre || c.estImage || c.chemin.isEmpty())
            return Reponse::echec(QStringLiteral("%1 needs the id of a video clip (see read_timeline).").arg(nom));
        const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
        const double a0 = c.imageFichier(c.entree) / ips, b0 = c.imageFichier(c.sortie) / ips;
        // couches déjà là : prêtes, en calcul, en attente ou en échec
        QStringList faites;
        QJsonArray couches;
        for (int k = 0; k < c.effets.textes.size(); ++k) {
            double x = std::min(a0, b0), y = std::max(a0, b0);
            if (!c.effets.textes[k].limiter(x, y))
                continue;
            const QString f = texteefface::chemin(c.chemin, c.effets.textes, k);
            const bool pret = texteefface::pret(f, x, y);
            if (pret)
                faites << f;
            const QString etat = pret ? QStringLiteral("ready")
                                 : m_echecsTextes.contains(f) ? QStringLiteral("failed or stopped")
                                 : m_textes->attendu(f) ? QStringLiteral("computing or waiting")
                                                        : QStringLiteral("waiting for the layers before it");
            QJsonObject couche{{"layer", k + 1}, {"mode", texteefface::nomMode(c.effets.textes[k].mode)},
                               {"tracked", c.effets.textes[k].suivi >= 0}, {"state", etat}};
            if (pret) { // contrôle automatique fait après le calcul (traces, texte resté hors de la partie)
                const texteefface::Controle ctl = texteefface::lireControle(f);
                const QStringList l = resumeControle(f, nullptr, true);
                couche.insert("automatic_check", !ctl.lu ? QStringLiteral("being done (a few seconds): call ai_removal_status again")
                                                 : l.isEmpty() ? QStringLiteral("nothing found")
                                                               : l.join(QStringLiteral("; ")));
            }
            couches.append(couche);
        }
        if (nom == QLatin1String("ai_removal_status")) {
            QJsonObject r{{"clip_id", clipId}, {"layers", couches}, {"jobs_left", m_textes->restantes()},
                          {"current_job_percent", m_textes->pourcentEnCours()}};
            return Reponse::ok(json(r) + QStringLiteral("\nWhen every layer is ready, check with view_frame at several "
                                                       "times (start, middle, end of the part), first where automatic_check "
                                                       "points. automatic_check measures, on every frame, how much of the "
                                                       "text is left and whether it is still visible just before or after the "
                                                       "part; \"nothing found\" is a good sign, not a proof."));
        }
        if (!modelesia::installe(modelesia::reperageTexte()) || !modelesia::installe(modelesia::lama()))
            return Reponse::echec(QStringLiteral("The AI models for removing a text are not downloaded yet: ask the user "
                                                 "to use AI > Remove a text once (Pixane Video asks to download them)."));
        const bool element = a.value("what").toString() == QLatin1String("element");
        if (!element && !a.value("what").toString().isEmpty() && a.value("what").toString() != QLatin1String("text"))
            return Reponse::echec(QStringLiteral("what must be text or element."));
        // temps de la ligne de temps -> secondes du fichier
        const auto seconde = [&](double t) {
            const int i = std::clamp(int(std::lround(t * ips)), c.debut, c.fin() - 1);
            return c.imageFichier(c.entree + i - c.debut) / ips;
        };
        const double debutClip = c.debut / ips;
        texteefface::Couche k;
        const QString mode = a.value("mode").toString();
        k.mode = mode == QLatin1String("letters") ? 0 : mode == QLatin1String("block") ? 1
                 : mode == QLatin1String("rectangle") ? 2 : element ? 2 : 0;
        if (!mode.isEmpty() && mode != QLatin1String("letters") && mode != QLatin1String("block")
            && mode != QLatin1String("rectangle"))
            return Reponse::echec(QStringLiteral("mode must be letters, block or rectangle."));
        if (a.contains("start"))
            k.debut = seconde(a.value("start").toDouble());
        if (a.contains("end"))
            k.fin = seconde(a.value("end").toDouble());
        if (k.debut >= 0 && k.fin >= 0 && k.fin < k.debut)
            std::swap(k.debut, k.fin);
        const double vu = seconde(a.contains("at") ? a.value("at").toDouble()
                                                   : a.contains("start") ? a.value("start").toDouble() : debutClip);
        for (const QJsonValue &v : a.value("zones").toArray()) {
            const QJsonObject z = v.toObject();
            QRectF r(z.value("x").toDouble() / 100, z.value("y").toDouble() / 100, z.value("width").toDouble() / 100,
                     z.value("height").toDouble() / 100);
            r = r.intersected(QRectF(0, 0, 1, 1));
            if (r.width() <= 0.001 || r.height() <= 0.001)
                return Reponse::echec(QStringLiteral("A zone is empty or outside the picture: x, y, width, height are in % "
                                                     "of the picture (0 to 100)."));
            k.zones << r;
        }
        QString infoZones;
        if (a.value("find_text").toBool()) {
            QString image, erreur;
            QVector<QRectF> trouvees;
            if (!texteefface::reperer(c.chemin, vu, image, trouvees, erreur, faites))
                return Reponse::echec(QStringLiteral("Finding the text failed: %1").arg(erreur));
            if (trouvees.isEmpty())
                return Reponse::echec(QStringLiteral("No text found at that time: give zones, or another time (at)."));
            k.zones += trouvees;
            QStringList l;
            for (const QRectF &r : trouvees)
                l << QStringLiteral("x %1, y %2, %3 x %4 %").arg(r.x() * 100, 0, 'f', 1).arg(r.y() * 100, 0, 'f', 1)
                         .arg(r.width() * 100, 0, 'f', 1).arg(r.height() * 100, 0, 'f', 1);
            infoZones = QStringLiteral(" Text found in %1 zone(s): %2.").arg(trouvees.size()).arg(l.join(QStringLiteral("; ")));
        }
        if (k.zones.isEmpty())
            return Reponse::echec(QStringLiteral("Give zones (in % of the picture) or find_text true."));
        if (a.value("track").toBool()) {
            if (!modelesia::installes(modelesia::suivi()))
                return Reponse::echec(QStringLiteral("Following an element needs the SAM 2.1 model, not downloaded yet: ask "
                                                     "the user to use AI > Remove an element once, with \"follow\"."));
            k.suivi = vu;
            k.fines = a.value("fine_parts").toBool();
            k.mode = 2;
        }
        Effets e = c.effets;
        e.textes << k;
        m_echecsTextes.clear(); // on réessaie
        m_moteur->reglerEffets(clipId, e);
        verifierTextes();
        double x = std::min(a0, b0), y = std::max(a0, b0);
        k.limiter(x, y);
        return Reponse::ok(QStringLiteral("Layer %1 added: %2 of the clip file from %3 s to %4 s, computed in the background "
                                          "(the clip keeps its text until it is ready).%5 Follow it with ai_removal_status, "
                                          "then check with view_frame.")
                               .arg(e.textes.size())
                               .arg(element ? QStringLiteral("element removed") : QStringLiteral("text removed"))
                               .arg(x, 0, 'f', 2).arg(y, 0, 'f', 2).arg(infoZones));
    }
    return Reponse::echec(QStringLiteral("Unknown tool."));
}
