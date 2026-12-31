// Panneaux de la fenêtre : dispositions enregistrées sous un nom, place retenue aussi pendant le travail (un arrêt brutal
// ne la fait pas perdre), panneau détaché ramené quand son écran n'est plus là. Même façon de faire que Pixane Motion.
#include "fenetre.h"

#include "carte_proprietes.h"
#include "ligne_temps.h"
#include "moteur.h"
#include "titre_panneau.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include <QMenuBar>
#include <QScreen>
#include <QSettings>
#include <QStatusBar>
#include <QThread>
#include <QTimer>

#include <cstdio>

#include <windows.h>

namespace {
const char *const PLIABLES[] = {"dock_medias", "dock_projet", "dock_transitions", "dock_effets"};
}

QStringList Fenetre::panneauxReplies() const
{
    QStringList l;
    for (const char *nom : PLIABLES)
        if (auto *t = titrePanneau(nom); t && t->replie())
            l << QLatin1String(nom);
    return l;
}

// place de la fenêtre et des panneaux, détachés compris : retrouvée au prochain lancement
void Fenetre::retenirInterface()
{
    QSettings r;
    r.setValue("fenetre/geometrie", saveGeometry());
    r.setValue("fenetre/etat", saveState());
    const QStringList replies = panneauxReplies();
    for (const char *nom : PLIABLES)
        r.setValue(QStringLiteral("fenetre/replie_") + QLatin1String(nom), replies.contains(QLatin1String(nom)));
}

// Panneau détaché dont le titre n'est plus sur aucun écran (deuxième écran débranché, éteint, changé de place) : ramené
// sur l'écran de la fenêtre, sinon il serait ouvert mais introuvable
void Fenetre::ramenerPanneaux()
{
    QTimer::singleShot(0, this, [this] {
        int n = 0;
        for (QDockWidget *d : findChildren<QDockWidget *>()) {
            if (!d->isFloating() || d->isHidden())
                continue;
            const QRect f = d->frameGeometry(), titre(f.x(), f.y(), f.width(), 40);
            bool visible = false;
            for (const QScreen *s : QGuiApplication::screens()) {
                const QRect v = s->availableGeometry() & titre;
                visible |= v.width() >= 80 && v.height() >= 15;
            }
            if (visible)
                continue;
            const QRect e = screen()->availableGeometry();
            d->resize(d->size().boundedTo(e.size() * 0.8));
            d->move(e.center() - QPoint(d->width() / 2, d->height() / 2) + QPoint(30, 30) * n++);
        }
        if (n)
            statusBar()->showMessage(tr("Un panneau détaché était sur un écran absent : il est revenu sur celui-ci."), 8000);
    });
}

void Fenetre::surveillerPanneaux()
{
    ramenerPanneaux();
    connect(qApp, &QGuiApplication::screenRemoved, this, [this] { QTimer::singleShot(800, this, &Fenetre::ramenerPanneaux); });
    auto *t = new QTimer(this);
    connect(t, &QTimer::timeout, this, [this, avant = QByteArray()]() mutable {
        if (isMinimized() || !isVisible() || m_fermee)
            return;
        const QByteArray e = saveState() + saveGeometry() + panneauxReplies().join(QLatin1Char(' ')).toUtf8();
        if (e != avant)
            retenirInterface();
        avant = e;
    });
    t->start(qEnvironmentVariableIsSet("PIXANE_ESSAI_PANNEAUX") ? 300 : 10000);
}

void Fenetre::poserDisposition(const QByteArray &etat, const QStringList &replies)
{
    // Déplier peut agrandir la fenêtre (hauteurs minimales) : sa taille est remise ensuite. La disposition est posée deux
    // fois : la première pour les places (un panneau en onglet ou détaché ne se replie pas), la seconde, une fois les
    // panneaux repliés, pour les hauteurs.
    // Un panneau détaché est d'abord remis : sinon Qt peut le laisser vide quand il revient en onglet.
    for (QDockWidget *d : findChildren<QDockWidget *>())
        if (d->isFloating())
            d->setFloating(false);
    const QSize taille = size();
    const bool libre = !isMaximized() && !isFullScreen();
    for (const char *nom : PLIABLES)
        if (auto *t = titrePanneau(nom); t && !replies.contains(QLatin1String(nom)))
            t->replier(false);
    restoreState(etat);
    for (const char *nom : PLIABLES)
        if (auto *t = titrePanneau(nom); t && replies.contains(QLatin1String(nom)))
            t->replier(true);
    if (libre)
        resize(taille);
    restoreState(etat);
    ramenerPanneaux();
}

void Fenetre::dispositionDeDepart()
{
    poserDisposition(m_dispositionDefaut, {"dock_projet", "dock_transitions", "dock_effets"});
    resizeDocks({findChild<QDockWidget *>("dock_medias"), findChild<QDockWidget *>("dock_proprietes")}, {360, 340},
                Qt::Horizontal);
    resizeDocks({findChild<QDockWidget *>("dock_ligne_temps")}, {240}, Qt::Vertical);
}

void Fenetre::enregistrerDisposition(QString nom)
{
    nom = nom.trimmed();
    nom.replace(QLatin1Char('/'), QLatin1Char('-')).replace(QLatin1Char('\\'), QLatin1Char('-'));
    if (nom.isEmpty())
        return;
    QSettings r;
    r.setValue("dispositions/" + nom + "/etat", saveState());
    r.setValue("dispositions/" + nom + "/replies", panneauxReplies());
    statusBar()->showMessage(tr("Disposition « %1 » enregistrée : Affichage > Dispositions des panneaux.").arg(nom), 6000);
}

void Fenetre::creerMenuDispositions(QMenu *affichage)
{
    m_dispositionDefaut = saveState();
    QMenu *m = affichage->addMenu(tr("Dispositions des panneaux"));
    m->setObjectName("menu_dispositions");
    const auto remplir = [this, m] {
        m->clear();
        m->addAction(tr("Disposition de départ"), this, &Fenetre::dispositionDeDepart);
        QSettings r;
        r.beginGroup("dispositions");
        const QStringList noms = r.childGroups();
        const auto affiche = [](QString n) { return n.replace(QLatin1Char('&'), QLatin1String("&&")); };
        for (const QString &n : noms)
            m->addAction(affiche(n), this, [this, n] {
                QSettings s;
                poserDisposition(s.value("dispositions/" + n + "/etat").toByteArray(),
                                 s.value("dispositions/" + n + "/replies").toStringList());
            });
        m->addSeparator();
        m->addAction(tr("Enregistrer la disposition…"), this, [this] {
            bool ok = false;
            const QString n = QInputDialog::getText(this, tr("Enregistrer la disposition"), tr("Nom :"), QLineEdit::Normal, {}, &ok);
            if (ok)
                enregistrerDisposition(n);
        });
        if (!noms.isEmpty()) {
            QMenu *s = m->addMenu(tr("Supprimer une disposition"));
            for (const QString &n : noms)
                s->addAction(affiche(n), this, [n] { QSettings().remove("dispositions/" + n); });
        }
    };
    connect(m, &QMenu::aboutToShow, this, remplir);
    remplir();
}

// Essais, avec des réglages à part : PIXANE_ESSAI_PANNEAUX=ranger (dispositions, puis arrêt brutal) ; =relire (au
// lancement suivant : tout est revenu).
int Fenetre::essaiPanneaux(const QString &etape)
{
    int erreurs = 0;
    auto verifier = [&](bool ok, const char *quoi) {
        std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", quoi);
        std::fflush(stdout);
        erreurs += !ok;
    };
    auto attendre = [](int ms) {
        for (int i = 0; i < ms; i += 10) {
            QApplication::processEvents();
            QThread::msleep(10);
        }
    };
    auto dock = [this](const char *nom) { return findChild<QDockWidget *>(QLatin1String(nom)); };
    // tout ce qui se voit : place, taille, détaché, caché, replié
    auto decrire = [this] {
        QStringList l;
        for (QDockWidget *d : findChildren<QDockWidget *>())
            l << QStringLiteral("%1 zone%2 det%3 cache%4 %5x%6 onglets%7").arg(d->objectName()).arg(int(dockWidgetArea(d)))
                     .arg(d->isFloating()).arg(d->isHidden())
                     .arg(d->visibleRegion().isEmpty() ? 0 : d->width()).arg(d->visibleRegion().isEmpty() ? 0 : d->height()).arg(tabifiedDockWidgets(d).size());
        l.sort();
        l << QStringLiteral("fenêtre %1x%2").arg(width()).arg(height());
        return l + panneauxReplies();
    };
    attendre(500);
    if (etape == QLatin1String("relire")) {
        verifier(dock("dock_proprietes")->isFloating(), "après l'arrêt brutal : PROPRIÉTÉS toujours détaché");
        verifier(dock("dock_transitions")->isHidden(), "après l'arrêt brutal : TRANSITIONS toujours fermé");
        verifier(!panneauxReplies().contains("dock_effets") && panneauxReplies().contains("dock_medias"), "après l'arrêt brutal : panneaux repliés et dépliés");
        return erreurs;
    }
    if (etape == QLatin1String("cartes")) { // titre ajouté : sa carte s'ouvre, même si une autre carte était retenue
        auto ouvertes = [this] {
            QStringList l;
            for (QWidget *w : findChildren<QWidget *>())
                if (auto *k = dynamic_cast<CarteProp *>(w); k && k->ouverte() && k->isVisible())
                    l << k->id;
            return l;
        };
        auto ouvrir = [&](const char *id) {
            for (QWidget *w : findChildren<QWidget *>())
                if (auto *k = dynamic_cast<CarteProp *>(w); k && k->id == QLatin1String(id) && k->isVisible() && !k->ouverte())
                    k->clic();
            attendre(200);
        };
        ajouterTitre(QStringLiteral("centre"));
        attendre(400);
        const int premier = m_ligneTemps->selection();
        verifier(ouvertes() == QStringList{"titre"}, "cartes : un titre ajouté ouvre « Titre »");
        ouvrir("fondus");
        verifier(ouvertes() == QStringList{"fondus"}, "cartes : « Fondus » ouverte à la main");
        ajouterTitre(QStringLiteral("bandeau"));
        attendre(400);
        verifier(ouvertes() == QStringList{"titre"}, "cartes : le titre suivant ouvre encore « Titre »");
        ouvrir("fondus");
        m_ligneTemps->choisir(premier);
        attendre(300);
        verifier(ouvertes() == QStringList{"fondus"}, "cartes : choisir un autre titre garde la carte ouverte");
        std::printf("%d erreur(s)\n", erreurs);
        std::fflush(stdout);
        TerminateProcess(GetCurrentProcess(), UINT(erreurs));
    }
    const QStringList depart = decrire();
    enregistrerDisposition(QStringLiteral("  Montage & son / 1 "));
    verifier(QSettings().contains("dispositions/Montage & son - 1/etat"), "disposition enregistrée sous son nom");
    dock("dock_proprietes")->setFloating(true);
    dock("dock_proprietes")->resize(420, 500);
    dock("dock_transitions")->close();
    tabifyDockWidget(dock("dock_medias"), dock("dock_projet"));
    addDockWidget(Qt::RightDockWidgetArea, dock("dock_exports"));
    attendre(300);
    const QStringList autre = decrire();
    verifier(autre != depart, "panneaux changés de place");
    enregistrerDisposition(QStringLiteral("Deuxième"));
    auto *m = menuBar()->findChild<QMenu *>("menu_dispositions");
    auto choisir = [&](const QString &texte) {
        emit m->aboutToShow();
        for (QAction *a : m->actions())
            if (a->text() == texte) {
                a->trigger();
                attendre(250);
                return true;
            }
        return false;
    };
    for (int i = 0; i < 6; ++i) {
        verifier(choisir("Montage && son - 1") && decrire() == depart, "première disposition retrouvée");
        if (decrire() != depart)
            std::printf("  attendu : %s\n  obtenu  : %s\n", qUtf8Printable(depart.join(" | ")), qUtf8Printable(decrire().join(" | ")));
        verifier(choisir(QStringLiteral("Deuxième")) && decrire() == autre, "deuxième disposition retrouvée");
        if (decrire() != autre)
            std::printf("  attendu : %s\n  obtenu  : %s\n", qUtf8Printable(autre.join(" | ")), qUtf8Printable(decrire().join(" | ")));
    }
    verifier(choisir(m->actions().first()->text()), "disposition de départ");
    verifier(!dock("dock_proprietes")->isFloating() && !dock("dock_transitions")->isHidden() && tabifiedDockWidgets(dock("dock_medias")).isEmpty() && panneauxReplies().size() == 3,
             "disposition de départ : tout est remis");
    for (QMenu *s : m->findChildren<QMenu *>())
        for (QAction *a : s->actions())
            if (a->text() == QStringLiteral("Deuxième"))
                a->trigger();
    verifier(!choisir(QStringLiteral("Deuxième")), "disposition supprimée");
    // panneau détaché hors de tout écran : ramené
    dock("dock_exports")->setFloating(true);
    dock("dock_exports")->move(-20000, -20000);
    attendre(100);
    ramenerPanneaux();
    attendre(200);
    verifier(dock("dock_exports")->x() > -10000, "panneau perdu hors des écrans : ramené");
    dock("dock_exports")->setFloating(false);
    dock("dock_proprietes")->setFloating(true);
    dock("dock_transitions")->close();
    titrePanneau("dock_effets")->replier(false);
    titrePanneau("dock_medias")->replier(true);
    attendre(1500);
    std::printf("%d erreur(s)\n", erreurs);
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), UINT(erreurs)); // coupé net, comme un plantage
    return erreurs;
}
