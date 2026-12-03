#include "infos_fichier.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>

#include <cmath>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/display.h>
#include <libavutil/pixdesc.h>
}

namespace infosfichier {

namespace {
QString tr(const char *t, const char *d = nullptr, int n = -1)
{
    return QCoreApplication::translate("infos_fichier", t, d, n);
}

QString nombre(double x, int decimales)
{
    QString t = QLocale().toString(x, 'f', decimales);
    if (decimales > 0 && t.contains(QLocale().decimalPoint())) { // 25,000 -> 25 ; 29,970 -> 29,97
        while (t.endsWith(QLatin1Char('0')))
            t.chop(1);
        if (t.endsWith(QLocale().decimalPoint()))
            t.chop(QLocale().decimalPoint().size());
    }
    return t;
}

QString duree(double s)
{
    if (s < 0)
        return {};
    const qint64 ms = qRound64(s * 1000);
    return QStringLiteral("%1:%2:%3.%4")
        .arg(ms / 3600000)
        .arg(ms / 60000 % 60, 2, 10, QLatin1Char('0'))
        .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'))
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}

QString debit(qint64 b)
{
    if (b <= 0)
        return {};
    return b >= 10000000 ? tr("%1 Mb/s").arg(nombre(b / 1e6, 1)) : tr("%1 kb/s").arg(nombre(b / 1e3, 0));
}

QString taille(qint64 o)
{
    const QString octets = tr("%1 octets").arg(QLocale().toString(o));
    if (o >= 1024LL * 1024 * 1024)
        return tr("%1 Go").arg(nombre(o / 1073741824.0, 2)) + QStringLiteral(" (") + octets + QLatin1Char(')');
    if (o >= 1024 * 1024)
        return tr("%1 Mo").arg(nombre(o / 1048576.0, 1)) + QStringLiteral(" (") + octets + QLatin1Char(')');
    if (o >= 1024)
        return tr("%1 Ko").arg(nombre(o / 1024.0, 0)) + QStringLiteral(" (") + octets + QLatin1Char(')');
    return octets;
}

QString etiquette(AVDictionary *d, const char *cle)
{
    const AVDictionaryEntry *e = av_dict_get(d, cle, nullptr, 0);
    return e ? QString::fromUtf8(e->value).trimmed() : QString();
}

QString codec(const AVCodecParameters *p)
{
    const AVCodecDescriptor *d = avcodec_descriptor_get(p->codec_id);
    if (!d)
        return tr("inconnu");
    QString t = QString::fromUtf8(d->long_name ? d->long_name : d->name);
    if (d->long_name && QString::fromUtf8(d->name).compare(t, Qt::CaseInsensitive) != 0)
        t += QStringLiteral(" (%1)").arg(QString::fromUtf8(d->name));
    return t;
}

QString fraction(AVRational r)
{
    return r.num > 0 && r.den > 0 ? nombre(av_q2d(r), 3) : QString();
}

void ajouter(Partie &p, const QString &nom, const QString &valeur)
{
    if (!valeur.isEmpty())
        p.lignes << qMakePair(nom, valeur);
}

// titre, langue, piste par défaut / forcée, communs à toutes les pistes
void communs(Partie &p, const AVStream *s)
{
    ajouter(p, tr("Titre"), etiquette(s->metadata, "title"));
    const QString langue = etiquette(s->metadata, "language");
    if (!langue.isEmpty() && langue != QLatin1String("und")) {
        const QLocale l(langue);
        const QString nom = l.language() != QLocale::C ? QLocale::languageToString(l.language()) : QString();
        ajouter(p, tr("Langue"), nom.isEmpty() ? langue : QStringLiteral("%1 (%2)").arg(nom, langue));
    }
    QStringList d;
    if (s->disposition & AV_DISPOSITION_DEFAULT)
        d << tr("par défaut");
    if (s->disposition & AV_DISPOSITION_FORCED)
        d << tr("forcée");
    if (s->disposition & AV_DISPOSITION_HEARING_IMPAIRED)
        d << tr("pour malentendants");
    if (s->disposition & AV_DISPOSITION_COMMENT)
        d << tr("commentaire");
    ajouter(p, tr("Piste"), d.join(QStringLiteral(", ")));
}

qint64 debitFlux(const AVStream *s)
{
    if (s->codecpar->bit_rate > 0)
        return s->codecpar->bit_rate;
    return etiquette(s->metadata, "BPS").toLongLong(); // MKV
}

Partie video(const AVStream *s, int rang)
{
    const AVCodecParameters *c = s->codecpar;
    Partie p{rang > 1 ? tr("Vidéo %1").arg(rang) : tr("Vidéo"), {}};
    ajouter(p, tr("Codec"), codec(c));
    if (const char *pr = avcodec_profile_name(c->codec_id, c->profile))
        ajouter(p, tr("Profil"), QString::fromUtf8(pr));
    if (c->level > 0) {
        const bool hevc = c->codec_id == AV_CODEC_ID_HEVC;
        const bool h264 = c->codec_id == AV_CODEC_ID_H264;
        ajouter(p, tr("Niveau"), hevc ? nombre(c->level / 30.0, 1) : h264 ? nombre(c->level / 10.0, 1) : QString::number(c->level));
    }
    if (c->width > 0 && c->height > 0) {
        ajouter(p, tr("Taille de l'image"), QStringLiteral("%1 × %2").arg(c->width).arg(c->height));
        AVRational sar = c->sample_aspect_ratio.num > 0 ? c->sample_aspect_ratio : AVRational{1, 1};
        int n = 0, d = 0;
        av_reduce(&n, &d, qint64(c->width) * sar.num, qint64(c->height) * sar.den, 1024 * 1024);
        QString dar = QStringLiteral("%1:%2 (%3)").arg(n).arg(d).arg(nombre(double(n) / d, 3));
        if (sar.num != sar.den)
            dar += QLatin1Char(' ') + tr("— pixels non carrés %1:%2").arg(sar.num).arg(sar.den);
        ajouter(p, tr("Format d'image"), dar);
    }
    if (s->disposition & AV_DISPOSITION_ATTACHED_PIC) {
        ajouter(p, tr("Genre"), tr("image de couverture"));
    } else {
        const QString moyen = fraction(s->avg_frame_rate), reel = fraction(s->r_frame_rate);
        if (!moyen.isEmpty() || !reel.isEmpty()) {
            QString t = tr("%1 images/s").arg(moyen.isEmpty() ? reel : moyen);
            if (!moyen.isEmpty() && !reel.isEmpty() && moyen != reel)
                t += QLatin1Char(' ') + tr("(variable, jusqu'à %1)").arg(reel);
            ajouter(p, tr("Images par seconde"), t);
        }
        if (s->nb_frames > 0)
            ajouter(p, tr("Nombre d'images"), QLocale().toString(qint64(s->nb_frames)));
    }
    ajouter(p, tr("Débit"), debit(debitFlux(s)));
    const auto fmt = AVPixelFormat(c->format);
    if (const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(fmt)) {
        ajouter(p, tr("Format des pixels"), QString::fromUtf8(d->name));
        const int bits = c->bits_per_raw_sample > 0 ? c->bits_per_raw_sample : d->comp[0].depth;
        ajouter(p, tr("Profondeur"), tr("%1 bits").arg(bits));
        if (!(d->flags & AV_PIX_FMT_FLAG_RGB) && d->nb_components >= 3)
            ajouter(p, tr("Échantillonnage des couleurs"), d->log2_chroma_w == 1 ? (d->log2_chroma_h == 1 ? QStringLiteral("4:2:0") : QStringLiteral("4:2:2"))
                                                               : d->log2_chroma_w == 2 ? QStringLiteral("4:1:1") : QStringLiteral("4:4:4"));
        const bool alpha = (d->flags & AV_PIX_FMT_FLAG_ALPHA) || etiquette(s->metadata, "alpha_mode") == QLatin1String("1");
        ajouter(p, tr("Transparence"), alpha ? tr("oui") : tr("non"));
    } else if (etiquette(s->metadata, "alpha_mode") == QLatin1String("1")) {
        ajouter(p, tr("Transparence"), tr("oui"));
    }
    if (c->color_range != AVCOL_RANGE_UNSPECIFIED)
        ajouter(p, tr("Plage"), c->color_range == AVCOL_RANGE_JPEG ? tr("complète (0-255)") : tr("limitée (16-235)"));
    if (c->color_primaries != AVCOL_PRI_UNSPECIFIED)
        ajouter(p, tr("Couleurs primaires"), QString::fromUtf8(av_color_primaries_name(c->color_primaries)));
    if (c->color_trc != AVCOL_TRC_UNSPECIFIED) {
        QString t = QString::fromUtf8(av_color_transfer_name(c->color_trc));
        if (c->color_trc == AVCOL_TRC_SMPTE2084)
            t += QStringLiteral(" — HDR10 (PQ)");
        else if (c->color_trc == AVCOL_TRC_ARIB_STD_B67)
            t += QStringLiteral(" — HDR (HLG)");
        ajouter(p, tr("Courbe de transfert"), t);
    }
    if (c->color_space != AVCOL_SPC_UNSPECIFIED)
        ajouter(p, tr("Matrice des couleurs"), QString::fromUtf8(av_color_space_name(c->color_space)));
    if (c->field_order == AV_FIELD_PROGRESSIVE)
        ajouter(p, tr("Balayage"), tr("progressif"));
    else if (c->field_order != AV_FIELD_UNKNOWN)
        ajouter(p, tr("Balayage"), c->field_order == AV_FIELD_TT || c->field_order == AV_FIELD_TB ? tr("entrelacé, trame haute d'abord")
                                                                                                : tr("entrelacé, trame basse d'abord"));
    if (const AVPacketSideData *sd = av_packet_side_data_get(c->coded_side_data, c->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX)) {
        const double r = av_display_rotation_get(reinterpret_cast<const int32_t *>(sd->data));
        if (!std::isnan(r) && std::abs(r) > 0.5)
            ajouter(p, tr("Rotation"), tr("%1°").arg(nombre(std::fmod(360 - r, 360), 0)));
    }
    communs(p, s);
    return p;
}

Partie son(const AVStream *s, int rang)
{
    const AVCodecParameters *c = s->codecpar;
    Partie p{rang > 1 ? tr("Son %1").arg(rang) : tr("Son"), {}};
    ajouter(p, tr("Codec"), codec(c));
    if (const char *pr = avcodec_profile_name(c->codec_id, c->profile))
        ajouter(p, tr("Profil"), QString::fromUtf8(pr));
    const int n = c->ch_layout.nb_channels;
    if (n > 0) {
        char nom[128] = {};
        av_channel_layout_describe(&c->ch_layout, nom, sizeof nom);
        const QString genre = n == 1 ? tr("mono") : n == 2 ? tr("stéréo") : QString::fromUtf8(nom);
        ajouter(p, tr("Canaux"), QStringLiteral("%1 (%2)").arg(n).arg(genre));
    }
    if (c->sample_rate > 0)
        ajouter(p, tr("Fréquence"), tr("%1 kHz").arg(nombre(c->sample_rate / 1000.0, 3)));
    const int bits = c->bits_per_raw_sample > 0 ? c->bits_per_raw_sample : c->bits_per_coded_sample;
    if (bits > 0)
        ajouter(p, tr("Profondeur"), tr("%1 bits").arg(bits));
    if (const char *f = av_get_sample_fmt_name(AVSampleFormat(c->format)))
        ajouter(p, tr("Format des échantillons"), QString::fromUtf8(f));
    ajouter(p, tr("Débit"), debit(debitFlux(s)));
    if (s->duration > 0)
        ajouter(p, tr("Durée"), duree(s->duration * av_q2d(s->time_base)));
    communs(p, s);
    return p;
}

Partie autre(const AVStream *s, const QString &titre)
{
    Partie p{titre, {}};
    ajouter(p, tr("Codec"), codec(s->codecpar));
    ajouter(p, tr("Nom du fichier"), etiquette(s->metadata, "filename"));
    communs(p, s);
    return p;
}
} // namespace

QVector<Partie> lire(const QString &chemin, QString *erreur)
{
    QVector<Partie> l;
    const QFileInfo fi(chemin);
    Partie g{tr("Général"), {}};
    ajouter(g, tr("Fichier"), fi.fileName());
    ajouter(g, tr("Dossier"), QDir::toNativeSeparators(fi.absolutePath()));
    if (!fi.exists()) {
        if (erreur)
            *erreur = tr("Fichier introuvable.");
        l << g;
        return l;
    }
    ajouter(g, tr("Taille"), taille(fi.size()));
    ajouter(g, tr("Modifié le"), QLocale().toString(fi.lastModified(), QLocale::ShortFormat));
    AVFormatContext *f = nullptr;
    if (avformat_open_input(&f, chemin.toUtf8().constData(), nullptr, nullptr) < 0) {
        if (erreur)
            *erreur = tr("Ce fichier ne peut pas être lu (format inconnu ou fichier abîmé).");
        l << g;
        return l;
    }
    avformat_find_stream_info(f, nullptr);
    QString format = QString::fromUtf8(f->iformat->long_name ? f->iformat->long_name : f->iformat->name);
    format += QStringLiteral(" (%1)").arg(QString::fromUtf8(f->iformat->name));
    ajouter(g, tr("Format"), format);
    if (const QString marque = etiquette(f->metadata, "major_brand"); !marque.isEmpty())
        ajouter(g, tr("Marque du format"), marque);
    if (f->duration > 0)
        ajouter(g, tr("Durée"), duree(f->duration / double(AV_TIME_BASE)));
    ajouter(g, tr("Débit total"), debit(f->bit_rate));
    const QString cree = etiquette(f->metadata, "creation_time");
    if (!cree.isEmpty()) {
        const QDateTime d = QDateTime::fromString(cree, Qt::ISODateWithMs);
        ajouter(g, tr("Créé le"), d.isValid() ? QLocale().toString(d.toLocalTime(), QLocale::ShortFormat) : cree);
    }
    const struct {
        const char *cle;
        QString nom;
    } etiquettes[] = {{"title", tr("Titre")},
                      {"artist", tr("Artiste")},
                      {"album", tr("Album")},
                      {"date", tr("Date")},
                      {"genre", tr("Genre musical")},
                      {"comment", tr("Commentaire")},
                      {"copyright", tr("Droits")},
                      {"com.apple.quicktime.make", tr("Appareil (marque)")},
                      {"com.apple.quicktime.model", tr("Appareil (modèle)")},
                      {"com.android.manufacturer", tr("Appareil (marque)")},
                      {"com.android.model", tr("Appareil (modèle)")},
                      {"location", tr("Lieu (GPS)")},
                      {"com.apple.quicktime.location.ISO6709", tr("Lieu (GPS)")},
                      {"encoder", tr("Créé avec")},
                      {"com.apple.quicktime.software", tr("Créé avec")}};
    for (const auto &e : etiquettes) {
        const QString v = etiquette(f->metadata, e.cle), nom = e.nom;
        bool deja = false;
        for (const auto &x : std::as_const(g.lignes))
            deja = deja || x.first == nom;
        if (!deja)
            ajouter(g, nom, v);
    }
    int nv = 0, ns = 0, nt = 0, nvTotal = 0, nsTotal = 0, ntTotal = 0;
    for (unsigned i = 0; i < f->nb_streams; ++i) {
        const AVMediaType t = f->streams[i]->codecpar->codec_type;
        nvTotal += t == AVMEDIA_TYPE_VIDEO;
        nsTotal += t == AVMEDIA_TYPE_AUDIO;
        ntTotal += t == AVMEDIA_TYPE_SUBTITLE;
    }
    QStringList pistes;
    if (nvTotal)
        pistes << (nvTotal == 1 ? tr("1 vidéo") : tr("%1 vidéos").arg(nvTotal));
    if (nsTotal)
        pistes << (nsTotal == 1 ? tr("1 son") : tr("%1 sons").arg(nsTotal));
    if (ntTotal)
        pistes << (ntTotal == 1 ? tr("1 sous-titre") : tr("%1 sous-titres").arg(ntTotal));
    ajouter(g, tr("Pistes"), pistes.join(QStringLiteral(", ")));
    l << g;
    for (unsigned i = 0; i < f->nb_streams; ++i) {
        const AVStream *s = f->streams[i];
        switch (s->codecpar->codec_type) {
        case AVMEDIA_TYPE_VIDEO:
            l << video(s, nvTotal > 1 ? ++nv : 1);
            break;
        case AVMEDIA_TYPE_AUDIO:
            l << son(s, nsTotal > 1 ? ++ns : 1);
            break;
        case AVMEDIA_TYPE_SUBTITLE:
            l << autre(s, ntTotal > 1 ? tr("Sous-titres %1").arg(++nt) : tr("Sous-titres"));
            break;
        case AVMEDIA_TYPE_ATTACHMENT:
            l << autre(s, tr("Pièce jointe"));
            break;
        default:
            l << autre(s, tr("Données"));
            break;
        }
    }
    if (f->nb_chapters > 0) {
        Partie c{tr("Chapitres"), {}};
        for (unsigned i = 0; i < f->nb_chapters; ++i) {
            const AVChapter *ch = f->chapters[i];
            const QString titre = etiquette(ch->metadata, "title");
            c.lignes << qMakePair(duree(ch->start * av_q2d(ch->time_base)),
                                  titre.isEmpty() ? tr("Chapitre %1").arg(i + 1) : titre);
        }
        l << c;
    }
    avformat_close_input(&f);
    return l;
}

QString enTexte(const QVector<Partie> &parties)
{
    int large = 0;
    for (const Partie &p : parties)
        for (const auto &x : p.lignes)
            large = std::max(large, int(x.first.size()));
    QString t;
    for (const Partie &p : parties) {
        if (!t.isEmpty())
            t += QLatin1Char('\n');
        t += p.titre + QLatin1Char('\n');
        for (const auto &x : p.lignes)
            t += x.first.leftJustified(large + 2) + QStringLiteral(": ") + x.second + QLatin1Char('\n');
    }
    return t;
}

} // namespace infosfichier
