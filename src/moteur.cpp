#include "moteur.h"

#include <Mlt.h>

#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QSet>

#include <algorithm>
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
    // fond noir sous la piste V1 : les espaces vides du montage sont noirs (sans lui, MLT les montre en blanc)
    m_noir = std::make_unique<Mlt::Producer>(*m_profil, "color:#ff000000");
    m_noir->set("length", 24 * 3600 * 60);
    m_noir->set("out", 24 * 3600 * 60 - 1);
    m_fond = std::make_unique<Mlt::Playlist>(*m_profil);
    m_fond->set("hide", 2); // son du fond : jamais entendu
    m_pisteV1 = std::make_unique<Mlt::Playlist>(*m_profil);
    m_pisteA1 = std::make_unique<Mlt::Playlist>(*m_profil);
    m_pisteA1->set("hide", 1); // piste son : son image n'est jamais montrée
    m_tracteur->set_track(*m_fond, 0);
    m_tracteur->set_track(*m_pisteV1, 1);
    m_tracteur->set_track(*m_pisteA1, 2);
    // le son de la piste A1 s'ajoute à celui de V1
    m_mixage = std::make_unique<Mlt::Transition>(*m_profil, "mix");
    if (m_mixage->is_valid()) {
        m_mixage->set("always_active", 1);
        m_mixage->set("sum", 1);
        m_tracteur->plant_transition(*m_mixage, 1, 2);
    }
    m_historique << Etat{{}, QString()}; // état de départ : montage vide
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

int Moteur::ajouterALaFin(const QString &chemin)
{
    const bool image = estImageFixe(chemin);
    auto p = std::make_shared<Mlt::Producer>(*m_profil, chemin.toUtf8().constData());
    if (!p->is_valid() || QString::fromUtf8(p->get("mlt_service")) == QLatin1String("color"))
        return 0;

    if (!m_profilFixe) {
        // le premier clip décide de la taille et de la cadence du montage (comme les autres logiciels)
        if (!image && aUneVideo(*p)) {
            m_profil->from_producer(*p);
            m_profil->set_explicit(1);
        }
        m_profilFixe = true; // ne plus changer : la sortie est démarrée avec ce profil
    }

    Clip c;
    c.id = m_prochainId++;
    c.source = p;
    c.nom = QFileInfo(chemin).fileName();
    c.debut = m_clips.isEmpty() ? 0 : m_clips.last().fin();
    if (image) {
        // une image fixe peut durer jusqu'à une heure ; 5 secondes au départ
        const int ips = std::max(1, int(std::lround(m_profil->fps())));
        c.dureeSource = 3600 * ips;
        p->set("length", c.dureeSource);
        c.sortie = SECONDES_IMAGE * ips - 1;
    } else {
        c.dureeSource = std::max(1, p->get_length());
        c.sortie = c.dureeSource - 1;
    }
    m_clips << c;
    memoriser(tr("Poser un clip"));
    return c.id;
}

int Moteur::indexDe(int id) const
{
    for (int i = 0; i < m_clips.size(); ++i)
        if (m_clips[i].id == id)
            return i;
    return -1;
}

void Moteur::trier()
{
    std::sort(m_clips.begin(), m_clips.end(), [](const Clip &a, const Clip &b) { return a.debut < b.debut; });
}

void Moteur::liberer(int debut, int fin, int saufId)
{
    // comme en mode « écraser » : ce qui se trouve dans [debut, fin[ est raccourci, coupé ou retiré
    QVector<Clip> resultat;
    for (const Clip &c : std::as_const(m_clips)) {
        if (c.id == saufId || c.fin() <= debut || c.debut >= fin) {
            resultat << c;
            continue;
        }
        if (c.debut < debut) { // morceau avant la zone
            Clip avant = c;
            avant.sortie = c.entree + (debut - c.debut) - 1;
            resultat << avant;
        }
        if (c.fin() > fin) { // morceau après la zone
            Clip apres = c;
            if (c.debut < debut)
                apres.id = m_prochainId++; // le clip a été coupé en deux
            apres.entree = c.entree + (fin - c.debut);
            apres.debut = fin;
            resultat << apres;
        }
    }
    m_clips = resultat;
}

bool Moteur::deplacer(int id, int debut)
{
    const int i = indexDe(id);
    if (i < 0)
        return false;
    debut = std::max(0, debut);
    if (debut == m_clips[i].debut)
        return false;
    m_clips[i].debut = debut;
    const Clip c = m_clips[i];
    liberer(c.debut, c.fin(), c.id);
    trier();
    memoriser(tr("Déplacer un clip"));
    return true;
}

int Moteur::rognageAutorise(int id, bool gauche, int position) const
{
    const int i = indexDe(id);
    if (i < 0)
        return position;
    const Clip &c = m_clips[i];
    if (gauche) {
        // pas avant le début du fichier, ni sur le clip précédent ; au moins une image
        int mini = c.debut - c.entree;
        if (i > 0)
            mini = std::max(mini, m_clips[i - 1].fin());
        return std::clamp(position, std::max(0, mini), c.fin() - 1);
    }
    // pas après la fin du fichier, ni sur le clip suivant
    int maxi = c.debut + (c.dureeSource - c.entree);
    if (i + 1 < m_clips.size())
        maxi = std::min(maxi, m_clips[i + 1].debut);
    return std::clamp(position, c.debut + 1, maxi);
}

bool Moteur::rogner(int id, bool gauche, int position)
{
    const int i = indexDe(id);
    if (i < 0)
        return false;
    position = rognageAutorise(id, gauche, position);
    Clip &c = m_clips[i];
    if (gauche) {
        if (position == c.debut)
            return false;
        c.entree += position - c.debut;
        c.debut = position;
    } else {
        if (position == c.fin())
            return false;
        c.sortie = c.entree + (position - c.debut) - 1;
    }
    memoriser(tr("Rogner un clip"));
    return true;
}

bool Moteur::couperA(int position)
{
    const int i = indexDe(clipA(position));
    if (i < 0 || position <= m_clips[i].debut)
        return false; // rien à couper (ou déjà coupé ici)
    Clip apres = m_clips[i];
    apres.id = m_prochainId++;
    apres.entree = m_clips[i].entree + (position - m_clips[i].debut);
    apres.debut = position;
    m_clips[i].sortie = apres.entree - 1;
    m_clips.insert(i + 1, apres);
    memoriser(tr("Couper un clip"));
    return true;
}

bool Moteur::supprimer(int id, bool refermer)
{
    const int i = indexDe(id);
    if (i < 0)
        return false;
    const int duree = m_clips[i].duree();
    m_clips.removeAt(i);
    if (refermer)
        for (int k = i; k < m_clips.size(); ++k)
            m_clips[k].debut -= duree;
    memoriser(refermer ? tr("Supprimer et refermer") : tr("Supprimer un clip"));
    return true;
}

void Moteur::memoriser(const QString &action)
{
    m_historique.resize(m_etat + 1); // ce qui avait été annulé est oublié
    m_historique << Etat{m_clips, action};
    m_etat = int(m_historique.size()) - 1;
    if (m_historique.size() > 200) { // garder les 200 dernières modifications
        m_historique.removeFirst();
        --m_etat;
    }
    reconstruire();
}

bool Moteur::annuler()
{
    if (!peutAnnuler())
        return false;
    m_clips = m_historique[--m_etat].clips;
    reconstruire();
    return true;
}

bool Moteur::retablir()
{
    if (!peutRetablir())
        return false;
    m_clips = m_historique[++m_etat].clips;
    reconstruire();
    return true;
}

bool Moteur::peutAnnuler() const
{
    return m_etat > 0;
}

bool Moteur::peutRetablir() const
{
    return m_etat + 1 < m_historique.size();
}

QString Moteur::texteAnnuler() const
{
    return peutAnnuler() ? m_historique[m_etat].action : QString();
}

QString Moteur::texteRetablir() const
{
    return peutRetablir() ? m_historique[m_etat + 1].action : QString();
}

void Moteur::reconstruire()
{
    m_tracteur->lock();
    m_pisteV1->clear();
    int t = 0;
    for (const Clip &c : std::as_const(m_clips)) {
        if (c.debut > t)
            m_pisteV1->blank(c.debut - t - 1); // espace vide
        m_pisteV1->append(*c.source, c.entree, c.sortie);
        t = c.fin();
    }
    m_fond->clear();
    if (t > 0)
        m_fond->append(*m_noir, 0, t - 1); // aussi long que le montage
    m_tracteur->unlock();
    m_tracteur->refresh();
    if (!m_sortie && !m_clips.isEmpty()) {
        demarrerSortie();
    } else if (m_sortie) {
        if (m_position >= duree())
            m_position = std::max(0, duree() - 1);
        m_tracteur->seek(m_position);
        rafraichir();
    }
    emit montageChange();
}

QVector<ClipPose> Moteur::clipsV1() const
{
    QVector<ClipPose> clips;
    for (const Clip &c : m_clips)
        clips << ClipPose{c.id, c.nom, c.debut, c.entree, c.sortie, c.dureeSource};
    return clips;
}

int Moteur::clipA(int position) const
{
    for (const Clip &c : m_clips)
        if (position >= c.debut && position < c.fin())
            return c.id;
    return 0;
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
    return tr("%1 × %2 · %3 i/s")
        .arg(m_profil->width())
        .arg(m_profil->height())
        .arg(QLocale().toString(m_profil->fps(), 'g', 4));
}

double Moteur::rapportAffichage() const
{
    const double r = m_profil->dar();
    return r > 0 ? r : 16.0 / 9.0;
}

QSize Moteur::tailleImage() const
{
    return QSize(m_profil->width(), m_profil->height());
}

bool Moteur::enregistrerMontage(const QString &chemin)
{
    if (m_clips.isEmpty())
        return false;
    QFile::remove(chemin);
    Mlt::Consumer xml(*m_profil, "xml", chemin.toUtf8().constData());
    if (!xml.is_valid())
        return false;
    xml.set("no_meta", 1);
    // racine vide : chemins des fichiers gardés en entier (et évite getcwd, mal déclaré sous MSVC dans MLT)
    xml.set("root", "");
    xml.connect(*m_tracteur);
    xml.run();
    return QFileInfo(chemin).size() > 0;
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
