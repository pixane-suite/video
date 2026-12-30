// Pixane Video — logiciel de montage vidéo de la Suite Pixane.
// Licence Pixane 1.3 (voir LICENSE).

#include "assistant.h"
#include "rapport.h"
#include "dialogue_moteur.h"
#include "cartes_ia.h"
#include "aide.h"
#include "recherche_parole.h"
#include "dialogue_traduction.h"
#include "dialogue_packs.h"
#include "pile_effets.h"
#include "titres.h"
#include "dossiers.h"
#include "cadrage.h"
#include "dialogue_bandeau.h"
#include "projets_motion.h"
#include "dialogue_titre_motion.h"
#include "dialogue_modeles.h"
#include "carte_proprietes.h"
#include "effets_image.h"
#include "proprietes_clip.h"
#include "etalonnage.h"
#include "voix_off.h"
#include "dialogue_ajout51.h"
#include "dialogue_export.h"
#include "dialogue_hdr.h"
#include "dialogue_logo.h"
#include "dialogue_montage.h"
#include "dialogue_texte.h"
#include "editeur_titre.h"
#include "editeur_visualiseur.h"
#include "moniteur.h"
#include "instance_unique.h"
#include "titre_panneau.h"

#include <QAudioSource>
#include <QMediaDevices>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QDir>
#include <QScrollArea>
#include <QScrollBar>
#include <QElapsedTimer>
#include <QFrame>
#include <QJsonDocument>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QProcess>
#include <QThread>
#include <QAction>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QAbstractButton>
#include <QPainter>
#include <QSet>
#include <QFile>
#include "preferences.h"
#include <QTabWidget>
#include "fenetre.h"
#include "fenetres_travail.h"
#include "puissance.h"
#include "journal_bord.h"
#include "journal_bord_qt.h"
#include "capture.h"
#include "dialogue_multicam.h"
#include <QMenu>
#include "ligne_temps.h"
#include "cadreur.h"
#include "modeles_titres.h"
#include <QLabel>
#include <QTreeWidget>
#include <QToolButton>
#include "dialogue_son_piste.h"
#include "etiquettes.h"
#include "dialogue_infos_fichier.h"
#include "langue.h"
#include "medias.h"
#include "moteur.h"
#include "theme.h"
#include "panneau_transitions.h"
#include "panneau_effets.h"
#include "vignettes_panneaux.h"
#include "tutos_captures.h"

#include <QListWidget>
#include <QTimer>
#include <QApplication>
#include <QDockWidget>
#include <QComboBox>
#include <QMessageBox>
#include <QSettings>

#include "moteur_ia.h"

#include <clocale>
#include "ecran_essais.h"
#include "singe.h"

#include <cstdio>
#include <cstdlib>
#include <memory>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>

namespace {

// Taille de toute l'interface (Affichage > Taille de l'interface) : facteur donné à Qt avant de créer
// l'application (QT_SCALE_FACTOR), en plus de la mise à l'échelle de Windows. Même façon de faire que Pixane Photo :
// un QT_SCALE_FACTOR hérité d'un Pixane qui se relance (marqué par PIXANE_ECHELLE) est remplacé par le réglage ;
// un autre (mis à la main) est respecté.
// Clé des réglages : HKCU\Software\Pixane\Pixane Video ; pour les essais, PIXANE_REGLAGES=<autre nom> (comme
// Pixane Photo) : les essais ne touchent jamais aux réglages de la vraie installation.
QString nomReglages()
{
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES");
    return essai.isEmpty() ? QStringLiteral("Pixane Video") : essai;
}

void echelleInterface()
{
    const QByteArray heritee = qgetenv("QT_SCALE_FACTOR");
    if (!heritee.isEmpty() && heritee == qgetenv("PIXANE_ECHELLE"))
        qunsetenv("QT_SCALE_FACTOR");
    qunsetenv("PIXANE_ECHELLE");
    if (!qgetenv("QT_SCALE_FACTOR").isEmpty())
        return;
    bool ok = false;
    const int pc = QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Pixane"),
                             nomReglages())
                       .value("echelle_interface", 100)
                       .toInt(&ok);
    if (ok && pc != 100 && pc >= 50 && pc <= 300) {
        const QByteArray facteur = QByteArray::number(pc / 100.0, 'g', 4);
        qputenv("QT_SCALE_FACTOR", facteur);
        qputenv("PIXANE_ECHELLE", facteur);
    }
}

} // namespace

int main(int argc, char *argv[])
{
    // journal de bord : %LOCALAPPDATA%\Pixane\logs (plantages, fenêtre figée, actions ; rien n'est envoyé)
    jb::demarrer(L"Pixane Video", PIXANE_VERSION);
    jb::detail(false);   // le mode dépannage repart éteint à chaque démarrage (et après une relance)
    echelleInterface();
    Singe::isoler();
    QApplication app(argc, argv);
    jb::installerQt();
    // réglages dans le registre : HKCU\Software\Pixane\Pixane Video
    QApplication::setOrganizationName(QStringLiteral("Pixane"));
    QApplication::setApplicationName(nomReglages());
    QApplication::setApplicationVersion(QStringLiteral(PIXANE_VERSION));
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    std::setlocale(LC_NUMERIC, "C"); // MLT lit les nombres avec un point décimal
    // la langue est choisie avant de créer les fenêtres (Affichage > Langue ; « auto » = langue de Windows)
    langue::installer(app, QSettings().value("langue", langue::AUTO).toString());

    theme::appliquer(app, theme::modeDepuisNom(QSettings().value("affichage/theme", "auto").toString()));
    // essais : PIXANE_ESSAI_RAPPORT=<fichier.zip> écrit le rapport pour l'auteur (Aide) sans fenêtre, puis s'arrête
    if (const QString zip = qEnvironmentVariable("PIXANE_ESSAI_RAPPORT"); !zip.isEmpty()) {
        const QString erreur = rapport::fabriquer(zip, QStringLiteral("Pixane Video"), QStringLiteral(PIXANE_VERSION), QStringLiteral("essai"));
        std::fprintf(stderr, "rapport : %s\n", erreur.isEmpty() ? "ok" : erreur.toUtf8().constData());
        return erreur.isEmpty() ? 0 : 1;
    }
    // essais : PIXANE_ESSAI_ETIQUETTES=<source>|<copie>|<artiste>|<titre>|<année> : copie avec ces étiquettes, relues
    if (const QStringList v = qEnvironmentVariable("PIXANE_ESSAI_ETIQUETTES").split(QLatin1Char('|')); v.size() == 5) {
        const etiquettes::Infos p = etiquettes::proposer(v[0]);
        QString erreur;
        const bool ok = etiquettes::copier(v[0], v[1], {v[2], v[3], v[4]}, erreur);
        const etiquettes::Infos l = etiquettes::lire(v[1]);
        std::fputs(QStringLiteral("proposé : %1 | %2 | %3\n%4 : %5 | %6 | %7 %8\n")
                       .arg(p.artiste, p.titre, p.annee, ok ? "copie" : "ECHEC", l.artiste, l.titre, l.annee, erreur).toUtf8().constData(), stdout);
        return ok ? 0 : 1;
    }
    // essais : PIXANE_ESSAI_BRANCHER=code|desktop|codex|gemini|lmstudio|ouvrir (avec PIXANE_ESSAI_CLAUDE,
    // PIXANE_ESSAI_CLAUDE_DESKTOP, PIXANE_ESSAI_MAISON), sans fenêtre
    if (const QString b = qEnvironmentVariable("PIXANE_ESSAI_BRANCHER"); !b.isEmpty()) {
        qint64 pid = 0;
        const assistant::Branchement r = b == QLatin1String("code")      ? assistant::brancherClaudeCode()
                                         : b == QLatin1String("ouvrir") ? assistant::ouvrirClaudeCode(QDir::tempPath(), &pid)
                                         : b == QLatin1String("codex")    ? assistant::brancherCodex()
                                         : b == QLatin1String("gemini")   ? assistant::brancherGemini()
                                         : b == QLatin1String("lmstudio") ? assistant::brancherLmStudio()
                                                                         : assistant::brancherClaudeDesktop();
        if (pid)
            std::fprintf(stderr, "pid %lld\n", static_cast<long long>(pid));
        std::fprintf(stderr, "branchement %s : %s\n%s\n", qPrintable(b), r.ok ? "ok" : "échec", r.message.toUtf8().constData());
        return r.ok ? 0 : 1;
    }
    // installateur, case « Brancher aux assistants IA » : sans fenêtre, puis s'arrête
    if (QApplication::arguments().contains(QStringLiteral("/brancher-assistants"))) {
        const int n = assistant::brancherInstallation();
        std::fprintf(stderr, "assistants branchés : %d\n", n);
        return 0;
    }

    // un seul Pixane Video ouvert (relance après un changement de réglage, /relance : l'ancien se ferme à peine)
    InstanceUnique unique;
    const bool relance = QApplication::arguments().contains(QStringLiteral("/relance"));
    QStringList demandes = QApplication::arguments().mid(1);
    demandes.removeAll(QStringLiteral("/relance"));
    // /moteur : l'installateur demande d'installer le moteur IA de la Suite (case « Moteur IA ») au premier démarrage
    // (ou la valeur « moteur_a_installer » posée par l'installateur : la fenêtre s'ouvre au premier démarrage)
    bool installerMoteur = demandes.removeAll(QStringLiteral("/moteur")) > 0;
    if (qEnvironmentVariableIsEmpty("PIXANE_REGLAGES") || !qEnvironmentVariableIsEmpty("PIXANE_ESSAI_UNIQUE")) {
        if (!unique.prendre(relance ? 20000 : 0)) {
            if (!unique.transmettre(demandes))
                QMessageBox::information(nullptr, QStringLiteral("Pixane Video"),
                                         QObject::tr("Pixane Video est déjà ouvert, mais il ne répond pas pour le moment.\n"
                                                     "Attendez la fin de son travail, ou fermez-le, puis recommencez."));
            return 0;
        }
    }

    FenetresTravail::installer();
    puissance::demarrer();      // niveau choisi dans les Préférences, pour pixane-ia
    cartesia::appliquer();      // carte graphique de l'IA (Préférences), pour pixane-ia
    dossiers::reglerPluginsOfx(); // plugins OpenFX : dossier des Préférences (aussi pour pixane-export)
    if (!Moteur::demarrer()) {
        QMessageBox::critical(nullptr, QStringLiteral("Pixane Video"),
                              QObject::tr("Le moteur vidéo (MLT) n'a pas pu démarrer : il manque des fichiers à côté "
                                          "du programme (dossiers lib\\mlt et share\\mlt)."));
        return 1;
    }
    int code = 0;
    {
        auto fenetre = std::make_unique<Fenetre>();
        surEcranEssais(fenetre.get());
        if (tutoscaptures::demande())
            tutoscaptures::preparer(fenetre.get());
        fenetre->show();
        jb::suivreActions(fenetre.get());
        jb::chienDeGarde(10);
        // essais du journal de bord : PIXANE_ESSAI_JOURNAL=fige (fenêtre bloquée 13 s) ou plante (accès interdit)
        if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_JOURNAL"); !e.isEmpty())
            QTimer::singleShot(1500, [e] {
                if (e == QLatin1String("fige"))
                    Sleep(13000);
                else if (e == QLatin1String("plante"))
                    *static_cast<volatile int *>(nullptr) = 1;
            });
        if (tutoscaptures::demande())
            tutoscaptures::jouer(fenetre.get());
        QObject::connect(&unique, &InstanceUnique::demande, fenetre.get(), &Fenetre::ouvrirDemande, Qt::QueuedConnection);
        // essais : PIXANE_ESSAI_FERMER_DEMARRAGE=1 : fermeture pendant une question du démarrage (mise à jour du 20/12/2026) ;
        // le programme doit vraiment se quitter, sans perdre ce qui était proposé
        if (qEnvironmentVariableIsSet("PIXANE_ESSAI_FERMER_DEMARRAGE"))
            QTimer::singleShot(1500, fenetre.get(), [f = fenetre.get()] {
                std::printf("question ouverte : %s\n", QApplication::activeModalWidget() ? "oui" : "non");
                std::fflush(stdout);
                f->close();
            });
        fenetre->demarrerAvec(demandes);
        if (Singe::demande())   // crash test (singe.h)
            fenetre->essaiSinge();
        // essais : PIXANE_ESSAI_FENETRES=<fichier> : attente consultable, boutons des fenêtres (voir fenetres_travail.cpp)
        if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_FENETRES"); !e.isEmpty())
            QTimer::singleShot(2500, fenetre.get(), [f = fenetre.get(), e] { FenetresTravail::essayer(f, e); });
        // essais : PIXANE_ESSAI_PANNEAUX=ranger, puis =relire : dispositions, place gardée après un arrêt brutal
        if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_PANNEAUX"); !e.isEmpty())
            QTimer::singleShot(800, fenetre.get(), [f = fenetre.get(), e] { QCoreApplication::exit(f->essaiPanneaux(e)); });
        // essais : PIXANE_ESSAI_POSER=<vidéo>[|<vidéo>…] : posées sur la ligne de temps au lancement
        if (const QString v = qEnvironmentVariable("PIXANE_ESSAI_POSER"); !v.isEmpty())
            fenetre->essaiPoser(v.split(QLatin1Char('|')));
        // essais : PIXANE_ESSAI_LIER=<vidéo avec du son> : sélection multiple et lien, puis quitte
        if (const QString v = qEnvironmentVariable("PIXANE_ESSAI_LIER"); !v.isEmpty()) {
            fenetre->show();
            QApplication::processEvents();
            const int e = fenetre->essaiLier(v);
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_DEPOT=<vidéo avec son>|<image>|<son>|<vidéo> : glissés depuis l'Explorateur, puis quitte
        if (const QString v = qEnvironmentVariable("PIXANE_ESSAI_DEPOT"); !v.isEmpty()) {
            fenetre->show();
            QApplication::processEvents();
            const int e = fenetre->essaiDepot(v.split(QLatin1Char('|')), qEnvironmentVariable("PIXANE_ESSAI_IMAGE"));
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_BARRE=<png> : barre d'outils personnalisable, puis quitte
        if (qEnvironmentVariableIsSet("PIXANE_ESSAI_BARRE")) {
            fenetre->show();
            QApplication::processEvents();
            const int e = fenetre->essaiBarre(qEnvironmentVariable("PIXANE_ESSAI_BARRE"));
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_QUITTER=<vidéo>|<dossier> : fermer pendant une exportation (images dans le dossier)
        if (const QStringList v = qEnvironmentVariable("PIXANE_ESSAI_QUITTER").split(QLatin1Char('|')); v.size() == 2) {
            const int e = fenetre->essaiQuitter(v[0], v[1]);
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_ZOOM=1 : le point sous la souris ne bouge pas en zoomant dans l'aperçu, puis quitte
        if (qEnvironmentVariableIsSet("PIXANE_ESSAI_ZOOM")) {
            int e = 0;
            EcranVideo v;
            QImage im(1280, 720, QImage::Format_RGB32);
            im.fill(Qt::gray);
            v.montrer(im, 16.0 / 9.0);
            for (const QSize t : {QSize(1600, 500), QSize(500, 900), QSize(960, 556)}) // large, haut, aux proportions
                for (const QPointF f : {QPointF(0.02, 0.05), QPointF(0.97, 0.5), QPointF(0.3, 0.98), QPointF(0.5, 0.5)}) {
                    v.resize(t);
                    v.imageEntiere();
                    const QRectF c = v.cadre();
                    const QPointF s(c.x() + f.x() * c.width(), c.y() + f.y() * c.height());
                    double ecart = 0;
                    for (int k = 0; k < 24; ++k) { // 12 crans pour agrandir, 12 pour revenir
                        QWheelEvent w(s, s, {}, {0, k < 12 ? 120 : -120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                        QApplication::sendEvent(&v, &w);
                        const QRectF d = v.cadre();
                        ecart = std::max(ecart, QLineF(s, QPointF(d.x() + f.x() * d.width(), d.y() + f.y() * d.height())).length());
                    }
                    const bool bon = ecart < 0.01 && std::abs(v.zoom() - 1) < 1e-6;
                    e += bon ? 0 : 1;
                    std::printf("%s  aperçu %d x %d, souris à %.2f ; %.2f : écart %.4f pixel\n", bon ? "ok    " : "ERREUR", t.width(),
                                t.height(), f.x(), f.y(), ecart);
                }
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_RETOUCHE=<vidéo>|<dossier> : « Modifier le montage » d'une exportation, puis quitte
        if (const QStringList v = qEnvironmentVariable("PIXANE_ESSAI_RETOUCHE").split(QLatin1Char('|')); v.size() == 2) {
            const int e = fenetre->essaiRetouche(v[0], v[1]);
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_ASSISTANT=<vidéo>|<dossier> : outils de l'assistant IA, puis quitte
        if (const QStringList v = qEnvironmentVariable("PIXANE_ESSAI_ASSISTANT").split(QLatin1Char('|')); v.size() == 2) {
            const int e = fenetre->essaiAssistant(v[0], v[1]);
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        // essais : PIXANE_ESSAI_ROUVRIR=<vidéo>|<dossier> : Ctrl+Z après Fermer / Nouveau, puis quitte
        if (const QStringList v = qEnvironmentVariable("PIXANE_ESSAI_ROUVRIR").split(QLatin1Char('|')); v.size() == 2) {
            const int e = fenetre->essaiRouvrir(v[0], v[1]);
            std::printf("\n%s (%d erreur(s))\n", e ? "ÉCHEC" : "TOUT EST JUSTE", e);
            std::fflush(stdout);
            std::_Exit(e ? 1 : 0);
        }
        if (QSettings r; r.value("moteur_a_installer").toInt() == 1) {
            r.remove("moteur_a_installer");
            // la fenêtre seulement s'il y a vraiment quelque chose à installer (moteur ou Flux Fill déjà là : rien)
            installerMoteur = !moteuria::fluxFillSurDisque();
        }
        if (installerMoteur)
            QTimer::singleShot(1500, fenetre.get(), [f = fenetre.get()] {
                auto *d = new DialogueMoteur(f);
                d->setAttribute(Qt::WA_DeleteOnClose);
                d->show();
            });
        // essais : PIXANE_CAPTURE=<fichier.png> enregistre l'image de la fenêtre après 8 s (ou PIXANE_CAPTURE_DELAI ms),
        // puis ferme le logiciel
        if (const QString capture = qEnvironmentVariable("PIXANE_CAPTURE"); !capture.isEmpty())
            QTimer::singleShot(qEnvironmentVariableIntValue("PIXANE_CAPTURE_DELAI") > 0
                                   ? qEnvironmentVariableIntValue("PIXANE_CAPTURE_DELAI")
                                   : 8000,
                               fenetre.get(), [f = fenetre.get(), capture] {
                f->grab().save(capture);
                if (auto *b = f->findChild<QMessageBox *>(QStringLiteral("autres_logiciels"))) // fichier d'un autre logiciel
                    b->grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-autres-logiciels.png")));
                // aperçu animé de la galerie d'un modèle : PIXANE_ARRIVEES=<nom du modèle> (-arrivee-<clé>.png : images
                // successives de l'aperçu pour quelques arrivées du texte)
                if (!qEnvironmentVariableIsEmpty("PIXANE_ARRIVEES")) {
                    auto attendreUnPeu = [](int ms) {
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < ms;)
                            QApplication::processEvents(QEventLoop::AllEvents, 10);
                    };
                    Titre t;
                    for (const modeles::Entree &e : modeles::tous())
                        if (e.nom == qEnvironmentVariable("PIXANE_ARRIVEES"))
                            t = e.titre;
                    DialogueModeles de(QString(), QSize(1920, 1080), 25, f);
                    de.modifier(t);
                    de.show();
                    attendreUnPeu(1500);
                    auto *arbre = de.findChild<QTreeWidget *>();
                    for (int k = 0; k < arbre->topLevelItemCount(); ++k)
                        std::printf("categorie %s : %s\n", qPrintable(arbre->topLevelItem(k)->text(0)),
                                    arbre->topLevelItem(k)->isHidden() ? "cachee" : "visible");
                    std::fflush(stdout);
                    QLabel *apercu = nullptr;
                    for (QLabel *l : de.findChildren<QLabel *>())
                        if (!apercu || l->width() * l->height() > apercu->width() * apercu->height())
                            apercu = l;
                    for (QTreeWidgetItemIterator it(arbre); *it; ++it) {
                        const QString cle = (*it)->data(0, Qt::UserRole + 1).toString();
                        if ((*it)->parent() && (cle == QLatin1String("tombe") || cle == QLatin1String("machine") || cle == QLatin1String("eparpille"))
                            && (*it)->parent()->text(0).contains(QStringLiteral("texte"))) {
                            arbre->setCurrentItem(*it);
                            attendreUnPeu(400);
                            QImage bande(240 * 12, 135, QImage::Format_RGB32);
                            QPainter pb(&bande);
                            for (int j = 0; j < 12; ++j) {
                                pb.drawPixmap(QRect(240 * j, 0, 240, 135), apercu->grab());
                                attendreUnPeu(120);
                            }
                            pb.end();
                            bande.save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-arrivee-%1.png").arg(cle)));
                        }
                    }
                }
                if (!qEnvironmentVariableIsEmpty("PIXANE_GALERIE")) { // fenêtre des modèles et galerie d'un titre posé
                    auto attendre = [] {
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 6000;)
                            QApplication::processEvents(QEventLoop::AllEvents, 50);
                    };
                    DialogueModeles dm(QString(), QSize(1920, 1080), 25, f);
                    dm.choisir(qEnvironmentVariable("PIXANE_GALERIE"));
                    dm.show();
                    attendre();
                    dm.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-galerie.png")));
                    dm.hide();
                    Titre t = titres::parDefaut(QStringLiteral("centre"));
                    t.texte = QStringLiteral("Bar Le Soleil");
                    t.effetTexte = QStringLiteral("neon");
                    DialogueModeles de(QString(), QSize(1920, 1080), 25, f);
                    de.modifier(t);
                    de.show();
                    attendre();
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-galerie-titre.png")));
                }
                // égaliseur d'une piste : PIXANE_EGALISEUR=1 (-egaliseur.png)
                if (!qEnvironmentVariableIsEmpty("PIXANE_EGALISEUR")) {
                    Moteur m;
                    int piste = 0;
                    for (const PisteInfo &p : m.pistes())
                        if (!p.video && !piste)
                            piste = p.id;
                    SonPiste sp;
                    sp.bandes[0] = -4;
                    sp.bandes[3] = 3;
                    sp.bandes[4] = 2;
                    sp.bandes[1] = -2;
                    sp.compresseur = 1;
                    m.reglerSonPiste(piste, sp);
                    DialogueSonPiste de(&m, piste, f);
                    de.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 600;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-egaliseur.png")));
                }
                // cadre à la souris : PIXANE_CADRE=<vidéo> (-cadre1.png : titre choisi, -cadre2.png : glissé à droite et
                // agrandi, -cadre3.png : vidéo recadrée à la souris)
                if (!qEnvironmentVariableIsEmpty("PIXANE_CADRE")) {
                    auto attendreUnPeu = [](int ms) {
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < ms;)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                    };
                    Moteur m;
                    m.ajouterALaFin(qEnvironmentVariable("PIXANE_CADRE"));
                    const int video = m.clips().isEmpty() ? 0 : m.clips().first().id;
                    Titre t = titres::parDefaut(QStringLiteral("centre"));
                    t.texte = QStringLiteral("Pixane Video");
                    const int titre = m.ajouterTitre(t, 0);
                    EcranVideo ecran;
                    ecran.resize(800, 470);
                    auto *cadreur = new Cadreur(&m, &ecran);
                    QObject::connect(&m, &Moteur::imagePrete, &ecran, [&](const QImage &im) { ecran.montrer(im, m.rapportAffichage()); });
                    ecran.show();
                    m.allerA(40);
                    cadreur->setClip(titre);
                    attendreUnPeu(1500);
                    const QString base = QString(capture).replace(QStringLiteral(".png"), QString());
                    ecran.grab().save(base + QStringLiteral("-cadre1.png"));
                    auto souris = [&](QEvent::Type type, QPointF p) {
                        QMouseEvent ev(type, p, cadreur->mapToGlobal(p), type == QEvent::MouseButtonRelease ? Qt::LeftButton : Qt::LeftButton,
                                       type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(cadreur, &ev);
                    };
                    QRectF image, visible;
                    cadreur->zones(image, visible);
                    const QRectF ec = ecran.cadre();
                    const QPointF milieu(ec.left() + visible.center().x() * ec.width(), ec.top() + visible.center().y() * ec.height());
                    souris(QEvent::MouseButtonPress, milieu);
                    souris(QEvent::MouseMove, milieu + QPointF(160, 90));
                    souris(QEvent::MouseButtonRelease, milieu + QPointF(160, 90));
                    cadreur->zones(image, visible);
                    const QPointF coin(ec.left() + visible.right() * ec.width(), ec.top() + visible.bottom() * ec.height());
                    souris(QEvent::MouseButtonPress, coin);
                    souris(QEvent::MouseMove, coin + QPointF(60, 30));
                    souris(QEvent::MouseButtonRelease, coin + QPointF(60, 30));
                    attendreUnPeu(1500);
                    ecran.grab().save(base + QStringLiteral("-cadre2.png"));
                    std::printf("cadre titre : x %.1f y %.1f zoom %.1f\n", m.clip(titre).effets.x, m.clip(titre).effets.y, m.clip(titre).effets.zoom);
                    cadreur->setClip(video);
                    // sans le bouton Recadrer : les poignées des bords recadrent, l'image ne bouge pas
                    attendreUnPeu(300);
                    cadreur->zones(image, visible);
                    const QPointF gauche(ec.left() + visible.left() * ec.width(), ec.top() + visible.center().y() * ec.height());
                    souris(QEvent::MouseButtonPress, gauche);
                    souris(QEvent::MouseMove, gauche + QPointF(150, 0));
                    souris(QEvent::MouseButtonRelease, gauche + QPointF(150, 0));
                    const QPointF haut(ec.left() + visible.center().x() * ec.width(), ec.top() + visible.top() * ec.height());
                    souris(QEvent::MouseButtonPress, haut);
                    souris(QEvent::MouseMove, haut + QPointF(0, 60));
                    souris(QEvent::MouseButtonRelease, haut + QPointF(0, 60));
                    attendreUnPeu(1500);
                    ecran.grab().save(base + QStringLiteral("-cadre3.png"));
                    std::printf("recadrage video : gauche %.1f haut %.1f, position x %.1f y %.1f zoom %.1f\n",
                                m.clip(video).effets.gauche, m.clip(video).effets.haut, m.clip(video).effets.x,
                                m.clip(video).effets.y, m.clip(video).effets.zoom);
                    std::fflush(stdout);
                }
                // menu du clic droit d'un clip : PIXANE_MENU=<vidéo> (-menu.png, -menu-son.png)
                if (!qEnvironmentVariableIsEmpty("PIXANE_MENU")) {
                    Moteur m;
                    LigneTemps lt(&m); // avant le clip : elle suit le montage
                    m.ajouterALaFin(qEnvironmentVariable("PIXANE_MENU"));
                    QApplication::processEvents();
                    lt.resize(1000, 300);
                    QMenu menu;
                    lt.menuClip(menu, m.clipsV1().first().id, 300);
                    auto montrer = [&](QMenu *mm, const QString &suffixe) {
                        mm->ensurePolished();
                        mm->resize(mm->sizeHint());
                        mm->grab().save(QString(capture).replace(QStringLiteral(".png"), suffixe));
                    };
                    montrer(&menu, QStringLiteral("-menu.png"));
                    for (QAction *a : menu.actions())
                        if (a->menu() && a->text().startsWith(QLatin1String("So")))
                            montrer(a->menu(), QStringLiteral("-menu-son.png"));
                    if (auto *ia = f->findChild<QMenu *>(QStringLiteral("menu_ia"))) { // menu IA de la fenêtre
                        emit ia->aboutToShow();
                        montrer(ia, QStringLiteral("-menu-ia.png"));
                    }
                }
                // recherche dans ce qui est dit : PIXANE_RECHERCHE=<vidéo> (-recherche.png ; sous-titres d'exemple)
                if (!qEnvironmentVariableIsEmpty("PIXANE_RECHERCHE")) {
                    Moteur m;
                    m.ajouterALaFin(qEnvironmentVariable("PIXANE_RECHERCHE"));
                    const int ips = int(m.ips());
                    m.ajouterSousTitres({{2 * ips, 4 * ips, QStringLiteral("Bonjour et bienvenue sur la plage.")},
                                         {5 * ips, 8 * ips, QStringLiteral("Les enfants jouent dans les vagues.")},
                                         {9 * ips, 12 * ips, QStringLiteral("Demain, retour à la plage avec le pique-nique.")}},
                                        titres::parDefaut(QStringLiteral("legende")));
                    DialogueRecherche d(&m, f);
                    d.preparer();
                    d.show();
                    if (auto *champ = d.findChild<QLineEdit *>())
                        champ->setText(QStringLiteral("plage"));
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 600;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-recherche.png")));
                    DialogueTraduction t(&m, f); // même montage : traduction des sous-titres (-traduction.png)
                    t.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 400;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    t.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-traduction.png")));
                }
                // informations sur un fichier : PIXANE_INFOS=<fichier> (-infos.png)
                if (const QString fi = qEnvironmentVariable("PIXANE_INFOS"); !fi.isEmpty()) {
                    DialogueInfosFichier d(fi, f);
                    d.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 400;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-infos.png")));
                    DialogueEtiquettes de(fi, f);
                    de.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 400;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-etiquettes.png")));
                    std::fputs(d.texte().toUtf8().constData(), stdout);
                }
                // égaliseur, compresseur et plugins d'une piste : PIXANE_PLUGIN=<fichier .clap> (-son-piste.png)
                if (const QString pl = qEnvironmentVariable("PIXANE_PLUGIN"); !pl.isEmpty()) {
                    Moteur m;
                    SonPiste sp;
                    sp.bandes[0] = 4;
                    sp.plugins << PluginSon{QStringLiteral("clap"), pl, QStringLiteral("net.pixane.essai.gain"),
                                            QStringLiteral("Gain d'essai"), {}, true}
                               << PluginSon{QStringLiteral("vst3"), QStringLiteral("C:/absent/Exemple.vst3"), QStringLiteral("0"),
                                            QStringLiteral("Réverbération"), {}, false};
                    m.reglerSonPiste(m.pisteAudio(0), sp);
                    DialogueSonPiste d(&m, m.pisteAudio(0), f);
                    d.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 400;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-son-piste.png")));
                }
                // fenêtre Packs Pixane avec un pack ajouté : PIXANE_PACKS=<.pixpack> (-packs.png)
                if (const QString pk = qEnvironmentVariable("PIXANE_PACKS"); !pk.isEmpty()) {
                    DialoguePacks d(f);
                    d.ajouter(pk);
                    d.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 400;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-packs.png")));
                }
                // galerie des effets, catégorie Plugins OpenFX : PIXANE_EFFETS=1 (-effets.png)
                if (!qEnvironmentVariableIsEmpty("PIXANE_EFFETS")) {
                    DialogueEffets d(QImage(), f);
                    d.show();
                    if (auto *c = d.findChild<QComboBox *>(); c && c->findData(QStringLiteral("ofx")) >= 0)
                        c->setCurrentIndex(c->findData(QStringLiteral("ofx")));
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 600;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-effets.png")));
                }
                // multicaméra : PIXANE_MULTICAM=<vidéo a>|<vidéo b> (-multicam.png : choix, -cameras.png : panneau)
                if (!qEnvironmentVariableIsEmpty("PIXANE_MULTICAM")) {
                    const QStringList v = qEnvironmentVariable("PIXANE_MULTICAM").split(QLatin1Char('|'));
                    auto attendreUnPeu = [](int ms) {
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < ms;)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                    };
                    DialogueMulticam dm(v, f);
                    dm.show();
                    attendreUnPeu(400);
                    dm.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-multicam.png")));
                    Moteur m;
                    m.poserMulticam(v, QVector<int>(v.size(), 0), 0, 0);
                    m.basculerAngle(2, 40);
                    m.allerA(50);
                    PanneauAngles pa(&m, f);
                    pa.show();
                    attendreUnPeu(1500);
                    pa.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-cameras.png")));
                }
                // capture : PIXANE_CAPTURE_ECRAN=1 : la fenêtre de choix (-capture.png)
                if (!qEnvironmentVariableIsEmpty("PIXANE_CAPTURE_ECRAN")) {
                    DialogueCapture dc(capture::lister(), f);
                    dc.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 600;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    dc.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-capture.png")));
                }
                // voix off : PIXANE_VOIX=1 : la fenêtre (-voix.png), micros trouvés et 1,5 s enregistrée (-voix.txt)
                if (!qEnvironmentVariableIsEmpty("PIXANE_VOIX")) {
                    Moteur m;
                    DialogueVoixOff dv(&m, QDir::temp().filePath(QStringLiteral("pixane-essai-voix")), f);
                    dv.show();
                    auto attendre = [](int ms) {
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < ms;)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                    };
                    attendre(800);
                    dv.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-voix.png")));
                    QString rapport;
                    for (auto *c : dv.findChildren<QCheckBox *>())
                        if (c->text().contains(QStringLiteral("3")))
                            c->setChecked(false); // sans décompte
                    for (auto *b : dv.findChildren<QPushButton *>())
                        if (b->text().contains(QChar(0x25CF)))
                            b->click();
                    attendre(1500);
                    if (auto *src = dv.findChild<QAudioSource *>())
                        rapport += QStringLiteral("etat %1 erreur %2 octets traites %3 format %4 Hz %5 canaux\n")
                                       .arg(int(src->state())).arg(int(src->error())).arg(src->processedUSecs())
                                       .arg(src->format().sampleRate()).arg(src->format().channelCount());
                    for (const QAudioDevice &d : QMediaDevices::audioInputs())
                        rapport += QStringLiteral("micro : %1\n").arg(d.description());
                    for (auto *b : dv.findChildren<QPushButton *>())
                        if (b->text().contains(QChar(0x25A0)))
                            b->click();
                    rapport += QStringLiteral("fichier %1, %2 s, resultat %3\n").arg(dv.fichier()).arg(dv.secondes()).arg(dv.result());
                    QFile fr(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-voix.txt")));
                    if (fr.open(QIODevice::WriteOnly))
                        fr.write(rapport.toUtf8());
                }
                // transition choisie sur la ligne de temps (× et poignées) : PIXANE_TRANSITION=<vidéo> (-transition.png)
                if (const QString fv = qEnvironmentVariable("PIXANE_TRANSITION"); !fv.isEmpty()) {
                    Moteur m;
                    LigneTemps lt(&m);
                    lt.resize(900, 300);
                    lt.show();
                    const int a = m.ajouterALaFin(fv);
                    const int b = m.ajouterALaFin(fv);
                    const int t = m.ajouterTransition(a, b, QStringLiteral("fondu"), 50);
                    QApplication::processEvents();
                    lt.ajusterAuMontage();
                    lt.choisirTransition(t);
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 600;)
                        QApplication::processEvents(QEventLoop::AllEvents, 20);
                    lt.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-transition.png")));
                    // poignée de droite tirée de 60 pixels : la transition s'allonge
                    QByteArray rapport;
                    {
                        const QRectF r0 = lt.rectDeTransition(t);
                        const int avant = m.transition(t)->duree;
                        const QPointF p0(r0.right() - 3, r0.center().y()), p1 = p0 + QPointF(60, 0);
                        QMouseEvent a0(QEvent::MouseButtonPress, p0, lt.mapToGlobal(p0), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(&lt, &a0);
                        for (int k = 1; k <= 6; ++k) {
                            const QPointF pk = p0 + QPointF(10 * k, 0);
                            QMouseEvent mv(QEvent::MouseMove, pk, lt.mapToGlobal(pk), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                            QApplication::sendEvent(&lt, &mv);
                        }
                        QMouseEvent l0(QEvent::MouseButtonRelease, p1, lt.mapToGlobal(p1), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(&lt, &l0);
                        rapport += "duree " + QByteArray::number(avant) + " -> " + QByteArray::number(m.transition(t)->duree) + "; ";
                        lt.choisirTransition(t);
                        QApplication::processEvents();
                    }
                    // clic sur le × : la transition doit disparaître (résultat dans -transition.txt)
                    const QRectF bande = lt.rectDeTransition(t);
                    const double d = std::clamp(bande.height() * 0.95, 14.0, 20.0);
                    const QPointF x(bande.right(), bande.top() - d * 0.25);
                    QMouseEvent appui(QEvent::MouseButtonPress, x, lt.mapToGlobal(x), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(&lt, &appui);
                    QMouseEvent lache(QEvent::MouseButtonRelease, x, lt.mapToGlobal(x), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(&lt, &lache);
                    QFile r(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-transition.txt")));
                    if (r.open(QIODevice::WriteOnly))
                        r.write(rapport + (m.transition(t) ? "transition encore la" : "transition retiree par le x"));
                    QApplication::processEvents();
                    lt.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-transition-2.png")));
                }
                // images clés : PIXANE_CLES=<vidéo> : le panneau PROPRIÉTÉS d'un clip animé (-cles.png)
                if (const QString fv = qEnvironmentVariable("PIXANE_CLES"); !fv.isEmpty()) {
                    Moteur m;
                    const int id = m.ajouterALaFin(fv);
                    Effets e;
                    const int e0 = m.clip(id).entree;
                    e.cles[QStringLiteral("zoom")] = Cles{{e0, Cle{100, 1}}, {e0 + 50, Cle{160, 1}}};
                    e.cles[QStringLiteral("opacite")] = Cles{{e0, Cle{0, 0}}, {e0 + 25, Cle{100, 0}}};
                    e.moyens = {0.4, 0.3, 10};
                    e.courbes[0] = {{0, 0.05}, {0.3, 0.22}, {0.7, 0.8}, {1, 1}};
                    e.incruster = true;
                    e.masque = 2;
                    m.reglerEffets(id, e);
                    m.allerA(m.clip(id).debut + 25);
                    ProprietesClip pc(&m);
                    pc.resize(460, 3600);
                    pc.show();
                    pc.montrerClip(id);
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 3000;)
                        QApplication::processEvents(QEventLoop::AllEvents, 50);
                    pc.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-cles.png")));
                    {   // chaque carte de chaque genre de clip, à la largeur la plus étroite : photo et largeur demandée
                        QFile mesure(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-cartes.txt")));
                        (void)mesure.open(QIODevice::WriteOnly);
                        QVector<QPair<QString, int>> genres{{QStringLiteral("video"), id}};
                        for (int x : m.lies(id))
                            if (m.clip(x).estSon)
                                genres.append({QStringLiteral("son"), x});
                        m.ajouterTitre(titres::parDefaut(titres::modeles().first().cle), 0);
                        for (const ClipPose &k : m.clips())
                            if (k.estTitre)
                                genres.append({QStringLiteral("titre"), k.id});
                        const int etroit = pc.minimumSizeHint().width();
                        pc.resize(std::max(etroit, pc.minimumWidth()), 1500);
                        mesure.write("panneau " + QByteArray::number(pc.width()) + "\n");
                        for (const auto &[genre, k] : genres) {
                            pc.montrerClip(k);
                            for (QFrame *f : pc.findChildren<QFrame *>(QStringLiteral("carte_prop"))) {
                                auto *carte = dynamic_cast<CarteProp *>(f);
                                if (!carte || carte->isHidden())
                                    continue;
                                if (!carte->ouverte())
                                    carte->clic();
                                for (int t = 0; t < 6; ++t)
                                    QApplication::processEvents(QEventLoop::AllEvents, 30);
                                mesure.write((genre + ' ' + carte->id + ' ').toUtf8() + QByteArray::number(carte->minimumSizeHint().width()) + " / "
                                             + QByteArray::number(carte->width()) + "\n");
                                pc.grab().save(QString(capture).replace(QStringLiteral(".png"), "-carte-" + genre + "-" + carte->id + ".png"));
                            }
                        }
                        // essais des cartes : lignes « ok » ou « ERREUR »
                        auto attendre = [] { for (int t = 0; t < 6; ++t) QApplication::processEvents(QEventLoop::AllEvents, 30); };
                        auto essai = [&](bool juste, const char *nom) { mesure.write((juste ? "ok      " : "ERREUR  ") + QByteArray(nom) + "\n"); };
                        auto cartes = [&](bool ouvertes) {
                            QStringList l;
                            for (QFrame *f : pc.findChildren<QFrame *>(QStringLiteral("carte_prop")))
                                if (auto *k = dynamic_cast<CarteProp *>(f); k && !k->isHidden() && (!ouvertes || k->ouverte()))
                                    l << k->id;
                            return l;
                        };
                        auto lignes = [&](bool ouvertes) {
                            QStringList l;
                            for (QGroupBox *g : pc.findChildren<QGroupBox *>(QStringLiteral("ligne_prop")))
                                if (auto *k = dynamic_cast<LigneProp *>(g); k && k->isVisible() && (!ouvertes || k->ouverte()))
                                    l << k->property("titre").toString();
                            return l;
                        };
                        auto pile = [&] { QStringList l; for (const auto &a : m.clip(id).effets.pile) l << a.id; return l; };
                        auto ajouter = [&](const char *effet) {
                            Effets x = m.clip(id).effets;
                            EffetAjoute a;
                            a.id = QString::fromLatin1(effet);
                            for (double v : effets::valeursParDefaut(effet))
                                a.valeurs << v;
                            x.pile << a;
                            m.reglerEffets(id, x);
                            attendre();
                        };
                        pc.montrerClip(id);
                        attendre();
                        essai(cartes(false) == QStringList({"place", "couleurs", "etalonnage", "effets", "masque", "vitesse", "fondus"}), "cartes d'une video");
                        essai(cartes(true).size() == 1, "une seule carte ouverte");
                        const auto noms = effets::catalogue();
                        const std::string e1 = noms[0].id, e2 = noms[1].id, e3 = noms[2].id;
                        ajouter(e1.c_str());
                        essai(cartes(true) == QStringList("effets") && lignes(true).size() == 1, "un effet ajoute ouvre sa carte et sa ligne");
                        ajouter(e2.c_str());
                        ajouter(e3.c_str());
                        essai(lignes(false).size() == 3 && lignes(true) == QStringList(lignes(false).last()), "trois effets : trois lignes, la derniere ouverte");
                        pc.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-carte-pile.png")));
                        {
                            const QStringList avant = pile();
                            const QStringList nomsAvant = lignes(false);
                            // la poignée de la dernière ligne, tirée tout en haut à la souris
                            LigneProp *der = nullptr;
                            LigneProp *pre = nullptr;
                            for (QGroupBox *g : pc.findChildren<QGroupBox *>(QStringLiteral("ligne_prop")))
                                if (auto *k = dynamic_cast<LigneProp *>(g); k && k->isVisible()) {
                                    if (!pre)
                                        pre = k;
                                    der = k;
                                }
                            QLabel *poignee = nullptr;
                            for (QLabel *q : der->findChildren<QLabel *>())
                                if (q->text() == QStringLiteral("⠿"))
                                    poignee = q;
                            const QPointF p0 = QPointF(poignee->rect().center());
                            const QPointF haut = QPointF(poignee->mapFromGlobal(pre->mapToGlobal(QPoint(20, 2))));
                            auto souris = [&](QEvent::Type t, const QPointF &p, Qt::MouseButton b, Qt::MouseButtons bs) {
                                QMouseEvent ev(t, p, poignee->mapToGlobal(p), b, bs, Qt::NoModifier);
                                QApplication::sendEvent(poignee, &ev);
                            };
                            souris(QEvent::MouseButtonPress, p0, Qt::LeftButton, Qt::LeftButton);
                            souris(QEvent::MouseMove, (p0 + haut) / 2, Qt::NoButton, Qt::LeftButton);
                            souris(QEvent::MouseMove, haut, Qt::NoButton, Qt::LeftButton);
                            souris(QEvent::MouseButtonRelease, haut, Qt::LeftButton, Qt::NoButton);
                            attendre();
                            essai(pile() == QStringList({avant[2], avant[0], avant[1]}), "poignee tiree : le dernier effet passe en premier");
                            essai(lignes(true) == QStringList(nomsAvant[2]), "l'effet deplace reste ouvert");
                            m.annuler();
                            attendre();
                            essai(pile().isEmpty() && lignes(false).isEmpty(), "annuler (retouches successives : une seule etape) : lignes parties");
                            m.retablir();
                            attendre();
                            essai(pile().first() == avant[2] && lignes(false).size() == 3, "retablir : les trois lignes, dans le nouvel ordre");
                        }
                        auto *cherche = pc.findChild<QLineEdit *>(QStringLiteral("chercher_reglage"));
                        cherche->setText(QStringLiteral("nettete"));
                        attendre();
                        essai(cartes(false) == QStringList("effets") && cartes(true) == QStringList("effets"), "chercher « nettete » : la carte Effets seulement");
                        cherche->setText(QStringLiteral("zoom"));
                        attendre();
                        essai(cartes(false).contains("place") && !cartes(false).contains("fondus"), "chercher « zoom »");
                        cherche->clear();
                        attendre();
                        essai(cartes(false).size() == 7 && cartes(true) == QStringList("effets"), "recherche effacee : comme avant");
                        for (const auto &[genre, k] : genres)
                            if (genre == QLatin1String("titre")) {
                                pc.montrerClip(k);
                                attendre();
                                essai(cartes(true).size() == 1, "titre : une carte ouverte meme si « Effets » n'existe pas");
                            }
                        pc.montrerClip(id);
                        attendre();
                        essai(cartes(true) == QStringList("effets"), "retour sur la video : la carte choisie revient");
                    }
                    for (QScrollArea *z : pc.findChildren<QScrollArea *>()) // le bas du panneau (fond vert, masque)
                        if (z->isVisible())
                            z->verticalScrollBar()->setValue(z->verticalScrollBar()->maximum());
                    QApplication::processEvents();
                    pc.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-cles-bas.png")));
                    Mesures me;
                    me.resize(560, 300);
                    me.show();
                    me.montrer(m.imageDuClip(id, 25, QSize(640, 360)));
                    QApplication::processEvents();
                    me.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-mesures.png")));
                    m.pause();
                }
                if (!qEnvironmentVariableIsEmpty("PIXANE_PANNEAUX")) { // panneaux dépliés, tous repliés, aperçu agrandi
                    auto image = [&](const char *suffixe) {
                        for (int i = 0; i < 20; ++i) {
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                            QThread::msleep(10);
                        }
                        f->grab().save(QString(capture).replace(QStringLiteral(".png"), QLatin1String(suffixe)));
                    };
                    const auto titres = f->findChildren<TitrePanneau *>();
                    for (auto *t : titres)
                        t->replier(false);
                    image("-deplies.png");
                    if (auto *lt = f->findChild<LigneTemps *>(); lt && vignettes_panneaux::mesImages()) {
                        if (auto *mo = f->findChild<Moteur *>(); mo && !mo->clipsV1().isEmpty())
                            lt->choisir(mo->clipsV1().last().id); // EFFETS : images du clip choisi
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 1200;)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                    }
                    {
                        QElapsedTimer ch;
                        ch.start();
                        PanneauTransitions().montrer({}, {});
                        const qint64 un = ch.restart();
                        PanneauEffets().montrer({});
                        std::printf("calcul des vignettes (deux fois) : transitions %lld ms, effets %lld ms\n", un, ch.elapsed());
                    }
                    // panneaux TRANSITIONS et EFFETS en grand, puis une vignette animée sous la souris (-vignettes-*.png)
                    for (const char *nom : {"dock_transitions", "dock_effets"}) {
                        auto *dock = f->findChild<QDockWidget *>(QLatin1String(nom));
                        auto *liste = dock ? dock->findChild<QListWidget *>() : nullptr;
                        if (!liste && dock)
                            liste = qobject_cast<QListWidget *>(dock->widget());
                        if (!liste)
                            continue;
                        QListWidget copie;
                        copie.setViewMode(QListView::IconMode);
                        copie.setIconSize(liste->iconSize());
                        copie.setGridSize(liste->gridSize());
                        copie.setWordWrap(true);
                        copie.resize(liste->gridSize().width() * 8 + 30, liste->gridSize().height() * 8);
                        for (int i = 0; i < liste->count(); ++i)
                            copie.addItem(new QListWidgetItem(liste->item(i)->icon(), liste->item(i)->text()));
                        copie.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-vignettes-%1.png").arg(QLatin1String(nom))));
                        const QPointF ici(liste->visualItemRect(liste->item(10)).center());
                        QMouseEvent sm(QEvent::MouseMove, ici, liste->viewport()->mapToGlobal(ici), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                        const qint64 avant = liste->item(10)->icon().cacheKey();
                        QApplication::sendEvent(liste->viewport(), &sm);
                        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 900;)
                            QApplication::processEvents(QEventLoop::AllEvents, 10);
                        const bool anime = liste->item(10)->icon().cacheKey() != avant;
                        QEvent sortie(QEvent::Leave);
                        QApplication::sendEvent(liste->viewport(), &sortie);
                        std::printf("%s : %d vignettes, animée %d, remise %d\n", nom, int(liste->count()), anime,
                                    liste->item(10)->icon().cacheKey() == avant);
                        std::fflush(stdout);
                    }
                    for (auto *t : titres)
                        t->replier(true);
                    image("-replies.png");
                    for (auto *t : titres)
                        t->replier(false);
                    if (auto *e = f->findChild<EcranVideo *>()) {
                        e->montrer(QImage(qEnvironmentVariable("PIXANE_PANNEAUX")), 16.0 / 9.0);
                        QWheelEvent r(QPointF(e->width() * 0.7, e->height() * 0.4), e->mapToGlobal(QPointF(0, 0)), QPoint(),
                                      QPoint(0, 600), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                        QApplication::sendEvent(e, &r);
                    }
                    image("-zoom.png");
                    QSettings().setValue(QStringLiteral("fenetre/etat"), f->saveState()); // relu au lancement d'essai suivant
                    QSettings().setValue(QStringLiteral("fenetre/replie_dock_medias"), true);
                    QSettings().setValue(QStringLiteral("fenetre/replie_dock_projet"), false);
                }
                // et chaque onglet des Préférences : <fichier>-preferences-<n>.png
                DialoguePreferences d(f);
                d.show();
                if (auto *onglets = d.findChild<QTabWidget *>()) {
                    for (int i = 0; i < onglets->count(); ++i) {
                        onglets->setCurrentIndex(i);
                        for (int n = 0; n < 5; ++n) { // laisser la page prendre sa place avant la photo
                            QApplication::processEvents();
                            QThread::msleep(30);
                        }
                        d.grab().save(QString(capture).replace(QStringLiteral(".png"),
                                                               QStringLiteral("-preferences-%1.png").arg(i)));
                    }
                    onglets->setCurrentIndex(0);
                }
                // parties dépliées (« Traduire… ») : -preferences-deplie.png
                if (auto *onglets = d.findChild<QTabWidget *>()) {
                    onglets->setCurrentIndex(0);
                    for (auto *b : d.findChildren<QToolButton *>(QStringLiteral("depliable")))
                        b->setChecked(true);
                    for (int n = 0; n < 5; ++n) {
                        QApplication::processEvents();
                        QThread::msleep(30);
                    }
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-preferences-deplie.png")));
                    for (auto *b : d.findChildren<QToolButton *>(QStringLiteral("depliable")))
                        b->setChecked(false);
                    onglets->setCurrentIndex(onglets->count() - 1); // la page la plus longue (IA)
                    QApplication::processEvents();
                    if (auto *z = qobject_cast<QScrollArea *>(onglets->currentWidget()))
                        z->verticalScrollBar()->setValue(z->verticalScrollBar()->maximum());
                    QApplication::processEvents();
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-preferences-bas.png")));
                }
                d.close();
                // et les fenêtres d'aide : <fichier>-aide-<n>.png
                auto image = [&](QWidget *w, int n) {
                    w->show();
                    QApplication::processEvents();
                    w->grab().save(QString(capture).replace(QStringLiteral(".png"),
                                                           QStringLiteral("-aide-%1.png").arg(n)));
                    w->close();
                };
                aide::APropos propos(f);
                image(&propos, 0);
                aide::FenetreGuide guide(f);
                guide.ouvrir(QStringLiteral("Raccourcis"));
                image(&guide, 1);
                aide::FenetreTiers tiers(f);
                image(&tiers, 2);
                aide::FenetreLicence licence(f);
                image(&licence, 3);
                aide::FenetreGuide tutos(f, true);
                tutos.ouvrir();
                image(&tutos, 9);
                // question sur la taille : PIXANE_CADRAGE=<image ou vidéo> : -cadrage.png
                if (const QString fc = qEnvironmentVariable("PIXANE_CADRAGE"); !fc.isEmpty()) {
                    Moteur mc;
                    DialogueCadrage dc(mc, fc, f);
                    dc.show();
                    QApplication::processEvents();
                    dc.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-cadrage.png")));
                }
                // générique : taper dans la vraie case, plus long blocage de la fenêtre dans -frappe.txt
                if (qEnvironmentVariableIsSet("PIXANE_FRAPPE")) {
                    for (auto *m : f->findChildren<QAction *>())
                        if (m->text() == titres::nomModele(QStringLiteral("generique"))) {
                            m->trigger();
                            break;
                        }
                    QElapsedTimer ch;
                    ch.start();
                    qint64 pire = 0, frappes = 0;
                    QPlainTextEdit *texte = nullptr;
                    for (auto *e : f->findChildren<QPlainTextEdit *>())
                        if (e->isVisible() && !texte)
                            texte = e;
                    while (ch.elapsed() < 12000 && texte) {
                        QElapsedTimer un;
                        un.start();
                        if (frappes % 6 < 4) // quatre lettres, puis une pause (le montage est refait)
                            texte->insertPlainText(frappes % 12 == 0 ? QStringLiteral("\n") : QStringLiteral("a"));
                        ++frappes;
                        QApplication::processEvents();
                        pire = std::max(pire, un.elapsed());
                        QThread::msleep(frappes % 6 < 4 ? 60 : 250);
                    }
                    QFile fr(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-frappe.txt")));
                    if (fr.open(QIODevice::WriteOnly))
                        fr.write(QStringLiteral("case trouvee %1, %2 tours, plus long blocage %3 ms, %4 lettres\n")
                                     .arg(texte != nullptr).arg(frappes).arg(pire).arg(texte ? texte->toPlainText().size() : 0).toUtf8());
                }
                // journal de fonctionnement : PIXANE_JOURNAL=1 : -journal.png (mode dépannage allumé, une ligne choisie)
                if (!qEnvironmentVariableIsEmpty("PIXANE_JOURNAL")) {
                    auto attendre = [](int ms) {
                        QElapsedTimer ch;
                        ch.start();
                        while (ch.elapsed() < ms)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                    };
                    for (QAction *a : f->findChildren<QAction *>())
                        if (a->text().contains(QStringLiteral("Journal de fonctionnement")) || a->text().contains(QStringLiteral("Activity log")))
                            a->trigger();
                    attendre(2500);
                    for (QWidget *w : QApplication::topLevelWidgets())
                        if (auto *d = qobject_cast<QDialog *>(w); d && d->isVisible() && d->findChild<QTreeWidget *>()) {
                            for (QCheckBox *c : d->findChildren<QCheckBox *>())
                                if (c->text().startsWith(QStringLiteral("Mode")) || c->text().startsWith(QStringLiteral("Troubleshooting")))
                                    c->setChecked(true);
                            attendre(1500);
                            QTreeWidget *l = d->findChild<QTreeWidget *>();
                            if (l->topLevelItemCount() > 2)
                                l->setCurrentItem(l->topLevelItem(2));
                            attendre(300);
                            d->grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-journal.png")));
                            for (QPushButton *b : d->findChildren<QPushButton *>())
                                if (b->isDefault())
                                    b->click();   // Signaler un bug… (fiche écrite par PIXANE_ESSAI_FICHE)
                            d->close();
                        }
                }
                // 5.1 ajouté à des vidéos finies : PIXANE_AJOUT51=<fichier ou dossier>[|<dossier d'arrivée>[|ia]] : -ajout51.png (avant),
                // puis calcul jusqu'au bout et -ajout51-fin.png
                if (const QStringList a51 = qEnvironmentVariable("PIXANE_AJOUT51").split(QLatin1Char('|')); !a51.first().isEmpty()) {
                    DialogueAjout51 d(f);
                    d.reglerPour(a51.value(2, QStringLiteral("simple")), a51.value(1));
                    d.show();
                    d.ajouter({a51.first()});
                    QApplication::processEvents();
                    d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-ajout51.png")));
                    if (a51.size() > 1) {
                        d.demarrer();
                        while (d.calcule())
                            QApplication::processEvents(QEventLoop::WaitForMoreEvents, 200);
                        d.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-ajout51-fin.png")));
                    }
                }
                // enlever un texte / un élément : PIXANE_ENLEVER=<vidéo> : -enlever-<n>.png (0 texte, 1 élément zoomé)
                if (const QString fv = qEnvironmentVariable("PIXANE_ENLEVER"); !fv.isEmpty())
                    for (int n = 0; n < 2; ++n) {
                        texteefface::Couche deja, garde;
                        deja.zones << QRectF(0.02, 0.02, 0.3, 0.12);
                        garde.zones << QRectF(0.4, 0.4, 0.2, 0.2);
                        garde.mode = 2;
                        DialogueTexte dt(fv, 0, 1.8, 0.5, 25, {deja}, {}, n == 1, garde, n == 1 ? 0.4 : -1, f);
                        dt.show();
                        QApplication::processEvents();
                        if (n == 1) {
                            auto *vue = dt.vue();
                            QWheelEvent w(vue->rect().center(), vue->mapToGlobal(QPointF(vue->rect().center())), {}, {0, 480},
                                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                            QApplication::sendEvent(vue, &w);
                        }
                        QApplication::processEvents();
                        dt.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-enlever-%1.png").arg(n)));
                        // la souris : tracer, déplacer, agrandir, peindre (résultats dans -enlever-<n>.txt)
                        QFile fr(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-enlever-%1.txt").arg(n)));
                        fr.open(QIODevice::WriteOnly);
                        auto note = [&](const char *quoi) {
                            const auto c = dt.choix();
                            fr.write(QByteArray(quoi) + " : " + QByteArray::number(c.zones.size()) + " zone(s)");
                            if (!c.zones.isEmpty()) {
                                const QRectF z = c.zones.last();
                                fr.write(QStringLiteral(" [%1 %2 %3 %4]").arg(z.left()).arg(z.top()).arg(z.right()).arg(z.bottom()).toUtf8());
                            }
                            fr.write(QStringLiteral(" peint %1 debut %2 fin %3\n").arg(c.pinceau.width()).arg(c.debut).arg(c.fin).toUtf8());
                        };
                        auto glisser = [&](QPointF a, QPointF b) {
                            QWidget *w = dt.vue();
                            for (int k = 0; k < 4; ++k) {
                                const QPointF p = k == 0 ? a : k == 1 ? (a + b) / 2 : b;
                                QMouseEvent e(k == 0 ? QEvent::MouseButtonPress : k == 3 ? QEvent::MouseButtonRelease : QEvent::MouseMove,
                                              p, w->mapToGlobal(p), k == 1 || k == 2 ? Qt::NoButton : Qt::LeftButton,
                                              k == 3 ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                                QApplication::sendEvent(w, &e);
                            }
                        };
                        auto bouton = [&](const QString &texte) {
                            for (auto *b : dt.findChildren<QAbstractButton *>())
                                if (b->text() == texte)
                                    b->click();
                        };
                        note("depart");
                        bouton(DialogueTexte::tr("Tout retirer (cadres et peinture)"));
                        bouton(DialogueTexte::tr("Rectangle"));
                        glisser({300, 200}, {400, 260});
                        note("trace");
                        glisser({350, 230}, {380, 240});
                        note("deplace de 30, 10");
                        glisser({430, 270}, {450, 280});
                        note("coin tire de 20, 10");
                        bouton(DialogueTexte::tr("Pinceau"));
                        glisser({100, 100}, {160, 100});
                        note("peint");
                        bouton(QStringLiteral("▶"));
                        bouton(DialogueTexte::tr("Fin ici"));
                        note("fin ici (une image plus loin)");
                        bouton(DialogueTexte::tr("Tout le clip"));
                        note("tout le clip");
                    }
                // titres de Pixane Motion : PIXANE_TITRES_MOTION=<png> (voir Fenetre::choisirTitreMotion)
                if (!qEnvironmentVariableIsEmpty("PIXANE_TITRES_MOTION"))
                    for (QAction *a : f->findChildren<QAction *>())
                        if (a->text() == Fenetre::tr("Titres de Pixane Motion…")) {
                            a->trigger();
                            QApplication::processEvents();
                            f->grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-titre-motion-pose.png")));
                            break;
                        }
                // suivi d'un élément : PIXANE_SUIVI=<vidéo>|x0,y0,x1,y1|seconde|fin : -suivi-<n>.png
                if (const QStringList s = qEnvironmentVariable("PIXANE_SUIVI").split(QLatin1Char('|')); s.size() == 4) {
                    const QStringList z = s[1].split(QLatin1Char(','));
                    const double fin = s[3].toDouble();
                    DialogueTexte dt(s[0], 0, fin, s[2].toDouble(), 24, {}, {}, true, {}, -1, f);
                    dt.show();
                    QApplication::processEvents();
                    auto bouton = [&](const QString &texte) {
                        for (auto *b : dt.findChildren<QAbstractButton *>())
                            if (b->text() == texte)
                                b->click();
                    };
                    bouton(DialogueTexte::tr("Rectangle"));
                    QWidget *w = dt.vue();
                    const QSizeF t = QSizeF(1920, 768).scaled(w->size(), Qt::KeepAspectRatio);
                    auto point = [&](int i) {
                        return QPointF((w->width() - t.width()) / 2 + z[i].toDouble() * t.width(),
                                       (w->height() - t.height()) / 2 + z[i + 1].toDouble() * t.height());
                    };
                    for (int k = 0; k < 3; ++k) {
                        const QPointF p = point(k == 0 ? 0 : 2);
                        QMouseEvent e(k == 0 ? QEvent::MouseButtonPress : k == 2 ? QEvent::MouseButtonRelease : QEvent::MouseMove, p,
                                      w->mapToGlobal(p), k == 1 ? Qt::NoButton : Qt::LeftButton,
                                      k == 2 ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(w, &e);
                    }
                    bouton(DialogueTexte::tr("Suivre l'élément qui bouge (IA)"));
                    dt.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-suivi-0.png")));
                    bouton(DialogueTexte::tr("Voir le suivi"));
                    QElapsedTimer ch;
                    ch.start();
                    auto *glissiere = dt.findChildren<QSlider *>().last();
                    while (ch.elapsed() < 90000 && dt.findChild<QProcess *>()) {
                        QApplication::processEvents(QEventLoop::WaitForMoreEvents, 100);
                        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                    }
                    for (int n = 1; n < 3; ++n) {
                        glissiere->setValue(n == 1 ? 3 : glissiere->maximum() - 3);
                        ch.restart();
                        while (ch.elapsed() < 2500)
                            QApplication::processEvents(QEventLoop::AllEvents, 50);
                        dt.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-suivi-%1.png").arg(n)));
                    }
                    QFile fr(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-suivi.txt")));
                    if (fr.open(QIODevice::WriteOnly))
                        fr.write(QStringLiteral("zones %1 suivi %2 fin %3").arg(dt.choix().zones.size()).arg(dt.choix().suivi).arg(dt.choix().fin).toUtf8());
                }
                // fenêtre d'exportation d'un montage 4K avec les réglages d'un 1080p : -export-alerte-<n>.png
                {
                    QSettings s;
                    const QVariant garde = s.value("export/reglages");
                    exportation::Reglages r = exportation::prereglage(QStringLiteral("youtube")).r;
                    r.debit = 5;
                    r.cote = 1080;
                    s.setValue("export/reglages", QJsonDocument(r.json()).toJson());
                    DialogueExport de(QSize(3840, 2160), 16.0 / 9.0, 2250, 25, QString(), f);
                    de.setPistes({false, {QStringLiteral("A1")}, {QStringLiteral("V2"), QStringLiteral("V3")},
                                  {QStringLiteral("a.mp4"), QStringLiteral("b.mp4"), QStringLiteral("c.mp4"), QStringLiteral("d.mp4")}});
                    de.show();
                    for (int n = 0; n < 3; ++n) { // au départ, après « Reprendre la taille », après « Mettre 15 Mb/s »
                        for (int i = 0; i < 10; ++i)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                        de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-alerte-%1.png").arg(n)));
                        for (const char *nom : {"alerte_taille", "alerte_debit"})
                            if (auto *a = de.findChild<QFrame *>(QLatin1String(nom)); a && a->isVisible()) {
                                a->findChild<QPushButton *>()->click();
                                break;
                            }
                    }
                    // piste masquée : question au clic sur « Ajouter » (-export-masquee.png) ; « Revenir » n'exporte pas
                    QTimer::singleShot(300, &de, [&de, &capture] {
                        if (auto *q = de.findChild<QMessageBox *>(QStringLiteral("question_masquees"))) {
                            q->grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-masquee.png")));
                            q->defaultButton()->click();
                        }
                    });
                    de.accept();
                    std::printf("%s  piste masquee : question posee, Revenir n'exporte pas\n",
                                de.isVisible() && de.result() != QDialog::Accepted ? "ok    " : "ERREUR");
                    std::fflush(stdout);
                    s.setValue("export/reglages", garde);
                }
                // PIXANE_HDR=<vidéo HDR> : question (-hdr-question.png), Exporter (-hdr-export-<n>.png), MÉDIAS (-hdr-fenetre.png)
                if (const QString v = qEnvironmentVariable("PIXANE_HDR"); !v.isEmpty()) {
                    auto prendre = [&capture](QWidget *w, const char *nom) {
                        for (int i = 0; i < 15; ++i)
                            QApplication::processEvents(QEventLoop::AllEvents, 20);
                        w->grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-hdr-%1.png").arg(QLatin1String(nom))));
                    };
                    if (auto *me = f->findChild<Medias *>())
                        me->importer({v});
                    if (auto *mo = f->findChild<Moteur *>())
                        mo->ajouterALaFin(v);
                    QApplication::processEvents();
                    if (auto *q = f->findChild<QMessageBox *>(QStringLiteral("question_hdr"))) {
                        prendre(q, "question");
                        q->defaultButton()->click();
                    }
                    prendre(f, "fenetre");
                    Moteur m;
                    m.ajouterALaFin(v);
                    DialogueExport de(m.tailleImage(), 16.0 / 9.0, m.duree(), m.ips(), QString(), f);
                    de.setFichierOrigine(v);
                    de.setHdr(m.controleHdr(), false);
                    de.show();
                    prendre(&de, "export-normal");
                    for (auto *b : de.findChildren<QPushButton *>())
                        if (b->text() == QApplication::translate("DialogueExport", "Comme le fichier d'origine"))
                            b->click();
                    prendre(&de, "export-origine");
                    m.ajouterTitre(Titre(), 0);
                    de.setHdr(m.controleHdr(), true);
                    prendre(&de, "export-titre");
                }
                // PIXANE_CONVERTIR=<vidéo normale> : « Convertir en HDR » (-convertir.png), Exporter ensuite (-convertir-export.png)
                if (const QString v = qEnvironmentVariable("PIXANE_CONVERTIR"); !v.isEmpty()) {
                    DialogueHdr dh(600, 1, 3, f);
                    dh.show();
                    QApplication::processEvents();
                    dh.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-convertir.png")));
                    Moteur m;
                    m.ajouterALaFin(v);
                    Effets e;
                    e.lumieresHdr = 600;
                    m.reglerEffets(m.clipsV1().first().id, e);
                    DialogueExport de(m.tailleImage(), 16.0 / 9.0, m.duree(), m.ips(), QString(), f);
                    de.setHdr(m.controleHdr(), m.veutHdr(m.controleHdr()));
                    de.show();
                    QApplication::processEvents();
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-convertir-export.png")));
                }
                // fenêtre d'exportation : YouTube, ProRes, son seul (MP3) : -export-<n>.png
                {
                    DialogueExport de(QSize(1920, 1080), 16.0 / 9.0, 2250, 25, QStringLiteral("ac3"), f);
                    if (const QString a = qEnvironmentVariable("PIXANE_APERCU_EXPORT"); !a.isEmpty()) // montage .mlt
                        de.setApercu(a, 1500);
                    if (const QString l = qEnvironmentVariable("PIXANE_LOGO"); !l.isEmpty()) { // fenêtre du logo : -logo.png
                        ReglagesLogo rl;
                        rl.fichier = l;
                        rl.opacite = 70;
                        rl.fondu = 1;
                        DialogueLogo dl(QImage(), QSize(1920, 1080), rl, QStringLiteral("Mon logo"), f);
                        dl.show();
                        QApplication::processEvents();
                        dl.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-logo.png")));
                        dl.accept(); // enregistré sous « Mon logo » (réglages d'essai) : choisi plus bas dans -export-logo.png
                    }
                    de.show();
                    auto *liste = de.findChild<QListWidget *>();
                    const QStringList cles{QStringLiteral("youtube"), QStringLiteral("prores"), QStringLiteral("mp3")};
                    for (int n = 0; n < cles.size() && liste; ++n) {
                        for (int i = 0; i < liste->count(); ++i)
                            if (liste->item(i)->data(Qt::UserRole).toString() == cles[n])
                                liste->setCurrentRow(i);
                        QApplication::processEvents();
                        de.grab().save(QString(capture).replace(QStringLiteral(".png"),
                                                                QStringLiteral("-export-%1.png").arg(n)));
                    }
                    // AC3 5.1, puis son d'origine recopié : -export-3.png, -export-4.png
                    auto poser = [&de](const QVariant &v) {
                        for (auto *c : de.findChildren<QComboBox *>())
                            if (const int i = c->findData(v); i >= 0 && (v == "mkv" || c->findData("mkv") < 0))
                                c->setCurrentIndex(i);
                        QApplication::processEvents();
                    };
                    poser("mkv");
                    poser("ac3");
                    poser(6);
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-3.png")));
                    for (const char *piste51 : {"51", "20"}) { // 5.1 créé à partir de la stéréo : -export-51.png, -export-20.png
                        poser(61);
                        poser(QString::fromLatin1(piste51));
                        for (auto *c : de.findChildren<QComboBox *>()) // comme un choix à la souris : l'explication se montre
                            if (c->findData(61) >= 0)
                                emit c->activated(c->currentIndex());
                        for (int n = 0; n < 5; ++n)
                            QApplication::processEvents();
                        de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-%1.png").arg(QLatin1String(piste51))));
                    }
                    poser(2);
                    poser("copie");
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-4.png")));
                    poser("h265"); // case « 10 bits » : -export-10bits.png
                    if (auto *c = de.findChild<QCheckBox *>(QStringLiteral("dix_bits")))
                        c->setChecked(true);
                    QApplication::processEvents();
                    de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-10bits.png")));
                    for (auto *c : de.findChildren<QComboBox *>()) // logo enregistré choisi dans la liste
                        if (const int i = c->findData(QStringLiteral("Mon logo")); i >= 0) {
                            c->setCurrentIndex(i);
                            emit c->activated(i);
                            QApplication::processEvents();
                            de.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-export-logo.png")));
                        }
                    de.close();
                }
                // réglages du montage : montage vide en 3456 × 2160, puis montage avec des clips : -montage-<n>.png
                for (int n = 0; n < 2; ++n) {
                    DialogueMontage dm(QSize(3456, 2160), 30000, 1001, false, n == 0);
                    dm.show();
                    QApplication::processEvents();
                    dm.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-montage-%1.png").arg(n)));
                }
                // éditeur du visualiseur audio, et chaque style dessiné (musique d'exemple) : -visu-<n>.png
                EditeurVisualiseur visu;
                visu.resize(360, 600);
                visu.montrer(titres::parDefaut(QStringLiteral("visualiseur")));
                image(&visu, 4);
                // éditeur d'un sous-titre en karaoké : -aide-5.png
                EditeurTitre et;
                et.resize(360, 760);
                Titre st = titres::parDefaut(QStringLiteral("legende"));
                st.karaoke = true;
                et.montrer(st);
                image(&et, 5);
                // bandeau artiste et titre : PIXANE_BANDEAU=<logo>|artiste|titre|année|couleur : la fenêtre, l'éditeur et
                // des images de l'animation (-bandeau-<n>.png ; n = image sur 157)
                if (const QStringList s = qEnvironmentVariable("PIXANE_BANDEAU").split(QLatin1Char('|')); s.size() >= 5) {
                    Titre tb = titres::parDefaut(QStringLiteral("clip"));
                    tb.logo = titres::logoPng(logo::lire(s[0]));
                    tb.couleur = tb.couleurBarre = QColor(s[4]);
                    if (s.size() > 5)
                        tb.police = s[5]; // facultatif
                    titres::garderOptionsClip(tb);
                    DialogueBandeau db(QStringLiteral("%1 - %2 (%3) o 1080p").arg(s[1], s[2], s[3]), QSize(1920, 1080));
                    db.show();
                    qApp->processEvents();
                    db.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-bandeau-fenetre.png")));
                    et.montrer(db.titre());
                    image(&et, 6);
                    for (int n = 8; n < 157; n = n == 50 ? 110 : n + 2) {
                        QImage fond(1920, 1080, QImage::Format_RGBA8888);
                        fond.fill(QColor(0x50, 0x58, 0x66));
                        QPainter peintre(&fond);
                        peintre.drawImage(0, 0, titres::apercu(db.titre(), fond.size(), 25, 157, n));
                        peintre.end();
                        fond.save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-bandeau-%1.png").arg(n)));
                    }
                }
                // réglage d'un titre de Pixane Motion : PIXANE_TITRE_MOTION=<pixmot>|<nom de la vidéo> (-titre-motion.png)
                if (const QStringList s = qEnvironmentVariable("PIXANE_TITRE_MOTION").split(QLatin1Char('|')); s.size() == 2) {
                    DialogueTitreMotion dm(s[0], projets_motion::choixNeuf(s[0], s[1]), true);
                    dm.show();
                    QElapsedTimer depuis;
                    depuis.start();
                    while (depuis.elapsed() < 8000)
                        qApp->processEvents(QEventLoop::AllEvents, 50);
                    dm.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-titre-motion.png")));
                }
                // nos styles de bandeau : PIXANE_BANDEAUX=1 : la fenêtre d'ajout et une planche par style et par cas
                if (!qEnvironmentVariableIsEmpty("PIXANE_BANDEAUX")) {
                    auto nommer = [&](const QString &n) { return QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-bx-%1.png").arg(n)); };
                    QImage fonce(300, 200, QImage::Format_ARGB32);
                    fonce.fill(Qt::transparent);
                    {
                        QPainter pf(&fonce);
                        pf.setBrush(QColor(12, 14, 20));
                        pf.drawEllipse(60, 10, 180, 180);
                    }
                    for (const auto &st : titres::stylesClip()) {
                        Titre base = titres::parDefaut(QStringLiteral("clip"));
                        titres::reglerStyleClip(base, st.cle);
                        base.texte = QStringLiteral("Baby Baby");
                        base.sousTexte = QStringLiteral("Corona");
                        base.annee = QStringLiteral("1995");
                        titres::garderOptionsClip(base);
                        const QString nom = st.cle;
                        DialogueBandeau db(QStringLiteral("Corona - Baby Baby (1995)"), QSize(1920, 1080));
                        db.show();
                        qApp->processEvents();
                        db.grab().save(nommer(nom + QStringLiteral("-fenetre")));
                        et.montrer(db.titre());
                        image(&et, st.cle.isEmpty() ? 20 : 21);
                        for (int cas = 0; cas < 5; ++cas) {
                            Titre tb = base;
                            if (cas == 1 || cas == 2)
                                tb.texte = QStringLiteral("Can't Get You Out Of My Head (Extended Club Remix)");
                            if (cas == 2)
                                tb.logo.clear();
                            if (cas == 3)
                                tb.logo = titres::logoPng(fonce);
                            if (cas == 4) {
                                tb.texte = QStringLiteral("مرحبا بالعالم");
                                tb.annee.clear();
                                tb.sousTexte.clear();
                            }
                            const QSize t(cas == 1 ? 1080 : 1920, cas == 1 ? 1920 : 1080);
                            const int larg = 760, haut = cas == 1 ? 300 : 214;
                            QImage planche(larg * 3, haut * 4, QImage::Format_RGB32);
                            QPainter pp(&planche);
                            QElapsedTimer ch;
                            ch.start();
                            const int n[12] = {6, 12, 20, 28, 38, 56, 80, 120, 140, 150, 158, 168};
                            for (int i = 0; i < 12; ++i) {
                                const QImage im = titres::apercu(tb, t, 25, 180, n[i]);
                                const QRect r((i % 3) * larg, (i / 3) * haut, larg, haut);
                                pp.fillRect(r, i % 2 ? QColor(0x50, 0x58, 0x66) : QColor(0xd8, 0xdc, 0xe4));
                                pp.setRenderHint(QPainter::SmoothPixmapTransform);
                                const double z = t.width() / (cas == 1 ? 1.0 : 1.35);
                                pp.drawImage(QRectF(r), im, QRectF(0, t.height() - z * haut / larg, z, z * haut / larg));
                            }
                            std::printf("bandeau %s cas %d : %.1f ms par image\n", qPrintable(nom), cas, ch.elapsed() / 12.0);
                            pp.end();
                            planche.save(nommer(nom + QString::number(cas)));
                        }
                        {   // tailles du titre et de l'artiste, séparées
                            QImage planche(760 * 3, 260 * 4, QImage::Format_RGB32);
                            QPainter pp(&planche);
                            const int parts[6][2] = {{100, 100}, {200, 100}, {100, 200}, {200, 200}, {50, 150}, {50, 50}};
                            for (int i = 0; i < 12; ++i) {
                                Titre tb = base;
                                tb.partTitre = parts[i % 6][0];
                                tb.partArtiste = parts[i % 6][1];
                                const QImage im = titres::apercu(tb, QSize(1920, 1080), 25, 180, i < 6 ? 90 : 18);
                                const QRect r((i % 3) * 760, (i / 3) * 260, 760, 260);
                                pp.fillRect(r, i % 2 ? QColor(0x50, 0x58, 0x66) : QColor(0x70, 0x78, 0x86));
                                pp.setRenderHint(QPainter::SmoothPixmapTransform);
                                pp.drawImage(QRectF(r), im, QRectF(0, 1080 - 410, 1200, 410));
                            }
                            pp.end();
                            planche.save(nommer(nom + QStringLiteral("-tailles")));
                        }
                        for (const QSize t : {QSize(1920, 1080), QSize(3840, 2160)}) {
                            QElapsedTimer ch;
                            ch.start();
                            const auto m = titres::preparer(base, t, 25, 180);
                            int total = 0;
                            QSet<QString> fichiers;
                            for (const auto &x : m) {
                                total += x.duree;
                                fichiers << x.fichier;
                            }
                            std::printf("bandeau %s %d : %d morceaux, %d fichiers, %d images, %lld ms\n", qPrintable(nom), t.width(), int(m.size()),
                                        int(fichiers.size()), total, ch.elapsed());
                        }
                        const Titre relu = Titre::depuisJson(base.versJson());
                        std::printf("bandeau %s relu : %s\n", qPrintable(nom), relu == base ? "identique" : "DIFFERENT");
                    }
                    Titre sans = titres::parDefaut(QStringLiteral("clip"));
                    std::printf("logo d'exemple : %s\n", sans.logo == titres::logoExemple() && !sans.logo.isEmpty() ? "oui" : "NON");
                    sans.logo.clear();
                    titres::garderOptionsClip(sans);
                    std::printf("logo enleve, pas revenu : %s\n", titres::parDefaut(QStringLiteral("clip")).logo.isEmpty() ? "oui" : "NON");
                    for (const auto &e : modeles::tous())
                        for (const auto &c : modeles::champs(e.titre))
                            if (c.genre == modeles::Champ::Logo)
                                std::printf("modele %s : logo %s\n", qPrintable(e.id), modeles::logo(e.titre, c.cle).isEmpty() ? "vide" : "present");
                    { // tous les modèles : tel quel, texte principal 200 %, second texte 200 %, 50 et 150 %
                        const int parts[4][2] = {{100, 100}, {200, 100}, {100, 200}, {50, 150}};
                        QVector<Titre> l;
                        for (const auto &e : modeles::tous())
                            if (!e.amoi && e.titre.estModele())
                                l << e.titre;
                        for (int debut = 0, page = 0; debut < l.size(); debut += 11, ++page) {
                            QImage planche(480 * 4, 150 * 11, QImage::Format_RGB32);
                            planche.fill(QColor(0x60, 0x68, 0x76));
                            QPainter pp(&planche);
                            for (int i = 0; i < 44 && debut + i / 4 < l.size(); ++i) {
                                Titre tb = l[debut + i / 4];
                                tb.position = 6;
                                modeles::reglerTexte(tb, QStringLiteral("part_titre"), QString::number(parts[i % 4][0]));
                                modeles::reglerTexte(tb, QStringLiteral("part_sous"), QString::number(parts[i % 4][1]));
                                const int d = titres::dureeConseillee(tb, QSize(1920, 1080), 25);
                                pp.setRenderHint(QPainter::SmoothPixmapTransform);
                                pp.drawImage(QRectF((i % 4) * 480, (i / 4) * 150, 476, 146), titres::apercu(tb, QSize(1920, 1080), 25, d, d / 2),
                                             QRectF(0, 1080 - 368, 1200, 368));
                            }
                            pp.end();
                            planche.save(nommer(QStringLiteral("modeles-%1").arg(page)));
                        }
                    }
                    DialogueModeles dm(QString(), QSize(1920, 1080), 25, f);
                    dm.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 2500;)
                        QApplication::processEvents(QEventLoop::AllEvents, 10);
                    dm.grab().save(nommer(QStringLiteral("galerie")));
                    std::fflush(stdout);
                }
                // modèles de titres : PIXANE_MODELES=<id>|<logo>|<champ=valeur>|… : la fenêtre, l'éditeur et l'animation
                if (const QStringList s = qEnvironmentVariable("PIXANE_MODELES").split(QLatin1Char('|')); s.size() >= 2) {
                    Titre tm;
                    for (const auto &e : modeles::tous())
                        if (e.id == s[0])
                            tm = e.titre;
                    for (const auto &c : modeles::champs(tm))
                        if (c.genre == modeles::Champ::Logo && !s[1].isEmpty())
                            modeles::reglerLogo(tm, c.cle, titres::logoPng(logo::lire(s[1])));
                    for (int i = 2; i < s.size(); ++i) {
                        const QString cle = s[i].section(QLatin1Char('='), 0, 0), val = s[i].section(QLatin1Char('='), 1);
                        if (cle == QLatin1String("police"))
                            tm.police = val;
                        else if (cle == QLatin1String("position"))
                            tm.position = val.toInt();
                        else
                            modeles::reglerTexte(tm, cle, val);
                    }
                    modeles::garderOptions(tm);
                    for (const QSize &z : {QSize(1080, 1920), QSize(1920, 1080)}) { // verticale ; à droite en haut
                        Titre tv = tm;
                        if (z.width() > z.height())
                            tv.position = 2;
                        QImage fond(z, QImage::Format_RGBA8888);
                        fond.fill(QColor(0x50, 0x58, 0x66));
                        QPainter peintre(&fond);
                        peintre.drawImage(0, 0, titres::apercu(tv, z, 25, 150, 70));
                        peintre.end();
                        fond.save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-place-%1.png").arg(z.width())));
                    }
                    for (int i = 0; i < 12; ++i) { // contour transparent : texte (simple, animé), logo
                        const int alpha[3] = {255, 110, 0};
                        Titre tv = i < 6 ? titres::parDefaut(QStringLiteral("centre")) : tm;
                        tv.texte = QStringLiteral("Vacances d'été");
                        tv.contour = true;
                        tv.ombre = false;
                        tv.epaisseurContour = 9;
                        tv.couleurContour = QColor(200, 30, 30, alpha[i % 3]);
                        if (i >= 3 && i < 6)
                            tv.effetTexte = QStringLiteral("reflet");
                        if (i >= 6) {
                            for (const auto &ch : modeles::champs(tv))
                                if (ch.genre == modeles::Champ::Couleur && ch.cle == QLatin1String("lisere"))
                                    modeles::reglerCouleur(tv, ch.cle, QColor(0, 220, 255, alpha[i % 3]));
                            tv.arriveeLogo = i < 9 ? QStringLiteral("relief") : QStringLiteral("morceaux");
                        }
                        QImage fond(1920, 1080, QImage::Format_RGBA8888);
                        QPainter peintre(&fond);
                        for (int y = 0; y < 1080; y += 30)
                            for (int x = 0; x < 1920; x += 30)
                                peintre.fillRect(x, y, 30, 30, (x + y) / 30 % 2 ? QColor(60, 110, 90) : QColor(120, 160, 140));
                        for (int f : {i < 6 ? 75 : 22, 75}) {
                            QImage b = fond.copy();
                            QPainter q(&b);
                            q.drawImage(0, 0, titres::apercu(tv, b.size(), 25, 150, f));
                            q.end();
                            b.copy(i < 6 ? QRect(560, 440, 800, 200) : QRect(60, 800, 800, 200))
                                .save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-ctr%1-%2.png").arg(i).arg(f)));
                        }
                    }
                    for (int genre = 0; genre < 4; ++genre) // lettres animées : titre simple (0, 1), modèle (2), bandeau (3)
                        for (const auto &a : genre == 1 ? titres::effetsTexte() : titres::arriveesTexte()) {
                            if (a.cle.isEmpty())
                                continue;
                            Titre tv = genre == 2 ? tm : titres::parDefaut(genre == 3 ? QStringLiteral("clip") : QStringLiteral("centre"));
                            if (genre < 2) {
                                tv.texte = QStringLiteral("Vacances d'été");
                                (genre ? tv.effetTexte : tv.entree) = a.cle;
                            } else
                                tv.arriveeTexte = a.cle;
                            if (genre == 3)
                                tv.texte = QStringLiteral("Belle soirée"), tv.sousTexte = QStringLiteral("Les Voisins"), tv.effetTexte = QStringLiteral("souligne");
                            for (int i = genre > 1 ? 14 : 3; i < 62; i += genre > 1 ? 6 : 4) {
                                QImage fond(1920, 1080, QImage::Format_RGBA8888);
                                fond.fill(QColor(0x50, 0x58, 0x66));
                                QPainter peintre(&fond);
                                peintre.drawImage(0, 0, titres::apercu(tv, fond.size(), 25, 150, i));
                                peintre.end();
                                fond.copy(genre < 2 ? QRect(560, 420, 800, 240) : QRect(60, 800, 800, 240)).save(QString(capture).replace(
                                    QStringLiteral(".png"), QStringLiteral("-txt%1-%2-%3.png").arg(genre).arg(a.cle).arg(i)));
                            }
                        }
                    for (int genre = 0; genre < 2; ++genre) // arrivées et effets du logo
                        for (const auto &a : genre ? titres::effetsLogo() : titres::arriveesLogo())
                            for (int i = 8; i < 50; i += 3) {
                                Titre tv = tm;
                                (genre ? tv.effetLogo : tv.arriveeLogo) = a.cle;
                                QImage fond(1920, 1080, QImage::Format_RGBA8888);
                                fond.fill(QColor(0x50, 0x58, 0x66));
                                QPainter peintre(&fond);
                                peintre.drawImage(0, 0, titres::apercu(tv, fond.size(), 25, 150, i));
                                peintre.end();
                                fond.copy(0, 700, 500, 380).save(QString(capture).replace(QStringLiteral(".png"),
                                    QStringLiteral("-%1-%2-%3.png").arg(genre ? "eff" : "arr", a.cle.isEmpty() ? "modele" : a.cle).arg(i)));
                            }
                    DialogueModeles dm(QString(), QSize(1920, 1080), 25);
                    dm.choisir(s[0]);
                    dm.show();
                    for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); ch.elapsed() < 7500;)
                        QApplication::processEvents(QEventLoop::AllEvents, 50);
                    dm.grab().save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-modeles.png")));
                    et.montrer(tm);
                    image(&et, 7);
                    const int n = titres::dureeConseillee(tm, QSize(1920, 1080), 25);
                    for (int i = 4; i < n; i = i == 52 ? n - 64 : i + 2) {
                        QImage fond(1920, 1080, QImage::Format_RGBA8888);
                        fond.fill(QColor(0x50, 0x58, 0x66));
                        QPainter peintre(&fond);
                        peintre.drawImage(0, 0, titres::apercu(tm, fond.size(), 25, n, i));
                        peintre.end();
                        fond.save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-modele-%1.png").arg(i)));
                    }
                }
                for (int s = 0; s < titres::stylesVisualiseur().size(); ++s) {
                    Titre tv = titres::parDefaut(QStringLiteral("visualiseur"));
                    tv.style = titres::stylesVisualiseur()[s].cle;
                    if (tv.style == QLatin1String("cercle")) {
                        tv.position = 4;
                        tv.hauteurZone = 70;
                    }
                    QImage fond(960, 540, QImage::Format_RGBA8888);
                    fond.fill(QColor(0x14, 0x16, 0x1c));
                    QPainter peintre(&fond);
                    peintre.drawImage(0, 0, titres::apercu(tv, fond.size(), 25, 100, 37));
                    peintre.end();
                    fond.save(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-visu-%1.png").arg(s)));
                }
                // et l'aperçu agrandi (F11), tel que réglé dans les Préférences : <fichier>-apercu.png
                for (QAction *a : f->findChildren<QAction *>())
                    if (a->shortcut() == QKeySequence(Qt::Key_F11)) {
                        a->trigger();
                        QApplication::processEvents();
                        for (QWidget *w : QApplication::topLevelWidgets())
                            if (w->inherits("PleinEcran") && w->isVisible()) {
                                w->grab().save(QString(capture).replace(QStringLiteral(".png"),
                                                                        QStringLiteral("-apercu.png")));
                                QFile g(QString(capture).replace(QStringLiteral(".png"), QStringLiteral("-apercu.txt")));
                                if (g.open(QIODevice::WriteOnly))
                                    g.write(QStringLiteral("%1 %2x%3 cadre=%4 plein=%5")
                                                .arg(w->windowTitle())
                                                .arg(w->width())
                                                .arg(w->height())
                                                .arg(!(w->windowFlags() & Qt::FramelessWindowHint))
                                                .arg(w->isFullScreen())
                                                .toUtf8());
                                w->close();
                            }
                    }
                QApplication::exit(0);
            });
        if (!fenetre->fermee())
            code = app.exec();
    } // la fenêtre (et la lecture) s'arrête avant MLT
    Moteur::arreter();
    aide::MisesAJour::installerSiPrete();
    jb::arreter();
    return code;
}
