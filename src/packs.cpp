#include "packs.h"

#include "dossiers.h"
#include "modeles_titres.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <QUuid>

namespace {
QString tr(const char *t)
{
    return QCoreApplication::translate("packs", t);
}

const QStringList VIDEOS{"mp4", "mov", "webm", "mkv", "avi", "m4v", "gif", "png", "jpg", "jpeg", "webp", "tif", "tiff"};
const QString FICHE = QStringLiteral("pack.json");

// nom de dossier sûr (pas de \ / : * ? " < > |, pas de point au bout)
QString nomSur(QString n)
{
    static const QString interdits = QStringLiteral("\\/:*?\"<>|");
    for (QChar &c : n)
        if (interdits.contains(c) || c.unicode() < 32)
            c = QLatin1Char('_');
    n = n.trimmed();
    while (n.endsWith(QLatin1Char('.')))
        n.chop(1);
    return n.left(80).isEmpty() ? QStringLiteral("Pack") : n.left(80);
}

// tar.exe de Windows (bsdtar : lit et écrit les zip, refuse les chemins qui sortent du dossier)
QString tar()
{
    const QString s = QDir(qEnvironmentVariable("SystemRoot", "C:/Windows")).filePath(QStringLiteral("System32/tar.exe"));
    return QFile::exists(s) ? s : QStringLiteral("tar");
}

bool copierDossier(const QString &de, const QString &vers, bool reconnusSeulement)
{
    const QDir source(de);
    QDirIterator it(de, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString f = it.next();
        const QString rel = source.relativeFilePath(f);
        if (reconnusSeulement && packs::genre(f) == packs::Genre::Aucun && rel != FICHE)
            continue;
        const QString cible = QDir(vers).filePath(rel);
        QDir().mkpath(QFileInfo(cible).absolutePath());
        QFile::remove(cible);
        if (!QFile::copy(f, cible))
            return false;
    }
    return true;
}
} // namespace

namespace packs {

QString racine()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Pixane Video/");
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES"); // essais : jamais les packs du vrai logiciel
    return essai.isEmpty() ? base + QStringLiteral("packs") : base + QStringLiteral("packs-essais/") + nomSur(essai);
}

QJsonObject lireJson(const QString &fichier)
{
    QFile f(fichier);
    if (f.size() > 64 * 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

Genre genre(const QString &fichier)
{
    const QString ext = QFileInfo(fichier).suffix().toLower();
    if (ext == QLatin1String("cube"))
        return Genre::Lut;
    if (VIDEOS.contains(ext))
        return Genre::Video;
    if (ext != QLatin1String("json") || QFileInfo(fichier).fileName() == FICHE)
        return Genre::Aucun;
    const QJsonObject o = lireJson(fichier);
    if (o.contains("layers") && (o.contains("fr") || o.contains("ip") || o.contains("op")))
        return Genre::Lottie;
    if (modeles::valide(o) || o.value("titre").isObject())
        return Genre::Titre;
    return Genre::Aucun;
}

Pack lire(const QString &dossier)
{
    Pack p;
    p.dossier = QDir(dossier).absolutePath();
    const QJsonObject fiche = lireJson(QDir(dossier).filePath(FICHE));
    p.nom = fiche.value("nom").toString().trimmed();
    if (p.nom.isEmpty())
        p.nom = QFileInfo(p.dossier).fileName();
    p.auteur = fiche.value("auteur").toString();
    p.licence = fiche.value("licence").toString();
    p.description = fiche.value("description").toString();
    p.version = fiche.value("version").toString();
    QDirIterator it(dossier, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString f = it.next();
        switch (genre(f)) {
        case Genre::Lut: p.luts << f; break;
        case Genre::Lottie: p.lotties << f; break;
        case Genre::Video: p.videos << f; break;
        case Genre::Titre: p.titres << f; break;
        case Genre::Aucun: break;
        }
    }
    for (QStringList *l : {&p.luts, &p.lotties, &p.videos, &p.titres})
        l->sort(Qt::CaseInsensitive);
    return p;
}

QVector<Pack> installes()
{
    QVector<Pack> l;
    const QDir d(racine());
    for (const QString &n : d.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        l << lire(d.filePath(n));
    std::sort(l.begin(), l.end(), [](const Pack &a, const Pack &b) { return a.nom.localeAwareCompare(b.nom) < 0; });
    return l;
}

QString installer(const QString &chemin, QString *nomInstalle)
{
    const QFileInfo fi(chemin);
    if (!fi.exists())
        return tr("Fichier introuvable.");
    QString source = fi.absoluteFilePath();
    QString temporaire;
    if (fi.isFile()) { // zip : décompressé à part, puis vérifié
        temporaire = dossiers::travail(QStringLiteral("packs/") + QUuid::createUuid().toString(QUuid::Id128));
        QProcess p;
        p.start(tar(), {QStringLiteral("-xf"), QDir::toNativeSeparators(source), QStringLiteral("-C"),
                        QDir::toNativeSeparators(temporaire)});
        if (!p.waitForFinished(300000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
            QDir(temporaire).removeRecursively();
            return tr("Ce fichier n'est pas un pack lisible (zip).");
        }
        source = temporaire;
        // zip fait d'un seul dossier : son contenu
        const QStringList dedans = QDir(source).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
        if (dedans.size() == 1 && QFileInfo(QDir(source).filePath(dedans[0])).isDir())
            source = QDir(source).filePath(dedans[0]);
    }
    const Pack p = lire(source);
    QString erreur;
    if (p.vide()) {
        erreur = tr("Ce pack ne contient ni LUT (.cube), ni animation Lottie, ni vidéo, ni modèle de titre.");
    } else {
        QString nom = p.nom;
        if (fi.isFile() && !QFile::exists(QDir(source).filePath(FICHE)))
            nom = fi.completeBaseName();
        const QString cible = QDir(racine()).filePath(nomSur(nom));
        if (QDir(cible).absolutePath() == QDir(source).absolutePath()) {
            erreur = tr("Ce pack est déjà installé.");
        } else {
            QDir(cible).removeRecursively();
            if (!QDir().mkpath(cible) || !copierDossier(source, cible, true)) {
                QDir(cible).removeRecursively();
                erreur = tr("Le pack n'a pas pu être copié dans %1.").arg(QDir::toNativeSeparators(racine()));
            } else if (nomInstalle) {
                *nomInstalle = lire(cible).nom;
            }
        }
    }
    if (!temporaire.isEmpty())
        QDir(temporaire).removeRecursively();
    return erreur;
}

bool retirer(const QString &dossier)
{
    const QString d = QDir(dossier).absolutePath();
    if (!d.startsWith(QDir(racine()).absolutePath() + QLatin1Char('/')))
        return false;
    return QDir(d).removeRecursively();
}

QString creer(const QString &dossierSource, const QJsonObject &fiche, const QString &fichierPack)
{
    const Pack p = lire(dossierSource);
    if (p.vide())
        return tr("Ce dossier ne contient ni LUT (.cube), ni animation Lottie, ni vidéo, ni modèle de titre.");
    const QString temporaire = dossiers::travail(QStringLiteral("packs/") + QUuid::createUuid().toString(QUuid::Id128));
    const QString dedans = QDir(temporaire).filePath(nomSur(fiche.value("nom").toString()));
    QString erreur;
    QDir().mkpath(dedans);
    if (!copierDossier(dossierSource, dedans, true)) {
        erreur = tr("Les fichiers n'ont pas pu être copiés.");
    } else {
        QFile f(QDir(dedans).filePath(FICHE));
        if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(fiche).toJson()) < 0) {
            erreur = tr("La fiche du pack n'a pas pu être écrite.");
        } else {
            f.close();
            QFile::remove(fichierPack);
            QProcess t;
            t.setWorkingDirectory(temporaire);
            t.start(tar(), {QStringLiteral("-a"), QStringLiteral("--format=zip"), QStringLiteral("-cf"),
                            QDir::toNativeSeparators(fichierPack), QFileInfo(dedans).fileName()});
            if (!t.waitForFinished(600000) || t.exitCode() != 0 || !QFile::exists(fichierPack))
                erreur = tr("Le pack n'a pas pu être écrit.");
        }
    }
    QDir(temporaire).removeRecursively();
    return erreur;
}

} // namespace packs
