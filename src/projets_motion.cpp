#include "projets_motion.h"
#include <QStandardPaths>

#include "dossiers.h"
#include "journal_bord.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcess>
#include <QProgressDialog>
#include <QSettings>

#include <memory>

namespace projets_motion {

namespace {

const char *const CONTEXTE = "projets_motion";

QString tr(const char *s)
{
    return QCoreApplication::translate(CONTEXTE, s);
}

// Identifiant de l'installateur de Pixane Motion (installateur\PixaneMotion.iss)
const QString APPID = QStringLiteral("{57F875AF-6D54-48FD-A923-E1A15FA8F71D}_is1");

// fenêtres possibles (pas dans les essais sans fenêtre, lancés avec QGuiApplication)
bool fenetres()
{
    return qobject_cast<QApplication *>(QCoreApplication::instance()) != nullptr;
}

bool contientExport(const QString &d)
{
    return !d.isEmpty() && QFileInfo::exists(QDir(d).filePath(QStringLiteral("pixane-motion-export.exe")));
}

} // namespace

bool estProjet(const QString &fichier)
{
    return fichier.endsWith(QLatin1String(".pixmot"), Qt::CaseInsensitive);
}

QString dossierMotion()
{
    // essais : PIXANE_MOTION=<dossier> (par exemple le dossier build de Pixane Motion)
    if (const QString d = qEnvironmentVariable("PIXANE_MOTION"); contientExport(d))
        return QDir::cleanPath(d);
    // installé pour soi ou pour tous (inscription de l'installateur)
    for (const char *racine : {"HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE"}) {
        QSettings r(QStringLiteral("%1\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\%2")
                        .arg(QLatin1String(racine), APPID),
                    QSettings::Registry64Format);
        if (const QString d = r.value("Inno Setup: App Path").toString(); contientExport(d))
            return QDir::cleanPath(d);
    }
    // à côté de Pixane Video, dans le dossier Pixane de la Suite
    const QString voisin = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../Pixane Motion"));
    return contientExport(voisin) ? QDir::cleanPath(voisin) : QString();
}

Reglables reglables(const QString &pixmot)
{
    Reglables r;
    QFile f(pixmot);
    if (!f.open(QIODevice::ReadOnly))
        return r;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QString active = o["active"].toString();
    const QJsonArray comps = o["compositions"].toArray();
    for (const QJsonValue &v : comps) {
        const QJsonObject c = v.toObject();
        if (c["id"].toString() == active || (active.isEmpty() && v == comps.first())) {
            r.publiees = c["publiees"].toArray();
            r.duree = c["duree"].toDouble();
            r.protege_debut = c["protege_debut"].toDouble();
            r.protege_fin = c["protege_fin"].toDouble();
            break;
        }
    }
    return r;
}

QString rendu(const QString &pixmot, const Choix &choix)
{
    QString nom = QStringLiteral("motion/") + dossiers::empreinte(pixmot);
    if (!choix.vide()) {                        // d'autres choix : un autre fichier calculé
        const QByteArray c = QJsonDocument(choix.reglages).toJson(QJsonDocument::Compact) + "|" +
                             QByteArray::number(choix.duree, 'g', 12);
        nom += QLatin1Char('_') + QString::fromLatin1(QCryptographicHash::hash(c, QCryptographicHash::Sha1).toHex().left(12));
    }
    const QString d = dossiers::travail(nom);
    return QDir(d).filePath(QFileInfo(pixmot).completeBaseName() + QStringLiteral(".mov"));
}

Choix choixDe(const QString &fichier)
{
    Choix c;
    QFile f(QFileInfo(fichier).absoluteDir().filePath(QStringLiteral("choix.json")));
    if (QFileInfo(fichier).absolutePath().contains(QLatin1String("/motion/")) && f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        c.reglages = o["reglages"].toObject();
        c.duree = o["duree"].toDouble();
    }
    return c;
}

QString source(const QString &fichier)
{
    QFile f(QFileInfo(fichier).absoluteDir().filePath(QStringLiteral("source.txt")));
    if (!QFileInfo(fichier).absolutePath().contains(QLatin1String("/motion/")) || !f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll()).trimmed();
}

QString calculer(const QString &pixmot, QWidget *parent, const Choix &choix)
{
    const QString sortie = rendu(pixmot, choix);
    if (QFileInfo::exists(sortie))
        return sortie;
    const QString motion = dossierMotion();
    if (motion.isEmpty()) {
        JB_ATTENTION("projet Pixane Motion %s : Pixane Motion introuvable", qUtf8Printable(pixmot));
        if (fenetres())
            QMessageBox::information(parent, QStringLiteral("Pixane Video"),
                                 tr("« %1 » est un projet Pixane Motion. Pour le poser dans le montage, installez Pixane "
                                    "Motion (Suite Pixane) : Pixane Video lui demande de calculer l'animation.")
                                     .arg(QFileInfo(pixmot).fileName()));
        return {};
    }
    const QString dossier = QFileInfo(sortie).absolutePath();
    const QString reglages = QDir(dossier).filePath(QStringLiteral("reglages.json"));
    const QString stop = reglages + QStringLiteral(".stop");
    QFile::remove(stop);
    {
        QFile f(reglages);
        if (!f.open(QIODevice::WriteOnly))
            return {};
        // ProRes 4444 : transparence gardée, qualité de montage ; le son seulement si la composition en a
        f.write(QJsonDocument(QJsonObject{{"format", "mov_prores_4444"}, {"fichier", QDir::toNativeSeparators(sortie)},
                                          {"alpha", true}, {"son", true}, {"qualite", 90}, {"echelle", 1.0},
                                          {"reglages", choix.reglages}, {"duree", choix.duree}})
                    .toJson());
    }
    JB_INFO("calcul du projet Pixane Motion %s", qUtf8Printable(pixmot));

    std::unique_ptr<QProgressDialog> avance;
    if (fenetres()) {
        avance = std::make_unique<QProgressDialog>(tr("Pixane Motion calcule « %1 »…").arg(QFileInfo(pixmot).fileName()),
                                                   tr("Annuler"), 0, 0, parent);
        avance->setWindowTitle(QStringLiteral("Pixane Video"));
        avance->setWindowModality(Qt::WindowModal);
        avance->setMinimumDuration(300);
    }
    QProcess p;
    p.setProcessChannelMode(QProcess::SeparateChannels);
    QString erreur, ligne;
    bool fini = false;
    QEventLoop boucle;
    QObject::connect(&p, &QProcess::readyReadStandardOutput, &p, [&] {
        while (p.canReadLine()) {
            ligne = QString::fromUtf8(p.readLine()).trimmed();
            if (ligne.startsWith(QLatin1String("PROGRES "))) {
                const QStringList v = ligne.split(' ');
                if (v.size() == 3 && avance) {
                    avance->setMaximum(v[2].toInt());
                    avance->setValue(v[1].toInt());
                }
            } else if (ligne.startsWith(QLatin1String("FINI"))) {
                fini = true;
            } else if (ligne.startsWith(QLatin1String("ERREUR "))) {
                erreur = ligne.mid(7);
            }
        }
    });
    QObject::connect(&p, &QProcess::finished, &boucle, &QEventLoop::quit);
    QObject::connect(&p, &QProcess::errorOccurred, &boucle, [&](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            erreur = p.errorString();
            boucle.quit();
        }
    });
    if (avance)
        QObject::connect(avance.get(), &QProgressDialog::canceled, &p, [&] {
            QFile s(stop);
            s.open(QIODevice::WriteOnly); // pixane-motion-export s'arrête entre deux images
        });
    p.setWorkingDirectory(motion);
    p.start(QDir(motion).filePath(QStringLiteral("pixane-motion-export.exe")),
            {QDir::toNativeSeparators(pixmot), QDir::toNativeSeparators(reglages)});
    boucle.exec();
    if (avance)
        avance->reset();
    const bool annule = QFile::exists(stop);
    QFile::remove(stop);
    QFile::remove(reglages);
    if (fini && !annule && p.exitCode() == 0 && QFileInfo::exists(sortie)) {
        QFile f(QDir(dossier).filePath(QStringLiteral("source.txt")));
        if (f.open(QIODevice::WriteOnly))
            f.write(QDir::fromNativeSeparators(QFileInfo(pixmot).absoluteFilePath()).toUtf8());
        if (!choix.vide()) {
            QFile c(QDir(dossier).filePath(QStringLiteral("choix.json")));
            if (c.open(QIODevice::WriteOnly))
                c.write(QJsonDocument(QJsonObject{{"reglages", choix.reglages}, {"duree", choix.duree}}).toJson());
        }
        JB_INFO("projet Pixane Motion calculé : %s", qUtf8Printable(sortie));
        return sortie;
    }
    QFile::remove(sortie);
    if (!annule) {
        JB_ERREUR("calcul du projet Pixane Motion impossible : %s", qUtf8Printable(erreur));
        if (fenetres())
            QMessageBox::warning(parent, QStringLiteral("Pixane Video"),
                             tr("Pixane Motion n'a pas pu calculer « %1 » :\n%2")
                                 .arg(QFileInfo(pixmot).fileName(), erreur.isEmpty() ? tr("erreur inconnue") : erreur));
    }
    return {};
}

bool ouvrirDansMotion(const QString &pixmot)
{
    const QString motion = dossierMotion();
    return !motion.isEmpty() &&
           QProcess::startDetached(QDir(motion).filePath(QStringLiteral("Pixane Motion.exe")),
                                   {QDir::toNativeSeparators(pixmot)}, motion);
}

QString dossierModeles()
{
    const QString essai = qEnvironmentVariable("PIXANE_MODELES_TITRES");
    if (!essai.isEmpty())
        return essai;
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/modeles-titres");
}

QStringList modeles()
{
    QStringList r;
    const QDir d(dossierModeles());
    for (const QFileInfo &f : d.entryInfoList({QStringLiteral("*.pixmot")}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        r << f.absoluteFilePath();
    return r;
}

} // namespace projets_motion
