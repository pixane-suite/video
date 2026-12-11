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
#include <iterator>
#include <vector>

#include <windows.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "iphlpapi.lib")

namespace moteuria {

namespace {

constexpr int PORT_DESKTOP = 8188, PORT_PHOTO = 8189, PORT_VIDEO = 8190;

// « Travail » Windows : un moteur qui y est attaché s'arrête avec Pixane Video, même si Video plante ou est coupé
// (sinon il resterait ouvert, à occuper la mémoire, jusqu'au redémarrage du PC)
HANDLE travail()
{
    static HANDLE j = [] {
        HANDLE h = CreateJobObjectW(nullptr, nullptr);
        if (h) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION i{};
            i.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(h, JobObjectExtendedLimitInformation, &i, sizeof i);
        }
        return h;
    }();
    return j;
}

bool attacher(DWORD pid)
{
    HANDLE p = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, pid);
    if (!p)
        return false;
    const bool ok = travail() && AssignProcessToJobObject(travail(), p);
    CloseHandle(p);
    return ok;
}

// programme qui écoute sur ce port (127.0.0.1), 0 si aucun
DWORD programmeDuPort(int port)
{
    ULONG taille = 0;
    GetExtendedTcpTable(nullptr, &taille, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
    std::vector<char> tampon(taille);
    auto *t = reinterpret_cast<MIB_TCPTABLE_OWNER_PID *>(tampon.data());
    if (taille == 0 || GetExtendedTcpTable(t, &taille, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0) != NO_ERROR)
        return 0;
    for (DWORD i = 0; i < t->dwNumEntries; ++i)
        if (ntohs(u_short(t->table[i].dwLocalPort)) == port)
            return t->table[i].dwOwningPid;
    return 0;
}

// programme qui a lancé celui-ci (0 si inconnu) ; vivant : il tourne encore (et c'est bien lui, pas un numéro réutilisé)
DWORD parentDe(DWORD pid, bool *vivant = nullptr)
{
    if (vivant)
        *vivant = false;
    HANDLE instantane = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (instantane == INVALID_HANDLE_VALUE)
        return 0;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    DWORD parent = 0;
    for (BOOL ok = Process32FirstW(instantane, &e); ok; ok = Process32NextW(instantane, &e))
        if (e.th32ProcessID == pid)
            parent = e.th32ParentProcessID;
    CloseHandle(instantane);
    if (!parent || !vivant)
        return parent;
    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, parent), h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    FILETIME creeParent{}, cree{}, x, y;
    DWORD code = 0;
    *vivant = hp && h && GetProcessTimes(hp, &creeParent, &x, &y, &y) && GetProcessTimes(h, &cree, &x, &y, &y)
              && CompareFileTime(&creeParent, &cree) <= 0 && GetExitCodeProcess(hp, &code) && code == STILL_ACTIVE;
    if (hp)
        CloseHandle(hp);
    if (h)
        CloseHandle(h);
    return parent;
}

bool gardienEnMarche()
{
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\PixaneGardienMoteur");
    if (!h)
        return false;
    CloseHandle(h);
    return true;
}

QString cheminDuProgramme(DWORD pid)
{
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p)
        return {};
    wchar_t nom[MAX_PATH * 2];
    DWORD n = DWORD(std::size(nom));
    const bool ok = QueryFullProcessImageNameW(p, 0, nom, &n);
    CloseHandle(p);
    return ok ? QString::fromWCharArray(nom, int(n)) : QString();
}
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
    adopterOrphelin();
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO})
        if (const QString a = chercherVideo(port); !a.isEmpty()) {
            if (port == PORT_PHOTO)
                inscrire(); // moteur commun : gardé allumé tant que Video s'en sert
            rendre(a);
            return;
        }
    // pas de moteur ouvert avec les modèles vidéo : le moteur commun (démarré au besoin)
    if (m_demarrage || repond(PORT_PHOTO)) {
        rendre({});
        return;
    }
    joindre(this, [this, rendre](int port) { rendre(port > 0 ? chercherVideo(port) : QString()); });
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
    adopterOrphelin();
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO})
        if (repond(port)) {
            if (port == PORT_PHOTO)
                inscrire();
            rendre(port);
            return;
        }
    // pas de moteur ouvert : le moteur commun de la Suite, démarré par le gardien
    const QString dossier = dossierComfyUi();
    if (dossier.isEmpty()) {
        rendre(-1);
        return;
    }
    inscrire();
    if (!lancerGardien(dossier)) {
        rendre(-1);
        return;
    }
    if (!m_demarrage) {
        emit etat(tr("Démarrage du moteur IA…"));
        m_demarrage = true;
        poser(QStringLiteral("demarrage"));
    }
    auto *minuterie = new QTimer(this);
    auto debut = std::make_shared<QElapsedTimer>();
    debut->start();
    const QString fichierEtat = localAppData() + QStringLiteral("/Pixane/moteur/etat");
    connect(minuterie, &QTimer::timeout, this, [this, minuterie, debut, rendre, fichierEtat] {
        const bool pret = repond(PORT_PHOTO);
        QFile f(fichierEtat);
        const bool erreur = f.open(QIODevice::ReadOnly) && f.readAll().startsWith("erreur");
        if (pret || erreur || debut->elapsed() > 240000) {
            minuterie->deleteLater();
            m_demarrage = false;
            verifier();
            emit etat(QString());
            rendre(pret ? PORT_PHOTO : -1);
        }
    });
    minuterie->start(2000);
}

// Inscrit auprès du gardien : le moteur commun reste allumé tant que Pixane Video (ce programme) est inscrit
void Moteur::inscrire()
{
    const QString d = localAppData() + QStringLiteral("/Pixane/moteur/clients");
    QDir().mkpath(d);
    FILETIME cree{}, x, y, z;
    GetProcessTimes(GetCurrentProcess(), &cree, &x, &y, &z);
    const quint64 heure = (quint64(cree.dwHighDateTime) << 32) | cree.dwLowDateTime;
    const quint64 pid = GetCurrentProcessId();
    QFile f(d + QLatin1Char('/') + QString::number(pid));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QStringLiteral("%1 %2 Pixane Video").arg(pid).arg(heure).toUtf8());
    m_inscrit = true;
}

void Moteur::desinscrire()
{
    if (!m_inscrit)
        return;
    QFile::remove(localAppData() + QStringLiteral("/Pixane/moteur/clients/") + QString::number(GetCurrentProcessId()));
    m_inscrit = false;
}

// Démarre le gardien s'il ne tourne pas (avec le Python du moteur ; script écrit depuis les ressources). La commande du
// moteur n'est écrite que si aucun logiciel ne l'a fait (celle de Pixane Photo garde ses options de mémoire).
bool Moteur::lancerGardien(const QString &dossierComfy)
{
    const QString d = localAppData() + QStringLiteral("/Pixane/moteur");
    QDir().mkpath(d);
    const QString commande = d + QStringLiteral("/commande.json");
    if (!QFileInfo::exists(commande)) {
        QJsonArray args{QStringLiteral("main.py"), QStringLiteral("--listen"), QStringLiteral("127.0.0.1"), QStringLiteral("--port"),
                        QString::number(PORT_PHOTO), QStringLiteral("--disable-auto-launch")};
        if (const QString y = cheminsModeles(); !y.isEmpty()) {
            args.append(QStringLiteral("--extra-model-paths-config"));
            args.append(y);
        }
        const QJsonObject o{{QStringLiteral("python"), QDir::toNativeSeparators(pythonDe(dossierComfy))},
                            {QStringLiteral("dossier"), QDir::toNativeSeparators(dossierComfy)},
                            {QStringLiteral("arguments"), args},
                            {QStringLiteral("journal"), QDir::toNativeSeparators(localAppData() + QStringLiteral("/Pixane/moteur.log"))},
                            {QStringLiteral("par"), QStringLiteral("Pixane Video")}};
        QFile f(commande + QStringLiteral(".tmp"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(QJsonDocument(o).toJson());
            f.close();
            QFile::remove(commande);
            f.rename(commande);
        }
    }
    if (gardienEnMarche())
        return true;
    const QString script = d + QStringLiteral("/gardien_moteur.py");
    {
        QFile r(QStringLiteral(":/gardien_moteur.py"));
        QFile w(script);
        if (r.open(QIODevice::ReadOnly)) {
            const QByteArray contenu = r.readAll();
            QFile actuel(script);
            if (!(actuel.open(QIODevice::ReadOnly) && actuel.readAll() == contenu)) {
                actuel.close();
                if (w.open(QIODevice::WriteOnly | QIODevice::Truncate))
                    w.write(contenu);
            }
        }
    }
    // indépendant de Pixane Video : il survit à sa fermeture tant qu'un autre logiciel Pixane utilise le moteur ; aucune
    // poignée héritée (sinon un programme qui lit la sortie de Video attendrait la fin du gardien)
    QString ligne = QStringLiteral("\"%1\" \"%2\" \"%3\"").arg(QDir::toNativeSeparators(pythonDe(dossierComfy)),
                                                                   QDir::toNativeSeparators(script), QDir::toNativeSeparators(d));
    std::wstring l = ligne.toStdWString(), rep = QDir::toNativeSeparators(d).toStdWString();
    for (const DWORD hors : {DWORD(CREATE_BREAKAWAY_FROM_JOB), DWORD(0)}) {
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | hors,
                           nullptr, rep.c_str(), &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            break;
        }
    }
    for (int i = 0; i < 50 && !gardienEnMarche(); ++i)
        Sleep(100);
    return gardienEnMarche();
}

bool Moteur::estLeNotre(int port) const
{
    return port == PORT_PHOTO && m_inscrit; // le moteur commun, que Video utilise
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
    adopterOrphelin();
    for (int port : {PORT_DESKTOP, PORT_PHOTO, PORT_VIDEO})
        if (const QString a = chercher(port); !a.isEmpty()) {
            if (port == PORT_PHOTO)
                inscrire();
            m_argument = a;
            rendre(a);
            return;
        }
    // pas de moteur ouvert avec Flux Fill : le nôtre (pas deux fois si Flux Fill n'y était pas)
    if (m_sansModele || dossierComfyUi().isEmpty() || m_demarrage || repond(PORT_PHOTO)) {
        rendre({});
        return;
    }
    joindre(this, [this, rendre](int port) {
        const QString a = port > 0 ? chercher(port) : QString();
        if (a.isEmpty()) // ne répond pas, ou sans Flux Fill : LaMa seul jusqu'à l'installation de ce qui manque
            m_sansModele = port == PORT_PHOTO;
        m_argument = a;
        rendre(a);
    });
}

// Moteur sur le port de Pixane Video sans être le nôtre : laissé par une session coupée (plantage, fin forcée). Il est
// repris (réutilisé, puis arrêté avec nous) s'il s'agit bien du ComfyUI de la Suite ; jamais un autre programme.
void Moteur::adopterOrphelin()
{
    if (m_adopte)
        return;
    const DWORD ecoute = programmeDuPort(PORT_VIDEO);
    const QString dossier = dossierComfyUi();
    if (!ecoute || dossier.isEmpty())
        return;
    // le ComfyUI de la Suite : son Python (ou celui qu'il lance, dans le dossier d'installation) ; jamais un autre programme
    const QString racine = QDir::cleanPath(QFileInfo(dossier).absolutePath()) + QLatin1Char('/');
    auto deComfy = [&](DWORD pid) {
        return QDir::cleanPath(cheminDuProgramme(pid)).startsWith(racine, Qt::CaseInsensitive);
    };
    if (!deComfy(ecoute))
        return;
    DWORD tete = ecoute; // le lanceur (Python de .venv) au-dessus du vrai Python
    if (const DWORD p = parentDe(ecoute); p && deComfy(p))
        tete = p;
    bool vivant = false;
    parentDe(tete, &vivant);
    if (vivant) // lancé par une autre fenêtre de Pixane Video encore ouverte : c'est le sien
        return;
    attacher(tete);
    if (tete != ecoute)
        attacher(ecoute);
    m_adopte = tete;
    m_adopteEcoute = ecoute;
}

void Moteur::arreter()
{
    if (m_adopte) {
        for (const unsigned long pid : {m_adopteEcoute, m_adopte})
            if (HANDLE p = pid ? OpenProcess(PROCESS_TERMINATE, FALSE, DWORD(pid)) : nullptr) {
                TerminateProcess(p, 0);
                CloseHandle(p);
            }
        m_adopte = m_adopteEcoute = 0;
    }
    // le moteur commun n'est pas arrêté ici : le gardien l'arrête quand plus aucun logiciel Pixane ne s'en sert
    desinscrire();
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
    // le moteur commun redémarre avec les nouvelles extensions et les nouveaux modèles (pour tous les logiciels)
    if (gardienEnMarche()) {
        QFile f(localAppData() + QStringLiteral("/Pixane/moteur/demande"));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            f.write("redemarrer");
    }
}

} // namespace moteuria
