#include "exportation.h"
#include "modeles_ia.h"
#include "hdr.h"
#include "dossiers.h"
#include "fichiers_tenus.h"
#include "moteur.h"
#include "projets_motion.h"
#include <QDateTime>
#include "journal_bord.h"

#include <QApplication>
#include <QPointer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSettings>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QXmlStreamReader>
#include <QStandardPaths>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/pixdesc.h>
}

#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace exportation {

namespace {

int pair(double v)
{
    const int n = int(std::lround(v));
    return std::max(2, n - n % 2); // les codecs veulent des tailles paires
}

QString tr(const char *t)
{
    return QCoreApplication::translate("exportation", t);
}

// premier essai d'un encodeur : une seconde d'image noire ; résultat retenu
bool essaiEncodeur(const char *codec, const QStringList &plus = {})
{
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString montage = dossier + QStringLiteral("/pixane-essai-%1.mlt").arg(QLatin1String(codec));
    const QString sortie = dossier + QStringLiteral("/pixane-essai-%1.mp4").arg(QLatin1String(codec));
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
    bool ok = false;
    QProcess p;
    // essai d'un encodeur : un échec (plantage compris) est normal quand la carte ne l'a pas : pas dans le journal
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("PIXANE_SANS_JOURNAL"), QStringLiteral("1"));
    p.setProcessEnvironment(env);
    p.start(programme(), QStringList{montage, sortie, "f=mp4", QStringLiteral("vcodec=%1").arg(QLatin1String(codec)), "an=1"} + plus);
    if (p.waitForFinished(15000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0)
        ok = true;
    else if (p.state() != QProcess::NotRunning)
        p.kill();
    QFile::remove(montage);
    QFile::remove(sortie);
    return ok;
}

// qualité 0..100 -> valeur des encodeurs (plus petit = meilleur)
int cq(int q) { return int(std::lround(35 - q * 0.2)); }         // NVENC, Quick Sync : 35 à 15
int crf(int q) { return int(std::lround(50 - q * 0.3)); }        // AV1, VP9 : 50 à 20

// bits par point d'image (H.264) pour une qualité donnée ; les autres codecs compressent mieux
double bitsParPoint(const Reglages &r)
{
    const double q = std::clamp(r.qualite, 0, 100) / 100.0;
    double b = 0.03 + 0.32 * std::pow(q, 1.5);
    const QString v = videoUtilisee(r);
    if (v == QLatin1String("h265") || v == QLatin1String("vp9"))
        b *= 0.6;
    else if (v == QLatin1String("av1"))
        b *= 0.5;
    return b;
}

} // namespace

QJsonObject Reglages::json() const
{
    return {{"format", format},       {"video", video},         {"materiel", materiel}, {"qualite", qualite},
            {"debit", debit},         {"plafond", plafond},     {"compression", compression}, {"variante", variante},   {"son", son},           {"debitSon", debitSon},
            {"frequence", frequence}, {"canaux", canaux}, {"surround", surround}, {"arriere", arriere}, {"pistes", pistes},       {"sonie", sonie},       {"lumiere", lumiere},   {"dixBits", dixBits},   {"cote", cote},         {"largeur", perso.width()},
            {"hauteur", perso.height()}, {"logo", logo}, {"logoX", logoX}, {"logoY", logoY}, {"logoL", logoL},
            {"logoOpacite", logoOpacite}, {"logoFondu", logoFondu}};
}

Reglages Reglages::depuis(const QJsonObject &o)
{
    Reglages r;
    r.format = o.value("format").toString(r.format);
    r.video = o.value("video").toString(r.video);
    r.materiel = o.value("materiel").toString(r.materiel);
    r.qualite = std::clamp(o.value("qualite").toInt(r.qualite), 0, 100);
    r.debit = std::clamp(o.value("debit").toDouble(0), 0.0, 1000.0);
    r.plafond = r.debit > 0 && o.value("plafond").toBool(false);
    r.compression = std::clamp(o.value("compression").toInt(0), 0, 2);
    r.variante = std::clamp(o.value("variante").toInt(r.variante), 0, 4);
    r.son = o.value("son").toString(r.son);
    r.debitSon = std::clamp(o.value("debitSon").toInt(r.debitSon), 32, 1536);
    r.frequence = o.value("frequence").toInt(r.frequence) == 44100 ? 44100 : 48000;
    r.canaux = o.value("canaux").toInt(2);
    r.sonie = o.value("sonie").toInt(-14);
    if (r.sonie != 0 && r.sonie != -16 && r.sonie != -23)
        r.sonie = -14;
    r.lumiere = o.value("lumiere").toString();
    if (r.lumiere != QLatin1String("pq") && r.lumiere != QLatin1String("hlg"))
        r.lumiere.clear();
    if (r.video != QLatin1String("h265") && r.video != QLatin1String("av1"))
        r.lumiere.clear();
    r.dixBits = o.value("dixBits").toBool(false) && (r.video == QLatin1String("h265") || r.video == QLatin1String("av1"));
    r.cote = o.value("cote").toInt(0);
    r.logo = o.value("logo").toString();
    r.logoL = std::clamp(o.value("logoL").toDouble(r.logoL), 0.01, 1.0);
    r.logoX = std::clamp(o.value("logoX").toDouble(r.logoX), -0.5, 1.0);
    r.logoY = std::clamp(o.value("logoY").toDouble(r.logoY), -0.5, 1.0);
    r.logoOpacite = std::clamp(o.value("logoOpacite").toInt(r.logoOpacite), 0, 100);
    r.logoFondu = std::clamp(o.value("logoFondu").toDouble(r.logoFondu), 0.0, 10.0);
    r.perso = QSize(pair(std::clamp(o.value("largeur").toInt(1920), 16, 8192)),
                    pair(std::clamp(o.value("hauteur").toInt(1080), 16, 8192)));
    // format inconnu ou codec impossible dans ce format : les choix conseillés
    const Format f = exportation::format(r.format);
    r.format = f.cle;
    if (f.videos.isEmpty())
        r.video.clear();
    else if (!f.videos.contains(r.video))
        r.video = f.videos.first();
    // « copie » : seulement avec une image (le fichier d'origine existe déjà, sinon)
    if (!r.son.isEmpty() && !f.sons.contains(r.son)
        && !(r.son == QLatin1String("copie") && !f.videos.isEmpty() && !f.sons.isEmpty()))
        r.son = f.sons.value(0);
    if (f.videos.isEmpty() && r.son.isEmpty())
        r.son = f.sons.value(0);
    if (r.canaux != 1 && !(r.canaux == 6 && accepte51(r.son)))
        r.canaux = 2;
    r.arriere = std::clamp(o.value("arriere").toInt(r.arriere), 0, 100);
    r.pistes = o.value("pistes").toString(r.pistes);
    if (r.pistes != QLatin1String("20") && r.pistes != QLatin1String("seul"))
        r.pistes = QStringLiteral("51");
    r.surround = o.value("surround").toString();
    if (r.canaux != 6 || f.videos.isEmpty() || (r.surround != QLatin1String("simple") && r.surround != QLatin1String("ia")))
        r.surround.clear();
    if (r.surround.isEmpty()) { // sans effet : les valeurs d'origine (comparaison avec les préréglages)
        r.arriere = 60;
        r.pistes = QStringLiteral("51");
    }
    // débit : le plus proche de ceux que ce codec accepte
    if (sonCompresse(r.son)) {
        const auto l = debitsSon(r.son, r.canaux);
        int proche = l.first();
        for (int d : l)
            if (std::abs(d - r.debitSon) < std::abs(proche - r.debitSon))
                proche = d;
        r.debitSon = proche;
    }
    return r;
}

QVector<Format> formats()
{
    return {
        {"mp4", tr("MP4 (le plus courant)"), "mp4", {"h264", "h265", "av1"}, {"aac", "mp3", "ac3", "eac3"}},
        {"mov", tr("MOV (QuickTime)"), "mov", {"prores", "h264", "h265", "qtrle"}, {"pcm24", "pcm16", "aac", "ac3", "eac3"}},
        {"mkv", tr("MKV (Matroska)"),
         "mkv",
         {"h264", "h265", "av1", "vp9", "prores", "ffv1", "utvideo"},
         {"aac", "opus", "flac", "mp3", "ac3", "eac3", "dts", "pcm24", "pcm16"}},
        {"webm", tr("WebM (web ouvert)"), "webm", {"vp9", "av1"}, {"opus"}},
        {"gif", tr("GIF animé"), "gif", {"gif"}, {}},
        {"png", tr("Suite d'images PNG"), "png", {"png"}, {}},
        {"wav", tr("Son seul : WAV"), "wav", {}, {"pcm24", "pcm16"}},
        {"mp3", tr("Son seul : MP3"), "mp3", {}, {"mp3"}},
        {"flac", tr("Son seul : FLAC (sans perte)"), "flac", {}, {"flac"}},
        {"m4a", tr("Son seul : M4A (AAC)"), "m4a", {}, {"aac"}},
        {"opus", tr("Son seul : Opus"), "opus", {}, {"opus"}},
        {"ac3", tr("Son seul : AC3"), "ac3", {}, {"ac3"}},
        {"eac3", tr("Son seul : E-AC3"), "eac3", {}, {"eac3"}},
        {"dts", tr("Son seul : DTS"), "dts", {}, {"dts"}},
    };
}

Reglages depuisFichier(const QString &chemin, const Reglages &base, QSize tailleMontage, bool *ok)
{
    Reglages r = base;
    if (ok)
        *ok = false;
    AVFormatContext *fc = nullptr;
    if (avformat_open_input(&fc, QDir::toNativeSeparators(chemin).toUtf8().constData(), nullptr, nullptr) < 0)
        return r;
    if (avformat_find_stream_info(fc, nullptr) < 0) {
        avformat_close_input(&fc);
        return r;
    }
    const AVStream *v = nullptr, *a = nullptr;
    for (unsigned i = 0; i < fc->nb_streams; ++i) {
        const AVStream *s = fc->streams[i];
        if (s->disposition & AV_DISPOSITION_ATTACHED_PIC)
            continue;
        if (!v && s->codecpar->codec_type == AVMEDIA_TYPE_VIDEO)
            v = s;
        else if (!a && s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
            a = s;
    }
    // format du fichier : d'après l'extension (sinon le format de base reste)
    const QString ext = QFileInfo(chemin).suffix().toLower();
    if (ext == QLatin1String("mp4") || ext == QLatin1String("m4v"))
        r.format = QStringLiteral("mp4");
    else if (ext == QLatin1String("mov"))
        r.format = QStringLiteral("mov");
    else if (ext == QLatin1String("mkv"))
        r.format = QStringLiteral("mkv");
    else if (ext == QLatin1String("webm"))
        r.format = QStringLiteral("webm");
    const Format f = format(r.format);
    if (v) {
        static const QHash<int, QString> videos = {{AV_CODEC_ID_H264, "h264"}, {AV_CODEC_ID_HEVC, "h265"},
                                                   {AV_CODEC_ID_AV1, "av1"},   {AV_CODEC_ID_VP9, "vp9"},
                                                   {AV_CODEC_ID_PRORES, "prores"}, {AV_CODEC_ID_FFV1, "ffv1"}};
        const QString codec = videos.value(v->codecpar->codec_id);
        if (!codec.isEmpty() && f.videos.contains(codec))
            r.video = codec;
        else if (!f.videos.contains(r.video) && !f.videos.isEmpty())
            r.video = f.videos.first();
        const AVPixFmtDescriptor *points = av_pix_fmt_desc_get(AVPixelFormat(v->codecpar->format));
        r.dixBits = points && points->comp[0].depth >= 10 && (r.video == QLatin1String("h265") || r.video == QLatin1String("av1"));
        // débit vidéo : celui de la piste, sinon celui du fichier moins le son
        int64_t debit = v->codecpar->bit_rate;
        if (debit <= 0 && fc->bit_rate > 0)
            debit = fc->bit_rate - (a && a->codecpar->bit_rate > 0 ? a->codecpar->bit_rate : 0);
        r.debit = debit > 0 && r.video != QLatin1String("prores") ? std::max(0.1, std::round(debit / 100000.0) / 10.0) : 0;
        // taille : celle du montage (chrypox, 06/12/2026 : le montage a pu être agrandi, par exemple en 3840 × 2160)
        r.cote = 0;
        (void)tailleMontage;
    }
    if (a) {
        static const QHash<int, QString> sons = {{AV_CODEC_ID_AAC, "aac"},   {AV_CODEC_ID_MP3, "mp3"},
                                                 {AV_CODEC_ID_OPUS, "opus"}, {AV_CODEC_ID_AC3, "ac3"},
                                                 {AV_CODEC_ID_EAC3, "eac3"}, {AV_CODEC_ID_DTS, "dts"},
                                                 {AV_CODEC_ID_FLAC, "flac"}, {AV_CODEC_ID_PCM_S16LE, "pcm16"},
                                                 {AV_CODEC_ID_PCM_S24LE, "pcm24"}};
        const QString son = sons.value(a->codecpar->codec_id);
        if (!son.isEmpty() && f.sons.contains(son))
            r.son = son;
        else if (!f.sons.contains(r.son) && !f.sons.isEmpty())
            r.son = f.sons.first();
        if (a->codecpar->sample_rate > 0)
            r.frequence = a->codecpar->sample_rate;
        const int canaux = a->codecpar->ch_layout.nb_channels;
        r.surround.clear();
        r.canaux = canaux >= 6 && accepte51(r.son) ? 6 : canaux == 1 ? 1 : 2;
        if (sonCompresse(r.son) && a->codecpar->bit_rate > 0) { // le débit proposé le plus proche
            const int kb = int(a->codecpar->bit_rate / 1000);
            const QVector<int> d = debitsSon(r.son, r.canaux);
            int meilleur = r.debitSon;
            for (int x : d)
                if (std::abs(x - kb) < std::abs(meilleur - kb) || !d.contains(meilleur))
                    meilleur = x;
            r.debitSon = meilleur;
        }
    }
    avformat_close_input(&fc);
    if (ok)
        *ok = v || a;
    return Reglages::depuis(r.json()); // valeurs rendues sûres
}

Format format(const QString &cle)
{
    const auto l = formats();
    for (const auto &f : l)
        if (f.cle == cle)
            return f;
    return l.first();
}

QVector<Choix> codecsVideo()
{
    return {{"h264", tr("H.264 (lu partout)")},
            {"h265", tr("H.265 / HEVC (fichier plus petit)")},
            {"av1", tr("AV1 (très bonne compression, plus lent)")},
            {"vp9", tr("VP9")},
            {"prores", tr("Apple ProRes (pour le montage)")},
            {"ffv1", tr("FFV1 (sans perte)")},
            {"utvideo", tr("UT Video (sans perte, rapide)")},
            {"qtrle", tr("Animation (sans perte)")},
            {"gif", tr("GIF (256 couleurs)")},
            {"png", tr("PNG (sans perte)")}};
}

QVector<Choix> codecsSon()
{
    return {{"aac", tr("AAC")},
            {"mp3", tr("MP3")},
            {"opus", tr("Opus")},
            {"ac3", tr("AC3 (home cinéma, DVD)")},
            {"eac3", tr("E-AC3 (home cinéma, TV)")},
            {"dts", tr("DTS (home cinéma)")},
            {"flac", tr("FLAC (sans perte)")},
            {"pcm24", tr("PCM 24 bits (non compressé)")},
            {"pcm16", tr("PCM 16 bits (non compressé)")},
            {"copie", tr("Son d'origine, recopié sans perte")}};
}

bool sonCompresse(const QString &son)
{
    static const QStringList l{"aac", "mp3", "opus", "ac3", "eac3", "dts"};
    return l.contains(son);
}

bool accepte51(const QString &son)
{
    // MP3 : stéréo au plus ; DTS : l'encodeur de FFmpeg baisse les graves en 5.1 (essais du 29/11/2026)
    static const QStringList l{"aac", "opus", "ac3", "eac3", "flac", "pcm16", "pcm24"};
    return l.contains(son);
}

QVector<int> debitsSon(const QString &son, int canaux)
{
    if (son == QLatin1String("dts"))
        return {448, 512, 640, 768, 1509};
    if (son == QLatin1String("ac3"))
        return canaux == 6 ? QVector<int>{384, 448, 640} : QVector<int>{128, 160, 192, 224, 256, 320, 384, 448, 640};
    if (son == QLatin1String("eac3"))
        return canaux == 6 ? QVector<int>{256, 320, 384, 448, 640, 768} : QVector<int>{96, 128, 160, 192, 224, 256, 320, 384, 448};
    if (canaux == 6) // AAC, Opus
        return {256, 320, 384, 448, 512};
    if (canaux == 1 && son == QLatin1String("opus"))
        return {96, 128, 160, 192, 256}; // 256 kb/s par canal au plus
    return {96, 128, 160, 192, 256, 320};
}

bool copiePossible(const QString &f, const QString &c)
{
    if (c.isEmpty())
        return false;
    if (f == QLatin1String("mkv"))
        return true;
    if (f == QLatin1String("mp4"))
        return QStringList{"aac", "mp3", "ac3", "eac3", "alac", "flac", "opus"}.contains(c);
    if (f == QLatin1String("mov"))
        return QStringList{"aac", "mp3", "ac3", "eac3", "alac", "pcm_s16le", "pcm_s24le"}.contains(c);
    if (f == QLatin1String("webm"))
        return QStringList{"opus", "vorbis"}.contains(c);
    return false;
}

QString nomCodec(const QString &cle)
{
    for (const auto &l : {codecsVideo(), codecsSon()})
        for (const auto &c : l)
            if (c.cle == cle)
                return c.nom;
    return cle;
}

QVector<Choix> variantesProres()
{
    return {{"0", tr("ProRes 422 Proxy (léger)")},
            {"1", tr("ProRes 422 LT")},
            {"2", tr("ProRes 422")},
            {"3", tr("ProRes 422 HQ (conseillé)")},
            {"4", tr("ProRes 4444 (très haute qualité)")}};
}

bool sansPerte(const QString &video)
{
    return video == QLatin1String("ffv1") || video == QLatin1String("utvideo") || video == QLatin1String("qtrle")
           || video == QLatin1String("png") || video == QLatin1String("gif");
}

bool avecQualite(const QString &video)
{
    return video == QLatin1String("h264") || video == QLatin1String("h265") || video == QLatin1String("av1")
           || video == QLatin1String("vp9");
}

bool nvencDisponible()
{
    static const bool ok = essaiEncodeur("h264_nvenc");
    return ok;
}

bool qsvDisponible()
{
    static const bool ok = essaiEncodeur("h264_qsv");
    return ok;
}

bool h265DixBits(const QString &carte)
{
    const QStringList dix{"vprofile=main10", "pix_fmt=p010le", "hdr=pq"};
    if (carte == QLatin1String("nvidia")) {
        static const bool ok = nvencDisponible() && essaiEncodeur("hevc_nvenc", dix);
        return ok;
    }
    static const bool ok = qsvDisponible() && essaiEncodeur("hevc_qsv", dix);
    return ok;
}

bool hdrPossible(const QString &video)
{
    return video == QLatin1String("av1")
           || (video == QLatin1String("h265") && (h265DixBits(QStringLiteral("nvidia")) || h265DixBits(QStringLiteral("intel"))));
}

bool enDixBits(const Reglages &r)
{
    return r.dixBits && r.lumiere.isEmpty() && hdrPossible(r.video); // mêmes encodeurs que le HDR
}

Reglages enHdr(Reglages r, const QString &lumiere)
{
    r.lumiere.clear();
    const QStringList codecs = format(r.format).videos;
    if (lumiere.isEmpty() || r.video.isEmpty())
        return r;
    if (r.video != QLatin1String("av1") && r.video != QLatin1String("h265") && r.video != QLatin1String("h264")
        && r.video != QLatin1String("vp9"))
        return r; // ProRes, sans perte, GIF… : choisis exprès
    QStringList essais{r.video, QStringLiteral("h265"), QStringLiteral("av1")};
    for (const QString &c : essais)
        if (codecs.contains(c) && hdrPossible(c)) {
            r.video = c;
            r.lumiere = lumiere;
            break;
        }
    return r;
}

QString materielUtilise(const Reglages &r)
{
    if (r.video != QLatin1String("h264") && r.video != QLatin1String("h265"))
        return QStringLiteral("processeur");
    const bool dix = !r.lumiere.isEmpty() || enDixBits(r);
    const bool nv = dix ? h265DixBits(QStringLiteral("nvidia")) : nvencDisponible();
    const bool intel = dix ? h265DixBits(QStringLiteral("intel")) : qsvDisponible();
    if (r.materiel == QLatin1String("nvidia") && nv)
        return QStringLiteral("nvidia");
    if (r.materiel == QLatin1String("intel") && intel)
        return QStringLiteral("intel");
    if (r.materiel == QLatin1String("processeur") && r.video == QLatin1String("h264"))
        return QStringLiteral("processeur");
    // automatique (ou choix impossible) : le plus rapide
    if (nv)
        return QStringLiteral("nvidia");
    if (intel)
        return QStringLiteral("intel");
    return QStringLiteral("processeur");
}

QString videoUtilisee(const Reglages &r)
{
    // pas d'encodeur H.265 libre pour le processeur (x265 est GPL) : H.264 à la place
    if (r.video == QLatin1String("h265") && materielUtilise(r) == QLatin1String("processeur"))
        return QStringLiteral("h264");
    return r.video;
}

bool suiteImages(const Reglages &r)
{
    return r.format == QLatin1String("png");
}

QString extension(const Reglages &r)
{
    return format(r.format).extension;
}

QStringList proprietes(const Reglages &r, QSize taille, double ips)
{
    QStringList p;
    const QString f = r.format;
    if (f == QLatin1String("mp4"))
        p << "f=mp4" << "movflags=+faststart";
    else if (f == QLatin1String("mov"))
        p << "f=mov";
    else if (f == QLatin1String("mkv"))
        p << "f=matroska";
    else if (f == QLatin1String("webm"))
        p << "f=webm";
    else if (f == QLatin1String("gif"))
        p << "f=gif";
    else if (f == QLatin1String("png"))
        p << "f=image2";
    else if (f == QLatin1String("m4a"))
        p << "f=ipod";
    else if (f == QLatin1String("opus"))
        p << "f=ogg";
    else
        p << QStringLiteral("f=%1").arg(f); // wav, mp3, flac, ac3, eac3, dts

    // vidéo
    const QString v = videoUtilisee(r);
    const QString materiel = materielUtilise(r);
    const QString debit = QStringLiteral("%1k").arg(qRound(r.debit * 1000));
    const QString debitMax = QStringLiteral("%1k").arg(qRound(r.debit * 1500));
    // « qualité constante, débit maximal » (chrypox, 21/12/2026) : la qualité du curseur, jamais au-dessus du débit
    // donné ; les passages simples restent légers. Mémoire tampon de 2 secondes au débit maximal.
    const bool plafond = r.debit > 0 && r.plafond;
    const QString plafondMax = QStringLiteral("%1k").arg(qRound(r.debit * 1000));
    const QString tampon = QStringLiteral("%1k").arg(qRound(r.debit * 2000));
    if (r.video.isEmpty()) {
        p << "vn=1";
    } else if ((v == QLatin1String("h264") || v == QLatin1String("h265")) && materiel == QLatin1String("nvidia")) {
        p << (v == QLatin1String("h264") ? "vcodec=h264_nvenc" : "vcodec=hevc_nvenc")
          << (r.qualite >= 90 || r.compression >= 1 ? "preset=p7" : "preset=p5") << "tune=hq";
        if (r.compression >= 1) // analyse de chaque image en pleine taille avant de l'encoder (une seule lecture)
            p << "multipass=fullres";
        if (v == QLatin1String("h264"))
            p << "profile=high";
        if (plafond)
            p << "rc=vbr" << "vb=0" << QStringLiteral("cq=%1").arg(cq(r.qualite)) << "maxrate=" + plafondMax
              << "bufsize=" + tampon;
        else if (r.debit > 0)
            p << "rc=vbr" << "vb=" + debit << "maxrate=" + debitMax;
        else
            p << "rc=vbr" << "vb=0" << QStringLiteral("cq=%1").arg(cq(r.qualite));
    } else if ((v == QLatin1String("h264") || v == QLatin1String("h265")) && materiel == QLatin1String("intel")) {
        p << (v == QLatin1String("h264") ? "vcodec=h264_qsv" : "vcodec=hevc_qsv")
          << (r.qualite >= 90 ? "preset=veryslow" : "preset=medium");
        if (plafond) // Quick Sync : pas de qualité constante plafonnée sûre partout ; moyenne aux 7/10 du maximum
            p << QStringLiteral("vb=%1k").arg(qRound(r.debit * 700)) << "maxrate=" + plafondMax << "bufsize=" + tampon;
        else if (r.debit > 0)
            p << "vb=" + debit << "maxrate=" + debitMax;
        else
            p << QStringLiteral("global_quality=%1").arg(cq(r.qualite));
    } else if (v == QLatin1String("h264")) {
        // OpenH264 (BSD) : réglé par le débit seulement
        const double selon = taille.width() * double(taille.height()) * ips * bitsParPoint(r) / 1e6;
        const double mbps = plafond ? std::min(selon, r.debit) : r.debit > 0 ? r.debit : selon;
        p << "vcodec=libopenh264" << "allow_skip_frames=0" << "profile=high"
          << QStringLiteral("vb=%1k").arg(qRound(std::clamp(mbps, 0.3, 200.0) * 1000));
    } else if (v == QLatin1String("av1")) {
        // preset 6 (21/12/2026, mesuré : même temps que 8 à 10 % près, image nettement plus belle) ; meilleure : 2 passes
        // pour un débit moyen, preset 5 sinon ; maximale : preset 4 (environ 3 fois plus long)
        const bool deuxPasses = r.compression >= 1 && r.debit > 0 && !plafond;
        p << "vcodec=libsvtav1"
          << (r.compression >= 2 ? "preset=4" : r.compression == 1 && !deuxPasses ? "preset=5" : "preset=6");
        if (deuxPasses)
            p << "passes=2"; // lu par pixane-export
        if (plafond)
            p << QStringLiteral("crf=%1").arg(crf(r.qualite)) << "maxrate=" + plafondMax << "bufsize=" + tampon;
        else if (r.debit > 0)
            p << "vb=" + debit;
        else
            p << QStringLiteral("crf=%1").arg(crf(r.qualite));
    } else if (v == QLatin1String("vp9")) {
        // compression (chrypox, 21/12/2026, mesures dans le JOURNAL) : 2 passes = débit réparti selon la difficulté
        // des images ; maximale : réglage plus lent de libvpx en plus
        p << "vcodec=libvpx-vp9" << "deadline=good" << (r.compression >= 2 ? "cpu-used=1" : "cpu-used=3") << "row-mt=1";
        if (r.compression >= 1)
            p << "passes=2"; // lu par pixane-export
        // calcul « TPL » de libvpx : sur un seul coeur, il triplait la 2e passe en 4K pour la même image et le même poids
        // (26/12/2026, mesuré sur 2 clips et 2 débits : 0,02 dB d'écart au plus)
        if (r.compression == 1)
            p << "enable-tpl=0";
        if (plafond) // qualité contrainte de libvpx : crf, et le débit donné comme limite
            p << QStringLiteral("crf=%1").arg(crf(r.qualite)) << "vb=" + plafondMax << "maxrate=" + plafondMax;
        else if (r.debit > 0)
            p << "vb=" + debit;
        else
            p << QStringLiteral("crf=%1").arg(crf(r.qualite)) << "vb=0";
    } else if (v == QLatin1String("prores")) {
        p << "vcodec=prores_ks" << QStringLiteral("vprofile=%1").arg(r.variante)
          << (r.variante == 4 ? "pix_fmt=yuv444p10le" : "pix_fmt=yuv422p10le") << "mlt_image_format=yuv444p10"; // sans lui : 8 bits
        if (f == QLatin1String("mov"))
            p << "vtag=" + QStringList{"apco", "apcs", "apcn", "apch", "ap4h"}.value(r.variante);
    } else if (v == QLatin1String("ffv1")) {
        p << "vcodec=ffv1" << "level=3" << "slices=16" << "slicecrc=1";
    } else if (v == QLatin1String("utvideo")) {
        p << "vcodec=utvideo" << "pix_fmt=yuv422p";
    } else if (v == QLatin1String("qtrle")) {
        p << "vcodec=qtrle" << "pix_fmt=rgb24";
    } else if (v == QLatin1String("gif")) {
        p << "vcodec=gif" << "pix_fmt=rgb8";
    } else if (v == QLatin1String("png")) {
        p << "vcodec=png" << "pix_fmt=rgb24";
    }

    // HDR : 10 bits, couleurs BT.2020 (pixane-export pose les marques PQ ou HLG)
    if (!r.lumiere.isEmpty() && (v == QLatin1String("h265") || v == QLatin1String("av1"))) {
        p << "hdr=" + r.lumiere;
        if (v == QLatin1String("h265")) {
            p << "vprofile=main10" << "pix_fmt=p010le";
            if (f == QLatin1String("mp4") || f == QLatin1String("mov"))
                p << "vtag=hvc1"; // demandé par les appareils Apple
        }
    } else if (enDixBits(r)) {
        if (v == QLatin1String("h265"))
            p << "vprofile=main10" << "pix_fmt=p010le" << "mlt_image_format=yuv420p10"; // sans lui : 8 bits avec p010le
        else
            p << "pix_fmt=yuv420p10le" << "mlt_image_format=yuv420p10";
    }

    // son
    const QString s = r.son;
    if (s.isEmpty() || s == QLatin1String("copie")) {
        p << "an=1"; // « copie » : ajouté après l'encodage (proprietesCopie)
    } else {
        const QString ab = QStringLiteral("ab=%1k").arg(r.debitSon);
        if (s == QLatin1String("aac"))
            p << "acodec=aac" << ab;
        else if (s == QLatin1String("mp3"))
            p << "acodec=libmp3lame" << ab;
        else if (s == QLatin1String("opus"))
            p << "acodec=libopus" << ab;
        else if (s == QLatin1String("ac3"))
            p << "acodec=ac3" << ab;
        else if (s == QLatin1String("eac3"))
            p << "acodec=eac3" << ab;
        else if (s == QLatin1String("dts"))
            p << "acodec=dca" << ab << "astrict=experimental"; // encodeur « expérimental » de FFmpeg
        else if (s == QLatin1String("flac"))
            p << "acodec=flac";
        else if (s == QLatin1String("pcm24"))
            p << "acodec=pcm_s24le";
        else
            p << "acodec=pcm_s16le";
        // Opus ne connaît pas 44,1 kHz
        p << QStringLiteral("frequency=%1").arg(s == QLatin1String("opus") ? 48000 : r.frequence)
          << QStringLiteral("channels=%1").arg(r.canaux);
        if (!r.surround.isEmpty()) {
            p << QStringLiteral("surround=") + r.surround << QStringLiteral("surround_arriere=%1").arg(r.arriere)
              << QStringLiteral("surround_piste=") + r.pistes;
            if (r.surround == QLatin1String("ia"))
                p << QStringLiteral("surround_modele=") + modelesia::chemin(modelesia::demucs());
        }
        if (r.sonie != 0) // volume final : mesuré puis réglé par pixane-export (voir pixane_export.cpp)
            p << QStringLiteral("sonie=%1").arg(r.sonie);
    }
    if (!r.logo.isEmpty() && QFileInfo::exists(r.logo) && taille.width() > 0 && taille.height() > 0) {
        // logo : place en % de l'image (hauteur d'après les proportions du logo), posé par pixane-export
        const QSize l = QImageReader(r.logo).size();
        const double h = l.width() > 0 ? r.logoL * l.height() / l.width() * taille.width() / taille.height() : r.logoL;
        p << QStringLiteral("logo=%1|%2%/%3%:%4%x%5%").arg(r.logo).arg(r.logoX * 100, 0, 'f', 3).arg(r.logoY * 100, 0, 'f', 3)
                 .arg(r.logoL * 100, 0, 'f', 3).arg(h * 100, 0, 'f', 3);
        if (r.logoOpacite < 100)
            p << QStringLiteral("logo_opacite=%1").arg(r.logoOpacite);
        if (r.logoFondu > 0)
            p << QStringLiteral("logo_fondu=%1").arg(r.logoFondu, 0, 'f', 2);
    }
    return p;
}

QVector<Choix> sonies()
{
    return {{QStringLiteral("-14"), QObject::tr("-14 LUFS : Internet, téléphone, télé (conseillé)")},
            {QStringLiteral("-16"), QObject::tr("-16 LUFS : podcasts")},
            {QStringLiteral("-23"), QObject::tr("-23 LUFS : norme de la télévision (plus faible)")},
            {QStringLiteral("0"), QObject::tr("Tel quel (pas de réglage)")}};
}

QStringList proprietesCopie(const QString &fichier, double entree, double duree, double debut)
{
    return {QStringLiteral("copier_son=") + fichier, QStringLiteral("copier_entree=%1").arg(entree, 0, 'f', 6),
            QStringLiteral("copier_duree=%1").arg(duree, 0, 'f', 6),
            QStringLiteral("copier_debut=%1").arg(debut, 0, 'f', 6)};
}

QString resume(const Reglages &r)
{
    const Format f = format(r.format);
    QStringList l{f.videos.isEmpty() ? tr("Son seul") : f.nom.section(QLatin1String(" ("), 0, 0)};
    if (!r.video.isEmpty()) {
        const QString v = videoUtilisee(r);
        QString nom = nomCodec(v).section(QLatin1String(" ("), 0, 0);
        if (v == QLatin1String("prores"))
            nom = variantesProres().value(r.variante).nom.section(QLatin1String(" ("), 0, 0);
        const QString m = materielUtilise(r);
        if (v == QLatin1String("h264") || v == QLatin1String("h265"))
            nom += m == QLatin1String("nvidia")  ? tr(" (carte NVIDIA)")
                   : m == QLatin1String("intel") ? tr(" (Intel Quick Sync)")
                                                 : tr(" (processeur)");
        l << nom;
        if (!r.lumiere.isEmpty())
            l << hdr::nom(r.lumiere);
        else if (enDixBits(r))
            l << tr("10 bits");
    }
    if (!r.son.isEmpty()) {
        QString s = nomCodec(r.son).section(QLatin1String(" ("), 0, 0);
        if (sonCompresse(r.son))
            s += QStringLiteral(" %1 kb/s").arg(r.debitSon);
        if (r.canaux == 6)
            s += r.surround.isEmpty() ? QStringLiteral(" 5.1") : tr(" 5.1 créé depuis la stéréo");
        if (!r.surround.isEmpty() && r.pistes != QLatin1String("seul"))
            s += r.pistes == QLatin1String("51") ? tr(" (par défaut) + stéréo") : tr(" + stéréo (par défaut)");
        l << s;
    } else if (!r.video.isEmpty() && !format(r.format).sons.isEmpty()) {
        l << tr("sans son");
    }
    return l.join(QStringLiteral(" · "));
}

// Temps de calcul par million de points, selon le codec et ses réglages, appris des exportations finies sur ce PC.
static QString cleVitesse(const Reglages &r, QSize taille)
{
    const bool grand = taille.width() * qint64(taille.height()) > 1920 * 1200;
    return QStringLiteral("export/vitesse/%1-%2-%3-%4-%5%6")
        .arg(videoUtilisee(r), r.materiel).arg(avecQualite(videoUtilisee(r)) ? r.compression : 0).arg(r.variante)
        .arg(grand ? QStringLiteral("grand") : QStringLiteral("petit"), !r.lumiere.isEmpty() ? QStringLiteral("-hdr") : enDixBits(r) ? QStringLiteral("-10b") : QString());
}

void noterVitesse(const Reglages &r, QSize taille, int images, qint64 ms)
{
    if (r.video.isEmpty() || taille.isEmpty() || images < 50 || ms < 1000)
        return;
    const double v = ms / (images * (taille.width() * double(taille.height()) / 1e6));
    QSettings s;
    const QString cle = cleVitesse(r, taille);
    const double avant = s.value(cle, 0).toDouble();
    s.setValue(cle, avant > 0 ? 0.5 * avant + 0.5 * v : v);
}

double secondesEstimees(const Reglages &r, QSize taille, int images)
{
    if (r.video.isEmpty() || taille.isEmpty() || images <= 0)
        return 0;
    const double v = QSettings().value(cleVitesse(r, taille), 0).toDouble();
    return v > 0 ? v * images * (taille.width() * double(taille.height()) / 1e6) / 1000 : 0;
}

double tailleEstimee(const Reglages &r, QSize taille, double ips, double secondes)
{
    double bps = 0; // bits par seconde
    const double points = taille.width() * double(taille.height()) * ips;
    const QString v = r.video.isEmpty() ? QString() : videoUtilisee(r);
    if (v.isEmpty())
        bps = 0;
    else if (avecQualite(v))
        bps = r.debit > 0 && r.plafond ? std::min(r.debit * 1e6, points * bitsParPoint(r))
              : r.debit > 0           ? r.debit * 1e6
                                      : points * bitsParPoint(r);
    else if (v == QLatin1String("prores"))
        bps = points * QList<double>{0.7, 1.6, 2.3, 3.5, 5.3}.value(r.variante); // débits d'Apple
    else if (v == QLatin1String("gif"))
        bps = points * 2.0;
    else // sans perte : environ la moitié de l'image brute
        bps = points * (v == QLatin1String("utvideo") || v == QLatin1String("qtrle") || v == QLatin1String("png") ? 10.0 : 6.0);
    if (!r.son.isEmpty()) {
        const double brut = (r.son == QLatin1String("opus") ? 48000 : r.frequence) * r.canaux;
        if (r.son == QLatin1String("pcm24"))
            bps += brut * 24;
        else if (r.son == QLatin1String("pcm16"))
            bps += brut * 16;
        else if (r.son == QLatin1String("flac"))
            bps += brut * 16 * 0.6;
        else
            bps += r.debitSon * 1000.0;
        if (!r.surround.isEmpty() && r.pistes != QLatin1String("seul"))
            bps += 320000; // piste stéréo
    }
    return bps * secondes / 8;
}

QVector<int> tailles()
{
    return {0, 2160, 1440, 1080, 720, 480, -1, -2, -3};
}

bool reduit(QSize montage, QSize taille, const Reglages &r)
{
    if (r.video.isEmpty() || r.video == QLatin1String("gif") || r.cote == 0 || r.cote == -1 || r.cote == -2)
        return false;
    return taille.width() * double(taille.height()) < montage.width() * double(montage.height()) * 0.9;
}

double debitConseille(const Reglages &r, QSize taille, double ips)
{
    const QString v = r.video.isEmpty() ? QString() : videoUtilisee(r);
    if (r.debit <= 0 || !avecQualite(v))
        return 0;
    // environ 4 Mb/s en 1080p et 15 Mb/s en 4K (H.264, 25 images/s) ; plus d'images par seconde : un peu plus
    double mbps = taille.width() * double(taille.height()) * 25 * std::sqrt(std::max(1.0, ips) / 25) * 0.072 / 1e6;
    if (v == QLatin1String("h265") || v == QLatin1String("vp9"))
        mbps *= 0.6;
    else if (v == QLatin1String("av1"))
        mbps *= 0.5;
    return r.debit < mbps * 0.6 ? std::max(1.0, std::round(mbps)) : 0;
}

QSize tailleExport(QSize montage, double rapport, const Reglages &r)
{
    const int cote = r.cote;
    if (cote == -1)
        return {1080, 1920};
    if (cote == -2)
        return {1080, 1080};
    if (cote == -3)
        return {pair(r.perso.width()), pair(r.perso.height())};
    if (cote <= 0 || rapport <= 0)
        return montage;
    if (rapport >= 1)
        return {pair(cote * rapport), pair(cote)};
    return {pair(cote), pair(cote / rapport)};
}

QVector<Prereglage> prereglages()
{
    auto fait = [](QString format, QString video, int qualite, QString son, int debitSon, int cote = 0) {
        Reglages r;
        r.format = format;
        r.video = video;
        r.qualite = qualite;
        r.son = son;
        r.debitSon = debitSon;
        r.cote = cote;
        return r;
    };
    Reglages prores = fait("mov", "prores", 75, "pcm24", 320);
    prores.variante = 3;
    QVector<Prereglage> l;
    l << Prereglage{"youtube", tr("YouTube"), tr("MP4 · H.264 haute qualité · son AAC 320 kb/s. Pour YouTube, Vimeo, Facebook."),
                    fait("mp4", "h264", 80, "aac", 320)};
    l << Prereglage{"vertical", tr("Instagram / TikTok (vertical)"),
                    tr("MP4 · image en hauteur 1080 × 1920 · H.264 · son AAC. Pour les Reels, TikTok, les Shorts. Un "
                       "montage en largeur reçoit des bandes noires."),
                    fait("mp4", "h264", 70, "aac", 192, -1)};
    l << Prereglage{"carre", tr("Instagram (carré)"),
                    tr("MP4 · image carrée 1080 × 1080 · H.264 · son AAC. Pour les publications Instagram et Facebook."),
                    fait("mp4", "h264", 70, "aac", 192, -2)};
    l << Prereglage{"famille", tr("Famille (fichier léger)"),
                    tr("MP4 · H.265 (fichier environ deux fois plus petit) · son AAC. Pour garder ou partager ses "
                       "vidéos. Sans carte graphique : H.264."),
                    fait("mp4", "h265", 45, "aac", 160)};
    l << Prereglage{"archive", tr("Archive (très haute qualité)"),
                    tr("MKV · H.265 très haute qualité · son FLAC sans perte. Gros fichier, pour garder un original. "
                       "Sans carte graphique : H.264."),
                    fait("mkv", "h265", 95, "flac", 320)};
    Reglages hdrWeb = fait("mp4", "h265", 85, "aac", 320), hdrTele = fait("mkv", "h265", 92, "flac", 320);
    hdrWeb.lumiere = hdrTele.lumiere = QStringLiteral("pq");
    l << Prereglage{"youtube_hdr", tr("YouTube HDR"),
                    tr("MP4 · H.265 10 bits en HDR · son AAC 320 kb/s. YouTube le montre en HDR sur les écrans HDR, en normal sur "
                       "les autres."), hdrWeb};
    l << Prereglage{"tele_hdr", tr("Télé HDR (très haute qualité)"),
                    tr("MKV · H.265 10 bits en HDR · son FLAC sans perte. À lire sur une télé ou un écran HDR (clé USB, serveur "
                       "de films)."), hdrTele};
    l << Prereglage{"prores", tr("Pour un autre logiciel (ProRes)"),
                    tr("MOV · Apple ProRes 422 HQ · son PCM 24 bits. Pour continuer le travail dans un autre logiciel de "
                       "montage ou d'effets spéciaux. Très gros fichier."),
                    prores};
    l << Prereglage{"webm", tr("Web ouvert (WebM)"),
                    tr("WebM · VP9 · son Opus. Format libre pour les sites web. Calcul par le processeur, plus lent."),
                    fait("webm", "vp9", 63, "opus", 160)};
    l << Prereglage{"av1", tr("AV1 (MKV)"),
                    tr("MKV · AV1 (SVT-AV1) · son Opus. Très bonne compression. Calcul par le processeur (les cartes "
                       "NVIDIA d'avant la série RTX 40 ne savent pas encoder l'AV1)."),
                    fait("mkv", "av1", 60, "opus", 160)};
    l << Prereglage{"gif", tr("GIF animé"),
                    tr("GIF · 480 pixels · sans son. Pour une petite animation sur un site ou une messagerie (256 "
                       "couleurs : à garder court)."),
                    fait("gif", "gif", 75, "", 320, 480)};
    l << Prereglage{"images", tr("Suite d'images PNG"),
                    tr("Une image PNG par image du montage, dans un dossier. Pour un autre logiciel ou pour "
                       "choisir une image."),
                    fait("png", "png", 75, "", 320)};
    l << Prereglage{"mp3", tr("Son seul (MP3)"), tr("MP3 320 kb/s : le son du montage, sans l'image."),
                    fait("mp3", "", 75, "mp3", 320)};
    l << Prereglage{"wav", tr("Son seul (WAV)"),
                    tr("WAV 24 bits non compressé : le son du montage, pour un logiciel de musique."),
                    fait("wav", "", 75, "pcm24", 320)};
    for (auto &p : l)
        p.r = Reglages::depuis(p.r.json()); // mêmes valeurs que celles lues dans la fenêtre
    return l;
}

QVector<Prereglage> mesPrereglages()
{
    QVector<Prereglage> l;
    const QJsonArray a = QJsonDocument::fromJson(QSettings().value("export/mes_prereglages").toByteArray()).array();
    for (const QJsonValue &v : a) {
        const QJsonObject o = v.toObject();
        const QString nom = o.value("nom").toString().trimmed();
        if (nom.isEmpty())
            continue;
        const Reglages r = Reglages::depuis(o.value("reglages").toObject());
        l << Prereglage{QStringLiteral("perso:") + nom, nom, resume(r), r, true};
    }
    return l;
}

namespace {
void ecrire(const QVector<Prereglage> &l)
{
    QJsonArray a;
    for (const auto &p : l)
        a << QJsonObject{{"nom", p.nom}, {"reglages", p.r.json()}};
    QSettings().setValue("export/mes_prereglages", QJsonDocument(a).toJson(QJsonDocument::Compact));
}
} // namespace

void enregistrerPrereglage(const QString &nom, const Reglages &r)
{
    auto l = mesPrereglages();
    bool remplace = false;
    for (auto &p : l)
        if (p.nom.compare(nom.trimmed(), Qt::CaseInsensitive) == 0) {
            p.r = r;
            remplace = true;
        }
    if (!remplace)
        l << Prereglage{QStringLiteral("perso:") + nom.trimmed(), nom.trimmed(), QString(), r, true};
    ecrire(l);
}

void supprimerPrereglage(const QString &nom)
{
    auto l = mesPrereglages();
    l.erase(std::remove_if(l.begin(), l.end(), [&](const Prereglage &p) { return p.nom == nom; }), l.end());
    ecrire(l);
}

Prereglage prereglage(const QString &cle)
{
    const auto l = prereglages() + mesPrereglages();
    for (const auto &p : l)
        if (p.cle == cle)
            return p;
    return l.first();
}

void effacerPassages(const QString &fichier)
{
    for (const char *suffixe : {".image.part", ".5.1-son.part", ".5.1-mix.part", ".5.1-ia.part", ".5.1-voix.part", ".5.1-musique.part",
                                ".5.1-autres.part"})
        for (const char *encore : {"", ".part"}) // « .part.part » : pixane-ia écrit d'abord à côté
            QFile::remove(fichier + QLatin1String(suffixe) + QLatin1String(encore));
}

QString programme()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe");
}

bool profilMontage(const QString &cheminMontage, QSize *taille, double *rapport, double *ips, int *duree)
{
    QFile f(cheminMontage);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QString xml = QString::fromUtf8(f.readAll());
    auto attr = [](const QString &balise, const char *nom) {
        const QRegularExpression a(QStringLiteral("\\b%1=\"([^\"]*)\"").arg(QLatin1String(nom)));
        return a.match(balise).captured(1).toDouble();
    };
    static const QRegularExpression profil(QStringLiteral("<profile\\b[^>]*>")), tracteur(QStringLiteral("<tractor\\b[^>]*>"));
    const QString p = profil.match(xml).captured(0);
    const double l = attr(p, "width"), h = attr(p, "height"), fn = attr(p, "frame_rate_num"), fd = attr(p, "frame_rate_den");
    if (l <= 0 || h <= 0 || fn <= 0 || fd <= 0)
        return false;
    const double an = attr(p, "display_aspect_num"), ad = attr(p, "display_aspect_den");
    *taille = QSize(int(l), int(h));
    *rapport = an > 0 && ad > 0 ? an / ad : l / h;
    *ips = fn / fd;
    QString dernier; // le tracteur principal est écrit en dernier
    for (auto it = tracteur.globalMatch(xml); it.hasNext();)
        dernier = it.next().captured(0);
    *duree = dernier.isEmpty() ? 0 : int(attr(dernier, "out")) + 1;
    return true;
}

QStringList fichiersCites(const QString &cheminMontage)
{
    QFile f(cheminMontage);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QString travail = QDir::cleanPath(dossiers::travail()) + QLatin1Char('/');
    static const QRegularExpression complet(QStringLiteral("^([A-Za-z]:[/\\\\]|//|\\\\\\\\)"));
    static const QRegularExpression vitesse(QStringLiteral("^-?[\\d.]+:(?=[A-Za-z]:|//|\\\\\\\\)")); // « 0.5:C:/film.mp4 »
    static const QRegularExpression duree(QStringLiteral("^\\d+\\|"));                            // « 12|C:/titre.qoi »
    static const QRegularExpression serie(QStringLiteral("%\\d*d|\\.all\\.|[*?]"));                // suites d'images
    QStringList l;
    QSet<QString> vus;
    QXmlStreamReader x(&f);
    while (!x.atEnd()) {
        if (x.readNext() != QXmlStreamReader::StartElement || x.name() != QLatin1String("property"))
            continue;
        const QString nom = x.attributes().value(QLatin1String("name")).toString();
        const QString valeur = x.readElementText(QXmlStreamReader::SkipChildElements);
        const bool toujours = nom == QLatin1String("resource") || nom == QLatin1String("warp_resource")
                              || nom == QLatin1String("liste") || nom == QLatin1String("fichier") || nom == QLatin1String("texte");
        for (QString v : valeur.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            v.remove(nom == QLatin1String("liste") ? duree : vitesse);
            if (!complet.match(v).hasMatch() || serie.match(v).hasMatch())
                continue;
            v = QDir::cleanPath(QDir::fromNativeSeparators(v));
            if ((toujours || v.startsWith(travail, Qt::CaseInsensitive)) && !vus.contains(v)) {
                vus.insert(v);
                l << v;
            }
        }
    }
    return l;
}

static QStringList manquants(const QString &montage)
{
    QStringList l = fichiersCites(montage);
    l.removeIf([](const QString &f) { return QFileInfo::exists(f); });
    return l;
}

static bool refaireMontage(const QString &montage)
{
    QFile f(FileExport::projetDe(montage));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QJsonObject projet = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    QSize taille;
    double rapport = 0, ips = 0;
    int images = 0;
    if (projet.isEmpty() || !profilMontage(montage, &taille, &rapport, &ips, &images))
        return false;
    QJsonObject m = projet.value("montage").toObject();
    projets_motion::retrouver(m, qobject_cast<QApplication *>(QCoreApplication::instance()) ? QApplication::activeWindow() : nullptr, true);
    const QString nouveau = montage + QStringLiteral(".nouveau");
    QFile::remove(nouveau);
    {
        Moteur moteur;
        QStringList absents;
        if (!moteur.depuisJson(m, QString(), &absents) || !absents.isEmpty() || !moteur.enregistrerMontage(nouveau))
            return false;
        if ((taille != moteur.tailleImage() || std::abs(rapport - moteur.rapportAffichage()) > 0.01) && !adapterTaille(nouveau, taille)) {
            QFile::remove(nouveau);
            return false;
        }
        moteur.vider();
    }
    QFile::remove(montage);
    if (!QFile::rename(nouveau, montage))
        return false;
    projet.insert("montage", m); // un titre recalculé peut avoir changé de dossier
    QSaveFile s(FileExport::projetDe(montage));
    if (s.open(QIODevice::WriteOnly) && s.write(QJsonDocument(projet).toJson()) > 0)
        s.commit();
    return true;
}

bool preparerMontage(const QString &cheminMontage, QString *erreur)
{
    QStringList l = manquants(cheminMontage);
    if (l.isEmpty())
        return true;
    // seulement ce que le logiciel sait refaire seul, tout de suite : images des titres, motifs, titres de Pixane Motion
    static const QRegularExpression refaisable(
        QStringLiteral("/(titres|motifs)/[^/]+$|/motion/[0-9a-f]{20}(_[0-9a-f]{12})?/[^/]+$"), QRegularExpression::CaseInsensitiveOption);
    if (std::all_of(l.begin(), l.end(), [](const QString &f) { return refaisable.match(f).hasMatch(); })) {
        const int n = int(l.size());
        const bool fait = refaireMontage(cheminMontage);
        l = manquants(cheminMontage);
        if (fait && l.isEmpty()) {
            jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation : %d fichier(s) de travail effacé(s), refaits", n);
            return true;
        }
    }
    const QString travail = QDir::cleanPath(dossiers::travail()) + QLatin1Char('/');
    const bool effaces = std::any_of(l.begin(), l.end(), [&](const QString &f) { return f.startsWith(travail, Qt::CaseInsensitive); });
    QStringList noms;
    for (const QString &f : std::as_const(l))
        noms << QDir::toNativeSeparators(f);
    if (erreur) {
        *erreur = FileExport::tr("Exportation pas faite : la vidéo aurait été incomplète, des fichiers du montage sont introuvables.")
                  + QLatin1Char('\n') + noms.mid(0, 4).join(QLatin1Char('\n'));
        if (noms.size() > 4)
            *erreur += QLatin1Char('\n') + FileExport::tr("… et %1 autre(s)").arg(noms.size() - 4);
        *erreur += QLatin1Char('\n')
                   + (effaces ? FileExport::tr("Clic droit > « Modifier le montage sur la ligne de temps… » : ce qui a été effacé du dossier de travail est refait, puis « Mettre à jour l'exportation ».")
                              : FileExport::tr("Remettez ces fichiers à leur place (ou rebranchez leur disque), puis « Refaire »."));
    }
    jb::ecrire(jb::Partie::Exportation, jb::Niveau::Erreur, "exportation pas faite : %d fichier(s) du montage introuvable(s)", int(l.size()));
    return false;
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
    // clips qui « remplissent » l'image : agrandissement refait pour les nouvelles proportions
    static const QRegularExpression an(QStringLiteral("display_aspect_num=\"(\\d+)\"")),
        ad(QStringLiteral("display_aspect_den=\"(\\d+)\""));
    const double ancien = an.match(m.captured(0)).captured(1).toDouble()
                          / std::max(1.0, ad.match(m.captured(0)).captured(1).toDouble());
    const double nouveau = double(taille.width()) / taille.height();
    xml.replace(m.capturedStart(0), m.capturedLength(0), profil);
    if (ancien > 0 && std::abs(ancien / nouveau - 1) > 1e-3) {
        static const QRegularExpression rempli(QStringLiteral(
            "(name=\"pixane\\.rapport\">)([^<]+)(</property>\\s*<property name=\"transition\\.rect\">)([^<]+)<"));
        static const QRegularExpression rect(QStringLiteral("(-?[\\d.]+)% (-?[\\d.]+)% ([\\d.]+)% ([\\d.]+)%"));
        qsizetype depuis = 0;
        for (auto f = rempli.match(xml, depuis); f.hasMatch(); f = rempli.match(xml, depuis)) {
            const double r = f.captured(2).toDouble();
            const double k = r > 0 ? std::max(r / nouveau, nouveau / r) / std::max(r / ancien, ancien / r) : 1;
            const QString valeurs = f.captured(4);
            QString refait;
            qsizetype fin = 0;
            for (auto it = rect.globalMatch(valeurs); it.hasNext();) {
                const auto x = it.next();
                const double zoom = x.captured(3).toDouble();
                const double dx = x.captured(1).toDouble() - (100 - zoom) / 2, dy = x.captured(2).toDouble() - (100 - zoom) / 2;
                refait += valeurs.mid(fin, x.capturedStart(0) - fin);
                auto net = [](double v) { return std::abs(v) < 5e-4 ? 0.0 : v; };
                refait += QStringLiteral("%1% %2% %3% %3%")
                              .arg(net((100 - zoom * k) / 2 + dx), 0, 'f', 3)
                              .arg(net((100 - zoom * k) / 2 + dy), 0, 'f', 3)
                              .arg(zoom * k, 0, 'f', 3);
                fin = x.capturedEnd(0);
            }
            refait += valeurs.mid(fin);
            depuis = f.capturedStart(4) + refait.size();
            xml.replace(f.capturedStart(4), f.capturedLength(4), refait);
        }
    }
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(xml.toUtf8());
    return true;
}

} // namespace exportation

// ---------------------------------------------------------------------------------------------------------------

#ifndef Q_OS_WIN
void exportation::attacherAuLogiciel(qint64) {}
#else
// L'exportation est attachée à Pixane Video : s'il plante ou est coupé, Windows l'arrête aussi (sinon elle
// continuait seule et écrivait le même fichier que l'exportation reprise au démarrage suivant).
void exportation::attacherAuLogiciel(qint64 pid)
{
    static HANDLE travail = [] {
        HANDLE h = CreateJobObjectW(nullptr, nullptr);
        if (h) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(h, JobObjectExtendedLimitInformation, &info, sizeof info);
        }
        return h;
    }();
    if (!travail || pid <= 0)
        return;
    if (HANDLE p = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(pid))) {
        AssignProcessToJobObject(travail, p);
        CloseHandle(p);
    }
}
#endif

FileExport::FileExport(QObject *parent)
    : QObject(parent)
{
    m_horloge.start();
    m_minuterieFile.setSingleShot(true);
    m_minuterieFile.setInterval(300); // plusieurs changements à la suite : une seule écriture
    connect(&m_minuterieFile, &QTimer::timeout, this, &FileExport::majFile);
    connect(this, &FileExport::tacheAjoutee, this, &FileExport::proteger);
    connect(this, &FileExport::tacheChangee, this, &FileExport::proteger);
    connect(this, &FileExport::tacheRetiree, this, &FileExport::proteger);
}

// Un fichier du montage peut être retiré de Pixane Video pendant que son exportation attend : il doit rester là jusqu'au
// bout. Lecture et écriture partagées, effacement et changement de nom refusés par Windows.
void FileExport::proteger()
{
    QSet<int> actives;
    for (const Tache &t : std::as_const(m_taches)) {
        if (t.etat != Etat::Attente && t.etat != Etat::EnCours && t.etat != Etat::EnPause)
            continue;
        actives.insert(t.id);
        if (m_proteges.contains(t.id))
            continue;
        QSet<QString> fichiers;
        auto voir = [&](QString v) { // « fichier », « 0.5:fichier » (vitesse) ou « fichier|place » (logo)
            v = v.section(QLatin1Char('|'), 0, 0).trimmed();
            if (v.size() < 4 || v.size() > 1000)
                return;
            static const QRegularExpression vitesse(QStringLiteral("^-?[0-9.]+:(?=.:|//)"));
            v.remove(vitesse);
            if (QFileInfo f(v); f.isAbsolute() && f.isFile())
                fichiers.insert(f.absoluteFilePath());
        };
        if (QFile m(t.montage); m.open(QIODevice::ReadOnly)) {
            QXmlStreamReader x(&m);
            while (!x.atEnd())
                if (x.readNext() == QXmlStreamReader::StartElement && x.name() == QLatin1String("property"))
                    voir(x.readElementText(QXmlStreamReader::SkipChildElements));
        }
        for (const QString &p : t.proprietes) // logo, son recopié
            voir(p.section(QLatin1Char('='), 1));
        std::vector<std::shared_ptr<FichierTenu>> tenus;
        for (const QString &f : std::as_const(fichiers))
            tenus.push_back(std::make_shared<FichierTenu>(f));
        m_proteges.insert(t.id, tenus);
    }
    m_proteges.removeIf([&](const QHash<int, std::vector<std::shared_ptr<FichierTenu>>>::iterator &it) { return !actives.contains(it.key()); });
}

FileExport::~FileExport()
{
    toutArreter();
    delete m_verrou;
}

void FileExport::activerListe(const QString &dossier)
{
    QDir().mkpath(dossier);
    m_liste = dossier + QStringLiteral("/liste-%1.json").arg(QCoreApplication::applicationPid());
    delete m_verrou;
    m_verrou = new QLockFile(m_liste + QStringLiteral(".verrou"));
    m_verrou->setStaleLockTime(0);
    m_verrou->tryLock(0);
}

QStringList FileExport::listesInterrompues(const QString &dossier)
{
    QStringList r;
    const QString propre = QStringLiteral("liste-%1.json").arg(QCoreApplication::applicationPid());
    for (const QFileInfo &i : QDir(dossier).entryInfoList({QStringLiteral("liste-*.json")}, QDir::Files, QDir::Time)) {
        if (i.fileName() == propre)
            continue;
        QLockFile v(i.absoluteFilePath() + QStringLiteral(".verrou"));
        v.setStaleLockTime(0);
        if (!v.tryLock(0)) // un autre Pixane Video ouvert s'en occupe
            continue;
        v.unlock();
        if (nombreDansListe(i.absoluteFilePath()) > 0 || finiesDansListe(i.absoluteFilePath()) > 0)
            r << i.absoluteFilePath();
        else
            oublierListe(i.absoluteFilePath());
    }
    // verrous laissés par une session coupée sans liste (aucune exportation à ce moment-là)
    for (const QFileInfo &i : QDir(dossier).entryInfoList({QStringLiteral("liste-*.json.verrou")}, QDir::Files)) {
        const QString liste = i.absoluteFilePath().chopped(7);
        if (QFileInfo::exists(liste) || liste.endsWith(propre))
            continue;
        QLockFile v(liste + QStringLiteral(".verrou"));
        v.setStaleLockTime(0);
        if (v.tryLock(0))
            v.unlock(); // QLockFile efface le fichier en le libérant
    }
    return r;
}

static QJsonObject lireFile(const QString &fichier);

static QJsonArray lireListe(const QString &fichierListe)
{
    QFile f(fichierListe);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().value("exportations").toArray();
}

int FileExport::nombreDansListe(const QString &fichierListe)
{
    int n = 0;
    for (const QJsonValue &v : lireListe(fichierListe))
        n += !v.toObject().contains("etat") && QFileInfo::exists(v.toObject().value("montage").toString()) ? 1 : 0;
    return n;
}

int FileExport::finiesDansListe(const QString &fichierListe)
{
    int n = 0;
    for (const QJsonValue &v : lireListe(fichierListe))
        n += v.toObject().contains("etat") && QFileInfo::exists(v.toObject().value("montage").toString()) ? 1 : 0;
    return n;
}

bool FileExport::garderFinies()
{
    return QSettings().value(QStringLiteral("export/garder_finies"), true).toBool();
}

int FileExport::joursFinies()
{
    return std::clamp(QSettings().value(QStringLiteral("export/garder_jours"), 30).toInt(), 1, 365);
}

void FileExport::reglerFinies(bool garder, int jours)
{
    QSettings().setValue(QStringLiteral("export/garder_finies"), garder);
    QSettings().setValue(QStringLiteral("export/garder_jours"), std::clamp(jours, 1, 365));
}

static void effacerMontage(const QString &montage);

int FileExport::reprendre(const QString &fichierListe, bool pasFinies)
{
    int n = 0;
    const qint64 limite = QDateTime::currentMSecsSinceEpoch() - qint64(joursFinies()) * 24 * 3600 * 1000;
    for (const QJsonValue &v : lireListe(fichierListe)) {
        const QJsonObject o = v.toObject();
        const QString montage = o.value("montage").toString();
        QStringList proprietes;
        for (const QJsonValue &p : o.value("proprietes").toArray())
            proprietes << p.toString();
        if (o.contains("etat")) { // ligne finie gardée : remise telle quelle, si elle n'est pas trop vieille
            const qint64 fin = qint64(o.value("fin").toDouble());
            if (!garderFinies() || fin < limite) {
                effacerMontage(montage);
                continue;
            }
            if (!QFileInfo::exists(montage))
                continue;
            Tache t;
            t.id = m_prochainId++;
            t.fichier = o.value("fichier").toString();
            t.montage = montage;
            t.proprietes = proprietes;
            t.prereglage = o.value("prereglage").toString();
            t.reglages = o.value("reglages").toObject();
            t.etat = o.value("etat").toString() == QLatin1String("erreur") ? Etat::Erreur : Etat::Fini;
            t.image = t.total = 1;
            t.dureeMs = qint64(o.value("duree").toDouble());
            t.erreur = o.value("erreur").toString();
            t.finLe = fin;
            m_taches << t;
            emit tacheAjoutee(t.id);
            continue;
        }
        if (!pasFinies) { // « Non » : oubliée (le fichier à moitié écrit est inutilisable)
            effacerMontage(montage);
            if (o.value("commencee").toBool()) {
                QFile::remove(o.value("fichier").toString());
                exportation::effacerPassages(o.value("fichier").toString());
            }
            continue;
        }
        if (!QFileInfo::exists(montage))
            continue;
        ajouter(o.value("fichier").toString(), montage, proprietes, o.value("prereglage").toString(),
                o.value("reglages").toObject());
        ++n;
    }
    // la file enregistrée de cette session-là continue, si elle contient bien la même chose
    const QString pixfile = lireFile(fichierListe).value("pixfile").toString();
    if (n > 0 && !pixfile.isEmpty() && nombreDansFile(pixfile) == n)
        adopterFile(pixfile, false);
    enregistrerListe(); // les lignes finies remises sont gardées dans la liste de cette session
    QFile::remove(fichierListe);
    QFile::remove(fichierListe + QStringLiteral(".verrou"));
    return n;
}

// montage d'une exportation et copie de son projet
static void effacerMontage(const QString &montage)
{
    QFile::remove(montage);
    QFile::remove(FileExport::projetDe(montage));
}

QSet<QString> FileExport::fichiersUtiles(const QString &dossier)
{
    QSet<QString> s;
    auto garder = [&s](const QString &f) { s.insert(QDir::cleanPath(f).toLower()); };
    for (const QFileInfo &i : QDir(dossier).entryInfoList({QStringLiteral("liste-*.json")}, QDir::Files)) {
        const QString liste = i.absoluteFilePath();
        garder(liste);
        garder(liste + QStringLiteral(".verrou"));
        for (const QJsonValue &v : lireListe(liste)) {
            const QString montage = v.toObject().value("montage").toString();
            garder(montage);
            garder(projetDe(montage));
            for (const QString &f : exportation::fichiersCites(montage)) {
                garder(f);
                if (f.contains(QLatin1String("/motion/"))) // le titre calculé et de quoi il vient
                    for (const char *n : {"source.txt", "choix.json"})
                        garder(QFileInfo(f).absolutePath() + QLatin1Char('/') + QLatin1String(n));
            }
        }
    }
    return s;
}

void FileExport::oublierListe(const QString &fichierListe)
{
    for (const QJsonValue &v : lireListe(fichierListe)) {
        const QJsonObject o = v.toObject();
        effacerMontage(o.value("montage").toString());
        if (o.value("commencee").toBool()) { // fichier à moitié écrit : inutilisable
            QFile::remove(o.value("fichier").toString());
            exportation::effacerPassages(o.value("fichier").toString());
        }
    }
    QFile::remove(fichierListe);
    QFile::remove(fichierListe + QStringLiteral(".verrou"));
}

void FileExport::enregistrerListe()
{
    programmerFile();
    if (m_liste.isEmpty())
        return;
    QJsonArray a;
    for (const Tache &t : std::as_const(m_taches))
        if (t.etat == Etat::Attente || t.etat == Etat::EnCours || t.etat == Etat::EnPause)
            a.append(QJsonObject{{"fichier", t.fichier},
                                 {"montage", t.montage},
                                 {"proprietes", QJsonArray::fromStringList(t.proprietes)},
                                 {"prereglage", t.prereglage},
                                 {"reglages", t.reglages},
                                 {"commencee", t.etat == Etat::EnCours || (t.etat == Etat::EnPause && t.commencee)}});
    if (garderFinies())
        for (const Tache &t : std::as_const(m_taches))
            if ((t.etat == Etat::Fini || t.etat == Etat::Erreur) && t.finLe > 0)
                a.append(QJsonObject{{"fichier", t.fichier},
                                     {"montage", t.montage},
                                     {"proprietes", QJsonArray::fromStringList(t.proprietes)},
                                     {"prereglage", t.prereglage},
                                     {"reglages", t.reglages},
                                     {"etat", t.etat == Etat::Erreur ? "erreur" : "fini"},
                                     {"fin", double(t.finLe)},
                                     {"duree", double(t.dureeMs)},
                                     {"erreur", t.erreur}});
    if (a.isEmpty()) {
        QFile::remove(m_liste);
        return;
    }
    QSaveFile f(m_liste);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"exportations", a}, {"pixfile", m_fichierFile}}).toJson());
        f.commit();
    }
}

void FileExport::garderPourPlusTard()
{
    m_garder = true;
    majFile(); // avant la liste, qui retient son nom
    enregistrerListe();
    cloreFile();
    if (m_processus) { // calcul arrêté : le fichier commencé est effacé, la tâche reste dans la liste
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        if (Tache *t = trouver(m_enCours)) {
            QFile::remove(t->fichier);
            exportation::effacerPassages(t->fichier);
        }
        delete m_processus;
        m_processus = nullptr;
        m_enCours = 0;
    }
    delete m_verrou; // verrou rendu : la liste sera proposée au prochain démarrage
    m_verrou = nullptr;
    m_liste.clear();
}

int FileExport::ajouter(const QString &fichier, const QString &montage, const QStringList &proprietes,
                        const QString &prereglage, const QJsonObject &reglages)
{
    Tache t;
    t.id = m_prochainId++;
    t.fichier = fichier;
    t.montage = montage;
    t.proprietes = proprietes;
    t.prereglage = prereglage;
    t.reglages = reglages;
    m_taches << t;
    emit tacheAjoutee(t.id);
    if (!m_enCours)
        suivante();
    enregistrerListe();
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
        if (t.etat == Etat::Attente || t.etat == Etat::EnCours || t.etat == Etat::EnPause)
            return true;
    return false;
}

#ifdef Q_OS_WIN
// suspend ou reprend tout le processus (ntdll : NtSuspendProcess / NtResumeProcess)
static bool suspendreProcessus(qint64 pid, bool suspendre)
{
    HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, DWORD(pid));
    if (!h)
        return false;
    using Fonction = LONG(NTAPI *)(HANDLE);
    const auto f = reinterpret_cast<Fonction>(
        reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), suspendre ? "NtSuspendProcess" : "NtResumeProcess")));
    const LONG r = f ? f(h) : -1;
    CloseHandle(h);
    return r == 0;
}
#else
static bool suspendreProcessus(qint64, bool) { return false; }
#endif

void FileExport::pauser(int id, bool pause)
{
    Tache *t = trouver(id);
    if (!t)
        return;
    if (pause && t->etat == Etat::Attente) {
        t->etat = Etat::EnPause;
        t->commencee = false;
    } else if (pause && t->etat == Etat::EnCours && m_processus) {
        if (!suspendreProcessus(m_processus->processId(), true))
            return;
        t->etat = Etat::EnPause;
        t->commencee = true;
        t->pauseDebut = m_horloge.elapsed();
        jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation en pause (%s)", (QStringLiteral(".") + QFileInfo(t->fichier).suffix().toLower()).toUtf8().constData());
    } else if (!pause && t->etat == Etat::EnPause) {
        m_demarree = true; // reprise demandée à la main
        if (t->commencee && m_processus && t->id == m_enCours) {
            suspendreProcessus(m_processus->processId(), false);
            t->pauseMs += m_horloge.elapsed() - t->pauseDebut;
            t->etat = Etat::EnCours;
            jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation reprise (%s)", (QStringLiteral(".") + QFileInfo(t->fichier).suffix().toLower()).toUtf8().constData());
        } else {
            t->etat = Etat::Attente;
            t->commencee = false;
        }
    } else {
        return;
    }
    emit tacheChangee(id);
    if (!m_enCours)
        suivante();
    enregistrerListe();
}

void FileExport::toutPauser(bool pause)
{
    // en pause : celle qui calcule d'abord ; reprise : celle qui avait commencé d'abord
    QVector<int> ids;
    for (const Tache &t : std::as_const(m_taches))
        if (t.id == m_enCours)
            ids.prepend(t.id);
        else
            ids << t.id;
    for (int id : ids)
        pauser(id, pause);
}

void FileExport::signalerAttente()
{
    QVector<int> ids;
    for (const Tache &t : std::as_const(m_taches))
        if (t.etat == Etat::Attente || t.etat == Etat::EnCours)
            ids << t.id;
    for (int id : ids)
        emit tacheChangee(id);
}

void FileExport::demarrer(int premiere)
{
    m_demarree = true;
    if (!m_enCours)
        suivante(premiere);
    signalerAttente();
}

void FileExport::finirPuisArreter()
{
    if (!m_enCours)
        return;
    m_demarree = false; // suivante() ne lancera plus rien ; le fichier en cours n'est pas touché
    jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "file : finir le fichier en cours puis attendre");
    signalerAttente();
}

void FileExport::arreterFile(bool finir)
{
    if (Tache *t = trouver(m_enCours); t && m_processus) {
        if (t->etat == Etat::EnPause)
            pauser(t->id, false); // pour la finir, ou pour que l'arrêt se fasse normalement
        if (!finir) {
            t->remettre = true;
            m_processus->kill(); // termine() la remet en attente
        }
    }
    m_demarree = false; // après la reprise, qui redémarre la file
    for (Tache &t : m_taches)
        if (t.etat == Etat::EnPause) {
            t.etat = Etat::Attente;
            t.commencee = false;
        }
    jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "file arrêtée (%s)", finir ? "après le fichier en cours" : "tout de suite");
    signalerAttente();
    enregistrerListe();
}

int FileExport::enAttente() const
{
    return int(std::count_if(m_taches.begin(), m_taches.end(), [](const Tache &t) { return t.etat == Etat::Attente; }));
}

bool FileExport::calcule() const
{
    const Tache *t = m_enCours ? tache(m_enCours) : nullptr;
    return t && t->etat == Etat::EnCours;
}

bool FileExport::attendDemarrage() const
{
    return !m_demarree && !m_enCours && enAttente() > 0;
}

bool FileExport::finitPuisArrete() const
{
    return !m_demarree && m_enCours;
}

bool FileExport::enPause() const
{
    for (const auto &t : m_taches)
        if (t.etat == Etat::EnPause)
            return true;
    return false;
}

QStringList FileExport::fichiersEnFile() const
{
    QStringList r;
    for (const auto &t : m_taches)
        if (t.etat == Etat::Attente || t.etat == Etat::EnCours || t.etat == Etat::EnPause)
            r << QDir::cleanPath(t.fichier);
    return r;
}

bool FileExport::modifiable(int id) const
{
    const Tache *t = tache(id);
    return t && QFileInfo::exists(t->montage) && !(t->etat == Etat::Annule && t->id == m_enCours);
}

bool FileExport::refaisable(int id) const
{
    const Tache *t = tache(id);
    return t && (t->etat == Etat::Fini || t->etat == Etat::Erreur || t->etat == Etat::Annule) && modifiable(id);
}

bool FileExport::refaire(int id)
{
    if (!refaisable(id))
        return false;
    const Tache t = *tache(id);
    if (!modifier(id, t.fichier, t.proprietes, t.prereglage, t.reglages))
        return false;
    if (!m_enCours) // demandée à la main : pas besoin de « Démarrer » en plus
        demarrer(id);
    return true;
}

bool FileExport::modifier(int id, const QString &fichier, const QStringList &proprietes, const QString &prereglage,
                          const QJsonObject &reglages)
{
    Tache *t = trouver(id);
    if (!t || !modifiable(id))
        return false;
    t->fichier = fichier;
    t->proprietes = proprietes;
    t->prereglage = prereglage;
    t->reglages = reglages;
    t->erreur.clear();
    t->image = t->total = 0;
    t->pauseMs = 0;
    jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation modifiée (%s)", (QStringLiteral(".") + QFileInfo(fichier).suffix().toLower()).toUtf8().constData());
    if (t->id == m_enCours && m_processus) { // en cours (ou en pause) : arrêtée puis relancée par termine()
        if (t->etat == Etat::EnPause)
            suspendreProcessus(m_processus->processId(), false);
        t->etat = Etat::EnCours;
        t->relancer = true;
        m_processus->kill();
    } else {
        t->etat = Etat::Attente;
        t->commencee = false;
    }
    emit tacheChangee(id);
    if (!m_enCours)
        suivante();
    enregistrerListe();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// File enregistrée (.pixfile) : tenue à jour toute seule (chrypox, 20/12/2026). Fichier choisi par l'utilisateur, ou
// fichier automatique dans les sauvegardes ; un seul Pixane Video à la fois l'écrit (verrou).

static QJsonObject lireFile(const QString &fichier)
{
    QFile f(fichier);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

static QString dossierMontages(const QString &fichier)
{
    const QFileInfo fi(fichier);
    return fi.absolutePath() + QLatin1Char('/') + fi.completeBaseName() + QStringLiteral("-montages");
}

// copies de montages faites par nous (anciens noms : 001.mlt) que le fichier ne cite plus
static void effacerMontages(const QString &dossier, const QSet<QString> &gardes)
{
    static const QRegularExpression notre(QStringLiteral("^(\\d{3}|m-[0-9a-f]{16})\\.mlt$"));
    QDir d(dossier);
    for (const QString &n : d.entryList({QStringLiteral("*.mlt"), QStringLiteral("*.mlt.pixvid")}, QDir::Files)) {
        const QString montage = n.endsWith(QLatin1String(".pixvid")) ? n.chopped(7) : n; // copie du projet : suit son montage
        if (notre.match(montage).hasMatch() && !gardes.contains(montage))
            d.remove(n);
    }
    if (gardes.isEmpty())
        QDir().rmdir(dossier); // seulement s'il est vide
}

static void effacerFile(const QString &fichier)
{
    if (QFile::remove(fichier))
        effacerMontages(dossierMontages(fichier), {});
}

static QLockFile *prendreVerrou(const QString &fichier, bool *ailleurs = nullptr)
{
    auto *v = new QLockFile(fichier + QStringLiteral(".verrou"));
    v->setStaleLockTime(0);
    if (v->tryLock(0))
        return v;
    if (ailleurs)
        *ailleurs = v->error() == QLockFile::LockFailedError;
    delete v;
    return nullptr;
}

int FileExport::nombreDansFile(const QString &fichier)
{
    return int(lireFile(fichier).value("exportations").toArray().size());
}

bool FileExport::resteAFinir() const
{
    return std::any_of(m_taches.begin(), m_taches.end(), [](const Tache &t) {
        return t.etat != Etat::Fini && t.etat != Etat::Annule && QFileInfo::exists(t.montage);
    });
}

bool FileExport::ecrireFile(const QString &fichier, QString *erreur) const
{
    const QString dossier = dossierMontages(fichier);
    QJsonArray a;
    QSet<QString> copies;
    for (const Tache &t : m_taches) {
        if (t.etat == Etat::Fini || t.etat == Etat::Annule)
            continue;
        QFile m(t.montage);
        if (!m.open(QIODevice::ReadOnly))
            continue;
        // nom tiré du contenu : une copie citée par le fichier n'est jamais réécrite (une coupure ne peut pas l'abîmer)
        QCryptographicHash h(QCryptographicHash::Sha1);
        h.addData(&m);
        const qint64 taille = m.size();
        m.close();
        const QString copie = QStringLiteral("m-%1.mlt").arg(QString::fromLatin1(h.result().toHex().left(16)));
        const QString chemin = dossier + QLatin1Char('/') + copie;
        if (!QFileInfo::exists(chemin) || QFileInfo(chemin).size() != taille) {
            QDir().mkpath(dossier);
            QFile::remove(chemin);
            if (!QFile::copy(t.montage, chemin)) {
                if (erreur)
                    *erreur = tr("Impossible de recopier le montage dans %1.").arg(QDir::toNativeSeparators(dossier));
                return false;
            }
        }
        copies.insert(copie);
        if (const QString projet = projetDe(t.montage); QFileInfo::exists(projet)) { // pour « Modifier le montage »
            const QString cp = projetDe(chemin);
            if (!QFileInfo::exists(cp) || QFileInfo(cp).size() != QFileInfo(projet).size()) {
                QFile::remove(cp);
                QFile::copy(projet, cp);
            }
        }
        a.append(QJsonObject{{"fichier", t.fichier},
                             {"montage", copie},
                             {"proprietes", QJsonArray::fromStringList(t.proprietes)},
                             {"prereglage", t.prereglage},
                             {"reglages", t.reglages},
                             {"pause", t.etat == Etat::EnPause}});
    }
    QSaveFile f(fichier);
    if (!f.open(QIODevice::WriteOnly)
        || f.write(QJsonDocument(QJsonObject{{"pixane", "file d'exportation"}, {"version", 1},
                                             {"dossier_montages", QFileInfo(dossier).fileName()}, {"exportations", a}})
                       .toJson())
               < 0
        || !f.commit()) {
        if (erreur)
            *erreur = tr("Impossible d'écrire « %1 ».").arg(QDir::toNativeSeparators(fichier));
        return false;
    }
    effacerMontages(dossier, copies); // après l'écriture : l'ancien fichier restait bon jusque-là
    return true;
}

void FileExport::activerFileAuto(const QString &dossier)
{
    m_dossierAuto = QDir::cleanPath(dossier);
}

bool FileExport::estAuto(const QString &fichier) const
{
    return !fichier.isEmpty() && !m_dossierAuto.isEmpty()
           && QDir::cleanPath(QFileInfo(fichier).absolutePath()).compare(m_dossierAuto, Qt::CaseInsensitive) == 0;
}

void FileExport::attacherFile(const QString &fichier, QLockFile *verrou)
{
    const QString ancien = m_fichierFile;
    delete m_verrouFile;
    m_verrouFile = verrou;
    m_fichierFile = fichier;
    m_erreurFile.clear();
    if (!ancien.isEmpty() && ancien != fichier && estAuto(ancien)) // son contenu passe dans le nouveau
        effacerFile(ancien);
    emit fileGardeeChangee();
}

void FileExport::programmerFile()
{
    if (!m_fichierFile.isEmpty() || !m_dossierAuto.isEmpty())
        m_minuterieFile.start();
}

void FileExport::majFile()
{
    m_minuterieFile.stop();
    const bool reste = resteAFinir();
    if (m_fichierFile.isEmpty()) {
        if (!reste || m_dossierAuto.isEmpty())
            return;
        QDir().mkpath(m_dossierAuto);
        const QVector<FileGardee> anciennes = filesAuto(); // les 10 plus récentes suffisent
        for (int n = 9; n < anciennes.size(); ++n)
            effacerFile(anciennes[n].fichier);
        const QString base = m_dossierAuto + QLatin1Char('/') + tr("Exportations") + QLatin1Char(' ')
                             + QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH'h'mm'm'ss"));
        for (int n = 1; n < 100 && m_fichierFile.isEmpty(); ++n) {
            const QString f = base + (n > 1 ? QStringLiteral(" (%1)").arg(n) : QString()) + QStringLiteral(".pixfile");
            if (!QFileInfo::exists(f))
                if (QLockFile *v = prendreVerrou(f))
                    attacherFile(f, v);
        }
        if (m_fichierFile.isEmpty()) {
            m_erreurFile = tr("Impossible d'écrire « %1 ».").arg(QDir::toNativeSeparators(m_dossierAuto));
            emit fileGardeeChangee();
            return;
        }
    }
    if (!reste && estAuto(m_fichierFile)) { // tout est fini : plus rien à garder
        effacerFile(m_fichierFile);
        delete m_verrouFile;
        m_verrouFile = nullptr;
        m_fichierFile.clear();
        m_erreurFile.clear();
        emit fileGardeeChangee();
        return;
    }
    QString err;
    ecrireFile(m_fichierFile, &err);
    if (err != m_erreurFile) {
        m_erreurFile = err;
        if (!err.isEmpty())
            jb::ecrire(jb::Partie::Exportation, jb::Niveau::Erreur, "liste d'exportation pas enregistrée");
        emit fileGardeeChangee();
    }
}

void FileExport::cloreFile()
{
    if (m_minuterieFile.isActive())
        majFile();
    delete m_verrouFile;
    m_verrouFile = nullptr;
    m_fichierFile.clear();
    m_dossierAuto.clear(); // plus rien n'est écrit : le fichier reste comme il est
}

QVector<FileExport::FileGardee> FileExport::filesAuto() const
{
    QVector<FileGardee> r;
    if (m_dossierAuto.isEmpty())
        return r;
    for (const QFileInfo &i : QDir(m_dossierAuto).entryInfoList({QStringLiteral("*.pixfile")}, QDir::Files, QDir::Time)) {
        const QString f = i.absoluteFilePath();
        if (f == m_fichierFile)
            continue;
        QLockFile *v = prendreVerrou(f);
        if (!v) // un autre Pixane Video ouvert s'en sert
            continue;
        delete v;
        if (const int n = nombreDansFile(f); n > 0)
            r.append({f, i.lastModified(), n});
    }
    return r;
}

bool FileExport::enregistrerFile(const QString &fichier, QString *erreur)
{
    const QString f = QFileInfo(fichier).absoluteFilePath();
    if (!resteAFinir()) {
        if (erreur)
            *erreur = tr("Aucune exportation à finir dans la file.");
        return false;
    }
    if (f == m_fichierFile)
        return ecrireFile(f, erreur);
    bool ailleurs = false;
    QLockFile *v = prendreVerrou(f, &ailleurs);
    if (ailleurs) {
        if (erreur)
            *erreur = tr("Cette file est déjà utilisée par un autre Pixane Video ouvert.");
        return false;
    }
    if (!ecrireFile(f, erreur)) {
        delete v;
        return false;
    }
    if (v)
        attacherFile(f, v);
    return true;
}

int FileExport::ouvrirFile(const QString &fichier, QString *erreur)
{
    const QString chemin = QFileInfo(fichier).absoluteFilePath();
    const bool occupee = occupe();
    if (chemin == m_fichierFile && resteAFinir()) {
        if (erreur)
            *erreur = tr("Cette file est déjà ouverte.");
        return 0;
    }
    const QJsonObject racine = lireFile(chemin);
    const QJsonArray a = racine.value("exportations").toArray();
    if (a.isEmpty()) {
        if (erreur)
            *erreur = racine.contains("exportations") ? tr("Toutes les exportations de cette file sont déjà finies.")
                                                      : tr("Ce fichier ne contient pas de file d'exportation.");
        return 0;
    }
    const QString dossier = QFileInfo(chemin).absolutePath() + QLatin1Char('/') + racine.value("dossier_montages").toString();
    const QString travail = dossiers::travail(QStringLiteral("exports"));
    int n = 0;
    for (const QJsonValue &v : a) {
        const QJsonObject o = v.toObject();
        const QString source = dossier + QLatin1Char('/') + o.value("montage").toString();
        const QString montage = travail + QStringLiteral("/file-%1-%2-%3.mlt")
                                              .arg(QCoreApplication::applicationPid())
                                              .arg(QDateTime::currentMSecsSinceEpoch())
                                              .arg(n);
        if (!QFile::copy(source, montage))
            continue;
        QFile::copy(projetDe(source), projetDe(montage)); // copie du projet, s'il y en a une
        QStringList proprietes;
        for (const QJsonValue &p : o.value("proprietes").toArray())
            proprietes << p.toString();
        const int id = ajouter(o.value("fichier").toString(), montage, proprietes, o.value("prereglage").toString(),
                               o.value("reglages").toObject());
        if (o.value("pause").toBool())
            pauser(id, true);
        ++n;
    }
    if (!n && erreur)
        *erreur = tr("Les montages de cette file sont introuvables (dossier « %1 »).").arg(QDir::toNativeSeparators(dossier));
    if (n == a.size()) // incomplète : le fichier n'est pas touché, pour ne pas en perdre une partie
        adopterFile(chemin, !occupee);
    return n;
}

// Les exportations de ce fichier sont dans la file : il est tenu à jour ; si la file en garde déjà un autre, c'est dans
// celui-là qu'elles vont (et un fichier automatique devenu inutile est effacé).
void FileExport::adopterFile(const QString &fichier, bool libre)
{
    if (fichier == m_fichierFile)
        return;
    QLockFile *v = prendreVerrou(fichier);
    if (!v)
        return;
    if (libre || m_fichierFile.isEmpty()) {
        attacherFile(fichier, v);
        programmerFile();
        return;
    }
    majFile();
    const bool inutile = estAuto(fichier) && m_erreurFile.isEmpty() && !m_fichierFile.isEmpty();
    delete v;
    if (inutile)
        effacerFile(fichier);
}

void FileExport::suivante(int premiere)
{
    if (!m_demarree || m_preparation) // attend « Démarrer », ou une exportation est en train de partir
        return;
    Tache *t = trouver(premiere);
    if (t && t->etat != Etat::Attente)
        t = nullptr;
    for (auto &x : m_taches) {
        if (t)
            break;
        if (x.etat == Etat::Attente)
            t = &x;
    }
    if (!t) { // plus rien à faire : la prochaine exportation ajoutée attendra « Démarrer »
        m_demarree = false;
        return;
    }
    m_enCours = t->id;
    m_journal.clear();
    t->etat = Etat::EnCours;
    t->debutMs = m_horloge.elapsed();
    // tous les fichiers du montage sont-ils là ? (le calcul d'un titre de Pixane Motion laisse vivre la fenêtre : la liste
    // peut changer entre-temps)
    {
        const int id = t->id;
        const QString montage = t->montage;
        QString erreur;
        const QPointer<FileExport> moi(this);
        m_preparation = true;
        emit tacheChangee(id);
        const bool pret = !QFileInfo::exists(montage) || exportation::preparerMontage(montage, &erreur);
        if (!moi)
            return;
        m_preparation = false;
        t = trouver(id);
        if (!t || t->etat != Etat::EnCours || !pret) {
            m_enCours = 0;
            if (t && t->etat == Etat::EnCours) {
                t->etat = Etat::Erreur;
                t->erreur = erreur;
                t->finLe = QDateTime::currentMSecsSinceEpoch();
                emit tacheChangee(id);
            }
            suivante();
            enregistrerListe();
            return;
        }
        m_proteges.remove(id); // des fichiers ont pu être refaits : tenus eux aussi
        proteger();
    }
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
    jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation : début (%s ; %s)", (QStringLiteral(".") + QFileInfo(t->fichier).suffix().toLower()).toUtf8().constData(), qUtf8Printable(t->proprietes.join(QLatin1Char(' '))));
    m_processus->start(exportation::programme(), QStringList{t->montage, t->fichier} + t->proprietes);
    exportation::attacherAuLogiciel(m_processus->processId());
    emit tacheChangee(t->id);
    enregistrerListe();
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
    if (t && t->relancer) { // modifiée pendant le calcul : le fichier commencé est effacé, elle repart
        t->relancer = false;
        t->etat = Etat::Attente;
        t->image = t->total = 0;
        QFile::remove(t->fichier);
        exportation::effacerPassages(t->fichier);
        emit tacheChangee(t->id);
        const bool suite = m_demarree; // « Modifier… » pendant « finir puis arrêter » : celle-ci repart, pas les suivantes
        m_demarree = true;
        suivante(t->id);
        m_demarree = suite;
        enregistrerListe();
        return;
    }
    if (t && t->remettre) {
        t->remettre = false;
        if (code != 0 && t->etat == Etat::EnCours) { // (code 0 : elle s'est finie juste avant l'arrêt)
            t->etat = Etat::Attente;
            t->commencee = false;
            t->image = t->total = 0;
            t->pauseMs = 0;
            QFile::remove(t->fichier);
            exportation::effacerPassages(t->fichier);
            emit tacheChangee(t->id);
            suivante(); // seulement si « Démarrer » a été cliqué entre-temps
            signalerAttente();
            enregistrerListe();
            return;
        }
    }
    if (t) {
        // montage gardé tant que la tâche est dans la liste (« Modifier… », « Refaire ») ; effacé en la retirant
        t->dureeMs = m_horloge.elapsed() - t->debutMs - t->pauseMs;
        t->finLe = QDateTime::currentMSecsSinceEpoch();
        if (t->etat == Etat::Annule) {
            jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation arrêtée (%s)", (QStringLiteral(".") + QFileInfo(t->fichier).suffix().toLower()).toUtf8().constData());
            QFile::remove(t->fichier); // fichier commencé : inutilisable
            exportation::effacerPassages(t->fichier); // son recopié : image encodée d'abord
        } else if (code == 0) {
            jb::ecrire(jb::Partie::Exportation, jb::Niveau::Info, "exportation finie en %.1f s (%s, %.1f Mo)", t->dureeMs / 1000.0, (QStringLiteral(".") + QFileInfo(t->fichier).suffix().toLower()).toUtf8().constData(), QFileInfo(t->fichier).size() / 1048576.0);
            t->etat = Etat::Fini;
            t->image = t->total;
            if (!t->reglages.isEmpty()) { // vitesse retenue : durée annoncée la prochaine fois
                QSize taille;
                double rapport = 0, ips = 0;
                int images = 0;
                if (exportation::profilMontage(t->montage, &taille, &rapport, &ips, &images))
                    exportation::noterVitesse(exportation::Reglages::depuis(t->reglages), taille, images, t->dureeMs);
            }
            t->controle.clear();
            if (const QString voulu = t->reglages.value("lumiere").toString(); !voulu.isEmpty()) { // HDR : fichier relu
                const hdr::Infos lu = hdr::lire(t->fichier);
                t->controle = lu.genre == voulu && lu.bits >= 10
                                  ? tr("%1 vérifié").arg(hdr::nom(voulu))
                                  : tr("Attention : le fichier n'est pas reconnu comme %1").arg(hdr::nom(voulu));
            }
        } else {
            t->etat = Etat::Erreur;
            QStringList lignes = m_journal.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            while (lignes.size() > 6)
                lignes.removeFirst();
            t->erreur = lignes.join(QLatin1Char('\n')).trimmed();
            if (code == 4) { // pixane-export : l'encodeur d'images n'a pas voulu s'ouvrir
                QSize taille;
                double rapport = 0, ips = 0;
                int images = 0;
                exportation::profilMontage(t->montage, &taille, &rapport, &ips, &images);
                t->erreur = tr("Ce format ne sait pas faire une image de cette taille (montage : %1 × %2). Choisissez une taille plus petite, ou un autre format (H.265 va jusqu'à 8192 pixels, H.264 souvent 4096).").arg(taille.width()).arg(taille.height())
                            + QLatin1Char('\n') + t->erreur;
            }
            if (code == 5) // pixane-export : 5.1 impossible à créer
                t->erreur = tr("Le 5.1 n'a pas pu être créé. Vérifiez la place sur le disque, ou choisissez « Calcul simple » à la place de l'IA.")
                            + QLatin1Char('\n') + t->erreur;
            jb::ecrire(jb::Partie::Exportation, jb::Niveau::Erreur, "exportation en échec (code %d, %s)\n%s", code, (QStringLiteral(".") + QFileInfo(t->fichier).suffix().toLower()).toUtf8().constData(), qUtf8Printable(m_journal.right(3000)));
            QFile::remove(t->fichier);
            exportation::effacerPassages(t->fichier);
        }
        emit tacheChangee(t->id);
    }
    suivante();
    enregistrerListe();
}

void FileExport::annuler(int id)
{
    Tache *t = trouver(id);
    if (!t)
        return;
    if (t->etat == Etat::Attente || (t->etat == Etat::EnPause && t->id != m_enCours)) {
        t->etat = Etat::Annule; // montage gardé pour « Refaire », effacé en retirant la ligne
        emit tacheChangee(id);
        enregistrerListe();
    } else if (m_preparation && t->id == m_enCours) { // pas encore lancée : suivante() la laissera
        t->etat = Etat::Annule;
        emit tacheChangee(id);
    } else if ((t->etat == Etat::EnCours || t->etat == Etat::EnPause) && m_processus && t->id == m_enCours) {
        t->etat = Etat::Annule;
        m_processus->kill(); // termine() suivra (un processus suspendu s'arrête aussi)
    }
}

void FileExport::retirer(int id)
{
    for (int i = 0; i < m_taches.size(); ++i)
        if (m_taches[i].id == id) {
            if (id == m_enCours) // arrêt pas encore fini : termine() doit effacer le fichier commencé
                return;
            if (m_taches[i].etat == Etat::EnCours || m_taches[i].etat == Etat::Attente || m_taches[i].etat == Etat::EnPause)
                return;
            effacerMontage(m_taches[i].montage);
            m_taches.removeAt(i);
            programmerFile(); // une exportation en échec y était encore
            enregistrerListe(); // ligne finie gardée : oubliée aussi
            emit tacheRetiree(id);
            return;
        }
}

void FileExport::toutArreter()
{
    cloreFile(); // la file enregistrée garde ce qui n'est pas fini
    if (m_garder) // « reprendre au prochain démarrage » : montages et liste gardés
        return;
    const bool garder = garderFinies();
    for (auto &t : m_taches)
        if (t.etat != Etat::EnCours) {
            if (t.etat == Etat::Attente || t.etat == Etat::EnPause)
                t.etat = Etat::Annule;
            if (garder && (t.etat == Etat::Fini || t.etat == Etat::Erreur) && t.finLe > 0)
                continue; // ligne finie gardée (enregistrerListe, plus bas)
            if (t.id != m_enCours)
                effacerMontage(t.montage);
        }
    if (m_processus) {
        if (Tache *t = trouver(m_enCours))
            t->etat = Etat::Annule;
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        if (Tache *t = trouver(m_enCours)) {
            effacerMontage(t->montage);
            QFile::remove(t->fichier);
        }
        delete m_processus;
        m_processus = nullptr;
        m_enCours = 0;
    }
    enregistrerListe();
}

QString FileExport::tempsRestant(const Tache &t) const
{
    if (t.etat != Etat::EnCours || t.image < 10 || t.total <= 0)
        return {};
    const qint64 ecoule = m_horloge.elapsed() - t.debutMs - t.pauseMs;
    const qint64 reste = ecoule * (t.total - t.image) / t.image / 1000; // secondes
    if (reste >= 3600)
        return tr("environ %1 h %2 min").arg(reste / 3600).arg((reste % 3600) / 60, 2, 10, QLatin1Char('0'));
    if (reste >= 60)
        return tr("environ %1 min %2 s").arg(reste / 60).arg(reste % 60, 2, 10, QLatin1Char('0'));
    return tr("environ %1 s").arg(std::max<qint64>(1, reste));
}
