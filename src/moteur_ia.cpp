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

#include <functional>

#include <windows.h>

namespace moteuria {

namespace {

constexpr int PORT_DESKTOP = 8188, PORT_PHOTO = 8189, PORT_VIDEO = 8190;
constexpr double FORCE = 0.6; // comme « Effacer » de Pixane Photo : à 1, Flux invente parfois un nouveau personnage
// finition vidéo de l'effacement (voir ia_video.inc)
constexpr const char *VACE = "wan2.1_vace_1.3B_fp16.safetensors";
constexpr const char *UMT5 = "umt5_xxl_fp8_e4m3fn_scaled.safetensors";
constexpr const char *VAE_WAN = "wan_2.1_vae.safetensors";
constexpr const char *CAUSVID = "Wan21_CausVid_bidirect2_T2V_1_3B_lora_rank32.safetensors";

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
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES");
    const QSettings photo(QStringLiteral("Pixane"), essai.isEmpty() ? QStringLiteral("Pixane") : essai);
    c << photo.value(QStringLiteral("comfyui_dir")).toString();
    if (const QString d = photo.value(QStringLiteral("moteur_dossier")).toString(); !d.isEmpty())
        c << d + QStringLiteral("/ComfyUI_windows_portable");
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

QString pythonComfyUi()
{
    const QString d = dossierComfyUi();
    return d.isEmpty() ? QString() : pythonDe(d);
}

bool fluxFillSurDisque()
{
    const QString main = dossierComfyUi();
    if (main.isEmpty())
        return false;
    // dossiers de modèles : celui de ComfyUI, et ceux du fichier des dossiers de modèles (base_path)
    QStringList bases{main + QStringLiteral("/models")};
    if (QFile f(cheminsModeles()); f.open(QIODevice::ReadOnly | QIODevice::Text))
        for (const QByteArray &ligne : f.readAll().split('\n'))
            if (const QByteArray l = ligne.trimmed(); l.startsWith("base_path:")) {
                QString b = QString::fromUtf8(l.mid(10)).trimmed();
                if (b.size() >= 2 && (b.front() == QLatin1Char('\'') || b.front() == QLatin1Char('"')))
                    b = b.mid(1, b.size() - 2);
                bases << QDir::fromNativeSeparators(b);
            }
    auto trouve = [&](const QStringList &dossiers, const std::function<bool(const QString &)> &bon, QString *nom = nullptr) {
        for (const QString &b : std::as_const(bases))
            for (const QString &d : dossiers) {
                QDirIterator it(b + QLatin1Char('/') + d, QDir::Files, QDirIterator::Subdirectories);
                while (it.hasNext()) {
                    const QString n = QFileInfo(it.next()).fileName().toLower();
                    if (bon(n)) {
                        if (nom)
                            *nom = n;
                        return true;
                    }
                }
            }
        return false;
    };
    QString modele;
    const bool fill = trouve({QStringLiteral("diffusion_models"), QStringLiteral("unet")},
                             [](const QString &n) { return n.contains(QLatin1String("flux")) && n.contains(QLatin1String("fill")); }, &modele);
    const bool t5 = trouve({QStringLiteral("text_encoders"), QStringLiteral("clip")}, [](const QString &n) { return n.startsWith(QLatin1String("t5xxl")); });
    const bool clip = trouve({QStringLiteral("text_encoders"), QStringLiteral("clip")}, [](const QString &n) { return n.startsWith(QLatin1String("clip_l")); });
    const bool vae = trouve({QStringLiteral("vae")}, [](const QString &n) { return n == QLatin1String("ae.safetensors") || n == QLatin1String("ae.sft"); });
    bool gguf = true;
    if (modele.endsWith(QLatin1String(".gguf"))) {
        gguf = false;
        for (const QFileInfo &x : QDir(main + QStringLiteral("/custom_nodes")).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
            gguf |= x.fileName().compare(QLatin1String("ComfyUI-GGUF"), Qt::CaseInsensitive) == 0;
    }
    return fill && t5 && clip && vae && gguf;
}

// Finition vidéo (Wan VACE) : les quatre fichiers, vus sur le disque
bool finitionSurDisque()
{
    const QString main = dossierComfyUi();
    if (main.isEmpty())
        return false;
    QStringList bases{main + QStringLiteral("/models")};
    if (QFile f(cheminsModeles()); f.open(QIODevice::ReadOnly | QIODevice::Text))
        for (const QByteArray &ligne : f.readAll().split('\n'))
            if (const QByteArray l = ligne.trimmed(); l.startsWith("base_path:")) {
                QString b = QString::fromUtf8(l.mid(10)).trimmed();
                if (b.size() >= 2 && (b.front() == QLatin1Char('\'') || b.front() == QLatin1Char('"')))
                    b = b.mid(1, b.size() - 2);
                bases << QDir::fromNativeSeparators(b);
            }
    auto trouve = [&](const QStringList &dossiers, const QString &nom) {
        for (const QString &b : std::as_const(bases))
            for (const QString &d : dossiers) {
                QDirIterator it(b + QLatin1Char('/') + d, QDir::Files, QDirIterator::Subdirectories);
                while (it.hasNext())
                    if (QFileInfo(it.next()).fileName().compare(nom, Qt::CaseInsensitive) == 0)
                        return true;
            }
        return false;
    };
    return trouve({QStringLiteral("diffusion_models"), QStringLiteral("unet")}, QString::fromLatin1(VACE))
           && trouve({QStringLiteral("text_encoders"), QStringLiteral("clip")}, QString::fromLatin1(UMT5))
           && trouve({QStringLiteral("vae")}, QString::fromLatin1(VAE_WAN));
}

bool finitionVoulue()
{
    return QSettings().value(QStringLiteral("ia/finition_video"), true).toBool();
}

void setFinitionVoulue(bool oui)
{
    QSettings().setValue(QStringLiteral("ia/finition_video"), oui);
}

bool finitionRapide()
{
    return QSettings().value(QStringLiteral("ia/finition_rapide"), false).toBool();
}

void setFinitionRapide(bool oui)
{
    QSettings().setValue(QStringLiteral("ia/finition_rapide"), oui);
}

bool finitionPossible()
{
    return finitionVoulue() && finitionSurDisque();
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

QByteArray Moteur::lire(int port, const QString &chemin, int delai)
{
    QNetworkAccessManager reseau;
    QNetworkRequest q(QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(port).arg(chemin)));
    q.setTransferTimeout(delai);
    QNetworkReply *r = reseau.get(q);
    QEventLoop boucle;
    QObject::connect(r, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
    boucle.exec();
    const QByteArray o = r->error() == QNetworkReply::NoError ? r->readAll() : QByteArray();
    r->deleteLater();
    return o;
}

bool Moteur::repond(int port)
{
    return !lire(port, QStringLiteral("/system_stats"), 1500).isEmpty();
}

QString Moteur::chercher(int port)
{
    // liste des fichiers proposés par un chargeur (réponse de /object_info/<chargeur>)
    auto fichiers = [&](const QString &chargeur) {
        QStringList l;
        const QJsonValue v = QJsonDocument::fromJson(lire(port, QStringLiteral("/object_info/") + chargeur, 5000))
                                 .object().value(chargeur).toObject().value(QStringLiteral("input")).toObject()
                                 .value(QStringLiteral("required")).toObject().value(QStringLiteral("unet_name"));
        for (const QJsonValue &x : v.toArray().at(0).toArray())
            l << x.toString();
        return l;
    };
    if (!repond(port))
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

QString Moteur::chercherVideo(int port)
{
    // fichier proposé par un chargeur (réponse de /object_info/<chargeur>), chemin tel que le moteur le connaît
    auto fichier = [&](const QString &chargeur, const QString &entree, const char *nom) {
        const QJsonValue v = QJsonDocument::fromJson(lire(port, QStringLiteral("/object_info/") + chargeur, 5000))
                                 .object().value(chargeur).toObject().value(QStringLiteral("input")).toObject()
                                 .value(QStringLiteral("required")).toObject().value(entree);
        for (const QJsonValue &x : v.toArray().at(0).toArray())
            if (QFileInfo(x.toString()).fileName().compare(QLatin1String(nom), Qt::CaseInsensitive) == 0)
                return x.toString();
        return QString();
    };
    if (!repond(port))
        return {};
    const QString vace = fichier(QStringLiteral("UNETLoader"), QStringLiteral("unet_name"), VACE);
    const QString texte = fichier(QStringLiteral("CLIPLoader"), QStringLiteral("clip_name"), UMT5);
    const QString vae = fichier(QStringLiteral("VAELoader"), QStringLiteral("vae_name"), VAE_WAN);
    if (vace.isEmpty() || texte.isEmpty() || vae.isEmpty())
        return {};
    // accélérateur (mode rapide) : facultatif
    const QString lora = fichier(QStringLiteral("LoraLoaderModelOnly"), QStringLiteral("lora_name"), CAUSVID);
    return QStringList{QString::number(port), vace, texte, vae, lora,
                       finitionRapide() ? QStringLiteral("rapide") : QStringLiteral("normal")}
        .join(QLatin1Char('|'));
}

void Moteur::preparerVideo(QObject *contexte, const std::function<void(const QString &)> &suite)
{
    QPointer<QObject> ctx(contexte);
    auto rendre = [ctx, suite](const QString &a) {
        QTimer::singleShot(0, ctx ? ctx.data() : qApp, [ctx, suite, a] {
            if (ctx)
                suite(a);
        });
    };
    if (!finitionPossible()) {
        rendre({});
        return;
    }
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO})
        if (const QString a = chercherVideo(port); !a.isEmpty()) {
            rendre(a);
            return;
        }
    // pas de moteur ouvert avec les modèles vidéo : le nôtre
    if (m_processus && m_processus->state() != QProcess::NotRunning) {
        rendre({});
        return;
    }
    joindre(this, [this, rendre](int port) { rendre(port == PORT_VIDEO ? chercherVideo(port) : QString()); });
}

void Moteur::joindre(QObject *contexte, const std::function<void(int port)> &suite)
{
    QPointer<QObject> ctx(contexte);
    auto rendre = [ctx, suite](int p) {
        QTimer::singleShot(0, ctx ? ctx.data() : qApp, [ctx, suite, p] {
            if (ctx)
                suite(p);
        });
    };
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO})
        if (repond(port)) {
            rendre(port);
            return;
        }
    // pas de moteur ouvert : le nôtre, caché
    const QString dossier = dossierComfyUi();
    if (dossier.isEmpty()) {
        rendre(-1);
        return;
    }
    if (!m_processus || m_processus->state() == QProcess::NotRunning) {
        emit etat(tr("Démarrage du moteur IA…"));
        m_demarrage = true;
        poser(QStringLiteral("demarrage"));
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
    }
    auto *minuterie = new QTimer(this);
    auto debut = std::make_shared<QElapsedTimer>();
    debut->start();
    connect(minuterie, &QTimer::timeout, this, [this, minuterie, debut, rendre] {
        const bool mort = !m_processus || m_processus->state() == QProcess::NotRunning;
        const bool pret = !mort && repond(PORT_VIDEO);
        if (pret || mort || debut->elapsed() > 240000) {
            minuterie->deleteLater();
            if (!pret)
                arreter();
            m_demarrage = false;
            verifier();
            emit etat(QString());
            rendre(pret ? PORT_VIDEO : -1);
        }
    });
    minuterie->start(2000);
}

bool Moteur::estLeNotre(int port) const
{
    return port == PORT_VIDEO && m_processus && m_processus->state() != QProcess::NotRunning;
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
    // pas de moteur ouvert avec Flux Fill : le nôtre (pas deux fois si Flux Fill n'y était pas)
    if (m_sansModele || dossierComfyUi().isEmpty() || (m_processus && m_processus->state() != QProcess::NotRunning)) {
        rendre({});
        return;
    }
    joindre(this, [this, rendre](int port) {
        const QString a = port == PORT_VIDEO ? chercher(port) : QString();
        if (a.isEmpty()) { // ne répond pas, ou sans Flux Fill : LaMa seul jusqu'à l'installation de ce qui manque
            m_sansModele = port == PORT_VIDEO;
            arreter();
        }
        m_argument = a;
        rendre(a);
    });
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

void Moteur::poser(const QString &e)
{
    if (e != m_etat) {
        m_etat = e;
        emit changement();
    }
}

void Moteur::surveiller()
{
    auto *t = new QTimer(this);
    connect(t, &QTimer::timeout, this, &Moteur::verifier);
    t->start(5000);
    QTimer::singleShot(0, this, &Moteur::verifier);
}

// sans attente : les trois ports demandés en même temps, la réponse arrive plus tard
void Moteur::verifier()
{
    if (m_enVerification)
        return;
    if (!m_reseau)
        m_reseau = new QNetworkAccessManager(this);
    m_enVerification = true;
    struct Tour {
        int restants = 3, port = -1;
    };
    auto tour = std::make_shared<Tour>();
    auto fin = [this, tour] {
        if (--tour->restants > 0)
            return;
        const int port = tour->port;
        if (port < 0) {
            m_enVerification = false;
            m_portOuvert = -1;
            poser(m_demarrage ? QStringLiteral("demarrage")
                              : dossierComfyUi().isEmpty() ? QStringLiteral("absent") : QStringLiteral("veille"));
            return;
        }
        // ouvert : Flux Fill est-il là ? (une seule fois par moteur ouvert)
        if (port == m_portOuvert && m_etat != QLatin1String("demarrage")) {
            m_enVerification = false;
            return;
        }
        m_portOuvert = port;
        auto reste = std::make_shared<int>(2);
        auto trouve = std::make_shared<bool>(false);
        for (const QString &chargeur : {QStringLiteral("UNETLoader"), QStringLiteral("UnetLoaderGGUF")}) {
            QNetworkRequest q(QUrl(QStringLiteral("http://127.0.0.1:%1/object_info/%2").arg(port).arg(chargeur)));
            q.setTransferTimeout(10000);
            QNetworkReply *r = m_reseau->get(q);
            connect(r, &QNetworkReply::finished, this, [this, r, chargeur, reste, trouve] {
                const QJsonValue v = QJsonDocument::fromJson(r->readAll()).object().value(chargeur).toObject()
                                         .value(QStringLiteral("input")).toObject().value(QStringLiteral("required"))
                                         .toObject().value(QStringLiteral("unet_name"));
                for (const QJsonValue &x : v.toArray().at(0).toArray())
                    if (x.toString().contains(QStringLiteral("fill"), Qt::CaseInsensitive))
                        *trouve = true;
                r->deleteLater();
                if (--*reste == 0) {
                    m_enVerification = false;
                    poser(*trouve ? QStringLiteral("pret") : QStringLiteral("incomplet"));
                }
            });
        }
    };
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO}) {
        QNetworkRequest q(QUrl(QStringLiteral("http://127.0.0.1:%1/system_stats").arg(port)));
        q.setTransferTimeout(1500);
        QNetworkReply *r = m_reseau->get(q);
        connect(r, &QNetworkReply::finished, this, [r, port, tour, fin] {
            if (r->error() == QNetworkReply::NoError && (tour->port < 0 || port < tour->port))
                tour->port = port;
            r->deleteLater();
            fin();
        });
    }
}

void Moteur::oublier()
{
    m_sansModele = false;
    m_argument.clear();
    m_portOuvert = -1; // Flux Fill recherché à nouveau
    arreter(); // le nôtre redémarrera avec les nouvelles extensions et les nouveaux modèles
}

} // namespace moteuria
