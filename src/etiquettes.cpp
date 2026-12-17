#include "etiquettes.h"

#include "journal_bord.h"
#include "titres.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

extern "C" {
#include <libavformat/avformat.h>
}

namespace etiquettes {

namespace {

QString tr(const char *s)
{
    return QCoreApplication::translate("etiquettes", s);
}

QString valeur(const AVDictionary *d, const char *cle)
{
    const AVDictionaryEntry *e = av_dict_get(d, cle, nullptr, 0); // majuscules ou non
    return e ? QString::fromUtf8(e->value).trimmed() : QString();
}

QString anneeDe(const QString &date)
{
    static const QRegularExpression re(QStringLiteral("(?:19|20)\\d\\d"));
    return re.match(date).captured(0);
}

QString message(int code)
{
    char t[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, t, sizeof t);
    return QString::fromUtf8(t);
}

bool dansLeFlux(const char *format)
{
    const QString f = QString::fromLatin1(format);
    return f == QLatin1String("ogg") || f == QLatin1String("opus") || f == QLatin1String("oga");
}

} // namespace

QJsonObject Infos::json() const
{
    return {{"artiste", artiste}, {"titre", titre}, {"annee", annee}};
}

Infos Infos::depuis(const QJsonObject &o)
{
    return {o["artiste"].toString(), o["titre"].toString(), o["annee"].toString()};
}

Infos lire(const QString &fichier)
{
    Infos r;
    AVFormatContext *f = nullptr;
    if (avformat_open_input(&f, fichier.toUtf8().constData(), nullptr, nullptr) < 0)
        return r;
    // Ogg / Opus : rangées avec le son, pas avec le fichier
    const AVDictionary *d = dansLeFlux(f->iformat->name) && f->nb_streams ? f->streams[0]->metadata : f->metadata;
    r.artiste = valeur(d, "artist");
    r.titre = valeur(d, "title");
    r.annee = anneeDe(valeur(d, "date"));
    if (r.annee.isEmpty())
        r.annee = anneeDe(valeur(d, "year"));
    avformat_close_input(&f);
    return r;
}

Infos proposer(const QString &fichier)
{
    if (fichier.isEmpty())
        return {};
    const Infos dedans = lire(fichier);
    Infos nom;
    titres::lireNomClip(QFileInfo(fichier).completeBaseName(), nom.artiste, nom.titre, nom.annee);
    // artiste et titre écrits dans le fichier : ce sont les bons. Sinon son nom d'abord : un titre seul est souvent
    // celui d'une page Internet (« Artiste - Titre (Official Video) »)
    const bool complet = !dedans.artiste.isEmpty() && !dedans.titre.isEmpty();
    const Infos &a = complet ? dedans : nom, &b = complet ? nom : dedans;
    auto choisir = [](const QString &x, const QString &y) { return x.isEmpty() ? y : x; };
    return {choisir(a.artiste, b.artiste), choisir(a.titre, b.titre), choisir(a.annee, b.annee)};
}

QStringList proprietes(const Infos &i)
{
    QStringList p;
    auto ajouter = [&](const char *cle, const QString &v) {
        if (!v.trimmed().isEmpty())
            p << QStringLiteral("meta.attr.%1.markup=%2").arg(QString::fromLatin1(cle), v.simplified());
    };
    ajouter("artist", i.artiste);
    ajouter("title", i.titre);
    ajouter("date", i.annee);
    return p;
}

bool formatPossible(const QString &format)
{
    return !QStringList{"gif", "png", "ac3", "eac3", "dts"}.contains(format);
}

bool possible(const QString &fichier)
{
    static const QStringList ext = {"mp4", "m4v", "mov", "mkv", "webm", "avi", "m4a", "mp3", "flac", "opus", "ogg", "mka"};
    return ext.contains(QFileInfo(fichier).suffix().toLower());
}

bool copier(const QString &source, const QString &sortie, const Infos &infos, QString &erreur,
            const std::function<bool(double)> &avance)
{
    AVFormatContext *e = nullptr, *s = nullptr;
    AVPacket *p = av_packet_alloc();
    AVDictionary *options = nullptr;
    const QString partiel = QFileInfo(sortie).absolutePath() + QLatin1String("/~") + QFileInfo(sortie).fileName();
    bool entete = false, ok = false, arret = false;
    int c = 0;
    do {
        if ((c = avformat_open_input(&e, source.toUtf8().constData(), nullptr, nullptr)) < 0
            || (c = avformat_find_stream_info(e, nullptr)) < 0)
            break;
        if ((c = avformat_alloc_output_context2(&s, nullptr, nullptr, partiel.toUtf8().constData())) < 0 || !s)
            break;
        s->strict_std_compliance = FF_COMPLIANCE_EXPERIMENTAL; // codecs rares déjà acceptés dans le fichier d'origine
        av_dict_copy(&s->metadata, e->metadata, 0);
        for (const char *inutile : {"encoder", "major_brand", "minor_version", "compatible_brands"})
            av_dict_set(&s->metadata, inutile, nullptr, 0);
        auto ecrire = [&](const char *cle, const QString &v) {
            while (av_dict_get(s->metadata, cle, nullptr, 0)) // aussi « ARTIST », déjà là en majuscules
                av_dict_set(&s->metadata, cle, nullptr, 0);
            if (!v.trimmed().isEmpty())
                av_dict_set(&s->metadata, cle, v.simplified().toUtf8().constData(), 0);
        };
        ecrire("artist", infos.artiste);
        ecrire("title", infos.titre);
        ecrire("date", infos.annee);
        std::vector<int> vers(e->nb_streams, -1);
        for (unsigned i = 0; i < e->nb_streams && c >= 0; ++i) {
            const AVStream *a = e->streams[i];
            const AVMediaType t = a->codecpar->codec_type;
            if (t != AVMEDIA_TYPE_VIDEO && t != AVMEDIA_TYPE_AUDIO && t != AVMEDIA_TYPE_SUBTITLE && t != AVMEDIA_TYPE_ATTACHMENT)
                continue;
            AVStream *b = avformat_new_stream(s, nullptr);
            if (!b || (c = avcodec_parameters_copy(b->codecpar, a->codecpar)) < 0)
                break;
            const unsigned marque = b->codecpar->codec_tag;
            if (marque && s->oformat->codec_tag && av_codec_get_id(s->oformat->codec_tag, marque) != b->codecpar->codec_id)
                b->codecpar->codec_tag = 0;
            b->time_base = a->time_base;
            b->avg_frame_rate = a->avg_frame_rate;
            b->r_frame_rate = a->r_frame_rate;
            b->sample_aspect_ratio = a->sample_aspect_ratio;
            b->disposition = a->disposition;
            av_dict_copy(&b->metadata, a->metadata, 0);
            if (dansLeFlux(s->oformat->name)) // les nouvelles y sont recopiées à l'écriture, sans remplacer les anciennes
                for (const char *cle : {"artist", "title", "date", "year"})
                    while (av_dict_get(b->metadata, cle, nullptr, 0))
                        av_dict_set(&b->metadata, cle, nullptr, 0);
            vers[i] = b->index;
        }
        if (c < 0)
            break;
        if (e->nb_chapters > 0) { // libérés avec la sortie
            s->chapters = static_cast<AVChapter **>(av_calloc(e->nb_chapters, sizeof(AVChapter *)));
            for (unsigned i = 0; s->chapters && i < e->nb_chapters; ++i) {
                auto *ch = static_cast<AVChapter *>(av_mallocz(sizeof(AVChapter)));
                if (!ch)
                    break;
                ch->id = e->chapters[i]->id;
                ch->time_base = e->chapters[i]->time_base;
                ch->start = e->chapters[i]->start;
                ch->end = e->chapters[i]->end;
                av_dict_copy(&ch->metadata, e->chapters[i]->metadata, 0);
                s->chapters[s->nb_chapters++] = ch;
            }
        }
        if ((c = avio_open(&s->pb, partiel.toUtf8().constData(), AVIO_FLAG_WRITE)) < 0)
            break;
        const QString suffixe = QFileInfo(sortie).suffix().toLower();
        if (suffixe == QLatin1String("mp4") || suffixe == QLatin1String("m4v") || suffixe == QLatin1String("m4a"))
            av_dict_set(&options, "movflags", "+faststart", 0);
        if ((c = avformat_write_header(s, &options)) < 0)
            break;
        entete = true;
        const double total = double(std::max<int64_t>(1, e->pb ? avio_size(e->pb) : 1));
        QElapsedTimer t;
        t.start();
        while ((c = av_read_frame(e, p)) >= 0) {
            const int n = p->stream_index < int(vers.size()) ? vers[size_t(p->stream_index)] : -1;
            if (n < 0) {
                av_packet_unref(p);
                continue;
            }
            av_packet_rescale_ts(p, e->streams[p->stream_index]->time_base, s->streams[n]->time_base);
            p->stream_index = n;
            p->pos = -1;
            if ((c = av_interleaved_write_frame(s, p)) < 0)
                break;
            if (avance && t.elapsed() > 80) {
                t.restart();
                if (!avance(std::min(1.0, avio_tell(e->pb) / total))) {
                    arret = true;
                    break;
                }
            }
        }
        if (arret || (c < 0 && c != AVERROR_EOF))
            break;
        entete = false;
        if ((c = av_write_trailer(s)) < 0)
            break;
        ok = true;
    } while (false);
    if (entete)
        av_write_trailer(s);
    av_dict_free(&options);
    av_packet_free(&p);
    if (s) {
        if (s->pb)
            avio_closep(&s->pb);
        avformat_free_context(s);
    }
    avformat_close_input(&e);
    if (ok) {
        QFile::remove(sortie);
        if (!QFile::rename(partiel, sortie)) {
            erreur = tr("Impossible d'écrire le fichier.");
            ok = false;
        }
    } else if (!arret) {
        erreur = c < 0 ? message(c) : tr("Impossible d'écrire le fichier.");
    }
    if (!ok)
        QFile::remove(partiel);
    return ok;
}

} // namespace etiquettes

DialogueEtiquettes::DialogueEtiquettes(const QString &fichier, QWidget *parent)
    : QDialog(parent)
    , m_fichier(fichier)
{
    setWindowTitle(tr("Artiste, titre et année"));
    auto *v = new QVBoxLayout(this);
    auto *nom = new QLabel(QFileInfo(fichier).fileName(), this);
    nom->setWordWrap(true);
    v->addWidget(nom);
    auto *f = new QFormLayout;
    m_artiste = new QLineEdit(this);
    m_titre = new QLineEdit(this);
    m_annee = new QLineEdit(this);
    m_annee->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\d{0,4}")), m_annee));
    m_annee->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("00000000")));
    f->addRow(tr("Artiste"), m_artiste);
    f->addRow(tr("Titre"), m_titre);
    f->addRow(tr("Année"), m_annee);
    v->addLayout(f);
    const etiquettes::Infos i = etiquettes::proposer(fichier);
    m_artiste->setText(i.artiste);
    m_titre->setText(i.titre);
    m_annee->setText(i.annee);
    auto *note = new QLabel(tr("Une copie de la vidéo est faite avec ces informations, sans refaire l'image ni le son. "
                               "L'original n'est pas modifié. Une case vide n'est pas écrite."), this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    v->addWidget(note);
    v->addStretch(1);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    auto *faire = b->addButton(tr("Enregistrer une copie…"), QDialogButtonBox::AcceptRole);
    faire->setDefault(true);
    connect(b, &QDialogButtonBox::accepted, this, &DialogueEtiquettes::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(b);
    resize(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 42, sizeHint().height());
}

void DialogueEtiquettes::accept()
{
    const QFileInfo fi(m_fichier);
    const QString ext = fi.suffix();
    const QString sortie = QFileDialog::getSaveFileName(
        this, tr("Enregistrer une copie"), fi.absoluteDir().filePath(tr("%1 - infos").arg(fi.completeBaseName()) + QLatin1Char('.') + ext),
        tr("Même format (*.%1)").arg(ext));
    if (sortie.isEmpty())
        return;
    if (QFileInfo(sortie) == fi) {
        QMessageBox::information(this, windowTitle(), tr("Choisissez un autre nom : l'original n'est pas modifié."));
        return;
    }
    if (QFileInfo(sortie).suffix().compare(ext, Qt::CaseInsensitive) != 0) {
        QMessageBox::information(this, windowTitle(), tr("La copie garde le même format : .%1").arg(ext));
        return;
    }
    QProgressDialog p(tr("Copie de la vidéo…"), tr("Annuler"), 0, 1000, this);
    p.setWindowModality(Qt::WindowModal);
    p.setMinimumDuration(400);
    QString erreur;
    const bool ok = etiquettes::copier(m_fichier, sortie, {m_artiste->text(), m_titre->text(), m_annee->text()}, erreur, [&](double x) {
        p.setValue(std::min(999, int(x * 1000)));
        QCoreApplication::processEvents();
        return !p.wasCanceled();
    });
    p.reset();
    if (!ok) {
        if (!erreur.isEmpty()) {
            jb::ecrire(jb::Partie::Medias, jb::Niveau::Erreur, "artiste, titre, année : copie impossible (%s)", qUtf8Printable(erreur));
            QMessageBox::warning(this, windowTitle(), tr("La copie n'a pas pu être faite :\n%1").arg(erreur));
        }
        return;
    }
    QMessageBox::information(this, windowTitle(), tr("Copie enregistrée :\n%1").arg(QDir::toNativeSeparators(sortie)));
    QDialog::accept();
}
