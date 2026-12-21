#include "menage.h"
#include "dossiers.h"
#include "journal_bord.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QSettings>
#include <QThreadPool>

#include <algorithm>

namespace menage {

static const QStringList SOUS = {QStringLiteral("apercu"), QStringLiteral("proxys"), QStringLiteral("ondes"),
                                 QStringLiteral("vignettes"), QStringLiteral("spectres")};

bool actif() { return QSettings().value(QStringLiteral("travail/menage"), true).toBool(); }
int jours() { return std::clamp(QSettings().value(QStringLiteral("travail/menage_jours"), 30).toInt(), 1, 365); }
bool limiteActive() { return QSettings().value(QStringLiteral("travail/apercu_limite"), false).toBool(); }
int limiteGo() { return std::clamp(QSettings().value(QStringLiteral("travail/apercu_go"), 20).toInt(), 1, 2000); }

void regler(bool oui, int j, bool limite, int go)
{
    QSettings r;
    r.setValue(QStringLiteral("travail/menage"), oui);
    r.setValue(QStringLiteral("travail/menage_jours"), std::clamp(j, 1, 365));
    r.setValue(QStringLiteral("travail/apercu_limite"), limite);
    r.setValue(QStringLiteral("travail/apercu_go"), std::clamp(go, 1, 2000));
}

static bool garde(const QString &nom, const QStringList &gardes)
{
    for (const QString &g : gardes)
        if (!g.isEmpty() && nom.startsWith(g))
            return true;
    return false;
}

// dernière fois que le fichier a servi : écrit ou lu (Windows ne note pas toujours la lecture, d'où toucher())
static QDateTime servi(const QFileInfo &i)
{
    const QDateTime e = i.lastModified(), l = i.lastRead();
    return l.isValid() && l > e ? l : e;
}

static void marquer(const QString &chemin)
{
    QFile f(chemin);
    if (f.open(QIODevice::ReadWrite)) // en lecture par la lecture du montage : partagé, sinon tant pis
        f.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
}

static void toucherDans(const QString &travail, const QStringList &gardes)
{
    for (const QString &s : SOUS)
        for (QDirIterator it(travail + QLatin1Char('/') + s, QDir::Files); it.hasNext();) {
            it.next();
            if (garde(it.fileName(), gardes) && it.fileInfo().lastModified().daysTo(QDateTime::currentDateTime()) >= 1)
                marquer(it.filePath());
        }
}

int faire(const QString &travail, const QStringList &gardes, int jours, qint64 limiteApercu)
{
    const QDateTime avant = QDateTime::currentDateTime().addDays(-jours);
    int n = 0;
    qint64 place = 0;
    struct Morceau { QString chemin; QDateTime date; qint64 taille; };
    QVector<Morceau> apercu;
    for (const QString &s : SOUS)
        for (QDirIterator it(travail + QLatin1Char('/') + s, QDir::Files); it.hasNext();) {
            it.next();
            const QFileInfo i = it.fileInfo();
            if (garde(i.fileName(), gardes)) {
                if (i.lastModified().daysTo(QDateTime::currentDateTime()) >= 1)
                    marquer(i.filePath());
                continue;
            }
            const QDateTime d = servi(i);
            if (jours > 0 && d < avant) {
                const qint64 t = i.size();
                if (QFile::remove(i.filePath())) { // ouvert ailleurs (autre Pixane Video) : refusé par Windows, gardé
                    ++n;
                    place += t;
                }
                continue;
            }
            if (s == QLatin1String("apercu") && i.suffix() == QLatin1String("mkv"))
                apercu.push_back({i.filePath(), d, i.size()});
        }
    if (limiteApercu > 0) {
        qint64 total = 0;
        for (const Morceau &m : std::as_const(apercu))
            total += m.taille;
        std::sort(apercu.begin(), apercu.end(), [](const Morceau &a, const Morceau &b) { return a.date < b.date; });
        for (const Morceau &m : std::as_const(apercu)) {
            if (total <= limiteApercu)
                break;
            if (QFile::remove(m.chemin)) {
                total -= m.taille;
                place += m.taille;
                ++n;
            }
        }
    }
    if (n > 0)
        jb::ecrire(jb::Partie::Programme, jb::Niveau::Info, "ménage du dossier de travail : %d fichier(s), %.1f Mo", n,
                   place / 1048576.0);
    return n;
}

static QMutex verrou; // ménage et marquage l'un après l'autre

void lancer(const QStringList &gardes)
{
    if (!actif() && !limiteActive())
        return;
    const QString travail = dossiers::travail();
    const int j = actif() ? jours() : 0;
    const qint64 limite = limiteActive() ? qint64(limiteGo()) * 1024 * 1024 * 1024 : 0;
    QThreadPool::globalInstance()->start([=] {
        QMutexLocker l(&verrou);
        faire(travail, gardes, j, limite);
    });
}

void toucher(const QStringList &gardes)
{
    if (!actif() && !limiteActive())
        return;
    const QString travail = dossiers::travail();
    QThreadPool::globalInstance()->start([=] {
        QMutexLocker l(&verrou);
        toucherDans(travail, gardes);
    });
}

} // namespace menage
