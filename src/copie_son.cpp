#include "copie_son.h"

#include <cmath>

extern "C" {
#include <libavformat/avformat.h>
}

namespace {

struct Entree {
    AVFormatContext *f = nullptr;
    int flux = -1;
    ~Entree() { avformat_close_input(&f); }
    bool ouvrir(const std::string &chemin, AVMediaType type)
    {
        if (avformat_open_input(&f, chemin.c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(f, nullptr) < 0)
            return false;
        // le premier flux de ce type, comme MLT
        for (unsigned i = 0; i < f->nb_streams && flux < 0; ++i)
            if (f->streams[i]->codecpar->codec_type == type)
                flux = int(i);
        return flux >= 0;
    }
    AVStream *st() const { return f->streams[flux]; }
};

// Prochain paquet du flux ; false à la fin.
bool lire(Entree &e, AVPacket *p)
{
    while (av_read_frame(e.f, p) >= 0) {
        if (p->stream_index == e.flux)
            return true;
        av_packet_unref(p);
    }
    return false;
}

AVStream *flux(AVFormatContext *o, const Entree &e)
{
    AVStream *s = avformat_new_stream(o, nullptr);
    if (!s || avcodec_parameters_copy(s->codecpar, e.st()->codecpar) < 0)
        return nullptr;
    // la marque du codec dépend du conteneur : laissée au conteneur de sortie s'il ne connaît pas celle-ci
    const unsigned marque = s->codecpar->codec_tag;
    if (marque && o->oformat->codec_tag && av_codec_get_id(o->oformat->codec_tag, marque) != s->codecpar->codec_id)
        s->codecpar->codec_tag = 0;
    s->time_base = e.st()->time_base;
    return s;
}

} // namespace

bool copierSon(const std::string &video, const std::string &source, const MorceauSon &morceau, const std::string &sortie,
               const std::string &format, const std::string &movflags, std::string &erreur)
{
    Entree v, a;
    if (!v.ouvrir(video, AVMEDIA_TYPE_VIDEO)) {
        erreur = "image illisible";
        return false;
    }
    if (!a.ouvrir(source, AVMEDIA_TYPE_AUDIO)) {
        erreur = "son d'origine illisible";
        return false;
    }
    AVFormatContext *o = nullptr;
    if (avformat_alloc_output_context2(&o, nullptr, format.empty() ? nullptr : format.c_str(), sortie.c_str()) < 0 || !o) {
        erreur = "format de sortie";
        return false;
    }
    AVPacket *pv = av_packet_alloc(), *pa = av_packet_alloc();
    AVDictionary *options = nullptr;
    bool entete = false, ok = false;
    do {
        AVStream *sv = flux(o, v), *sa = flux(o, a);
        for (const char *cle : {"artist", "title", "date"}) // écrits avec l'image (cases de l'exportation)
            if (const AVDictionaryEntry *e = av_dict_get(v.f->metadata, cle, nullptr, 0))
                av_dict_set(&o->metadata, cle, e->value, 0);
        if (!sv || !sa)
            break;
        sv->avg_frame_rate = v.st()->avg_frame_rate;
        sv->r_frame_rate = v.st()->r_frame_rate;
        sv->sample_aspect_ratio = v.st()->sample_aspect_ratio;
        if (avio_open(&o->pb, sortie.c_str(), AVIO_FLAG_WRITE) < 0)
            break;
        if (!movflags.empty())
            av_dict_set(&options, "movflags", movflags.c_str(), 0);
        if (avformat_write_header(o, &options) < 0) {
            erreur = "ce son n'est pas accepté par ce format de fichier";
            break;
        }
        entete = true;

        // temps 0 du fichier d'origine : le début du fichier (comme MLT)
        const double depart = a.f->start_time != AV_NOPTS_VALUE ? a.f->start_time / double(AV_TIME_BASE) : 0.0;
        const AVRational tba = a.st()->time_base, tbv = v.st()->time_base;
        av_seek_frame(a.f, a.flux, int64_t((morceau.entree + depart - 0.5) / av_q2d(tba)), AVSEEK_FLAG_BACKWARD);
        const double decalage = morceau.debut - morceau.entree - depart;

        bool encoreV = lire(v, pv), encoreA = true;
        // paquet de son suivant qui est dans le morceau
        auto sonSuivant = [&] {
            while (lire(a, pa)) {
                const double t = pa->pts != AV_NOPTS_VALUE ? pa->pts * av_q2d(tba) - depart : -1e9;
                const double d = pa->duration * av_q2d(tba);
                if (t + d * 0.5 < morceau.entree) { // plus de la moitié avant le début : sauté
                    av_packet_unref(pa);
                    continue;
                }
                if (t + d * 0.5 > morceau.entree + morceau.duree) {
                    av_packet_unref(pa);
                    return false;
                }
                return true;
            }
            return false;
        };
        encoreA = sonSuivant();
        if (!encoreA) {
            erreur = "pas de son dans cette partie du fichier";
            break;
        }
        bool ecrit = true;
        while (ecrit && (encoreV || encoreA)) {
            const double tv = encoreV ? (pv->dts != AV_NOPTS_VALUE ? pv->dts : pv->pts) * av_q2d(tbv) : 1e18;
            const double ta = encoreA ? pa->pts * av_q2d(tba) + decalage : 1e18;
            if (tv <= ta) {
                av_packet_rescale_ts(pv, tbv, sv->time_base);
                pv->stream_index = sv->index;
                pv->pos = -1;
                ecrit = av_interleaved_write_frame(o, pv) >= 0;
                av_packet_unref(pv);
                encoreV = lire(v, pv);
            } else {
                const int64_t dec = int64_t(std::llround(decalage / av_q2d(tba)));
                pa->pts += dec;
                pa->dts = pa->pts;
                if (pa->pts < 0)
                    pa->pts = pa->dts = 0;
                av_packet_rescale_ts(pa, tba, sa->time_base);
                pa->stream_index = sa->index;
                pa->pos = -1;
                ecrit = av_interleaved_write_frame(o, pa) >= 0;
                av_packet_unref(pa);
                encoreA = sonSuivant();
            }
        }
        if (!ecrit) {
            erreur = "écriture impossible";
            break;
        }
        ok = av_write_trailer(o) >= 0;
        entete = false;
    } while (false);
    if (entete)
        av_write_trailer(o);
    av_dict_free(&options);
    av_packet_free(&pv);
    av_packet_free(&pa);
    if (o->pb)
        avio_closep(&o->pb);
    avformat_free_context(o);
    if (!ok && erreur.empty())
        erreur = "copie du son impossible";
    return ok;
}

bool aDuSon(const std::string &fichier)
{
    Entree e;
    if (!e.ouvrir(fichier, AVMEDIA_TYPE_AUDIO) || e.st()->codecpar->sample_rate <= 0)
        return false;
    AVPacket *p = av_packet_alloc();
    const bool ok = lire(e, p);
    av_packet_free(&p);
    return ok;
}
