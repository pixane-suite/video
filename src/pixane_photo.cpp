#include "pixane_photo.h"

#include "journal_bord.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>

namespace pixane_photo {

namespace {
// identifiant de l'installateur de Pixane Photo (D:\retouche-ia\installateur\Pixane.iss, à ne jamais changer)
const char *CLE = "Microsoft/Windows/CurrentVersion/Uninstall/{89EBA9CC-CDC6-468F-A638-3F71B48EE9A3}_is1";

QString programme(const QString &d) { return QDir(d).filePath(QStringLiteral("python/Pixane.exe")); }
} // namespace

QString dossier()
{
    if (const QString essai = qEnvironmentVariable("PIXANE_PHOTO_DOSSIER"); !essai.isEmpty())
        return QFileInfo::exists(programme(essai)) ? essai : QString();
    for (const char *racine : {"HKEY_CURRENT_USER\\Software", "HKEY_LOCAL_MACHINE\\Software"}) {
        QSettings s(QString::fromLatin1(racine), QSettings::NativeFormat);
        const QString d = s.value(QString::fromLatin1(CLE) + QStringLiteral("/InstallLocation")).toString();
        if (!d.isEmpty() && QFileInfo::exists(programme(d)))
            return QDir::cleanPath(d);
    }
    return {};
}

bool imageOuvrable(const QString &fichier)
{
    static const QStringList ext{"png", "jpg", "jpeg", "webp", "bmp", "tif", "tiff", "gif", "psd", "svg", "heic", "avif", "jxl"};
    return ext.contains(QFileInfo(fichier).suffix().toLower());
}

bool ouvrir(const QString &fichier)
{
    const QString d = dossier();
    if (d.isEmpty())
        return false;
    const bool ok = QProcess::startDetached(programme(d), {QStringLiteral("-m"), QStringLiteral("pixane"),
                                                           QDir::toNativeSeparators(fichier)}, d);
    jb::ecrire(jb::Partie::Programme, jb::Niveau::Info, "ouvrir dans Pixane Photo : %s (%s)", qUtf8Printable(fichier), ok ? "lancé" : "échec");
    return ok;
}

QString pageTelechargement() { return QStringLiteral("https://github.com/pixane-suite/photo/releases"); }

} // namespace pixane_photo
