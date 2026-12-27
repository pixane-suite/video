// Crash test (jamais lancé sans sa variable) : un robot clique, tape, glisse, ouvre les menus et met des valeurs
// extrêmes au hasard ; la graine rejoue la même suite. Tout ce qui installe, télécharge, éteint, supprime hors du projet
// ou ouvre un autre programme est écarté. Le même fichier sert dans Pixane Motion et Pixane Video.
//   PIXANE_ESSAI_SINGE=<graine>|<secondes>|<dossier à lui>|<fichiers donnés aux fenêtres « Ouvrir », séparés par ;>
#pragma once

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressDialog>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTabBar>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QWheelEvent>

#include <windows.h>
#include <psapi.h>

#include <cfloat>
#include <cstdio>
#include <functional>

class Singe : public QObject
{
    Q_OBJECT
public:
    struct Prises {
        std::function<QByteArray()> etat;           // le projet entier, tel qu'il serait enregistré
        std::function<bool()> annuler, refaire;     // faux : plus rien à annuler / refaire
        std::function<QString()> controle;          // défaut trouvé dans le projet, sinon vide
        std::function<QString(const QByteArray &)> relire;   // enregistre, relit : vide si c'est pareil
        QWidget *vue = nullptr, *ligne = nullptr;   // visés plus souvent
    };

    static bool demande() { return !qEnvironmentVariableIsEmpty("PIXANE_ESSAI_SINGE"); }
    // avant QApplication / la fenêtre : rien du vrai logiciel n'est touché
    static void isoler()
    {
        if (!demande())
            return;
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeMenuBar);
    }

    Singe(QMainWindow *f, Prises p) : QObject(f), m_f(f), m_p(std::move(p))
    {
        const QStringList v = qEnvironmentVariable("PIXANE_ESSAI_SINGE").split(QLatin1Char('|'));
        m_graine = v.value(0).toUInt();
        m_secondes = v.value(1, "60").toInt();
        m_dossier = v.value(2);
        m_fichiers = v.value(3).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        m_h.seed(m_graine);
        for (const char *s : {"http", "https", "file", "mailto"})
            QDesktopServices::setUrlHandler(QLatin1String(s), this, "adresse");
        m_journal = _wfopen(QString(m_dossier + "/gestes.txt").toStdWString().c_str(), L"wb");
        m_f->installEventFilter(this);
        m_duree.start();
        QTimer::singleShot(1500, this, &Singe::pas);
    }

public slots:
    void adresse(const QUrl &u) { noter(QStringLiteral("(adresse ignorée : %1)").arg(u.scheme())); }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o == m_f && e->type() == QEvent::Close && !m_fin) {   // la fenêtre reste ouverte jusqu'au bout
            e->ignore();
            return true;
        }
        return QObject::eventFilter(o, e);
    }

private:
    static QString propre(QString t) { return t.remove(QLatin1Char('&')).simplified().left(70); }
    static bool interdit(const QString &t)
    {
        static const QRegularExpression r(QStringLiteral(
            "install|télécharg|mise à jour|mises à jour|github|signaler|rapport|claude|codex|gemini|lm studio|brancher|débrancher|éteindre|teindre|"
            "quitter|redémarr|relancer|wiki|site|page web de|licence|traduire|moteur ia|dossier des|ouvrir le dossier|montrer dans|"
            "explorateur|police|^vider|modules openfx|plugins|pixane photo|pixane motion|micro|voix off|enregistrer l'écran|capture|réinitialiser les réglages|"
            "taille de l'interface|langue|assistant|soutenir|journal de"),
            QRegularExpression::CaseInsensitiveOption);
        return r.match(t).hasMatch();
    }
    static bool interdit(const QWidget *w)
    {
        if (auto *b = qobject_cast<const QAbstractButton *>(w); b && (interdit(b->text()) || interdit(b->toolTip())))
            return true;
        for (const QWidget *x = w; x; x = x->parentWidget())
            if (x->inherits("QMenuBar") || interdit(x->windowTitle()) && x->isWindow() && !qobject_cast<const QMainWindow *>(x))
                return true;
        return false;
    }
    int n(int max) { return max <= 0 ? 0 : int(m_h.bounded(max)); }
    template<class T> T un(const QList<T> &l) { return l[n(int(l.size()))]; }
    void noter(const QString &t)
    {
        if (!m_journal)
            return;
        std::fprintf(m_journal, "%d %.1f %s\n", m_pas, m_duree.elapsed() / 1000.0, t.toUtf8().constData());
        std::fflush(m_journal);
    }
    void defaut(const QString &t)
    {
        if (m_vus.contains(t.left(24)) && ++m_defauts)   // le même, encore : une fois suffit
            return;
        m_vus << t.left(24);
        ++m_defauts;
        noter(QStringLiteral("DEFAUT ") + t);
        std::printf("DEFAUT (pas %d) %s\n", m_pas, t.toUtf8().constData());
        std::fflush(stdout);
    }
    QString texte()
    {
        static const QStringList l{QString(), QStringLiteral("a"), QStringLiteral("0"), QStringLiteral("-1"), QStringLiteral("1e308"), QStringLiteral("nan"),
                                   QStringLiteral("É€漢字👩‍👩‍👧‍👦🎬"), QStringLiteral("مرحبا بالعالم"), QStringLiteral("<b>&amp;\"'%1%n\\/:*?|"),
                                   QStringLiteral("ligne 1\nligne 2\n\n\tfin"), QString(3000, QLatin1Char('W')), QStringLiteral("time*100"),
                                   QStringLiteral("[1,2"), QStringLiteral("while(false){};value"), QStringLiteral("  ")};
        return un(l);
    }
    Qt::KeyboardModifiers touches()
    {
        Qt::KeyboardModifiers m;
        if (!n(5)) m |= Qt::ShiftModifier;
        if (!n(5)) m |= Qt::ControlModifier;
        if (!n(9)) m |= Qt::AltModifier;
        return m;
    }

    void respirer()
    {
        m_respire = true;
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        m_respire = false;
    }

    void pas()
    {
        if (m_fin)
            return;
        if (m_respire && !QApplication::activeModalWidget() && !QApplication::activePopupWidget()) {                             // pas de geste au milieu d'un autre
            QTimer::singleShot(5, this, &Singe::pas);
            return;
        }
        ++m_pas;
        PROCESS_MEMORY_COUNTERS_EX pm{};
        GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&pm), sizeof pm);
        const double mo = pm.PrivateUsage / 1048576.0;
        m_memoire = std::max(m_memoire, mo);
        if (mo > 9000) {
            defaut(QStringLiteral("mémoire : %1 Mo").arg(int(mo)));
            return terminer();
        }
        // le pas suivant est demandé d'abord : une fenêtre ouverte par celui-ci a sa propre boucle
        const bool fini = m_duree.elapsed() > qint64(m_secondes) * 1000;
        QWidget *popup = QApplication::activePopupWidget();
        QWidget *modale = QApplication::activeModalWidget();
        if (fini && !popup && !modale)
            return terminer();
        QTimer::singleShot(popup || modale ? 15 : 5, this, &Singe::pas);
        if (popup)
            return dansMenu(popup, fini);
        if (modale)
            return dansFenetre(modale, fini);
        m_pasFenetre = 0;
        switch (n(20)) {
        case 0: case 1: case 2: case 3: case 4: return menu();
        case 5: case 6: case 7: case 8: return souris(cible(m_f));
        case 9: case 10: return m_p.vue ? souris(n(2) || !m_p.ligne ? m_p.vue : m_p.ligne) : souris(cible(m_f));
        case 11: case 12: case 13: case 14: return reglage(m_f);
        case 15: return clavier();
        case 16: case 17: return historique();
        case 18: return deposer();
        default: return n(6) ? souris(m_p.ligne ? m_p.ligne : cible(m_f)) : autre();
        }
    }

    void autre()
    {
        if (n(3)) {
            const QSize s(500 + n(1800), 350 + n(1100));
            noter(QStringLiteral("taille %1x%2").arg(s.width()).arg(s.height()));
            m_f->resize(s);
        } else if (m_p.relire) {
            noter(QStringLiteral("enregistrer et relire"));
            if (const QString d = m_p.relire(m_p.etat()); !d.isEmpty())
                defaut(QStringLiteral("projet relu différent : ") + d);
        }
    }

    void historique()
    {
        if (!m_p.annuler)
            return;
        const int k = 1 + n(n(4) ? 4 : 60);
        noter(QStringLiteral("annuler puis refaire %1").arg(k));
        respirer(); // un fichier déposé ou un réglage retardé finit d'arriver
        const QByteArray avant = m_p.etat();
        int faits = 0;
        while (faits < k && m_p.annuler())
            ++faits;
        if (!n(3))
            return;                                 // parfois l'histoire continue d'ici
        respirer();
        for (int i = 0; i < faits; ++i)
            m_p.refaire();
        if (const QByteArray apres = m_p.etat(); apres != avant)
            defaut(QStringLiteral("annuler puis refaire %1 fois ne redonne pas le même projet : %2").arg(faits).arg(ecart(avant, apres)));
        controler();
    }
public:
    static QString ecart(const QByteArray &a, const QByteArray &b)
    {
        int i = 0;
        while (i < a.size() && i < b.size() && a[i] == b[i])
            ++i;
        return QStringLiteral("« %1 » / « %2 »").arg(QString::fromUtf8(a.mid(std::max(0, i - 60), 130)), QString::fromUtf8(b.mid(std::max(0, i - 60), 130))).simplified();
    }
private:
    void controler()
    {
        if (m_p.controle)
            if (const QString d = m_p.controle(); !d.isEmpty())
                defaut(d);
    }

    void menu()
    {
        QStringList chemin;
        QList<QAction *> l = m_f->menuBar()->actions();
        QAction *a = nullptr;
        while (!l.isEmpty()) {
            QList<QAction *> ok;
            for (QAction *x : std::as_const(l))
                if (x->isEnabled() && x->isVisible() && !x->isSeparator() && !interdit(propre(x->text())))
                    ok << x;
            if (ok.isEmpty())
                return;
            a = un(ok);
            chemin << propre(a->text());
            if (!a->menu())
                break;
            QPointer<QMenu> m = a->menu();
            emit m->aboutToShow();
            l = m ? m->actions() : QList<QAction *>();
        }
        if (!a || a->menu())
            return;
        noter(QStringLiteral("menu ") + chemin.join(QStringLiteral(" > ")));
        a->trigger();
        controler();
    }

    QWidget *cible(QWidget *racine)
    {
        QList<QWidget *> l;
        for (QWidget *w : racine->findChildren<QWidget *>())
            if (w->isVisible() && w->isEnabled() && w->width() > 3 && w->height() > 3 && !w->visibleRegion().isEmpty() && !interdit(w)
                && (w->window() == racine->window() || w->window()->parentWidget() == racine))
                l << w;
        return l.isEmpty() ? nullptr : un(l);
    }

    void evenementSouris(QPointer<QWidget> w, QEvent::Type t, QPointF p, Qt::MouseButton b, Qt::MouseButtons bs, Qt::KeyboardModifiers m)
    {
        if (!w)
            return;
        QMouseEvent e(t, p, w->mapToGlobal(p), b, bs, m);
        QApplication::sendEvent(w, &e);
    }

    void souris(QWidget *cible)
    {
        if (!cible)
            return;
        QPointer<QWidget> w = cible;
        const Qt::KeyboardModifiers m = touches();
        const QPointF a(n(w->width()), n(w->height()));
        const Qt::MouseButton b = n(6) ? Qt::LeftButton : n(3) ? Qt::RightButton : Qt::MiddleButton;
        const int quoi = n(10);
        noter(QStringLiteral("souris %1 %2 (%3,%4) bouton %5 touches %6 sorte %7").arg(w->metaObject()->className(), w->objectName())
                  .arg(a.x()).arg(a.y()).arg(int(b)).arg(int(m), 0, 16).arg(quoi));
        if (quoi == 0) {
            QWheelEvent e(a, w->mapToGlobal(a), {}, QPoint(0, (n(2) ? 1 : -1) * 120 * (1 + n(10))), Qt::NoButton, m, Qt::NoScrollPhase, false);
            QApplication::sendEvent(w, &e);
            return;
        }
        if (b == Qt::RightButton) {
            evenementSouris(w, QEvent::MouseButtonPress, a, b, b, m);
            evenementSouris(w, QEvent::MouseButtonRelease, a, b, Qt::NoButton, m);
            if (w) {
                QContextMenuEvent e(QContextMenuEvent::Mouse, a.toPoint(), w->mapToGlobal(a.toPoint()), m);
                QApplication::sendEvent(w, &e);
            }
            return;
        }
        evenementSouris(w, QEvent::MouseMove, a, Qt::NoButton, Qt::NoButton, m);
        evenementSouris(w, QEvent::MouseButtonPress, a, b, b, m);
        if (quoi >= 5) {                             // glisser, parfois très loin dehors, parfois avec une touche au milieu
            QPointF p = a;
            for (int i = 0, k = 1 + n(6); i < k && w; ++i) {
                p += QPointF(n(401) - 200, n(201) - 100) * (n(12) ? 1 : 30);
                evenementSouris(w, QEvent::MouseMove, p, Qt::NoButton, b, m);
                if (!n(25) && w) {
                    noter(QStringLiteral("  annuler pendant le geste"));
                    if (m_p.annuler && !QApplication::activeModalWidget())   // une fenêtre ouverte empêche Ctrl+Z
                        m_p.annuler();
                }
                if (!n(6))
                    respirer();
            }
            evenementSouris(w, QEvent::MouseButtonRelease, p, b, Qt::NoButton, m);
        } else {
            evenementSouris(w, QEvent::MouseButtonRelease, a, b, Qt::NoButton, m);
            if (quoi == 4) {
                evenementSouris(w, QEvent::MouseButtonDblClick, a, b, b, m);
                evenementSouris(w, QEvent::MouseButtonRelease, a, b, Qt::NoButton, m);
            }
        }
    }

    void clavier()
    {
        static const QList<int> t{Qt::Key_Space, Qt::Key_Delete, Qt::Key_Escape, Qt::Key_Return, Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down, Qt::Key_Home,
                                  Qt::Key_End, Qt::Key_PageUp, Qt::Key_PageDown, Qt::Key_Tab, Qt::Key_Backspace, Qt::Key_B, Qt::Key_N, Qt::Key_M, Qt::Key_U, Qt::Key_P,
                                  Qt::Key_S, Qt::Key_R, Qt::Key_T, Qt::Key_G, Qt::Key_V, Qt::Key_C, Qt::Key_J, Qt::Key_K, Qt::Key_L, Qt::Key_I, Qt::Key_O, Qt::Key_F9};
        QPointer<QWidget> w = QApplication::focusWidget() ? QApplication::focusWidget() : m_f;
        if (!n(3))
            w = m_p.ligne && n(2) ? m_p.ligne : m_f;
        const int k = un(t);
        const Qt::KeyboardModifiers m = touches();
        noter(QStringLiteral("touche %1 (%2) sur %3").arg(QKeySequence(k).toString()).arg(int(m), 0, 16).arg(w->metaObject()->className()));
        for (int i = 0, x = 1 + n(3); i < x && w; ++i) {
            QKeyEvent a(QEvent::KeyPress, k, m, k < 128 ? QString(QChar(k)).toLower() : QString());
            QApplication::sendEvent(w, &a);
            if (!w)
                break;
            QKeyEvent b(QEvent::KeyRelease, k, m);
            QApplication::sendEvent(w, &b);
        }
    }

    // un champ du panneau : sa valeur la plus petite, la plus grande, ou n'importe laquelle
    void reglage(QWidget *racine)
    {
        QList<QWidget *> l;
        for (QWidget *w : racine->findChildren<QWidget *>()) {
            if (!w->isEnabled() || !w->isVisibleTo(racine) || interdit(w))
                continue;
            if (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w) || qobject_cast<QAbstractButton *>(w) || qobject_cast<QTextEdit *>(w)
                || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QLineEdit *>(w) || (qobject_cast<QAbstractSlider *>(w) && !w->inherits("QScrollBar"))
                || (qobject_cast<QAbstractItemView *>(w) && !w->inherits("QHeaderView")))
                l << w;
        }
        if (l.isEmpty())
            return;
        QPointer<QWidget> w = un(l);
        const QString nom = QStringLiteral("%1 %2 [%3]").arg(w->metaObject()->className(), w->objectName(), propre(w->toolTip()).left(40));
        if (auto *d = qobject_cast<QDoubleSpinBox *>(w)) {
            const double v = !n(4) ? d->minimum() : !n(4) ? d->maximum() : n(3) ? d->value() * (n(400) / 100.0) + n(40) - 20 : d->minimum() + (d->maximum() - d->minimum()) * m_h.generateDouble();
            noter(QStringLiteral("valeur %1 = %2").arg(nom).arg(v));
            d->setValue(v);
        } else if (auto *s = qobject_cast<QSpinBox *>(w)) {
            const int v = !n(4) ? s->minimum() : !n(4) ? s->maximum() : s->value() + n(200) - 100;
            noter(QStringLiteral("valeur %1 = %2").arg(nom).arg(v));
            s->setValue(v);
        } else if (auto *c = qobject_cast<QComboBox *>(w)) {
            if (!c->count() || interdit(c->toolTip()))
                return;
            const int v = n(c->count());
            if (interdit(c->itemText(v)))
                return;
            noter(QStringLiteral("choix %1 = %2").arg(nom, propre(c->itemText(v))));
            c->setCurrentIndex(v);
            if (w)
                emit c->activated(v);
        } else if (auto *g = qobject_cast<QAbstractSlider *>(w)) {
            const int v = !n(4) ? g->minimum() : !n(4) ? g->maximum() : g->minimum() + int(m_h.generateDouble() * (double(g->maximum()) - g->minimum()));
            noter(QStringLiteral("curseur %1 = %2").arg(nom).arg(v));
            g->setValue(v);
        } else if (auto *e = qobject_cast<QLineEdit *>(w)) {
            if (qobject_cast<QAbstractSpinBox *>(w->parentWidget()))
                return;
            const QString t = texte();
            noter(QStringLiteral("texte %1 = %2").arg(nom, t.left(30).simplified()));
            e->setText(t);
            if (w) emit e->textEdited(t);
            if (w) emit e->returnPressed();
            if (w) emit e->editingFinished();
        } else if (auto *t1 = qobject_cast<QTextEdit *>(w)) {
            noter(QStringLiteral("texte %1").arg(nom));
            t1->setPlainText(texte());
        } else if (auto *t2 = qobject_cast<QPlainTextEdit *>(w)) {
            noter(QStringLiteral("texte %1").arg(nom));
            t2->setPlainText(texte());
        } else if (auto *v = qobject_cast<QAbstractItemView *>(w)) {
            const int k = v->model() ? v->model()->rowCount() : 0;
            if (!k)
                return;
            const QModelIndex i = v->model()->index(n(k), 0);
            if (interdit(i.data().toString()))
                return;
            noter(QStringLiteral("ligne %1 = %2").arg(nom, propre(i.data().toString())));
            v->setCurrentIndex(i);
            if (w && !n(3)) emit v->clicked(i);
            if (w && !n(4)) emit v->doubleClicked(i);
        } else if (auto *b = qobject_cast<QAbstractButton *>(w)) {
            noter(QStringLiteral("bouton %1 « %2 »").arg(nom, propre(b->text())));
            b->click();
        }
        controler();
    }

    void deposer()
    {
        if (m_fichiers.isEmpty())
            return;
        QPointer<QWidget> w = n(3) && m_p.ligne ? m_p.ligne : m_p.vue && n(2) ? m_p.vue : m_f;
        QMimeData d;
        QList<QUrl> u;
        QStringList noms;
        for (int i = 0, k = 1 + n(3); i < k; ++i) {
            const QString f = un(m_fichiers);
            u << QUrl::fromLocalFile(f);
            noms << QFileInfo(f).fileName();
        }
        d.setUrls(u);
        const QPointF p(n(w->width()), n(w->height()));
        noter(QStringLiteral("déposer %1 sur %2 (%3,%4)").arg(noms.join(QStringLiteral(", ")), w->metaObject()->className()).arg(p.x()).arg(p.y()));
        QDragEnterEvent a(p.toPoint(), Qt::CopyAction, &d, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &a);
        QDragMoveEvent b(p.toPoint(), Qt::CopyAction, &d, Qt::LeftButton, Qt::NoModifier);
        if (w) QApplication::sendEvent(w, &b);
        QDropEvent c(p, Qt::CopyAction, &d, Qt::LeftButton, Qt::NoModifier);
        if (w && a.isAccepted()) QApplication::sendEvent(w, &c);
        controler();
    }

    void dansMenu(QWidget *p, bool fini)
    {
        auto *m = qobject_cast<QMenu *>(p);
        if (!m || fini || !n(4) || ++m_pasMenu > 12) {
            m_pasMenu = 0;
            noter(QStringLiteral("menu fermé"));
            p->close();
            return;
        }
        QList<QAction *> ok;
        for (QAction *x : m->actions())
            if (x->isEnabled() && x->isVisible() && !x->isSeparator() && !interdit(propre(x->text())))
                ok << x;
        if (ok.isEmpty()) {
            p->close();
            return;
        }
        QAction *a = un(ok);
        noter(QStringLiteral("menu ouvert : ") + propre(a->text()));
        m->setActiveAction(a);
        if (a->menu())
            return;                                  // le sous-menu est le menu actif au pas suivant
        m_pasMenu = 0;
        QKeyEvent e(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(m, &e);
    }

    void dansFenetre(QWidget *w, bool fini)
    {
        if (w != m_derniere) {
            m_derniere = w;
            m_pasFenetre = 0;
            noter(QStringLiteral("fenêtre « %1 » %2 %3").arg(propre(w->windowTitle()), w->metaObject()->className(),
                                                            qobject_cast<QMessageBox *>(w) ? propre(qobject_cast<QMessageBox *>(w)->text()) : QString()));
        }
        ++m_pasFenetre;
        if (auto *f = qobject_cast<QFileDialog *>(w)) {
            const bool ouvrir = f->acceptMode() == QFileDialog::AcceptOpen;
            if (!n(5) || fini)
                return f->reject();
            QString c;
            if (f->fileMode() == QFileDialog::Directory)
                c = m_dossier + QStringLiteral("/sorties");
            else if (ouvrir)
                c = m_fichiers.isEmpty() ? QString() : un(m_fichiers);
            else {                                   // toujours dans son dossier
                const QString s = QFileInfo(f->selectedFiles().value(0)).suffix();
                c = m_dossier + QStringLiteral("/sorties/f%1.%2").arg(n(5)).arg(s.isEmpty() ? QStringLiteral("sortie") : s);
            }
            noter(QStringLiteral("fichier ") + QFileInfo(c).fileName());
            if (c.isEmpty())
                return f->reject();
            // « Ouvrir » avec un fichier d'une autre sorte que celle demandée : ce que ferait quelqu'un avec « Tous les fichiers »
            f->setNameFilter(QStringLiteral("* (*)"));
            f->setOption(QFileDialog::DontConfirmOverwrite);
            f->setDirectory(QFileInfo(c).absolutePath());
            f->selectFile(c);
            QMetaObject::invokeMethod(f, "accept");
            if (f && f->isVisible() && m_pasFenetre > 6)
                f->reject();
            return;
        }
        if (qobject_cast<QProgressDialog *>(w) && !fini && n(60))
            return;                                  // laisser calculer, parfois annuler
        if (fini || m_pasFenetre > 10 + n(30) || interdit(w->windowTitle())) {
            noter(QStringLiteral("fenêtre fermée"));
            if (auto *d = qobject_cast<QDialog *>(w)) {
                QPointer<QDialog> pd = d;
                d->reject();
                if (pd && pd->isVisible() && m_pasFenetre > 80) {
                    if (m_pasFenetre == 400)
                        defaut(QStringLiteral("la fenêtre « %1 » ne se ferme pas").arg(propre(w->windowTitle())));
                    if (auto *b = qobject_cast<QMessageBox *>(w); b && !b->buttons().isEmpty())
                        b->buttons().last()->click();
                }
            } else {
                w->close();
            }
            return;
        }
        if (auto *b = qobject_cast<QMessageBox *>(w)) {
            QList<QAbstractButton *> l;
            for (QAbstractButton *x : b->buttons())
                if (!interdit(x->text()))
                    l << x;
            if (l.isEmpty() || interdit(b->text()))
                return b->reject();
            QAbstractButton *x = un(l);
            noter(QStringLiteral("réponse « %1 »").arg(propre(x->text())));
            return x->click();
        }
        n(5) ? reglage(w) : souris(cible(w));
    }

    void terminer()
    {
        if (m_fin)
            return;
        controler();
        if (m_p.relire)
            if (const QString d = m_p.relire(m_p.etat()); !d.isEmpty())
                defaut(QStringLiteral("projet relu différent : ") + d);
        m_fin = true;
        noter(QStringLiteral("FIN"));
        std::printf("FIN graine %u : %d gestes en %.0f s, %d défaut(s), mémoire au plus %.0f Mo\n", m_graine, m_pas, m_duree.elapsed() / 1000.0, m_defauts, m_memoire);
        std::fflush(stdout);
        QCoreApplication::exit(m_defauts ? 3 : 0);
    }

    QMainWindow *m_f;
    Prises m_p;
    QRandomGenerator m_h;
    QElapsedTimer m_duree;
    QStringList m_fichiers, m_vus;
    QString m_dossier;
    FILE *m_journal = nullptr;
    QPointer<QWidget> m_derniere;
    quint32 m_graine = 0;
    int m_secondes = 60, m_pas = 0, m_defauts = 0, m_pasFenetre = 0, m_pasMenu = 0;
    double m_memoire = 0;
    bool m_fin = false, m_respire = false;
};
