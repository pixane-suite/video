// Essai automatique du HDR10 / HLG (24/12/2026) : des mires 10 bits aux valeurs connues (gris de 0 à 1000 nits, couleurs,
// dégradé, numéro d'image) sont montées, exportées puis relues. Comparés : luminosité, couleurs (écart ΔE ITP), nombre de
// niveaux du dégradé (bandes, retour en 8 bits), marques du fichier, luminosité de référence.
// Une vraie vidéo HDR : essai_hdr.exe <dossier de sortie> video <fichier>
// Usage : essai_hdr.exe <dossier de sortie>      Renvoie 0 si tout est juste.

#include "../src/exportation.h"
#include "../src/hdr.h"
#include "../src/moteur.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QProcess>
#include <QSettings>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/mastering_display_metadata.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}
#include "../src/hdr_image.h"

#include <algorithm>
#include <array>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <Mlt.h>
#include <future>
#include "../src/ofx_hote.h"
#include "../src/texte_efface.h"
#include <map>
#include <functional>
#include <memory>
#include <set>
#include <vector>

namespace {
int g_erreurs = 0;
void verifier(bool ok, const QString &quoi)
{
    std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
    std::fflush(stdout);
    if (!ok)
        ++g_erreurs;
}

using V3 = std::array<double, 3>;
const int L = 1920, H = 1080, IMAGES = 50;

// --- courbe PQ (SMPTE 2084)
const double M1 = 2610.0 / 16384, M2 = 2523.0 / 32, C1 = 3424.0 / 4096, C2 = 2413.0 / 128, C3 = 2392.0 / 128;
double pq(double nits)
{
    const double y = std::pow(std::clamp(nits / 10000, 0.0, 1.0), M1);
    return std::pow((C1 + C2 * y) / (1 + C3 * y), M2);
}
double pqInverse(double v)
{
    const double p = std::pow(std::clamp(v, 0.0, 1.0), 1 / M2);
    return 10000 * std::pow(std::max(0.0, p - C1) / (C2 - C3 * p), 1 / M1);
}
// R'G'B' (0..1) -> Y Cb Cr 10 bits, plage limitée, BT.2020
V3 yuv(const V3 &c)
{
    const double y = 0.2627 * c[0] + 0.678 * c[1] + 0.0593 * c[2];
    return {64 + 876 * y, 512 + 896 * (c[2] - y) / 1.8814, 512 + 896 * (c[0] - y) / 1.4746};
}
V3 rvb(const V3 &c)
{
    const double y = (c[0] - 64) / 876, r = y + 1.4746 * (c[2] - 512) / 896, b = y + 1.8814 * (c[1] - 512) / 896;
    return {r, (y - 0.2627 * r - 0.0593 * b) / 0.678, b};
}
// écart visible entre deux couleurs PQ BT.2020 (Rec. ITU-R BT.2124) : 1 = à peine visible
double ecartItp(const V3 &a, const V3 &b)
{
    auto itp = [](const V3 &yc) {
        V3 c = rvb(yc);
        for (double &x : c)
            x = pqInverse(x);
        const double l = pq((1688 * c[0] + 2146 * c[1] + 262 * c[2]) / 4096), m = pq((683 * c[0] + 2951 * c[1] + 462 * c[2]) / 4096),
                     s = pq((99 * c[0] + 309 * c[1] + 3688 * c[2]) / 4096);
        return V3{0.5 * l + 0.5 * m, 0.5 * (6610 * l - 13613 * m + 7003 * s) / 4096, (17933 * l - 17390 * m - 543 * s) / 4096};
    };
    const V3 x = itp(a), y = itp(b);
    return 720 * std::sqrt(std::pow(x[0] - y[0], 2) + std::pow(x[1] - y[1], 2) + std::pow(x[2] - y[2], 2));
}

const double NITS[8] = {0, 1, 10, 100, 203, 400, 600, 1000};
// valeurs de la mire : gris (rang 0), couleurs (rang 1)
V3 carre(int rang, int i)
{
    if (rang == 0)
        return yuv({pq(NITS[i]), pq(NITS[i]), pq(NITS[i])});
    const double h = pq(400), b = pq(20), p = pq(1000);
    const V3 c[8] = {{h, b, b}, {b, h, b}, {b, b, h}, {b, h, h}, {h, b, h}, {h, h, b}, {pq(180), pq(110), pq(80)}, {p, pq(500), b}};
    return yuv(c[i]);
}

struct Image10 {
    int l = 0, h = 0;
    std::vector<uint16_t> p[3];
    V3 moyenne(double x0, double y0, double x1, double y1) const // fractions de l'image
    {
        V3 r{};
        for (int k = 0; k < 3; ++k) {
            const int lp = k ? l / 2 : l, hp = k ? h / 2 : h;
            double s = 0;
            int n = 0;
            for (int y = int(y0 * hp); y < int(y1 * hp); ++y)
                for (int x = int(x0 * lp); x < int(x1 * lp); ++x, ++n)
                    s += p[k][size_t(y) * lp + x];
            r[k] = n ? s / n : 0;
        }
        return r;
    }
};

// « genre » : pq ou hlg ; les mêmes valeurs codées servent aux deux (seule la marque change)
bool fabriquer(const QString &chemin, const QString &genre, bool luminosite, int decalage = 0)
{
    AVFormatContext *fc = nullptr;
    const QByteArray nom = chemin.toUtf8();
    if (avformat_alloc_output_context2(&fc, nullptr, "matroska", nom.constData()) < 0)
        return false;
    const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_FFV1); // sans perte : valeurs exactes
    AVStream *s = avformat_new_stream(fc, nullptr);
    AVCodecContext *c = avcodec_alloc_context3(codec);
    c->width = L;
    c->height = H;
    c->pix_fmt = AV_PIX_FMT_YUV420P10LE;
    c->time_base = {1, 25};
    c->framerate = {25, 1};
    const bool sdr = genre == QLatin1String("sdr"); // vidéo normale en 10 bits
    c->color_primaries = sdr ? AVCOL_PRI_BT709 : AVCOL_PRI_BT2020;
    c->color_trc = sdr ? AVCOL_TRC_BT709 : genre == QLatin1String("hlg") ? AVCOL_TRC_ARIB_STD_B67 : AVCOL_TRC_SMPTE2084;
    c->colorspace = sdr ? AVCOL_SPC_BT709 : AVCOL_SPC_BT2020_NCL;
    c->color_range = AVCOL_RANGE_MPEG;
    c->thread_count = 8;
    c->level = 3;
    c->slices = 16;
    if (fc->oformat->flags & AVFMT_GLOBALHEADER)
        c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    if (avcodec_open2(c, codec, nullptr) < 0)
        return false;
    avcodec_parameters_from_context(s->codecpar, c);
    s->time_base = c->time_base;
    s->avg_frame_rate = c->framerate;
    if (luminosite) {
        size_t taille = 0;
        AVMasteringDisplayMetadata *m = av_mastering_display_metadata_alloc_size(&taille);
        const int v[8] = {34000, 16000, 13250, 34500, 7500, 3000, 15635, 16450}; // P3 D65
        for (int i = 0; i < 6; ++i)
            m->display_primaries[i / 2][i % 2] = av_make_q(v[i], 50000);
        m->white_point[0] = av_make_q(v[6], 50000);
        m->white_point[1] = av_make_q(v[7], 50000);
        m->min_luminance = av_make_q(50, 10000);
        m->max_luminance = av_make_q(1000, 1);
        m->has_primaries = m->has_luminance = 1;
        av_packet_side_data_add(&s->codecpar->coded_side_data, &s->codecpar->nb_coded_side_data,
                                AV_PKT_DATA_MASTERING_DISPLAY_METADATA, m, taille, 0);
        AVContentLightMetadata *k = av_content_light_metadata_alloc(&taille);
        k->MaxCLL = 1000;
        k->MaxFALL = 180;
        av_packet_side_data_add(&s->codecpar->coded_side_data, &s->codecpar->nb_coded_side_data,
                                AV_PKT_DATA_CONTENT_LIGHT_LEVEL, k, taille, 0);
    }
    if (avio_open(&fc->pb, nom.constData(), AVIO_FLAG_WRITE) < 0 || avformat_write_header(fc, nullptr) < 0)
        return false;
    AVFrame *f = av_frame_alloc();
    f->format = c->pix_fmt;
    f->width = L;
    f->height = H;
    av_frame_get_buffer(f, 0);
    AVPacket *pk = av_packet_alloc();
    auto vider = [&] {
        while (avcodec_receive_packet(c, pk) >= 0) {
            av_packet_rescale_ts(pk, c->time_base, s->time_base);
            pk->stream_index = 0;
            av_interleaved_write_frame(fc, pk);
        }
    };
    double couleurs[2][8][3]; // calculées une fois
    for (int r = 0; r < 2; ++r)
        for (int i = 0; i < 8; ++i)
            for (int k = 0; k < 3; ++k)
                couleurs[r][i][k] = carre(r, i)[k];
    for (int n = 0; n < IMAGES; ++n) {
        av_frame_make_writable(f);
        for (int k = 0; k < 3; ++k) {
            const int lp = k ? L / 2 : L, hp = k ? H / 2 : H;
            for (int y = 0; y < hp; ++y) {
                auto *o = reinterpret_cast<uint16_t *>(f->data[k] + y * f->linesize[k]);
                const int bande = y * 4 / hp;
                for (int x = 0; x < lp; ++x) {
                    double v = k ? 512 : 64;
                    if (bande < 2)
                        v = couleurs[bande][x * 8 / lp][k];
                    else if (bande == 2)
                        v = k ? 512 : 64 + x * 877 / lp; // dégradé : les 877 niveaux
                    else if (!k)
                        v = 100 + 10 * n + decalage; // numéro d'image
                    o[x] = uint16_t(std::lround(v));
                }
            }
        }
        f->pts = n;
        avcodec_send_frame(c, f);
        vider();
    }
    avcodec_send_frame(c, nullptr);
    vider();
    const bool ok = av_write_trailer(fc) >= 0;
    av_packet_free(&pk);
    av_frame_free(&f);
    avcodec_free_context(&c);
    avio_closep(&fc->pb);
    avformat_free_context(fc);
    return ok;
}

struct Lu {
    bool controlerIa = false;
    bool ok = false;
    int images = 0;
    AVPixelFormat format = AV_PIX_FMT_NONE;
    double ia = -1; // lecture par l'IA d'une vidéo HDR : écart le plus grand avec le calcul de référence (0 à 255)
    QString iaDetail;
    int courbe = 0, primaires = 0, matrice = 0, plage = 0;
    std::vector<Image10> choisies;
};
// images voulues (numéros), en 10 bits
V3 enNormal(const V3 &code, bool hlg = false);
Lu relire(const QString &chemin, const std::vector<int> &voulues, bool controlerIa = false)
{
    Lu r;
    r.controlerIa = controlerIa;
    AVFormatContext *fc = nullptr;
    if (avformat_open_input(&fc, chemin.toUtf8().constData(), nullptr, nullptr) < 0)
        return r;
    avformat_find_stream_info(fc, nullptr);
    const AVCodec *codec = nullptr;
    const int i = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (i >= 0 && codec) {
        AVCodecContext *c = avcodec_alloc_context3(codec);
        avcodec_parameters_to_context(c, fc->streams[i]->codecpar);
        c->thread_count = 0;
        avcodec_open2(c, codec, nullptr);
        AVPacket *pk = av_packet_alloc();
        AVFrame *f = av_frame_alloc();
        auto prendre = [&] {
            while (avcodec_receive_frame(c, f) >= 0) {
                if (!r.images) {
                    r.format = AVPixelFormat(f->format);
                    r.courbe = f->color_trc;
                    r.primaires = f->color_primaries;
                    r.matrice = f->colorspace;
                    r.plage = f->color_range;
                    std::vector<uint8_t> px(size_t(L) * H * 3);
                    if (r.controlerIa && hdrVersNormal(f, px.data(), L * 3, L, H, false, SWS_BILINEAR))
                        for (int k = 0; k < 16; ++k) {
                            const V3 x = enNormal(carre(k / 8, k % 8), f->color_trc == AVCOL_TRC_ARIB_STD_B67);
                            const uint8_t *q = px.data() + (size_t(H * (k / 8 * 2 + 1) / 8) * L + size_t(L * (k % 8 * 2 + 1) / 16)) * 3;
                            for (int i = 0; i < 3; ++i)
                                r.ia = std::max(r.ia, std::abs(q[i] - x[i]));
                            if (k > 7)
                                r.iaDetail += QStringLiteral(" %1/%2/%3").arg(q[0] - x[0], 0, 'f', 1).arg(q[1] - x[1], 0, 'f', 1).arg(q[2] - x[2], 0, 'f', 1);
                        }
                }
                if (std::find(voulues.begin(), voulues.end(), r.images) != voulues.end() && (f->format == AV_PIX_FMT_YUV420P10LE || f->format == AV_PIX_FMT_YUV422P10LE)) {
                    const int pasH = f->format == AV_PIX_FMT_YUV422P10LE ? 2 : 1; // ProRes 422 : une ligne de couleur sur deux
                    Image10 im;
                    im.l = f->width;
                    im.h = f->height;
                    for (int k = 0; k < 3; ++k) {
                        const int lp = k ? im.l / 2 : im.l, hp = k ? im.h / 2 : im.h;
                        im.p[k].resize(size_t(lp) * hp);
                        for (int y = 0; y < hp; ++y)
                            std::copy_n(reinterpret_cast<uint16_t *>(f->data[k] + (k ? y * pasH : y) * f->linesize[k]), lp, im.p[k].begin() + size_t(y) * lp);
                    }
                    r.choisies.push_back(std::move(im));
                } else if (std::find(voulues.begin(), voulues.end(), r.images) != voulues.end() && f->format == AV_PIX_FMT_YUV420P) {
                    Image10 im; // 8 bits : valeurs de 0 à 255
                    im.l = f->width;
                    im.h = f->height;
                    for (int k = 0; k < 3; ++k) {
                        const int lp = k ? im.l / 2 : im.l, hp = k ? im.h / 2 : im.h;
                        im.p[k].resize(size_t(lp) * hp);
                        for (int y = 0; y < hp; ++y)
                            std::copy_n(f->data[k] + y * f->linesize[k], lp, im.p[k].begin() + size_t(y) * lp);
                    }
                    r.choisies.push_back(std::move(im));
                }
                ++r.images;
            }
        };
        while (av_read_frame(fc, pk) >= 0) {
            if (pk->stream_index == i && avcodec_send_packet(c, pk) >= 0)
                prendre();
            av_packet_unref(pk);
        }
        avcodec_send_packet(c, nullptr);
        prendre();
        av_frame_free(&f);
        av_packet_free(&pk);
        avcodec_free_context(&c);
        r.ok = r.images > 0;
    }
    avformat_close_input(&fc);
    return r;
}

// gris, couleurs et dégradé d'une image exportée
void comparerMire(const QString &nom, const Image10 &im)
{
    double pireGris = 0, pireCouleur = 0;
    QStringList nits;
    for (int rang = 0; rang < 2; ++rang)
        for (int i = 0; i < 8; ++i) {
            const V3 m = im.moyenne((i + 0.25) / 8, (rang + 0.25) / 4, (i + 0.75) / 8, (rang + 0.75) / 4), v = carre(rang, i);
            if (rang == 0) {
                pireGris = std::max(pireGris, std::abs(m[0] - std::lround(v[0])));
                nits << QString::number(pqInverse((m[0] - 64) / 876), 'f', NITS[i] < 20 ? 2 : 0);
            }
            pireCouleur = std::max(pireCouleur, ecartItp(m, {double(std::lround(v[0])), double(std::lround(v[1])), double(std::lround(v[2]))}));
        }
    verifier(pireGris < 1.5, QStringLiteral("%1 : gris justes (écart le plus grand %2 niveau sur 1023) ; nits lus %3")
                                 .arg(nom).arg(pireGris, 0, 'f', 2).arg(nits.join(QLatin1Char(' '))));
    verifier(pireCouleur < 3, QStringLiteral("%1 : couleurs justes (ΔE ITP le plus grand %2)").arg(nom).arg(pireCouleur, 0, 'f', 2));
    // dégradé : moyenne de chaque colonne (le bruit de l'encodeur disparaît), puis niveaux différents
    std::set<int> niveaux;
    double pireColonne = 0;
    for (int x = 0; x < im.l; ++x) {
        double s = 0;
        int n = 0;
        for (int y = im.h * 9 / 16; y < im.h * 11 / 16; ++y, ++n)
            s += im.p[0][size_t(y) * im.l + x];
        s /= n;
        niveaux.insert(int(std::lround(s)));
        if (x > 8 && x < im.l - 8)
            pireColonne = std::max(pireColonne, std::abs(s - (64 + double(x) * 877 / im.l)));
    }
    verifier(niveaux.size() > 700 && pireColonne < 5, QStringLiteral("%1 : dégradé sans bandes (%2 niveaux sur 877 ; 8 bits en donnerait 220 ; écart max %3)")
                                       .arg(nom).arg(niveaux.size()).arg(pireColonne, 0, 'f', 2));
}

// --- éléments normaux (SDR) posés sur la mire : calcul de référence, indépendant du programme (UIT-R BT.2408 :
// blanc à 203 nits, gamma 2,4 ; BT.2087 : BT.709 -> BT.2020)
struct Normal { int r, v, b, a; };
const Normal OPAQUES[8] = {{255, 255, 255, 255}, {128, 128, 128, 255}, {40, 40, 40, 255}, {255, 0, 0, 255},
                           {0, 255, 0, 255}, {0, 0, 255, 255}, {249, 115, 22, 255}, {200, 150, 120, 255}};
const Normal VOILES[4] = {{255, 255, 255, 128}, {0, 0, 0, 128}, {200, 30, 30, 128}, {255, 255, 255, 64}}; // sur 203 à 1000 nits
V3 forces(const Normal &n) // lumière = 203 x f^2,4
{
    const double r = std::pow(n.r / 255.0, 2.4), v = std::pow(n.v / 255.0, 2.4), b = std::pow(n.b / 255.0, 2.4);
    return {std::pow(0.6274 * r + 0.3293 * v + 0.0433 * b, 1 / 2.4), std::pow(0.0691 * r + 0.9195 * v + 0.0114 * b, 1 / 2.4),
            std::pow(0.0164 * r + 0.0880 * v + 0.8956 * b, 1 / 2.4)};
}
V3 codes(const V3 &f, bool hlg = false)
{
    V3 d{203 * std::pow(f[0], 2.4), 203 * std::pow(f[1], 2.4), 203 * std::pow(f[2], 2.4)};
    if (!hlg)
        return yuv({pq(d[0]), pq(d[1]), pq(d[2])});
    const double y = (0.2627 * d[0] + 0.678 * d[1] + 0.0593 * d[2]) / 1000; // UIT-R BT.2100, écran de 1000 nits
    for (double &x : d) {
        const double e = y > 0 ? x / 1000 * std::pow(y, (1 - 1.2) / 1.2) : 0;
        x = e <= 1.0 / 12 ? std::sqrt(3 * e) : 0.17883277 * std::log(12 * e - 0.28466892) + 0.55991073;
    }
    return yuv(d);
}
QImage dessinNormal(bool transparent)
{
    QImage i(L, H, QImage::Format_ARGB32);
    i.fill(transparent ? QColor(0, 0, 0, 0) : QColor(128, 128, 128));
    QPainter p(&i);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    for (int k = 0; k < 8; ++k)
        p.fillRect(k * L / 8, H / 4, L / 8, H / 4, QColor(OPAQUES[k].r, OPAQUES[k].v, OPAQUES[k].b));
    for (int k = 0; k < 4 && transparent; ++k)
        p.fillRect((k + 4) * L / 8, 0, L / 8, H / 4, QColor(VOILES[k].r, VOILES[k].v, VOILES[k].b, VOILES[k].a));
    return i;
}
// vidéo normale BT.709 : bandeau ProRes 4444 transparent (comme ceux de Pixane Motion), ou H.264 / FFV1 8 bits 4:2:0
bool fabriquerNormale(const QString &chemin, bool prores, int images)
{
    AVFormatContext *fc = nullptr;
    const QByteArray nom = chemin.toUtf8();
    if (avformat_alloc_output_context2(&fc, nullptr, nullptr, nom.constData()) < 0)
        return false;
    const AVCodec *codec = prores ? avcodec_find_encoder_by_name("prores_ks") : avcodec_find_encoder(AV_CODEC_ID_FFV1);
    if (!codec)
        return false;
    AVStream *s = avformat_new_stream(fc, nullptr);
    AVCodecContext *c = avcodec_alloc_context3(codec);
    c->width = L;
    c->height = H;
    c->pix_fmt = prores ? AV_PIX_FMT_YUVA444P10LE : AV_PIX_FMT_YUV420P;
    c->time_base = {1, 25};
    c->framerate = {25, 1};
    c->color_primaries = AVCOL_PRI_BT709;
    c->color_trc = AVCOL_TRC_BT709;
    c->colorspace = AVCOL_SPC_BT709;
    c->color_range = AVCOL_RANGE_MPEG;
    c->thread_count = 8;
    if (prores) {
        av_opt_set(c->priv_data, "profile", "4444", 0);
        av_opt_set_int(c->priv_data, "alpha_bits", 16, 0);
    }
    if (fc->oformat->flags & AVFMT_GLOBALHEADER)
        c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    if (avcodec_open2(c, codec, nullptr) < 0)
        return false;
    avcodec_parameters_from_context(s->codecpar, c);
    s->time_base = c->time_base;
    s->avg_frame_rate = c->framerate;
    if (avio_open(&fc->pb, nom.constData(), AVIO_FLAG_WRITE) < 0 || avformat_write_header(fc, nullptr) < 0)
        return false;
    AVFrame *f = av_frame_alloc();
    f->format = c->pix_fmt;
    f->width = L;
    f->height = H;
    av_frame_get_buffer(f, 0);
    const QImage dessin = dessinNormal(prores);
    for (int k = 0; k < (prores ? 4 : 3); ++k) {
        const int e = !prores && k ? 2 : 1;
        for (int y = 0; y < H / e; ++y) {
            const auto *q = reinterpret_cast<const QRgb *>(dessin.constScanLine(y * e));
            for (int x = 0; x < L / e; ++x) {
                const QRgb p = q[x * e];
                const double lum = (0.2126 * qRed(p) + 0.7152 * qGreen(p) + 0.0722 * qBlue(p)) / 255;
                const double v = k == 0 ? 16 + 219 * lum : k == 1 ? 128 + 224 * (qBlue(p) / 255.0 - lum) / 1.8556
                                          : k == 2 ? 128 + 224 * (qRed(p) / 255.0 - lum) / 1.5748 : 0;
                if (prores)
                    reinterpret_cast<uint16_t *>(f->data[k] + y * f->linesize[k])[x] = uint16_t(std::lround(k == 3 ? qAlpha(p) * 1023 / 255.0 : v * 4));
                else
                    (f->data[k] + y * f->linesize[k])[x] = uint8_t(std::lround(v));
            }
        }
    }
    AVPacket *pk = av_packet_alloc();
    for (int n = 0; n <= images; ++n) {
        f->pts = n;
        avcodec_send_frame(c, n < images ? f : nullptr);
        while (avcodec_receive_packet(c, pk) >= 0) {
            av_packet_rescale_ts(pk, c->time_base, s->time_base);
            pk->stream_index = 0;
            av_interleaved_write_frame(fc, pk);
        }
    }
    const bool ok = av_write_trailer(fc) >= 0;
    av_packet_free(&pk);
    av_frame_free(&f);
    avcodec_free_context(&c);
    avio_closep(&fc->pb);
    avformat_free_context(fc);
    return ok;
}
// couleurs posées, voiles à moitié transparents, et la mire intacte autour
void comparerNormal(const QString &nom, const Image10 &im, bool transparent, bool hlg = false, double niveau = 1)
{
    double pire = 0, pireVoile = 0, pireGris = 0;
    QString detail;
    for (int i = 0; i < 8; ++i) {
        V3 f = forces(OPAQUES[i]);
        for (double &x : f)
            x *= niveau;
        const V3 lu = im.moyenne((i + .25) / 8, .3, (i + .75) / 8, .45), v = codes(f, hlg);
        const double e = hlg ? std::max({std::abs(lu[0] - v[0]), std::abs(lu[1] - v[1]), std::abs(lu[2] - v[2])}) : ecartItp(lu, v);
        pire = std::max(pire, e);
        detail += QStringLiteral(" %1").arg(e, 0, 'f', 2);
    }
    verifier(pire < (niveau < 1 ? 4 : 3), nom + QStringLiteral(" : couleurs converties justes (%1 le plus grand :%2)").arg(hlg ? "écart en niveaux" : "ΔE ITP").arg(detail));
    if (!transparent || hlg)
        return;
    detail.clear();
    for (int i = 0; i < 4; ++i) {
        const V3 s = forces(VOILES[i]);
        const double a = VOILES[i].a / 255.0, fond = std::pow(NITS[i + 4] / 203, 1 / 2.4);
        const V3 lu = im.moyenne((i + 4.25) / 8, .05, (i + 4.75) / 8, .2);
        const double e = ecartItp(lu, codes({s[0] * a + fond * (1 - a), s[1] * a + fond * (1 - a), s[2] * a + fond * (1 - a)}));
        pireVoile = std::max(pireVoile, e);
        detail += QStringLiteral(" %1").arg(e, 0, 'f', 2);
    }
    verifier(pireVoile < 3, nom + QStringLiteral(" : transparence juste sur 203 à 1000 nits (ΔE ITP%1)").arg(detail));
    for (int i = 0; i < 4; ++i)
        pireGris = std::max(pireGris, std::abs(im.moyenne((i + .25) / 8, .05, (i + .75) / 8, .2)[0] - std::lround(carre(0, i)[0])));
    verifier(pireGris < 1.5, nom + QStringLiteral(" : HDR intact autour (écart %1)").arg(pireGris, 0, 'f', 2));
}

// espace Oklab (Björn Ottosson) : lumière linéaire BT.709 <-> clarté et couleur vues par l'oeil
V3 oklab(const V3 &c)
{
    const double l = std::cbrt(0.4122214708 * c[0] + 0.5363325363 * c[1] + 0.0514459929 * c[2]),
                 m = std::cbrt(0.2119034982 * c[0] + 0.6806995451 * c[1] + 0.1073969566 * c[2]),
                 s = std::cbrt(0.0883024619 * c[0] + 0.2817188376 * c[1] + 0.6299787005 * c[2]);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}
V3 depuisOklab(const V3 &o)
{
    const double l = std::pow(o[0] + 0.3963377774 * o[1] + 0.2158037573 * o[2], 3), m = std::pow(o[0] - 0.1055613458 * o[1] - 0.0638541728 * o[2], 3),
                 s = std::pow(o[0] - 0.0894841775 * o[1] - 1.2914855480 * o[2], 3);
    return {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
}

// --- vidéo HDR ramenée en couleurs normales : calcul de référence, en RVB 0 à 255
V3 enNormal(const V3 &code, bool hlg)
{
    V3 c = rvb(code), f;
    if (hlg) {
        for (double &x : c)
            x = x <= 0.5 ? x * x / 3 : (std::exp((x - 0.55991073) / 0.17883277) + 0.28466892) / 12;
        const double y = 0.2627 * c[0] + 0.678 * c[1] + 0.0593 * c[2];
        for (double &x : c)
            x = 1000 * x * std::pow(y, 0.2);
    } else {
        for (double &x : c)
            x = pqInverse(x);
    }
    for (int i = 0; i < 3; ++i)
        f[i] = std::pow(c[i] / 203, 1 / 2.4);
    auto epaule = [](double x) { return x <= 0.55 ? x : 0.55 + 0.45 * (1 - std::exp(-(x - 0.55) / 0.45)); };
    const double m = std::max({f[0], f[1], f[2]});
    for (double &x : f)
        x = m > 0.55 ? 0.5 * (x * epaule(m) / m + epaule(x)) : x;
    for (double &x : f)
        x = std::pow(x, 2.4);
    V3 d{1.6605 * f[0] - 0.5876 * f[1] - 0.0728 * f[2], -0.1246 * f[0] + 1.1329 * f[1] - 0.0083 * f[2], -0.0182 * f[0] - 0.1006 * f[1] + 1.1187 * f[2]};
    if (std::min({d[0], d[1], d[2]}) < 0 || std::max({d[0], d[1], d[2]}) > 1) { // trop vive : même teinte, au bord du BT.709
        const V3 o = oklab(d);
        const double e = std::abs(o[0] - 0.5), s = 0.5 + e + std::hypot(o[1], o[2]);
        const double but = 0.5 + (o[0] < 0.5 ? -0.5 : 0.5) * (s - std::sqrt(s * s - 2 * e));
        double dedans = 0, dehors = 1;
        for (int i = 0; i < 50; ++i) {
            const double t = (dedans + dehors) / 2;
            d = depuisOklab({but + (o[0] - but) * t, o[1] * t, o[2] * t});
            (std::min({d[0], d[1], d[2]}) >= 0 && std::max({d[0], d[1], d[2]}) <= 1 ? dedans : dehors) = t;
        }
    }
    for (double &x : d)
        x = 255 * std::pow(std::clamp(x, 0.0, 1.0), 1 / 2.4);
    return d;
}
double teinte(const V3 &c) // vue par l'oeil, en degrés ; c en lumière linéaire BT.709
{
    const V3 o = oklab(c);
    return std::atan2(o[2], o[1]) * 180 / 3.14159265358979;
}
void comparerEnNormal(const QString &nom, const Image10 &im, bool hlg = false)
{
    double pire = 0;
    QStringList gris, ecarts;
    for (int rang = 0; rang < 2; ++rang)
        for (int i = 0; i < 8; ++i) {
            const V3 m = im.moyenne((i + .25) / 8, (rang + .25) / 4, (i + .75) / 8, (rang + .75) / 4);
            const double y = (m[0] - 16) / 219, cb = (m[1] - 128) / 224, cr = (m[2] - 128) / 224;
            const double r = 255 * (y + 1.5748 * cr), b = 255 * (y + 1.8556 * cb), v = (255 * y - 0.2126 * r - 0.0722 * b) / 0.7152;
            const V3 x = enNormal(carre(rang, i), hlg);
            pire = std::max({pire, std::abs(r - x[0]), std::abs(v - x[1]), std::abs(b - x[2])});
            if (rang)
                ecarts << QStringLiteral("%1/%2/%3").arg(r - x[0], 0, 'f', 1).arg(v - x[1], 0, 'f', 1).arg(b - x[2], 0, 'f', 1);
            if (!rang)
                gris << QString::number(std::lround(v));
        }
    verifier(pire < 5, nom + QStringLiteral(" : couleurs normales justes (écart %1 sur 255) ; gris %2").arg(pire, 0, 'f', 1).arg(gris.join(QLatin1Char(' '))) + QStringLiteral(" ; couleurs ") + ecarts.join(QLatin1Char(' ')));
}

struct Tache {
    QString nom, fichier;
    std::unique_ptr<QProcess> p;
    std::function<void(const Tache &)> apres;
};
std::vector<Tache> g_taches;
QString g_dossier;

void lancer(Moteur &m, const QString &nom, exportation::Reglages r, std::function<void(const Tache &)> apres, QSize taille = {}, int derniere = -1)
{
    const QString mlt = g_dossier + QLatin1Char('/') + nom + QStringLiteral(".mlt");
    Tache t;
    t.nom = nom;
    t.fichier = g_dossier + QLatin1Char('/') + nom + QLatin1Char('.') + r.format;
    t.apres = std::move(apres);
    verifier(m.enregistrerMontage(mlt) && (taille.isEmpty() || exportation::adapterTaille(mlt, taille)), nom + QStringLiteral(" : montage écrit"));
    r = exportation::Reglages::depuis(r.json());
    t.p = std::make_unique<QProcess>();
    t.p->setProcessChannelMode(QProcess::MergedChannels);
    QStringList p = exportation::proprietes(r, taille.isEmpty() ? m.tailleImage() : taille, m.ips());
    if (!r.lumiere.isEmpty())
        p += m.controleHdr().proprietes();
    if (derniere >= 0) // jusqu'à l'image vérifiée seulement
        p << QStringLiteral("morceau_debut=0") << QStringLiteral("morceau_fin=%1").arg(derniere);
    // trois en même temps au plus
    int actifs = 0;
    for (auto &a : g_taches)
        actifs += a.p->state() != QProcess::NotRunning;
    for (auto &a : g_taches)
        if (actifs >= 3 && a.p->state() != QProcess::NotRunning) {
            a.p->waitForFinished(120000);
            --actifs;
        }
    t.p->start(exportation::programme(), QStringList{mlt, t.fichier} + p);
    t.p->waitForStarted();
    g_taches.push_back(std::move(t));
}

exportation::Reglages reglages(const QString &format, const QString &video, const QString &lumiere)
{
    exportation::Reglages r;
    r.format = format;
    r.video = video;
    r.qualite = 100;
    r.son.clear();
    r.lumiere = lumiere;
    return r;
}

void marques(const Tache &t, const Lu &l, bool hlg)
{
    verifier(l.format == AV_PIX_FMT_YUV420P10LE, t.nom + QStringLiteral(" : 10 bits"));
    verifier(l.courbe == (hlg ? AVCOL_TRC_ARIB_STD_B67 : AVCOL_TRC_SMPTE2084) && l.primaires == AVCOL_PRI_BT2020
                 && l.matrice == AVCOL_SPC_BT2020_NCL && l.plage == AVCOL_RANGE_MPEG,
             t.nom + QStringLiteral(" : marques %1, BT.2020, plage limitée (%2 %3 %4 %5)").arg(hlg ? "HLG" : "PQ").arg(l.courbe).arg(l.primaires).arg(l.matrice).arg(l.plage));
}
int numero(const Image10 &im, double y = 0.875) { return int(std::lround((im.moyenne(0.4, y - 0.05, 0.6, y + 0.05)[0] - 100) / 10)); }
void finir(const QElapsedTimer &temps)
{
    std::printf("       montages prêts : %.1f s\n", temps.elapsed() / 1000.0);
    for (Tache &t : g_taches) {
        t.p->waitForFinished(900000); // un vrai film peut être long
        const QString sortie = QString::fromUtf8(t.p->readAll());
        const bool ok = t.p->exitStatus() == QProcess::NormalExit && t.p->exitCode() == 0;
        verifier(ok, t.nom + QStringLiteral(" : exportation, %1 s").arg(temps.elapsed() / 1000) + (ok ? QString() : QStringLiteral(" : ") + sortie.right(400)));
        if (ok)
            t.apres(t);
    }
    g_taches.clear();
}

// --- vidéo normale en 10 bits : H.265 et AV1 gardent la finesse du dégradé, sans marque HDR
void essaisDixBits()
{
    const QString source = g_dossier + "/mire-sdr10.mkv";
    if (!fabriquer(source, "sdr", false))
        return verifier(false, QStringLiteral("mire 10 bits normale"));
    Moteur m;
    const InfosMedia im = m.analyser(source);
    verifier(im.lumiere.isEmpty() && im.bits == 10, QStringLiteral("MÉDIAS : vidéo normale, %1 bits").arg(im.bits));
    m.ajouterALaFin(source);
    m.couperA(10); // coupe sans rien enlever : pas de passage en 8 bits
    auto juger = [](const Tache &t) {
        const bool dix = !t.nom.contains(QLatin1String("8b"));
        const Lu l = relire(t.fichier, {5, 40});
        verifier(l.format == (!dix ? AV_PIX_FMT_YUV420P : t.fichier.endsWith(QLatin1String("mov")) ? AV_PIX_FMT_YUV422P10LE : AV_PIX_FMT_YUV420P10LE) && l.images == IMAGES,
                 t.nom + QStringLiteral(" : %1 bits, %2 images").arg(dix ? 10 : 8).arg(l.images));
        verifier(l.courbe != AVCOL_TRC_SMPTE2084 && l.courbe != AVCOL_TRC_ARIB_STD_B67 && l.primaires != AVCOL_PRI_BT2020
                     && l.plage != AVCOL_RANGE_JPEG, t.nom + QStringLiteral(" : pas de marque HDR"));
        if (!dix || l.choisies.size() != 2)
            return verifier(!dix, t.nom + QStringLiteral(" : sans la case, 8 bits comme avant"));
        for (const Image10 &x : l.choisies) { // colonnes du dégradé : chaque niveau à sa place
            double pire = 0, moyen = 0, couleur = 0;
            std::array<int, 4> restes{};
            for (int c = 20; c < 857; ++c) {
                const double v = x.moyenne((c + .15) / 877, .56, (c + .85) / 877, .69)[0];
                pire = std::max(pire, std::abs(v - (64 + c)));
                moyen += std::abs(v - (64 + c)) / 837;
                ++restes[size_t(std::lround(v)) % 4];
            }
            for (int i = 0; i < 16; ++i) {
                const V3 lu = x.moyenne((i % 8 + .25) / 8, (i / 8 + .25) / 4, (i % 8 + .75) / 8, (i / 8 + .75) / 4), v = carre(i / 8, i % 8);
                for (int k = 0; k < 3; ++k)
                    couleur = std::max(couleur, std::abs(lu[k] - double(std::lround(v[k]))));
            }
            verifier(moyen < 0.6 && pire < 3.5 && *std::min_element(restes.begin(), restes.end()) > 150,
                     t.nom + QStringLiteral(" : dégradé fin (écart moyen %1, au plus %2 sur 1023 ; restes %3 %4 %5 %6)").arg(moyen, 0, 'f', 2).arg(pire, 0, 'f', 2).arg(restes[0]).arg(restes[1]).arg(restes[2]).arg(restes[3]));
            verifier(couleur < 1, t.nom + QStringLiteral(" : couleurs justes (écart %1 sur 1023)").arg(couleur, 0, 'f', 2));
        }
    };
    auto r = reglages("mp4", "h265", "");
    if (exportation::hdrPossible("h265")) {
        lancer(m, "normale-8b-h265", r, juger);
        r.dixBits = true;
        lancer(m, "normale-10b-h265", r, juger);
    }
    r = reglages("mkv", "av1", "");
    r.dixBits = true;
    lancer(m, "normale-10b-av1", r, juger);
    r = reglages("mov", "prores", "");
    lancer(m, "normale-10b-prores", r, juger);
    r = reglages("mkv", "av1", "");
    r.video = "h264";
    verifier(!exportation::Reglages::depuis(r.json()).dixBits, QStringLiteral("H.264 : jamais en 10 bits"));
    r = exportation::depuisFichier(source, reglages("mkv", "h265", ""), m.tailleImage());
    verifier(!r.dixBits == (r.video != QLatin1String("h265") && r.video != QLatin1String("av1")), QStringLiteral("comme l'original : 10 bits repris (%1)").arg(r.video));
}

// --- conversion d'une couleur HDR très vive en couleur normale : la teinte reste (une flamme orange ne devient pas rose)
void essaisTeinte()
{
    struct { const char *nom; V3 nits; } vives[] = {{"flamme orange", {900, 330, 20}}, {"flamme jaune", {1000, 700, 40}}, {"braise", {400, 60, 5}},
                                                   {"néon bleu", {30, 90, 700}}, {"laser vert", {40, 800, 60}}, {"violet", {500, 40, 800}}};
    for (const auto &x : vives) {
        V3 c = yuv({pq(x.nits[0]), pq(x.nits[1]), pq(x.nits[2])});
        const V3 q = rvb(c);
        const float s[3] = {float(q[0]), float(q[1]), float(q[2])};
        float d[3], f[3];
        CourbesHdr::lui().exacte(s, d, false);
        CourbesHdr::lui().inverse(s, f, false);
        // teinte juste après l'adoucissement des lumières, avant de rentrer dans les couleurs d'un écran normal
        const float m = std::max({f[0], f[1], f[2]}), k = CourbesHdr::serrer(m) / m;
        V3 l, o;
        for (int i = 0; i < 3; ++i) {
            l[i] = std::pow(m > 0.55f ? 0.5 * (f[i] * k + CourbesHdr::serrer(f[i])) : f[i], 2.4);
            o[i] = std::pow(d[i] / 255.0, 2.4);
        }
        const V3 a{1.660491 * l[0] - 0.587641 * l[1] - 0.07285 * l[2], -0.12455 * l[0] + 1.1329 * l[1] - 0.00835 * l[2], -0.018151 * l[0] - 0.100579 * l[1] + 1.11873 * l[2]};
        const double e = std::remainder(teinte(o) - teinte(a), 360);
        verifier(std::abs(e) < 1, QStringLiteral("teinte gardée, %1 : %2° d'écart (%3 %4 %5)").arg(QString::fromUtf8(x.nom)).arg(e, 0, 'f', 2).arg(std::lround(d[0])).arg(std::lround(d[1])).arg(std::lround(d[2])));
    }
}

// --- effets, fondus, transitions et modes de fusion d'une vidéo HDR : calcul de référence, en « forces » (lumière =
// 203 nits x f^2,4), en BT.2020 pour les transparences et en BT.709 pour les effets, comme dans l'aperçu
V3 forceDe(const V3 &code)
{
    V3 c = rvb(code);
    for (double &x : c)
        x = std::pow(pqInverse(x) / 203, 1 / 2.4);
    return c;
}
V3 matrice(const V3 &f, const double m[9])
{
    V3 l, r;
    for (int i = 0; i < 3; ++i)
        l[i] = std::copysign(std::pow(std::abs(f[i]), 2.4), f[i]);
    for (int i = 0; i < 3; ++i) {
        const double x = m[i * 3] * l[0] + m[i * 3 + 1] * l[1] + m[i * 3 + 2] * l[2];
        r[i] = std::copysign(std::pow(std::abs(x), 1 / 2.4), x);
    }
    return r;
}
V3 vers709(const V3 &f)
{
    static const double m[9] = {1.660491, -0.587641, -0.072850, -0.124550, 1.132900, -0.008349, -0.018151, -0.100579, 1.118730};
    return matrice(f, m);
}
V3 vers2020(const V3 &f)
{
    static const double m[9] = {0.627404, 0.329283, 0.043313, 0.069097, 0.919540, 0.011362, 0.016391, 0.088013, 0.895595};
    V3 r = matrice(f, m);
    for (double &x : r)
        x = std::max(0.0, x);
    return r;
}
// les 16 carrés de la mire : place(x, y) = où se retrouve un point (0 à 1), voulu(rang, i) = force BT.2020
void comparerCarres(const QString &nom, const Image10 &im, const std::function<V3(int, int)> &voulu,
                    const std::function<QPointF(double, double)> &place = {}, double seuil = 3)
{
    double pire = 0;
    QStringList detail;
    for (int rang = 0; rang < 2; ++rang)
        for (int i = 0; i < 8; ++i) {
            QPointF p((i + .3) / 8, (rang + .3) / 4), q((i + .7) / 8, (rang + .7) / 4);
            if (place) {
                p = place(p.x(), p.y());
                q = place(q.x(), q.y());
            }
            V3 f = voulu(rang, i);
            for (double &x : f)
                x = std::min(x, 5.08);
            const double e = ecartItp(im.moyenne(std::min(p.x(), q.x()), std::min(p.y(), q.y()), std::max(p.x(), q.x()), std::max(p.y(), q.y())), codes(f));
            pire = std::max(pire, e);
            detail << QString::number(e, 'f', 1);
        }
    verifier(pire < seuil, nom + QStringLiteral(" : couleurs et lumières justes (ΔE ITP %1 au plus : %2)").arg(pire, 0, 'f', 2).arg(detail.join(QLatin1Char(' '))));
}
V3 fois(V3 f, double k)
{
    for (double &x : f)
        x *= k;
    return f;
}
V3 source(int rang, int i) { return forceDe(carre(rang, i)); }

// retouche « .texte » (voir ia_texte.cpp) : la moitié haute de la vidéo, telle que l'IA la lit, ou un gris uni
struct Couche2 {
    QImage lue;
    explicit Couche2(const QString &video)
    {
        Mlt::Profile p;
        p.set_width(L), p.set_height(H);
        Mlt::Producer s(p, video.toUtf8().constData());
        std::unique_ptr<Mlt::Frame> f(s.get_frame());
        mlt_image_format format = mlt_image_rgba;
        int l = L, h = H;
        if (const uint8_t *o = f->get_image(format, l, h); o && format == mlt_image_rgba)
            lue = QImage(o, l, h, l * 4, QImage::Format_RGBA8888).copy(0, 0, l, h / 2);
    }
    bool ecrire(const QString &chemin, int gris = -1) const
    {
        QImage i = lue;
        if (gris >= 0)
            i.fill(QColor(gris, gris, gris));
        else if (gris == -2)
            i = i.mirrored(true, false);
        const QByteArray z = qCompress(i.constBits(), int(i.sizeInBytes())).mid(4);
        QDir().mkpath(QFileInfo(chemin).absolutePath());
        QFile f(chemin);
        if (i.isNull() || !f.open(QIODevice::WriteOnly))
            return false;
        auto mettre = [&f](auto v) { f.write(reinterpret_cast<const char *>(&v), sizeof v); };
        f.write("PXTEXT01", 8);
        mettre(uint32_t(L)), mettre(uint32_t(H)), mettre(25.0);
        const uint64_t debut = uint64_t(f.pos());
        mettre(int32_t(0)), mettre(int32_t(0)), mettre(int32_t(i.width())), mettre(int32_t(i.height()));
        f.write(z);
        const uint64_t table = uint64_t(f.pos());
        for (int k = 0; k < 300; ++k)
            mettre(debut), mettre(uint32_t(16 + z.size()));
        mettre(table), mettre(int32_t(0)), mettre(uint32_t(300));
        f.write("PXTEXT01", 8);
        return true;
    }
};

void essaisEffets(const QString &a, const QString &b, const QString &c, const QString &v)
{
    const QString seulement = QCoreApplication::arguments().value(3);
    const exportation::Reglages r = reglages("mp4", v, "pq");
    // un effet posé sur la mire, une image relue
    auto essai = [&](const QString &nom, const std::function<void(Moteur &, int)> &poser, std::function<void(const QString &, const Image10 &)> juger,
                     int image = 25, QSize taille = {}, const QString &fichier = QString(), const exportation::Reglages *autres = nullptr) {
        if (!seulement.isEmpty() && !nom.contains(seulement)) // essai_hdr <dossier> effets <nom> : un seul
            return;
        Moteur m;
        m.ajouterALaFin(fichier.isEmpty() ? a : fichier);
        poser(m, m.clipsV1().first().id);
        verifier(m.controleHdr().possible(), nom + QStringLiteral(" : accepté en HDR %1").arg(m.controleHdr().bloque.join(", ")));
        lancer(m, nom, autres ? *autres : r, [juger, image](const Tache &t) {
            const Lu l = relire(t.fichier, {image});
            if (l.choisies.empty())
                return verifier(false, t.nom + QStringLiteral(" : image relue"));
            juger(t.nom, l.choisies[0]);
        }, taille, nom.startsWith(QLatin1String("fondu")) ? -1 : image + 2); // fondu coupé court : mal encodé
    };
    auto effet = [](auto f) { return [f](Moteur &m, int id) { Effets e; f(e); m.reglerEffets(id, e); }; };
    auto tel = [](const QString &n, const Image10 &im) { comparerMire(n, im); };

    essai("cadre", effet([](Effets &e) { e.zoom = 50; e.x = 10; e.y = -10; }), [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, source, [](double x, double y) { return QPointF(0.35 + x / 2, 0.15 + y / 2); });
        verifier(std::abs(im.moyenne(.02, .1, .3, .9)[0] - 64) < .6, n + QStringLiteral(" : noir autour"));
    });
    essai("cadre-720", effet([](Effets &e) { e.zoom = 200; e.x = 50; e.y = 50; }), [](const QString &n, const Image10 &im) {
        const V3 m = im.moyenne(5.3 / 4 - 1, .1, 5.6 / 4 - 1, .4); // agrandie : 2e quart, 400 nits
        (void)m;
        double pire = 0;
        for (int i = 0; i < 4; ++i)
            pire = std::max(pire, ecartItp(im.moyenne((i + .3) / 4, .1, (i + .7) / 4, .4), carre(0, i)));
        verifier(pire < 3 && im.h == 720, n + QStringLiteral(" : agrandie et juste (ΔE ITP %1)").arg(pire, 0, 'f', 2));
    }, 25, QSize(1280, 720));
    essai("miroir", effet([](Effets &e) { e.miroir = 1; }), [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, source, [](double x, double y) { return QPointF(1 - x, y); });
    });
    essai("recadre", effet([](Effets &e) { e.gauche = 25; }), [](const QString &n, const Image10 &im) {
        const V3 g = im.moyenne(5.3 / 8, .05, 5.7 / 8, .2), noir = im.moyenne(.05, .3, .2, .45);
        verifier(ecartItp(g, carre(0, 5)) < 1 && std::abs(noir[0] - 64) < .6, n + QStringLiteral(" : bord retiré (%1), reste intact (ΔE ITP %2)").arg(noir[0]).arg(ecartItp(g, carre(0, 5)), 0, 'f', 2));
    });
    essai("opacite", effet([](Effets &e) { e.opacite = 50; }), [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, [](int x, int i) { return fois(source(x, i), 0.5); });
    });
    essai("couleurs", effet([](Effets &e) { e.contraste = 20; e.saturation = 60; e.luminosite = 10; }), [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, [](int x, int i) {
            V3 f = vers709(source(x, i));
            const double g = (77 * f[0] + 150 * f[1] + 29 * f[2]) / 256, s = std::lround(.6 * 256) / 256.0, haut = std::pow(1000 / 203.0, 1 / 2.4);
            for (double &q : f)
                q = (g + (q - g) * s - .5) * 1.4 + .55;
            f = vers2020(f);
            for (double &q : f)
                q = std::min(haut, q); // pas plus de lumière que l'écran de référence
            return f;
        });
    });
    essai("etalonnage-neutre", effet([](Effets &e) { // courbes, roues et netteté sans effet visible : rien ne doit bouger
        e.courbes[0] = {{0, 0}, {.5, .5}, {1, 1}};
        e.ombres.niveau = 0.01;
        e.pile = {EffetAjoute{QStringLiteral("posteriser"), {16}, false}};
    }), [](const QString &n, const Image10 &im) { comparerCarres(n, im, source); });
    essai("flou-pile", effet([](Effets &e) { // au centre des carrés, un petit flou, une onde nulle et un halo nul ne changent rien
        e.flou = 5;
        e.pile = {EffetAjoute{QStringLiteral("flou_direction"), {0, 5}, true}, EffetAjoute{QStringLiteral("vague"), {0, 40, 30}, true}};
    }), [](const QString &n, const Image10 &im) { comparerCarres(n, im, source); });
    essai("lueur", effet([](Effets &e) { e.pile = {EffetAjoute{QStringLiteral("lueur"), {45, 35, 120}, true}}; }), [](const QString &n, const Image10 &im) {
        const double avant = 1000, apres = pqInverse((im.moyenne(7.3 / 8, .08, 7.7 / 8, .17)[0] - 64) / 876), noir = im.moyenne(.02, .02, .05, .1)[0];
        verifier(apres > avant * .95 && apres < avant * 1.1 && noir < 90, n + QStringLiteral(" : lumières gardées, sans dépasser l'écran de référence (%1 nits)").arg(apres, 0, 'f', 0));
    });
    for (const auto &[genre, but] : {std::pair{QStringLiteral("noir"), 0.0}, {QStringLiteral("blanc"), 1.0}, {QStringLiteral("transparent"), 0.0}})
        essai("fondu-" + genre, [genre](Moteur &m, int id) { Fondu f; f.duree = 20; f.genre = genre; m.reglerFondu(id, true, f); }, [but](const QString &n, const Image10 &im) {
            comparerCarres(n, im, [but](int x, int i) {
                V3 f = fois(vers709(source(x, i)), .5);
                for (double &q : f)
                    q += but * .5;
                return but > 0 ? vers2020(f) : fois(source(x, i), .5);
            });
        }, 10);
    essai("figee", [](Moteur &m, int) { verifier(m.figerImage(10), QStringLiteral("image figée posée")); }, [](const QString &n, const Image10 &im) {
        comparerMire(n, im);
        verifier(numero(im) == 10, n + QStringLiteral(" : image 10 répétée (%1)").arg(numero(im)));
    }, 20);
    exportation::Reglages logo = r;
    {
        QImage i(200, 100, QImage::Format_ARGB32);
        i.fill(QColor(255, 255, 255));
        logo.logo = g_dossier + QStringLiteral("/logo.png");
        i.save(logo.logo);
        logo.logoX = .05, logo.logoY = .85, logo.logoL = .1, logo.logoOpacite = 100, logo.logoFondu = 0;
    }
    essai("logo", [](Moteur &, int) {}, [](const QString &n, const Image10 &im) {
        comparerMire(n, im);
        verifier(std::abs(im.moyenne(.07, .87, .13, .93)[0] - codes({1, 1, 1})[0]) < 1.5, n + QStringLiteral(" : blanc à 203 nits"));
    }, 25, {}, {}, &logo);
    essai("produit", [](Moteur &m, int) { // image normale grise posée en « produit » : lumières divisées
        QImage i(L, H, QImage::Format_RGB32);
        i.fill(QColor(128, 128, 128));
        const QString f = g_dossier + QStringLiteral("/gris.png");
        i.save(f);
        m.poser(f, 0, m.pisteVideo(1));
        Effets e;
        e.fusion = 3;
        m.reglerEffets(m.clipsDe(m.pisteVideo(1)).first().id, e);
    }, [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, [](int x, int i) { V3 f = vers709(source(x, i)); return vers2020(fois(f, 128 / 255.0)); }, {}, 4);
    });
    essai("addition-hdr", [&](Moteur &m, int) { // vidéo HDR sur elle-même en « éclaircir » : rien ne change
        m.poser(a, 0, m.pisteVideo(1));
        Effets e;
        e.fusion = 7;
        m.reglerEffets(m.clipsDe(m.pisteVideo(1)).first().id, e);
    }, [](const QString &n, const Image10 &im) { comparerCarres(n, im, source, {}, 4); });
    essai("fusionnes", [&](Moteur &m, int id) { // deux clips réunis, puis agrandis ensemble
        m.ajouterALaFin(b);
        const QVector<int> f = m.fusionner({id, m.clipsV1().last().id});
        verifier(!f.isEmpty(), QStringLiteral("clips fusionnés"));
        Effets e;
        e.zoom = 50;
        for (int k : f)
            m.reglerEffets(k, e);
    }, [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, source, [](double x, double y) { return QPointF(.25 + x / 2, .25 + y / 2); });
    }, 60);
    essai("hlg-effets", effet([](Effets &e) { e.miroir = 3; e.opacite = 100; }), [](const QString &n, const Image10 &im) {
        double pire = 0;
        for (int i = 0; i < 8; ++i)
            for (int rang = 0; rang < 2; ++rang) {
                const V3 lu = im.moyenne(1 - (i + .7) / 8, 1 - (rang + .7) / 4, 1 - (i + .3) / 8, 1 - (rang + .3) / 4), x = carre(rang, i);
                for (int k = 0; k < 3; ++k)
                    pire = std::max(pire, std::abs(lu[k] - x[k]));
            }
        verifier(pire < 3, n + QStringLiteral(" : codes gardés (écart %1 niveaux)").arg(pire, 0, 'f', 2));
    }, 25, {}, c, [&] { static exportation::Reglages h; h = r; h.lumiere = "hlg"; return &h; }());

    // transitions : entre deux mires pareilles, un fondu ou un volet ne doit rien changer (seul le numéro diffère)
    for (const QString &genre : {QStringLiteral("fondu"), QStringLiteral("volet_droite"), QStringLiteral("noir"), QStringLiteral("glisser_gauche"), QStringLiteral("zoom")})
        essai("passage-" + genre, [&, genre](Moteur &m, int id) {
            const int n = m.ajouterALaFin(b);
            verifier(m.ajouterTransition(id, n, genre, 20) != 0, QStringLiteral("transition %1 posée").arg(genre));
        }, [genre, tel](const QString &n, const Image10 &im) {
            if (genre == QLatin1String("fondu") || genre == QLatin1String("volet_droite")) {
                tel(n, im);
                const double g = im.moyenne(.4, .8, .45, .95)[0], d = im.moyenne(.55, .8, .6, .95)[0];
                verifier(genre == QLatin1String("fondu") ? std::abs(g - d) < 1.5 : g > d + 10 || d > g + 10,
                         n + QStringLiteral(" : passage en cours (%1 / %2)").arg(g, 0, 'f', 1).arg(d, 0, 'f', 1));
            } else if (genre == QLatin1String("noir")) {
                verifier(im.moyenne(4.3 / 8, .05, 7.7 / 8, .2)[0] < 260, n + QStringLiteral(" : presque noir au milieu"));
            } else { // le bord gauche montre encore le premier clip, juste
                const double e = ecartItp(im.moyenne(3.3 / 8 - 3. / 8, .02, 3.7 / 8 - 3. / 8, .2), carre(0, 0));
                const V3 bas = im.moyenne(.02, .55, .04, .6);
                verifier(e < 2 && bas[0] > 64, n + QStringLiteral(" : premier clip juste au bord (ΔE ITP %1)").arg(e, 0, 'f', 2));
            }
        }, 50);
    essai("passage-normal", [&](Moteur &m, int id) { // de la vidéo HDR à une vidéo normale
        const QString f = g_dossier + QStringLiteral("/normale.mkv");
        fabriquerNormale(f, false, IMAGES);
        const int n = m.ajouterALaFin(f);
        verifier(m.ajouterTransition(id, n, QStringLiteral("fondu"), 21) != 0, QStringLiteral("transition HDR vers normal posée"));
    }, [](const QString &n, const Image10 &im) {
        // part du second clip lue sur le noir devenu gris, puis vérifiée sur les autres carrés
        const double gris = 128 / 255.0, p = std::pow(pqInverse((im.moyenne(.3 / 8, .05, .7 / 8, .2)[0] - 64) / 876) / 203, 1 / 2.4) / gris;
        double pire = 0;
        for (int i = 1; i < 8; ++i) {
            const double f = source(0, i)[0] * (1 - p) + gris * p;
            pire = std::max(pire, ecartItp(im.moyenne((i + .3) / 8, .05, (i + .7) / 8, .2), codes({f, f, f})));
        }
        verifier(p > .3 && p < .7 && pire < 3, n + QStringLiteral(" : mélange à %1 %, juste (ΔE ITP %2)").arg(p * 100, 0, 'f', 0).arg(pire, 0, 'f', 2));
    }, 50);
    // « Convertir en HDR » : photo normale (gris, dégradé, petit blanc, grande surface blanche)
    const QString photo = g_dossier + QStringLiteral("/photo-normale.png");
    {
        QImage i(L, H, QImage::Format_RGB32);
        i.fill(QColor(60, 60, 60));
        QPainter p(&i);
        p.fillRect(0, 0, L / 3, H / 2, Qt::white);                                        // grande surface
        p.fillRect(int(L * .5), int(H * .2), L / 40, L / 40, Qt::white);                  // petite lampe
        p.fillRect(int(L * .6), int(H * .1), L / 10, H / 10, QColor(128, 128, 128));      // gris moyen
        p.fillRect(int(L * .75), int(H * .1), L / 10, H / 10, QColor(200, 40, 40));       // rouge
        for (int x = 0; x < L; ++x) // dégradé de ciel en 8 bits, de 150 à 255
            p.fillRect(x, int(H * .6), 1, H * 4 / 10, QColor(150 + x * 105 / (L - 1), 150 + x * 105 / (L - 1), 150 + x * 105 / (L - 1)));
        p.end();
        i.save(photo);
    }
    // retouche de l'IA (couleurs normales) recollée dans la vidéo HDR : ici, la mire elle-même, relue comme l'IA la lit
    {
        const Couche2 retouche(a);
        const QString normale = g_dossier + QStringLiteral("/normale-2.mkv");
        fabriquerNormale(normale, false, IMAGES);
        essai("retouche", [&](Moteur &m, int id) {
            Effets e;
            e.textes = {texteefface::Couche{{QRectF(0, 0, 1, .5)}, 2}};
            m.reglerEffets(id, e);
            verifier(retouche.ecrire(texteefface::chemin(a, e.textes, 0)), QStringLiteral("retouche écrite"));
        }, [](const QString &n, const Image10 &im) { comparerCarres(n, im, source); }); // rien de changé : tout reste
        essai("retouche-refaite", [&](Moteur &m, int id) { // image retournée : tout est refait par la retouche
            Effets e;
            e.textes = {texteefface::Couche{{QRectF(0, 0, 1, .49)}, 2}};
            m.reglerEffets(id, e);
            verifier(retouche.ecrire(texteefface::chemin(a, e.textes, 0), -2), QStringLiteral("retouche retournée écrite"));
        }, [](const QString &n, const Image10 &im) { // les gris (en couleurs normales, 8 bits) retrouvent leurs lumières
            double pire = 0;
            for (int i = 0; i < 8; ++i)
                pire = std::max(pire, ecartItp(im.moyenne((i + .3) / 8, .05, (i + .7) / 8, .2), carre(0, 7 - i)));
            verifier(pire < 5, n + QStringLiteral(" : 0 à 1000 nits retrouvés (ΔE ITP %1)").arg(pire, 0, 'f', 2));
        });
        essai("retouche-convertie", [&](Moteur &m, int id) { // sur un clip normal converti : couleurs gardées, puis lumières étendues
            Effets e;
            e.lumieresHdr = 600;
            e.textes = {texteefface::Couche{{QRectF(0, 0, 1, .5)}, 2}};
            m.reglerEffets(id, e);
            verifier(retouche.ecrire(texteefface::chemin(m.clip(id).chemin, e.textes, 0), 60), QStringLiteral("retouche grise écrite"));
        }, [](const QString &n, const Image10 &im) {
            const double e = ecartItp(im.moyenne(.1, .1, .9, .4), codes(vers2020({60 / 255., 60 / 255., 60 / 255.})));
            verifier(e < 2, n + QStringLiteral(" : retouche à sa couleur (ΔE ITP %1)").arg(e, 0, 'f', 2));
        }, 25, {}, normale);
    }
    if (ofx::plugin("net.sf.openfx.invertPlugin")) { // inversé deux fois : rien ne doit changer, lumières comprises
        const EffetAjoute i{QStringLiteral("ofx:net.sf.openfx.invertPlugin"), {}, true};
        essai("openfx", effet([i](Effets &e) { e.pile = {i, i}; }), [](const QString &n, const Image10 &im) { 
            double pire = 0;
            for (int i = 0; i < 8; ++i)
                pire = std::max(pire, ecartItp(im.moyenne((i + .3) / 8, .05, (i + .7) / 8, .2), carre(0, i)));
            verifier(pire < 3, n + QStringLiteral(" : lumières justes après deux passages (ΔE ITP %1)").arg(pire, 0, 'f', 2));
        });
        for (const ofx::Plugin &x : ofx::plugins()) // un plugin réglé au neutre : couleurs très vives gardées
            if (x.id.find("asic") != std::string::npos) {
                const std::vector<double> d = ofx::valeursParDefaut(x.id);
                const EffetAjoute neutre{QStringLiteral("ofx:") + QString::fromStdString(x.id), QVector<double>(d.cbegin(), d.cend()), true};
                essai("openfx-neutre", effet([neutre](Effets &e) { e.pile = {neutre}; }), [](const QString &n, const Image10 &im) { comparerCarres(n, im, source); });
            }
    } else {
        std::printf("       pas de plugin OpenFX d'exemple : essai passé\n");
    }
    essai("hlg-dans-hdr10", [&](Moteur &m, int) { // vidéo HLG posée sur une vidéo HDR10
        m.poser(c, 0, m.pisteVideo(1));
        verifier(m.controleHdr().genre == QLatin1String("pq"), QStringLiteral("HDR10 et HLG mélangés : sortie en HDR10"));
    }, [](const QString &n, const Image10 &im) {
        comparerCarres(n, im, [](int rang, int i) {
            const V3 x = carre(rang, i);
            const double y = (x[0] - 64) / 876, cb = (x[1] - 512) / 896, cr = (x[2] - 512) / 896;
            const double s[3] = {y + 1.4746 * cr, y - .16455313 * cb - .57135313 * cr, y + 1.8814 * cb};
            double e[3]; // HLG, écran de 1000 nits (UIT-R BT.2100)
            for (int k = 0; k < 3; ++k) {
                const double v = std::clamp(s[k], 0., 1.);
                e[k] = v <= .5 ? v * v / 3 : (std::exp((v - .55991073) / .17883277) + .28466892) / 12;
            }
            const double l = std::pow(.2627 * e[0] + .678 * e[1] + .0593 * e[2], .2);
            return V3{std::pow(1000 * e[0] * l / 203, 1 / 2.4), std::pow(1000 * e[1] * l / 203, 1 / 2.4), std::pow(1000 * e[2] * l / 203, 1 / 2.4)};
        });
    });

    auto nits = [](double y) { return pqInverse((y - 64) / 876); };
    for (int voulu : {400, 600, 1000})
        essai(QStringLiteral("convertir-%1").arg(voulu), [voulu](Moteur &m, int id) {
            verifier(m.controleHdr().genre.isEmpty(), QStringLiteral("montage normal : pas de HDR proposé"));
            Effets e;
            e.lumieresHdr = voulu;
            m.reglerEffets(id, e);
            verifier(m.controleHdr().converti && m.veutHdr(m.controleHdr()) && Effets::depuisJson(e.versJson()) == e,
                     QStringLiteral("converti %1 : HDR10 proposé, réglage gardé dans le projet").arg(voulu));
        }, [voulu, nits](const QString &n, const Image10 &im) {
            const V3 g = im.moyenne(.62, .12, .68, .18), r = im.moyenne(.77, .12, .83, .18), fond = im.moyenne(.4, .4, .9, .5);
            const double pire = std::max({ecartItp(g, codes(vers2020({128 / 255., 128 / 255., 128 / 255.}))), ecartItp(r, codes(vers2020({200 / 255., 40 / 255., 40 / 255.}))),
                                          ecartItp(fond, codes(vers2020({60 / 255., 60 / 255., 60 / 255.})))});
            verifier(pire < 2, n + QStringLiteral(" : gris, rouge et fond inchangés (ΔE ITP %1)").arg(pire, 0, 'f', 2));
            const double petit = nits(im.moyenne(.507, .213, .518, .23)[0]), grand = nits(im.moyenne(.1, .15, .2, .35)[0]);
            verifier(petit > voulu * .8 && petit < voulu * 1.03, n + QStringLiteral(" : petite lampe à %1 nits").arg(petit, 0, 'f', 0));
            verifier(grand > 215 && grand < 203 + (petit - 203) * .75, n + QStringLiteral(" : grande surface retenue, %1 nits").arg(grand, 0, 'f', 0));
            // dégradé : toujours croissant, et pas de marche plus haute que celles du fichier d'origine
            double avant = 0, saut = 0, recul = 0;
            const int y = int(im.h * .8);
            for (int x = 8; x < im.l - 8; ++x) {
                double v = 0;
                for (int k = -4; k <= 4; ++k)
                    v += im.p[0][size_t(y + k) * im.l + x] / 9.0;
                if (avant > 0) {
                    saut = std::max(saut, v - avant);
                    recul = std::max(recul, avant - v);
                }
                avant = v;
            }
            verifier(saut < 5 && recul < 1.5, n + QStringLiteral(" : ciel sans bandes (marche la plus haute %1 niveau, recul %2)").arg(saut, 0, 'f', 1).arg(recul, 0, 'f', 1));
        }, 25, {}, photo);
    essai("convertir-miroir", effet([](Effets &e) { e.lumieresHdr = 600; e.miroir = 1; e.vignette = 0; e.zoom = 100; }), [nits](const QString &n, const Image10 &im) {
        const double petit = nits(im.moyenne(.482, .213, .493, .23)[0]);
        verifier(petit > 480 && petit < 618, n + QStringLiteral(" : conversion puis autre effet, lampe à %1 nits de l'autre côté").arg(petit, 0, 'f', 0));
    }, 25, {}, photo);
    essai("convertir-deja-hdr", effet([](Effets &e) { e.lumieresHdr = 1000; }), tel); // une vraie vidéo HDR garde ses lumières
    { // en exportation normale, la conversion ne change rien
        exportation::Reglages normal = reglages("mp4", "h264", "");
        for (const bool oui : {false, true}) {
            const QString nom = oui ? QStringLiteral("convertir-sdr") : QStringLiteral("normal-photo");
            if (!seulement.isEmpty() && !QStringLiteral("convertir-sdr").contains(seulement))
                continue;
            Moteur m;
            m.ajouterALaFin(photo);
            Effets e;
            e.lumieresHdr = oui ? 1000 : 0;
            m.reglerEffets(m.clipsV1().first().id, e);
            lancer(m, nom, normal, [](const Tache &t) {
                static std::map<QString, std::vector<uint16_t>> lus;
                const Lu l = relire(t.fichier, {25});
                if (l.choisies.empty())
                    return verifier(false, t.nom + QStringLiteral(" : image relue"));
                lus[t.nom] = l.choisies[0].p[0];
                if (lus.size() == 2)
                    verifier(lus.begin()->second == lus.rbegin()->second, QStringLiteral("clip converti, exportation normale : image identique"));
            }, {}, 27);
        }
    }
}
} // namespace

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    QCoreApplication::setOrganizationName(QStringLiteral("Pixane"));
    QCoreApplication::setApplicationName(qEnvironmentVariable("PIXANE_REGLAGES", QStringLiteral("Pixane Video essai hdr")));
    if (argc < 2)
        return 1;
    QElapsedTimer temps;
    temps.start();
    g_dossier = QDir(QString::fromLocal8Bit(argv[1])).absolutePath();
    QDir().mkpath(g_dossier);
    if (argc > 3 && QByteArray(argv[2]) == "video") { // une vraie vidéo HDR : reconnue, exportée en HDR10 et en normal
        if (!Moteur::demarrer())
            return 1;
        {
            const QString vraie = QFileInfo(QString::fromLocal8Bit(argv[3])).absoluteFilePath();
            Moteur m;
            const InfosMedia im = m.analyser(vraie);
            const bool enHdr = !im.lumiere.isEmpty(); // sinon : vidéo normale en 10 bits
            verifier(im.bits >= 10, QStringLiteral("MÉDIAS : %1, %2 bits").arg(im.lumiere).arg(im.bits));
            im.vignette.save(g_dossier + "/vignette.png");
            m.ajouterALaFin(vraie);
            verifier(m.controleHdr().possible() == enHdr, QStringLiteral("montage : HDR proposé seulement si la vidéo l'est"));
            lancer(m, "vraie-normal", reglages("mp4", "h264", ""), [](const Tache &t) {
                const Lu l = relire(t.fichier, {});
                verifier(l.ok && l.format == AV_PIX_FMT_YUV420P, t.nom + QStringLiteral(" : %1 images en 8 bits").arg(l.images));
            });
            if (enHdr)
                m.reglerLumiere("pq");
            auto r = reglages("mp4", exportation::hdrPossible("h265") ? "h265" : "av1", enHdr ? "pq" : "");
            r.qualite = 75;
            r.dixBits = !enHdr;
            lancer(m, enHdr ? "vraie-hdr10" : "vraie-10bits", r, [enHdr](const Tache &t) {
                const Lu l = relire(t.fichier, {});
                if (enHdr)
                    marques(t, l, false);
                else
                    verifier(l.format == AV_PIX_FMT_YUV420P10LE, t.nom + QStringLiteral(" : 10 bits"));
                std::printf("       %d images\n", l.images);
            });
            finir(temps);
        }
        std::printf("\n%d erreur(s)\n", g_erreurs);
        return g_erreurs ? 1 : 0;
    }
    const QString a = g_dossier + "/mire-pq.mkv", b = g_dossier + "/mire-pq-b.mkv", c = g_dossier + "/mire-hlg.mkv";
    { // les trois en même temps
        auto fa = std::async(std::launch::async, [&] { return fabriquer(a, "pq", true); });
        auto fb = std::async(std::launch::async, [&] { return fabriquer(b, "pq", true, 5); });
        const bool fc = fabriquer(c, "hlg", false);
        verifier(fa.get() && fb.get() && fc, QStringLiteral("mires fabriquées (%1 s)").arg(temps.elapsed() / 1000.0, 0, 'f', 1));
    }

    if (const Lu l = relire(a, {5}); !l.choisies.empty())
        comparerMire("mire", l.choisies[0]); // la mesure elle-même est juste
    for (const QString &x : {a, c}) {
        const Lu l = relire(x, {}, true);
        verifier(l.ia >= 0 && l.ia < 5, QStringLiteral("lecture par l'IA en couleurs normales (%1) : écart %2 sur 255 ;%3").arg(x == a ? "HDR10" : "HLG").arg(l.ia, 0, 'f', 1).arg(l.iaDetail));
    }
    const hdr::Infos i = hdr::lire(a);
    verifier(i.genre == "pq" && i.bits == 10 && i.maxCll == 1000 && i.maxFall == 180 && i.mastering.endsWith(",50,10000000"),
             QStringLiteral("HDR10 reconnu : %1 bits, %2 / %3 nits, %4").arg(i.bits).arg(i.maxCll).arg(i.maxFall).arg(i.mastering));
    verifier(hdr::lire(c).genre == "hlg", QStringLiteral("HLG reconnu"));
    if (QDir(QStringLiteral("D:/dev-pixane/ofx-plugins")).exists()) // plugins OpenFX d'exemple
        qputenv("OFX_PLUGIN_PATH", "D:\\dev-pixane\\ofx-plugins");
    if (!Moteur::demarrer())
        return 1;
    int code = 0;
    if (argc > 2) { // seconde moitié de l'essai, à lancer en même temps que la première, dans un autre dossier
        essaisEffets(a, b, c, exportation::hdrPossible("h265") ? "h265" : "av1");
        finir(temps);
        code = g_erreurs ? 1 : 0;
    } else {
        essaisTeinte();
        essaisDixBits();
        const bool h265 = exportation::hdrPossible("h265");
        std::printf("       H.265 10 bits sur ce PC : %s\n", h265 ? "oui" : "non (essais en AV1)");
        const QString v = h265 ? "h265" : "av1";
        {
            Moteur m;
            const InfosMedia im = m.analyser(a);
            verifier(im.lumiere == "pq" && im.bits == 10, QStringLiteral("MÉDIAS : pastille HDR10"));
            const QColor vu = im.vignette.pixelColor(im.vignette.width() * 9 / 16, im.vignette.height() / 8); // 203 nits
            verifier(std::abs(vu.red() - 213) < 4 && std::abs(vu.blue() - 213) < 4, QStringLiteral("MÉDIAS : vignette en couleurs normales (%1 %2 %3)").arg(vu.red()).arg(vu.green()).arg(vu.blue()));
            m.ajouterALaFin(a);
            verifier(m.controleHdr().possible() && m.lumiere().isEmpty(), QStringLiteral("montage d'une vidéo HDR10 : exportation HDR possible"));
            // coupe : images 10 à 29 retirées
            m.couperA(10);
            m.couperA(30);
            for (const ClipPose &x : m.clipsV1())
                if (x.debut == 10)
                    m.supprimer(x.id, false);
            m.reglerLumiere("pq");
            auto juger = [](const Tache &t) {
                const Lu l = relire(t.fichier, {5, 20, 40});
                verifier(l.images == IMAGES, t.nom + QStringLiteral(" : %1 images").arg(l.images));
                marques(t, l, false);
                if (l.choisies.size() != 3)
                    return verifier(false, t.nom + QStringLiteral(" : images relues"));
                comparerMire(t.nom, l.choisies[0]);
                verifier(numero(l.choisies[0]) == 5 && numero(l.choisies[2]) == 40, t.nom + QStringLiteral(" : bonnes images après la coupe"));
                const V3 n = l.choisies[1].moyenne(0.1, 0.1, 0.9, 0.9);
                verifier(std::abs(n[0] - 64) < 0.6 && std::abs(n[1] - 512) < 0.6, t.nom + QStringLiteral(" : trou noir (%1)").arg(n[0]));
                const hdr::Infos r = hdr::lire(t.fichier);
                verifier(r.maxCll == 1000 && r.maxFall == 180 && r.mastering.endsWith(",50,10000000"),
                         t.nom + QStringLiteral(" : luminosité de référence gardée (%1 / %2, %3)").arg(r.maxCll).arg(r.maxFall).arg(r.mastering));
            };
            lancer(m, "coupe-h265-mp4", reglages("mp4", v, "pq"), juger);
            { // préréglage H.264 passé en HDR : le codec suit ; file d'exportation : fichier relu à la fin
                exportation::Reglages h = exportation::prereglage(QStringLiteral("youtube")).r;
                h = exportation::enHdr(h, QStringLiteral("pq"));
                verifier(h.lumiere == QLatin1String("pq") && h.video != QLatin1String("h264"), QStringLiteral("préréglage H.264 en HDR : codec %1").arg(h.video));
                exportation::Reglages logo = exportation::prereglage(QStringLiteral("youtube")).r;
                logo.logo = QStringLiteral("x");
                verifier(exportation::enHdr(logo, QStringLiteral("pq")).lumiere == "pq", QStringLiteral("logo : HDR gardé"));
                const QString mlt = g_dossier + QStringLiteral("/file.mlt"), sortie = g_dossier + QStringLiteral("/file.mp4");
                m.enregistrerMontage(mlt);
                FileExport f;
                const int id = f.ajouter(sortie, mlt, exportation::proprietes(h, m.tailleImage(), m.ips()) + m.controleHdr().proprietes(),
                                         QStringLiteral("Essai"), h.json());
                f.demarrer();
                using Etat = FileExport::Etat;
                for (QElapsedTimer c = [] { QElapsedTimer x; x.start(); return x; }(); c.elapsed() < 90000;) {
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                    if (const Etat e = f.tache(id)->etat; e == Etat::Fini || e == Etat::Erreur)
                        break;
                }
                verifier(f.tache(id)->etat == Etat::Fini && f.tache(id)->controle == QStringLiteral("HDR10 vérifié"),
                         QStringLiteral("file d'exportation : « %1 » %2").arg(f.tache(id)->controle, f.tache(id)->erreur));
            }
            lancer(m, "coupe-h265-mkv", reglages("mkv", v, "pq"), juger);
            lancer(m, "coupe-av1-mkv", reglages("mkv", "av1", "pq"), juger);
            lancer(m, "reduite-720", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                marques(t, l, false);
                if (l.choisies.empty() || l.choisies[0].h != 720)
                    return verifier(false, t.nom + QStringLiteral(" : 1280 x 720"));
                comparerMire(t.nom, l.choisies[0]);
            }, QSize(1280, 720));
            lancer(m, "normal-sdr", reglages("mp4", "h264", ""), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                verifier(l.images == IMAGES && l.format == AV_PIX_FMT_YUV420P && l.courbe != AVCOL_TRC_SMPTE2084 && l.primaires != AVCOL_PRI_BT2020
                             && l.matrice != AVCOL_SPC_BT2020_NCL, t.nom + QStringLiteral(" : export 8 bits, marqué normal (%1 %2 %3)").arg(l.courbe).arg(l.primaires).arg(l.matrice));
                if (!l.choisies.empty())
                    comparerEnNormal(t.nom, l.choisies[0]);
            });
            // projet : le choix est gardé ; un ancien projet reste normal
            QJsonObject o = m.versJson(QString());
            Moteur m2;
            QStringList manque;
            verifier(m2.depuisJson(o, QString(), &manque) && m2.lumiere() == "pq", QStringLiteral("projet : HDR10 gardé"));
            QJsonObject pr = o["profil"].toObject();
            pr.remove("lumiere");
            o["profil"] = pr;
            verifier(m2.depuisJson(o, QString(), &manque) && m2.lumiere() == "sdr", QStringLiteral("ancien projet : reste normal"));
            // refus expliqué
            Titre titre;
            m.ajouterTitre(titre, 0);
            verifier(m.controleHdr().possible() && m.controleHdr().maxFall == 203, QStringLiteral("titre : HDR accepté"));
            Effets e;
            e.contraste = 20;
            m.reglerEffets(m.clipsV1().first().id, e);
            verifier(m.controleHdr().possible() && m.controleHdr().maxCll == 0, QStringLiteral("effet sur la vidéo HDR : accepté, maximum mesuré retiré"));
            e.pile = {EffetAjoute{QStringLiteral("ofx:essai"), {}, true}};
            m.reglerEffets(m.clipsV1().first().id, e);
            verifier(m.controleHdr().possible(), QStringLiteral("plugin OpenFX : accepté"));
        }
        {
            Moteur m; // deux pistes, puis ralenti
            m.ajouterALaFin(a);
            m.poser(b, 10, m.pisteVideo(1));
            m.couperA(20);
            for (const ClipPose &x : m.clipsDe(m.pisteVideo(1)))
                if (x.debut == 20)
                    m.supprimer(x.id, false);
            lancer(m, "deux-pistes", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5, 15, 30});
                if (l.choisies.size() != 3)
                    return verifier(false, t.nom + QStringLiteral(" : images relues"));
                comparerMire(t.nom, l.choisies[1]);
                const double x[3] = {l.choisies[0].moyenne(.4, .8, .6, .95)[0], l.choisies[1].moyenne(.4, .8, .6, .95)[0], l.choisies[2].moyenne(.4, .8, .6, .95)[0]};
                verifier(std::abs(x[0] - 150) < 1.5 && std::abs(x[1] - 155) < 1.5 && std::abs(x[2] - 400) < 1.5,
                         t.nom + QStringLiteral(" : piste du dessus posée (%1 %2 %3)").arg(x[0]).arg(x[1]).arg(x[2]));
            });
        }
        {
            Moteur m; // montage carré : la mire en largeur, bandes noires au-dessus et en dessous ; ralenti
            m.ajouterALaFin(a);
            m.changerFormat(QSize(1080, 1080));
            lancer(m, "carre", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                if (l.choisies.empty() || l.choisies[0].l != 1080)
                    return verifier(false, t.nom + QStringLiteral(" : image relue"));
                const V3 haut = l.choisies[0].moyenne(.1, .02, .9, .18), gris = l.choisies[0].moyenne(5.25 / 8, .25, 5.75 / 8, .32);
                verifier(std::abs(haut[0] - 64) < 0.6 && std::abs(haut[1] - 512) < 0.6, t.nom + QStringLiteral(" : bandes noires (%1)").arg(haut[0]));
                verifier(std::abs(gris[0] - std::lround(carre(0, 5)[0])) < 1.5, t.nom + QStringLiteral(" : 400 nits (%1)").arg(pqInverse((gris[0] - 64) / 876), 0, 'f', 0));
            });
        }
        {
            Moteur m;
            m.ajouterALaFin(a);
            verifier(m.reglerVitesse(m.clipsV1().first().id, 0.5, false), QStringLiteral("ralenti posé"));
            lancer(m, "ralenti", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {20});
                if (l.choisies.empty())
                    return verifier(false, t.nom + QStringLiteral(" : image relue"));
                comparerMire(t.nom, l.choisies[0]);
                verifier(numero(l.choisies[0]) == 10, t.nom + QStringLiteral(" : image 10 à la position 20"));
            });
        }
        {
            Moteur m;
            m.ajouterALaFin(c);
            verifier(m.controleHdr().genre == "hlg" && m.controleHdr().possible(), QStringLiteral("montage HLG reconnu"));
            lancer(m, "hlg", reglages("mp4", v, "hlg"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                marques(t, l, true);
                if (!l.choisies.empty())
                    comparerMire(t.nom, l.choisies[0]);
            });
            m.poser(a, 60, m.pisteVideo(0));
            verifier(m.controleHdr().possible() && m.controleHdr().genre == "pq", QStringLiteral("HDR10 et HLG mélangés : tout en HDR10"));
        }
        { // en couleurs normales : redimensionné, HLG, montage carré, avec un effet
            Moteur m;
            m.ajouterALaFin(a);
            lancer(m, "normal-720", reglages("mp4", "h264", ""), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                if (!l.choisies.empty())
                    comparerEnNormal(t.nom, l.choisies[0]);
            }, QSize(1280, 720));
            lancer(m, "normal-4k", reglages("mp4", "h264", ""), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                if (!l.choisies.empty())
                    comparerEnNormal(t.nom, l.choisies[0]);
            }, QSize(3840, 2160));
            Effets e;
            e.miroir = 1; // passe par les effets : l'ordre des couleurs change de côté
            m.reglerEffets(m.clipsV1().first().id, e);
            lancer(m, "normal-effet", reglages("mp4", "h264", ""), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                const double y = l.choisies.empty() ? 0 : l.choisies[0].moyenne(3.25 / 8, .05, 3.75 / 8, .2)[0]; // 203 nits
                verifier(std::abs(y - (16 + 213 * 219 / 255.0)) < 2, t.nom + QStringLiteral(" : effet sur la vidéo convertie (%1)").arg(y));
            });
            Moteur m2;
            m2.ajouterALaFin(c);
            m2.changerFormat(QSize(1080, 1080));
            lancer(m2, "normal-hlg-carre", reglages("mp4", "h264", ""), [](const Tache &t) {
                const Lu l = relire(t.fichier, {5});
                if (l.choisies.empty())
                    return verifier(false, t.nom + QStringLiteral(" : image relue"));
                const V3 g = l.choisies[0].moyenne(4.25 / 8, .24, 4.75 / 8, .32);
                const double x = 16 + enNormal(carre(0, 4), true)[1] * 219 / 255;
                verifier(std::abs(g[0] - x) < 2 && std::abs(g[1] - 128) < 1.5, t.nom + QStringLiteral(" : gris juste (%1, voulu %2)").arg(g[0], 0, 'f', 1).arg(x, 0, 'f', 1));
            });
        }
        { // éléments normaux sur la mire : bandeau ProRes transparent, image PNG, titre
            const QString bandeau = g_dossier + "/bandeau.mov", png = g_dossier + "/dessin.png", video = g_dossier + "/normale.mkv",
                          photo = g_dossier + "/photo43.png";
            QImage quatre(1600, 1200, QImage::Format_RGB32);
            quatre.fill(QColor(249, 115, 22));
            verifier(fabriquerNormale(bandeau, true, 20) && fabriquerNormale(video, false, 30) && dessinNormal(true).save(png) && quatre.save(photo),
                     QStringLiteral("éléments normaux fabriqués"));
            for (const bool hlg : {false, true}) {
                Moteur m;
                m.ajouterALaFin(hlg ? c : a);
                m.poser(bandeau, 10, m.pisteVideo(1));
                verifier(m.controleHdr().possible(), QStringLiteral("bandeau sur une vidéo HDR : accepté"));
                lancer(m, hlg ? "bandeau-hlg" : "bandeau", reglages("mp4", v, hlg ? "hlg" : "pq"), [hlg](const Tache &t) {
                    const Lu l = relire(t.fichier, {5, 10, 20, 29, 30});
                    marques(t, l, hlg);
                    if (l.choisies.size() != 5)
                        return verifier(false, t.nom + QStringLiteral(" : images relues"));
                    comparerMire(t.nom + QStringLiteral(" (avant)"), l.choisies[0]);
                    for (int k : {1, 2, 3}) // dès la première image du bandeau
                        comparerNormal(t.nom + QStringLiteral(" (image %1)").arg(k == 1 ? 10 : k == 2 ? 20 : 29), l.choisies[size_t(k)], true, hlg);
                    comparerMire(t.nom + QStringLiteral(" (après)"), l.choisies[4]);
                });
            }
            { // redimensionné : 720p et 4K
                Moteur m;
                m.ajouterALaFin(a);
                m.poser(bandeau, 10, m.pisteVideo(1));
                for (const int haut : {720, 2160})
                    lancer(m, haut == 720 ? "bandeau-720" : "bandeau-4k", reglages("mp4", v, "pq"), [](const Tache &t) {
                        const Lu l = relire(t.fichier, {20});
                        if (l.choisies.empty())
                            return verifier(false, t.nom + QStringLiteral(" : image relue"));
                        comparerNormal(t.nom, l.choisies[0], true);
                    }, QSize(haut * 16 / 9, haut));
            }
            Moteur m;
            m.ajouterALaFin(a);
            const int image = m.poser(png, 0, m.pisteVideo(1));
            m.poser(photo, m.clip(image).fin(), m.pisteVideo(1));
            m.rogner(image, false, 20);
            for (const ClipPose &x : m.clipsDe(m.pisteVideo(1)))
                if (x.id != image)
                    m.deplacer(x.id, 25);
            lancer(m, "images", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {10, 40});
                if (l.choisies.size() != 2)
                    return verifier(false, t.nom + QStringLiteral(" : images relues"));
                comparerNormal(t.nom + QStringLiteral(" (PNG transparent)"), l.choisies[0], true);
                const double e = ecartItp(l.choisies[1].moyenne(.3, .1, .7, .9), codes(forces(OPAQUES[6])));
                const V3 cote = l.choisies[1].moyenne(.02, .55, .04, .7);
                verifier(e < 3 && std::abs(cote[0] - (64 + 0.03 * 877)) < 1.5, t.nom + QStringLiteral(" : photo 4:3 juste (ΔE ITP %1), HDR visible sur les côtés (%2)").arg(e, 0, 'f', 2).arg(cote[0], 0, 'f', 1));
            });
            Moteur m2;
            m2.ajouterALaFin(a);
            Titre blanc;
            blanc.texte = QStringLiteral("ESSAI");
            blanc.taille = 200;
            const int titre = m2.ajouterTitre(blanc, 0);
            m2.rogner(titre, false, 50);
            lancer(m2, "titre", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {25});
                if (l.choisies.empty())
                    return verifier(false, t.nom + QStringLiteral(" : image relue"));
                const Image10 &im = l.choisies[0];
                const int blancVoulu = int(std::lround(codes({1, 1, 1})[0]));
                int n = 0;
                for (int y = im.h / 2 + 30; y < im.h * 11 / 16; ++y) // bas des lettres, sur le dégradé
                    for (int x = im.l / 4; x < im.l / 3 * 2; ++x)
                        n += std::abs(im.p[0][size_t(y) * im.l + x] - blancVoulu) <= 2 && std::abs(im.p[1][size_t(y / 2) * im.l / 2 + x / 2] - 512) <= 2;
                const V3 gris = im.moyenne(4.25 / 8, .05, 4.75 / 8, .2);
                verifier(n > 4000 && std::abs(gris[0] - std::lround(carre(0, 4)[0])) < 1.5, t.nom + QStringLiteral(" : lettres blanches à 203 nits (%1 points), HDR intact autour").arg(n));
            });
            Moteur m3; // une vidéo normale à la suite d'une vidéo HDR, avec un fondu et sans
            m3.ajouterALaFin(a);
            const int n = m3.ajouterALaFin(video);
            Fondu f;
            f.duree = 10;
            verifier(m3.reglerFondu(n, true, f) && m3.controleHdr().possible(), QStringLiteral("fondu d'une vidéo normale : accepté"));
            lancer(m3, "suite-normale", reglages("mp4", v, "pq"), [](const Tache &t) {
                const Lu l = relire(t.fichier, {49, 55, 70});
                if (l.choisies.size() != 3)
                    return verifier(false, t.nom + QStringLiteral(" : images relues (%1)").arg(l.images));
                comparerMire(t.nom + QStringLiteral(" (dernière image HDR)"), l.choisies[0]);
                comparerNormal(t.nom, l.choisies[2], false);
                const V3 b = l.choisies[1].moyenne(.25 / 8, .3, .75 / 8, .45);
                const double k = std::pow(pqInverse((b[0] - 64) / 876) / 203, 1 / 2.4);
                verifier(k > 0.3 && k < 0.75, t.nom + QStringLiteral(" : fondu à %1 %").arg(k * 100, 0, 'f', 0));
                comparerNormal(t.nom + QStringLiteral(" (pendant le fondu)"), l.choisies[1], false, false, k);
            });
            Effets e;
            e.fusion = 1;
            m3.reglerEffets(n, e);
            verifier(m3.controleHdr().possible(), QStringLiteral("mode de fusion : accepté"));
        }
        finir(temps);
        code = g_erreurs ? 1 : 0;
    }
    Moteur::arreter();
    std::printf("\n%d erreur(s), %.0f s\n", g_erreurs, temps.elapsed() / 1000.0);
    return code;
}
