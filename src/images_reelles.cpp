#include "images_reelles.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QMutex>

#include <algorithm>
#include <cmath>
#include <climits>

extern "C" {
#include <libavformat/avformat.h>
}

namespace imagesreelles {

namespace {

// durée réelle en secondes entre la première et la dernière image (-1 : inconnue)
double ecart(const QString &chemin)
{
    AVFormatContext *f = nullptr;
    if (avformat_open_input(&f, QDir::toNativeSeparators(chemin).toUtf8().constData(), nullptr, nullptr) < 0)
        return -1;
    double r = -1;
    if (avformat_find_stream_info(f, nullptr) >= 0) {
        const int v = av_find_best_stream(f, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        const AVStream *s = v >= 0 ? f->streams[v] : nullptr;
        if (s && !(s->disposition & AV_DISPOSITION_ATTACHED_PIC) && f->duration > 0) {
            AVPacket *p = av_packet_alloc();
            // première image : le plus petit temps parmi les premiers paquets (images B dans le désordre)
            int64_t premier = INT64_MAX;
            for (int n = 0; n < 64 && av_read_frame(f, p) >= 0; av_packet_unref(p)) {
                if (p->stream_index != v || p->pts == AV_NOPTS_VALUE)
                    continue;
                premier = std::min(premier, p->pts);
                ++n;
            }
            av_packet_unref(p);
            // dernière image : le plus grand temps parmi les paquets des dernières secondes
            int64_t dernier = INT64_MIN;
            for (double recul : {5.0, 30.0}) {
                const int64_t cible = f->start_time == AV_NOPTS_VALUE ? 0 : f->start_time;
                if (av_seek_frame(f, -1, cible + f->duration - int64_t(recul * AV_TIME_BASE), AVSEEK_FLAG_BACKWARD) < 0)
                    break;
                while (av_read_frame(f, p) >= 0) {
                    if (p->stream_index == v && p->pts != AV_NOPTS_VALUE)
                        dernier = std::max(dernier, p->pts);
                    av_packet_unref(p);
                }
                if (dernier != INT64_MIN)
                    break;
            }
            av_packet_free(&p);
            if (premier != INT64_MAX && dernier != INT64_MIN && dernier >= premier)
                r = double(dernier - premier) * av_q2d(s->time_base);
        }
    }
    avformat_close_input(&f);
    return r;
}

} // namespace

int compter(const QString &chemin, double ips)
{
    if (ips <= 0)
        return -1;
    static QMutex verrou;
    static QHash<QString, double> connus;
    const QFileInfo i(chemin);
    const QString cle = i.absoluteFilePath() + QLatin1Char('|') + QString::number(i.size()) + QLatin1Char('|')
                        + QString::number(i.lastModified().toMSecsSinceEpoch());
    double e;
    {
        QMutexLocker v(&verrou);
        auto it = connus.constFind(cle);
        if (it != connus.constEnd())
            e = *it;
        else
            e = connus[cle] = ecart(chemin);
    }
    if (e < 0)
        return -1;
    return int(std::floor(e * ips + 1e-3)) + 1;
}

int corriger(const QString &chemin, double ips, int longueurMlt)
{
    const int n = compter(chemin, ips);
    return n > 0 && n < longueurMlt ? n : longueurMlt;
}

} // namespace imagesreelles
