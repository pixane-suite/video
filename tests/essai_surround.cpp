// Essai du 5.1 créé à partir de la stéréo : build\essai_surround.exe <dossier de sortie> [modèle htdemucs.onnx] [vidéo]
// Un son dont chaque élément est connu est exporté par pixane-export dans plusieurs formats ; le fichier est relu : pistes,
// ordre, piste par défaut, place de chaque élément, et mélange en stéréo comparé au son d'origine.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswresample/swresample.h>
}

namespace fs = std::filesystem;
static std::string u8(const fs::path &p)
{
    const auto t = p.u8string();
    return std::string(reinterpret_cast<const char *>(t.data()), t.size());
}
static int g_erreurs = 0;
static void verifier(bool ok, const std::string &t)
{
    std::printf("%s %s\n", ok ? "ok    " : "ÉCHEC ", t.c_str());
    std::fflush(stdout);
    g_erreurs += !ok;
}

struct PisteLue {
    std::string codec, titre, langue;
    int canaux = 0;
    bool defaut = false;
    double debut = -1, fin = -1; // secondes, d'après les paquets
    uint64_t empreinte = 1469598103934665603ull; // de ce qui est encodé, sans le décoder
    std::vector<std::vector<float>> x; // par canal, 48 000 Hz
};
struct Lu {
    std::vector<PisteLue> sons;
    int images = 0, sousTitres = 0, chapitres = 0, pochettes = 0;
    uint64_t empreinte = 1469598103934665603ull; // image
    std::string titre;
    std::vector<double> temps; // des images, dans l'ordre d'affichage
    double duree = 0;
};

static void hacher(uint64_t &h, const AVPacket *p)
{
    for (int i = 0; i < p->size; ++i)
        h = (h ^ p->data[i]) * 1099511628211ull;
}

static Lu lire(const fs::path &f)
{
    Lu l;
    AVFormatContext *e = nullptr;
    if (avformat_open_input(&e, u8(f).c_str(), nullptr, nullptr) < 0)
        return l;
    avformat_find_stream_info(e, nullptr);
    l.duree = e->duration / double(AV_TIME_BASE);
    l.chapitres = int(e->nb_chapters);
    if (auto *m = av_dict_get(e->metadata, "title", nullptr, 0))
        l.titre = m->value;
    std::vector<AVCodecContext *> c(e->nb_streams);
    std::vector<int> n(e->nb_streams, -1);
    for (unsigned i = 0; i < e->nb_streams; ++i) {
        AVStream *s = e->streams[i];
        if (s->codecpar->codec_type != AVMEDIA_TYPE_AUDIO)
            continue;
        const AVCodec *d = avcodec_find_decoder(s->codecpar->codec_id);
        c[i] = avcodec_alloc_context3(d);
        avcodec_parameters_to_context(c[i], s->codecpar);
        avcodec_open2(c[i], d, nullptr);
        PisteLue p;
        p.codec = d->name;
        p.canaux = s->codecpar->ch_layout.nb_channels;
        p.defaut = s->disposition & AV_DISPOSITION_DEFAULT;
        for (const char *k : {"title", "handler_name"})
            if (auto *m = av_dict_get(s->metadata, k, nullptr, 0))
                p.titre = m->value;
        if (auto *m = av_dict_get(s->metadata, "language", nullptr, 0))
            p.langue = m->value;
        p.x.resize(size_t(p.canaux));
        n[i] = int(l.sons.size());
        l.sons.push_back(p);
    }
    AVPacket *pk = av_packet_alloc();
    AVFrame *fr = av_frame_alloc();
    auto vider = [&](int i) {
        while (avcodec_receive_frame(c[i], fr) >= 0) {
            SwrContext *w = nullptr;
            swr_alloc_set_opts2(&w, &fr->ch_layout, AV_SAMPLE_FMT_FLTP, 48000, &fr->ch_layout, AVSampleFormat(fr->format), fr->sample_rate, 0, nullptr);
            swr_init(w);
            auto &x = l.sons[size_t(n[i])].x;
            std::vector<uint8_t *> o;
            const size_t a = x[0].size();
            for (auto &v : x) {
                v.resize(a + fr->nb_samples);
                o.push_back(reinterpret_cast<uint8_t *>(v.data() + a));
            }
            swr_convert(w, o.data(), fr->nb_samples, const_cast<const uint8_t **>(fr->extended_data), fr->nb_samples);
            swr_free(&w);
        }
    };
    while (av_read_frame(e, pk) >= 0) {
        const AVStream *s = e->streams[pk->stream_index];
        if (s->disposition & AV_DISPOSITION_ATTACHED_PIC) {
            ++l.pochettes;
        } else if (s->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE) {
            ++l.sousTitres;
        } else if (c[size_t(pk->stream_index)]) {
            PisteLue &q = l.sons[size_t(n[size_t(pk->stream_index)])];
            const double t = pk->pts * av_q2d(s->time_base);
            if (q.debut == -1)
                q.debut = t;
            q.fin = t + pk->duration * av_q2d(s->time_base);
            hacher(q.empreinte, pk);
            avcodec_send_packet(c[size_t(pk->stream_index)], pk);
            vider(pk->stream_index);
        } else {
            ++l.images;
            hacher(l.empreinte, pk);
            l.temps.push_back(pk->pts == AV_NOPTS_VALUE ? -1e9 : pk->pts * av_q2d(e->streams[pk->stream_index]->time_base));
        }
        av_packet_unref(pk);
    }
    for (unsigned i = 0; i < e->nb_streams; ++i)
        if (c[i]) {
            avcodec_send_packet(c[i], nullptr);
            vider(int(i));
            avcodec_free_context(&c[i]);
        }
    std::sort(l.temps.begin(), l.temps.end());
    av_packet_free(&pk);
    av_frame_free(&fr);
    avformat_close_input(&e);
    return l;
}

// niveau (dB) d'une fréquence, au milieu du son
static double niveau(const std::vector<float> &x, double hz)
{
    const size_t n = 96000, d = x.size() > n ? (x.size() - n) / 2 : 0;
    double a = 0, b = 0;
    for (size_t i = 0; i < n && d + i < x.size(); ++i) {
        const double w = 0.5 - 0.5 * std::cos(6.283185307179586 * i / n), t = 6.283185307179586 * hz * i / 48000;
        a += x[d + i] * w * std::cos(t);
        b += x[d + i] * w * std::sin(t);
    }
    return 20 * std::log10(std::hypot(a, b) * 4 / n + 1e-9);
}
static double efficace(const std::vector<float> &x)
{
    double s = 0;
    for (float v : x)
        s += double(v) * v;
    return 10 * std::log10(s / double(std::max<size_t>(1, x.size())) + 1e-12);
}
// écart entre deux sons (dB sous le premier), au meilleur décalage et au meilleur volume
static double ecart(const std::vector<float> &o, const std::vector<float> &m, int &decalage, double &volume)
{
    const int de = 24000, n = int(std::min(o.size(), m.size())) - 48000;
    double meilleur = -1e18;
    for (int d = -4000; d <= 4000; ++d) {
        double s = 0;
        for (int i = 0; i < 12000; ++i)
            s += double(o[size_t(de + i)]) * m[size_t(de + i + d)];
        if (s > meilleur) {
            meilleur = s;
            decalage = d;
        }
    }
    double oo = 0, om = 0, mm = 0;
    for (int i = 0; i < n; ++i) {
        const double a = o[size_t(de + i)], b = m[size_t(de + i + decalage)];
        oo += a * a;
        om += a * b;
        mm += b * b;
    }
    volume = om / oo;
    return 10 * std::log10(std::max(1e-12, (mm - om * om / oo) / (volume * volume * oo)));
}

static void ecrireWav(const fs::path &p, const std::vector<float> &x) // stéréo, 48 000 Hz, 16 bits
{
    std::ofstream f(p, std::ios::binary);
    const uint32_t d = uint32_t(x.size() * 2), r = 36 + d, t = 16, q = 48000, o = q * 4;
    const uint16_t u = 1, c = 2, b = 4, bits = 16;
    f.write("RIFF", 4).write((const char *)&r, 4).write("WAVEfmt ", 8).write((const char *)&t, 4).write((const char *)&u, 2);
    f.write((const char *)&c, 2).write((const char *)&q, 4).write((const char *)&o, 4).write((const char *)&b, 2);
    f.write((const char *)&bits, 2).write("data", 4).write((const char *)&d, 4);
    for (float v : x) {
        const int16_t s = int16_t(std::lround(v * 32767));
        f.write((const char *)&s, 2);
    }
}

// Copie avec, en plus : titre, chapitres, sous-titres, pochette ; son qui commence 0,5 s après l'image, avec un trou de 5 à 6 s.
static bool enrichir(const fs::path &de, const fs::path &vers, bool mkv)
{
    AVFormatContext *e = nullptr, *o = nullptr;
    if (avformat_open_input(&e, u8(de).c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(e, nullptr) < 0
        || avformat_alloc_output_context2(&o, nullptr, mkv ? "matroska" : "mp4", u8(vers).c_str()) < 0)
        return false;
    for (unsigned i = 0; i < e->nb_streams; ++i) {
        AVStream *s = avformat_new_stream(o, nullptr);
        avcodec_parameters_copy(s->codecpar, e->streams[i]->codecpar);
        s->codecpar->codec_tag = 0;
        s->time_base = e->streams[i]->time_base;
        s->avg_frame_rate = e->streams[i]->avg_frame_rate;
        if (s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
            av_dict_set(&s->metadata, "language", "spa", 0);
    }
    av_dict_set(&o->metadata, "title", "Essai", 0);
    o->chapters = static_cast<AVChapter **>(av_calloc(2, sizeof(AVChapter *)));
    for (int i = 0; i < 2; ++i) {
        auto *c = static_cast<AVChapter *>(av_mallocz(sizeof(AVChapter)));
        c->id = i + 1;
        c->time_base = {1, 1000};
        c->start = i * 6000;
        c->end = (i + 1) * 6000;
        av_dict_set(&c->metadata, "title", i ? "Fin" : "Debut", 0);
        o->chapters[o->nb_chapters++] = c;
    }
    int sous = -1;
    if (mkv) {
        AVStream *t = avformat_new_stream(o, nullptr);
        t->codecpar->codec_type = AVMEDIA_TYPE_SUBTITLE;
        t->codecpar->codec_id = AV_CODEC_ID_SUBRIP;
        t->time_base = {1, 1000};
        sous = t->index;
        static const unsigned char png[] = {137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0, 31, 21,
                                            196, 137, 0, 0, 0, 13, 73, 68, 65, 84, 120, 156, 99, 248, 207, 192, 240, 31, 0, 5, 0, 1, 255, 137, 153, 61,
                                            29, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130};
        AVStream *p = avformat_new_stream(o, nullptr);
        p->codecpar->codec_type = AVMEDIA_TYPE_ATTACHMENT;
        p->codecpar->codec_id = AV_CODEC_ID_PNG;
        p->codecpar->extradata = static_cast<uint8_t *>(av_mallocz(sizeof png + AV_INPUT_BUFFER_PADDING_SIZE));
        std::copy(png, png + sizeof png, p->codecpar->extradata);
        p->codecpar->extradata_size = sizeof png;
        av_dict_set(&p->metadata, "filename", "cover.png", 0);
        av_dict_set(&p->metadata, "mimetype", "image/png", 0);
    }
    bool ok = avio_open(&o->pb, u8(vers).c_str(), AVIO_FLAG_WRITE) >= 0 && avformat_write_header(o, nullptr) >= 0;
    AVPacket *p = av_packet_alloc();
    for (int i = 0; ok && sous >= 0 && i < 3; ++i) {
        av_new_packet(p, 7);
        std::copy_n("Bonjour", 7, p->data);
        p->stream_index = sous;
        p->pts = p->dts = av_rescale_q(1000 + i * 3000, {1, 1000}, o->streams[sous]->time_base);
        p->duration = av_rescale_q(1000, {1, 1000}, o->streams[sous]->time_base);
        ok = av_interleaved_write_frame(o, p) >= 0;
    }
    while (ok && av_read_frame(e, p) >= 0) {
        const AVStream *s = e->streams[p->stream_index];
        if (s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            const double t = p->pts * av_q2d(s->time_base);
            if (t >= 5 && t < 6) {
                av_packet_unref(p);
                continue;
            }
            const int64_t d = int64_t(0.5 / av_q2d(s->time_base));
            p->pts += d;
            p->dts += d;
        }
        const int i = p->stream_index;
        av_packet_rescale_ts(p, s->time_base, o->streams[i]->time_base);
        ok = av_interleaved_write_frame(o, p) >= 0;
    }
    ok = ok && av_write_trailer(o) >= 0;
    av_packet_free(&p);
    avio_closep(&o->pb);
    avformat_free_context(o);
    avformat_close_input(&e);
    return ok;
}

static int lancer(const std::wstring &arguments)
{
    wchar_t ici[4096];
    GetModuleFileNameW(nullptr, ici, 4096);
    std::wstring l = L"\"" + (fs::path(ici).parent_path() / L"pixane-export.exe").wstring() + L"\" " + arguments;
    STARTUPINFOW s{sizeof s};
    PROCESS_INFORMATION p{};
    HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    SetHandleInformation(nul, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    s.dwFlags = STARTF_USESTDHANDLES;
    s.hStdOutput = nul;
    s.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p))
        return -1;
    WaitForSingleObject(p.hProcess, INFINITE);
    DWORD c = 1;
    GetExitCodeProcess(p.hProcess, &c);
    CloseHandle(p.hProcess);
    CloseHandle(p.hThread);
    CloseHandle(nul);
    return int(c);
}

int wmain(int argc, wchar_t **argv)
{
    SetConsoleOutputCP(65001);
    if (argc < 2)
        return 1;
    const fs::path dos = argv[1];
    fs::create_directories(dos);
    const std::wstring modele = argc > 2 ? argv[2] : L"";
    const int secondes = 12;
    std::vector<float> g, d, x;
    std::mt19937 a(1);
    std::normal_distribution<float> bruit(0, 1);
    float bg = 0, bd = 0;
    for (int i = 0; i < secondes * 48000; ++i) {
        const double t = i / 48000.0;
        // au milieu : 1000 Hz ; à gauche seulement : 3000 Hz ; graves : 60 Hz ; ambiance : bruit différent de chaque côté
        const float c = float(0.2 * std::sin(6.283185307 * 1000 * t)), b = float(0.2 * std::sin(6.283185307 * 60 * t));
        bg = 0.9f * bg + 0.1f * bruit(a);
        bd = 0.9f * bd + 0.1f * bruit(a);
        g.push_back(c + b + 0.12f * bg + float(0.1 * std::sin(6.283185307 * 3000 * t)));
        d.push_back(c + b + 0.12f * bd);
        x.push_back(g.back());
        x.push_back(d.back());
    }
    ecrireWav(dos / L"source.wav", x);
    const fs::path mlt = dos / L"essai.mlt";
    auto montage = [&](const fs::path &son, int images) {
        std::ofstream(mlt, std::ios::binary)
            << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<mlt LC_NUMERIC=\"C\"><profile width=\"320\" height=\"180\" frame_rate_num=\"25\" "
               "frame_rate_den=\"1\" sample_aspect_num=\"1\" sample_aspect_den=\"1\" display_aspect_num=\"16\" display_aspect_den=\"9\" "
               "progressive=\"1\" colorspace=\"709\"/>\n<producer id=\"v\" in=\"0\" out=\"" << images - 1
            << "\"><property name=\"mlt_service\">color</property><property name=\"resource\">#2850d0</property></producer>\n"
               "<producer id=\"a\" in=\"0\" out=\"" << images - 1 << "\"><property name=\"mlt_service\">avformat</property>"
               "<property name=\"resource\">" << u8(son) << "</property><property name=\"video_index\">-1</property></producer>\n"
               "<playlist id=\"pv\"><entry producer=\"v\" in=\"0\" out=\"" << images - 1 << "\"/></playlist>"
               "<playlist id=\"pa\"><entry producer=\"a\" in=\"0\" out=\"" << images - 1 << "\"/></playlist>"
               "<tractor id=\"t\"><track producer=\"pv\"/><track producer=\"pa\" hide=\"video\"/>"
               "<transition mlt_service=\"mix\" a_track=\"0\" b_track=\"1\"><property name=\"always_active\">1</property>"
               "<property name=\"sum\">1</property></transition></tractor></mlt>\n";
    };
    montage(dos / L"source.wav", secondes * 25);
    struct Cas {
        const wchar_t *fichier, *f, *video, *codec, *ab, *methode, *piste;
        double limite; // écart permis entre le mélange stéréo et l'origine (dB)
    };
    std::vector<Cas> cas{
        {L"ac3.mkv", L"matroska", L"libopenh264", L"ac3", L"448k", L"simple", L"51", -20},
        {L"eac3.mp4", L"mp4", L"libopenh264", L"eac3", L"640k", L"simple", L"51", -20},
        {L"aac.mp4", L"mp4", L"libopenh264", L"aac", L"448k", L"simple", L"20", -20},
        {L"flac.mkv", L"matroska", L"libopenh264", L"flac", L"0", L"simple", L"51", -50},
        {L"pcm.mov", L"mov", L"libopenh264", L"pcm_s24le", L"0", L"simple", L"seul", -50},
        {L"opus.webm", L"webm", L"libvpx-vp9", L"libopus", L"448k", L"simple", L"51", -20}};
    // carte NVIDIA, images réordonnées par l'encodeur
    cas.push_back({L"carte.mkv", L"matroska", L"h264_nvenc bf=3", L"ac3", L"640k", L"simple", L"51", -20});
    cas.push_back({L"carte.mp4", L"mp4", L"hevc_nvenc bf=3", L"ac3", L"640k", L"simple", L"51", -20});
    if (!modele.empty())
        cas.push_back({L"ia.mkv", L"matroska", L"libopenh264", L"flac", L"0", L"ia", L"51", -50});
    auto exporter = [&](const Cas &c) {
        const fs::path s = dos / c.fichier;
        std::error_code ec;
        fs::remove(s, ec);
        const int code = lancer(L"\"" + mlt.wstring() + L"\" \"" + s.wstring() + L"\" f=" + c.f + L" vcodec=" + c.video + L" acodec="
                                + c.codec + L" ab=" + c.ab + L" channels=6 frequency=48000 surround=" + c.methode + L" surround_piste="
                                + c.piste + L" surround_arriere=60 \"surround_modele=" + modele + L"\"");
        int restes = 0;
        for (const auto &f : fs::directory_iterator(dos))
            restes += f.path().extension() == L".part";
        verifier(code == 0 && restes == 0, u8(s.filename()) + " : code " + std::to_string(code) + ", " + std::to_string(restes)
                                               + " fichier de passage oublié");
        return lire(s);
    };
    for (const Cas &c : cas) {
        const Lu l = exporter(c);
        const bool seul = c.piste == std::wstring(L"seul"), stereoDabord = c.piste == std::wstring(L"20");
        const size_t i51 = stereoDabord ? 1 : 0, i20 = 1 - i51;
        if (l.sons.size() != (seul ? 1u : 2u) || l.sons[i51].canaux != 6 || (!seul && l.sons[i20].canaux != 2)) {
            verifier(false, "pistes attendues");
            continue;
        }
        double pire = 0; // régularité des images : 40 ms entre deux
        for (size_t i = 1; i < l.temps.size(); ++i)
            pire = std::max(pire, std::abs(l.temps[i] - l.temps[i - 1] - 0.04));
        verifier(l.images == secondes * 25 && pire < 0.002, "images : " + std::to_string(l.images) + ", irrégularité " + std::to_string(pire * 1000)
                                                                + " ms, première à " + std::to_string(l.temps.empty() ? -1 : l.temps[0] * 1000) + " ms");
        const PisteLue &p = l.sons[i51];
        std::printf("       5.1 %s « %s » [%s]%s\n", p.codec.c_str(), p.titre.c_str(), p.langue.c_str(), seul ? "" : (" ; stéréo " + l.sons[i20].codec + " « " + l.sons[i20].titre + " » [" + l.sons[i20].langue + "]").c_str());
        verifier(p.defaut == !stereoDabord && (seul || (l.sons[i20].defaut == stereoDabord && l.sons[i20].langue == p.langue)),
                 "une seule piste par défaut (la première), même langue");
        const char *noms[] = {"avant g", "avant d", "centre ", "caisson", "arr. g ", "arr. d "};
        for (int k = 0; k < 6; ++k)
            std::printf("       %s  60 Hz %6.1f  1000 Hz %6.1f  3000 Hz %6.1f  tout %6.1f dB\n", noms[k], niveau(p.x[k], 60),
                        niveau(p.x[k], 1000), niveau(p.x[k], 3000), efficace(p.x[k]));
        if (c.methode == std::wstring(L"simple")) {
            verifier(niveau(p.x[2], 1000) > niveau(p.x[0], 1000) + 3, "le son du milieu est surtout au centre");
            verifier(niveau(p.x[2], 3000) < niveau(p.x[0], 3000) - 25, "l'instrument de gauche reste à gauche");
            verifier(niveau(p.x[4], 1000) < niveau(p.x[2], 1000) - 20, "le son du milieu n'est pas à l'arrière");
            verifier(niveau(p.x[3], 60) > niveau(p.x[3], 1000) + 40, "seulement des graves dans le caisson");
            verifier(efficace(p.x[4]) > -50, "l'ambiance s'entend à l'arrière");
        }
        std::vector<float> mg, md;
        for (size_t i = 0; i < p.x[0].size(); ++i) {
            mg.push_back(p.x[0][i] + 0.70710678f * (p.x[2][i] + p.x[4][i]));
            md.push_back(p.x[1][i] + 0.70710678f * (p.x[2][i] + p.x[5][i]));
        }
        int dg = 0, dd = 0, ds = 0;
        double vg = 0, vd = 0, vs = 0;
        const double eg = ecart(g, mg, dg, vg), ed = ecart(d, md, dd, vd);
        char t[200];
        std::snprintf(t, sizeof t, "mélangé en stéréo : écart %.1f / %.1f dB, volume %.3f / %.3f, décalage %d", eg, ed, vg, vd, dg);
        verifier(eg < c.limite && ed < c.limite && std::abs(vg / vd - 1) < 0.02 && std::abs(vg - 1) < 0.03, t);
        if (!seul) {
            const double es = ecart(g, l.sons[i20].x[0], ds, vs);
            std::snprintf(t, sizeof t, "piste stéréo : écart %.1f dB, décalage %d", es, ds);
            verifier(es < -20, t);
        }
    }
    // vidéos finies : 5.1 ajouté, le reste recopié à l'identique
    struct Fini {
        const wchar_t *ext, *f, *video, *son, *codec, *piste, *methode;
        bool enrichie;
    };
    std::vector<Fini> finies{{L"mkv", L"matroska", L"h264_nvenc bf=3", L"aac", L"ac3", L"51", L"simple", false},
                             {L"mkv", L"matroska", L"h264_nvenc bf=3", L"aac", L"ac3", L"51", L"simple", true},
                             {L"mp4", L"mp4", L"hevc_nvenc bf=3", L"aac", L"ac3", L"20", L"simple", true},
                             {L"mov", L"mov", L"libopenh264", L"pcm_s16le", L"ac3", L"51", L"simple", false},
                             {L"webm", L"webm", L"libvpx-vp9", L"libopus", L"libopus", L"51", L"simple", false}};
    if (!modele.empty())
        finies.push_back({L"mkv", L"matroska", L"h264_nvenc bf=3", L"aac", L"ac3", L"51", L"ia", false});
    for (size_t k = 0; k < finies.size(); ++k) {
        const Fini &c = finies[k];
        const std::wstring base = L"fini" + std::to_wstring(k);
        const fs::path brut = dos / (base + L"-brut." + c.ext), avant = dos / (base + L"." + c.ext), apres = dos / (base + L"-51." + c.ext);
        std::error_code ec;
        for (const fs::path &p : {brut, avant, apres})
            fs::remove(p, ec);
        int code = lancer(L"\"" + mlt.wstring() + L"\" \"" + brut.wstring() + L"\" f=" + c.f + L" vcodec=" + c.video + L" acodec=" + c.son
                          + L" ab=192k channels=2 frequency=48000");
        const bool pret = code == 0 && (c.enrichie ? enrichir(brut, avant, c.ext == std::wstring(L"mkv")) : (fs::copy_file(brut, avant, ec), !ec));
        const auto ajouter = [&](const fs::path &de, const fs::path &vers) {
            return lancer(L"\"" + de.wstring() + L"\" \"" + vers.wstring() + L"\" ajouter_51=" + c.methode + L" surround_arriere=60 surround_piste="
                          + c.piste + L" f=" + c.f + L" acodec=" + c.codec + L" ab=" + (c.codec == std::wstring(L"ac3") ? L"640" : L"448")
                          + L" \"surround_modele=" + modele + L"\"");
        };
        code = pret ? ajouter(avant, apres) : -1;
        const std::string nom = u8(apres.filename()) + (c.enrichie ? " (enrichie)" : "") + (c.methode == std::wstring(L"ia") ? " (IA)" : "");
        verifier(pret && code == 0, nom + " : code " + std::to_string(code));
        if (code)
            continue;
        const Lu a = lire(avant), b = lire(apres);
        const size_t i51 = c.piste == std::wstring(L"20") ? 1 : 0, i20 = 1 - i51;
        if (a.sons.size() != 1 || b.sons.size() != 2 || b.sons[i51].canaux != 6) {
            verifier(false, "pistes attendues");
            continue;
        }
        const PisteLue &s = a.sons[0], &x = b.sons[i51], &y = b.sons[i20];
        verifier(a.images == b.images && a.images == secondes * 25 && a.empreinte == b.empreinte && s.empreinte == y.empreinte, "image et stéréo identiques, octet pour octet");
        double pire = 0;
        for (size_t i = 0; i < a.temps.size() && i < b.temps.size(); ++i)
            pire = std::max(pire, std::abs(a.temps[i] - b.temps[i]));
        verifier(pire < 0.002, "mêmes temps des images : " + std::to_string(pire * 1000) + " ms");
        char t[220];
        std::snprintf(t, sizeof t, "sons : stéréo %.3f à %.3f s (avant %.3f à %.3f), 5.1 %.3f à %.3f s", y.debut, y.fin, s.debut, s.fin, x.debut, x.fin);
        verifier(std::abs(y.debut - s.debut) < 0.002 && std::abs(x.debut - y.debut) < 0.03 && std::abs(x.fin - y.fin) < 0.07, t);
        verifier(x.defaut == (i51 == 0) && y.defaut == (i51 == 1) && x.langue == y.langue, "piste par défaut, langue « " + x.langue + " »");
        verifier(a.sousTitres == b.sousTitres && a.chapitres == b.chapitres && a.pochettes == b.pochettes && a.titre == b.titre
                     && (!c.enrichie || (b.chapitres == 2 && b.titre == "Essai" && (c.f != std::wstring(L"matroska") || (b.sousTitres == 3 && b.pochettes == 1)))),
                 "sous-titres " + std::to_string(b.sousTitres) + ", chapitres " + std::to_string(b.chapitres) + ", pochettes " + std::to_string(b.pochettes) + ", titre « " + b.titre + " »");
        if (!c.enrichie) { // sans trou : décalage entre les deux pistes
            std::vector<float> mg;
            for (size_t i = 0; i < x.x[0].size(); ++i)
                mg.push_back(x.x[0][i] + 0.70710678f * (x.x[2][i] + x.x[4][i]));
            int d = 0;
            double v = 0;
            const double e = ecart(y.x[0], mg, d, v);
            std::snprintf(t, sizeof t, "mélangé en stéréo : écart %.1f dB, volume %.3f, décalage %d", e, v, d);
            verifier(e < -20 && std::abs(d) < 1100, t);
        }
        verifier(ajouter(avant, apres) == 3 && lire(apres).empreinte == b.empreinte, "fichier déjà là : pas remplacé");
        verifier(ajouter(apres, dos / (base + L"-encore." + c.ext)) == 6, "déjà un 5.1 : refusé");
        int restes = 0;
        for (const auto &f : fs::directory_iterator(dos))
            restes += f.path().extension() == L".part" || f.path().stem().wstring().ends_with(L"-encore");
        verifier(restes == 0, "aucun fichier de passage oublié");
    }
    if (argc > 3) { // une vraie vidéo : le mélange doit rester celui de sa stéréo, avec les deux méthodes
        montage(argv[3], 25 * 30);
        for (const wchar_t *m : {L"simple", L"ia"}) {
            if (m == std::wstring(L"ia") && modele.empty())
                continue;
            const Lu l = exporter({m == std::wstring(L"ia") ? L"vrai-ia.mkv" : L"vrai-simple.mkv", L"matroska", L"libopenh264", L"flac", L"0", m, L"51", 0});
            if (l.sons.size() != 2)
                continue;
            const PisteLue &p = l.sons[0];
            std::printf("       niveaux : avant %.1f / %.1f, centre %.1f, caisson %.1f, arrière %.1f / %.1f dB ; stéréo %.1f\n", efficace(p.x[0]), efficace(p.x[1]),
                        efficace(p.x[2]), efficace(p.x[3]), efficace(p.x[4]), efficace(p.x[5]), efficace(l.sons[1].x[0]));
            std::vector<float> mg;
            for (size_t i = 0; i < p.x[0].size(); ++i)
                mg.push_back(p.x[0][i] + 0.70710678f * (p.x[2][i] + p.x[4][i]));
            int dg = 0;
            double vg = 0;
            const double e = ecart(l.sons[1].x[0], mg, dg, vg);
            verifier(e < -20, "vraie vidéo, mélangé en stéréo : écart " + std::to_string(e) + " dB, volume " + std::to_string(vg));
        }
    }
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "À CORRIGER" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
