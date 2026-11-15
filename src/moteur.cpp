#include "moteur.h"

#include <Mlt.h>

#include <QFileInfo>
#include <QLocale>
#include <QSet>

#include <cmath>

namespace {

Mlt::Repository *g_depot = nullptr;

// Fichiers traités comme des images fixes (durée réglable sur la ligne de temps).
bool estImageFixe(const QString &chemin)
{
    static const QSet<QString> extensions = {"jpg", "jpeg", "png", "bmp", "tif", "tiff", "webp", "tga", "psd"};
    return extensions.contains(QFileInfo(chemin).suffix().toLower());
}

// Le fichier contient-il un flux vidéo ?
bool aUneVideo(Mlt::Producer &p)
{
    const int flux = p.get_int("meta.media.nb_streams");
    for (int i = 0; i < flux; ++i)
        if (qstrcmp(p.get(("meta.media." + QByteArray::number(i) + ".stream.type").constData()), "video") == 0)
            return true;
    return false;
}

constexpr int SECONDES_IMAGE = 5; // durée d'une image fixe posée sur la ligne de temps

void surImageMontree(mlt_properties, void *moteur, mlt_event_data donnees)
{
    static_cast<Moteur *>(moteur)->imageDeMlt(mlt_event_data_to_frame(donnees));
}

QImage imageDeTrame(Mlt::Frame &trame, int largeur, int hauteur)
{
    mlt_image_format format = mlt_image_rgba;
    int l = largeur, h = hauteur;
    const uint8_t *octets = trame.get_image(format, l, h);
    if (!octets || l <= 0 || h <= 0 || format != mlt_image_rgba)
        return {};
    return QImage(octets, l, h, l * 4, QImage::Format_RGBA8888).copy(); // copie : MLT garde ses octets
}

} // namespace

bool Moteur::demarrer()
{
    // Sous Windows, MLT cherche ses modules dans « lib\mlt » et ses données dans « share\mlt »
    // à côté du programme.
    g_depot = Mlt::Factory::init(nullptr);
    return g_depot != nullptr;
}

void Moteur::arreter()
{
    Mlt::Factory::close();
    g_depot = nullptr;
}

Moteur::Moteur(QObject *parent)
    : QObject(parent)
{
    // profil provisoire (1080p, 25 i/s) : remplacé par celui du premier clip vidéo
    m_profil = std::make_unique<Mlt::Profile>("atsc_1080p_25");
    m_tracteur = std::make_unique<Mlt::Tractor>(*m_profil);
    m_pisteV1 = std::make_unique<Mlt::Playlist>(*m_profil);
    m_pisteA1 = std::make_unique<Mlt::Playlist>(*m_profil);
    m_pisteA1->set("hide", 1); // piste son : son image n'est jamais montrée
    m_tracteur->set_track(*m_pisteV1, 0);
    m_tracteur->set_track(*m_pisteA1, 1);
    // le son de la piste A1 s'ajoute à celui de V1
    m_mixage = std::make_unique<Mlt::Transition>(*m_profil, "mix");
    if (m_mixage->is_valid()) {
        m_mixage->set("always_active", 1);
        m_mixage->set("sum", 1);
        m_tracteur->plant_transition(*m_mixage, 0, 1);
    }
}

Moteur::~Moteur()
{
    if (m_sortie) {
        m_ecoute.reset();
        m_sortie->stop();
    }
}

InfosMedia Moteur::analyser(const QString &chemin, QSize tailleVignette)
{
    InfosMedia infos;
    infos.chemin = chemin;
    infos.nom = QFileInfo(chemin).fileName();
    Mlt::Profile profil("atsc_1080p_25");
    Mlt::Producer p(profil, chemin.toUtf8().constData());
    if (!p.is_valid() || QString::fromUtf8(p.get("mlt_service")) == QLatin1String("color"))
        return infos;
    infos.valide = true;
    infos.duree = p.get_length();
    infos.largeur = p.get_int("meta.media.width");
    infos.hauteur = p.get_int("meta.media.height");
    const int num = p.get_int("meta.media.frame_rate_num"), den = p.get_int("meta.media.frame_rate_den");
    infos.ips = den > 0 ? double(num) / den : 0;
    const int flux = p.get_int("meta.media.nb_streams");
    for (int i = 0; i < flux; ++i) {
        const QByteArray cle = "meta.media." + QByteArray::number(i);
        const QString type = QString::fromUtf8(p.get(cle + ".stream.type"));
        const QString codec = QString::fromUtf8(p.get(cle + ".codec.name"));
        if (type == QLatin1String("video") && infos.codecVideo.isEmpty()) {
            infos.codecVideo = codec;
            infos.largeur = p.get_int(cle + ".codec.width");
            infos.hauteur = p.get_int(cle + ".codec.height");
            const double cadence = p.get_double(cle + ".stream.frame_rate");
            if (cadence > 0)
                infos.ips = cadence;
        }
        else if (type == QLatin1String("audio") && infos.codecAudio.isEmpty())
            infos.codecAudio = codec;
    }
    if (infos.codecVideo.isEmpty())
        infos.genre = QStringLiteral("son");
    else if (estImageFixe(chemin))
        infos.genre = QStringLiteral("image");
    else
        infos.genre = QStringLiteral("video");

    if (infos.genre != QLatin1String("son") && infos.largeur > 0 && infos.hauteur > 0) {
        // vignette : une image prise à 10 % du clip (au plus 2 s), aux proportions du fichier
        const int h = tailleVignette.height();
        const int l = std::max(16, int(std::lround(h * double(infos.largeur) / infos.hauteur)));
        profil.set_width(l - l % 2);
        profil.set_height(h - h % 2);
        profil.set_sample_aspect(1, 1);
        profil.set_display_aspect(l - l % 2, h - h % 2);
        const int ips = std::max(1, int(std::lround(infos.ips > 0 ? infos.ips : 25)));
        if (infos.genre == QLatin1String("video"))
            p.seek(std::min(infos.duree / 10, 2 * ips));
        std::unique_ptr<Mlt::Frame> trame(p.get_frame());
        if (trame && trame->is_valid()) {
            trame->set("rescale.interp", "bilinear");
            infos.vignette = imageDeTrame(*trame, profil.width(), profil.height());
        }
    }
    return infos;
}

bool Moteur::ajouterALaFin(const QString &chemin)
{
    const bool image = estImageFixe(chemin);
    auto p = std::make_unique<Mlt::Producer>(*m_profil, chemin.toUtf8().constData());
    if (!p->is_valid() || QString::fromUtf8(p->get("mlt_service")) == QLatin1String("color"))
        return false;

    if (!m_profilFixe) {
        // le premier clip décide de la taille et de la cadence du montage (comme les autres logiciels)
        if (!image && aUneVideo(*p)) {
            m_profil->from_producer(*p);
            m_profil->set_explicit(1);
        }
        m_profilFixe = true; // ne plus changer : la sortie est démarrée avec ce profil
    }

    int debut = -1, fin = -1;
    if (image) {
        const int n = std::max(1, int(std::lround(SECONDES_IMAGE * m_profil->fps())));
        p->set("length", n);
        p->set("out", n - 1);
        debut = 0;
        fin = n - 1;
    }
    m_tracteur->lock();
    m_pisteV1->append(*p, debut, fin);
    m_tracteur->unlock();
    m_tracteur->refresh();

    if (!m_sortie)
        demarrerSortie();
    else
        rafraichir();
    emit montageChange();
    return true;
}

QVector<ClipPose> Moteur::clipsV1() const
{
    QVector<ClipPose> clips;
    for (int i = 0; i < m_pisteV1->count(); ++i) {
        if (m_pisteV1->is_blank(i))
            continue;
        std::unique_ptr<Mlt::ClipInfo> info(m_pisteV1->clip_info(i));
        if (!info)
            continue;
        ClipPose c;
        c.nom = QFileInfo(QString::fromUtf8(info->resource)).fileName();
        c.debut = info->start;
        c.duree = info->frame_count;
        clips << c;
    }
    return clips;
}

int Moteur::duree() const
{
    return m_tracteur->get_length();
}

int Moteur::position() const
{
    return m_position;
}

double Moteur::ips() const
{
    return m_profil->fps();
}

QString Moteur::descriptionProfil() const
{
    return QStringLiteral("%1 × %2 · %3 i/s")
        .arg(m_profil->width())
        .arg(m_profil->height())
        .arg(QLocale().toString(m_profil->fps(), 'g', 4));
}

double Moteur::rapportAffichage() const
{
    const double r = m_profil->dar();
    return r > 0 ? r : 16.0 / 9.0;
}

bool Moteur::enLecture() const
{
    return m_sortie && m_tracteur->get_speed() != 0.0;
}

void Moteur::lire()
{
    if (!m_sortie || duree() <= 0)
        return;
    if (m_position >= duree() - 1)
        allerA(0); // relire depuis le début
    m_tracteur->set_speed(1);
    m_sortie->purge();
    m_sortie->set("refresh", 1);
    emit lectureChangee(true);
}

void Moteur::pause()
{
    if (!m_sortie)
        return;
    m_tracteur->set_speed(0);
    m_sortie->purge();
    m_tracteur->seek(m_position);
    m_sortie->set("refresh", 1);
    emit lectureChangee(false);
}

void Moteur::lireOuPause()
{
    enLecture() ? pause() : lire();
}

void Moteur::allerA(int image)
{
    if (!m_sortie)
        return;
    m_position = std::clamp(image, 0, std::max(0, duree() - 1));
    m_tracteur->seek(m_position);
    rafraichir();
}

void Moteur::avancer(int images)
{
    if (enLecture())
        pause();
    allerA(m_position + images);
}

void Moteur::imageDeMlt(void *trame)
{
    Mlt::Frame f(static_cast<mlt_frame>(trame));
    const int pos = f.get_position();
    QImage image = imageDeTrame(f, m_profil->width(), m_profil->height());
    if (image.isNull())
        return;
    if (enLecture()) {
        m_position = pos;
        if (pos >= duree() - 1)
            QMetaObject::invokeMethod(this, &Moteur::pause, Qt::QueuedConnection); // fin du montage
    }
    emit imagePrete(image, pos);
}

void Moteur::demarrerSortie()
{
    // sortie son + images : RtAudio (comme Shotcut sous Windows), SDL2 en secours
    m_sortie = std::make_unique<Mlt::Consumer>(*m_profil, "rtaudio");
    if (!m_sortie->is_valid())
        m_sortie = std::make_unique<Mlt::Consumer>(*m_profil, "sdl2_audio");
    m_sortie->set("mlt_image_format", "rgba");
    m_sortie->set("real_time", 1);         // sauter des images plutôt que ralentir
    m_sortie->set("terminate_on_pause", 0);
    m_sortie->set("rescale", "bilinear");
    m_sortie->set("channels", 2);
    m_sortie->set("frequency", 48000);
    m_sortie->connect(*m_tracteur);
    m_ecoute.reset(m_sortie->listen("consumer-frame-show", this, reinterpret_cast<mlt_listener>(surImageMontree)));
    m_tracteur->set_speed(0);
    m_tracteur->seek(0);
    m_sortie->start();
}

void Moteur::rafraichir()
{
    if (!m_sortie)
        return;
    m_sortie->purge();
    m_sortie->set("refresh", 1);
}
