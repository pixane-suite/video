// Aide > Préparer un rapport pour l'auteur : voir rapport.h. Même fichier dans Pixane Video et Pixane Motion.
#include "rapport.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QVBoxLayout>

#include <algorithm>
#include <windows.h>

namespace rapport {

namespace {

constexpr int JOURS = 7;                // journaux de bord pris
constexpr qint64 TAILLE_MAX = 1500000;  // par fichier : la fin seulement au-delà (le plus récent)

QString tr(const char *texte)
{
    return QCoreApplication::translate("Rapport", texte);
}

QString local()
{
    return QDir::fromNativeSeparators(qEnvironmentVariable("LOCALAPPDATA", QDir::homePath())) + QStringLiteral("/Pixane");
}

// dossier de l'utilisateur, nom du compte, nom du PC et adresses de courriel remplacés
QString anonymiser(QString t)
{
    const QString maison = QDir::homePath();
    for (const QString &m : {maison, QDir::toNativeSeparators(maison), QString(QDir::toNativeSeparators(maison)).replace(QLatin1Char('\\'), QStringLiteral("\\\\"))})
        t.replace(m, QStringLiteral("<dossier de l'utilisateur>"), Qt::CaseInsensitive);
    const std::pair<const char *, const char *> noms[] = {{"USERNAME", "<utilisateur>"}, {"COMPUTERNAME", "<pc>"}, {"USERDOMAIN", "<pc>"}};
    for (const auto &[variable, mot] : noms) {
        const QString v = qEnvironmentVariable(variable).trimmed();
        if (v.size() >= 2)
            t.replace(QRegularExpression(QStringLiteral("(?<![A-Za-z0-9])") + QRegularExpression::escape(v) + QStringLiteral("(?![A-Za-z0-9])"),
                                         QRegularExpression::CaseInsensitiveOption),
                      QString::fromLatin1(mot));
    }
    t.replace(QRegularExpression(QStringLiteral("[\\w.+-]+@[\\w-]+\\.[\\w.-]+")), QStringLiteral("<courriel>"));
    return t;
}

QString lire(const QString &chemin)
{
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("(illisible)");
    const qint64 taille = f.size();
    if (taille > TAILLE_MAX)
        f.seek(taille - TAILLE_MAX);
    const QString debut = taille > TAILLE_MAX ? QStringLiteral("(début coupé : seule la fin du fichier est gardée)\n") : QString();
    return debut + QString::fromUtf8(f.readAll());
}

// (nom dans le .zip, fichier)
QList<QPair<QString, QString>> journaux()
{
    QList<QPair<QString, QString>> pris;
    const QString base = local();
    const QDateTime limite = QDateTime::currentDateTime().addDays(-JOURS);
    for (const QFileInfo &f : QDir(base + QStringLiteral("/logs")).entryInfoList({QStringLiteral("*.log")}, QDir::Files, QDir::Name))
        if (f.lastModified() >= limite)
            pris.append({QStringLiteral("journaux/") + f.fileName(), f.absoluteFilePath()});
    for (const char *nom : {"erreurs.log", "installation_moteur.log", "moteur.log", "moteur-video.log", "moteur/gardien.log",
                            "Pixane Video/plantage.txt", "Pixane Motion/plantage.txt", "Pixane Photo/plantage.txt"}) {
        const QString f = base + QLatin1Char('/') + QString::fromUtf8(nom);
        if (QFileInfo(f).isFile())
            pris.append({QStringLiteral("moteur et installation/") + QString::fromUtf8(nom).replace(QLatin1Char('/'), QStringLiteral(" - ")), f});
    }
    // journaux des installateurs de la Suite (Inno Setup, SetupLogging) : les 6 plus récents
    QFileInfoList setups;
    for (const QFileInfo &f : QDir(QDir::tempPath()).entryInfoList({QStringLiteral("Setup Log *.txt")}, QDir::Files)) {
        QFile fi(f.absoluteFilePath());
        if (fi.open(QIODevice::ReadOnly) && fi.read(4000).contains("Pixane"))
            setups.append(f);
    }
    std::sort(setups.begin(), setups.end(), [](const QFileInfo &a, const QFileInfo &b) { return a.lastModified() > b.lastModified(); });
    for (int i = 0; i < std::min<qsizetype>(6, setups.size()); ++i)
        pris.append({QStringLiteral("installation/") + setups[i].fileName(), setups[i].absoluteFilePath()});
    return pris;
}

QString descriptionPC(const QString &logiciel, const QString &version)
{
    QStringList l;
    l << QStringLiteral("Rapport de %1 %2, préparé le %3").arg(logiciel, version, QDateTime::currentDateTime().toString(QStringLiteral("dd/MM/yyyy HH:mm")))
      << QString();
    l << QStringLiteral("Windows : %1 (%2), %3").arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion(), QSysInfo::currentCpuArchitecture());
    wchar_t cpu[256] = {};
    DWORD taille = sizeof cpu;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", RRF_RT_REG_SZ, nullptr, cpu,
                 &taille);
    l << QStringLiteral("Processeur : %1, %2 cœurs logiques").arg(QString::fromWCharArray(cpu).trimmed()).arg(QThread::idealThreadCount());
    MEMORYSTATUSEX m = {sizeof m};
    GlobalMemoryStatusEx(&m);
    l << QStringLiteral("Mémoire : %1 Go (%2 Go libres)").arg(m.ullTotalPhys / 1073741824.0, 0, 'f', 1).arg(m.ullAvailPhys / 1073741824.0, 0, 'f', 1);
    QSettings cartes(QStringLiteral("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}"),
                     QSettings::NativeFormat);
    for (const QString &g : cartes.childGroups()) {
        const QString carte = cartes.value(g + QStringLiteral("/DriverDesc")).toString();
        if (carte.isEmpty())
            continue;
        const QVariant mem = cartes.value(g + QStringLiteral("/HardwareInformation.qwMemorySize"));
        qint64 octets = 0;
        if (mem.typeId() == QMetaType::QByteArray && mem.toByteArray().size() >= 8)
            memcpy(&octets, mem.toByteArray().constData(), 8);
        else
            octets = mem.toLongLong();
        l << QStringLiteral("Carte graphique : %1%2 (pilote %3 %4)")
                 .arg(carte, octets > 0 ? QStringLiteral(", %1 Go").arg(octets / 1073741824.0, 0, 'f', 1) : QString(),
                      cartes.value(g + QStringLiteral("/DriverVersion")).toString(), cartes.value(g + QStringLiteral("/DriverDate")).toString())
                 .trimmed();
    }
    for (QScreen *e : QGuiApplication::screens())
        l << QStringLiteral("Écran : %1 × %2, échelle %3").arg(e->geometry().width()).arg(e->geometry().height()).arg(e->devicePixelRatio());
    QStringList vus;
    for (const QString &racine : {QStringLiteral("HKEY_CURRENT_USER"), QStringLiteral("HKEY_LOCAL_MACHINE")}) {
        QSettings d(racine + QStringLiteral("\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"), QSettings::Registry64Format);
        for (const QString &g : d.childGroups()) {
            const QString nom = d.value(g + QStringLiteral("/DisplayName")).toString();
            if (nom.contains(QStringLiteral("Pixane")) && !vus.contains(nom)) {
                vus << nom;
                l << QStringLiteral("Installé : %1 %2").arg(nom, d.value(g + QStringLiteral("/DisplayVersion")).toString()).trimmed();
            }
        }
    }
    l << QStringLiteral("Moteur IA de la Suite : %1").arg(QFileInfo(local() + QStringLiteral("/moteur")).isDir() ? QStringLiteral("présent")
                                                                                                                 : QStringLiteral("absent"));
    return l.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

const char *LISEZMOI =
    "Rapport de la Suite Pixane / Pixane Suite report\n\n"
    "Ce fichier a été préparé par %1 sur votre demande. Rien n'a été envoyé : vous pouvez l'ouvrir et tout lire avant\n"
    "de le transmettre (par courriel, messagerie, ou joint à un message sur la page GitHub du logiciel).\n\n"
    "Il contient :\n"
    "- avis.txt : ce que vous avez écrit ;\n"
    "- pc.txt : Windows, processeur, mémoire, cartes graphiques et pilotes, écrans, logiciels Pixane installés ;\n"
    "- journaux/ : journaux de bord des logiciels Pixane des %2 derniers jours (ce qu'ils ont fait, leurs erreurs) ;\n"
    "- moteur et installation/, installation/ : journaux du moteur IA et des installateurs.\n"
    "Il ne contient ni photo, ni vidéo, ni projet. Le nom de votre compte Windows et celui du PC sont remplacés par\n"
    "<utilisateur> et <pc>.\n\n"
    "This file was prepared by %1 at your request. Nothing has been sent: you can open it and read everything\n"
    "before passing it on (by e-mail, messaging, or attached to a message on the program's GitHub page).\n"
    "It contains your comments (avis.txt), a description of the PC (pc.txt) and the logs of the Pixane programs, of the AI\n"
    "engine and of the installers. No photo, video or project. Your Windows account name and the PC name are replaced.\n";

bool ecrireTexte(const QString &chemin, const QString &texte)
{
    QDir().mkpath(QFileInfo(chemin).absolutePath());
    QFile f(chemin);
    return f.open(QIODevice::WriteOnly) && f.write(texte.toUtf8()) >= 0;
}

QString tar()
{
    const QString s = QDir(qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows"))).filePath(QStringLiteral("System32/tar.exe"));
    return QFile::exists(s) ? s : QStringLiteral("tar");
}

} // namespace

// écrit le .zip (dossier « Pixane-rapport » dedans) ; message d'erreur, ou vide
QString fabriquer(const QString &zip, const QString &logiciel, const QString &version, const QString &avis)
{
    QTemporaryDir temp;
    if (!temp.isValid())
        return tr("Dossier temporaire impossible à créer.");
    const QString d = temp.path() + QStringLiteral("/Pixane-rapport/");
    bool ok = ecrireTexte(d + QStringLiteral("LISEZMOI.txt"), QString::fromUtf8(LISEZMOI).arg(logiciel).arg(JOURS));
    ok = ok && ecrireTexte(d + QStringLiteral("avis.txt"), anonymiser(avis.trimmed().isEmpty() ? QStringLiteral("(rien d'écrit)") : avis.trimmed()) + QLatin1Char('\n'));
    ok = ok && ecrireTexte(d + QStringLiteral("pc.txt"), anonymiser(descriptionPC(logiciel, version)));
    for (const auto &[nom, f] : journaux())
        ok = ok && ecrireTexte(d + nom, anonymiser(lire(f)));
    if (!ok)
        return tr("Un fichier du rapport n'a pas pu être écrit.");
    QDir().mkpath(QFileInfo(zip).absolutePath());
    QFile::remove(zip);
    QProcess t;
    t.setWorkingDirectory(temp.path());
    t.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= CREATE_NO_WINDOW; });
    t.start(tar(), {QStringLiteral("-a"), QStringLiteral("--format=zip"), QStringLiteral("-cf"), QDir::toNativeSeparators(zip), QStringLiteral("Pixane-rapport")});
    if (!t.waitForFinished(120000) || t.exitCode() != 0 || !QFile::exists(zip))
        return tr("Le fichier .zip n'a pas pu être écrit.");
    return {};
}

void preparer(QWidget *parent, const QString &logiciel, const QString &version)
{
    QDialog d(parent);
    d.setWindowTitle(tr("Préparer un rapport pour l'auteur"));
    auto *lay = new QVBoxLayout(&d);
    auto *explication = new QLabel(
        tr("Un fichier .zip est créé sur le Bureau. Il contient ce que vous écrivez ci-dessous, la description du PC (Windows, processeur, "
           "mémoire, carte graphique) et les journaux des logiciels Pixane, de l'installation et du moteur IA des 7 derniers jours.\n\n"
           "Rien n'est envoyé : vous pouvez l'ouvrir et le lire, puis l'envoyer vous-même (courriel, messagerie ou message sur la page "
           "GitHub du logiciel). Il ne contient ni vidéo, ni projet, et le nom de votre compte Windows est remplacé."));
    explication->setWordWrap(true);
    lay->addWidget(explication);
    lay->addWidget(new QLabel(tr("Ce qui s'est passé, ce qui marche ou pas, votre avis (facultatif) :")));
    auto *texte = new QPlainTextEdit;
    texte->setPlaceholderText(tr("Par exemple : l'installation s'est bien passée ; l'exportation a planté ; Enlever un texte est lent…"));
    texte->setMinimumSize(QFontMetrics(d.font()).averageCharWidth() * 70, QFontMetrics(d.font()).height() * 10);
    lay->addWidget(texte);
    auto *boutons = new QDialogButtonBox;
    boutons->addButton(tr("Préparer le rapport"), QDialogButtonBox::AcceptRole);
    boutons->addButton(QDialogButtonBox::Cancel);
    QObject::connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    lay->addWidget(boutons);
    if (d.exec() != QDialog::Accepted)
        return;
    QString bureau = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (bureau.isEmpty() || !QFileInfo(bureau).isDir())
        bureau = QDir::homePath() + QStringLiteral("/Desktop");
    const QString nom = QStringLiteral("%1-rapport-%2.zip").arg(QString(logiciel).replace(QLatin1Char(' '), QLatin1Char('-')),
                                                                QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd-HHmm")));
    const QString zip = bureau + QLatin1Char('/') + nom;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QString erreur = fabriquer(zip, logiciel, version, texte->toPlainText());
    QApplication::restoreOverrideCursor();
    if (!erreur.isEmpty()) {
        QMessageBox::warning(parent, tr("Préparer un rapport pour l'auteur"), tr("Le rapport n'a pas pu être écrit : %1").arg(erreur));
        return;
    }
    QProcess::startDetached(QStringLiteral("explorer.exe"), {QStringLiteral("/select,"), QDir::toNativeSeparators(zip)});
    QMessageBox::information(parent, tr("Préparer un rapport pour l'auteur"),
                             tr("Le rapport est prêt sur le Bureau :\n%1\n\nVous pouvez l'ouvrir pour le lire, puis l'envoyer.").arg(nom));
}

} // namespace rapport
