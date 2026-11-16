#include "exportation.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace exportation {

namespace {

int pair(double v)
{
    const int n = int(std::lround(v));
    return n - n % 2; // les codecs veulent des tailles paires
}

QString tr(const char *t)
{
    return QCoreApplication::translate("exportation", t);
}

} // namespace

QVector<Prereglage> prereglages()
{
    // son AAC (encodeur de FFmpeg, LGPL) dans les MP4 ; H.264 / H.265 par la carte NVIDIA, sinon OpenH264 (BSD)
    const QStringList mp4 = {"f=mp4", "movflags=+faststart", "acodec=aac"};
    const QStringList h264nv = {"vcodec=h264_nvenc", "preset=p5", "tune=hq", "rc=vbr", "vb=0", "profile=high"};
    const QStringList h265nv = {"vcodec=hevc_nvenc", "preset=p5", "tune=hq", "rc=vbr", "vb=0", "vtag=hvc1"};
    const QStringList h264cpu = {"vcodec=libopenh264", "allow_skip_frames=0", "profile=high"};
    QVector<Prereglage> l;
    l << Prereglage{"youtube", tr("YouTube"),
                    tr("MP4 · H.264 haute qualité · son AAC 320 kb/s. Pour YouTube, Vimeo, Facebook."), "mp4",
                    false, mp4 + h264nv + QStringList{"cq=19", "ab=320k"},
                    mp4 + h264cpu + QStringList{"vb=16M", "ab=320k"}};
    l << Prereglage{"vertical", tr("Instagram / TikTok (vertical)"),
                    tr("MP4 · image en hauteur 1080 × 1920 · H.264 · son AAC. Pour les Reels, TikTok, "
                          "les Shorts. Un montage en largeur reçoit des bandes noires."),
                    "mp4", true, mp4 + h264nv + QStringList{"cq=21", "ab=192k"},
                    mp4 + h264cpu + QStringList{"vb=10M", "ab=192k"}};
    l << Prereglage{"famille", tr("Famille (fichier léger)"),
                    tr("MP4 · H.265 (fichier environ deux fois plus petit) · son AAC. Pour garder ou partager "
                          "ses vidéos. Sans carte NVIDIA : H.264."),
                    "mp4", false, mp4 + h265nv + QStringList{"cq=26", "ab=160k"},
                    mp4 + h264cpu + QStringList{"vb=6M", "ab=160k"}};
    l << Prereglage{"archive", tr("Archive (très haute qualité)"),
                    tr("MKV · H.265 très haute qualité · son FLAC sans perte. Gros fichier, pour garder un "
                          "original. Sans carte NVIDIA : H.264."),
                    "mkv", false,
                    {"f=matroska", "vcodec=hevc_nvenc", "preset=p7", "tune=hq", "rc=vbr", "vb=0", "cq=16",
                     "acodec=flac"},
                    {"f=matroska", "vcodec=libopenh264", "allow_skip_frames=0", "profile=high", "vb=40M",
                     "acodec=flac"}};
    l << Prereglage{"webm", tr("Web ouvert (WebM)"),
                    tr("WebM · VP9 · son Opus. Format libre pour les sites web. Calcul par le processeur, "
                          "plus lent."),
                    "webm", false,
                    {"f=webm", "vcodec=libvpx-vp9", "crf=31", "vb=0", "deadline=good", "cpu-used=3", "row-mt=1",
                     "acodec=libopus", "ab=160k"},
                    {}};
    l << Prereglage{"av1", tr("AV1 (MKV)"),
                    tr("MKV · AV1 (SVT-AV1) · son Opus. Très bonne compression. Calcul par le processeur "
                          "(les cartes NVIDIA d'avant la série RTX 40 ne savent pas encoder l'AV1)."),
                    "mkv", false,
                    {"f=matroska", "vcodec=libsvtav1", "crf=32", "preset=8", "acodec=libopus", "ab=160k"}, {}};
    return l;
}

Prereglage prereglage(const QString &cle)
{
    const auto l = prereglages();
    for (const auto &p : l)
        if (p.cle == cle)
            return p;
    return l.first();
}

QVector<int> tailles()
{
    return {0, 2160, 1440, 1080, 720};
}

QSize tailleExport(QSize montage, double rapport, int cote, bool vertical)
{
    if (vertical) {
        const int c = cote > 0 ? cote : 1080;
        return {pair(c), pair(c * 16.0 / 9.0)};
    }
    if (cote <= 0 || rapport <= 0)
        return montage;
    if (rapport >= 1)
        return {pair(cote * rapport), pair(cote)};
    return {pair(cote), pair(cote / rapport)};
}

QString programme()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe");
}

bool nvencDisponible()
{
    static int resultat = -1;
    if (resultat >= 0)
        return resultat == 1;
    resultat = 0;
    // petit essai : une seconde d'image noire encodée par la carte
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString montage = dossier + QStringLiteral("/pixane-essai-nvenc.mlt");
    const QString sortie = dossier + QStringLiteral("/pixane-essai-nvenc.mp4");
    QFile f(montage);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(R"(<?xml version="1.0" encoding="utf-8"?>
<mlt><profile width="640" height="360" progressive="1" sample_aspect_num="1" sample_aspect_den="1"
 display_aspect_num="16" display_aspect_den="9" frame_rate_num="25" frame_rate_den="1" colorspace="709"/>
<producer id="noir" in="0" out="24"><property name="mlt_service">color</property>
<property name="resource">black</property></producer></mlt>
)");
    f.close();
    QProcess p;
    p.start(programme(), {montage, sortie, "f=mp4", "vcodec=h264_nvenc", "an=1"});
    if (p.waitForFinished(15000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0)
        resultat = 1;
    else if (p.state() != QProcess::NotRunning)
        p.kill();
    QFile::remove(montage);
    QFile::remove(sortie);
    return resultat == 1;
}

bool adapterTaille(const QString &cheminMontage, QSize taille)
{
    QFile f(cheminMontage);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    static const QRegularExpression balise(QStringLiteral("<profile\\b[^>]*>"));
    const auto m = balise.match(xml);
    if (!m.hasMatch())
        return false;
    QString profil = m.captured(0);
    auto regler = [&profil](const char *nom, int valeur) {
        const QRegularExpression attr(QStringLiteral("\\b%1=\"[^\"]*\"").arg(QLatin1String(nom)));
        const QString nouveau = QStringLiteral("%1=\"%2\"").arg(QLatin1String(nom)).arg(valeur);
        if (profil.contains(attr))
            profil.replace(attr, nouveau);
        else
            profil.insert(8, nouveau + QLatin1Char(' ')); // après « <profile »
    };
    regler("width", taille.width());
    regler("height", taille.height());
    regler("sample_aspect_num", 1);
    regler("sample_aspect_den", 1);
    regler("display_aspect_num", taille.width());
    regler("display_aspect_den", taille.height());
    xml.replace(m.capturedStart(0), m.capturedLength(0), profil);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(xml.toUtf8());
    return true;
}

} // namespace exportation

// ---------------------------------------------------------------------------------------------------------------

FileExport::FileExport(QObject *parent)
    : QObject(parent)
{
    m_horloge.start();
}

FileExport::~FileExport()
{
    toutArreter();
}

int FileExport::ajouter(const QString &fichier, const QString &montage, const QStringList &proprietes,
                        const QString &prereglage)
{
    Tache t;
    t.id = m_prochainId++;
    t.fichier = fichier;
    t.montage = montage;
    t.proprietes = proprietes;
    t.prereglage = prereglage;
    m_taches << t;
    emit tacheAjoutee(t.id);
    if (!m_enCours)
        suivante();
    return t.id;
}

FileExport::Tache *FileExport::trouver(int id)
{
    for (auto &t : m_taches)
        if (t.id == id)
            return &t;
    return nullptr;
}

const FileExport::Tache *FileExport::tache(int id) const
{
    for (const auto &t : m_taches)
        if (t.id == id)
            return &t;
    return nullptr;
}

bool FileExport::occupe() const
{
    for (const auto &t : m_taches)
        if (t.etat == Etat::Attente || t.etat == Etat::EnCours)
            return true;
    return false;
}

void FileExport::suivante()
{
    Tache *t = nullptr;
    for (auto &x : m_taches)
        if (x.etat == Etat::Attente) {
            t = &x;
            break;
        }
    if (!t)
        return;
    m_enCours = t->id;
    m_journal.clear();
    t->etat = Etat::EnCours;
    t->debutMs = m_horloge.elapsed();
    QDir().mkpath(QFileInfo(t->fichier).absolutePath());

    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::SeparateChannels);
#ifdef Q_OS_WIN
    // priorité un peu basse : le montage reste fluide pendant l'export
    m_processus->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW;
    });
#endif
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &FileExport::lireSortie);
    connect(m_processus, &QProcess::readyReadStandardError, this, [this] {
        m_journal += QString::fromUtf8(m_processus->readAllStandardError());
        if (m_journal.size() > 20000)
            m_journal = m_journal.right(10000);
    });
    connect(m_processus, &QProcess::finished, this, [this](int code, QProcess::ExitStatus statut) {
        termine(statut == QProcess::NormalExit ? code : -1);
    });
    connect(m_processus, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            m_journal = tr("Le programme d'exportation (pixane-export.exe) est introuvable.");
            termine(-1);
        }
    });
    m_processus->start(exportation::programme(), QStringList{t->montage, t->fichier} + t->proprietes);
    emit tacheChangee(t->id);
}

void FileExport::lireSortie()
{
    Tache *t = trouver(m_enCours);
    if (!t || !m_processus)
        return;
    while (m_processus->canReadLine()) {
        const QString ligne = QString::fromUtf8(m_processus->readLine()).trimmed();
        const QStringList mots = ligne.split(QLatin1Char(' '));
        if (mots.size() == 3 && mots[0] == QLatin1String("progression")) {
            t->image = mots[1].toInt();
            t->total = mots[2].toInt();
        }
    }
    emit tacheChangee(t->id);
}

void FileExport::termine(int code)
{
    if (!m_processus)
        return;
    lireSortie();
    QProcess *p = m_processus;
    m_processus = nullptr;
    p->deleteLater();
    Tache *t = trouver(m_enCours);
    m_enCours = 0;
    if (t) {
        QFile::remove(t->montage);
        t->dureeMs = m_horloge.elapsed() - t->debutMs;
        if (t->etat == Etat::Annule) {
            QFile::remove(t->fichier); // fichier commencé : inutilisable
        } else if (code == 0) {
            t->etat = Etat::Fini;
            t->image = t->total;
        } else {
            t->etat = Etat::Erreur;
            QStringList lignes = m_journal.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            while (lignes.size() > 6)
                lignes.removeFirst();
            t->erreur = lignes.join(QLatin1Char('\n')).trimmed();
            QFile::remove(t->fichier);
        }
        emit tacheChangee(t->id);
    }
    suivante();
}

void FileExport::annuler(int id)
{
    Tache *t = trouver(id);
    if (!t)
        return;
    if (t->etat == Etat::Attente) {
        t->etat = Etat::Annule;
        QFile::remove(t->montage);
        emit tacheChangee(id);
    } else if (t->etat == Etat::EnCours && m_processus) {
        t->etat = Etat::Annule;
        m_processus->kill(); // termine() suivra
    }
}

void FileExport::retirer(int id)
{
    for (int i = 0; i < m_taches.size(); ++i)
        if (m_taches[i].id == id) {
            if (m_taches[i].etat == Etat::EnCours || m_taches[i].etat == Etat::Attente)
                return;
            m_taches.removeAt(i);
            emit tacheRetiree(id);
            return;
        }
}

void FileExport::toutArreter()
{
    for (auto &t : m_taches)
        if (t.etat == Etat::Attente) {
            t.etat = Etat::Annule;
            QFile::remove(t.montage);
        }
    if (m_processus) {
        if (Tache *t = trouver(m_enCours))
            t->etat = Etat::Annule;
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        if (Tache *t = trouver(m_enCours)) {
            QFile::remove(t->montage);
            QFile::remove(t->fichier);
        }
        delete m_processus;
        m_processus = nullptr;
        m_enCours = 0;
    }
}

QString FileExport::tempsRestant(const Tache &t) const
{
    if (t.etat != Etat::EnCours || t.image < 10 || t.total <= 0)
        return {};
    const qint64 ecoule = m_horloge.elapsed() - t.debutMs;
    const qint64 reste = ecoule * (t.total - t.image) / t.image / 1000; // secondes
    if (reste >= 3600)
        return tr("environ %1 h %2 min").arg(reste / 3600).arg((reste % 3600) / 60, 2, 10, QLatin1Char('0'));
    if (reste >= 60)
        return tr("environ %1 min %2 s").arg(reste / 60).arg(reste % 60, 2, 10, QLatin1Char('0'));
    return tr("environ %1 s").arg(std::max<qint64>(1, reste));
}
