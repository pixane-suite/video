#include "installation_polices.h"

#include "polices_chaud.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QRawFont>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <QtCore/private/qzipreader_p.h>

#include <windows.h>

namespace installpolices {
namespace {

constexpr qint64 MAXI = 60 << 20; // octets par police (les polices chinoises ou japonaises sont grosses)
constexpr int MAXI_LOT = 200;

QString tr(const char *t, int n = -1)
{
    return QCoreApplication::translate("installpolices", t, nullptr, n);
}

bool estPolice(const QByteArray &o)
{
    const QByteArray d = o.left(4);
    return o.size() > 100 && (d == QByteArray("\0\1\0\0", 4) || d == "OTTO" || d == "true" || d == "ttcf");
}

QString dossierWindows()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Microsoft/Windows/Fonts");
}

bool memeContenu(const QString &chemin, const QByteArray &octets)
{
    QFile f(chemin);
    return f.size() == octets.size() && f.open(QIODevice::ReadOnly) && f.readAll() == octets;
}

void installerUne(const QString &nom, const QByteArray &octets, const QString &essai, Bilan &b)
{
    if (octets.size() > MAXI || !estPolice(octets)) {
        ++b.refuses;
        return;
    }
    const int id = QFontDatabase::addApplicationFontFromData(octets); // Qt sait-il la lire ? et ses familles
    const QStringList familles = id >= 0 ? QFontDatabase::applicationFontFamilies(id) : QStringList();
    if (id >= 0)
        QFontDatabase::removeApplicationFont(id);
    if (familles.isEmpty()) {
        ++b.refuses;
        return;
    }
    static const QRegularExpression interdits(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    QString base = QFileInfo(nom).completeBaseName().replace(interdits, QStringLiteral(" ")).simplified().left(100);
    if (base.isEmpty())
        base = familles.first();
    const bool otf = octets.startsWith("OTTO");
    const QString fin = octets.startsWith("ttcf") ? QStringLiteral(".ttc") : otf ? QStringLiteral(".otf") : QStringLiteral(".ttf");
    const QDir d(essai.isEmpty() ? dossierWindows() : essai);
    d.mkpath(QStringLiteral("."));
    QString chemin;
    bool la = essai.isEmpty() && memeContenu(QDir(qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows"))).filePath("Fonts/" + base + fin), octets);
    for (int k = 1; !la; ++k) { // même nom pour une autre police : « nom (2) », sans toucher à celle qui est là
        chemin = d.filePath(base + (k > 1 ? QStringLiteral(" (%1)").arg(k) : QString()) + fin);
        if (!QFileInfo::exists(chemin))
            break;
        la = memeContenu(chemin, octets);
    }
    if (la) {
        ++b.deja;
        b.familles << familles;
        return;
    }
    QSaveFile f(chemin);
    if (!f.open(QIODevice::WriteOnly) || f.write(octets) != octets.size() || !f.commit()) {
        ++b.refuses;
        return;
    }
    if (essai.isEmpty()) {
        const QRawFont brut(octets, 16);
        QString titre = familles.join(QStringLiteral(" & "));
        if (familles.size() == 1 && brut.isValid() && !brut.styleName().isEmpty())
            titre += QLatin1Char(' ') + brut.styleName();
        const std::wstring valeur = QDir::toNativeSeparators(chemin).toStdWString();
        const std::wstring cle = (titre + (otf ? QStringLiteral(" (OpenType)") : QStringLiteral(" (TrueType)"))).toStdWString();
        RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", cle.c_str(), REG_SZ,
                        valeur.c_str(), DWORD((valeur.size() + 1) * sizeof(wchar_t)));
        AddFontResourceW(valeur.c_str());
    }
    ++b.nouvelles;
    b.familles << familles;
}

} // namespace

Bilan installer(const QStringList &fichiers, const QString &essai)
{
    Bilan b;
    for (const QString &chemin : fichiers) {
        QFile f(chemin);
        if (!f.open(QIODevice::ReadOnly)) {
            ++b.refuses;
            continue;
        }
        if (f.peek(2) != "PK") {
            installerUne(chemin, f.size() > MAXI ? QByteArray() : f.readAll(), essai, b);
            continue;
        }
        f.close();
        QZipReader zip(chemin);
        int n = 0;
        for (const QZipReader::FileInfo &i : zip.fileInfoList()) {
            const QFileInfo dedans(i.filePath);
            static const QStringList genres{"ttf", "otf", "ttc", "otc"};
            // « ._x.ttf » : fichiers cachés des archives faites sur Mac
            if (!i.isFile || dedans.fileName().startsWith(QLatin1Char('.')) || !genres.contains(dedans.suffix().toLower()) || n >= MAXI_LOT)
                continue;
            ++n;
            installerUne(dedans.fileName(), i.size > MAXI ? QByteArray() : zip.fileData(i.filePath), essai, b);
        }
        b.refuses += n == 0;
    }
    b.familles.removeDuplicates();
    b.familles.sort(Qt::CaseInsensitive);
    if (b.nouvelles && essai.isEmpty()) // les autres programmes ouverts voient les nouvelles polices
        SendNotifyMessageW(HWND_BROADCAST, WM_FONTCHANGE, 0, 0);
    return b;
}

QString demander(QWidget *parent, QStringList *familles)
{
    const QStringList l = QFileDialog::getOpenFileNames(parent, tr("Ajouter une police"),
                                                        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
                                                        tr("Polices (*.ttf *.otf *.ttc *.otc *.zip)"));
    if (l.isEmpty())
        return {};
    const Bilan b = installer(l);
    if (auto *s = SurveillancePolices::instance()) // dans les listes « Police » tout de suite
        s->verifier();
    if (familles)
        *familles = b.familles;
    QStringList t;
    if (!b.familles.isEmpty())
        t << tr("Polices prêtes : %1.").arg(b.familles.mid(0, 6).join(QStringLiteral(", ")) + (b.familles.size() > 6 ? QStringLiteral("…") : QString()));
    if (b.refuses)
        t << tr("Fichiers qui ne sont pas une police TrueType ou OpenType : %1.").arg(b.refuses);
    return t.join(QLatin1Char(' '));
}

} // namespace installpolices
