#include "installation_moteur.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QSettings>
#include <QThread>
#include <QTimer>

#include <QHash>

#include <algorithm>
#include <stdexcept>

namespace installmoteur {

namespace {

const QString PORTABLE = QStringLiteral("ComfyUI_windows_portable");
const QString MARQUE = QStringLiteral("pixane-moteur.json"); // le désinstalleur de Photo ne supprime que ce qui est à côté
const QString INFOS = QStringLiteral("pixane.json");         // dans ComfyUI_windows_portable : « installé par Pixane »
const QString GGUF_PIP = QStringLiteral("gguf==0.19.0");     // bibliothèque Python de l'extension ComfyUI-GGUF (MIT)
constexpr double PILOTE_CUDA13 = 580;
constexpr qint64 GO = 1024LL * 1024 * 1024;
constexpr qint64 MARGE_EXTRACTION = 8 * GO; // ComfyUI décompressé (Python, PyTorch…)

QString tr(const char *t)
{
    return QCoreApplication::translate("installmoteur", t);
}

QString localAppData()
{
    return QString::fromLocal8Bit(qgetenv("LOCALAPPDATA"));
}

// réglages de Pixane Photo (même nom que dans Photo ; essais : PIXANE_REGLAGES, jamais les vrais)
QSettings reglagesPhoto()
{
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES");
    return QSettings(QStringLiteral("Pixane"), essai.isEmpty() ? QStringLiteral("Pixane") : essai);
}

struct Erreur : std::runtime_error {
    explicit Erreur(const QString &m) : std::runtime_error(m.toStdString()), texte(m) {}
    QString texte;
};
struct Arrete : std::exception {};

void noter(const QString &texte)
{
    QFile f(journal());
    QDir().mkpath(QFileInfo(f).path());
    if (f.open(QIODevice::Append | QIODevice::Text))
        f.write((QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss ")) + QStringLiteral("[Video] ")
                 + texte + QLatin1Char('\n'))
                    .toUtf8());
}

QString go(double octets)
{
    return QLocale().formattedDataSize(qint64(octets), 1);
}

} // namespace

QString journal()
{
    return localAppData() + QStringLiteral("/Pixane/installation_moteur.log");
}

QString licenceFlux()
{
    return QStringLiteral("https://huggingface.co/black-forest-labs/FLUX.1-dev/blob/main/LICENSE.md");
}

QString dossierComplement()
{
    return QDir::cleanPath(localAppData() + QStringLiteral("/Pixane/complement"));
}

QVector<Element> manquants(const QByteArray &objectInfo, const QByteArray &dossiersModeles, const QString &dossierMain,
                           QStringList *notes)
{
    const QJsonObject infos = QJsonDocument::fromJson(objectInfo).object();
    auto options = [&](const QString &noeud, const QString &entree) {
        QStringList l;
        const QJsonObject in = infos.value(noeud).toObject().value(QStringLiteral("input")).toObject();
        QJsonValue v = in.value(QStringLiteral("required")).toObject().value(entree);
        if (v.isUndefined())
            v = in.value(QStringLiteral("optional")).toObject().value(entree);
        for (const QJsonValue &x : v.toArray().at(0).toArray())
            l << QFileInfo(x.toString()).fileName();
        return l;
    };
    QHash<QString, QString> dossiers; // genre -> premier dossier (là où ComfyUI range les nouveaux)
    for (const QJsonValue &d : QJsonDocument::fromJson(dossiersModeles).array()) {
        const QJsonArray f = d.toObject().value(QStringLiteral("folders")).toArray();
        if (!f.isEmpty())
            dossiers.insert(d.toObject().value(QStringLiteral("name")).toString(), QDir::fromNativeSeparators(f.at(0).toString()));
    }
    const QString base = dossiers.contains(QStringLiteral("checkpoints"))
                             ? QFileInfo(dossiers.value(QStringLiteral("checkpoints"))).path()
                             : dossierMain + QStringLiteral("/models");
    auto vu = [&](const QString &cle) {
        if (cle == QLatin1String("fill"))
            return options(QStringLiteral("UNETLoader"), QStringLiteral("unet_name")).contains(QStringLiteral("flux1-fill-dev.safetensors"), Qt::CaseInsensitive)
                   || !options(QStringLiteral("UnetLoaderGGUF"), QStringLiteral("unet_name")).filter(QStringLiteral("fill"), Qt::CaseInsensitive).isEmpty();
        const QStringList clips = options(QStringLiteral("DualCLIPLoader"), QStringLiteral("clip_name1"))
                                  + options(QStringLiteral("DualCLIPLoader"), QStringLiteral("clip_name2"));
        if (cle == QLatin1String("t5"))
            return clips.contains(QStringLiteral("t5xxl_fp8_e4m3fn_scaled.safetensors"));
        if (cle == QLatin1String("clip"))
            return clips.contains(QStringLiteral("clip_l.safetensors"));
        if (cle == QLatin1String("vae"))
            return options(QStringLiteral("VAELoader"), QStringLiteral("vae_name")).contains(QStringLiteral("ae.safetensors"));
        if (cle == QLatin1String("vace"))
            return options(QStringLiteral("UNETLoader"), QStringLiteral("unet_name")).contains(QStringLiteral("wan2.1_vace_1.3B_fp16.safetensors"), Qt::CaseInsensitive);
        if (cle == QLatin1String("umt5"))
            return options(QStringLiteral("CLIPLoader"), QStringLiteral("clip_name")).contains(QStringLiteral("umt5_xxl_fp8_e4m3fn_scaled.safetensors"), Qt::CaseInsensitive);
        if (cle == QLatin1String("vaewan"))
            return options(QStringLiteral("VAELoader"), QStringLiteral("vae_name")).contains(QStringLiteral("wan_2.1_vae.safetensors"), Qt::CaseInsensitive);
        if (cle == QLatin1String("causvid"))
            return options(QStringLiteral("LoraLoaderModelOnly"), QStringLiteral("lora_name")).contains(QStringLiteral("Wan21_CausVid_bidirect2_T2V_1_3B_lora_rank32.safetensors"), Qt::CaseInsensitive);
        return false;
    };
    QVector<Element> liste;
    bool ggufPasCharge = false;
    for (Element e : catalogue(true)) {
        if (e.genre == QLatin1String("outil") || e.genre == QLatin1String("7z"))
            continue;
        if (e.genre == QLatin1String("zip")) {
            if (infos.contains(QStringLiteral("UnetLoaderGGUF")))
                continue;
            const QString dest = dossierMain + QStringLiteral("/custom_nodes/") + e.dest.section(QStringLiteral("custom_nodes/"), 1);
            if (QFileInfo::exists(dest)) { // déjà là, pas encore chargée : on n'y touche pas
                ggufPasCharge = true;
                continue;
            }
            e.dest = dest;
            liste << e;
            continue;
        }
        if (vu(e.cle))
            continue;
        const QString genre = e.dest.section(QLatin1Char('/'), 2, 2); // ComfyUI/models/<genre>/<fichier>
        const QString cible = dossiers.value(genre, base + QLatin1Char('/') + genre) + QLatin1Char('/') + e.fichier();
        if (QFileInfo(cible).size() == e.taille) { // là, mais pas encore vu
            if (e.cle == QLatin1String("fill"))
                ggufPasCharge = true;
            continue;
        }
        e.dest = cible;
        liste << e;
    }
    // l'extension GGUF ne sert qu'à lire Flux Fill .gguf
    if (std::none_of(liste.cbegin(), liste.cend(), [](const Element &e) { return e.cle == QLatin1String("fill"); }))
        liste.erase(std::remove_if(liste.begin(), liste.end(), [](const Element &e) { return e.cle == QLatin1String("gguf"); }),
                    liste.end());
    if (ggufPasCharge && notes)
        *notes << tr("Une partie est déjà là mais pas encore chargée par le moteur : fermez le moteur IA (ou ComfyUI) puis "
                     "rouvrez-le.");
    return liste;
}

double versionPilote()
{
    QProcess p;
    p.start(QStringLiteral("nvidia-smi"), {QStringLiteral("--query-gpu=driver_version"), QStringLiteral("--format=csv,noheader")});
    if (!p.waitForFinished(15000))
        return 0;
    return QString::fromLocal8Bit(p.readAllStandardOutput()).split(QLatin1Char('\n')).value(0).trimmed().toDouble();
}

QVector<Element> catalogue(bool piloteRecent)
{
    const QString hf = QStringLiteral("https://huggingface.co/%1/resolve/main/%2");
    const QString gh = QStringLiteral("https://github.com/%1/archive/%2.zip");
    const QString noeuds = QStringLiteral("ComfyUI/custom_nodes/"), modeles = QStringLiteral("ComfyUI/models/");
    const QString archive = piloteRecent ? QStringLiteral("ComfyUI_windows_portable_nvidia.7z")
                                         : QStringLiteral("ComfyUI_windows_portable_nvidia_cu126.7z");
    // mêmes éléments, mêmes versions et mêmes empreintes que Pixane Photo (pixane/installation_moteur.py)
    return {
        {QStringLiteral("7zr"), tr("7-Zip (pour décompresser ComfyUI)"),
         QStringLiteral("https://github.com/ip7z/7zip/releases/download/26.04/7zr.exe"), 602624,
         QStringLiteral("256feca8e274e5da655e2a284fabafd9f554365eb164862089dacd4e8276d282"), QStringLiteral("LGPL-2.1"),
         QStringLiteral("outil"), {}},
        {QStringLiteral("comfyui"), tr("ComfyUI portable 0.44 (le moteur)"),
         QStringLiteral("https://github.com/Comfy-Org/ComfyUI/releases/download/v0.44.0/") + archive,
         piloteRecent ? 2054382457 : 1945636677,
         piloteRecent ? QStringLiteral("7170c2db49c182a81adcc051e80234f99dd891656fb200737f87797876348f96")
                      : QStringLiteral("a26cf84f043b3d9fbf0d53296f57d7190482c339caf1b3b5cfda5149d454be9f"),
         QStringLiteral("GPL-3.0"), QStringLiteral("7z"), {}},
        {QStringLiteral("gguf"), tr("Extension ComfyUI-GGUF"),
         gh.arg(QStringLiteral("city96/ComfyUI-GGUF"), QStringLiteral("6ea2651e7df66d7585f6ffee804b20e92fb38b8a")), 0, {},
         QStringLiteral("Apache-2.0"), QStringLiteral("zip"), noeuds + QStringLiteral("ComfyUI-GGUF")},
        {QStringLiteral("fill"), tr("Flux Fill (redessiner ce qui est inventé)"),
         hf.arg(QStringLiteral("YarvixPA/FLUX.1-Fill-dev-gguf"), QStringLiteral("flux1-fill-dev-Q8_0.gguf")), 12727035168,
         QStringLiteral("345ffd7acf39148e391133ae2a2fa7cc3f85e8dd0dbdb4636e760c3e7fe7952d"),
         tr("FLUX.1 [dev] (non commerciale)"), QStringLiteral("modele"),
         modeles + QStringLiteral("diffusion_models/flux1-fill-dev-Q8_0.gguf")},
        {QStringLiteral("t5"), tr("Encodeur de texte T5"),
         hf.arg(QStringLiteral("comfyanonymous/flux_text_encoders"), QStringLiteral("t5xxl_fp8_e4m3fn_scaled.safetensors")),
         5157348688, QStringLiteral("a498f0485dc9536735258018417c3fd7758dc3bccc0a645feaa472b34955557a"),
         QStringLiteral("Apache-2.0"), QStringLiteral("modele"), modeles + QStringLiteral("text_encoders/t5xxl_fp8_e4m3fn_scaled.safetensors")},
        {QStringLiteral("clip"), tr("Encodeur de texte CLIP"),
         hf.arg(QStringLiteral("comfyanonymous/flux_text_encoders"), QStringLiteral("clip_l.safetensors")), 246144152,
         QStringLiteral("660c6f5b1abae9dc498ac2d21e1347d2abdb0cf6c0c0c8576cd796491d9a6cdd"), QStringLiteral("Apache-2.0"),
         QStringLiteral("modele"), modeles + QStringLiteral("text_encoders/clip_l.safetensors")},
        {QStringLiteral("vae"), tr("Décodeur d'image (VAE)"),
         hf.arg(QStringLiteral("Comfy-Org/Lumina_Image_2.0_Repackaged"), QStringLiteral("split_files/vae/ae.safetensors")),
         335304388, QStringLiteral("afc8e28272cd15db3919bacdb6918ce9c1ed22e96cb12c4d5ed0fba823529e38"),
         QStringLiteral("Apache-2.0"), QStringLiteral("modele"), modeles + QStringLiteral("vae/ae.safetensors")},
        // IA vidéo pour finir l'effacement (Wan 2.1 VACE 1.3B et son accélérateur, voir ia_video.inc) : facultatif
        {QStringLiteral("vace"), tr("Wan 2.1 VACE 1.3B (finir l'effacement sur une suite d'images)"),
         hf.arg(QStringLiteral("Comfy-Org/Wan_2.1_ComfyUI_repackaged"), QStringLiteral("split_files/diffusion_models/wan2.1_vace_1.3B_fp16.safetensors")),
         4309519800, QStringLiteral("640ccc0577e6a5d4bb15cd91b11b699ef914fc55f126c5a1c544e152130784f2"), QStringLiteral("Apache-2.0"),
         QStringLiteral("modele"), modeles + QStringLiteral("diffusion_models/wan2.1_vace_1.3B_fp16.safetensors")},
        {QStringLiteral("umt5"), tr("Encodeur de texte UMT5 (IA vidéo)"),
         hf.arg(QStringLiteral("Comfy-Org/Wan_2.1_ComfyUI_repackaged"), QStringLiteral("split_files/text_encoders/umt5_xxl_fp8_e4m3fn_scaled.safetensors")),
         6735906897, QStringLiteral("c3355d30191f1f066b26d93fba017ae9809dce6c627dda5f6a66eaa651204f68"), QStringLiteral("Apache-2.0"),
         QStringLiteral("modele"), modeles + QStringLiteral("text_encoders/umt5_xxl_fp8_e4m3fn_scaled.safetensors")},
        {QStringLiteral("vaewan"), tr("Décodeur vidéo Wan (VAE)"),
         hf.arg(QStringLiteral("Comfy-Org/Wan_2.1_ComfyUI_repackaged"), QStringLiteral("split_files/vae/wan_2.1_vae.safetensors")),
         253815318, QStringLiteral("2fc39d31359a4b0a64f55876d8ff7fa8d780956ae2cb13463b0223e15148976b"), QStringLiteral("Apache-2.0"),
         QStringLiteral("modele"), modeles + QStringLiteral("vae/wan_2.1_vae.safetensors")},
        {QStringLiteral("causvid"), tr("Accélérateur CausVid (IA vidéo environ 4 fois plus rapide)"),
         hf.arg(QStringLiteral("Kijai/WanVideo_comfy"), QStringLiteral("Wan21_CausVid_bidirect2_T2V_1_3B_lora_rank32.safetensors")),
         91233416, QStringLiteral("8e5331e780ffb16520bf1ff7ba90188ebd271a4698e5be8e618800e809cca704"),
         tr("CC BY-NC-SA 4.0 (non commerciale)"), QStringLiteral("modele"),
         modeles + QStringLiteral("loras/Wan21_CausVid_bidirect2_T2V_1_3B_lora_rank32.safetensors")},
    };
}

bool elementVideo(const Element &e)
{
    return e.cle == QLatin1String("vace") || e.cle == QLatin1String("umt5") || e.cle == QLatin1String("vaewan")
           || e.cle == QLatin1String("causvid");
}

QString dossierDefaut()
{
    return QDir::cleanPath(localAppData() + QStringLiteral("/Pixane/moteur"));
}

QString dossierChoisi()
{
    const QString d = reglagesPhoto().value(QStringLiteral("moteur_dossier")).toString();
    return d.isEmpty() ? dossierDefaut() : QDir::cleanPath(QDir::fromNativeSeparators(d));
}

QString racine(const QString &dossier)
{
    return dossier + QLatin1Char('/') + PORTABLE;
}

bool present(const QString &dossier, const Element &e)
{
    const QString r = racine(dossier);
    if (e.genre == QLatin1String("7z"))
        return QFileInfo::exists(r + QStringLiteral("/ComfyUI/main.py"));
    if (e.genre == QLatin1String("zip"))
        return QFileInfo::exists(r + QLatin1Char('/') + e.dest + QStringLiteral("/__init__.py"));
    if (e.genre == QLatin1String("modele")) {
        const QFileInfo f(r + QLatin1Char('/') + e.dest);
        return f.isFile() && f.size() == e.taille;
    }
    return true; // outil : seulement le temps de l'installation
}

qint64 tailleRestante(const QString &dossier, const QVector<Element> &elements)
{
    qint64 total = 0;
    for (const Element &e : elements) {
        if (e.genre == QLatin1String("outil") || present(dossier, e))
            continue;
        if (e.genre == QLatin1String("modele")) {
            const QFileInfo part(racine(dossier) + QLatin1Char('/') + e.dest + QStringLiteral(".part"));
            total += e.taille - (part.isFile() ? part.size() : 0);
        } else if (e.genre == QLatin1String("7z")) {
            total += e.taille + MARGE_EXTRACTION;
        } else {
            total += 2 * 1024 * 1024;
        }
    }
    return std::max<qint64>(0, total);
}

// ---------------------------------------------------------------------------------------------------------------

Installation::Installation(const QString &dossier, const QVector<Element> &elements, bool complement, const QString &python,
                           QObject *parent)
    : QObject(parent)
    , m_dossier(QDir::cleanPath(dossier))
    , m_elements(elements)
    , m_complement(complement)
    , m_python(python)
{
    for (const Element &e : elements)
        m_total += e.taille ? e.taille : 2 * 1024 * 1024;
}

Installation::~Installation()
{
    m_arret = true;
    if (m_fil) {
        m_fil->wait();
        delete m_fil;
    }
}

QString Installation::chemin(const Element &e) const
{
    return QDir::isAbsolutePath(e.dest) ? e.dest : racine(m_dossier) + QLatin1Char('/') + e.dest;
}

bool Installation::enCours() const
{
    return m_fil && m_fil->isRunning();
}

void Installation::lancer()
{
    if (enCours())
        return;
    delete m_fil;
    m_arret = false;
    m_fil = QThread::create([this] { travail(); });
    m_fil->start();
}

void Installation::travail()
{
    m_recu = 0;
    m_fait = 0;
    noter(QStringLiteral("début, dossier %1, %2 éléments").arg(QDir::toNativeSeparators(m_dossier)).arg(m_elements.size()));
    try {
        if (!QDir().mkpath(m_dossier))
            throw Erreur(tr("impossible de créer le dossier %1").arg(QDir::toNativeSeparators(m_dossier)));
        const QString marque = m_dossier + QLatin1Char('/') + MARQUE;
        if (!m_complement && !QFileInfo::exists(marque)) {
            QFile f(marque);
            if (f.open(QIODevice::WriteOnly))
                f.write(QJsonDocument(QJsonObject{{QStringLiteral("commence_le"),
                                                   QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))},
                                                  {QStringLiteral("contenu"), QJsonArray{PORTABLE, QStringLiteral("telechargements")}}})
                            .toJson());
        }
        if (!m_complement)
            reglagesPhoto().setValue(QStringLiteral("moteur_dossier"), QDir::toNativeSeparators(m_dossier));
        const QString telechargements = m_complement ? m_dossier : m_dossier + QStringLiteral("/telechargements");
        QDir().mkpath(telechargements);
        const QString r = racine(m_dossier);
        {
            QFile f(r + QLatin1Char('/') + INFOS);
            if (!m_complement && f.open(QIODevice::ReadOnly))
                m_versions = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("versions")).toObject().toVariantMap();
        }
        QString outil;
        const Element *outilE = nullptr;
        for (const Element &e : std::as_const(m_elements)) {
            if (m_arret)
                throw Arrete();
            m_base = m_fait;
            const bool deja = e.genre != QLatin1String("outil") && !m_complement && present(m_dossier, e);
            if (e.genre == QLatin1String("outil")) {
                outil = telechargements + QLatin1Char('/') + e.fichier(); // téléchargé seulement s'il sert
                outilE = &e;
                emit etat(e.cle, tr("si besoin"));
            } else if (deja) {
                emit etat(e.cle, tr("déjà là"));
            } else if (e.genre == QLatin1String("7z")) {
                if (outilE && QFileInfo(outil).size() != outilE->taille)
                    telecharger(*outilE, outil);
                const QString archive = telechargements + QLatin1Char('/') + e.fichier();
                if (QFileInfo(archive).size() != e.taille)
                    telecharger(e, archive);
                emit etat(e.cle, tr("décompression… (quelques minutes)"));
                lancerOutil(e.cle, outil,
                            {QStringLiteral("x"), QDir::toNativeSeparators(archive),
                             QStringLiteral("-o") + QDir::toNativeSeparators(m_dossier), QStringLiteral("-y"),
                             QStringLiteral("-bso0"), QStringLiteral("-bsp0")},
                            tr("la décompression de ComfyUI a échoué"));
                if (!present(m_dossier, e))
                    throw Erreur(tr("la décompression de ComfyUI a échoué"));
                QFile::remove(archive);
                emit etat(e.cle, tr("prêt"));
            } else if (e.genre == QLatin1String("zip")) {
                const QString archive = telechargements + QLatin1Char('/') + e.cle + QStringLiteral(".zip");
                QFile::remove(archive + QStringLiteral(".part"));
                telecharger(e, archive);
                const QString dest = chemin(e);
                QDir().mkpath(dest);
                // tar de Windows (10 et 11) sait lire les .zip ; le dossier « dépôt-commit » du haut est enlevé
                lancerOutil(e.cle, QDir::fromNativeSeparators(qEnvironmentVariable("SystemRoot")) + QStringLiteral("/System32/tar.exe"),
                            {QStringLiteral("-xf"), QDir::toNativeSeparators(archive), QStringLiteral("-C"),
                             QDir::toNativeSeparators(dest), QStringLiteral("--strip-components=1")},
                            tr("la décompression de %1 a échoué").arg(e.nom));
                if (!QFileInfo::exists(dest + QStringLiteral("/__init__.py")))
                    throw Erreur(tr("la décompression de %1 a échoué").arg(e.nom));
                QFile::remove(archive);
                emit etat(e.cle, tr("prêt"));
            } else {
                telecharger(e, chemin(e));
            }
            if (e.cle == QLatin1String("gguf") && (!deja || m_versions.value(QStringLiteral("_pip")).toString() != GGUF_PIP)) {
                emit etat(e.cle, tr("installation de la bibliothèque gguf…"));
                lancerOutil(e.cle, m_python.isEmpty() ? r + QStringLiteral("/python_embeded/python.exe") : m_python,
                            {QStringLiteral("-s"), QStringLiteral("-m"), QStringLiteral("pip"), QStringLiteral("install"),
                             QStringLiteral("--disable-pip-version-check"), GGUF_PIP},
                            tr("l'installation de la bibliothèque gguf a échoué"));
                m_versions.insert(QStringLiteral("_pip"), GGUF_PIP);
                emit etat(e.cle, tr("prêt"));
            }
            if (e.genre != QLatin1String("outil") && !deja && !m_complement) {
                m_versions.insert(e.cle, QVariantMap{{QStringLiteral("url"), e.url},
                                                     {QStringLiteral("sha256"), e.sha256.isEmpty() ? QVariant() : QVariant(e.sha256)},
                                                     {QStringLiteral("dest"), e.dest}});
                ecrireInfos(r); // retenu au fur et à mesure
            }
            m_fait = m_base + (e.taille ? e.taille : 2 * 1024 * 1024);
            emit progres(m_fait, m_total, 0);
        }
        QDir(telechargements).removeRecursively();
        if (m_complement) {
            noter(QStringLiteral("complément terminé"));
            emit fini(true, tr("Ce qui manquait est installé."));
            return;
        }
        ecrireInfos(r);
        reglagesPhoto().setValue(QStringLiteral("comfyui_dir"), QDir::toNativeSeparators(r));
        noter(QStringLiteral("terminé"));
        emit fini(true, tr("Le moteur IA est installé. Pixane Video et Pixane Photo le trouveront tout seuls."));
    } catch (const Arrete &) {
        noter(QStringLiteral("arrêté par l'utilisateur"));
        emit fini(false, tr("Arrêté. Relancez l'installation plus tard : elle reprendra où elle s'est arrêtée."));
    } catch (const Erreur &e) {
        noter(QStringLiteral("échec : ") + e.texte);
        emit fini(false, tr("L'installation s'est arrêtée : %1\n\nRelancez-la plus tard : elle reprendra où elle s'est arrêtée. "
                            "Détails : %2")
                             .arg(e.texte, QDir::toNativeSeparators(journal())));
    } catch (const std::exception &e) {
        noter(QStringLiteral("échec : ") + QString::fromLocal8Bit(e.what()));
        emit fini(false, tr("L'installation s'est arrêtée : %1").arg(QString::fromLocal8Bit(e.what())));
    }
}

void Installation::ecrireInfos(const QString &r)
{
    if (!QFileInfo(r).isDir())
        return;
    QFile f(r + QLatin1Char('/') + INFOS);
    // garder ce que Pixane Photo a noté (ses propres éléments)
    QJsonObject ancien;
    if (f.open(QIODevice::ReadOnly)) {
        ancien = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
    }
    QVariantMap versions = ancien.value(QStringLiteral("versions")).toObject().toVariantMap();
    for (auto it = m_versions.cbegin(); it != m_versions.cend(); ++it)
        versions.insert(it.key(), it.value());
    QJsonArray cles;
    for (auto it = versions.cbegin(); it != versions.cend(); ++it)
        if (!it.key().startsWith(QLatin1Char('_')))
            cles.append(it.key());
    ancien.insert(QStringLiteral("installe_le"), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
    ancien.insert(QStringLiteral("elements"), cles);
    ancien.insert(QStringLiteral("versions"), QJsonObject::fromVariantMap(versions));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(ancien).toJson());
}

void Installation::lancerOutil(const QString &cle, const QString &programme, const QStringList &args, const QString &erreur)
{
    Q_UNUSED(cle)
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) { a->flags |= 0x08000000; }); // sans fenêtre
    p.start(programme, args);
    if (!p.waitForStarted(30000))
        throw Erreur(erreur + QStringLiteral(" (") + QFileInfo(programme).fileName() + QStringLiteral(")"));
    while (!p.waitForFinished(500))
        if (m_arret) {
            p.kill();
            p.waitForFinished(5000);
            throw Arrete();
        }
    const QByteArray sortie = p.readAll();
    noter(QStringLiteral("%1 : code %2\n%3").arg(QFileInfo(programme).fileName()).arg(p.exitCode()).arg(QString::fromLocal8Bit(sortie.right(1500))));
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0)
        throw Erreur(erreur);
}

void Installation::telecharger(const Element &e, const QString &cible)
{
    QDir().mkpath(QFileInfo(cible).path());
    const QString part = cible + QStringLiteral(".part");
    constexpr int ESSAIS = 5;
    for (int essai = 0;; ++essai) {
        try {
            telechargerUneFois(e, part);
            break;
        } catch (const Erreur &x) {
            if (m_arret)
                throw Arrete();
            if (essai == ESSAIS - 1 || x.texte.startsWith(QLatin1String("HTTP 40")))
                throw;
            noter(QStringLiteral("%1 : coupure (%2), nouvel essai").arg(e.cle, x.texte));
            emit etat(e.cle, tr("coupure, nouvel essai…"));
            for (int i = 0; i < 50 * (essai + 1) && !m_arret; ++i)
                QThread::msleep(100);
        }
    }
    if (!e.sha256.isEmpty()) {
        emit etat(e.cle, tr("vérification…"));
        QFile f(part);
        if (!f.open(QIODevice::ReadOnly))
            throw Erreur(tr("impossible de lire %1").arg(QDir::toNativeSeparators(part)));
        QCryptographicHash h(QCryptographicHash::Sha256);
        while (!f.atEnd()) {
            if (m_arret)
                throw Arrete();
            h.addData(f.read(8 * 1024 * 1024));
        }
        f.close();
        if (QString::fromLatin1(h.result().toHex()) != e.sha256) {
            QFile::remove(part);
            throw Erreur(tr("le fichier %1 est abîmé (empreinte différente) ; il sera retéléchargé").arg(e.fichier()));
        }
    }
    QFile::remove(cible);
    if (!QFile::rename(part, cible))
        throw Erreur(tr("impossible d'écrire %1").arg(QDir::toNativeSeparators(cible)));
    emit etat(e.cle, tr("prêt"));
    noter(QStringLiteral("%1 : téléchargé (%2)").arg(e.cle, QDir::toNativeSeparators(cible)));
}

void Installation::telechargerUneFois(const Element &e, const QString &part)
{
    qint64 deja = QFileInfo(part).isFile() ? QFileInfo(part).size() : 0;
    if (e.taille && deja > e.taille) {
        QFile::remove(part);
        deja = 0;
    }
    if (e.taille && deja == e.taille)
        return;
    if (!e.taille) // archive GitHub : pas de reprise
        deja = 0;
    QNetworkAccessManager reseau;
    QNetworkRequest q{QUrl(e.url)};
    q.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    q.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Pixane"));
    q.setTransferTimeout(60000); // une minute sans rien recevoir : coupure
    if (deja)
        q.setRawHeader("Range", "bytes=" + QByteArray::number(deja) + '-');
    QFile f(part);
    bool ouvert = false;
    QString probleme;
    QElapsedTimer dernier;
    dernier.start();
    QElapsedTimer vitesse;
    vitesse.start();
    QNetworkReply *rep = reseau.get(q);
    QEventLoop boucle;
    qint64 recu = deja;
    QObject::connect(rep, &QNetworkReply::readyRead, &boucle, [&] {
        if (m_arret) {
            rep->abort();
            return;
        }
        if (!ouvert) {
            const int code = rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (deja && code != 206) { // le serveur ne reprend pas : on recommence
                deja = 0;
                recu = 0;
            }
            if (!f.open(deja ? QIODevice::Append : QIODevice::WriteOnly | QIODevice::Truncate)) {
                probleme = tr("impossible d'écrire %1").arg(QDir::toNativeSeparators(part));
                rep->abort();
                return;
            }
            ouvert = true;
        }
        const QByteArray bloc = rep->readAll();
        if (f.write(bloc) != bloc.size()) {
            probleme = tr("disque plein ?");
            rep->abort();
            return;
        }
        recu += bloc.size();
        m_recu += bloc.size();
        if (dernier.elapsed() > 300) {
            dernier.restart();
            m_fait = m_base + recu;
            const double duree = vitesse.elapsed() / 1000.0;
            emit progres(m_fait, m_total, duree > 2 ? (recu - deja) / duree : 0);
            emit etat(e.cle, e.taille ? QStringLiteral("%1 %").arg(recu * 100 / e.taille) : go(recu));
        }
    });
    QObject::connect(rep, &QNetworkReply::finished, &boucle, &QEventLoop::quit);
    QTimer guet; // « Arrêter » même quand rien n'arrive
    QObject::connect(&guet, &QTimer::timeout, &boucle, [&] {
        if (m_arret)
            rep->abort();
    });
    guet.start(200);
    boucle.exec();
    guet.stop();
    const int code = rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto erreur = rep->error();
    const QString texte = rep->errorString();
    if (ouvert) {
        const QByteArray reste = rep->readAll();
        f.write(reste);
        f.close();
    }
    rep->deleteLater();
    if (m_arret)
        throw Arrete();
    if (!probleme.isEmpty())
        throw Erreur(probleme);
    if (code >= 400)
        throw Erreur(QStringLiteral("HTTP %1").arg(code));
    if (erreur != QNetworkReply::NoError)
        throw Erreur(texte);
    if (e.taille && QFileInfo(part).size() != e.taille)
        throw Erreur(tr("téléchargement incomplet"));
}

} // namespace installmoteur
