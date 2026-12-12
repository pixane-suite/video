#include "fenetres_travail.h"

#include "aide.h"
#include "ligne_temps.h"
#include "moniteur.h"

#include <QAction>
#include <QApplication>
#include <QColorDialog>
#include <QErrorMessage>
#include <QFileDialog>
#include <QFontDialog>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLayout>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QProgressDialog>
#include <QScreen>
#include <QScrollBar>
#include <QTimer>
#include <QWindow>

namespace {
template <class T>
T *parentDe(QWidget *w)
{
    for (; w; w = w->parentWidget())
        if (auto *t = qobject_cast<T *>(w))
            return t;
    return nullptr;
}

bool petite(const QDialog *d) // question, message, choix de fichier ou de couleur : laissée telle quelle
{
    return qobject_cast<const QMessageBox *>(d) || qobject_cast<const QProgressDialog *>(d) || qobject_cast<const QInputDialog *>(d)
           || qobject_cast<const QFileDialog *>(d) || qobject_cast<const QColorDialog *>(d) || qobject_cast<const QFontDialog *>(d)
           || qobject_cast<const QErrorMessage *>(d) || qobject_cast<const aide::APropos *>(d);
}
} // namespace

void FenetresTravail::installer()
{
    static FenetresTravail *f = nullptr;
    if (!f) {
        f = new FenetresTravail(qApp);
        qApp->installEventFilter(f);
    }
}

void FenetresTravail::preparer(QDialog *d)
{
    if (auto *a = qobject_cast<QProgressDialog *>(d)) {
        // par-dessus la fenêtre principale seulement (une attente lancée depuis une autre fenêtre bloque comme avant)
        auto *p = a->parentWidget() ? qobject_cast<QMainWindow *>(a->parentWidget()->window()) : nullptr;
        if (p && !m_attente && a->windowModality() == Qt::WindowModal && !QApplication::activeModalWidget()) {
            a->setWindowModality(Qt::NonModal);
            m_attente = a;
            m_principale = p;
        }
        return;
    }
    if (petite(d) || !d->isWindow() || (d->windowFlags() & Qt::FramelessWindowHint))
        return;
    // overrideWindowFlags : setWindowFlags recréerait une fenêtre en train de s'afficher
    Qt::WindowFlags f = d->windowFlags() | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowSystemMenuHint
                        | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint;
    const bool fixe = d->minimumSize() == d->maximumSize() || (d->layout() && d->layout()->sizeConstraint() == QLayout::SetFixedSize);
    if (!fixe)
        f |= Qt::WindowMaximizeButtonHint;
    d->overrideWindowFlags(f);
    if (d->windowHandle())
        d->windowHandle()->setFlags(f);
}

void FenetresTravail::placer() // en bas à droite de l'aperçu : elle le cache le moins possible
{
    if (!m_attente || !m_principale)
        return;
    auto *ecran = m_principale->findChild<EcranVideo *>();
    if (!ecran || !ecran->isVisible())
        return;
    const QPoint coin = ecran->mapToGlobal(QPoint(ecran->width(), ecran->height()));
    const QRect e = m_principale->screen()->availableGeometry(), c = m_attente->frameGeometry();
    m_attente->move(std::max(e.left(), std::min(coin.x(), e.right()) - c.width() - 16),
                    std::max(e.top(), std::min(coin.y(), e.bottom()) - c.height() - 16));
}

bool FenetresTravail::bloquer(QObject *o, QEvent *e)
{
    auto *w = qobject_cast<QWidget *>(o);
    if (!w)
        return false;
    if (e->type() == QEvent::Close && w == m_principale) { // comme avant : on arrête d'abord le calcul
        e->ignore();
        m_attente->raise();
        return true;
    }
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget() || qobject_cast<aide::FenetreGuide *>(w->window()))
        return false;                                      // un message par-dessus répond normalement
    const bool attente = w->window() == m_attente;
    switch (e->type()) {
    case QEvent::Wheel:
        return !attente && !parentDe<EcranVideo>(w) && !parentDe<LigneTemps>(w);
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseMove:
        return !attente && !qobject_cast<EcranVideo *>(w) && !(qobject_cast<QScrollBar *>(w) && parentDe<LigneTemps>(w));
    case QEvent::ShortcutOverride:                         // les raccourcis des menus ne partent pas
        if (attente)
            return false;
        e->accept();
        return true;
    case QEvent::KeyPress: {
        auto *k = static_cast<QKeyEvent *>(e);
        for (QAction *a : m_principale->findChildren<QAction *>())
            if (a->property(LIBRE).toBool() && a->shortcuts().contains(QKeySequence(k->keyCombination()))) {
                a->trigger();
                return true;
            }
        if (k->key() == Qt::Key_Escape && qobject_cast<PleinEcran *>(w))
            return false;
        return !attente;
    }
    case QEvent::Shortcut:
    case QEvent::KeyRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::ContextMenu:
    case QEvent::DragEnter:
    case QEvent::DragMove:
    case QEvent::Drop:
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
        return !attente;
    default:
        return false;
    }
}

bool FenetresTravail::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::Polish || e->type() == QEvent::Show || e->type() == QEvent::Hide || e->type() == QEvent::WindowStateChange) {
        if (e->type() == QEvent::Polish) {
            if (auto *d = qobject_cast<QDialog *>(o))
                preparer(d);
        } else if (e->type() == QEvent::Show && o == m_attente) {
            QTimer::singleShot(0, this, &FenetresTravail::placer);
        } else if (e->type() == QEvent::Hide && o == m_attente) {
            m_attente = nullptr;
        } else if (auto *d = e->type() == QEvent::WindowStateChange ? qobject_cast<QDialog *>(o) : nullptr;
                   d && d->isMinimized() && d->parentWidget()) {
            // réduire : tout Pixane Video part dans la barre des tâches. Seule, la fenêtre deviendrait un petit bout de
            // titre en bas de l'écran, avec Pixane Video bloqué derrière.
            QTimer::singleShot(0, d, [d] {
                QWidget *p = d->parentWidget()->window();
                while (p->parentWidget())
                    p = p->parentWidget()->window();
                d->setWindowState(d->windowState() & ~Qt::WindowMinimized);
                p->setWindowState(p->windowState() | Qt::WindowMinimized);
            });
        }
        return false;
    }
    return m_attente && m_attente->isVisible() && m_principale && bloquer(o, e);
}

// ---------------------------------------------------------------------------------------------------------------
// Essais (PIXANE_ESSAI_FENETRES=<rapport>)
#include "modeles_ia.h"
#include "preferences.h"
#include "puissance.h"

#include <QFile>
#include <QProcess>
#include <QThread>
#include <QWheelEvent>

#include <windows.h>

void FenetresTravail::essayer(QMainWindow *f, const QString &rapport)
{
    QByteArray texte;
    auto dire = [&](bool ok, const char *quoi) { texte += QByteArray(ok ? "ok  " : "ECHEC ") + quoi + '\n'; };
    auto *ecran = f->findChild<EcranVideo *>();
    auto *ligne = f->findChild<LigneTemps *>();
    QImage image(1280, 720, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    ecran->montrer(image, 16.0 / 9);
    auto roulette = [](QWidget *w) {
        const QPointF p(w->width() / 2.0, w->height() / 2.0);
        QWheelEvent e(p, w->mapToGlobal(p), {}, {0, 120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(w, &e);
    };
    auto souris = [](QWidget *w, QEvent::Type t, QPointF p) {
        const bool bouge = t == QEvent::MouseMove, fin = t == QEvent::MouseButtonRelease;
        QMouseEvent e(t, p, w->mapToGlobal(p), bouge ? Qt::NoButton : Qt::LeftButton, fin ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &e);
    };
    int declenchees = 0;
    QAction *plus = nullptr;
    for (QAction *a : f->findChildren<QAction *>())
        if (a->property(LIBRE).toBool() && !plus)
            plus = a;
    const auto c = connect(plus, &QAction::triggered, f, [&] { ++declenchees; });
    {
        QProgressDialog attente(QStringLiteral("Essai"), QStringLiteral("Annuler"), 0, 100, f);
        attente.setWindowModality(Qt::WindowModal);
        attente.setMinimumDuration(0);
        attente.setValue(10);
        attente.show();
        QApplication::processEvents();
        dire(attente.isVisible() && !attente.isModal(), "attente : ne bloque plus la fenetre");
        const double z = ecran->zoom();
        roulette(ecran);
        dire(ecran->zoom() > z, "roulette : zoom dans l'apercu");
        const QRectF avant = ecran->cadre();
        for (int i = 0; i < 4; ++i)
            roulette(ecran);
        const QRectF grand = ecran->cadre();
        const QPointF m(ecran->width() / 2.0, ecran->height() / 2.0);
        souris(ecran, QEvent::MouseButtonPress, m);
        souris(ecran, QEvent::MouseMove, m + QPointF(25, 12));
        souris(ecran, QEvent::MouseButtonRelease, m + QPointF(25, 12));
        dire(ecran->cadre().topLeft() != grand.topLeft() && avant.width() < grand.width(), "glisser : image deplacee");
        QKeyEvent k(QEvent::KeyPress, Qt::Key_Plus, Qt::ControlModifier);
        QApplication::sendEvent(&attente, &k);
        dire(declenchees == 1, "Ctrl++ : zoom de la ligne de temps");
        int clics = 0;
        QPushButton b(f);
        b.resize(60, 24);
        b.show();
        connect(&b, &QPushButton::clicked, f, [&] { ++clics; });
        souris(&b, QEvent::MouseButtonPress, {10, 10});
        souris(&b, QEvent::MouseButtonRelease, {10, 10});
        dire(clics == 0, "boutons de la fenetre : bloques");
        souris(ligne, QEvent::MouseButtonPress, {300, 10});
        souris(ligne, QEvent::MouseButtonRelease, {300, 10});
        f->close();
        dire(f->isVisible(), "Pixane Video ne se ferme pas pendant un calcul");
        for (QPushButton *a : attente.findChildren<QPushButton *>()) {
            souris(a, QEvent::MouseButtonPress, {10, 10});
            souris(a, QEvent::MouseButtonRelease, {10, 10});
        }
        dire(attente.wasCanceled(), "Annuler marche");
        attente.close();
        QApplication::processEvents();
        souris(&b, QEvent::MouseButtonPress, {10, 10});
        souris(&b, QEvent::MouseButtonRelease, {10, 10});
        dire(clics == 1, "fin : tout remarche");
        // une 2e attente dans la foulée, puis détruite sans être fermée
        auto *deux = new QProgressDialog(QStringLiteral("Essai"), QStringLiteral("Annuler"), 0, 100, f);
        deux->setWindowModality(Qt::WindowModal);
        deux->show();
        QApplication::processEvents();
        delete deux;
        souris(&b, QEvent::MouseButtonPress, {10, 10});
        souris(&b, QEvent::MouseButtonRelease, {10, 10});
        dire(clics == 2, "attente detruite : tout remarche");
    }
    disconnect(c);
    {
        DialoguePreferences d(f);
        d.open();
        QApplication::processEvents();
        texte += "    Preferences : " + QByteArray::number(d.width()) + " x " + QByteArray::number(d.height()) + '\n';
        dire(d.height() > 600 && d.frameGeometry().height() <= d.screen()->availableGeometry().height(), "Preferences : hauteur");
        const auto b = Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint;
        dire((d.windowFlags() & b) == b && d.windowHandle() && (d.windowHandle()->flags() & b) == b, "Preferences : reduire / agrandir / fermer");
        QProgressDialog attente(QStringLiteral("Essai"), QStringLiteral("Annuler"), 0, 100, &d);
        attente.setWindowModality(Qt::WindowModal);
        attente.show();
        QApplication::processEvents();
        dire(attente.isModal(), "attente depuis une autre fenetre : bloque comme avant");
        attente.close();
        d.showMaximized();
        QApplication::processEvents();
        dire(d.isVisible() && d.isMaximized(), "agrandir");
        d.grab().save(rapport + QStringLiteral(".png"));
    }
    // PIXANE_ESSAI_CALCUL=<vidéo> : pixane-ia sur le processeur, en maximum, minimum puis maximum (réglage d'essai)
    if (const QString v = qEnvironmentVariable("PIXANE_ESSAI_CALCUL"); !v.isEmpty() && !qEnvironmentVariableIsEmpty("PIXANE_ESSAI_PUISSANCE")) {
        puissance::regler(QStringLiteral("maximum"));
        QProcess p;
        p.start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
                {QStringLiteral("detourer"), v, modelesia::chemin(modelesia::modnet()), rapport + QStringLiteral(".masque"), QStringLiteral("processeur")});
        p.waitForStarted(10000);
        const HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(p.processId()));
        auto temps = [h] {
            FILETIME a, b, c, d;
            GetProcessTimes(h, &a, &b, &c, &d);
            return double(((quint64(c.dwHighDateTime) << 32) | c.dwLowDateTime) + ((quint64(d.dwHighDateTime) << 32) | d.dwLowDateTime)) / 1e7;
        };
        auto mesurer = [&](const char *niveau) {
            puissance::regler(QString::fromLatin1(niveau));
            Sleep(3000);
            const double a = temps();
            Sleep(3000);
            const double part = (temps() - a) / 3 / QThread::idealThreadCount() * 100;
            texte += QByteArray("    ") + niveau + " : " + QByteArray::number(part, 'f', 0) + " % du processeur, priorite "
                     + QByteArray::number(qulonglong(GetPriorityClass(h)), 16) + '\n';
            return part;
        };
        const double plein = mesurer("maximum");
        const bool haute = GetPriorityClass(h) == NORMAL_PRIORITY_CLASS;
        const double peu = mesurer("minimum");
        const bool basse = GetPriorityClass(h) == BELOW_NORMAL_PRIORITY_CLASS;
        const double retour = mesurer("maximum");
        dire(p.state() != QProcess::NotRunning || p.waitForFinished(0), "calcul en route");
        dire(haute && basse, "priorite selon le niveau");
        dire(peu < 0.7 * plein, "minimum : moins de processeur, en direct");
        dire(retour > 0.8 * plein, "retour en maximum");
        CloseHandle(h);
        p.kill();
        p.waitForFinished(3000);
    }
    QFile r(rapport);
    if (r.open(QIODevice::WriteOnly))
        r.write(texte + (texte.contains("ECHEC") ? "DES ECHECS\n" : "TOUT EST BON\n"));
    QApplication::exit(0);
}
