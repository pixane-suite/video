#include "copie_transparente.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
struct Fermer {
    void operator()(AVFormatContext *c) const { avformat_close_input(&c); }
    void operator()(AVCodecContext *c) const { avcodec_free_context(&c); }
    void operator()(AVFrame *f) const { av_frame_free(&f); }
    void operator()(AVPacket *p) const { av_packet_free(&p); }
    void operator()(SwsContext *s) const { sws_freeContext(s); }
};
struct FermerSortie {
    void operator()(AVFormatContext *c) const
    {
        if (c->pb)
            avio_closep(&c->pb);
        avformat_free_context(c);
    }
};
} // namespace

bool copierTransparente(const std::string &source, const std::string &sortie, int hauteur, std::string &erreur)
{
    auto rate = [&erreur](const char *quoi) {
        erreur = quoi;
        return false;
    };
    AVFormatContext *brut = nullptr;
    if (avformat_open_input(&brut, source.c_str(), nullptr, nullptr) < 0)
        return rate("ouverture");
    std::unique_ptr<AVFormatContext, Fermer> entree(brut);
    if (avformat_find_stream_info(entree.get(), nullptr) < 0)
        return rate("flux");
    const AVCodec *codec = nullptr;
    const int n = av_find_best_stream(entree.get(), AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (n < 0 || !codec)
        return rate("pas d'image");
    AVStream *flux = entree->streams[n];
    // WebM : la transparence n'est lue que par le décodeur de libvpx (comme dans MLT)
    const AVDictionaryEntry *alpha = av_dict_get(flux->metadata, "alpha_mode", nullptr, 0);
    if (alpha && std::strcmp(alpha->value, "1") == 0) {
        const char *nom = flux->codecpar->codec_id == AV_CODEC_ID_VP9 ? "libvpx-vp9" : "libvpx";
        if (const AVCodec *vpx = avcodec_find_decoder_by_name(nom); vpx && vpx->id == flux->codecpar->codec_id)
            codec = vpx;
    }
    std::unique_ptr<AVCodecContext, Fermer> dec(avcodec_alloc_context3(codec));
    if (!dec || avcodec_parameters_to_context(dec.get(), flux->codecpar) < 0)
        return rate("decodeur");
    dec->thread_count = 0;
    dec->pkt_timebase = flux->time_base;
    if (avcodec_open2(dec.get(), codec, nullptr) < 0 || dec->width <= 0 || dec->height <= 0)
        return rate("decodeur");

    const int h = hauteur - hauteur % 2;
    int l = int(std::lround(h * double(dec->width) / dec->height));
    l = std::max(2, l - l % 2);
    const AVCodec *qtrle = avcodec_find_encoder(AV_CODEC_ID_QTRLE);
    std::unique_ptr<AVCodecContext, Fermer> enc(qtrle ? avcodec_alloc_context3(qtrle) : nullptr);
    if (!enc)
        return rate("encodeur");
    AVRational cadence = av_guess_frame_rate(entree.get(), flux, nullptr);
    if (cadence.num <= 0 || cadence.den <= 0)
        cadence = {25, 1};
    enc->width = l;
    enc->height = h;
    enc->pix_fmt = AV_PIX_FMT_ARGB;
    enc->time_base = av_inv_q(cadence);
    enc->framerate = cadence;
    enc->gop_size = 12; // images clés rapprochées pour se déplacer vite
    AVFormatContext *brutSortie = nullptr;
    if (avformat_alloc_output_context2(&brutSortie, nullptr, "mov", sortie.c_str()) < 0)
        return rate("sortie");
    std::unique_ptr<AVFormatContext, FermerSortie> cible(brutSortie);
    if (cible->oformat->flags & AVFMT_GLOBALHEADER)
        enc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    if (avcodec_open2(enc.get(), qtrle, nullptr) < 0)
        return rate("encodeur");
    AVStream *vers = avformat_new_stream(cible.get(), nullptr);
    if (!vers || avcodec_parameters_from_context(vers->codecpar, enc.get()) < 0)
        return rate("sortie");
    vers->time_base = enc->time_base;
    vers->avg_frame_rate = cadence;
    if (avio_open(&cible->pb, sortie.c_str(), AVIO_FLAG_WRITE) < 0 || avformat_write_header(cible.get(), nullptr) < 0)
        return rate("ecriture");

    std::unique_ptr<AVFrame, Fermer> image(av_frame_alloc()), petite(av_frame_alloc());
    std::unique_ptr<AVPacket, Fermer> paquet(av_packet_alloc()), ecrit(av_packet_alloc());
    std::unique_ptr<SwsContext, Fermer> reduire;
    int sl = 0, sh = 0, sf = -1;
    const int64_t debut = flux->start_time == AV_NOPTS_VALUE ? 0 : flux->start_time;
    const int64_t total = flux->nb_frames > 0 ? flux->nb_frames
                          : entree->duration > 0 ? int64_t(entree->duration * av_q2d(cadence) / AV_TIME_BASE) : 1;
    int64_t dernier = -1, faites = 0;

    auto vider = [&]() {
        while (avcodec_receive_packet(enc.get(), ecrit.get()) == 0) {
            av_packet_rescale_ts(ecrit.get(), enc->time_base, vers->time_base);
            ecrit->stream_index = 0;
            if (av_interleaved_write_frame(cible.get(), ecrit.get()) < 0)
                return false;
        }
        return true;
    };
    auto recevoir = [&]() {
        while (avcodec_receive_frame(dec.get(), image.get()) == 0) {
            if (!reduire || sl != image->width || sh != image->height || sf != image->format) {
                reduire.reset(sws_alloc_context());
                if (!reduire)
                    return false;
                av_opt_set_int(reduire.get(), "srcw", image->width, 0);
                av_opt_set_int(reduire.get(), "srch", image->height, 0);
                av_opt_set_int(reduire.get(), "src_format", image->format, 0);
                av_opt_set_int(reduire.get(), "dstw", l, 0);
                av_opt_set_int(reduire.get(), "dsth", h, 0);
                av_opt_set_int(reduire.get(), "dst_format", enc->pix_fmt, 0);
                av_opt_set_int(reduire.get(), "sws_flags", SWS_AREA, 0);
                av_opt_set_int(reduire.get(), "threads", 4, 0);
                // couleurs : 709 dès la HD, comme MLT quand le fichier ne dit rien
                const bool hd = image->colorspace == AVCOL_SPC_BT709
                                || (image->colorspace == AVCOL_SPC_UNSPECIFIED && image->height > 576);
                const int *t = sws_getCoefficients(hd ? SWS_CS_ITU709 : SWS_CS_ITU601);
                sws_setColorspaceDetails(reduire.get(), t, image->color_range == AVCOL_RANGE_JPEG, t, 1, 0, 1 << 16, 1 << 16);
                if (sws_init_context(reduire.get(), nullptr, nullptr) < 0)
                    return false;
                sl = image->width;
                sh = image->height;
                sf = image->format;
            }
            av_frame_unref(petite.get());
            petite->width = l;
            petite->height = h;
            petite->format = enc->pix_fmt;
            if (av_frame_get_buffer(petite.get(), 0) < 0 || sws_scale_frame(reduire.get(), petite.get(), image.get()) < 0)
                return false;
            const int64_t pts = image->best_effort_timestamp;
            int64_t t = pts == AV_NOPTS_VALUE ? dernier + 1 : av_rescale_q(pts - debut, flux->time_base, enc->time_base);
            t = std::max(t, dernier + 1);
            petite->pts = dernier = t;
            if (avcodec_send_frame(enc.get(), petite.get()) < 0 || !vider())
                return false;
            if (++faites % 10 == 0)
                std::printf("progression %lld %lld\n", static_cast<long long>(std::min(faites, total)), static_cast<long long>(total));
        }
        return true;
    };
    while (av_read_frame(entree.get(), paquet.get()) >= 0) {
        const bool ici = paquet->stream_index == n;
        if (ici)
            avcodec_send_packet(dec.get(), paquet.get()); // un paquet abîmé : l'image est sautée
        av_packet_unref(paquet.get());
        if (ici && !recevoir())
            return rate("image");
    }
    avcodec_send_packet(dec.get(), nullptr);
    if (!recevoir())
        return rate("image");
    avcodec_send_frame(enc.get(), nullptr);
    if (!vider() || av_write_trailer(cible.get()) < 0 || faites == 0)
        return rate("ecriture");
    return true;
}
