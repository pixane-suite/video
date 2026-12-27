#include "surround.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libavutil/tx.h>
#include <libswresample/swresample.h>
}

namespace {

constexpr int FREQ = 48000;
constexpr float MELANGE = 0.70710678f; // part du centre et de l'arrière dans un mélange stéréo

// Un son lu en stéréo, flottants entrelacés, à la fréquence voulue, par petits morceaux (un film entier ne tient pas en
// mémoire). Après la fin : des zéros.
class Lecteur
{
public:
    ~Lecteur()
    {
        swr_free(&m_swr);
        avcodec_free_context(&m_c);
        av_frame_free(&m_f);
        av_packet_free(&m_p);
        avformat_close_input(&m_e);
    }
    bool ouvrir(const std::string &chemin, int frequence)
    {
        if (avformat_open_input(&m_e, chemin.c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(m_e, nullptr) < 0)
            return false;
        const AVCodec *codec = nullptr;
        m_flux = av_find_best_stream(m_e, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
        if (m_flux < 0 || !codec)
            return false;
        m_c = avcodec_alloc_context3(codec);
        m_f = av_frame_alloc();
        m_p = av_packet_alloc();
        if (!m_c || !m_f || !m_p || avcodec_parameters_to_context(m_c, m_e->streams[m_flux]->codecpar) < 0
            || (m_c->pkt_timebase = m_e->streams[m_flux]->time_base, avcodec_open2(m_c, codec, nullptr)) < 0) // sinon début du son faux
            return false;
        if (m_c->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) {
            const int n = m_c->ch_layout.nb_channels;
            av_channel_layout_uninit(&m_c->ch_layout);
            av_channel_layout_default(&m_c->ch_layout, n);
        }
        const AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
        return swr_alloc_set_opts2(&m_swr, &stereo, AV_SAMPLE_FMT_FLT, frequence, &m_c->ch_layout, m_c->sample_fmt,
                                   m_c->sample_rate, 0, nullptr) >= 0
               && swr_init(m_swr) >= 0;
    }
    double debut = 0; // seconde du premier son, connue après la première lecture
    // « n » échantillons par canal ; renvoie ceux qui viennent vraiment du fichier
    int lire(float *sortie, int n)
    {
        while (int(m_reste.size() - m_debut) / 2 < n && !m_fini)
            avancer();
        const int la = std::min(n, int(m_reste.size() - m_debut) / 2);
        std::copy_n(m_reste.data() + m_debut, size_t(la) * 2, sortie);
        std::fill(sortie + size_t(la) * 2, sortie + size_t(n) * 2, 0.0f);
        m_debut += size_t(la) * 2;
        if (m_debut > (1u << 18)) {
            m_reste.erase(m_reste.begin(), m_reste.begin() + ptrdiff_t(m_debut));
            m_debut = 0;
        }
        return la;
    }

private:
    void convertir(const AVFrame *f)
    {
        // un trou dans le son du fichier (changement de source, coupe) : du silence, sinon la suite serait en avance
        if (f && f->pts != AV_NOPTS_VALUE) {
            const double t = f->pts * av_q2d(m_e->streams[m_flux]->time_base);
            if (m_attendu > -1e8 && t > m_attendu + 0.04 && t < m_attendu + 3600)
                swr_inject_silence(m_swr, int((t - m_attendu) * f->sample_rate));
            if (m_attendu <= -1e8)
                debut = t;
            if (m_attendu <= -1e8 || t > m_attendu + 0.04)
                m_attendu = t;
            m_attendu += double(f->nb_samples) / f->sample_rate;
        }
        const int place = swr_get_out_samples(m_swr, f ? f->nb_samples : 0) + 32;
        const size_t avant = m_reste.size();
        m_reste.resize(avant + size_t(place) * 2);
        uint8_t *s = reinterpret_cast<uint8_t *>(m_reste.data() + avant);
        const int n = swr_convert(m_swr, &s, place, f ? const_cast<const uint8_t **>(f->extended_data) : nullptr,
                                  f ? f->nb_samples : 0);
        m_reste.resize(avant + size_t(std::max(0, n)) * 2);
    }
    void avancer()
    {
        for (;;) {
            const int r = avcodec_receive_frame(m_c, m_f);
            if (r >= 0) {
                convertir(m_f);
                av_frame_unref(m_f);
                return;
            }
            if (r != AVERROR(EAGAIN)) {
                convertir(nullptr); // ce que le changement de fréquence retenait encore
                m_fini = true;
                return;
            }
            int l;
            while ((l = av_read_frame(m_e, m_p)) >= 0 && m_p->stream_index != m_flux)
                av_packet_unref(m_p);
            avcodec_send_packet(m_c, l >= 0 ? m_p : nullptr);
            av_packet_unref(m_p);
        }
    }

    AVFormatContext *m_e = nullptr;
    AVCodecContext *m_c = nullptr;
    SwrContext *m_swr = nullptr;
    AVFrame *m_f = nullptr;
    AVPacket *m_p = nullptr;
    int m_flux = -1;
    double m_attendu = -1e9;
    bool m_fini = false;
    std::vector<float> m_reste;
    size_t m_debut = 0;
};

using Cplx = std::complex<float>;
constexpr int N = 4096, PAS = 1024, BANDES = N / 2 + 1; // 85 ms, recouvrement de trois quarts

struct Fourier {
    AVTXContext *aller = nullptr, *retour = nullptr;
    av_tx_fn f = nullptr, g = nullptr;
    // av_tx demande une mémoire alignée, et le retour abîme son entrée
    float *temps = static_cast<float *>(av_malloc(sizeof(float) * (N + 16)));
    Cplx *bandes = static_cast<Cplx *>(av_malloc(sizeof(Cplx) * (BANDES + 16)));
    bool ok = false;
    Fourier()
    {
        float a = 1.0f, b = 1.0f / N;
        ok = temps && bandes && av_tx_init(&aller, &f, AV_TX_FLOAT_RDFT, 0, N, &a, 0) >= 0
             && av_tx_init(&retour, &g, AV_TX_FLOAT_RDFT, 1, N, &b, 0) >= 0;
    }
    ~Fourier()
    {
        av_tx_uninit(&aller);
        av_tx_uninit(&retour);
        av_free(temps);
        av_free(bandes);
    }
};

// Ressemblance de deux canaux, par bande, suivie dans le temps (sinon les masques tremblent).
struct Suivi {
    std::vector<float> gg = std::vector<float>(BANDES), dd = std::vector<float>(BANDES);
    std::vector<Cplx> gd = std::vector<Cplx>(BANDES);
    void noter(const std::vector<Cplx> &g, const std::vector<Cplx> &d)
    {
        constexpr float a = 0.8f;
        for (int k = 0; k < BANDES; ++k) {
            gg[k] = a * gg[k] + (1 - a) * std::norm(g[k]);
            dd[k] = a * dd[k] + (1 - a) * std::norm(d[k]);
            gd[k] = a * gd[k] + (1 - a) * g[k] * std::conj(d[k]);
        }
    }
    // 1 : même son des deux côtés (au milieu) ; 0 : d'un seul côté, ou sans rapport
    float milieu(int k) const
    {
        const float s = std::clamp(2 * gd[k].real() / (gg[k] + dd[k] + 1e-12f), 0.0f, 1.0f);
        return s * s;
    }
    // 1 : présent des deux côtés mais différent (réverbération, ambiance) ; 0 : même son, ou un instrument d'un côté
    float ambiance(int k) const
    {
        const float p = std::sqrt(gg[k] * dd[k]);
        if (p < 1e-12f)
            return 0;
        return std::clamp(1 - std::abs(gd[k]) / p, 0.0f, 1.0f) * 2 * p / (gg[k] + dd[k] + 1e-12f);
    }
};

float monte(float x, float a, float b) // 0 sous a, 1 après b
{
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

} // namespace

bool creerSurround(const std::string &son, const std::string &voix, const std::string &autres, double arriere,
                   const std::string &sortie, double &crete, std::string &erreur, const std::function<void(double)> &avance)
{
    const bool ia = !voix.empty();
    Lecteur lo, lv, la;
    if (!lo.ouvrir(son, FREQ) || (ia && (!lv.ouvrir(voix, FREQ) || !la.ouvrir(autres, FREQ)))) {
        erreur = "son illisible";
        return false;
    }
    std::ofstream f(std::filesystem::u8path(sortie), std::ios::binary | std::ios::trunc);
    Fourier tf;
    if (!f || !tf.ok) {
        erreur = "ecriture impossible";
        return false;
    }
    const float ar = float(std::clamp(arriere, 0.0, 1.0));
    std::vector<float> fenetre(N), basses(BANDES), voies(BANDES), fond(BANDES);
    for (int i = 0; i < N; ++i) // racine de Hann, à l'aller et au retour : leur somme vaut 2 avec ce recouvrement
        fenetre[i] = float(std::sin(3.14159265358979 * i / N));
    for (int k = 0; k < BANDES; ++k) {
        const float hz = float(k) * FREQ / N;
        basses[k] = 1 - monte(hz, 80, 120);   // caisson
        voies[k] = monte(hz, 90, 160);        // centre : les graves restent dans les grandes enceintes avant
        fond[k] = monte(hz, 150, 300);        // arrière
    }
    // sources : 0 son d'origine, 1 voix, 2 autres instruments ; chacune gauche et droite
    const int sources = ia ? 3 : 1;
    std::vector<float> entree[3][2];
    std::vector<Cplx> bandes[3][2];
    for (auto &s : entree)
        for (auto &c : s)
            c.assign(N, 0.0f);
    for (auto &s : bandes)
        for (auto &c : s)
            c.resize(BANDES);
    Suivi suiviSon, suiviVoix, suiviAutres;
    enum { Centre, Caisson, Gauche, Droite, NB };
    std::vector<float> somme[NB];
    std::vector<Cplx> cible[NB];
    for (int i = 0; i < NB; ++i) {
        somme[i].assign(N, 0.0f);
        cible[i].resize(BANDES);
    }
    std::vector<float> lu(size_t(PAS) * 2), ecrit(size_t(PAS) * 6);
    Lecteur *lecteurs[3] = {&lo, &lv, &la};
    long long total = 0, sortis = -(N - PAS); // la première fenêtre commence avant le son
    bool fini = false;
    crete = 0;
    while (!fini || sortis < total) {
        for (int s = 0; s < sources; ++s) {
            const int n = lecteurs[s]->lire(lu.data(), PAS);
            if (s == 0) {
                total += n;
                fini = fini || n < PAS;
            }
            for (int c = 0; c < 2; ++c) {
                auto &e = entree[s][c];
                std::copy(e.begin() + PAS, e.end(), e.begin());
                for (int i = 0; i < PAS; ++i)
                    e[N - PAS + i] = lu[size_t(i) * 2 + c];
                for (int i = 0; i < N; ++i)
                    tf.temps[i] = e[i] * fenetre[i];
                tf.f(tf.aller, tf.bandes, tf.temps, sizeof(float));
                std::copy_n(tf.bandes, BANDES, bandes[s][c].begin());
            }
        }
        suiviSon.noter(bandes[0][0], bandes[0][1]);
        if (ia) {
            suiviVoix.noter(bandes[1][0], bandes[1][1]);
            suiviAutres.noter(bandes[2][0], bandes[2][1]);
        }
        for (int k = 0; k < BANDES; ++k) {
            const Cplx g = bandes[0][0][k], d = bandes[0][1][k], m = 0.5f * (g + d);
            cible[Caisson][k] = 0.22f * basses[k] * m; // en plus des enceintes avant, qui gardent leurs graves
            if (ia) {
                cible[Centre][k] = voies[k] * 0.85f * suiviVoix.milieu(k) * 0.5f * (bandes[1][0][k] + bandes[1][1][k]) / MELANGE;
                const float a = fond[k] * 0.9f * ar * std::max(0.6f, std::min(1.0f, 1.8f * suiviAutres.ambiance(k))) / MELANGE;
                cible[Gauche][k] = a * bandes[2][0][k];
                cible[Droite][k] = a * bandes[2][1][k];
            } else {
                cible[Centre][k] = voies[k] * 0.7f * suiviSon.milieu(k) * m / MELANGE;
                const float a = fond[k] * 0.9f * ar * std::min(1.0f, 1.8f * suiviSon.ambiance(k)) / MELANGE;
                cible[Gauche][k] = a * g;
                cible[Droite][k] = a * d;
            }
        }
        for (int c = 0; c < NB; ++c) {
            std::copy(cible[c].begin(), cible[c].end(), tf.bandes);
            tf.bandes[0].imag(0);
            tf.bandes[BANDES - 1].imag(0);
            tf.g(tf.retour, tf.temps, tf.bandes, sizeof(Cplx));
            for (int i = 0; i < N; ++i)
                somme[c][i] += tf.temps[i] * fenetre[i] * 0.5f;
        }
        // les PAS premiers échantillons de la fenêtre sont complets ; l'avant : le son d'origine moins ce qui est parti
        for (int i = 0; i < PAS; ++i) {
            const float pris = MELANGE * somme[Centre][i];
            float *o = &ecrit[size_t(i) * 6];
            o[0] = entree[0][0][i] - pris - MELANGE * somme[Gauche][i];
            o[1] = entree[0][1][i] - pris - MELANGE * somme[Droite][i];
            o[2] = somme[Centre][i];
            o[3] = somme[Caisson][i];
            o[4] = somme[Gauche][i];
            o[5] = somme[Droite][i];
        }
        const long long de = std::max(0LL, -sortis), a = std::min<long long>(PAS, fini ? total - sortis : PAS);
        if (a > de) {
            for (long long i = de * 6; i < a * 6; ++i)
                crete = std::max(crete, double(std::abs(ecrit[size_t(i)])));
            f.write(reinterpret_cast<const char *>(&ecrit[size_t(de) * 6]), std::streamsize((a - de) * 6 * sizeof(float)));
        }
        sortis += PAS;
        if (avance && (sortis / PAS) % 200 == 0)
            avance(double(sortis) / FREQ);
        for (auto &s : somme) {
            std::copy(s.begin() + PAS, s.end(), s.begin());
            std::fill(s.end() - PAS, s.end(), 0.0f);
        }
    }
    f.close();
    if (!f || total <= 0) {
        erreur = total <= 0 ? "pas de son" : "ecriture impossible (disque plein ?)";
        return false;
    }
    return true;
}

bool sonPourIa(const std::string &son, const std::string &sortie, std::string &erreur)
{
    Lecteur l;
    std::ofstream f(std::filesystem::u8path(sortie), std::ios::binary | std::ios::trunc);
    if (!l.ouvrir(son, 44100) || !f) {
        erreur = "son illisible";
        return false;
    }
    auto entete = [&](uint32_t donnees) {
        const uint32_t riff = 36 + donnees, fmt = 16, freq = 44100, octets = 44100 * 4;
        const uint16_t pcm = 1, canaux = 2, bloc = 4, bits = 16;
        f.seekp(0);
        f.write("RIFF", 4).write(reinterpret_cast<const char *>(&riff), 4).write("WAVEfmt ", 8);
        f.write(reinterpret_cast<const char *>(&fmt), 4).write(reinterpret_cast<const char *>(&pcm), 2);
        f.write(reinterpret_cast<const char *>(&canaux), 2).write(reinterpret_cast<const char *>(&freq), 4);
        f.write(reinterpret_cast<const char *>(&octets), 4).write(reinterpret_cast<const char *>(&bloc), 2);
        f.write(reinterpret_cast<const char *>(&bits), 2).write("data", 4);
        f.write(reinterpret_cast<const char *>(&donnees), 4);
    };
    entete(0);
    std::vector<float> x(8192);
    std::vector<int16_t> s(8192);
    uint64_t total = 0;
    for (int n; total <= 45ull * 60 * 44100 * 4 && (n = l.lire(x.data(), 4096)) > 0; total += uint64_t(n) * 4) {
        for (int i = 0; i < n * 2; ++i)
            s[size_t(i)] = int16_t(std::lround(std::clamp(x[size_t(i)], -1.0f, 1.0f) * 32767));
        f.write(reinterpret_cast<const char *>(s.data()), n * 4);
    }
    if (total == 0 || total > 45ull * 60 * 44100 * 4) { // pixane-ia garde tout en mémoire
        erreur = total ? "son trop long pour la separation par IA" : "pas de son";
        return false;
    }
    entete(uint32_t(total));
    return bool(f);
}

namespace {

// Une piste de son : lue en flottants, encodée, donnée paquet par paquet.
class Piste
{
public:
    ~Piste()
    {
        av_audio_fifo_free(m_file);
        swr_free(&m_swr);
        avcodec_free_context(&m_c);
        av_packet_free(&paquet);
    }
    bool ouvrir(AVFormatContext *o, const std::string &codec, int debit, int canaux, const std::string &source, float gain, double depart = 0)
    {
        const AVCodec *c = avcodec_find_encoder_by_name(codec.c_str());
        m_canaux = canaux;
        m_gain = gain;
        m_pts = int64_t(std::llround(depart * FREQ));
        if (canaux == 6)
            m_brut.open(std::filesystem::u8path(source), std::ios::binary);
        if (!c || (canaux == 6 ? !m_brut : !m_lecteur.ouvrir(source, FREQ)))
            return false;
        m_c = avcodec_alloc_context3(c);
        paquet = av_packet_alloc();
        m_c->sample_rate = FREQ;
        m_c->time_base = {1, FREQ};
        // même ordre des canaux pour « arrière » et « côtés » : celui que l'encodeur accepte (AC3 : côtés, AAC : arrière)
        AVChannelLayout place = AV_CHANNEL_LAYOUT_STEREO;
        if (canaux == 6)
            place = AV_CHANNEL_LAYOUT_5POINT1;
        const void *liste = nullptr;
        int nb = 0;
        if (avcodec_get_supported_config(m_c, c, AV_CODEC_CONFIG_CHANNEL_LAYOUT, 0, &liste, &nb) >= 0 && liste) {
            const auto *l = static_cast<const AVChannelLayout *>(liste);
            bool vu = false;
            for (int i = 0; i < nb && !vu; ++i)
                vu = av_channel_layout_compare(&l[i], &place) == 0;
            const AVChannelLayout dos = AV_CHANNEL_LAYOUT_5POINT1_BACK;
            for (int i = 0; i < nb && !vu; ++i)
                if (canaux == 6 && av_channel_layout_compare(&l[i], &dos) == 0) {
                    place = dos;
                    vu = true;
                }
            if (!vu)
                return false;
        } else if (canaux == 6 && (codec == "libopus" || codec == "aac")) {
            place = AV_CHANNEL_LAYOUT_5POINT1_BACK;
        }
        av_channel_layout_copy(&m_c->ch_layout, &place);
        m_c->sample_fmt = AV_SAMPLE_FMT_FLTP;
        if (avcodec_get_supported_config(m_c, c, AV_CODEC_CONFIG_SAMPLE_FORMAT, 0, &liste, &nb) >= 0 && liste && nb > 0) {
            const auto *s = static_cast<const AVSampleFormat *>(liste);
            m_c->sample_fmt = s[0];
            for (int i = 0; i < nb; ++i) // FLAC : 24 bits plutôt que 16
                if (codec == "flac" && s[i] == AV_SAMPLE_FMT_S32) {
                    m_c->sample_fmt = s[i];
                    m_c->bits_per_raw_sample = 24;
                }
        }
        if (codec != "flac" && codec.rfind("pcm_", 0) != 0)
            m_c->bit_rate = int64_t(debit) * 1000;
        if (o->oformat->flags & AVFMT_GLOBALHEADER)
            m_c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        if (canaux == 6) // AC3, E-AC3 : dit aux ampli et télés 2.0 comment refaire exactement la stéréo
            for (const char *n : {"center_mixlev", "surround_mixlev", "loro_cmixlev", "loro_surmixlev", "ltrt_cmixlev", "ltrt_surmixlev"})
                av_opt_set_double(m_c->priv_data, n, 0.7071, 0);
        if (avcodec_open2(m_c, c, nullptr) < 0)
            return false;
        flux = avformat_new_stream(o, nullptr);
        if (!flux || avcodec_parameters_from_context(flux->codecpar, m_c) < 0)
            return false;
        flux->time_base = {1, FREQ};
        m_bloc = m_c->frame_size > 0 ? m_c->frame_size : 1024;
        m_file = av_audio_fifo_alloc(m_c->sample_fmt, canaux, m_bloc * 4);
        return m_file
               && swr_alloc_set_opts2(&m_swr, &place, m_c->sample_fmt, FREQ, &place, AV_SAMPLE_FMT_FLT, FREQ, 0, nullptr) >= 0
               && swr_init(m_swr) >= 0;
    }
    // paquet suivant dans « paquet » (temps du flux de sortie) ; faux : fini, ou erreur
    bool suivant()
    {
        for (;;) {
            const int r = avcodec_receive_packet(m_c, paquet);
            if (r >= 0) {
                seconde = (paquet->pts != AV_NOPTS_VALUE ? paquet->pts : m_pts) / double(FREQ);
                av_packet_rescale_ts(paquet, m_c->time_base, flux->time_base);
                paquet->stream_index = flux->index;
                return true;
            }
            if (r != AVERROR(EAGAIN)) {
                erreur = r != AVERROR_EOF;
                return false;
            }
            if (!donner())
                return false;
        }
    }

    AVStream *flux = nullptr;
    AVPacket *paquet = nullptr;
    double seconde = 0;
    bool erreur = false;

private:
    bool donner()
    {
        std::vector<float> x(size_t(4096) * m_canaux);
        while (!m_fini && av_audio_fifo_size(m_file) < m_bloc) {
            int n = 0;
            if (m_canaux == 6) {
                m_brut.read(reinterpret_cast<char *>(x.data()), std::streamsize(x.size() * sizeof(float)));
                n = int(m_brut.gcount() / (6 * sizeof(float)));
            } else {
                n = m_lecteur.lire(x.data(), 4096);
            }
            if (n <= 0) {
                m_fini = true;
                break;
            }
            for (size_t i = 0; i < size_t(n) * m_canaux; ++i)
                x[i] *= m_gain;
            uint8_t **t = nullptr;
            av_samples_alloc_array_and_samples(&t, nullptr, m_canaux, n, m_c->sample_fmt, 0);
            const uint8_t *e = reinterpret_cast<const uint8_t *>(x.data());
            const int c = swr_convert(m_swr, t, n, &e, n);
            const bool ok = c == n && av_audio_fifo_write(m_file, reinterpret_cast<void **>(t), c) == c;
            av_freep(&t[0]);
            av_freep(&t);
            if (!ok) {
                erreur = true;
                return false;
            }
        }
        const int n = std::min(m_bloc, av_audio_fifo_size(m_file));
        if (n <= 0)
            return avcodec_send_frame(m_c, nullptr) >= 0;
        AVFrame *f = av_frame_alloc();
        f->nb_samples = n;
        f->format = m_c->sample_fmt;
        f->sample_rate = FREQ;
        av_channel_layout_copy(&f->ch_layout, &m_c->ch_layout);
        bool ok = av_frame_get_buffer(f, 0) >= 0 && av_audio_fifo_read(m_file, reinterpret_cast<void **>(f->extended_data), n) == n;
        f->pts = m_pts;
        m_pts += n;
        ok = ok && avcodec_send_frame(m_c, f) >= 0;
        av_frame_free(&f);
        erreur = erreur || !ok;
        return ok;
    }

    AVCodecContext *m_c = nullptr;
    SwrContext *m_swr = nullptr;
    AVAudioFifo *m_file = nullptr;
    Lecteur m_lecteur;
    std::ifstream m_brut;
    int m_canaux = 2, m_bloc = 1024;
    float m_gain = 1;
    int64_t m_pts = 0;
    bool m_fini = false;
};

} // namespace

bool assemblerSurround(const std::string &video, const std::string &mix, double crete, const std::string &son,
                       const ReglagesSurround &r, const std::string &sortie, const std::string &format,
                       const std::string &movflags, std::string &erreur)
{
    AVFormatContext *v = nullptr, *o = nullptr;
    AVPacket *pv = av_packet_alloc();
    AVDictionary *options = nullptr;
    bool ok = false;
    {
        Piste p51, p20;
        do {
            if (avformat_open_input(&v, video.c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(v, nullptr) < 0) {
                erreur = "image illisible";
                break;
            }
            const int iv = av_find_best_stream(v, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
            if (iv < 0 || avformat_alloc_output_context2(&o, nullptr, format.empty() ? nullptr : format.c_str(), sortie.c_str()) < 0) {
                erreur = "format de sortie";
                break;
            }
            AVStream *ev = v->streams[iv], *sv = avformat_new_stream(o, nullptr);
            if (!sv || avcodec_parameters_copy(sv->codecpar, ev->codecpar) < 0)
                break;
            const unsigned marque = sv->codecpar->codec_tag;
            if (marque && o->oformat->codec_tag && av_codec_get_id(o->oformat->codec_tag, marque) != sv->codecpar->codec_id)
                sv->codecpar->codec_tag = 0;
            sv->time_base = ev->time_base;
            sv->avg_frame_rate = ev->avg_frame_rate;
            sv->r_frame_rate = ev->r_frame_rate;
            sv->sample_aspect_ratio = ev->sample_aspect_ratio;
            sv->disposition = AV_DISPOSITION_DEFAULT;
            for (const char *cle : {"artist", "title", "date"})
                if (const AVDictionaryEntry *e = av_dict_get(v->metadata, cle, nullptr, 0))
                    av_dict_set(&o->metadata, cle, e->value, 0);
            // la crête du 5.1 reste sous -1 dB
            const float gain = crete > 0.891 ? float(0.891 / crete) : 1.0f;
            auto piste51 = [&] { return p51.ouvrir(o, r.codec, r.debit, 6, mix, gain); };
            auto piste20 = [&] { return !r.stereo || p20.ouvrir(o, r.codecStereo, r.debitStereo, 2, son, 1.0f); };
            // la piste lue d'office est la première, et la seule marquée « par défaut » : les lecteurs suivent l'un ou l'autre
            if (!(r.stereo && r.stereoDefaut ? piste20() && piste51() : piste51() && piste20())) {
                erreur = "codec de son";
                break;
            }
            auto nommer = [&](Piste &p, const char *nom, bool defaut) {
                p.flux->disposition = defaut ? AV_DISPOSITION_DEFAULT : 0;
                av_dict_set(&p.flux->metadata, "title", nom, 0);        // MKV
                av_dict_set(&p.flux->metadata, "handler_name", nom, 0); // MP4, MOV
            };
            nommer(p51, "5.1", !(r.stereo && r.stereoDefaut));
            if (r.stereo)
                nommer(p20, "Stereo", r.stereoDefaut);
            if (avio_open(&o->pb, sortie.c_str(), AVIO_FLAG_WRITE) < 0)
                break;
            if (!movflags.empty())
                av_dict_set(&options, "movflags", movflags.c_str(), 0);
            if (avformat_write_header(o, &options) < 0) {
                erreur = "ce son n'est pas accepte par ce format de fichier";
                break;
            }
            // MKV ne donne pas le temps de décodage des premières images quand l'encodeur en a changé l'ordre : refait, toujours
            // croissant et jamais après le temps d'affichage
            int64_t dernier = AV_NOPTS_VALUE;
            const int64_t uneImage = ev->avg_frame_rate.num > 0 ? av_rescale_q(1, av_inv_q(ev->avg_frame_rate), ev->time_base) : 1;
            auto image = [&] {
                while (av_read_frame(v, pv) >= 0) {
                    if (pv->stream_index == iv) {
                        if (pv->dts == AV_NOPTS_VALUE)
                            pv->dts = dernier == AV_NOPTS_VALUE ? pv->pts - 4 * uneImage : dernier + 1;
                        dernier = pv->dts;
                        return true;
                    }
                    av_packet_unref(pv);
                }
                return false;
            };
            bool ei = image(), e51 = p51.suivant(), e20 = r.stereo && p20.suivant(), bon = ei && e51 && (e20 || !r.stereo);
            while (bon && (ei || e51 || e20)) {
                const double ti = ei ? (pv->dts != AV_NOPTS_VALUE ? pv->dts : pv->pts) * av_q2d(ev->time_base) : 1e18;
                const double t51 = e51 ? p51.seconde : 1e18, t20 = e20 ? p20.seconde : 1e18;
                if (ti <= std::min(t51, t20)) {
                    av_packet_rescale_ts(pv, ev->time_base, sv->time_base);
                    pv->stream_index = sv->index;
                    pv->pos = -1;
                    bon = av_interleaved_write_frame(o, pv) >= 0;
                    av_packet_unref(pv);
                    ei = image();
                } else if (t51 <= t20) {
                    bon = av_interleaved_write_frame(o, p51.paquet) >= 0;
                    e51 = p51.suivant();
                } else {
                    bon = av_interleaved_write_frame(o, p20.paquet) >= 0;
                    e20 = p20.suivant();
                }
            }
            bon = bon && !p51.erreur && !p20.erreur;
            if (av_write_trailer(o) < 0 || !bon) {
                erreur = "ecriture impossible";
                break;
            }
            ok = true;
        } while (false);
    }
    av_dict_free(&options);
    av_packet_free(&pv);
    avformat_close_input(&v);
    if (o) {
        if (o->pb && avio_closep(&o->pb) < 0)
            ok = false;
        avformat_free_context(o);
    }
    if (!ok && erreur.empty())
        erreur = "fichier de sortie";
    return ok;
}

VideoFinie lireVideoFinie(const std::string &fichier)
{
    VideoFinie v;
    AVFormatContext *e = nullptr;
    if (avformat_open_input(&e, fichier.c_str(), nullptr, nullptr) < 0)
        return v;
    v.lisible = avformat_find_stream_info(e, nullptr) >= 0;
    v.duree = e->duration > 0 ? e->duration / double(AV_TIME_BASE) : 0;
    for (unsigned i = 0; i < e->nb_streams; ++i) {
        const AVCodecParameters *c = e->streams[i]->codecpar;
        v.image = v.image || (c->codec_type == AVMEDIA_TYPE_VIDEO && !(e->streams[i]->disposition & AV_DISPOSITION_ATTACHED_PIC));
        if (c->codec_type == AVMEDIA_TYPE_AUDIO)
            v.canaux = std::max(v.canaux, c->ch_layout.nb_channels);
    }
    avformat_close_input(&e);
    Lecteur l;
    std::vector<float> x(2048);
    if (v.canaux > 0 && l.ouvrir(fichier, FREQ) && l.lire(x.data(), 1024) > 0)
        v.debut = l.debut;
    else
        v.canaux = 0;
    return v;
}

namespace {

// Empreinte de ce qui est recopié (FNV-1a, 64 bits) et nombre d'octets : comparée après relecture.
struct Empreinte {
    uint64_t h = 1469598103934665603ull, octets = 0;
    void ajouter(const AVPacket *p)
    {
        for (int i = 0; i < p->size; ++i)
            h = (h ^ p->data[i]) * 1099511628211ull;
        octets += uint64_t(p->size);
    }
    bool operator==(const Empreinte &) const = default;
};

bool imageOuSon(const AVStream *s)
{
    return (s->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && !(s->disposition & AV_DISPOSITION_ATTACHED_PIC))
           || s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO;
}

void copierChapitres(const AVFormatContext *de, AVFormatContext *vers)
{
    if (!de->nb_chapters)
        return;
    vers->chapters = static_cast<AVChapter **>(av_calloc(de->nb_chapters, sizeof(AVChapter *)));
    if (!vers->chapters)
        return;
    for (unsigned i = 0; i < de->nb_chapters; ++i) {
        auto *c = static_cast<AVChapter *>(av_mallocz(sizeof(AVChapter)));
        if (!c)
            return;
        c->id = de->chapters[i]->id;
        c->time_base = de->chapters[i]->time_base;
        c->start = de->chapters[i]->start;
        c->end = de->chapters[i]->end;
        av_dict_copy(&c->metadata, de->chapters[i]->metadata, 0);
        vers->chapters[vers->nb_chapters++] = c;
    }
}

} // namespace

bool ajouterSurround(const std::string &video, const std::string &mix, double crete, double debut, const ReglagesSurround &r,
                     const std::string &sortie, const std::string &format, const std::string &movflags, std::string &erreur,
                     const std::function<void(double)> &avance)
{
    AVFormatContext *v = nullptr, *o = nullptr;
    AVPacket *p = av_packet_alloc();
    AVDictionary *options = nullptr;
    std::vector<int> place;              // flux de l'original -> flux du fichier écrit
    std::vector<Empreinte> avant;        // par flux du fichier écrit
    bool ok = false;
    {
        Piste p51;
        do {
            if (avformat_open_input(&v, video.c_str(), nullptr, nullptr) < 0 || avformat_find_stream_info(v, nullptr) < 0) {
                erreur = "video illisible";
                break;
            }
            if (avformat_alloc_output_context2(&o, nullptr, format.c_str(), sortie.c_str()) < 0) {
                erreur = "format de sortie";
                break;
            }
            av_dict_copy(&o->metadata, v->metadata, 0);
            copierChapitres(v, o);
            place.assign(v->nb_streams, -1);
            auto copier = [&](unsigned i) {
                const AVStream *e = v->streams[i];
                const bool pochette = e->disposition & AV_DISPOSITION_ATTACHED_PIC, mkv = format == "matroska";
                if (format == "webm" && (pochette || e->codecpar->codec_type == AVMEDIA_TYPE_ATTACHMENT))
                    return true; // pas de fichier joint en WebM
                AVStream *s = avformat_new_stream(o, nullptr);
                if (s && pochette && mkv) { // MKV : la pochette est un fichier joint, pas une image de la vidéo
                    const AVPacket &a = e->attached_pic;
                    av_dict_copy(&s->metadata, e->metadata, 0);
                    const bool png = e->codecpar->codec_id == AV_CODEC_ID_PNG;
                    av_dict_set(&s->metadata, "mimetype", png ? "image/png" : "image/jpeg", AV_DICT_DONT_OVERWRITE);
                    av_dict_set(&s->metadata, "filename", png ? "cover.png" : "cover.jpg", AV_DICT_DONT_OVERWRITE);
                    s->codecpar->codec_type = AVMEDIA_TYPE_ATTACHMENT;
                    s->codecpar->codec_id = e->codecpar->codec_id;
                    s->codecpar->extradata = static_cast<uint8_t *>(av_mallocz(size_t(a.size) + AV_INPUT_BUFFER_PADDING_SIZE));
                    if (!s->codecpar->extradata)
                        return false;
                    std::copy(a.data, a.data + a.size, s->codecpar->extradata);
                    s->codecpar->extradata_size = a.size;
                    return true;
                }
                if (!s || avcodec_parameters_copy(s->codecpar, e->codecpar) < 0)
                    return false;
                const unsigned marque = s->codecpar->codec_tag;
                if (marque && o->oformat->codec_tag && av_codec_get_id(o->oformat->codec_tag, marque) != s->codecpar->codec_id)
                    s->codecpar->codec_tag = 0;
                s->time_base = e->time_base;
                s->avg_frame_rate = e->avg_frame_rate;
                s->r_frame_rate = e->r_frame_rate;
                s->sample_aspect_ratio = e->sample_aspect_ratio;
                s->disposition = e->disposition;
                av_dict_copy(&s->metadata, e->metadata, 0);
                for (const char *n : {"DURATION", "BPS", "NUMBER_OF_FRAMES", "NUMBER_OF_BYTES"})
                    av_dict_set(&s->metadata, n, nullptr, 0);
                place[i] = s->index;
                return true;
            };
            auto type = [&](unsigned i) { return v->streams[i]->codecpar->codec_type; };
            const int choisi = av_find_best_stream(v, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
            auto piste51 = [&] {
                if (!p51.ouvrir(o, r.codec, r.debit, 6, mix, crete > 0.891 ? float(0.891 / crete) : 1.0f, debut))
                    return false;
                av_dict_set(&p51.flux->metadata, "title", "5.1", 0);
                av_dict_set(&p51.flux->metadata, "handler_name", "5.1", 0);
                if (choisi >= 0)
                    if (const AVDictionaryEntry *l = av_dict_get(v->streams[choisi]->metadata, "language", nullptr, 0))
                        av_dict_set(&p51.flux->metadata, "language", l->value, 0);
                return true;
            };
            // image, puis les sons (le 5.1 en premier s'il est lu d'office), puis le reste ; pochettes en dernier, comme à la relecture
            auto pochette = [&](unsigned i) { return type(i) == AVMEDIA_TYPE_VIDEO && (v->streams[i]->disposition & AV_DISPOSITION_ATTACHED_PIC); };
            bool bon = true;
            for (unsigned i = 0; i < v->nb_streams; ++i)
                if (type(i) == AVMEDIA_TYPE_VIDEO && !pochette(i))
                    bon = bon && copier(i);
            if (!r.stereoDefaut)
                bon = bon && piste51();
            if (r.stereo)
                for (unsigned i = 0; i < v->nb_streams; ++i)
                    if (type(i) == AVMEDIA_TYPE_AUDIO)
                        bon = bon && copier(i);
            if (r.stereoDefaut)
                bon = bon && piste51();
            for (unsigned i = 0; i < v->nb_streams; ++i)
                if (type(i) == AVMEDIA_TYPE_SUBTITLE)
                    bon = bon && copier(i);
            for (unsigned i = 0; i < v->nb_streams; ++i)
                if (type(i) == AVMEDIA_TYPE_ATTACHMENT || pochette(i))
                    bon = bon && copier(i);
            if (!bon) {
                erreur = "codec de son";
                break;
            }
            // une seule piste de son lue d'office
            for (unsigned i = 0; i < v->nb_streams; ++i)
                if (type(i) == AVMEDIA_TYPE_AUDIO && place[i] >= 0) {
                    AVStream *s = o->streams[place[i]];
                    s->disposition &= ~AV_DISPOSITION_DEFAULT;
                    if (r.stereoDefaut && int(i) == choisi)
                        s->disposition |= AV_DISPOSITION_DEFAULT;
                }
            p51.flux->disposition = r.stereoDefaut ? 0 : AV_DISPOSITION_DEFAULT;
            avant.resize(o->nb_streams);
            if (avio_open(&o->pb, sortie.c_str(), AVIO_FLAG_WRITE) < 0) {
                erreur = "ecriture impossible";
                break;
            }
            if (!movflags.empty())
                av_dict_set(&options, "movflags", movflags.c_str(), 0);
            if (avformat_write_header(o, &options) < 0) {
                erreur = "ce format n'accepte pas ces pistes";
                break;
            }
            std::vector<int64_t> dernier(v->nb_streams, AV_NOPTS_VALUE);
            bool e51 = p51.suivant();
            const double duree = std::max(0.1, v->duration / double(AV_TIME_BASE));
            int lus = 0;
            while (bon && av_read_frame(v, p) >= 0) {
                const int i = p->stream_index;
                if (i >= int(place.size()) || place[size_t(i)] < 0
                    || o->streams[place[size_t(i)]]->codecpar->codec_type == AVMEDIA_TYPE_ATTACHMENT) { // déjà dans l'en-tête
                    av_packet_unref(p);
                    continue;
                }
                const AVStream *e = v->streams[i];
                AVStream *s = o->streams[place[size_t(i)]];
                if (p->dts == AV_NOPTS_VALUE && p->pts != AV_NOPTS_VALUE) { // premières images réordonnées d'un MKV
                    const int64_t image = e->avg_frame_rate.num > 0 && e->codecpar->codec_type == AVMEDIA_TYPE_VIDEO
                                              ? av_rescale_q(1, av_inv_q(e->avg_frame_rate), e->time_base) : 0;
                    p->dts = dernier[size_t(i)] == AV_NOPTS_VALUE ? p->pts - 4 * image : std::min(dernier[size_t(i)] + 1, p->pts);
                }
                dernier[size_t(i)] = p->dts;
                const double t = p->dts != AV_NOPTS_VALUE ? p->dts * av_q2d(e->time_base) : -1e18;
                while (bon && e51 && p51.seconde <= t) {
                    bon = av_interleaved_write_frame(o, p51.paquet) >= 0;
                    e51 = p51.suivant();
                }
                if (imageOuSon(e))
                    avant[size_t(s->index)].ajouter(p);
                av_packet_rescale_ts(p, e->time_base, s->time_base);
                p->stream_index = s->index;
                p->pos = -1;
                bon = bon && av_interleaved_write_frame(o, p) >= 0;
                av_packet_unref(p);
                if (avance && t > 0 && ++lus % 500 == 0)
                    avance(std::min(1.0, t / duree) * 0.7);
            }
            while (bon && e51) {
                bon = av_interleaved_write_frame(o, p51.paquet) >= 0;
                e51 = p51.suivant();
            }
            if (av_write_trailer(o) < 0 || !bon || p51.erreur) {
                erreur = "ecriture impossible (disque plein ?)";
                break;
            }
            ok = true;
        } while (false);
    }
    av_dict_free(&options);
    avformat_close_input(&v);
    if (o) {
        if (o->pb && avio_closep(&o->pb) < 0)
            ok = false;
        avformat_free_context(o);
    }
    if (ok) { // relu : image et sons d'origine identiques, octet pour octet
        std::vector<Empreinte> apres(avant.size());
        ok = avformat_open_input(&v, sortie.c_str(), nullptr, nullptr) >= 0 && avformat_find_stream_info(v, nullptr) >= 0;
        const double duree = ok ? std::max(0.1, v->duration / double(AV_TIME_BASE)) : 1;
        int lus = 0;
        while (ok && av_read_frame(v, p) >= 0) {
            if (size_t(p->stream_index) < avant.size() && avant[size_t(p->stream_index)].octets > 0)
                apres[size_t(p->stream_index)].ajouter(p);
            if (avance && p->pts != AV_NOPTS_VALUE && ++lus % 500 == 0)
                avance(0.7 + 0.3 * std::clamp(p->pts * av_q2d(v->streams[p->stream_index]->time_base) / duree, 0.0, 1.0));
            av_packet_unref(p);
        }
        avformat_close_input(&v);
        if (!ok || apres != avant) {
            ok = false;
            erreur = "verification : image ou son differents de l'original";
        }
    }
    av_packet_free(&p);
    if (!ok && erreur.empty())
        erreur = "fichier de sortie";
    return ok;
}
