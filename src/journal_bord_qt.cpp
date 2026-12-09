#include "journal_bord_qt.h"

#include "journal_bord.h"

#include <QAction>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QTimer>
#include <QUrl>
#include <QWidget>

#include <windows.h>

#include <atomic>
#include <thread>

namespace jb {

namespace {

void surMessageQt(QtMsgType type, const QMessageLogContext &, const QString &texte)
{
    // Qt parle beaucoup : seulement ses avertissements et ses erreurs (détails avec PIXANE_JOURNAL_DETAIL=1)
    static const bool detail = qEnvironmentVariableIntValue("PIXANE_JOURNAL_DETAIL") > 0;
    Niveau n = Niveau::Detail;
    switch (type) {
    case QtDebugMsg:
    case QtInfoMsg:
        if (!detail)
            return;
        n = Niveau::Detail;
        break;
    case QtWarningMsg: n = Niveau::Attention; break;
    case QtCriticalMsg: n = Niveau::Erreur; break;
    case QtFatalMsg: n = Niveau::Plantage; break;
    }
    ecrire(n, "Qt : %s", texte.toUtf8().constData());
}

std::atomic<unsigned long long> g_battement{0};

} // namespace

void installerQt()
{
    qInstallMessageHandler(surMessageQt);
}

void chienDeGarde(int secondes)
{
    static bool lance = false;
    if (lance)
        return;
    lance = true;
    g_battement = GetTickCount64();
    auto *pouls = new QTimer(QCoreApplication::instance());
    QObject::connect(pouls, &QTimer::timeout, [] { g_battement = GetTickCount64(); });
    pouls->start(250);
    std::thread([secondes] {
        SetThreadDescription(GetCurrentThread(), L"chien de garde");
        bool fige = false;
        unsigned long long debutFige = 0, dernierTour = GetTickCount64();
        for (;;) {
            Sleep(1000);
            const unsigned long long maintenant = GetTickCount64();
            if (maintenant - dernierTour > 5000)     // le PC sortait de veille : rien à reprocher à la fenêtre
                g_battement = maintenant;
            dernierTour = maintenant;
            const unsigned long long ecart = maintenant - g_battement;
            if (!fige && ecart > unsigned(secondes) * 1000) {
                fige = true;
                debutFige = g_battement;
                ecrire(Niveau::Erreur, "la fenêtre ne répond plus depuis %llu s", ecart / 1000);
                ecrirePiles("fenêtre figée");
            } else if (fige && ecart < 2000) {
                fige = false;
                ecrire(Niveau::Attention, "la fenêtre répond de nouveau, après %.1f s sans réponse",
                       (g_battement - debutFige) / 1000.0);
            }
        }
    }).detach();
}

void suivreActions(QWidget *fenetre)
{
    for (QAction *a : fenetre->findChildren<QAction *>()) {
        if (a->property("jb_suivie").toBool() || a->isSeparator())
            continue;
        a->setProperty("jb_suivie", true);
        QObject::connect(a, &QAction::triggered, a, [a](bool coche) {
            QString t = a->text();
            t.remove(QLatin1Char('&'));
            if (t.isEmpty())
                t = a->objectName();
            if (a->isCheckable())
                t += coche ? QStringLiteral(" (oui)") : QStringLiteral(" (non)");
            ecrire(Niveau::Info, "action : %s", t.toUtf8().constData());
        });
    }
}

void ouvrirDossier()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdWString(dossier())));
}

} // namespace jb
