#include "hdr.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QMutex>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/mastering_display_metadata.h>
#include <libavutil/pixdesc.h>
}

#include <cmath>

namespace hdr {

namespace {
void retenir(Infos &r, const AVMasteringDisplayMetadata *m)
{
    if (!m || !m->has_primaries || !m->has_luminance)
        return;
    QStringList l;
    auto ajouter = [&l](AVRational v, int den) { l << QString::number(std::lround(av_q2d(v) * den)); };
    for (const auto &p : m->display_primaries)
        for (int k = 0; k < 2; ++k)
            ajouter(p[k], 50000);
    ajouter(m->white_point[0], 50000);
    ajouter(m->white_point[1], 50000);
    ajouter(m->min_luminance, 10000);
    ajouter(m->max_luminance, 10000);
    r.mastering = l.join(QLatin1Char(','));
}
void retenir(Infos &r, const AVContentLightMetadata *c)
{
    if (!c)
        return;
    r.maxCll = int(c->MaxCLL);
    r.maxFall = int(c->MaxFALL);
}

// la luminosité n'est parfois que dans les images (MKV) : lue sur la première
void lirePremiereImage(AVFormatContext *fc, const AVStream *s, Infos &r)
{
    const AVCodec *codec = avcodec_find_decoder(s->codecpar->codec_id);
    AVCodecContext *c = codec ? avcodec_alloc_context3(codec) : nullptr;
    if (!c)
        return;
    AVPacket *pk = av_packet_alloc();
    AVFrame *f = av_frame_alloc();
    c->thread_count = 1; // la première image sort tout de suite
    if (avcodec_parameters_to_context(c, s->codecpar) >= 0 && avcodec_open2(c, codec, nullptr) >= 0) {
        bool trouve = false;
        for (int n = 0; n < 400 && !trouve && av_read_frame(fc, pk) >= 0; ++n) {
            if (pk->stream_index == s->index && avcodec_send_packet(c, pk) >= 0)
                while (!trouve && avcodec_receive_frame(c, f) >= 0) {
                    if (const auto *d = av_frame_get_side_data(f, AV_FRAME_DATA_MASTERING_DISPLAY_METADATA))
                        retenir(r, reinterpret_cast<const AVMasteringDisplayMetadata *>(d->data));
                    if (const auto *d = av_frame_get_side_data(f, AV_FRAME_DATA_CONTENT_LIGHT_LEVEL))
                        retenir(r, reinterpret_cast<const AVContentLightMetadata *>(d->data));
                    trouve = true;
                }
            av_packet_unref(pk);
        }
    }
    av_frame_free(&f);
    av_packet_free(&pk);
    avcodec_free_context(&c);
}
} // namespace

Infos lire(const QString &chemin)
{
    struct Garde { qint64 taille; QDateTime date; Infos infos; };
    static QHash<QString, Garde> connus;
    static QMutex verrou;
    const QFileInfo fi(chemin);
    {
        const QMutexLocker garde(&verrou);
        const auto it = connus.constFind(chemin);
        if (it != connus.cend() && it->taille == fi.size() && it->date == fi.lastModified())
            return it->infos;
    }
    Infos r;
    AVFormatContext *fc = nullptr;
    if (avformat_open_input(&fc, QDir::toNativeSeparators(chemin).toUtf8().constData(), nullptr, nullptr) < 0)
        return r;
    if (avformat_find_stream_info(fc, nullptr) >= 0) {
        const int i = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (i >= 0) {
            const AVStream *s = fc->streams[i];
            const AVCodecParameters *c = s->codecpar;
            if (const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(AVPixelFormat(c->format)))
                r.bits = d->comp[0].depth;
            r.genre = c->color_trc == AVCOL_TRC_SMPTE2084      ? QStringLiteral("pq")
                      : c->color_trc == AVCOL_TRC_ARIB_STD_B67 ? QStringLiteral("hlg")
                                                                : QString();
            if (const auto *d = av_packet_side_data_get(c->coded_side_data, c->nb_coded_side_data,
                                                        AV_PKT_DATA_MASTERING_DISPLAY_METADATA))
                retenir(r, reinterpret_cast<const AVMasteringDisplayMetadata *>(d->data));
            if (const auto *d = av_packet_side_data_get(c->coded_side_data, c->nb_coded_side_data,
                                                        AV_PKT_DATA_CONTENT_LIGHT_LEVEL))
                retenir(r, reinterpret_cast<const AVContentLightMetadata *>(d->data));
            if (r.genre == QLatin1String("pq") && (r.mastering.isEmpty() || !r.maxCll))
                lirePremiereImage(fc, s, r);
        }
    }
    avformat_close_input(&fc);
    const QMutexLocker garde(&verrou);
    connus.insert(chemin, {fi.size(), fi.lastModified(), r});
    return r;
}

QString nom(const QString &genre)
{
    return genre == QLatin1String("pq")    ? QStringLiteral("HDR10")
           : genre == QLatin1String("hlg") ? QStringLiteral("HLG")
                                           : QStringLiteral("SDR");
}

QStringList Controle::proprietes() const
{
    QStringList p;
    if (genre != QLatin1String("pq")) // le HLG n'en a pas besoin
        return p;
    if (!mastering.isEmpty())
        p << "pixane.mastering=" + mastering;
    if (maxCll > 0)
        p << QStringLiteral("pixane.cll=%1,%2").arg(maxCll).arg(maxFall);
    return p;
}

QJsonObject Controle::json() const
{
    return {{"genre", genre}, {"bloque", QJsonArray::fromStringList(bloque)}, {"mastering", mastering},
            {"maxCll", maxCll}, {"maxFall", maxFall}, {"converti", converti}};
}

Controle Controle::depuis(const QJsonObject &o)
{
    Controle c;
    c.genre = o.value("genre").toString();
    for (const auto &v : o.value("bloque").toArray())
        c.bloque << v.toString();
    c.mastering = o.value("mastering").toString();
    c.maxCll = o.value("maxCll").toInt();
    c.maxFall = o.value("maxFall").toInt();
    c.converti = o.value("converti").toBool();
    return c;
}

} // namespace hdr
