#include "moteur_ia.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

#include <windows.h>

namespace moteuria {

namespace {

constexpr int PORT_DESKTOP = 8188, PORT_PHOTO = 8189, PORT_VIDEO = 8190;
constexpr double FORCE = 0.6; // comme « Effacer » de Pixane Photo : à 1, Flux invente parfois un nouveau personnage

QString localAppData()
{
    return QString::fromLocal8Bit(qgetenv("LOCALAPPDATA"));
}

QJsonObject lireJson(const QString &chemin)
{
    QFile f(chemin);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

// dossier qui contient main.py, à partir du dossier donné (portable : <dossier>\ComfyUI ; Desktop : <base>\ComfyUI\ComfyUI)
QString dossierMain(const QString &d)
{
    for (const QString &c : {d, d + QStringLiteral("/ComfyUI"), d + QStringLiteral("/ComfyUI/ComfyUI")})
        if (!d.isEmpty() && QFileInfo::exists(c + QStringLiteral("/main.py")))
            return QDir::cleanPath(c);
    return {};
}

QString pythonDe(const QString &d)
{
    for (const QString &p : {d + QStringLiteral("/.venv/Scripts/python.exe"), d + QStringLiteral("/../python_embeded/python.exe"),
                             d + QStringLiteral("/../.venv/Scripts/python.exe"), d + QStringLiteral("/../../.venv/Scripts/python.exe")})
        if (QFileInfo::exists(p))
            return QDir::cleanPath(p);
    return {};
}

// mêmes endroits que Pixane Photo (pixane/moteur.py), du plus sûr au moins sûr
QStringList candidats()
{
    QStringList c;
    const QJsonObject conf = lireJson(localAppData() + QStringLiteral("/Pixane/config.json"));
    c << conf.value(QStringLiteral("comfyui_dir")).toString();
    c << QSettings(QStringLiteral("Pixane"), QStringLiteral("Pixane")).value(QStringLiteral("comfyui_dir")).toString();
    c << lireJson(QString::fromLocal8Bit(qgetenv("APPDATA")) + QStringLiteral("/ComfyUI/config.json"))
             .value(QStringLiteral("basePath"))
             .toString();
    c << localAppData() + QStringLiteral("/Pixane/moteur/ComfyUI_windows_portable");
    return c;
}

// fichier des dossiers de modèles (celui de Pixane Photo, sinon le plus récent de ComfyUI Desktop)
QString cheminsModeles()
{
    const QString choisi = lireJson(localAppData() + QStringLiteral("/Pixane/config.json")).value(QStringLiteral("extra_model_paths")).toString();
    if (!choisi.isEmpty())
        return choisi;
    QDir d(QString::fromLocal8Bit(qgetenv("APPDATA")) + QStringLiteral("/Comfy Desktop/instance-model-paths"));
    const QFileInfoList l = d.entryInfoList({QStringLiteral("*.yaml")}, QDir::Files, QDir::Time);
    return l.isEmpty() ? QString() : l.first().absoluteFilePath();
}

} // namespace

bool affinageVoulu()
{
    return QSettings().value(QStringLiteral("ia/affiner_flux"), true).toBool();
}

void setAffinageVoulu(bool oui)
{
    QSettings().setValue(QStringLiteral("ia/affiner_flux"), oui);
}

QString dossierComfyUi()
{
    for (const QString &c : candidats())
        if (const QString d = dossierMain(c); !d.isEmpty() && !pythonDe(d).isEmpty())
            return d;
    return {};
}

bool affinagePossible()
{
    return affinageVoulu() && !dossierComfyUi().isEmpty();
}

Moteur &Moteur::instance()
{
    static Moteur *m = [] {
        auto *x = new Moteur;
        QObject::connect(qApp, &QCoreApplication::aboutToQuit, x, [x] { x->arreter(); });
        return x;
    }();
    return *m;
}

Moteur::~Moteur()
{
    arreter();
}

QString Moteur::chercher(int port)
{
    QNetworkAccessManager reseau;
    auto lire = [&](const QString &chemin, int delai) {
        QNetworkRequest q(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(chemin)));
        q.setTransferTimeout(delai);
        QNetworkReply *r = reseau.get(q);
        QEventLoop boucle;
        QObject::connect(r, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
        boucle.exec();
        const QJsonObject o = r->error() == QNetworkReply::NoError ? QJsonDocument::fromJson(r->readAll()).object() : QJsonObject();
        r->deleteLater();
        return o;
    };
    // liste des fichiers proposés par un chargeur (réponse de /object_info/<chargeur>)
    auto fichiers = [&](const QString &chargeur) {
        QStringList l;
        const QJsonValue v = lire(QStringLiteral("/object_info/") + chargeur, 5000)
                                 .value(chargeur).toObject().value(QStringLiteral("input")).toObject()
                                 .value(QStringLiteral("required")).toObject().value(QStringLiteral("unet_name"));
        for (const QJsonValue &x : v.toArray().at(0).toArray())
            l << x.toString();
        return l;
    };
    if (lire(QStringLiteral("/system_stats"), 1500).isEmpty())
        return {};
    const QStringList complets = fichiers(QStringLiteral("UNETLoader"));
    for (const QString &f : complets)
        if (QFileInfo(f).fileName().compare(QStringLiteral("flux1-fill-dev.safetensors"), Qt::CaseInsensitive) == 0)
            return QStringLiteral("%1|%2|complet|%3").arg(port).arg(f).arg(FORCE);
    for (const QString &f : fichiers(QStringLiteral("UnetLoaderGGUF")))
        if (f.contains(QStringLiteral("fill"), Qt::CaseInsensitive))
            return QStringLiteral("%1|%2|gguf|%3").arg(port).arg(f).arg(FORCE);
    return {};
}

void Moteur::preparer(QObject *contexte, const std::function<void(const QString &)> &suite)
{
    QPointer<QObject> ctx(contexte);
    auto rendre = [ctx, suite](const QString &a) {
        QTimer::singleShot(0, ctx ? ctx.data() : qApp, [ctx, suite, a] {
            if (ctx)
                suite(a);
        });
    };
    if (!affinageVoulu()) {
        rendre({});
        return;
    }
    // déjà trouvé : toujours là ?
    if (!m_argument.isEmpty() && !chercher(m_argument.section(QLatin1Char('|'), 0, 0).toInt()).isEmpty()) {
        rendre(m_argument);
        return;
    }
    m_argument.clear();
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO})
        if (const QString a = chercher(port); !a.isEmpty()) {
            m_argument = a;
            rendre(a);
            return;
        }
    // pas de moteur ouvert : le nôtre, caché (pas deux fois si Flux Fill n'y était pas)
    const QString dossier = dossierComfyUi();
    if (dossier.isEmpty() || m_sansModele || (m_processus && m_processus->state() != QProcess::NotRunning)) {
        rendre({});
        return;
    }
    emit etat(tr("Démarrage du moteur IA (Flux Fill)…"));
    m_processus = new QProcess(this);
    m_processus->setWorkingDirectory(dossier);
    const QString journal = localAppData() + QStringLiteral("/Pixane/moteur-video.log");
    QDir().mkpath(QFileInfo(journal).path());
    m_processus->setStandardOutputFile(journal);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    m_processus->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= CREATE_NO_WINDOW; });
    QStringList args{QStringLiteral("main.py"), QStringLiteral("--listen"), QStringLiteral("127.0.0.1"), QStringLiteral("--port"),
                     QString::number(PORT_VIDEO), QStringLiteral("--disable-auto-launch")};
    if (const QString y = cheminsModeles(); !y.isEmpty())
        args << QStringLiteral("--extra-model-paths-config") << y;
    m_processus->start(pythonDe(dossier), args);
    auto *minuterie = new QTimer(this);
    auto debut = std::make_shared<QElapsedTimer>();
    debut->start();
    connect(minuterie, &QTimer::timeout, this, [this, minuterie, debut, rendre] {
        const bool mort = !m_processus || m_processus->state() == QProcess::NotRunning;
        QString a;
        if (!mort)
            a = chercher(PORT_VIDEO);
        if (!a.isEmpty() || mort || debut->elapsed() > 240000) {
            minuterie->deleteLater();
            if (a.isEmpty()) { // ne répond pas, ou sans Flux Fill : LaMa seul jusqu'au prochain démarrage
                m_sansModele = !mort;
                arreter();
            }
            m_argument = a;
            emit etat(QString());
            rendre(a);
        }
    });
    minuterie->start(2000);
}

void Moteur::arreter()
{
    if (m_processus) {
        m_processus->kill();
        m_processus->waitForFinished(5000);
        delete m_processus;
    }
    if (m_argument.startsWith(QString::number(PORT_VIDEO)))
        m_argument.clear();
}

} // namespace moteuria
