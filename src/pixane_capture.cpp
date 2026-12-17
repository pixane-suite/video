// pixane-capture : enregistre l'écran (gdigrab) ou une webcam (DirectShow), avec ou sans micro, dans un fichier MKV.
// Image en H.264 par la carte graphique (NVENC, AMF, Quick Sync) ou OpenH264 ; son en PCM. FFmpeg LGPL (avdevice).
//
//   pixane-capture lister
//       -> lignes « ecran <x> <y> <l> <h> <principal 0|1> » (en pixels réels), « video <nom> » et « audio <nom> »
//          (appareils DirectShow)
//   pixane-capture enregistrer <sortie.mkv> ecran <x> <y> <l> <h> <ips> <souris 0|1> [audio <nom>]
//   pixane-capture enregistrer <sortie.mkv> webcam <nom> [audio <nom>]
//       -> « debut », puis « temps <secondes> » chaque seconde ; une ligne « q » (ou la fin de l'entrée standard)
//          arrête l'enregistrement ; « fini » ou « erreur … ».

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

std::string utf8(const wchar_t *t)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, t, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, t, -1, s.data(), n, nullptr, nullptr);
    return s;
}

std::atomic<bool> g_arret{false};
// capture de l'écran : souris notée à chaque image (« <fichier>.souris » : ms x y boutons, x et y dans l'image
// enregistrée ; boutons : 1 gauche, 2 droit), pour le zoom qui suit la souris dans Pixane Video
FILE *g_souris = nullptr;
int g_sourisX = 0, g_sourisY = 0;
std::mutex g_ecriture;

BOOL CALLBACK unEcran(HMONITOR m, HDC, LPRECT, LPARAM)
{
    MONITORINFO i{};
    i.cbSize = sizeof i;
    if (GetMonitorInfoW(m, &i))
        std::printf("ecran %ld %ld %ld %ld %d\n", i.rcMonitor.left, i.rcMonitor.top, i.rcMonitor.right - i.rcMonitor.left,
                    i.rcMonitor.bottom - i.rcMonitor.top, (i.dwFlags & MONITORINFOF_PRIMARY) ? 1 : 0);
    return TRUE;
}

int lister()
{
    EnumDisplayMonitors(nullptr, nullptr, unEcran, 0);
    const AVInputFormat *dshow = av_find_input_format("dshow");
    if (!dshow) {
        std::printf("erreur dshow\n");
        return 2;
    }
    AVDeviceInfoList *liste = nullptr;
    if (avdevice_list_input_sources(dshow, nullptr, nullptr, &liste) >= 0 && liste) {
        for (int i = 0; i < liste->nb_devices; ++i) {
            const AVDeviceInfo *d = liste->devices[i];
            bool video = false, audio = false;
            for (int k = 0; k < d->nb_media_types; ++k) {
                video = video || d->media_types[k] == AVMEDIA_TYPE_VIDEO;
                audio = audio || d->media_types[k] == AVMEDIA_TYPE_AUDIO;
            }
            if (video)
                std::printf("video %s\n", d->device_description);
            if (audio)
                std::printf("audio %s\n", d->device_description);
        }
        avdevice_free_list_devices(&liste);
    }
    std::printf("fini\n");
    return 0;
}

struct Entree {
    AVFormatContext *fmt = nullptr;
    AVCodecContext *dec = nullptr;
    int flux = -1;
    ~Entree()
    {
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
    }
    bool ouvrir(const char *format, const std::string &url, AVDictionary **options, AVMediaType genre)
    {
        const AVInputFormat *f = av_find_input_format(format);
        if (!f || avformat_open_input(&fmt, url.c_str(), f, options) < 0)
            return false;
        if (avformat_find_stream_info(fmt, nullptr) < 0)
            return false;
        flux = av_find_best_stream(fmt, genre, -1, -1, nullptr, 0);
        if (flux < 0)
            return false;
        const AVCodec *c = avcodec_find_decoder(fmt->streams[flux]->codecpar->codec_id);
        dec = c ? avcodec_alloc_context3(c) : nullptr;
        if (!dec || avcodec_parameters_to_context(dec, fmt->streams[flux]->codecpar) < 0)
            return false;
        dec->thread_count = 0;
        return avcodec_open2(dec, c, nullptr) >= 0;
    }
};

struct Sortie {
    AVFormatContext *fmt = nullptr;
    AVCodecContext *video = nullptr, *audio = nullptr;
    AVStream *fv = nullptr, *fa = nullptr;
    bool ecrire(AVCodecContext *enc, AVStream *st, AVFrame *image)
    {
        if (avcodec_send_frame(enc, image) < 0)
            return image == nullptr;
        AVPacket *p = av_packet_alloc();
        int r;
        while ((r = avcodec_receive_packet(enc, p)) >= 0) {
            av_packet_rescale_ts(p, enc->time_base, st->time_base);
            p->stream_index = st->index;
            std::lock_guard<std::mutex> v(g_ecriture);
            av_interleaved_write_frame(fmt, p);
        }
        av_packet_free(&p);
        return r == AVERROR(EAGAIN) || r == AVERROR_EOF;
    }
};

// Encodeur H.264 : carte graphique d'abord, sinon OpenH264.
AVCodecContext *encodeurVideo(int l, int h, int ips, AVPixelFormat &format)
{
    for (const char *nom : {"h264_nvenc", "h264_amf", "h264_qsv", "libopenh264"}) {
        const AVCodec *c = avcodec_find_encoder_by_name(nom);
        if (!c)
            continue;
        AVCodecContext *e = avcodec_alloc_context3(c);
        e->width = l;
        e->height = h;
        e->time_base = AVRational{1, 1000}; // millisecondes : images au rythme réel de la capture
        e->framerate = AVRational{ips, 1};
        e->pix_fmt = format = std::strcmp(nom, "h264_qsv") == 0 ? AV_PIX_FMT_NV12 : AV_PIX_FMT_YUV420P;
        e->colorspace = AVCOL_SPC_BT709; // écrites dans le fichier : couleurs justes dans tous les lecteurs
        e->color_primaries = AVCOL_PRI_BT709;
        e->color_trc = AVCOL_TRC_BT709;
        e->color_range = AVCOL_RANGE_MPEG;
        e->gop_size = ips * 2;
        e->max_b_frames = 0;
        e->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        if (std::strcmp(nom, "h264_nvenc") == 0) {
            av_opt_set(e->priv_data, "preset", "p4", 0);
            av_opt_set(e->priv_data, "rc", "vbr", 0);
            av_opt_set_int(e->priv_data, "cq", 21, 0);
        } else if (std::strcmp(nom, "libopenh264") == 0) {
            e->bit_rate = int64_t(l) * h * ips / 8; // environ 8 Mb/s en 1080p30
        } else {
            e->bit_rate = int64_t(l) * h * ips / 6;
        }
        const int r = avcodec_open2(e, c, nullptr);
        if (r >= 0) {
            std::printf("codec %s\n", nom);
            return e;
        }
        char texte[128] = {};
        av_strerror(r, texte, sizeof texte);
        std::fprintf(stderr, "codec %s refuse (%dx%d, %d i/s) : %s\n", nom, l, h, ips, texte); // pour comprendre une « erreur codec »
        avcodec_free_context(&e);
    }
    return nullptr;
}

// Lit une entrée vidéo et l'encode jusqu'à l'arrêt. Les temps suivent l'horloge (images perdues = image tenue).
void boucleVideo(Entree &in, Sortie &out, AVPixelFormat format, int64_t depart, std::atomic<bool> &echec)
{
    SwsContext *sws = nullptr;
    AVFrame *im = av_frame_alloc(), *conv = av_frame_alloc();
    conv->format = format;
    conv->width = out.video->width;
    conv->height = out.video->height;
    conv->colorspace = AVCOL_SPC_BT709;
    conv->color_primaries = AVCOL_PRI_BT709;
    conv->color_trc = AVCOL_TRC_BT709;
    conv->color_range = AVCOL_RANGE_MPEG;
    av_frame_get_buffer(conv, 32);
    AVPacket *p = av_packet_alloc();
    int64_t dernier = -1;
    while (!g_arret) {
        if (av_read_frame(in.fmt, p) < 0) {
            echec = true;
            break;
        }
        if (p->stream_index == in.flux && avcodec_send_packet(in.dec, p) >= 0)
            while (avcodec_receive_frame(in.dec, im) >= 0) {
                const int64_t ms = (av_gettime_relative() - depart) / 1000;
                if (ms <= dernier)
                    continue; // deux images dans la même milliseconde
                dernier = ms;
                sws = sws_getCachedContext(sws, im->width, im->height, AVPixelFormat(im->format), conv->width,
                                           conv->height, format, SWS_BILINEAR, nullptr, nullptr, nullptr);
                const int *c709 = sws_getCoefficients(SWS_CS_ITU709); // la norme annoncée par l'encodeur
                sws_setColorspaceDetails(sws, c709, 1, c709, 0, 0, 1 << 16, 1 << 16);
                av_frame_make_writable(conv);
                sws_scale(sws, im->data, im->linesize, 0, im->height, conv->data, conv->linesize);
                conv->pts = ms;
                out.ecrire(out.video, out.fv, conv);
                if (g_souris) {
                    POINT pt{};
                    if (GetCursorPos(&pt)) {
                        const int boutons = ((GetAsyncKeyState(VK_LBUTTON) & 0x8001) ? 1 : 0)
                                            | ((GetAsyncKeyState(VK_RBUTTON) & 0x8001) ? 2 : 0);
                        std::fprintf(g_souris, "%lld %ld %ld %d\n", static_cast<long long>(ms), pt.x - g_sourisX,
                                     pt.y - g_sourisY, boutons);
                    }
                }
            }
        av_packet_unref(p);
    }
    out.ecrire(out.video, out.fv, nullptr);
    av_packet_free(&p);
    av_frame_free(&im);
    av_frame_free(&conv);
    sws_freeContext(sws);
}

void boucleAudio(Entree &in, Sortie &out, int64_t depart)
{
    SwrContext *swr = nullptr;
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    swr_alloc_set_opts2(&swr, &stereo, AV_SAMPLE_FMT_S16, 48000, &in.dec->ch_layout, in.dec->sample_fmt,
                        in.dec->sample_rate, 0, nullptr);
    swr_init(swr);
    AVFrame *im = av_frame_alloc();
    AVPacket *p = av_packet_alloc();
    int64_t echantillons = -1; // position du son (en échantillons à 48 kHz)
    while (!g_arret) {
        if (av_read_frame(in.fmt, p) < 0)
            break;
        if (p->stream_index == in.flux && avcodec_send_packet(in.dec, p) >= 0)
            while (avcodec_receive_frame(in.dec, im) >= 0) {
                if (echantillons < 0) // le son commence au moment où il arrive
                    echantillons = std::max<int64_t>(0, (av_gettime_relative() - depart) * 48 / 1000);
                AVFrame *s = av_frame_alloc();
                s->format = AV_SAMPLE_FMT_S16;
                s->sample_rate = 48000;
                av_channel_layout_copy(&s->ch_layout, &stereo);
                s->nb_samples = int(swr_get_out_samples(swr, im->nb_samples));
                av_frame_get_buffer(s, 0);
                const int n = swr_convert(swr, s->data, s->nb_samples, const_cast<const uint8_t **>(im->extended_data),
                                          im->nb_samples);
                if (n > 0) {
                    s->nb_samples = n;
                    s->pts = echantillons;
                    echantillons += n;
                    out.ecrire(out.audio, out.fa, s);
                }
                av_frame_free(&s);
            }
        av_packet_unref(p);
    }
    out.ecrire(out.audio, out.fa, nullptr);
    av_packet_free(&p);
    av_frame_free(&im);
    swr_free(&swr);
}

int enregistrer(int argc, wchar_t **argv)
{
    if (argc < 5) {
        std::printf("erreur arguments\n");
        return 1;
    }
    const std::string sortie = utf8(argv[2]), genre = utf8(argv[3]);
    Entree video, audio;
    int ips = 30;
    std::string nomAudio;
    int i = 4;
    AVDictionary *opt = nullptr;
    if (genre == "ecran" && argc >= 10) {
        ips = std::clamp(_wtoi(argv[8]), 5, 60);
        av_dict_set(&opt, "offset_x", utf8(argv[4]).c_str(), 0);
        av_dict_set(&opt, "offset_y", utf8(argv[5]).c_str(), 0);
        av_dict_set(&opt, "video_size", (utf8(argv[6]) + "x" + utf8(argv[7])).c_str(), 0);
        av_dict_set(&opt, "framerate", std::to_string(ips).c_str(), 0);
        av_dict_set(&opt, "draw_mouse", _wtoi(argv[9]) ? "1" : "0", 0);
        g_sourisX = _wtoi(argv[4]);
        g_sourisY = _wtoi(argv[5]);
        g_souris = _wfopen((std::wstring(argv[2]) + L".souris").c_str(), L"w");
        if (g_souris) // 1re ligne : taille de la zone enregistrée ; « (bouton & 0x8001) » : aussi un clic plus court qu'une image
            std::fprintf(g_souris, "taille %d %d\n", _wtoi(argv[6]), _wtoi(argv[7]));
        if (!video.ouvrir("gdigrab", "desktop", &opt, AVMEDIA_TYPE_VIDEO)) {
            std::printf("erreur ecran\n");
            return 2;
        }
        i = 10;
    } else if (genre == "webcam") {
        av_dict_set(&opt, "rtbufsize", "256M", 0);
        if (!video.ouvrir("dshow", "video=" + utf8(argv[4]), &opt, AVMEDIA_TYPE_VIDEO)) {
            std::printf("erreur webcam\n");
            return 2;
        }
        const AVRational r = video.fmt->streams[video.flux]->avg_frame_rate;
        ips = r.num > 0 && r.den > 0 ? std::clamp(int(std::lround(av_q2d(r))), 5, 60) : 30;
        i = 5;
    } else {
        std::printf("erreur arguments\n");
        return 1;
    }
    av_dict_free(&opt);
    if (argc > i + 1 && utf8(argv[i]) == "audio") {
        AVDictionary *oa = nullptr;
        av_dict_set(&oa, "audio_buffer_size", "50", 0); // 50 ms : le son arrive vite
        if (!audio.ouvrir("dshow", "audio=" + utf8(argv[i + 1]), &oa, AVMEDIA_TYPE_AUDIO)) {
            av_dict_free(&oa);
            std::printf("erreur micro\n");
            return 3;
        }
        av_dict_free(&oa);
    }

    Sortie out;
    if (avformat_alloc_output_context2(&out.fmt, nullptr, "matroska", sortie.c_str()) < 0) {
        std::printf("erreur sortie\n");
        return 4;
    }
    const int l = video.dec->width / 2 * 2, h = video.dec->height / 2 * 2;
    AVPixelFormat format;
    if (l <= 0 || h <= 0) { // écran pas disponible (session verrouillée, écran en veille…)
        std::printf("erreur ecran\n");
        return 3;
    }
    out.video = encodeurVideo(l, h, ips, format);
    if (!out.video) {
        std::printf("erreur codec\n");
        return 4;
    }
    out.fv = avformat_new_stream(out.fmt, nullptr);
    avcodec_parameters_from_context(out.fv->codecpar, out.video);
    out.fv->time_base = out.video->time_base;
    out.fv->avg_frame_rate = AVRational{ips, 1};
    if (audio.dec) {
        const AVCodec *pcm = avcodec_find_encoder(AV_CODEC_ID_PCM_S16LE);
        out.audio = avcodec_alloc_context3(pcm);
        out.audio->sample_fmt = AV_SAMPLE_FMT_S16;
        out.audio->sample_rate = 48000;
        out.audio->ch_layout = AV_CHANNEL_LAYOUT_STEREO;
        out.audio->time_base = AVRational{1, 48000};
        if (avcodec_open2(out.audio, pcm, nullptr) < 0) {
            std::printf("erreur codec son\n");
            return 4;
        }
        out.fa = avformat_new_stream(out.fmt, nullptr);
        avcodec_parameters_from_context(out.fa->codecpar, out.audio);
        out.fa->time_base = out.audio->time_base;
    }
    if (avio_open(&out.fmt->pb, sortie.c_str(), AVIO_FLAG_WRITE) < 0 || avformat_write_header(out.fmt, nullptr) < 0) {
        std::printf("erreur sortie\n");
        return 4;
    }

    const int64_t depart = av_gettime_relative();
    std::printf("debut\n");
    std::atomic<bool> echec{false};
    std::thread fv([&] { boucleVideo(video, out, format, depart, echec); });
    std::thread fa;
    if (audio.dec)
        fa = std::thread([&] { boucleAudio(audio, out, depart); });
    std::thread lecteur([] { // « q » ou fin de l'entrée : arrêter
        std::string ligne;
        while (std::getline(std::cin, ligne))
            if (!ligne.empty() && ligne[0] == 'q')
                break;
        g_arret = true;
    });
    lecteur.detach();
    int secondes = 0;
    while (!g_arret && !echec) {
        Sleep(100);
        const int s = int((av_gettime_relative() - depart) / 1000000);
        if (s != secondes) {
            secondes = s;
            std::printf("temps %d\n", s);
        }
    }
    g_arret = true;
    fv.join();
    if (g_souris)
        std::fclose(g_souris);
    if (fa.joinable())
        fa.join();
    av_write_trailer(out.fmt);
    avio_closep(&out.fmt->pb);
    avcodec_free_context(&out.video);
    avcodec_free_context(&out.audio);
    avformat_free_context(out.fmt);
    std::printf(echec ? "erreur lecture\n" : "fini\n");
    return echec ? 5 : 0;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // pixels réels de chaque écran (sinon Windows agrandit les coordonnées des écrans à 125 %, 150 %…)
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    av_log_set_level(AV_LOG_QUIET);
    avdevice_register_all();
    const std::string commande = argc > 1 ? utf8(argv[1]) : std::string();
    if (commande == "lister")
        return lister();
    if (commande == "enregistrer")
        return enregistrer(argc, argv);
    std::fprintf(stderr, "Usage : pixane-capture lister | enregistrer <sortie.mkv> ecran <x> <y> <l> <h> <ips> <souris> "
                         "[audio <nom>] | enregistrer <sortie.mkv> webcam <nom> [audio <nom>]\n");
    return 1;
}
