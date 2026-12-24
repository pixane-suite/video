// Essai automatique du HDR10 / HLG (24/12/2026) : des mires 10 bits aux valeurs connues (gris de 0 à 1000 nits, couleurs,
// dégradé, numéro d'image) sont montées, exportées puis relues. Comparés : luminosité, couleurs (écart ΔE ITP), nombre de
// niveaux du dégradé (bandes, retour en 8 bits), marques du fichier, luminosité de référence.
// Usage : essai_hdr.exe <dossier de sortie>      Renvoie 0 si tout est juste.

#include "../src/exportation.h"
#include "../src/hdr.h"
#include "../src/moteur.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QSettings>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/mastering_display_metadata.h>
#include <libavutil/opt.h>
}

#include <algorithm>
#include <array>
#include <clocale>
#include <cmath>
#include <cstdio>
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
    c->color_primaries = AVCOL_PRI_BT2020;
    c->color_trc = genre == QLatin1String("hlg") ? AVCOL_TRC_ARIB_STD_B67 : AVCOL_TRC_SMPTE2084;
    c->colorspace = AVCOL_SPC_BT2020_NCL;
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
    bool ok = false;
    int images = 0;
    AVPixelFormat format = AV_PIX_FMT_NONE;
    int courbe = 0, primaires = 0, matrice = 0, plage = 0;
    std::vector<Image10> choisies;
};
// images voulues (numéros), en 10 bits
Lu relire(const QString &chemin, const std::vector<int> &voulues)
{
    Lu r;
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
                }
                if (std::find(voulues.begin(), voulues.end(), r.images) != voulues.end() && f->format == AV_PIX_FMT_YUV420P10LE) {
                    Image10 im;
                    im.l = f->width;
                    im.h = f->height;
                    for (int k = 0; k < 3; ++k) {
                        const int lp = k ? im.l / 2 : im.l, hp = k ? im.h / 2 : im.h;
                        im.p[k].resize(size_t(lp) * hp);
                        for (int y = 0; y < hp; ++y)
                            std::copy_n(reinterpret_cast<uint16_t *>(f->data[k] + y * f->linesize[k]), lp, im.p[k].begin() + size_t(y) * lp);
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

struct Tache {
    QString nom, fichier;
    std::unique_ptr<QProcess> p;
    std::function<void(const Tache &)> apres;
};
std::vector<Tache> g_taches;
QString g_dossier;

void lancer(Moteur &m, const QString &nom, exportation::Reglages r, std::function<void(const Tache &)> apres, QSize taille = {})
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
    const QString a = g_dossier + "/mire-pq.mkv", b = g_dossier + "/mire-pq-b.mkv", c = g_dossier + "/mire-hlg.mkv";
    verifier(fabriquer(a, "pq", true) && fabriquer(b, "pq", true, 5) && fabriquer(c, "hlg", false), QStringLiteral("mires fabriquées"));

    if (const Lu l = relire(a, {5}); !l.choisies.empty())
        comparerMire("mire", l.choisies[0]); // la mesure elle-même est juste
    const hdr::Infos i = hdr::lire(a);
    verifier(i.genre == "pq" && i.bits == 10 && i.maxCll == 1000 && i.maxFall == 180 && i.mastering.endsWith(",50,10000000"),
             QStringLiteral("HDR10 reconnu : %1 bits, %2 / %3 nits, %4").arg(i.bits).arg(i.maxCll).arg(i.maxFall).arg(i.mastering));
    verifier(hdr::lire(c).genre == "hlg", QStringLiteral("HLG reconnu"));
    if (!Moteur::demarrer())
        return 1;
    int code = 0;
    {
        const bool h265 = exportation::hdrPossible("h265");
        std::printf("       H.265 10 bits sur ce PC : %s\n", h265 ? "oui" : "non (essais en AV1)");
        const QString v = h265 ? "h265" : "av1";
        {
            Moteur m;
            const InfosMedia im = m.analyser(a);
            verifier(im.lumiere == "pq" && im.bits == 10, QStringLiteral("MÉDIAS : pastille HDR10"));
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
                verifier(exportation::enHdr(logo, QStringLiteral("pq")).lumiere.isEmpty(), QStringLiteral("logo : pas de HDR"));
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
                verifier(l.images == IMAGES && l.format == AV_PIX_FMT_YUV420P, t.nom + QStringLiteral(" : sans HDR demandé, export 8 bits comme avant"));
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
            verifier(!m.controleHdr().possible() && m.controleHdr().bloque.size() == 1, QStringLiteral("titre : HDR refusé (%1)").arg(m.controleHdr().bloque.join(", ")));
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
            verifier(!m.controleHdr().possible(), QStringLiteral("HDR10 et HLG mélangés : refusé"));
        }
        for (Tache &t : g_taches) {
            t.p->waitForFinished(180000);
            const QString sortie = QString::fromUtf8(t.p->readAll());
            const bool ok = t.p->exitStatus() == QProcess::NormalExit && t.p->exitCode() == 0;
            verifier(ok, t.nom + QStringLiteral(" : exportation, %1 s").arg(temps.elapsed() / 1000) + (ok ? QString() : QStringLiteral(" : ") + sortie.right(400)));
            if (ok)
                t.apres(t);
        }
        g_taches.clear();
        code = g_erreurs ? 1 : 0;
    }
    Moteur::arreter();
    std::printf("\n%d erreur(s), %.0f s\n", g_erreurs, temps.elapsed() / 1000.0);
    return code;
}
