#include "dossiers.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QSettings>
#include <QStandardPaths>

namespace dossiers {

namespace {

QString cle(Genre g)
{
    switch (g) {
    case Genre::Projets:
        return QStringLiteral("dossiers/projets");
    case Genre::Travail:
        return QStringLiteral("dossiers/travail");
    case Genre::Exportations:
        return QStringLiteral("dossiers/exportations");
    case Genre::Sauvegardes:
        return QStringLiteral("dossiers/sauvegardes");
    case Genre::PluginsOfx:
        return QStringLiteral("dossiers/plugins_ofx");
    case Genre::PluginsAudio:
        return QStringLiteral("dossiers/plugins_audio");
    }
    return {};
}

QString donneesPixane()
{
    // %LOCALAPPDATA%\Pixane\Pixane Video (dossier commun de la Suite Pixane)
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Pixane Video");
}

} // namespace

QString defaut(Genre g)
{
    switch (g) {
    case Genre::Projets:
        return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/Pixane Video");
    case Genre::Travail:
        return donneesPixane() + QStringLiteral("/travail");
    case Genre::Exportations:
        return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    case Genre::Sauvegardes:
        // essais : jamais la sauvegarde automatique du vrai logiciel
        if (const QString essai = qEnvironmentVariable("PIXANE_REGLAGES"); !essai.isEmpty())
            return donneesPixane() + QStringLiteral("/sauvegardes-essais/") + essai;
        return donneesPixane() + QStringLiteral("/sauvegardes");
    case Genre::PluginsOfx: // dossier commun de la Suite
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Plugins OpenFX");
    case Genre::PluginsAudio: // dossier commun de la Suite
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Plugins audio");
    }
    return {};
}

QString dossier(Genre g)
{
    QSettings r;
    QString d = r.value(cle(g)).toString();
    if (d.isEmpty() && g == Genre::Exportations)
        d = r.value("export/dossier").toString(); // réglage des versions 0.3 à 0.7
    return QDir::fromNativeSeparators(d.isEmpty() ? defaut(g) : d);
}

void regler(Genre g, const QString &chemin)
{
    QSettings r;
    const QString propre = QDir::fromNativeSeparators(QDir::cleanPath(chemin.trimmed()));
    if (propre.isEmpty() || propre == QDir::cleanPath(defaut(g)))
        r.remove(cle(g));
    else
        r.setValue(cle(g), propre);
    if (g == Genre::Exportations)
        r.remove("export/dossier");
}

void reglerPluginsOfx()
{
    // valeur de départ (donnée par Windows ou l'utilisateur) gardée la première fois
    static const QString origine = qEnvironmentVariable("OFX_PLUGIN_PATH");
    QString v = QDir::toNativeSeparators(dossier(Genre::PluginsOfx));
    if (!origine.isEmpty())
        v += QLatin1Char(';') + origine;
    qputenv("OFX_PLUGIN_PATH", v.toLocal8Bit());
}

QString projets()
{
    return dossier(Genre::Projets);
}

QString exportations()
{
    return dossier(Genre::Exportations);
}

QString sauvegardes()
{
    return dossier(Genre::Sauvegardes);
}

QString travail(const QString &sous)
{
    const QString d = sous.isEmpty() ? dossier(Genre::Travail) : dossier(Genre::Travail) + QLatin1Char('/') + sous;
    QDir().mkpath(d);
    return d;
}

QString empreinte(const QString &fichier)
{
    const QFileInfo f(fichier);
    const QByteArray cle = (f.absoluteFilePath().toLower() + QLatin1Char('|') + QString::number(f.size())
                            + QLatin1Char('|') + QString::number(f.lastModified().toMSecsSinceEpoch()))
                               .toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(cle, QCryptographicHash::Sha1).toHex().left(20));
}

qint64 taille(const QString &chemin)
{
    qint64 total = 0;
    QDirIterator it(chemin, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

bool vider(const QString &chemin, const QSet<QString> &garder)
{
    QDir d(chemin);
    if (!d.exists())
        return true;
    bool ok = true;
    for (const QFileInfo &f : d.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
        if (!f.isDir()) {
            if (!garder.contains(QDir::cleanPath(f.absoluteFilePath()).toLower()))
                ok &= QFile::remove(f.absoluteFilePath());
        } else if (garder.isEmpty()) {
            ok &= QDir(f.absoluteFilePath()).removeRecursively();
        } else {
            ok &= vider(f.absoluteFilePath(), garder);
            QDir().rmdir(f.absoluteFilePath()); // seulement s'il est vide
        }
    return ok;
}

} // namespace dossiers
