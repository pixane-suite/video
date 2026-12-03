#include "plugins_audio.h"

#include "dossiers.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

namespace pluginsaudio {

namespace {
QString fichierListe()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Pixane Video/");
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES"); // essais : jamais la liste du vrai logiciel
    return essai.isEmpty() ? base + QStringLiteral("plugins-audio.json")
                           : base + QStringLiteral("plugins-audio-essais-") + QString(essai).replace(QLatin1Char(' '), QLatin1Char('_'))
                                 + QStringLiteral(".json");
}
} // namespace

QStringList dossiers()
{
    QStringList l;
    if (qEnvironmentVariableIsSet("PIXANE_PLUGINS_AUDIO_SEUL")) // essais : seulement les plugins d'essai
        return qEnvironmentVariable("PIXANE_PLUGINS_AUDIO").split(QLatin1Char(';'), Qt::SkipEmptyParts);
    const QString communs = qEnvironmentVariable("CommonProgramFiles", QStringLiteral("C:/Program Files/Common Files"));
    const QString local = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation); // %LOCALAPPDATA%
    for (const QString &format : {QStringLiteral("VST3"), QStringLiteral("CLAP")}) {
        l << QDir(communs).filePath(format);
        l << QDir(local).filePath(QStringLiteral("Programs/Common/") + format);
    }
    l << dossiers::dossier(dossiers::Genre::PluginsAudio);
    for (const QString &v : {QStringLiteral("CLAP_PATH"), QStringLiteral("PIXANE_PLUGINS_AUDIO")})
        for (const QString &d : qEnvironmentVariable(v.toUtf8().constData()).split(QLatin1Char(';'), Qt::SkipEmptyParts))
            l << d;
    QStringList sans;
    for (const QString &d : l)
        if (!sans.contains(QDir::cleanPath(d), Qt::CaseInsensitive))
            sans << QDir::cleanPath(d);
    return sans;
}

QStringList fichiers()
{
    QStringList l;
    for (const QString &d : dossiers()) {
        QDirIterator it(d, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString f = it.next();
            const QString bas = f.toLower();
            if (bas.contains(QLatin1String(".vst3/"))) // dans un paquet .vst3 : déjà pris
                continue;
            if (bas.endsWith(QLatin1String(".vst3")) || (bas.endsWith(QLatin1String(".clap")) && QFileInfo(f).isFile()))
                if (!l.contains(f, Qt::CaseInsensitive))
                    l << f;
        }
    }
    return l;
}

QString programme()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-plugins.exe");
}

QVector<Plugin> connus()
{
    QVector<Plugin> l;
    QFile f(fichierListe());
    if (!f.open(QIODevice::ReadOnly))
        return l;
    for (const QJsonValue &v : QJsonDocument::fromJson(f.readAll()).array()) {
        const QJsonObject o = v.toObject();
        l << Plugin{o.value("genre").toString(), o.value("chemin").toString(), o.value("id").toString(),
                    o.value("nom").toString(), o.value("editeur").toString(), o.value("categorie").toString()};
    }
    return l;
}

bool chercheUneFois()
{
    return QFile::exists(fichierListe());
}

QVector<Plugin> chercher(const std::function<bool(int, int, const QString &)> &avancement)
{
    QVector<Plugin> l;
    const QStringList f = fichiers();
    for (int i = 0; i < f.size(); ++i) {
        if (avancement && !avancement(i, int(f.size()), f[i]))
            return connus();
        QProcess p;
        p.start(programme(), {QStringLiteral("decrire"), QDir::toNativeSeparators(f[i])});
        if (!p.waitForFinished(30000)) { // plugin bloqué : laissé de côté
            p.kill();
            p.waitForFinished(2000);
            continue;
        }
        for (const QByteArray &ligne : p.readAllStandardOutput().split('\n')) {
            const QList<QByteArray> c = ligne.trimmed().split('\t');
            if (c.size() >= 7 && c[0] == "plugin")
                l << Plugin{QString::fromUtf8(c[1]), QDir::fromNativeSeparators(f[i]), QString::fromUtf8(c[3]),
                            QString::fromUtf8(c[4]), QString::fromUtf8(c[5]), QString::fromUtf8(c[6])};
        }
    }
    if (avancement)
        avancement(int(f.size()), int(f.size()), QString());
    std::sort(l.begin(), l.end(), [](const Plugin &a, const Plugin &b) { return a.nom.localeAwareCompare(b.nom) < 0; });
    QJsonArray a;
    for (const Plugin &p : l)
        a.append(QJsonObject{{"genre", p.genre}, {"chemin", p.chemin}, {"id", p.id}, {"nom", p.nom},
                             {"editeur", p.editeur}, {"categorie", p.categorie}});
    QDir().mkpath(QFileInfo(fichierListe()).absolutePath());
    QSaveFile s(fichierListe());
    if (s.open(QIODevice::WriteOnly)) {
        s.write(QJsonDocument(a).toJson());
        s.commit();
    }
    return l;
}

} // namespace pluginsaudio
