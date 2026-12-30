#include "moteur.h"
#include "images_reelles.h"
#include "proxys.h"
#include "projets_motion.h"
#include "effets_image.h"

#include "separation.h"
#include "spectres.h"
#include "visu_dessin.h"

#include "detourage.h"
#include "texte_efface.h"
#include "dossiers.h"
#include "fichiers_tenus.h"
#include "filtres_pixane.h"
#include "lottie_mlt.h"
#include "transitions.h"
#include "modeles_titres.h"
#include "hote_son.h"

#include <Mlt.h>

extern "C" {
#include <libavutil/pixdesc.h>
}

#include <QScopeGuard>
#include <QThread>
#include <QTimer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>

#include <algorithm>
#include <functional>
#include <tuple>
#include <utility>
#include <numeric>
#include <climits>
#include <cmath>

namespace {

Mlt::Repository *g_depot = nullptr;

// Fichiers traités comme des images fixes (durée réglable sur la ligne de temps).
bool estImageFixe(const QString &chemin)
{
    static const QSet<QString> extensions = {"jpg", "jpeg", "png", "bmp", "tif", "tiff", "webp", "tga", "psd", "qoi"};
    return extensions.contains(QFileInfo(chemin).suffix().toLower());
}

// Fichiers de son (l'image éventuelle, souvent une pochette, est ignorée).
bool estFichierSon(const QString &chemin)
{
    static const QSet<QString> extensions = {"mp3", "wav", "flac", "m4a", "aac", "ogg", "oga", "opus", "wma",
                                             "aif", "aiff", "ac3", "eac3", "dts", "mka", "alac", "ape", "wv"};
    return extensions.contains(QFileInfo(chemin).suffix().toLower());
}

// Animation Lottie (.json) : dessinée par notre lecteur pixane_lottie
bool estAnimation(const QString &chemin)
{
    return QFileInfo(chemin).suffix().compare(QLatin1String("json"), Qt::CaseInsensitive) == 0
           && estLottie(chemin.toUtf8().constData());
}

// une animation se répète : le clip peut être rallongé (jusqu'à une heure)
void preparerAnimation(Mlt::Producer &p, int dureeSource)
{
    p.set("boucle", 1);
    p.set("length", dureeSource);
    p.set("out", dureeSource - 1);
}

bool aUnFlux(Mlt::Producer &p, const char *genre)
{
    const int flux = p.get_int("meta.media.nb_streams");
    for (int i = 0; i < flux; ++i)
        if (qstrcmp(p.get(("meta.media." + QByteArray::number(i) + ".stream.type").constData()), genre) == 0)
            return true;
    return false;
}

constexpr int SECONDES_IMAGE = 5;        // durée d'une image fixe posée sur la ligne de temps
constexpr int ILLIMITE = 1 << 28;        // images en plus disponibles pour une image fixe ou un titre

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

// Le lecteur avformat ne donne une image fixe (photo, titre) qu'à sa toute première position : le filtre « freeze »
// (module kdenlive, LGPL) garde l'image « image » en mémoire et la montre à toutes les positions.
void figer(Mlt::Producer &p, Mlt::Profile &profil, int image = 0)
{
    Mlt::Filter f(profil, "freeze");
    if (!f.is_valid())
        return;
    f.set("frame", image);
    p.attach(f);
}

} // namespace

bool Moteur::demarrer()
{
    // Sous Windows, MLT cherche ses modules dans « lib\mlt » et ses données dans « share\mlt »
    // à côté du programme.
    // fichiers ouverts en même temps (clips, images figées, images des titres) : 4 par défaut, bien trop peu
    qputenv("MLT_AVFORMAT_PRODUCER_CACHE", "200");
    g_depot = Mlt::Factory::init(nullptr);
    journalMlt(); // avertissements et erreurs de MLT dans le journal de bord
    enregistrerFiltresPixane(g_depot); // fondus et volume (aussi dans pixane-export.exe)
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
    // fond noir sous les pistes : les espaces vides sont noirs (et silencieux)
    m_noir = std::make_unique<Mlt::Producer>(*m_profil, "color:black");
    m_noir->set("length", 24 * 3600 * 60);
    m_noir->set("out", 24 * 3600 * 60 - 1);
    m_noir->set("set.test_audio", 0);
    // pistes de départ : V1, V2, A1, A2
    for (bool video : {true, true, false, false}) {
        PisteInfo p;
        p.id = m_prochainId++;
        p.video = video;
        m_pistes << p;
    }
    nommerPistes();
    m_liberation = new QTimer(this);
    m_liberation->setSingleShot(true);
    m_liberation->setInterval(400);
    connect(m_liberation, &QTimer::timeout, this, &Moteur::libererFichiers);
    construireTracteur();
    m_historique << Etat{m_pistes, {}, {}, {}, QString(), QString()}; // état de départ : montage vide
    // spectre d'un son prêt : les visualiseurs audio sont refaits
    connect(&Separations::instance(), &Separations::pret, this, [this](const QString &source) {
        for (const Clip &c : std::as_const(m_clips))
            if (c.estSon && (!c.separation.isEmpty() || finSansVoix(c)) && pistesson::reference(c.chemin, c.pisteSon) == source) {
                reconstruire();
                rafraichir();
                return;
            }
    });
    connect(&Spectres::instance(), &Spectres::pret, this, [this] {
        for (const Clip &c : std::as_const(m_clips))
            if (c.estTitre && c.titre.estVisualiseur()) {
                reconstruire();
                return;
            }
    });
}

Moteur::~Moteur()
{
    if (m_sortie) {
        m_ecoute.reset();
        m_sortie->stop();
    }
    m_sortie.reset(); // avant son profil (m_profilSortie, déclaré après elle)
}

namespace {
// Un montage se calcule toujours en couleurs normales, même si sa première vidéo est en BT.2020 (HDR) : pixane-export passe
// lui-même en BT.2020 pour une exportation HDR.
void couleursDuMontage(Mlt::Profile &p)
{
    if (p.colorspace() == mlt_colorspace_bt2020_ncl)
        p.set_colorspace(709);
}
} // namespace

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
            const char *nomPixels = p.get(cle + ".codec.pix_fmt"); // absent pour une animation Lottie
            const AVPixFmtDescriptor *pixels = nomPixels ? av_pix_fmt_desc_get(av_get_pix_fmt(nomPixels)) : nullptr;
            infos.transparence = (pixels && (pixels->flags & AV_PIX_FMT_FLAG_ALPHA))
                                 || p.get_int("meta.attr." + QByteArray::number(i) + ".stream.alpha_mode.markup") == 1; // WebM
            infos.bits = pixels ? pixels->comp[0].depth : 0;
            const int courbe = p.get_int(cle + ".codec.color_trc");
            infos.lumiere = courbe == mlt_color_trc_smpte2084        ? QStringLiteral("pq")
                            : courbe == mlt_color_trc_arib_std_b67 ? QStringLiteral("hlg")
                                                                    : QString();
            const double cadence = p.get_double(cle + ".stream.frame_rate");
            if (cadence > 0)
                infos.ips = cadence;
        }
        else if (type == QLatin1String("audio") && infos.codecAudio.isEmpty())
            infos.codecAudio = codec;
    }
    infos.sons = pistesson::lire(p);
    pistesson::noter(chemin, infos.sons);
    if (infos.codecVideo.isEmpty() || estFichierSon(chemin))
        infos.genre = QStringLiteral("son");
    else if (estImageFixe(chemin))
        infos.genre = QStringLiteral("image");
    else
        infos.genre = QStringLiteral("video");
    // longueur comptée par MLT à la cadence du profil d'analyse (25 i/s) : la remettre en images du fichier, sinon
    // une vidéo à 29,97 i/s paraît plus courte dans MÉDIAS et pendant le glisser vers la ligne de temps
    const int longueur25 = infos.duree;
    if (infos.genre == QLatin1String("video") && infos.ips > 0 && std::abs(infos.ips - 25) > 1e-6)
        infos.duree = std::max(1, int(std::lround(longueur25 * infos.ips / 25.0)));
    if (infos.genre == QLatin1String("video") && infos.ips > 0)
        infos.duree = std::max(1, imagesreelles::corriger(chemin, infos.ips, infos.duree));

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
            p.seek(std::min(longueur25 / 10, 2 * 25));
        std::unique_ptr<Mlt::Frame> trame(p.get_frame());
        if (trame && trame->is_valid()) {
            trame->set("rescale.interp", "bilinear");
            infos.vignette = imageDeTrame(*trame, profil.width(), profil.height());
        }
    }
    return infos;
}

// ---------------------------------------------------------------------------------------------------------------
// Pistes

void Moteur::nommerPistes()
{
    int v = 0, a = 0;
    for (PisteInfo &p : m_pistes)
        p.nom = p.video ? QStringLiteral("V%1").arg(++v) : QStringLiteral("A%1").arg(++a);
}

QVector<PisteInfo> Moteur::pistes() const
{
    return m_pistes;
}

int Moteur::indexPiste(int id) const
{
    for (int i = 0; i < m_pistes.size(); ++i)
        if (m_pistes[i].id == id)
            return i;
    return -1;
}

bool Moteur::pisteVideoId(int id) const
{
    const int i = indexPiste(id);
    return i >= 0 && m_pistes[i].video;
}

int Moteur::rangPiste(int id) const
{
    int rang = 0;
    for (const PisteInfo &p : m_pistes) {
        if (p.id == id)
            return rang;
        if (p.video == pisteVideoId(id))
            ++rang;
    }
    return 0;
}

int Moteur::pisteVideo(int rang) const
{
    for (const PisteInfo &p : m_pistes)
        if (p.video && rang-- == 0)
            return p.id;
    return 0;
}

int Moteur::pisteAudio(int rang) const
{
    for (const PisteInfo &p : m_pistes)
        if (!p.video && rang-- == 0)
            return p.id;
    return 0;
}

PisteInfo Moteur::piste(int id) const
{
    const int i = indexPiste(id);
    return i < 0 ? PisteInfo{} : m_pistes[i];
}

int Moteur::ajouterPiste(bool video)
{
    PisteInfo p;
    p.id = m_prochainId++;
    p.video = video;
    int i = int(m_pistes.size());
    if (video) { // après la dernière piste vidéo
        i = 0;
        while (i < m_pistes.size() && m_pistes[i].video)
            ++i;
    }
    m_pistes.insert(i, p);
    nommerPistes();
    memoriser(video ? tr("Ajouter une piste vidéo") : tr("Ajouter une piste audio"));
    return p.id;
}

bool Moteur::supprimerPiste(int id)
{
    const int i = indexPiste(id);
    if (i < 0)
        return false;
    int memeGenre = 0;
    for (const PisteInfo &p : std::as_const(m_pistes))
        memeGenre += p.video == m_pistes[i].video;
    if (memeGenre <= 1)
        return false; // garder au moins une piste vidéo et une piste audio
    m_clips.erase(std::remove_if(m_clips.begin(), m_clips.end(), [id](const Clip &c) { return c.piste == id; }),
                  m_clips.end());
    m_pistes.removeAt(i);
    nommerPistes();
    nettoyerTransitions();
    memoriser(tr("Supprimer une piste"));
    return true;
}

bool Moteur::reglerSonPiste(int id, const SonPiste &son)
{
    const int i = indexPiste(id);
    if (i < 0 || m_pistes[i].video || m_pistes[i].son == son)
        return false;
    m_pistes[i].son = son;
    memoriser(tr("Égaliseur de la piste %1").arg(m_pistes[i].nom), QStringLiteral("sonpiste:%1").arg(id));
    return true;
}

bool Moteur::verrouillerPiste(int id, bool verrouillee)
{
    const int i = indexPiste(id);
    if (i < 0 || m_pistes[i].verrouillee == verrouillee)
        return false;
    m_pistes[i].verrouillee = verrouillee;
    memoriser(verrouillee ? tr("Verrouiller la piste %1").arg(m_pistes[i].nom) : tr("Déverrouiller la piste %1").arg(m_pistes[i].nom));
    return true;
}

bool Moteur::pisteVerrouillee(int id) const
{
    const int i = indexPiste(id);
    return i >= 0 && m_pistes[i].verrouillee;
}

bool Moteur::clipVerrouille(int id) const
{
    for (int m : membres(id))
        if (const int i = indexDe(m); i >= 0 && pisteVerrouillee(m_clips[i].piste))
            return true;
    return false;
}

bool Moteur::reglerPiste(int id, bool masquee, bool muette)
{
    const int i = indexPiste(id);
    if (i < 0 || (m_pistes[i].masquee == masquee && m_pistes[i].muette == muette))
        return false;
    m_pistes[i].masquee = masquee;
    m_pistes[i].muette = muette;
    memoriser(m_pistes[i].video ? (masquee ? tr("Masquer une piste") : tr("Afficher une piste"))
                                : (muette ? tr("Couper le son d'une piste") : tr("Remettre le son d'une piste")));
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Montage

int Moteur::poser(const QString &chemin, int position, int pisteVisee, const QString &cadrage)
{
    if (indexPiste(pisteVisee) < 0 || pisteVerrouillee(pisteVisee))
        return 0;
    const bool image = estImageFixe(chemin);
    auto p = std::make_shared<Mlt::Producer>(*m_profil, chemin.toUtf8().constData());
    if (!p->is_valid() || QString::fromUtf8(p->get("mlt_service")) == QLatin1String("color"))
        return 0;
    const bool video = image || (!estFichierSon(chemin) && aUnFlux(*p, "video"));
    const bool son = !image && aUnFlux(*p, "audio");
    if (!video && !son)
        return 0;
    // une vidéo ou une image va sur une piste vidéo, un son sur une piste audio (le son d'une vidéo suit tout seul)
    if (video != pisteVideoId(pisteVisee))
        return 0;

    const bool animation = estAnimation(chemin);
    if (!m_profilFixe) {
        // le premier clip vidéo décide de la taille et de la cadence du montage (comme les autres logiciels)
        if (video && !image && !animation) {
            const double avant = m_profil->fps();
            m_profil->from_producer(*p);
            couleursDuMontage(*m_profil);
            m_profil->set_explicit(1);
            // longueur comptée à l'ouverture avec l'ancienne cadence (25 i/s) : relire le fichier à la bonne cadence,
            // sinon une vidéo à 30 i/s perd ses dernières secondes
            if (std::abs(m_profil->fps() - avant) > 1e-6) {
                cadenceChangee();
                p = std::make_shared<Mlt::Producer>(*m_profil, chemin.toUtf8().constData());
                if (!p->is_valid())
                    return 0;
            }
        }
        m_profilFixe = true; // ne plus changer : la sortie est démarrée avec ce profil
    }
    const int ips = std::max(1, int(std::lround(m_profil->fps())));

    // pistes : celle visée, et celle de même rang de l'autre genre (sinon la première)
    const int rang = rangPiste(pisteVisee);
    int pisteV = pisteVideoId(pisteVisee) ? pisteVisee : pisteVideo(rang);
    int pisteA = pisteVideoId(pisteVisee) ? pisteAudio(rang) : pisteVisee;
    if (!pisteV)
        pisteV = pisteVideo(0);
    if (!pisteA)
        pisteA = pisteAudio(0);
    if (m_pisteSonForcee && indexPiste(m_pisteSonForcee) >= 0)
        pisteA = m_pisteSonForcee;

    Clip modele;
    modele.chemin = chemin;
    modele.nom = QFileInfo(chemin).fileName();
    modele.debut = std::max(0, position);
    if (image) {
        // une image fixe peut durer jusqu'à une heure ; 5 secondes au départ, prises au milieu (de quoi
        // rallonger des deux côtés)
        modele.estImage = true;
        modele.dureeSource = 3600 * ips;
        p->set("length", modele.dureeSource);
        p->set("out", modele.dureeSource - 1);
        figer(*p, *m_profil);
        modele.entree = modele.dureeSource / 2;
        modele.sortie = modele.entree + SECONDES_IMAGE * ips - 1;
    } else if (animation) {
        // une boucle de l'animation au départ ; elle se répète si on rallonge le clip
        const int boucle = std::max(1, p->get_length());
        modele.dureeSource = 3600 * ips;
        preparerAnimation(*p, modele.dureeSource);
        modele.sortie = boucle - 1;
    } else {
        modele.dureeSource = std::max(1, imagesreelles::corriger(chemin, m_profil->fps(), p->get_length()));
        modele.sortie = modele.dureeSource - 1;
    }
    modele.dureeFichier = modele.dureeSource;
    modele.lien = (video && son) ? m_prochainId++ : 0;

    QVector<int> nouveaux;
    int idVise = 0;
    if (video) {
        Clip c = modele;
        c.id = m_prochainId++;
        c.source = p;
        c.piste = pisteV;
        c.effets.cadrage = cadrage;
        m_clips << c;
        nouveaux << c.id;
        if (pisteV == pisteVisee || !idVise)
            idVise = c.id;
    }
    if (son) {
        Clip c = modele;
        c.id = m_prochainId++;
        c.estSon = true;
        c.piste = pisteA;
        if (video) { // le son a son propre lecteur (sans décoder l'image)
            c.source = std::make_shared<Mlt::Producer>(*m_profil, chemin.toUtf8().constData());
            c.source->set("video_index", -1);
        } else {
            c.source = p;
        }
        m_clips << c;
        nouveaux << c.id;
        if (pisteA == pisteVisee || !idVise)
            idVise = c.id;
    }
    for (int id : std::as_const(nouveaux)) {
        const Clip &c = m_clips[indexDe(id)];
        liberer(c.piste, c.debut, c.fin(), nouveaux);
    }
    trier();
    nettoyerTransitions();
    memoriser(tr("Poser un clip"));
    return idVise;
}

int Moteur::ajouterALaFin(const QString &chemin, const QString &cadrage)
{
    // une vidéo ou une image : à la fin de V1 ; un son : à la fin de A1
    const bool son = estFichierSon(chemin);
    const int pisteId = son ? pisteAudio(0) : pisteVideo(0);
    int fin = 0;
    for (const Clip &x : std::as_const(m_clips))
        if (x.piste == pisteId)
            fin = std::max(fin, x.fin());
    return poser(chemin, fin, pisteId, cadrage);
}

int Moteur::ajouterTitre(const Titre &titre, int position, int pisteVoulue)
{
    m_profilFixe = true;
    const int debut = std::max(0, position);
    const int fin = debut + titres::dureeConseillee(titre, tailleImage(), m_profil->fps());
    auto libre = [&](int piste) {
        if (!piste || pisteVerrouillee(piste))
            return false;
        for (const Clip &x : std::as_const(m_clips))
            if (x.piste == piste && x.debut < fin && x.fin() > debut)
                return false;
        return true;
    };
    // pistes vidéo de bas en haut (V1, V2…) ; on part de la piste voulue (V2 par défaut), on monte
    QVector<int> video;
    for (int r = 0; pisteVideo(r); ++r)
        video << pisteVideo(r);
    int depart = video.indexOf(pisteVoulue);
    if (depart < 0 || !piste(pisteVoulue).video)
        depart = 1;
    int pisteId = 0;
    for (int k = depart; k < video.size() && !pisteId; ++k)
        if (libre(video[k]))
            pisteId = video[k];
    if (!pisteId) { // aucune piste libre : une nouvelle en haut (dans la même étape d'annulation)
        PisteInfo p;
        p.id = pisteId = m_prochainId++;
        int i = 0;
        while (i < m_pistes.size() && m_pistes[i].video)
            ++i;
        m_pistes.insert(i, p);
        nommerPistes();
    }
    Clip c;
    c.id = m_prochainId++;
    c.estTitre = true;
    c.titre = titre;
    c.nom = titres::nomTitre(titre);
    c.piste = pisteId;
    c.debut = std::max(0, position);
    const int ips = std::max(1, int(std::lround(m_profil->fps())));
    c.dureeSource = 24 * 3600 * ips; // un titre peut être aussi long qu'on veut
    c.entree = c.dureeSource / 2;
    c.sortie = c.entree + titres::dureeConseillee(titre, tailleImage(), m_profil->fps()) - 1;
    liberer(c.piste, c.debut, c.fin(), {c.id});
    m_clips << c;
    trier();
    nettoyerTransitions();
    memoriser(tr("Ajouter un titre"));
    return c.id;
}

int Moteur::ajouterSousTitres(const QVector<SousTitre> &st, const Titre &style)
{
    if (st.isEmpty())
        return 0;
    m_profilFixe = true;
    PisteInfo p;
    p.id = m_prochainId++;
    int i = 0;
    while (i < m_pistes.size() && m_pistes[i].video)
        ++i;
    m_pistes.insert(i, p); // au-dessus de toutes les pistes vidéo
    nommerPistes();
    const int ips = std::max(1, int(std::lround(m_profil->fps())));
    for (const SousTitre &s : st) {
        if (s.fin <= s.debut || s.texte.trimmed().isEmpty())
            continue;
        Clip c;
        c.id = m_prochainId++;
        c.estTitre = true;
        c.titre = style;
        c.titre.modele = QStringLiteral("legende");
        c.titre.texte = s.texte.trimmed();
        c.titre.sousTexte.clear();
        c.titre.mots.clear();
        for (const QPoint &m : s.mots) // karaoké : temps depuis le début du sous-titre
            c.titre.mots << QPoint(m.x() - std::max(0, s.debut), m.y() - std::max(0, s.debut));
        c.nom = titres::nomTitre(c.titre);
        c.piste = p.id;
        c.debut = std::max(0, s.debut);
        c.dureeSource = 24 * 3600 * ips;
        c.entree = c.dureeSource / 2;
        c.sortie = c.entree + (s.fin - c.debut) - 1;
        if (c.sortie < c.entree)
            continue;
        liberer(c.piste, c.debut, c.fin(), {c.id});
        m_clips << c;
    }
    trier();
    nettoyerTransitions();
    memoriser(tr("Ajouter des sous-titres"));
    return p.id;
}

bool Moteur::etendueSon(int &debut, int &fin) const
{
    debut = INT_MAX;
    fin = 0;
    for (const Clip &c : m_clips)
        if (c.estSon) {
            debut = std::min(debut, c.debut);
            fin = std::max(fin, c.fin());
        }
    return fin > debut;
}

int Moteur::ajouterVisualiseur(const Titre &visu, int debut, int fin)
{
    if (fin <= debut)
        return 0;
    m_profilFixe = true;
    PisteInfo p;
    p.id = m_prochainId++;
    int i = 0;
    while (i < m_pistes.size() && m_pistes[i].video)
        ++i;
    m_pistes.insert(i, p); // au-dessus de toutes les pistes vidéo
    nommerPistes();
    Clip c;
    c.id = m_prochainId++;
    c.estTitre = true;
    c.titre = visu;
    c.titre.modele = QStringLiteral("visualiseur");
    c.nom = titres::nomTitre(c.titre);
    c.piste = p.id;
    c.debut = std::max(0, debut);
    const int ips = std::max(1, int(std::lround(m_profil->fps())));
    c.dureeSource = 24 * 3600 * ips;
    c.entree = c.dureeSource / 2;
    c.sortie = c.entree + (fin - c.debut) - 1;
    m_clips << c;
    trier();
    memoriser(tr("Ajouter un visualiseur audio"));
    return c.id;
}

int Moteur::ajouterParticules(const Titre &particules, int debut, int fin)
{
    if (fin <= debut)
        return 0;
    commencerLot();
    const int id = ajouterVisualiseur(particules, debut, fin);
    if (id) {
        Clip &c = m_clips[indexDe(id)];
        c.titre = particules;
        c.titre.modele = QStringLiteral("particules");
        c.nom = titres::nomTitre(c.titre);
    }
    finirLot(id ? tr("Ajouter des particules") : QString());
    return id;
}

QColor Moteur::couleurMarqueur(int couleur)
{
    static const QColor couleurs[COULEURS_MARQUEUR] = {QColor(0xF5, 0xC5, 0x42), QColor(0xEF, 0x5B, 0x5B),
                                                       QColor(0x4F, 0x7C, 0xFF), QColor(0x3D, 0xC4, 0x7E),
                                                       QColor(0xA7, 0x8B, 0xFA), QColor(0xF2, 0x8C, 0x38)};
    return couleurs[std::clamp(couleur, 0, COULEURS_MARQUEUR - 1)];
}

namespace {
void trierMarqueurs(QVector<Marqueur> &l)
{
    std::sort(l.begin(), l.end(), [](const Marqueur &a, const Marqueur &b) { return a.position < b.position; });
}
int indexMarqueur(const QVector<Marqueur> &l, int position)
{
    for (int i = 0; i < l.size(); ++i)
        if (l[i].position == position)
            return i;
    return -1;
}
} // namespace

bool Moteur::ajouterMarqueur(int position, const QString &nom, int couleur)
{
    position = std::max(0, position);
    if (indexMarqueur(m_marqueurs, position) >= 0)
        return false;
    m_marqueurs << Marqueur{position, nom, std::clamp(couleur, 0, COULEURS_MARQUEUR - 1)};
    trierMarqueurs(m_marqueurs);
    memoriser(tr("Ajouter un marqueur"));
    return true;
}

int Moteur::ajouterMarqueurs(const QVector<Marqueur> &l, const QString &action)
{
    int n = 0;
    for (Marqueur m : l) {
        m.position = std::max(0, m.position);
        if (indexMarqueur(m_marqueurs, m.position) >= 0)
            continue;
        m_marqueurs << m;
        ++n;
    }
    if (n) {
        trierMarqueurs(m_marqueurs);
        memoriser(action);
    }
    return n;
}

bool Moteur::modifierMarqueur(int position, const Marqueur &nouveau)
{
    const int i = indexMarqueur(m_marqueurs, position);
    if (i < 0 || m_marqueurs[i] == nouveau)
        return false;
    const int autre = indexMarqueur(m_marqueurs, nouveau.position);
    if (autre >= 0 && autre != i)
        return false; // un autre marqueur est déjà à cette image
    m_marqueurs[i] = nouveau;
    m_marqueurs[i].position = std::max(0, nouveau.position);
    m_marqueurs[i].couleur = std::clamp(nouveau.couleur, 0, COULEURS_MARQUEUR - 1);
    trierMarqueurs(m_marqueurs);
    memoriser(tr("Modifier un marqueur"));
    return true;
}

bool Moteur::supprimerMarqueur(int position)
{
    const int i = indexMarqueur(m_marqueurs, position);
    if (i < 0)
        return false;
    m_marqueurs.removeAt(i);
    memoriser(tr("Supprimer un marqueur"));
    return true;
}

bool Moteur::supprimerMarqueurs()
{
    if (m_marqueurs.isEmpty())
        return false;
    m_marqueurs.clear();
    memoriser(tr("Supprimer les marqueurs"));
    return true;
}

int Moteur::marqueurSuivant(int position) const
{
    for (const Marqueur &m : m_marqueurs)
        if (m.position > position)
            return m.position;
    return -1;
}

int Moteur::marqueurPrecedent(int position) const
{
    for (auto it = m_marqueurs.crbegin(); it != m_marqueurs.crend(); ++it)
        if (it->position < position)
            return it->position;
    return -1;
}

QString Moteur::chapitres() const
{
    const double ips = std::max(1.0, m_profil->fps());
    const bool heures = duree() / ips >= 3600;
    auto temps = [&](int image) {
        const int s = int(image / ips);
        return heures ? QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'))
                      : QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
    };
    QStringList l;
    if (m_marqueurs.isEmpty() || m_marqueurs.first().position >= ips) // YouTube : le premier chapitre à 0:00
        l << temps(0) + QLatin1Char(' ') + tr("Début");
    int n = 0;
    for (const Marqueur &m : m_marqueurs)
        l << temps(m.position) + QLatin1Char(' ')
                 + (m.nom.isEmpty() ? tr("Chapitre %1").arg(++n) : m.nom.simplified());
    return l.join(QLatin1Char('\n'));
}

bool Moteur::copier(int id)
{
    const QVector<int> ms = membres(id);
    if (ms.isEmpty())
        return false;
    m_pressePapier.clear();
    m_pressePapier << m_clips[indexDe(id)];
    for (int m : ms)
        if (m != id)
            m_pressePapier << m_clips[indexDe(m)];
    return true;
}

QVector<int> Moteur::coller(int position)
{
    QVector<int> poses;
    if (m_pressePapier.isEmpty())
        return poses;
    int debut = INT_MAX;
    for (const Clip &c : std::as_const(m_pressePapier)) {
        debut = std::min(debut, c.debut);
        if (pisteVerrouillee(indexPiste(c.piste) < 0 ? (c.estSon ? pisteAudio(0) : pisteVideo(0)) : c.piste))
            return poses; // une piste verrouillée : rien n'est collé
    }
    QHash<int, int> liens; // ancien lien -> nouveau
    for (Clip c : std::as_const(m_pressePapier)) {
        if (indexPiste(c.piste) < 0) // piste supprimée depuis : la première piste du même genre
            c.piste = c.estSon ? pisteAudio(0) : pisteVideo(0);
        c.id = m_prochainId++;
        if (c.lien) {
            if (!liens.contains(c.lien))
                liens.insert(c.lien, m_prochainId++);
            c.lien = liens.value(c.lien);
        }
        c.debut = std::max(0, position + c.debut - debut);
        liberer(c.piste, c.debut, c.fin(), {});
        m_clips << c;
        poses << c.id;
    }
    {   // clips copiés puis supprimés : leur fichier a été refermé
        const Etat actuel = m_historique.value(m_etat);
        rouvrirSources();
        m_historique[m_etat] = actuel;
        poses.erase(std::remove_if(poses.begin(), poses.end(), [this](int id) { return indexDe(id) < 0; }), poses.end());
        if (poses.isEmpty()) { // fichiers effacés depuis : rien n'est collé
            m_clips = actuel.clips;
            m_transitions = actuel.transitions;
            return poses;
        }
    }
    trier();
    nettoyerTransitions();
    memoriser(tr("Coller"));
    return poses;
}

bool Moteur::collerEffets(int id)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0 || m_pressePapier.isEmpty())
        return false;
    Clip &cible = m_clips[i];
    // le clip copié du même genre (image ou son)
    for (const Clip &source : std::as_const(m_pressePapier)) {
        if (source.estTitre || cible.estTitre || source.estSon != cible.estSon)
            continue;
        if (cible.estSon) {
            cible.volumeDb = source.volumeDb;
            cible.pointsVolume.clear(); // les points tiennent à la durée du clip copié : pas repris
            cible.debruitage = source.debruitage;
            if (versPose(source).nombreCanaux() == versPose(cible).nombreCanaux())
                cible.mix = source.mix;
        } else {
            const QString cadrage = cible.effets.cadrage; // tient au fichier du clip : pas repris
            cible.effets = source.effets;
            cible.effets.cadrage = cadrage;
            // images clés : même place depuis le début du clip
            for (auto it = cible.effets.cles.begin(); it != cible.effets.cles.end(); ++it) {
                Cles l;
                for (auto k = it->cbegin(); k != it->cend(); ++k)
                    l.insert(k.key() - source.entree + cible.entree, k.value());
                *it = l;
            }
        }
        cible.ouverture = source.ouverture;
        cible.fermeture = source.fermeture;
        memoriser(tr("Coller les effets"));
        return true;
    }
    return false;
}

bool Moteur::separerSon(int id, const QString &mode)
{
    if (clipVerrouille(id))
        return false;
    bool change = false;
    for (int m : lies(id))
        if (const int i = indexDe(m); i >= 0 && m_clips[i].estSon && m_clips[i].separation != mode) {
            m_clips[i].separation = mode;
            change = true;
        }
    if (!change)
        return false;
    memoriser(mode == QLatin1String("sans_voix") ? tr("Enlever la voix")
              : mode == QLatin1String("voix")    ? tr("Garder seulement la voix")
                                                 : tr("Remettre le son d'origine"));
    reconstruire();
    rafraichir();
    return true;
}

bool Moteur::reglerDebruitage(int id, int niveau)
{
    if (clipVerrouille(id))
        return false;
    niveau = std::clamp(niveau, 0, 3);
    bool change = false;
    for (int m : lies(id))
        if (const int i = indexDe(m); i >= 0 && m_clips[i].estSon && m_clips[i].debruitage != niveau) {
            m_clips[i].debruitage = niveau;
            change = true;
        }
    if (!change)
        return false;
    memoriser(tr("Réduire le bruit"));
    reconstruire();
    rafraichir();
    return true;
}

bool Moteur::reglerActif(int id, bool actif)
{
    if (clipVerrouille(id))
        return false;
    bool change = false;
    for (int m : lies(id))
        if (const int i = indexDe(m); i >= 0 && m_clips[i].actif != actif) {
            m_clips[i].actif = actif;
            change = true;
        }
    if (!change)
        return false;
    memoriser(actif ? tr("Activer le clip") : tr("Désactiver le clip"));
    rafraichir();
    return true;
}

bool Moteur::reglerCouleur(int id, int couleur)
{
    couleur = std::clamp(couleur, 0, 8);
    bool change = false;
    for (int m : lies(id))
        if (const int i = indexDe(m); i >= 0 && m_clips[i].couleur != couleur) {
            m_clips[i].couleur = couleur;
            change = true;
        }
    if (!change)
        return false;
    memoriser(tr("Couleur du clip"));
    return true;
}

bool Moteur::renommer(int id, const QString &nom)
{
    const int i = indexDe(id);
    const QString n = nom.simplified();
    if (i < 0 || n.isEmpty() || m_clips[i].nom == n)
        return false;
    m_clips[i].nom = n;
    memoriser(tr("Renommer le clip"));
    return true;
}

bool Moteur::reglerCanaux(int id, int canaux)
{
    if (clipVerrouille(id))
        return false;
    canaux = std::clamp(canaux, 0, 3);
    bool change = false;
    for (int m : lies(id))
        if (const int i = indexDe(m); i >= 0 && m_clips[i].estSon && m_clips[i].canaux != canaux) {
            m_clips[i].canaux = canaux;
            change = true;
        }
    if (!change)
        return false;
    memoriser(tr("Canaux du son"));
    rafraichir();
    return true;
}

bool Moteur::reglerPisteSon(int id, int piste)
{
    if (clipVerrouille(id))
        return false;
    bool change = false;
    for (int m : lies(id)) {
        const int i = indexDe(m);
        if (i < 0 || !m_clips[i].estSon || m_clips[i].contenu || m_clips[i].pisteSon == piste || pistesson::canaux(m_clips[i].chemin, piste) <= 0)
            continue;
        Clip c = m_clips[i];
        if (pistesson::canaux(c.chemin, piste) != pistesson::canaux(c.chemin, c.pisteSon)) {
            if (c.mix.seuls && lies(id).size() > 2)
                return false; // canaux séparés en plusieurs clips : ils joueraient tous le même son
            c.mix = {}; // les canaux ne sont plus les mêmes
        }
        c.pisteSon = piste;
        c.source = creerSource(c);
        if (!c.source || !c.source->is_valid())
            continue;
        m_clips[i] = c;
        change = true;
    }
    if (!change)
        return false;
    memoriser(tr("Piste de son du fichier"));
    rafraichir();
    return true;
}

bool Moteur::reglerMix(int id, const ReglageCanaux &r)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0 || versPose(m_clips[i]).nombreCanaux() <= 2)
        return false;
    ReglageCanaux n = r.neutre() ? ReglageCanaux{} : r;
    for (double &db : n.db)
        db = std::clamp(db, VOLUME_MIN, VOLUME_MAX);
    if (m_clips[i].mix == n)
        return false;
    m_clips[i].mix = n;
    memoriser(tr("Régler les canaux du son"), QStringLiteral("mix:%1").arg(id));
    return true;
}

QVector<int> Moteur::separerCanaux(int id)
{
    const int i0 = indexDe(id);
    const int n = i0 >= 0 ? versPose(m_clips[i0]).nombreCanaux() : 0;
    if (n <= 2 || clipVerrouille(id) || m_clips[i0].contenu)
        return {};
    const Clip origine = m_clips[i0];
    const QStringList noms = pistesson::nomsCanaux(n);
    const int lien = origine.lien ? origine.lien : m_prochainId++;
    QVector<int> ids;
    int place = indexPiste(origine.piste);
    const PisteInfo modele = m_pistes[place]; // même égaliseur, même son coupé
    for (int k = 0; k < n; ++k) {
        Clip c = origine;
        c.lien = lien; // l'image et les canaux restent ensemble (« Délier » pour les séparer)
        c.mix.seuls = 1u << k;
        c.mix.muets &= ~(1u << k); // un canal coupé avant garde son silence par son volume
        if (!origine.mix.entendu(k)) {
            c.mix.db.resize(std::max(int(c.mix.db.size()), k + 1));
            c.mix.db[k] = VOLUME_MIN;
        }
        c.nom = noms.value(k) + QStringLiteral(" · ") + origine.nom;
        if (k == 0) {
            m_clips[i0] = c;
        } else {
            PisteInfo p = modele;
            p.id = m_prochainId++;
            p.angle = 0;
            m_pistes.insert(++place, p);
            c.id = m_prochainId++;
            c.piste = p.id;
            m_clips << c;
        }
        ids << c.id;
    }
    nommerPistes();
    nettoyerTransitions();
    memoriser(tr("Séparer les canaux"));
    rafraichir();
    return ids;
}

// Le clip passe d'un fichier à un autre qui montre la même chose « delta » images plus loin : sa partie visible et ses
// images clés suivent.
template <class C> static void decalerImages(C &c, int delta)
{
    c.entree += delta;
    c.sortie += delta;
    for (Cles &k : c.effets.cles) {
        Cles n;
        for (auto it = k.cbegin(); it != k.cend(); ++it)
            n.insert(it.key() + delta, it.value());
        k = n;
    }
}

bool Moteur::lierMotion(int id, const LienMotion &lien)
{
    const int rang = indexDe(id);
    Clip *c = rang < 0 ? nullptr : &m_clips[rang];
    if (!c || c->estTitre || c->estSon || c->estImage || c->contenu || clipVerrouille(id))
        return false;
    c->motion = lien;
    memoriser(tr("Modifier dans Pixane Motion"));
    rafraichir();
    return true;
}

int Moteur::remplacerParMotion(const QString &projet, const QString &rendu, const QString &empreinte, int *refuses)
{
    Mlt::Producer essai(*m_profil, rendu.toUtf8().constData());
    if (!essai.is_valid())
        return 0;
    const int longueur = std::max(1, imagesreelles::corriger(rendu, m_profil->fps(), essai.get_length()));
    int n = 0, non = 0;
    auto faire = [&](Clip &c) {
        if (c.estTitre || c.estSon || c.motion.vide() || QFileInfo(c.motion.projet) != QFileInfo(projet))
            return false;
        Clip x = c;
        if (QFileInfo(x.chemin) == QFileInfo(x.motion.origine))
            decalerImages(x, -x.motion.decalage);
        // rallongé au-delà de la marge, vitesse changée depuis, ou composition raccourcie dans Pixane Motion
        if (x.entree < 0 || x.sortie >= longueur || std::abs(x.vitesse - 1) > 1e-6 || x.inverse || x.figee >= 0) {
            ++non;
            return false;
        }
        x.chemin = rendu;
        x.motion.empreinte = empreinte;
        x.dureeFichier = x.dureeSource = longueur;
        x.source = creerSource(x);
        c = x;
        ++n;
        return true;
    };
    std::function<std::shared_ptr<const Contenu>(const std::shared_ptr<const Contenu> &)> dansContenu =
        [&](const std::shared_ptr<const Contenu> &ancien) {
            auto nv = std::make_shared<Contenu>(*ancien);
            bool fait = false;
            for (Clip &c : nv->clips) {
                if (c.contenu) {
                    const auto x = dansContenu(c.contenu);
                    fait = fait || x != c.contenu;
                    c.contenu = x;
                } else {
                    fait = faire(c) || fait;
                }
            }
            return fait ? std::shared_ptr<const Contenu>(nv) : ancien;
        };
    for (Clip &c : m_clips) {
        if (c.contenu)
            c.contenu = dansContenu(c.contenu);
        else
            faire(c);
    }
    if (refuses)
        *refuses = non;
    if (!n)
        return 0;
    nettoyerTransitions();
    memoriser(tr("Mettre à jour depuis Pixane Motion"));
    rafraichir();
    return n;
}

bool Moteur::revenirOrigine(int id)
{
    const int rang = indexDe(id);
    Clip *c = rang < 0 ? nullptr : &m_clips[rang];
    if (!c || c->motion.vide() || clipVerrouille(id) || !QFileInfo::exists(c->motion.origine))
        return false;
    Clip x = *c;
    if (QFileInfo(x.chemin) != QFileInfo(x.motion.origine)) {
        Mlt::Producer essai(*m_profil, x.motion.origine.toUtf8().constData());
        if (!essai.is_valid())
            return false;
        const int longueur = std::max(1, imagesreelles::corriger(x.motion.origine, m_profil->fps(), essai.get_length()));
        const double v = std::abs(x.vitesse - 1) > 1e-6 || x.inverse ? x.vitesse : 1.0;
        decalerImages(x, int(std::lround(x.motion.decalage / v)));
        if (x.figee >= 0)
            x.figee = std::min(x.figee + x.motion.decalage, longueur - 1);
        x.chemin = x.motion.origine;
        x.dureeFichier = longueur;
        if (x.figee < 0) {
            x.dureeSource = std::max(1, int(std::floor(longueur / v)));
            x.entree = std::min(x.entree, x.dureeSource - 1);
            x.sortie = std::clamp(x.sortie, x.entree, x.dureeSource - 1);
        }
    }
    x.motion = {};
    x.source = creerSource(x);
    *c = x;
    nettoyerTransitions();
    memoriser(tr("Revenir au clip d'origine"));
    rafraichir();
    return true;
}

int Moteur::remplacerFichier(const QString &ancien, const QString &nouveau, int id)
{
    const QString a = QFileInfo(ancien).absoluteFilePath();
    Mlt::Producer essai(*m_profil, nouveau.toUtf8().constData());
    if (!essai.is_valid())
        return 0;
    const int longueur = std::max(1, imagesreelles::corriger(nouveau, m_profil->fps(), essai.get_length()));
    int n = 0;
    const QVector<int> seulement = id ? membres(id) : QVector<int>();
    // dans un élément fusionné : le contenu est refait avec le nouveau fichier (la place des clips ne change pas)
    std::function<std::shared_ptr<const Contenu>(const std::shared_ptr<const Contenu> &)> dansContenu =
        [&](const std::shared_ptr<const Contenu> &ancienContenu) {
            auto nv = std::make_shared<Contenu>(*ancienContenu);
            int faits = 0;
            for (Clip &c : nv->clips) {
                if (c.contenu) {
                    const auto x = dansContenu(c.contenu);
                    faits += x != c.contenu;
                    c.contenu = x;
                } else if (!c.estTitre && !c.chemin.isEmpty() && QFileInfo(c.chemin).absoluteFilePath() == a) {
                    if (c.nom == QFileInfo(ancien).fileName())
                        c.nom = QFileInfo(nouveau).fileName();
                    c.chemin = nouveau;
                    if (!c.estImage && c.figee < 0) {
                        const bool vitesse = std::abs(c.vitesse - 1) > 1e-6 || c.inverse;
                        c.dureeFichier = longueur;
                        c.dureeSource = std::max(1, int(std::floor(longueur / (vitesse ? c.vitesse : 1.0))));
                        c.entree = std::min(c.entree, c.dureeSource - 1);
                        c.sortie = std::clamp(c.sortie, c.entree, c.dureeSource - 1);
                    }
                    if (c.pisteSon > 0 && !pistesson::canaux(nouveau, c.pisteSon))
                        c.pisteSon = 0;
                    c.source = creerSource(c);
                    ++faits;
                    ++n;
                }
            }
            return faits ? std::shared_ptr<const Contenu>(nv) : ancienContenu;
        };
    for (Clip &c : m_clips) {
        if (c.contenu && (!id || seulement.contains(c.id)))
            c.contenu = dansContenu(c.contenu);
        if (c.estTitre || c.chemin.isEmpty() || QFileInfo(c.chemin).absoluteFilePath() != a || (id && !seulement.contains(c.id)))
            continue;
        const bool entier = c.entree == 0 && c.sortie >= c.dureeSource - 1;
        if (c.nom == QFileInfo(ancien).fileName())
            c.nom = QFileInfo(nouveau).fileName();
        c.chemin = nouveau;
        if (!c.estImage && c.figee < 0) {
            // nouvelle durée du fichier (l'animation a pu être allongée ou raccourcie)
            const bool vitesse = std::abs(c.vitesse - 1) > 1e-6 || c.inverse;
            c.dureeFichier = longueur;
            c.dureeSource = std::max(1, int(std::floor(longueur / (vitesse ? c.vitesse : 1.0))));
            c.entree = std::min(c.entree, c.dureeSource - 1);
            c.sortie = std::clamp(entier ? c.dureeSource - 1 : c.sortie, c.entree, c.dureeSource - 1);
            if (const Clip *suivant = entier ? voisinApres(c.piste, c.id, c.debut) : nullptr)
                c.sortie = std::min(c.sortie, c.entree + std::max(1, suivant->debut - c.debut) - 1);
            c.ouverture.duree = std::min(c.ouverture.duree, c.duree());
            c.fermeture.duree = std::min(c.fermeture.duree, c.duree());
        }
        if (c.pisteSon > 0 && !pistesson::canaux(nouveau, c.pisteSon))
            c.pisteSon = 0;
        c.source = creerSource(c);
        ++n;
    }
    if (!n)
        return 0;
    nettoyerTransitions();
    memoriser(tr("Mettre à jour le fichier des clips"));
    rafraichir();
    return n;
}

void Moteur::couperSonLecture(bool coupe)
{
    if (m_sortie)
        m_sortie->set("volume", coupe || qEnvironmentVariableIsSet("PIXANE_ESSAI_SINGE") ? 0.0 : 1.0);
}

QStringList Moteur::sonsASeparer() const
{
    QStringList f;
    for (const Clip &c : tousLesClips())
        if (c.estSon && (!c.separation.isEmpty() || finSansVoix(c)) && !Separations::prete(pistesson::reference(c.chemin, c.pisteSon))
            && !f.contains(pistesson::reference(c.chemin, c.pisteSon)))
            f << c.chemin;
    return f;
}

QStringList Moteur::fichiersDetoures() const
{
    QStringList f;
    for (const Clip &c : tousLesClips())
        if (c.effets.detourer && !c.chemin.isEmpty() && !f.contains(c.chemin))
            f << c.chemin;
    return f;
}

void Moteur::reglerLumiere(const QString &lumiere)
{
    if (lumiere == m_lumiere)
        return;
    m_lumiere = lumiere;
    m_etatEnregistre = -1; // le projet est à enregistrer
    emit montageChange();
}

hdr::Controle Moteur::controleHdr() const
{
    hdr::Controle r;
    bool melange = false, mastering = true, cll = true, normal = false, nouvelles = false, converti = false; // nouvelles lumières
    const auto liste = clipsDeplies();
    for (const ClipPose &c : liste) {
        if (!c.actif || c.estSon || piste(c.piste).masquee)
            continue;
        const hdr::Infos i = c.estTitre || c.estImage ? hdr::Infos() : hdr::lire(c.chemin);
        if (i.genre.isEmpty()) { // titre, image, vidéo normale : calculés comme d'habitude, puis convertis en étant posés
            normal = true;
            nouvelles = nouvelles || c.effets.fusion > 0;
            if (c.effets.lumieresHdr > 0 && !c.estTitre) {
                converti = nouvelles = true;
            }
            continue;
        }
        // un effet peut éclaircir : les maximums mesurés dans le fichier ne valent plus
        nouvelles = nouvelles || c.effets.couleurs() || c.effets.style() || c.effets.pileActive() || c.effets.fusion > 0
                    || c.ouverture.genre == QLatin1String("film") || c.fermeture.genre == QLatin1String("film");
        normal = normal || c.ouverture.duree > 0 || c.fermeture.duree > 0; // fondu au blanc
        if (r.genre.isEmpty())
            r.genre = i.genre;
        melange = melange || i.genre != r.genre;
        // écran de référence : le plus lumineux ; s'il manque dans un fichier, rien n'est inventé
        if (i.mastering.isEmpty())
            mastering = false;
        else if (r.mastering.isEmpty()
                 || i.mastering.section(QLatin1Char(','), -1).toInt() > r.mastering.section(QLatin1Char(','), -1).toInt())
            r.mastering = i.mastering;
        if (i.maxCll <= 0)
            cll = false;
        r.maxCll = std::max(r.maxCll, i.maxCll);
        r.maxFall = std::max(r.maxFall, i.maxFall);
    }
    if (r.genre.isEmpty()) {
        if (converti) { // écran de référence : le nôtre (P3 D65, 0,0001 à 1000 nits), jamais dépassé par la conversion
            r.converti = true;
            r.genre = QStringLiteral("pq");
            r.mastering = QStringLiteral("34000,16000,13250,34500,7500,3000,15635,16450,1,10000000");
        }
    }
    if (melange) // HDR10 et HLG : le montage sort en HDR10, le HLG est converti (écran de référence de 1000 nits)
        r.genre = QStringLiteral("pq");
    if (!mastering)
        r.mastering.clear();
    if (!cll || nouvelles) {
        r.maxCll = r.maxFall = 0;
    } else if (normal && r.maxCll > 0) { // le blanc des éléments normaux vaut 203 nits
        r.maxCll = std::max(r.maxCll, 203);
        r.maxFall = std::max(r.maxFall, 203);
    }
    return r;
}

ControlePistes Moteur::controlePistes() const
{
    ControlePistes r;
    QVector<const Clip *> sons; // tous les clips de son actifs, même sur une piste coupée (signalée à part)
    QSet<int> pistesUtiles;     // pistes qui portent au moins un clip actif
    r.aucunSon = true;
    for (const Clip &c : m_clips) {
        if (!c.actif)
            continue;
        pistesUtiles.insert(c.piste);
        if (c.estSon) {
            sons << &c;
            if (!piste(c.piste).muette)
                r.aucunSon = false;
        }
    }
    for (const PisteInfo &p : m_pistes) {
        // multicaméra : les pistes des caméras sont masquées et coupées exprès
        if (p.angle > 0 || !pistesUtiles.contains(p.id))
            continue;
        if (p.video && p.masquee)
            r.masquees << p.nom;
        else if (!p.video && p.muette)
            r.coupees << p.nom;
    }
    for (const Clip &c : m_clips) {
        if (!c.actif || c.estSon || c.estTitre || c.estImage || c.figee >= 0 || c.chemin.isEmpty())
            continue;
        const PisteInfo p = piste(c.piste);
        if (p.masquee || p.angle > 0)
            continue;
        const bool sonore = std::any_of(sons.cbegin(), sons.cend(),
                                        [&c](const Clip *s) { return s->debut < c.fin() && s->fin() > c.debut; });
        if (const QString nom = QFileInfo(c.chemin).fileName(); !sonore && !r.videosSansSon.contains(nom))
            r.videosSansSon << nom;
    }
    // fichiers à plusieurs pistes de son : celles qui ne sont dans aucun clip ne seront pas exportées
    QMap<QString, QSet<int>> prises;
    for (const Clip *c : std::as_const(sons))
        if (!c->chemin.isEmpty() && !c->contenu)
            prises[c->chemin].insert(c->pisteSon);
    for (auto it = prises.cbegin(); it != prises.cend(); ++it) {
        const auto l = pistesson::de(it.key());
        if (l.size() <= it->size())
            continue;
        QStringList gardees;
        for (int k = 0; k < l.size(); ++k)
            if (it->contains(k))
                gardees << pistesson::format(l[k].canaux);
        r.autresSons << QStringLiteral("%1 (%2)").arg(QFileInfo(it.key()).fileName(), gardees.join(QStringLiteral(" + ")));
    }
    return r;
}

Moteur::SonCopiable Moteur::sonCopiable() const
{
    SonCopiable r;
    const double ips = m_profil && m_profil->fps() > 0 ? m_profil->fps() : 25.0;
    QVector<const Clip *> sons;
    for (const Clip &c : m_clips)
        if (c.estSon && c.actif && !piste(c.piste).muette) // désactivé : muet, comme un trou
            sons << &c;
    if (sons.isEmpty())
        return r;
    std::sort(sons.begin(), sons.end(), [](const Clip *a, const Clip *b) { return a->debut < b->debut; });
    for (int i = 0; i < sons.size(); ++i) {
        const Clip &c = *sons[i];
        if (c.chemin.isEmpty() || c.vitesse != 1 || c.inverse || c.figee >= 0 || c.volumeDb != 0
            || !c.pointsVolume.isEmpty() || !c.separation.isEmpty() || c.ouverture.duree > 0 || c.fermeture.duree > 0
            || c.pisteSon > 0 || !c.mix.neutre() || c.canaux > 0 || c.debruitage > 0 || !piste(c.piste).son.neutre()
            || std::any_of(c.effets.pile.cbegin(), c.effets.pile.cend(),
                           [](const EffetAjoute &a) { return a.actif && effets::estSon(a.id.toStdString()); }))
            return r;
        // le fondu de l'image liée s'applique aussi au son
        for (const Clip &l : m_clips)
            if (c.lien && l.lien == c.lien
                && ((l.ouverture.duree > 0 && l.ouverture.son) || (l.fermeture.duree > 0 && l.fermeture.son)))
                return r;
        // plusieurs morceaux : seulement s'ils se suivent exactement (clip coupé, rien d'enlevé)
        if (i > 0) {
            const Clip &p = *sons[i - 1];
            if (p.chemin != c.chemin || p.fin() != c.debut || p.sortie + 1 != c.entree)
                return r;
        }
    }
    for (const TransitionPose &t : calculerTransitions())
        for (const Clip *c : std::as_const(sons))
            if (t.gauche == c->id || t.droite == c->id)
                return r;
    r.fichier = sons.first()->chemin;
    r.entree = sons.first()->entree / ips;
    r.debut = sons.first()->debut / ips;
    r.duree = (sons.last()->sortie + 1 - sons.first()->entree) / ips;
    if (sons.first()->source) { // codec : celui du premier flux de son du fichier
        Mlt::Profile profil; // à part : Mlt::Profile ferme le profil qu'on lui donne
        Mlt::Producer p(profil, "avformat-novalidate", r.fichier.toUtf8().constData());
        p.probe();
        const int n = p.get_int("meta.media.nb_streams");
        for (int i = 0; i < n && r.codec.isEmpty(); ++i)
            if (QString::fromUtf8(p.get(QStringLiteral("meta.media.%1.stream.type").arg(i).toUtf8().constData()))
                == QLatin1String("audio"))
                r.codec = QString::fromUtf8(
                    p.get(QStringLiteral("meta.media.%1.codec.name").arg(i).toUtf8().constData()));
    }
    r.possible = !r.codec.isEmpty();
    return r;
}

QVector<texteefface::Travail> Moteur::textesAEnlever() const
{
    // un calcul par fichier de résultat (même fichier, mêmes zones) : la partie du fichier de tous ces clips
    QVector<texteefface::Travail> res;
    const double ips = m_profil && m_profil->fps() > 0 ? m_profil->fps() : 25.0;
    for (const Clip &c : tousLesClips()) {
        if (c.effets.textes.isEmpty() || c.chemin.isEmpty() || c.estTitre || c.estSon)
            continue;
        const ClipPose p = versPose(c);
        const double a = p.imageFichier(c.entree) / ips, b = p.imageFichier(c.sortie) / ips;
        QStringList avant;
        for (int k = 0; k < c.effets.textes.size(); ++k) {
            texteefface::Travail t;
            t.source = c.chemin;
            t.zones = c.effets.textes[k].zones;
            t.mode = c.effets.textes[k].mode;
            t.pinceau = c.effets.textes[k].pinceau;
            t.fichier = texteefface::chemin(c.chemin, c.effets.textes, k);
            t.t0 = std::min(a, b);
            t.t1 = std::max(a, b);
            t.debut = c.effets.textes[k].debut;
            t.fin = c.effets.textes[k].fin;
            t.suivi = c.effets.textes[k].suivi;
            t.fines = c.effets.textes[k].fines;
            if (!c.effets.textes[k].limiter(t.t0, t.t1))
                continue; // partie choisie hors de ce clip (coupé depuis) : rien à calculer
            t.avant = avant;
            t.interdits = texteefface::partiesSuivantes(c.effets.textes, k);
            avant << t.fichier;
            bool fusionne = false;
            for (auto &x : res)
                if (x.fichier == t.fichier) {
                    x.t0 = std::min(x.t0, t.t0);
                    x.t1 = std::max(x.t1, t.t1);
                    for (const QString &f : std::as_const(t.avant))
                        if (!x.avant.contains(f))
                            x.avant << f;
                    fusionne = true;
                }
            if (!fusionne)
                res << t;
        }
    }
    return res;
}

void Moteur::actualiser()
{
    reconstruire();
    rafraichir();
}

QVector<SousTitre> Moteur::sousTitres() const
{
    QVector<SousTitre> st;
    for (const Clip &c : tousLesClips()) {
        if (!c.estTitre || c.titre.modele != QLatin1String("legende"))
            continue;
        const PisteInfo p = piste(c.piste);
        if (p.masquee)
            continue;
        st << SousTitre{c.debut, c.fin(), c.titre.texte};
    }
    std::sort(st.begin(), st.end(), [](const SousTitre &a, const SousTitre &b) { return a.debut < b.debut; });
    return st;
}

Titre Moteur::styleSousTitres() const
{
    const Clip *premier = nullptr;
    const QVector<Clip> tous = tousLesClips(); // gardée : « premier » pointe dedans
    for (const Clip &c : tous)
        if (c.estTitre && c.titre.modele == QLatin1String("legende") && !piste(c.piste).masquee
            && (!premier || c.debut < premier->debut))
            premier = &c;
    Titre t = premier ? premier->titre : titres::parDefaut(QStringLiteral("legende"));
    t.texte.clear();
    t.mots.clear();
    return t;
}

int Moteur::reglerCouleursSousTitres(int piste, const QColor &texte, const QColor &contour, const QColor &chantee)
{
    int n = 0;
    commencerLot();
    for (const Clip &c : std::as_const(m_clips)) {
        if (!c.estTitre || c.titre.modele != QLatin1String("legende") || (piste && c.piste != piste))
            continue;
        Titre t = c.titre;
        t.couleur = texte;
        t.couleurContour = contour;
        t.couleurChantee = chantee;
        n += modifierTitre(c.id, t);
    }
    finirLot(tr("Couleurs des sous-titres"));
    return n;
}

QVector<int> Moteur::pistesSousTitres() const
{
    QVector<int> r;
    for (const Clip &c : m_clips)
        if (c.estTitre && c.titre.modele == QLatin1String("legende") && !r.contains(c.piste))
            r << c.piste;
    return r;
}

bool Moteur::modifierTitre(int id, const Titre &titre)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0 || !m_clips[i].estTitre || m_clips[i].titre == titre)
        return false;
    const Titre ancien = m_clips[i].titre;
    const bool nouveauModele = ancien.modele != titre.modele || ancien.definition != titre.definition;
    const bool nouveauStyle = titre.estClip() && ancien.estClip() && ancien.styleClip != titre.styleClip; // vinyle : plus long
    m_clips[i].titre = titre;
    m_clips[i].nom = titres::nomTitre(titre);
    if ((titres::defile(titre) || nouveauStyle)
        && (nouveauModele || m_clips[i].duree() == titres::dureeConseillee(ancien, tailleImage(), m_profil->fps()))) {
        // générique, texte défilant : assez long pour tout faire défiler (la durée suit le texte tant qu'elle n'a pas
        // été changée à la main), sans passer sur le clip suivant
        int duree = titres::dureeConseillee(titre, tailleImage(), m_profil->fps());
        if (const Clip *suivant = voisin(m_clips[i], false))
            duree = std::clamp(duree, 1, std::max(1, suivant->debut - m_clips[i].debut));
        m_clips[i].sortie = m_clips[i].entree + duree - 1;
    }
    memoriser(tr("Modifier un titre"), QStringLiteral("titre:%1").arg(id));
    return true;
}

int Moteur::indexDe(int id) const
{
    for (int i = 0; i < m_clips.size(); ++i)
        if (m_clips[i].id == id)
            return i;
    return -1;
}

QVector<int> Moteur::membres(int id) const
{
    const int i = indexDe(id);
    if (i < 0)
        return {};
    if (!m_clips[i].lien)
        return {id};
    QVector<int> l;
    for (const Clip &c : m_clips)
        if (c.lien == m_clips[i].lien)
            l << c.id;
    return l;
}

QVector<int> Moteur::lies(int id) const
{
    return membres(id);
}

void Moteur::trier()
{
    std::stable_sort(m_clips.begin(), m_clips.end(), [this](const Clip &a, const Clip &b) {
        const int pa = indexPiste(a.piste), pb = indexPiste(b.piste);
        return pa != pb ? pa < pb : a.debut < b.debut;
    });
}

const Moteur::Clip *Moteur::voisinApres(int piste, int sauf, int debut) const
{
    const Clip *meilleur = nullptr;
    for (const Clip &x : m_clips)
        if (x.piste == piste && x.id != sauf && x.debut > debut && (!meilleur || x.debut < meilleur->debut))
            meilleur = &x;
    return meilleur;
}

const Moteur::Clip *Moteur::voisin(const Clip &c, bool gauche) const
{
    const Clip *meilleur = nullptr;
    for (const Clip &x : m_clips) {
        if (x.piste != c.piste || x.id == c.id)
            continue;
        if (gauche && x.fin() <= c.debut && (!meilleur || x.fin() > meilleur->fin()))
            meilleur = &x;
        if (!gauche && x.debut >= c.fin() && (!meilleur || x.debut < meilleur->debut))
            meilleur = &x;
    }
    return meilleur;
}

void Moteur::liberer(int piste, int debut, int fin, const QVector<int> &sauf)
{
    // comme en mode « écraser » : ce qui se trouve dans [debut, fin[ est raccourci, coupé ou retiré
    QVector<Clip> resultat;
    for (const Clip &c : std::as_const(m_clips)) {
        if (c.piste != piste || sauf.contains(c.id) || c.fin() <= debut || c.debut >= fin) {
            resultat << c;
            continue;
        }
        if (c.debut < debut) { // morceau avant la zone : garde l'ouverture
            Clip avant = c;
            avant.sortie = c.entree + (debut - c.debut) - 1;
            avant.fermeture = Fondu{};
            resultat << avant;
        }
        if (c.fin() > fin) { // morceau après la zone : garde la fermeture
            Clip apres = c;
            if (c.debut < debut) {
                apres.id = m_prochainId++; // le clip a été coupé en deux
                if (c.lien)
                    m_coupes << Coupe{c.lien, fin, apres.id};
                for (Trans &t : m_transitions)
                    if (t.gauche == c.id)
                        t.gauche = apres.id;
            }
            apres.entree = c.entree + (fin - c.debut);
            apres.debut = fin;
            apres.ouverture = Fondu{};
            resultat << apres;
        }
    }
    m_clips = resultat;
}

void Moteur::separerCoupes()
{
    const QVector<Coupe> coupes = std::exchange(m_coupes, {});
    QHash<QPair<int, int>, QVector<int>> groupes; // (ancien lien, coupe) -> morceaux de droite
    for (const Coupe &k : coupes) {
        // un clip lié passe encore d'un côté à l'autre (passage sans son : le son continue dessous) : tout reste lié
        const bool entier = std::any_of(m_clips.cbegin(), m_clips.cend(), [&k](const Clip &c) {
            return c.lien == k.lien && c.debut < k.fin && c.fin() > k.fin;
        });
        if (const int i = indexDe(k.droite); !entier && i >= 0 && m_clips[i].lien == k.lien)
            groupes[{k.lien, k.fin}] << k.droite;
    }
    for (const QVector<int> &ids : std::as_const(groupes)) {
        const int lien = ids.size() > 1 ? m_prochainId++ : 0;
        for (int id : ids)
            m_clips[indexDe(id)].lien = lien;
    }
}

void Moteur::nettoyerTransitions()
{
    QVector<Trans> gardees;
    for (const Trans &t : std::as_const(m_transitions)) {
        const int a = indexDe(t.gauche), b = indexDe(t.droite);
        if (a >= 0 && b >= 0 && m_clips[a].piste == m_clips[b].piste && m_clips[a].fin() == m_clips[b].debut)
            gardees << t;
    }
    for (Trans &t : gardees) { // jumelle disparue : plus de lien
        bool trouvee = false;
        for (const Trans &x : std::as_const(gardees))
            trouvee |= x.id == t.lien;
        if (!trouvee)
            t.lien = 0;
    }
    m_transitions = gardees;
}

bool Moteur::deplacer(int id, int debut, int pisteCible, const QVector<int> &avec)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0)
        return false;
    QVector<int> ms = membres(id);
    for (int a : avec)
        if (indexDe(a) >= 0)
            for (int m : membres(a))
                if (!ms.contains(m)) {
                    if (clipVerrouille(m))
                        return false;
                    ms << m;
                }
    int delta = std::max(0, debut) - m_clips[i].debut;
    for (int m : ms) // aucun clip lié ne passe avant le début du montage
        delta = std::max(delta, -m_clips[indexDe(m)].debut);
    int nouvellePiste = m_clips[i].piste;
    if (pisteCible >= 0 && indexPiste(pisteCible) >= 0 && pisteVideoId(pisteCible) == pisteVideoId(nouvellePiste))
        nouvellePiste = pisteCible;
    if (delta == 0 && nouvellePiste == m_clips[i].piste)
        return false;
    if (pisteVerrouillee(nouvellePiste))
        return false;
    // l'autre partie liée change aussi de piste du même nombre de rangs (si cette piste existe)
    const int decalageRang = rangPiste(nouvellePiste) - rangPiste(m_clips[i].piste);
    for (int m : ms) {
        Clip &c = m_clips[indexDe(m)];
        c.debut += delta;
        if (m == id) {
            c.piste = nouvellePiste;
        } else if (decalageRang != 0) {
            const bool video = pisteVideoId(c.piste);
            const int rang = std::max(0, rangPiste(c.piste) + decalageRang);
            const int autre = video ? pisteVideo(rang) : pisteAudio(rang);
            if (autre)
                c.piste = autre;
        }
    }
    for (int m : ms) {
        const Clip c = m_clips[indexDe(m)];
        liberer(c.piste, c.debut, c.fin(), ms);
    }
    trier();
    nettoyerTransitions();
    memoriser(tr("Déplacer un clip"));
    return true;
}

QVector<int> Moteur::dupliquer(int id, int debut, int pisteCible)
{
    QVector<int> poses;
    const int i = indexDe(id);
    if (i < 0)
        return poses;
    const QVector<int> ms = membres(id);
    int delta = std::max(0, debut) - m_clips[i].debut;
    for (int m : ms)
        delta = std::max(delta, -m_clips[indexDe(m)].debut);
    int nouvellePiste = m_clips[i].piste;
    if (pisteCible >= 0 && indexPiste(pisteCible) >= 0 && pisteVideoId(pisteCible) == pisteVideoId(nouvellePiste))
        nouvellePiste = pisteCible;
    const int decalageRang = rangPiste(nouvellePiste) - rangPiste(m_clips[i].piste);
    QVector<Clip> copies;
    QHash<int, int> liens;
    for (int m : ms) {
        Clip c = m_clips[indexDe(m)];
        c.debut += delta;
        if (m == id) {
            c.piste = nouvellePiste;
        } else if (decalageRang != 0) {
            const bool video = pisteVideoId(c.piste);
            const int rang = std::max(0, rangPiste(c.piste) + decalageRang);
            if (const int autre = video ? pisteVideo(rang) : pisteAudio(rang))
                c.piste = autre;
        }
        if (pisteVerrouillee(c.piste))
            return poses; // une piste verrouillée : rien n'est posé
        c.id = m_prochainId++;
        if (c.lien) {
            if (!liens.contains(c.lien))
                liens.insert(c.lien, m_prochainId++);
            c.lien = liens.value(c.lien);
        }
        if (m == id)
            copies.prepend(c);
        else
            copies << c;
    }
    for (const Clip &c : std::as_const(copies)) {
        liberer(c.piste, c.debut, c.fin(), {});
        m_clips << c;
        poses << c.id;
    }
    trier();
    nettoyerTransitions();
    memoriser(tr("Dupliquer un clip"));
    return poses;
}

int Moteur::rognageSeul(const Clip &c, bool gauche, int position) const
{
    if (gauche) {
        // pas avant le début du fichier, ni sur le clip précédent ; au moins une image
        int mini = c.debut - c.entree;
        if (const Clip *v = voisin(c, true))
            mini = std::max(mini, v->fin());
        return std::clamp(position, std::max(0, mini), c.fin() - 1);
    }
    // pas après la fin du fichier, ni sur le clip suivant
    int maxi = c.debut + (c.dureeSource - c.entree);
    if (const Clip *v = voisin(c, false))
        maxi = std::min(maxi, v->debut);
    return std::clamp(position, c.debut + 1, std::max(c.debut + 1, maxi));
}

int Moteur::rognageAutorise(int id, bool gauche, int position) const
{
    const int i = indexDe(id);
    if (i < 0)
        return position;
    if (clipVerrouille(id))
        return gauche ? m_clips[i].debut : m_clips[i].fin();
    const Clip &c = m_clips[i];
    const int bord = gauche ? c.debut : c.fin();
    // les clips liés dont le même bord est au même endroit sont rognés ensemble : la limite la plus stricte
    for (int passe = 0; passe < 2; ++passe)
        for (int m : membres(id)) {
            const Clip &x = m_clips[indexDe(m)];
            if ((gauche ? x.debut : x.fin()) == bord)
                position = rognageSeul(x, gauche, position);
        }
    return position;
}

bool Moteur::rogner(int id, bool gauche, int position)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0)
        return false;
    position = rognageAutorise(id, gauche, position);
    const int bord = gauche ? m_clips[i].debut : m_clips[i].fin();
    if (position == bord)
        return false;
    for (int m : membres(id)) {
        Clip &c = m_clips[indexDe(m)];
        if ((gauche ? c.debut : c.fin()) != bord)
            continue;
        if (gauche) {
            c.entree += position - c.debut;
            c.debut = position;
        } else {
            c.sortie = c.entree + (position - c.debut) - 1;
        }
    }
    nettoyerTransitions();
    memoriser(tr("Rogner un clip"));
    return true;
}

QVector<int> Moteur::clipsDepuis(int position, int piste) const
{
    QVector<int> l;
    for (const Clip &c : m_clips)
        if (c.debut >= position && (!piste || c.piste == piste) && !l.contains(c.id) && !clipVerrouille(c.id))
            for (int m : membres(c.id))
                if (!l.contains(m))
                    l << m;
    return l;
}

int Moteur::decalageAutorise(const QVector<int> &ids, int delta) const
{
    for (int id : ids) {
        const int i = indexDe(id);
        if (i < 0)
            continue;
        const Clip &c = m_clips[i];
        if (pisteVerrouillee(c.piste))
            return 0;
        if (delta < 0)
            delta = std::max(delta, -c.debut);
        for (const Clip &x : m_clips) { // les clips qui ne bougent pas, sur la même piste
            if (x.piste != c.piste || ids.contains(x.id))
                continue;
            if (delta < 0 && x.fin() <= c.debut)
                delta = std::max(delta, x.fin() - c.debut);
            if (delta > 0 && x.debut >= c.fin())
                delta = std::min(delta, x.debut - c.fin());
        }
    }
    return delta;
}

bool Moteur::decaler(const QVector<int> &ids, int delta)
{
    delta = decalageAutorise(ids, delta);
    if (delta == 0 || ids.isEmpty())
        return false;
    for (int id : ids)
        if (const int i = indexDe(id); i >= 0)
            m_clips[i].debut += delta;
    trier();
    nettoyerTransitions();
    memoriser(tr("Décaler des clips"));
    return true;
}

namespace {
// empreinte des places des clips : pour savoir si un lot a changé quelque chose
template<typename C>
QVector<qint64> places(const QVector<C> &clips)
{
    QVector<qint64> l;
    for (const C &c : clips)
        l << c.id << c.piste << c.debut << c.entree << c.sortie;
    return l;
}
} // namespace

bool Moteur::rognerDecaler(int id, bool gauche, int position)
{
    const int i = indexDe(id);
    if (i < 0 || clipVerrouille(id))
        return false;
    const Clip c = m_clips[i];
    const QVector<int> groupe = membres(id);
    // la suite : sur les pistes du clip et de ses liés, ce qui commence à sa fin ou après
    QVector<int> suite;
    for (int m : groupe) {
        const Clip &g = m_clips[indexDe(m)];
        for (const Clip &x : m_clips)
            if (x.piste == g.piste && x.debut >= c.fin() && !groupe.contains(x.id) && !suite.contains(x.id))
                for (int l : membres(x.id))
                    if (!suite.contains(l) && !groupe.contains(l))
                        suite << l;
    }
    const auto avant = places(m_clips);
    const auto transitions = m_transitions; // gardées : un trou passager ne doit pas les retirer
    commencerLot();
    if (!gauche) {
        const int d = position - c.fin();
        if (d > 0) {
            const int a = decalageAutorise(suite, d);
            decaler(suite, a);
            rogner(id, false, c.fin() + a);
            const int reel = m_clips[indexDe(id)].fin() - c.fin();
            if (reel < a)
                decaler(suite, reel - a);
        } else if (d < 0) {
            rogner(id, false, position);
            decaler(suite, m_clips[indexDe(id)].fin() - c.fin());
        }
    } else {
        const int k = position - c.debut; // > 0 : raccourcir par le début ; < 0 : allonger
        if (k > 0) {
            rogner(id, true, position);
            const int reel = m_clips[indexDe(id)].debut - c.debut;
            decaler(groupe, -reel);
            decaler(suite, -reel);
        } else if (k < 0) {
            int e = -k;
            for (int m : groupe) // pas avant le début du fichier
                if (const Clip &g = m_clips[indexDe(m)]; g.debut == c.debut)
                    e = std::min(e, g.entree);
            const int a = decalageAutorise(suite, e);
            decaler(suite, a);
            decaler(groupe, a);
            rogner(id, true, c.debut);
        }
    }
    m_transitions = transitions;
    if (places(m_clips) == avant) {
        finirLot(QString());
        return false;
    }
    finirLot(tr("Rogner en décalant la suite"));
    return true;
}

bool Moteur::deplacerCoupe(int gauche, int droite, int position)
{
    const int a = indexDe(gauche), b = indexDe(droite);
    if (a < 0 || b < 0 || clipVerrouille(gauche) || clipVerrouille(droite) || m_clips[a].piste != m_clips[b].piste
        || m_clips[a].fin() != m_clips[b].debut)
        return false;
    const int coupe = m_clips[a].fin();
    if (position == coupe)
        return false;
    const auto avant = places(m_clips);
    const auto transitions = m_transitions;
    commencerLot();
    if (position > coupe) { // le clip de droite raccourcit d'abord, puis celui de gauche s'allonge
        rogner(droite, true, position);
        const int p1 = m_clips[indexDe(droite)].debut;
        rogner(gauche, false, p1);
        const int p2 = m_clips[indexDe(gauche)].fin();
        if (p2 < p1)
            rogner(droite, true, p2);
    } else {
        rogner(gauche, false, position);
        const int p1 = m_clips[indexDe(gauche)].fin();
        rogner(droite, true, p1);
        const int p2 = m_clips[indexDe(droite)].debut;
        if (p2 > p1)
            rogner(gauche, false, p2);
    }
    m_transitions = transitions;
    if (places(m_clips) == avant) {
        finirLot(QString());
        return false;
    }
    finirLot(tr("Déplacer une coupe"));
    return true;
}

int Moteur::glissementAutorise(int id, int delta) const
{
    if (clipVerrouille(id))
        return 0;
    for (int m : membres(id)) {
        const int i = indexDe(m);
        if (i < 0)
            continue;
        const Clip &c = m_clips[i];
        if (c.estTitre || c.estImage || c.figee >= 0)
            return 0;
        delta = std::clamp(delta, -c.entree, std::max(0, c.dureeSource - 1 - c.sortie));
    }
    return delta;
}

bool Moteur::glisserContenu(int id, int delta)
{
    delta = glissementAutorise(id, delta);
    if (delta == 0)
        return false;
    for (int m : membres(id))
        if (const int i = indexDe(m); i >= 0) {
            m_clips[i].entree += delta;
            m_clips[i].sortie += delta;
        }
    memoriser(tr("Glisser le contenu du clip"));
    return true;
}

bool Moteur::couperA(int position, int idPrefere)
{
    if (couper(position, idPrefere).isEmpty())
        return false; // rien à couper (ou déjà coupé ici)
    memoriser(tr("Couper un clip"));
    return true;
}

QHash<int, int> Moteur::couper(int position, int idPrefere)
{
    QHash<int, int> droite;
    QVector<int> aCouper;
    const int p = indexDe(idPrefere);
    auto traverse = [this, position](const Clip &c) {
        return position > c.debut && position < c.fin() && !clipVerrouille(c.id);
    };
    if (p >= 0 && traverse(m_clips[p])) {
        for (int m : membres(idPrefere))
            if (traverse(m_clips[indexDe(m)]))
                aCouper << m;
    } else {
        for (const Clip &c : std::as_const(m_clips))
            if (traverse(c))
                aCouper << c.id;
    }
    if (aCouper.isEmpty())
        return droite;
    QHash<int, int> nouveauLien; // les morceaux de droite restent liés entre eux
    for (int id : std::as_const(aCouper)) {
        const int i = indexDe(id);
        Clip apres = m_clips[i];
        apres.id = m_prochainId++;
        apres.entree = m_clips[i].entree + (position - m_clips[i].debut);
        apres.debut = position;
        apres.ouverture = Fondu{};
        if (apres.lien) {
            if (!nouveauLien.contains(apres.lien))
                nouveauLien.insert(apres.lien, m_prochainId++);
            apres.lien = nouveauLien.value(apres.lien);
        }
        m_clips[i].sortie = apres.entree - 1;
        m_clips[i].fermeture = Fondu{};
        for (Trans &t : m_transitions)
            if (t.gauche == id)
                t.gauche = apres.id;
        droite.insert(id, apres.id);
        m_clips.insert(i + 1, apres);
    }
    trier();
    return droite;
}

bool Moteur::figerImage(int position, int idPrefere)
{
    // le clip vidéo sous la position : celui choisi (ou l'image de ses liés), sinon celui de la piste la plus haute
    auto convient = [position](const Clip &c) {
        return !c.estSon && !c.estTitre && !c.estImage && !c.contenu && c.figee < 0 && position >= c.debut && position < c.fin();
    };
    int id = 0;
    for (int m : membres(idPrefere))
        if (const int i = indexDe(m); i >= 0 && convient(m_clips[i]))
            id = m;
    if (!id)
        for (int k = int(m_pistes.size()) - 1; k >= 0 && !id; --k)
            for (const Clip &c : std::as_const(m_clips))
                if (c.piste == m_pistes[k].id && m_pistes[k].video && convient(c))
                    id = c.id;
    if (!id)
        return false;
    int cible = id;
    if (position > m_clips[indexDe(id)].debut)
        cible = couper(position, id).value(id);
    const int i = indexDe(cible);
    if (i < 0)
        return false;
    Clip &h = m_clips[i];
    const int ips = std::max(1, int(std::lround(m_profil->fps())));
    const int duree = h.duree();
    h.figee = int(std::lround(versPose(h).imageFichier(h.entree)));
    h.figee = std::clamp(h.figee, 0, std::max(0, h.dureeFichier - 1));
    h.vitesse = 1;
    h.inverse = false;
    // comme une photo : de quoi rallonger des deux côtés
    h.dureeSource = 3600 * ips;
    h.entree = h.dureeSource / 2;
    h.sortie = h.entree + duree - 1;
    h.pointsVolume.clear();
    h.source = creerSource(h);
    memoriser(tr("Figer l'image"));
    return true;
}

bool Moteur::reglerVitesse(int id, double vitesse, bool inverse)
{
    if (clipVerrouille(id))
        return false;
    vitesse = std::clamp(std::abs(vitesse), VITESSE_MIN, VITESSE_MAX);
    const QVector<int> ms = membres(id);
    if (ms.isEmpty())
        return false;
    bool change = false;
    for (int m : ms) {
        const Clip &c = m_clips[indexDe(m)];
        if (c.estTitre || c.estImage || c.contenu || c.figee >= 0 || c.dureeFichier <= 0)
            return false;
        change = change || std::abs(c.vitesse - vitesse) > 1e-6 || c.inverse != inverse;
    }
    if (!change)
        return false;

    struct Nouveau {
        int entree, sortie, dureeSource;
        QMap<int, double> points;
    };
    QHash<int, Nouveau> nouveaux;
    int duree = INT_MAX;
    for (int m : ms) {
        const Clip &c = m_clips[indexDe(m)];
        const double L = c.dureeFichier;
        // passage du fichier (en images à vitesse normale) gardé : [a, b[
        auto versFichier = [&](double k) { return c.inverse ? L - k * c.vitesse : k * c.vitesse; };
        auto depuisFichier = [&](double f) { return inverse ? (L - f) / vitesse : f / vitesse; };
        const double a = c.inverse ? versFichier(c.sortie + 1) : versFichier(c.entree);
        const double b = c.inverse ? versFichier(c.entree) : versFichier(c.sortie + 1);
        Nouveau n;
        n.dureeSource = std::max(1, int(std::floor(L / vitesse)));
        const double e = inverse ? depuisFichier(b) : depuisFichier(a);
        const double s = inverse ? depuisFichier(a) : depuisFichier(b);
        n.entree = std::clamp(int(std::lround(e)), 0, n.dureeSource - 1);
        n.sortie = std::clamp(int(std::lround(s)) - 1, n.entree, n.dureeSource - 1);
        for (auto it = c.pointsVolume.cbegin(); it != c.pointsVolume.cend(); ++it)
            n.points.insert(std::clamp(int(std::lround(depuisFichier(versFichier(it.key())))), 0, n.dureeSource - 1),
                            it.value());
        duree = std::min(duree, n.sortie - n.entree + 1);
        // plus long : jusqu'au clip suivant de la piste, pas plus loin
        for (const Clip &x : std::as_const(m_clips))
            if (x.piste == c.piste && x.debut > c.debut && !ms.contains(x.id))
                duree = std::min(duree, x.debut - c.debut);
        nouveaux.insert(m, n);
    }
    duree = std::max(1, duree);
    for (int m : ms) {
        Clip &c = m_clips[indexDe(m)];
        const Nouveau &n = nouveaux[m];
        c.vitesse = vitesse;
        c.inverse = inverse;
        c.dureeSource = n.dureeSource;
        c.entree = n.entree;
        c.sortie = std::min(n.dureeSource - 1, n.entree + duree - 1);
        c.pointsVolume = n.points;
        c.ouverture.duree = std::min(c.ouverture.duree, c.duree());
        c.fermeture.duree = std::min(c.fermeture.duree, c.duree());
        c.source = creerSource(c);
    }
    nettoyerTransitions();
    memoriser(tr("Changer la vitesse"));
    return true;
}

void Moteur::appliquerEffets(Mlt::Producer &p, const Effets &e, int debut, int duree, const QString &chemin, int entree)
{
    // images clés : images du clip (depuis son début) où MLT reçoit une valeur ; entre deux, MLT va en ligne droite,
    // donc les passages qui ne sont pas réguliers reçoivent une valeur à chaque image
    auto images = [&](const QStringList &noms) {
        QSet<int> s;
        for (const QString &n : noms) {
            const Cles c = e.cles.value(n);
            for (auto it = c.cbegin(); it != c.cend(); ++it) {
                const int k = it.key() - entree;
                s.insert(k);
                const auto suivante = std::next(it);
                if (suivante == c.cend() || it->forme == 0)
                    continue;
                const int fin = suivante.key() - entree;
                if (it->forme == 4)
                    s.insert(fin - 1);
                else
                    for (int j = k + 1; j < fin; ++j)
                        s.insert(j);
            }
        }
        // clés d'avant le début (clip coupé après elles) : MLT compterait une image négative depuis la fin ; leur valeur est
        // donnée à la première image
        if (std::any_of(s.cbegin(), s.cend(), [&](int k) { return debut + k < 0; })) {
            s.removeIf([&](int k) { return debut + k < 0; });
            s.insert(-debut);
        }
        QVector<int> v(s.cbegin(), s.cend());
        std::sort(v.begin(), v.end());
        return v;
    };
    // un réglage : valeur fixe, ou « image=valeur;… »
    auto regler = [&](Mlt::Filter &f, const char *nom, double fixe) {
        if (!e.aDesCles(QLatin1String(nom))) {
            f.set(nom, fixe);
            return;
        }
        QByteArray t;
        for (int k : images({QLatin1String(nom)}))
            t += QByteArray::number(debut + k) + '=' + QByteArray::number(e.a(QLatin1String(nom), entree + k), 'f', 4) + ';';
        t.chop(1);
        f.set(nom, t.constData());
    };
    if (e.debruit > 0.01) { // en premier : le bruit du fichier, avant les couleurs et le grain ajouté
        Mlt::Filter f(*m_profil, "avfilter.fftdnoiz"); // par transformée de Fourier, image par image (LGPL)
        if (f.is_valid()) {
            f.set("av.sigma", 1 + e.debruit * 0.14); // 1 (léger) à 15 (fort)
            p.attach(f);
        }
    }
    if (e.lumieresHdr > 0) { // clip normal converti en HDR : lumières étendues, exportation HDR seulement
        Mlt::Filter f(*m_profil, "pixane_hdr_etendre");
        f.set("nits", e.lumieresHdr);
        p.attach(f);
    }
    if (e.incruste()) { // avant les couleurs : la couleur du fond est celle du fichier
        Mlt::Filter f(*m_profil, "pixane_incrustation");
        f.set("incruster", e.incruster ? 1 : 0);
        f.set("couleur", e.couleurFond);
        regler(f, "tolerance", e.tolerance);
        regler(f, "douceur", e.douceurFond);
        regler(f, "debordement", e.reflet);
        f.set("masque", e.masque);
        f.set("masque_inverse", e.masqueInverse ? 1 : 0);
        regler(f, "masque_x", e.masqueX);
        regler(f, "masque_y", e.masqueY);
        regler(f, "masque_l", e.masqueL);
        regler(f, "masque_h", e.masqueH);
        regler(f, "masque_douceur", e.masqueDouceur);
        p.attach(f);
    }
    if (e.couleurs()) {
        Mlt::Filter f(*m_profil, "pixane_couleur");
        regler(f, "luminosite", e.luminosite);
        regler(f, "contraste", e.contraste);
        regler(f, "saturation", e.saturation);
        regler(f, "temperature", e.temperature);
        regler(f, "teinte", e.teinte);
        if (!e.ombres.neutre() || !e.moyens.neutre() || !e.lumieres.neutre()) {
            QByteArray r;
            for (const couleurs::Roue *w : {&e.ombres, &e.moyens, &e.lumieres})
                r += QByteArray::number(w->x, 'f', 4) + ' ' + QByteArray::number(w->y, 'f', 4) + ' '
                     + QByteArray::number(w->niveau, 'f', 3) + ' ';
            f.set("roues", r.trimmed().constData());
        }
        for (int k = 0; k < 4; ++k)
            if (e.courbes[k].size() >= 2)
                f.set(QByteArray("courbe").append(char('0' + k)).constData(), couleurs::ecrireCourbe(e.courbes[k]).c_str());
        if (!e.lut.isEmpty()) {
            f.set("lut", e.lut.toUtf8().constData());
            f.set("force_lut", e.forceLut);
        }
        p.attach(f);
    }
    if (e.style() && (e.flou > 0.01 || e.nettete > 0.01 || e.vignette > 0.01 || e.grain > 0.01 || e.glitch > 0.01
                      || !e.cles.isEmpty())) {
        Mlt::Filter f(*m_profil, "pixane_style");
        regler(f, "flou", e.flou);
        regler(f, "nettete", e.nettete);
        regler(f, "vignette", e.vignette);
        regler(f, "grain", e.grain);
        regler(f, "glitch", e.glitch);
        p.attach(f);
    }
    if (e.pileActive()) {
        std::vector<effets::Element> pile;
        QVector<int> rangs; // rang dans e.pile de chaque effet envoyé
        for (int r = 0; r < e.pile.size(); ++r) {
            const EffetAjoute &a = e.pile[r];
            if (a.actif && !effets::estSon(a.id.toStdString())) { // effets du son : sur la piste audio
                pile.push_back({a.id.toStdString(), std::vector<double>(a.valeurs.cbegin(), a.valeurs.cend())});
                rangs << r;
            }
        }
        if (!pile.empty()) {
            Mlt::Filter f(*m_profil, "pixane_pile");
            f.set("pile", effets::ecrirePile(pile).c_str());
            // images clés des réglages : « cle.<rang envoyé>.<réglage> » = « image=valeur;… » (images du montage)
            for (int j = 0; j < rangs.size(); ++j)
                for (int k = 0; k < e.pile[rangs[j]].valeurs.size(); ++k) {
                    const QString nom = cles::pile(rangs[j], k);
                    if (!e.aDesCles(nom))
                        continue;
                    QByteArray t;
                    for (int x : images({nom}))
                        t += QByteArray::number(debut + x) + '='
                             + QByteArray::number(cles::valeur(e.cles.value(nom), entree + x, e.pile[rangs[j]].valeurs[k]), 'f', 4) + ';';
                    t.chop(1);
                    f.set(QStringLiteral("cle.%1.%2").arg(j).arg(k).toUtf8().constData(), t.constData());
                }
            p.attach(f);
        }
    }
    if (e.miroir > 0) { // retourner l'image du fichier (avant le recadrage : les bords retirés restent ceux vus)
        Mlt::Filter f(*m_profil, "pixane_retourner");
        f.set("sens", e.miroir);
        p.attach(f);
    }
    if (e.recadre()) {
        Mlt::Filter f(*m_profil, "pixane_recadrage");
        regler(f, "gauche", e.gauche);
        regler(f, "droite", e.droite);
        regler(f, "haut", e.haut);
        regler(f, "bas", e.bas);
        p.attach(f);
    }
    const double k = facteurCadrage(e.cadrage, chemin); // remplir, taille d'origine
    if (e.cadre() || std::abs(k - 1) > 1e-4) {
        // notre filtre pixane_cadre (même réglages que « affine » de MLT, plus rapide) : l'image est posée dans un
        // rectangle, le reste transparent
        Mlt::Filter f(*m_profil, "pixane_cadre");
        if (!f.is_valid())
            return;
        // en % de l'image : juste aussi pour une exportation dans une autre taille
        auto rect = [k](double zoom, double x, double y, double opacite) {
            zoom *= k;
            auto pc = [](double v) { return QByteArray::number(std::abs(v) < 5e-4 ? 0.0 : v, 'f', 3) + '%'; };
            return pc((100 - zoom) / 2 + x) + ' ' + pc((100 - zoom) / 2 + y) + ' ' + pc(zoom) + ' ' + pc(zoom) + ' '
                   + QByteArray::number(std::clamp(opacite, 0.0, 100.0) / 100, 'f', 4);
        };
        QByteArray valeur = rect(e.zoom, e.x, e.y, 100);
        if (const QVector<int> v = images({"zoom", "x", "y"}); !v.isEmpty()) {
            valeur.clear();
            for (int i : v)
                valeur += QByteArray::number(debut + i) + '='
                          + rect(e.a(QStringLiteral("zoom"), entree + i), e.a(QStringLiteral("x"), entree + i),
                                 e.a(QStringLiteral("y"), entree + i), 100)
                          + ';';
            valeur.chop(1);
        } else if (e.anime && duree > 1)
            valeur = QByteArray::number(debut) + '=' + valeur + ';' + QByteArray::number(debut + duree - 1) + '='
                     + rect(e.zoomFin, e.xFin, e.yFin, 100);
        // « remplir » : recalculé par exportation::adapterTaille si l'export a d'autres proportions
        if (e.cadrage == QLatin1String("remplir")) {
            const QSizeF t = tailleAffichee(chemin);
            if (!t.isEmpty())
                f.set("pixane.rapport", t.width() / t.height());
        }
        f.set("transition.rect", valeur.constData());
        f.set("transition.fill", 1);
        f.set("transition.distort", 0);
        if (e.aDesCles(QStringLiteral("rotation"))) {
            QByteArray r;
            for (int i : images({"rotation"}))
                r += QByteArray::number(debut + i) + '=' + QByteArray::number(e.a(QStringLiteral("rotation"), entree + i), 'f', 3) + ';';
            r.chop(1);
            f.set("transition.fix_rotate_x", r.constData());
        } else {
            f.set("transition.fix_rotate_x", e.rotation);
        }
        f.set("background", "colour:0");
        // dessiné sur toute l'image du montage : sinon un clip en hauteur agrandi reste enfermé dans sa bande
        f.set("use_normalized", 1);
        p.attach(f);
    }
    if (std::abs(e.opacite - 100) > 0.01 || e.aDesCles(QStringLiteral("opacite"))) {
        Mlt::Filter f(*m_profil, "pixane_fondu");
        f.set("mode", "alpha");
        if (e.aDesCles(QStringLiteral("opacite"))) {
            QByteArray t;
            for (int k : images({"opacite"}))
                t += QByteArray::number(debut + k) + '=' + QByteArray::number(std::clamp(e.a(QStringLiteral("opacite"), entree + k), 0.0, 100.0) / 100, 'f', 4) + ';';
            t.chop(1);
            f.set("niveau", t.constData());
        } else {
            f.set("niveau", std::clamp(e.opacite, 0.0, 100.0) / 100);
        }
        p.attach(f);
    }
    if (e.fusion > 0) { // lu par le mélange des pistes (pixane_melange)
        Mlt::Filter f(*m_profil, "pixane_mode");
        f.set("mode", e.fusion);
        p.attach(f);
    }
}

QStringList modesFusion()
{
    auto tr = [](const char *t) { return QCoreApplication::translate("Moteur", t); };
    return {tr("Normal"),        tr("Écran (éclaircit, enlève le noir)"), tr("Addition (lumières, feu)"),
            tr("Produit (assombrit, enlève le blanc)"), tr("Incrustation (contraste)"), tr("Lumière douce"),
            tr("Lumière crue"),  tr("Éclaircir"), tr("Assombrir"), tr("Différence")};
}

void Moteur::fixerProfil(const QString &chemin)
{
    if (m_profilFixe || estImageFixe(chemin) || estFichierSon(chemin) || estAnimation(chemin))
        return;
    Mlt::Producer p(*m_profil, chemin.toUtf8().constData());
    if (!p.is_valid() || !aUnFlux(p, "video"))
        return;
    const double avant = m_profil->fps();
    m_profil->from_producer(p);
    couleursDuMontage(*m_profil);
    m_profil->set_explicit(1);
    m_profilFixe = true;
    if (std::abs(m_profil->fps() - avant) > 1e-6)
        cadenceChangee();
}

int Moteur::poserMulticam(const QStringList &fichiers, const QVector<int> &departs, int son, int position)
{
    if (fichiers.size() < 2 || departs.size() != fichiers.size())
        return 0;
    // une seule multicaméra à la fois : les anciennes pistes redeviennent ordinaires
    commencerLot();
    for (PisteInfo &p : m_pistes)
        p.angle = 0;
    QVector<int> idsVideo(fichiers.size(), 0), pistesV, pistesA;
    for (int k = 0; k < fichiers.size(); ++k) {
        pistesV << ajouterPiste(true);
        pistesA << ajouterPiste(false);
    }
    // la prise qui commence la première d'abord : sa place ne dépend pas de la cadence, que le premier clip vidéo
    // décide (montage vide)
    QVector<int> ordre(fichiers.size());
    std::iota(ordre.begin(), ordre.end(), 0);
    std::stable_sort(ordre.begin(), ordre.end(), [&departs](int a, int b) { return departs[a] < departs[b]; });
    const int premier = departs[ordre.first()];
    for (int k : std::as_const(ordre)) {
        const int pv = pistesV[k], pa = pistesA[k];
        m_pisteSonForcee = pa;
        const int decale = int(std::lround((departs[k] - premier) / 100.0 * m_profil->fps()));
        idsVideo[k] = poser(fichiers[k], position + decale, pv);
        m_pisteSonForcee = 0;
        m_pistes[indexPiste(pv)].angle = k + 1;
        m_pistes[indexPiste(pv)].masquee = true; // seul le résultat se voit
        m_pistes[indexPiste(pa)].muette = k != son; // le son d'une seule caméra
        bool aDuSon = false;
        for (const Clip &c : std::as_const(m_clips))
            aDuSon |= c.piste == pa;
        if (!aDuSon) // prise sans son : pas de piste audio vide
            supprimerPiste(pa);
    }
    int resultat = 0;
    const int i = indexDe(idsVideo.value(son));
    if (i >= 0) {
        resultat = ajouterPiste(true);
        m_pistes[indexPiste(resultat)].angle = -1;
        Clip c = m_clips[i];
        c.id = m_prochainId++;
        c.piste = resultat;
        c.lien = 0;
        m_clips << c;
    }
    finirLot(resultat ? tr("Multicaméra") : QString());
    return resultat;
}

int Moteur::nombreAngles() const
{
    int n = 0;
    bool resultat = false;
    for (const PisteInfo &p : m_pistes) {
        n = std::max(n, p.angle);
        resultat |= p.angle == -1;
    }
    return resultat ? n : 0;
}

int Moteur::pisteAngle(int angle) const
{
    for (const PisteInfo &p : m_pistes)
        if (p.angle == angle && p.video)
            return p.id;
    return 0;
}

int Moteur::clipAngle(int angle, int position) const
{
    const int piste = pisteAngle(angle);
    for (const Clip &c : m_clips)
        if (piste && c.piste == piste && !c.estSon && c.debut <= position && position < c.fin())
            return c.id;
    return 0;
}

int Moteur::angleA(int position) const
{
    const int r = clipAngle(-1, position);
    if (!r)
        return 0;
    const Clip &c = m_clips[indexDe(r)];
    for (int a = 1; a <= nombreAngles(); ++a) {
        const int id = clipAngle(a, position);
        if (id) {
            const Clip &x = m_clips[indexDe(id)];
            if (x.chemin == c.chemin && x.debut - x.entree == c.debut - c.entree)
                return a;
        }
    }
    return 0;
}

bool Moteur::basculerAngle(int angle, int position)
{
    const int resultat = pisteAngle(-1), ia = indexDe(clipAngle(angle, position));
    if (!resultat || ia < 0 || angleA(position) == angle)
        return false;
    const Clip a = m_clips[ia];
    // jusqu'au changement d'angle suivant (la fin du morceau montré), sans dépasser la prise
    int fin = a.fin();
    const int ir = indexDe(clipAngle(-1, position));
    if (ir >= 0) {
        fin = std::min(fin, m_clips[ir].fin());
    } else {
        for (const Clip &c : std::as_const(m_clips))
            if (c.piste == resultat && c.debut > position)
                fin = std::min(fin, c.debut);
    }
    if (fin <= position)
        return false;
    Clip c = a;
    c.id = m_prochainId++;
    c.piste = resultat;
    c.lien = 0;
    c.debut = position;
    c.entree = a.entree + (position - a.debut);
    c.sortie = c.entree + (fin - position) - 1;
    c.ouverture = Fondu{};
    c.fermeture = Fondu{};
    liberer(resultat, position, fin, {});
    m_clips << c;
    trier();
    nettoyerTransitions();
    memoriser(tr("Changer d'angle (caméra %1)").arg(angle));
    return true;
}

int Moteur::longueurMorceau() const
{
    return std::max(10, int(std::lround(4 * (m_profil->fps() > 0 ? m_profil->fps() : 25))));
}

int Moteur::nombreMorceaux() const
{
    const int d = m_tracteur ? duree() : 0;
    return d > 0 ? (d + longueurMorceau() - 1) / longueurMorceau() : 0;
}

bool Moteur::morceauCharge(int k) const
{
    const int a = k * longueurMorceau(), b = a + longueurMorceau();
    QVector<const Clip *> images;
    for (const Clip &c : m_clips) {
        if (c.fin() < a || c.debut >= b)
            continue;
        if (c.estSon) {
            if (c.debruitage > 0 || !c.mix.neutre() || std::abs(c.vitesse - 1) > 1e-6 || !c.separation.isEmpty())
                return true;
            continue;
        }
        if (!piste(c.piste).masquee)
            images << &c;
        if (c.contenu || c.estTitre || !c.effets.neutres() || std::abs(c.vitesse - 1) > 1e-6 || c.inverse || c.figee >= 0
            || c.ouverture.duree > 0 || c.fermeture.duree > 0)
            return true;
    }
    for (const Trans &t : m_transitions)
        for (const Clip *c : std::as_const(images))
            if (c->id == t.gauche || c->id == t.droite)
                return true;
    // plusieurs images l'une sur l'autre au même moment
    for (int i = 0; i < images.size(); ++i)
        for (int j = i + 1; j < images.size(); ++j)
            if (images[i]->piste != images[j]->piste && images[i]->debut <= images[j]->fin() && images[j]->debut <= images[i]->fin())
                return true;
    return false;
}

QSize Moteur::tailleApercuCalcule() const
{
    // qualité choisie : cette taille-là, pas plus petit ; automatique : la moitié au-delà de 1280 de large ; tailles paires
    QSize t = tailleImage();
    if (!m_qualiteAuto)
        t = QSize(t.width() / m_qualite, t.height() / m_qualite);
    while (m_qualiteAuto && t.width() > 1280)
        t /= 2;
    return QSize(std::max(16, t.width() / 2 * 2), std::max(16, t.height() / 2 * 2));
}

QByteArray Moteur::empreinteMorceau(int k) const
{
    const int a = k * longueurMorceau(), b = std::min(a + longueurMorceau(), duree());
    if (k < 0 || a >= b)
        return {};
    QCryptographicHash h(QCryptographicHash::Sha1);
    auto fichier = [&h](const QString &f) { // un fichier qui change (ou un calcul de l'IA qui finit) change l'empreinte
        const QFileInfo i(f);
        h.addData(f.toUtf8());
        h.addData(QByteArray::number(i.size()) + '/' + QByteArray::number(i.lastModified().toMSecsSinceEpoch()));
    };
    h.addData(QByteArray("v3 ") + QByteArray::number(a) + ' ' + QByteArray::number(b) + ' '
              + QByteArray::number(m_profil->width()) + 'x' + QByteArray::number(m_profil->height()) + ' '
              + QByteArray::number(m_profil->frame_rate_num()) + '/' + QByteArray::number(m_profil->frame_rate_den()));
    const QSize t = tailleApercuCalcule();
    h.addData(QByteArray::number(t.width()) + 'x' + QByteArray::number(t.height()));
    if (!m_qualiteAuto && !copiesPourApercu())
        h.addData("originaux"); // pas fait à partir des copies allégées
    for (const Clip &c : m_clips)
        if (c.estSon && c.fermeture.duree > 0 && c.fermeture.courbe == Fondu::DOUCE && c.fermeture.resonance > 0
            && c.fin() - c.fermeture.duree < b && c.fin() + int(2 * m_profil->fps()) > a)
            return {}; // l'écho d'une fin douce vient du son d'avant : jamais calculé par morceaux
    const QJsonObject tout = versJson(QString());
    h.addData(QJsonDocument(tout.value("pistes").toArray()).toJson(QJsonDocument::Compact));
    QSet<int> ici;
    for (const QJsonValue &v : tout.value("clips").toArray()) {
        const QJsonObject o = v.toObject();
        const int debut = o.value("debut").toInt(), id = o.value("id").toInt();
        const int i = indexDe(id);
        if (i < 0)
            continue;
        const Clip &c = m_clips[i];
        // les clips du morceau, et ceux qui le touchent par une transition (marge d'une seconde)
        const int marge = int(m_profil->fps()) + 1;
        if (c.fin() < a - marge || debut >= b + marge)
            continue;
        ici.insert(id);
        h.addData(QJsonDocument(o).toJson(QJsonDocument::Compact));
        for (const Clip &x : c.contenu ? deplier(c) : QVector<Clip>()) { // fichiers et calculs de ses clips
            for (const Clip &y : x.contenu ? deplier(x) : QVector<Clip>{x}) {
                if (!y.chemin.isEmpty())
                    fichier(y.chemin);
                if (y.effets.detourer) {
                    if (!detourage::pret(y.chemin))
                        return {};
                    fichier(detourage::cheminMasque(y.chemin));
                }
                for (int r = 0; r < y.effets.textes.size(); ++r)
                    fichier(texteefface::chemin(y.chemin, y.effets.textes, r));
                if (!y.effets.lut.isEmpty())
                    fichier(y.effets.lut);
            }
        }
        if (!c.estTitre && !c.contenu)
            fichier(c.chemin);
        if (c.estSon && (!c.separation.isEmpty() || finSansVoix(c))) { // voix pas encore séparée : le morceau garderait l'ancien son
            const QString f = Separations::fichier(pistesson::reference(c.chemin, c.pisteSon),
                                                   c.separation.isEmpty() ? QStringLiteral("sans_voix") : c.separation);
            if (f.isEmpty())
                return {};
            fichier(f);
        }
        if (c.effets.detourer)
            fichier(detourage::cheminMasque(c.chemin));
        for (int r = 0; r < c.effets.textes.size(); ++r)
            fichier(texteefface::chemin(c.chemin, c.effets.textes, r));
        if (!c.effets.lut.isEmpty())
            fichier(c.effets.lut);
        // calculs de l'IA pas encore finis (détourage) : le morceau sera calculé plus tard
        if (c.effets.detourer && !detourage::pret(c.chemin))
            return {};
    }
    for (const QJsonValue &v : tout.value("transitions").toArray())
        if (ici.contains(v.toObject().value("gauche").toInt()) || ici.contains(v.toObject().value("droite").toInt()))
            h.addData(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
    return h.result().toHex();
}

QString Moteur::fichierMorceau(int k) const
{
    const QByteArray e = empreinteMorceau(k);
    return e.isEmpty() ? QString() : dossiers::travail(QStringLiteral("apercu")) + QLatin1Char('/') + QString::fromLatin1(e) + QStringLiteral(".mkv");
}

Mlt::Producer &Moteur::lecteur() const
{
    return m_lecture ? static_cast<Mlt::Producer &>(*m_lecture) : static_cast<Mlt::Producer &>(*m_tracteur);
}

void Moteur::rafraichirApercu()
{
    majLecture();
    if (m_sortie) {
        lecteur().seek(m_position);
        rafraichir();
    }
}

void Moteur::lacherApercu()
{
    majLecture(true);
}

// Fichiers MJPEG de Pixane Video (aperçu calculé, copies allégées sans carte NVIDIA) : écrits avec les couleurs du montage
// (709), mais un JPEG se dit toujours en 601 : l'orange ressortait plus terne en lecture. Relus avec les bonnes couleurs.
static void couleursMjpeg(Mlt::Producer &p, int espace)
{
    p.set("force_colorspace", espace);
}

void Moteur::majLecture(bool sans)
{
    // morceaux prêts : le fichier calculé pour le contenu actuel existe
    const int n = nombreMorceaux(), lm = longueurMorceau();
    QVector<bool> prets(n, false);
    QVector<QString> fichiers(n);
    bool aucun = true;
    const QString dossier = dossiers::travail(QStringLiteral("apercu"));
    if (!sans && n > 0 && QDir(dossier).entryList({QStringLiteral("*.mkv")}, QDir::Files).size() > 0)
        for (int k = 0; k < n; ++k) {
            const QString f = fichierMorceau(k);
            if (!f.isEmpty() && QFileInfo(f).size() > 0) {
                prets[k] = true;
                fichiers[k] = f;
                aucun = false;
            }
        }
    const bool voulu = !aucun && !m_arret; // à l'arrêt : le montage lui-même, en pleine qualité
    const bool change = prets != m_prets || voulu != bool(m_lecture);
    m_prets = prets;
    std::unique_ptr<Mlt::Playlist> lecture;
    std::vector<std::unique_ptr<Mlt::Producer>> morceaux;
    if (voulu) {
        lecture = std::make_unique<Mlt::Playlist>(*m_profil);
        const int d = duree();
        for (int k = 0; k < n;) {
            const int a = k * lm;
            if (prets[k]) {
                auto p = std::make_unique<Mlt::Producer>(*m_profil, fichiers[k].toUtf8().constData());
                couleursMjpeg(*p, m_profil->colorspace());
                const int longueur = std::min(lm, d - a);
                if (p->is_valid() && p->get_length() >= longueur - 1) {
                    lecture->append(*p, 0, longueur - 1);
                    morceaux.push_back(std::move(p));
                    ++k;
                    continue;
                }
                prets[k] = false;
                m_prets[k] = false;
            }
            int j = k; // morceaux non calculés qui se suivent : une seule coupe du montage
            while (j < n && !prets[j])
                ++j;
            const int b = std::min(j * lm, d);
            lecture->append(*m_tracteur, a, b - 1);
            k = j;
        }
    }
    if (!change && !(m_lecture && lecture))
        return;
    const bool enMarche = m_sortie && !m_sortie->is_stopped();
    if (m_sortie) {
        const double vitesse = lecteur().get_speed();
        if (enMarche)
            m_sortie->stop();
        if (m_mesureNiveau)
            lecteur().detach(*m_mesureNiveau);
        m_lecture = std::move(lecture);
        m_morceaux = std::move(morceaux);
        if (m_mesureNiveau && m_mesureNiveau->is_valid())
            lecteur().attach(*m_mesureNiveau);
        m_sortie->connect(lecteur());
        lecteur().set_speed(vitesse);
        lecteur().seek(m_position);
        if (enMarche)
            m_sortie->start();
    } else {
        m_lecture = std::move(lecture);
        m_morceaux = std::move(morceaux);
    }
    if (change)
        emit apercuChange();
}

void Moteur::changerFormat(QSize taille)
{
    m_lecteursImages.clear();
    if (taille.width() < 16 || taille.height() < 16)
        return;
    const int l = taille.width() / 2 * 2, h = taille.height() / 2 * 2; // tailles paires (encodeurs)
    const int d = std::gcd(l, h);
    m_profil->set_width(l);
    m_profil->set_height(h);
    m_profil->set_sample_aspect(1, 1);
    m_profil->set_display_aspect(l / d, h / d);
    m_profil->set_explicit(1);
    m_profilFixe = true;
    m_etatEnregistre = -1; // le projet est à enregistrer
    appliquerTailleSortie(); // la sortie de l'aperçu a gardé l'ancienne taille d'image : la lui donner, sinon pas de bandes
    reconstruire();
    rafraichir();
    emit montageChange(); // la taille affichée en bas à droite suit (sinon : encore l'ancienne)
}

int Moteur::ipsNum() const { return m_profil->frame_rate_num(); }
int Moteur::ipsDen() const { return std::max(1, m_profil->frame_rate_den()); }

bool Moteur::reglerMontage(QSize taille, int ipsNum, int ipsDen, bool automatique)
{
    ipsNum = std::max(1, ipsNum);
    ipsDen = std::max(1, ipsDen);
    const int l = std::max(16, taille.width()) / 2 * 2, h = std::max(16, taille.height()) / 2 * 2; // tailles paires
    if (m_clips.isEmpty()) { // montage vide : tout peut changer ; la sortie repart avec le nouveau profil
        if (m_sortie) {
            m_ecoute.reset();
            m_sortie->stop();
            m_sortie.reset();
        }
        m_lecteursImages.clear();
        m_titresPrets.clear();
        m_figees.clear();
        const int d = std::gcd(l, h);
        m_profil->set_width(l);
        m_profil->set_height(h);
        const double avant = m_profil->fps();
        m_profil->set_frame_rate(ipsNum, ipsDen);
        m_profil->set_sample_aspect(1, 1);
        m_profil->set_display_aspect(l / d, h / d);
        m_profil->set_progressive(1);
        m_profil->set_explicit(1);
        m_profilFixe = !automatique;
        if (std::abs(m_profil->fps() - avant) > 1e-6)
            cadenceChangee();
        reconstruire();
        emit montageChange();
        return true;
    }
    if (int64_t(ipsNum) * this->ipsDen() != int64_t(this->ipsNum()) * ipsDen) // cadence : seulement sur un montage vide
        return false;
    if (QSize(l, h) != tailleImage())
        changerFormat(QSize(l, h));
    m_profilFixe = true;
    return true;
}

int Moteur::poserMorceau(const QString &chemin, int debut, int piste, int entree, int sortie)
{
    ++m_lot;
    const int id = poser(chemin, debut, piste);
    if (id) {
        for (int m : membres(id)) {
            Clip &c = m_clips[indexDe(m)];
            const int duree = std::max(1, sortie - entree + 1);
            if (c.estImage) { // une photo : seulement la durée
                c.sortie = c.entree + duree - 1;
            } else {
                c.entree = std::clamp(entree, 0, c.dureeSource - 1);
                c.sortie = std::clamp(c.entree + duree - 1, c.entree, c.dureeSource - 1);
            }
        }
    }
    --m_lot;
    if (id)
        memoriser(tr("Poser un clip"));
    return id;
}

bool Moteur::reglerEffets(int id, const Effets &effets)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0 || m_clips[i].effets == effets)
        return false;
    if (m_clips[i].estSon) { // son : seulement la pile (effets du son)
        Effets e = m_clips[i].effets;
        e.pile = effets.pile;
        if (e == m_clips[i].effets)
            return false;
        m_clips[i].effets = e;
        memoriser(tr("Régler les effets"), QStringLiteral("effets:%1").arg(id));
        return true;
    }
    m_clips[i].effets = effets;
    memoriser(tr("Régler les effets"), QStringLiteral("effets:%1").arg(id));
    return true;
}

std::shared_ptr<Mlt::Producer> Moteur::creerSource(const Clip &c)
{
    const QByteArray chemin = c.chemin.toUtf8();
    std::shared_ptr<Mlt::Producer> p;
    if (c.figee >= 0) {
        p = std::make_shared<Mlt::Producer>(*m_profil, chemin.constData());
        if (p->is_valid()) {
            p->set("length", c.dureeSource);
            p->set("out", c.dureeSource - 1);
            figer(*p, *m_profil, c.figee);
        }
        return p;
    }
    if (std::abs(c.vitesse - 1) > 1e-6 || c.inverse) {
        // lecteur « timewarp » (module core de MLT, LGPL) : « vitesse:fichier », vitesse négative = marche arrière
        const QByteArray v = QByteArray::number(c.inverse ? -c.vitesse : c.vitesse, 'g', 6);
        p = std::make_shared<Mlt::Producer>(*m_profil, "timewarp", (v + ':' + chemin).constData());
        if (p->is_valid()) {
            if (c.estSon)
                pistesson::choisir(*p, c.pisteSon);
            return p;
        }
    }
    p = std::make_shared<Mlt::Producer>(*m_profil, chemin.constData());
    if (p->is_valid() && c.estSon && !estFichierSon(c.chemin) && aUnFlux(*p, "video"))
        p->set("video_index", -1);
    if (c.estSon)
        pistesson::choisir(*p, c.pisteSon);
    if (p->is_valid() && QString::fromUtf8(p->get("mlt_service")) == QLatin1String("pixane_lottie"))
        preparerAnimation(*p, c.dureeSource);
    return p;
}

bool Moteur::supprimer(int id, bool refermer, int *reste)
{
    if (clipVerrouille(id))
        return false;
    if (reste)
        *reste = 0;
    const QVector<int> ms = membres(id);
    if (ms.isEmpty())
        return false;
    QVector<Clip> retires;
    for (int m : ms) {
        const int i = indexDe(m);
        retires << m_clips[i];
        m_clips.removeAt(i);
    }
    if (refermer) {
        // les clips qui suivent, sur les mêmes pistes, et leurs clips liés (où qu'ils soient)
        QSet<int> suivants, liens;
        for (const Clip &x : std::as_const(m_clips))
            for (const Clip &c : std::as_const(retires))
                if (x.piste == c.piste && x.debut >= c.fin()) {
                    suivants.insert(x.id);
                    if (x.lien)
                        liens.insert(x.lien);
                }
        for (const Clip &x : std::as_const(m_clips))
            if (x.lien && liens.contains(x.lien))
                suivants.insert(x.id);
        // tous du même nombre d'images (image et son restent ensemble), arrêtés par les clips qui ne bougent pas
        int recul = retires.first().duree(), voulu = recul;
        for (const Clip &c : std::as_const(retires)) {
            recul = std::min(recul, c.duree());
            voulu = std::max(voulu, c.duree());
        }
        for (const Clip &x : std::as_const(m_clips)) {
            if (!suivants.contains(x.id))
                continue;
            int libre = x.debut;
            for (const Clip &y : std::as_const(m_clips))
                if (y.piste == x.piste && !suivants.contains(y.id) && y.debut < x.debut)
                    libre = std::min(libre, std::max(0, x.debut - y.fin()));
            recul = std::min(recul, libre);
        }
        for (Clip &x : m_clips)
            if (suivants.contains(x.id))
                x.debut -= recul;
        if (reste && !suivants.isEmpty())
            *reste = voulu - recul;
    }
    nettoyerTransitions();
    memoriser(refermer ? tr("Supprimer et refermer") : tr("Supprimer un clip"));
    return true;
}

bool Moteur::delier(int id)
{
    if (clipVerrouille(id))
        return false;
    const QVector<int> ms = membres(id);
    if (ms.size() < 2)
        return false;
    for (int m : ms)
        m_clips[indexDe(m)].lien = 0;
    for (Trans &t : m_transitions)
        t.lien = 0;
    memoriser(tr("Délier l'image et le son"));
    return true;
}

bool Moteur::lier(const QVector<int> &ids)
{
    QVector<int> tous;
    for (int id : ids)
        for (int m : membres(id))
            if (!tous.contains(m)) {
                if (clipVerrouille(m))
                    return false;
                tous << m;
            }
    if (tous.size() < 2)
        return false;
    const int lien = m_prochainId++;
    for (int m : tous)
        m_clips[indexDe(m)].lien = lien;
    memoriser(tr("Lier les clips"));
    return true;
}

QVector<int> Moteur::fusionner(const QVector<int> &ids)
{
    // les clips voulus, leurs liés, et ceux qui sont entre eux sur la même piste (un élément couvre tout son passage)
    QSet<int> dedans;
    for (int id : ids)
        for (int m : membres(id))
            dedans.insert(m);
    for (qsizetype avant = -1; avant != dedans.size();) {
        avant = dedans.size();
        QHash<int, QPair<int, int>> passage; // piste -> du premier au dernier clip
        for (const Clip &c : std::as_const(m_clips))
            if (dedans.contains(c.id)) {
                auto &p = passage.contains(c.piste) ? passage[c.piste] : (passage[c.piste] = {c.debut, c.fin()});
                p = {std::min(p.first, c.debut), std::max(p.second, c.fin())};
            }
        for (const Clip &c : std::as_const(m_clips))
            if (passage.contains(c.piste) && c.debut < passage[c.piste].second && c.fin() > passage[c.piste].first)
                for (int m : membres(c.id))
                    dedans.insert(m);
    }
    QMap<int, QVector<Clip>> parPiste; // m_clips est trié : chaque liste l'est aussi
    for (const Clip &c : std::as_const(m_clips))
        if (dedans.contains(c.id)) {
            if (clipVerrouille(c.id))
                return {};
            parPiste[c.piste] << c;
        }
    if (std::none_of(parPiste.cbegin(), parPiste.cend(), [](const QVector<Clip> &l) { return l.size() > 1; }))
        return {};

    const int deuxSecondes = std::max(1, int(std::lround(2 * m_profil->fps())));
    auto marge = [&](const Clip &c, bool avant) { // images en plus ; un titre a son animation : il ne s'allonge pas
        return c.estTitre || !c.actif ? 0 : std::min(deuxSecondes, imagesEnPlus(c, avant));
    };
    QVector<int> crees;
    QHash<int, int> element; // clip -> élément qui le contient
    QVector<Clip> elements;
    const int lien = parPiste.size() > 1 ? m_prochainId++ : 0;
    for (auto it = parPiste.cbegin(); it != parPiste.cend(); ++it) {
        const QVector<Clip> &l = it.value();
        auto contenu = std::make_shared<Contenu>();
        contenu->margeAvant = marge(l.first(), true);
        contenu->margeApres = marge(l.last(), false);
        contenu->clips = l;
        Clip e;
        e.id = m_prochainId++;
        e.piste = it.key();
        e.estSon = !pisteVideoId(it.key());
        e.lien = lien;
        e.nom = l.size() > 1 ? tr("Fusion (%1 clips)").arg(l.size()) : tr("Fusion (1 clip)");
        e.debut = l.first().debut;
        e.entree = contenu->margeAvant;
        e.sortie = e.entree + l.last().fin() - e.debut - 1;
        e.dureeSource = e.dureeFichier = e.sortie + 1 + contenu->margeApres;
        bool memeCouleur = true, memeMode = true;
        for (Clip &c : contenu->clips) {
            c.debut += e.entree - e.debut;
            element.insert(c.id, e.id);
            memeCouleur = memeCouleur && c.couleur == l.first().couleur;
            memeMode = memeMode && c.effets.fusion == l.first().effets.fusion;
        }
        if (memeCouleur)
            e.couleur = l.first().couleur;
        if (memeMode && !e.estSon) // tous mélangés pareil avec les pistes du dessous : l'élément aussi
            e.effets.fusion = l.first().effets.fusion;
        QVector<Trans> dehors;
        for (const Trans &t : std::as_const(m_transitions))
            (element.value(t.gauche) == e.id && element.value(t.droite) == e.id ? contenu->transitions : dehors) << t;
        m_transitions = dehors;
        e.contenu = contenu;
        elements << e;
        crees << e.id;
    }
    for (Trans &t : m_transitions) { // transition avec un voisin resté dehors
        t.gauche = element.value(t.gauche, t.gauche);
        t.droite = element.value(t.droite, t.droite);
    }
    m_clips.removeIf([&](const Clip &c) { return dedans.contains(c.id); });
    m_clips << elements;
    trier();
    nettoyerTransitions();
    memoriser(tr("Fusionner les clips"));
    return crees;
}

bool Moteur::defusionner(int id)
{
    if (clipVerrouille(id))
        return false;
    QVector<Clip> elements;
    for (int m : membres(id))
        if (const Clip &c = m_clips[indexDe(m)]; c.contenu)
            elements << c;
    if (elements.isEmpty())
        return false;
    QHash<int, int> liens, jumelles; // anciens numéros -> nouveaux (un élément copié ou coupé a les mêmes clips dedans)
    for (const Clip &e : std::as_const(elements)) {
        QVector<Trans> trans;
        QVector<Clip> l = deplier(e, &trans);
        QHash<int, int> ids;
        for (Clip &c : l) {
            const int n = m_prochainId++;
            ids.insert(c.id, n);
            c.id = n;
            if (c.lien) {
                if (!liens.contains(c.lien))
                    liens.insert(c.lien, m_prochainId++);
                c.lien = liens.value(c.lien);
            }
        }
        for (Trans t : std::as_const(trans)) {
            if (!ids.contains(t.gauche) || !ids.contains(t.droite))
                continue;
            t.gauche = ids.value(t.gauche);
            t.droite = ids.value(t.droite);
            for (int *x : {&t.id, &t.lien})
                if (*x) {
                    if (!jumelles.contains(*x))
                        jumelles.insert(*x, m_prochainId++);
                    *x = jumelles.value(*x);
                }
            m_transitions << t;
        }
        for (Trans &t : m_transitions) { // transitions de l'élément avec ses voisins
            if (t.gauche == e.id && !l.isEmpty())
                t.gauche = l.last().id;
            if (t.droite == e.id && !l.isEmpty())
                t.droite = l.first().id;
        }
        m_clips.removeAt(indexDe(e.id));
        m_clips << l;
    }
    trier();
    nettoyerTransitions();
    memoriser(tr("Défusionner"));
    return true;
}

QVector<Moteur::Clip> Moteur::deplier(const Clip &e, QVector<Trans> *transitions) const
{
    QVector<Clip> l;
    if (!e.contenu)
        return l;
    const Contenu &k = *e.contenu;
    const int decalage = e.debut - e.entree, a = e.entree, b = e.sortie + 1; // passage visible du contenu : [a, b[
    for (int i = 0; i < k.clips.size(); ++i) {
        Clip c = k.clips[i];
        // élément rallongé dans ses marges : le premier / le dernier clip est plus long
        if (i == 0 && a < c.debut) {
            const int d = std::min(c.debut - a, k.margeAvant);
            c.debut -= d;
            if (c.entree >= d)
                c.entree -= d;
            else
                c.sortie += d; // photo : une image fixe, seule sa durée compte
        }
        if (i == k.clips.size() - 1 && b > c.fin())
            c.sortie += std::min(b - c.fin(), k.margeApres);
        if (c.fin() <= a || c.debut >= b)
            continue;
        if (c.debut < a) {
            c.entree += a - c.debut;
            c.debut = a;
            c.ouverture = Fondu{};
        }
        if (c.fin() > b) {
            c.sortie -= c.fin() - b;
            c.fermeture = Fondu{};
        }
        c.debut += decalage;
        c.piste = e.piste;
        // réglages simples posés sur l'élément : rendus à ses clips
        c.actif = c.actif && e.actif;
        if (c.estSon && std::abs(e.volumeDb) > 1e-6) {
            c.volumeDb = std::clamp(c.volumeDb + e.volumeDb, VOLUME_MIN, VOLUME_MAX);
            for (double &v : c.pointsVolume)
                v = std::clamp(v + e.volumeDb, VOLUME_MIN, VOLUME_MAX);
        }
        l << c;
    }
    if (!l.isEmpty()) {
        if (l.first().ouverture.duree <= 0)
            l.first().ouverture = e.ouverture;
        if (l.last().fermeture.duree <= 0)
            l.last().fermeture = e.fermeture;
        l.first().ouverture.duree = std::min(l.first().ouverture.duree, l.first().duree());
        l.last().fermeture.duree = std::min(l.last().fermeture.duree, l.last().duree());
    }
    if (transitions)
        *transitions = k.transitions;
    return l;
}

QVector<Moteur::Clip> Moteur::tousLesClips() const
{
    QVector<Clip> tous;
    std::function<void(const Clip &)> ajouter = [&](const Clip &c) {
        if (!c.contenu) {
            tous << c;
            return;
        }
        for (const Clip &x : deplier(c))
            ajouter(x);
    };
    for (const Clip &c : m_clips)
        ajouter(c);
    return tous;
}

int Moteur::fonduMaximum(int id) const
{
    const int i = indexDe(id);
    return i < 0 ? 0 : m_clips[i].duree();
}

bool Moteur::reglerFondu(int id, bool ouverture, const Fondu &fondu)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0)
        return false;
    bool change = false;
    auto appliquer = [&](Clip &c, Fondu f) {
        f.duree = std::clamp(f.duree, 0, c.duree());
        f.sansVoix = std::clamp(f.sansVoix, 0, c.duree());
        f.relanceA = std::clamp(f.relanceA, 0, c.duree());
        Fondu &actuel = ouverture ? c.ouverture : c.fermeture;
        if (!(actuel == f)) {
            actuel = f;
            change = true;
        }
    };
    appliquer(m_clips[i], fondu);
    if (!m_clips[i].estSon) { // le son lié suit le fondu de l'image (s'il est au même bord)
        const Clip c = m_clips[i];
        for (int m : membres(id)) {
            Clip &x = m_clips[indexDe(m)];
            if (!x.estSon || (ouverture ? x.debut != c.debut : x.fin() != c.fin()))
                continue;
            Fondu f = ouverture ? x.ouverture : x.fermeture;
            f.duree = fondu.son ? fondu.duree : 0;
            appliquer(x, f);
        }
    }
    if (!change)
        return false;
    memoriser(ouverture ? tr("Régler le fondu d'ouverture") : tr("Régler le fondu de fermeture"),
              QStringLiteral("fondu:%1:%2").arg(id).arg(ouverture));
    return true;
}

bool Moteur::reglerVolume(int id, double db, const QMap<int, double> &points)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0 || !m_clips[i].estSon)
        return false;
    Clip &c = m_clips[i];
    QMap<int, double> propres;
    for (auto it = points.cbegin(); it != points.cend(); ++it)
        propres.insert(it.key(), std::clamp(it.value(), VOLUME_MIN, VOLUME_MAX));
    db = std::clamp(db, VOLUME_MIN, VOLUME_MAX);
    if (std::abs(c.volumeDb - db) < 0.001 && c.pointsVolume == propres)
        return false;
    c.volumeDb = db;
    c.pointsVolume = propres;
    memoriser(tr("Régler le volume"), QStringLiteral("volume:%1").arg(id));
    return true;
}

bool Moteur::reglerVolumes(const QMap<int, double> &volumes)
{
    bool change = false;
    for (auto it = volumes.cbegin(); it != volumes.cend(); ++it) {
        const int i = indexDe(it.key());
        if (i < 0 || !m_clips[i].estSon)
            continue;
        Clip &c = m_clips[i];
        const double db = std::clamp(it.value(), VOLUME_MIN, VOLUME_MAX);
        const double ecart = db - c.volumeDb;
        if (std::abs(ecart) < 0.001)
            continue;
        for (auto p = c.pointsVolume.begin(); p != c.pointsVolume.end(); ++p)
            p.value() = std::clamp(p.value() + ecart, VOLUME_MIN, VOLUME_MAX);
        c.volumeDb = db;
        change = true;
    }
    if (change)
        memoriser(tr("Égaliser le volume"));
    return change;
}

bool Moteur::reglerPointsVolumes(const QMap<int, QMap<int, double>> &points, const QString &action)
{
    bool change = false;
    for (auto it = points.cbegin(); it != points.cend(); ++it) {
        const int i = indexDe(it.key());
        if (i < 0 || !m_clips[i].estSon)
            continue;
        QMap<int, double> propres;
        for (auto p = it.value().cbegin(); p != it.value().cend(); ++p)
            propres.insert(p.key(), std::clamp(p.value(), VOLUME_MIN, VOLUME_MAX));
        if (m_clips[i].pointsVolume == propres)
            continue;
        m_clips[i].pointsVolume = propres;
        change = true;
    }
    if (change)
        memoriser(action);
    return change;
}

// ---------------------------------------------------------------------------------------------------------------
// Transitions

bool Moteur::coupePres(int position, int piste, int &gauche, int &droite, int distanceMax) const
{
    gauche = droite = 0;
    // une piste précise ; sinon les pistes vidéo d'abord, puis les pistes audio
    for (int passe = 0; passe < 2 && !gauche; ++passe) {
        int meilleur = distanceMax + 1;
        for (const Clip &a : m_clips)
            for (const Clip &b : m_clips) {
                if (a.piste != b.piste || a.fin() != b.debut || a.id == b.id)
                    continue;
                if (piste >= 0 ? a.piste != piste : pisteVideoId(a.piste) != (passe == 0))
                    continue;
                const int d = std::abs(a.fin() - position);
                if (d < meilleur) {
                    meilleur = d;
                    gauche = a.id;
                    droite = b.id;
                }
            }
        if (piste >= 0)
            break;
    }
    return gauche != 0;
}

int Moteur::ajouterTransition(int gauche, int droite, const QString &genre, int duree)
{
    const int a = indexDe(gauche), b = indexDe(droite);
    if (a < 0 || b < 0 || m_clips[a].piste != m_clips[b].piste || m_clips[a].fin() != m_clips[b].debut)
        return 0;
    const bool video = pisteVideoId(m_clips[a].piste);
    // son : fondu croisé, gain constant ou puissance constante
    const QString g = video ? genre : genre == QLatin1String("puissance") ? genre : QStringLiteral("fondu");
    duree = std::max(2, duree);

    // le son lié des deux clips se croise aussi (s'ils se touchent sur une piste audio)
    auto jumelle = [&](int idVideo) {
        if (!video)
            return;
        int sa = 0, sb = 0;
        for (int m : membres(gauche))
            if (m_clips[indexDe(m)].estSon)
                sa = m;
        for (int m : membres(droite))
            if (m_clips[indexDe(m)].estSon)
                sb = m;
        if (!sa || !sb)
            return;
        const Clip &ca = m_clips[indexDe(sa)], &cb = m_clips[indexDe(sb)];
        if (ca.piste != cb.piste || ca.fin() != cb.debut)
            return;
        Trans *t = nullptr;
        for (Trans &x : m_transitions)
            if (x.gauche == sa && x.droite == sb)
                t = &x;
        if (!t) {
            Trans n;
            n.id = m_prochainId++;
            n.gauche = sa;
            n.droite = sb;
            n.genre = QStringLiteral("fondu");
            m_transitions << n;
            t = &m_transitions.last();
        }
        t->duree = duree;
        t->lien = idVideo;
        for (Trans &x : m_transitions)
            if (x.id == idVideo)
                x.lien = t->id;
    };

    for (Trans &t : m_transitions)
        if (t.gauche == gauche && t.droite == droite) { // déjà une transition ici : la remplacer
            t.genre = g;
            t.duree = duree;
            const int id = t.id;
            jumelle(id);
            memoriser(tr("Changer une transition"));
            return id;
        }
    Trans t;
    t.id = m_prochainId++;
    t.gauche = gauche;
    t.droite = droite;
    t.genre = g;
    t.duree = duree;
    m_transitions << t;
    jumelle(t.id);
    memoriser(tr("Ajouter une transition"));
    return t.id;
}

int Moteur::poserTransitionSon(int clip, int courbe, bool debut)
{
    const int i = indexDe(clip);
    if (i < 0)
        return 0;
    courbe = std::clamp(courbe, 0, 3);
    int son = m_clips[i].estSon ? clip : 0;
    for (int l : membres(clip))
        if (!son && m_clips[indexDe(l)].estSon)
            son = l;
    if (!son)
        return 0;
    const Clip s = m_clips[indexDe(son)];
    const int ips = std::max(2, int(std::lround(this->ips())));
    for (const Clip &x : std::as_const(m_clips))
        if (x.id != son && x.piste == s.piste && (debut ? x.fin() == s.debut : x.debut == s.fin())) {
            const QString genre = courbe == 1 ? QStringLiteral("puissance") : QStringLiteral("fondu");
            if (const int id = debut ? ajouterTransition(x.id, son, genre, ips) : ajouterTransition(son, x.id, genre, ips))
                return id;
        }
    Fondu f = debut ? s.ouverture : s.fermeture;
    f.courbe = courbe;
    if (f.duree <= 0) // fin douce : une seconde ne s'entendrait pas
        f.duree = std::max(1, int(std::lround(this->ips() * (courbe == Fondu::DOUCE ? 5 : 1))));
    f.duree = std::min(f.duree, std::max(1, s.duree() / 2));
    reglerFondu(son, debut, f);
    return -son;
}

bool Moteur::modifierTransition(int id, const QString &genre, int duree)
{
    duree = std::max(2, duree);
    for (Trans &t : m_transitions)
        if (t.id == id) {
            const bool video = pisteVideoId(m_clips[indexDe(t.gauche)].piste);
            const QString g = video ? genre : genre == QLatin1String("puissance") ? genre : QStringLiteral("fondu");
            if (t.genre == g && t.duree == duree)
                return false;
            t.genre = g;
            t.duree = duree;
            const int lien = t.lien;
            for (Trans &x : m_transitions) // la jumelle garde la même durée
                if (lien && x.id == lien)
                    x.duree = duree;
            memoriser(tr("Changer une transition"), QStringLiteral("transition:%1").arg(id));
            return true;
        }
    return false;
}

bool Moteur::supprimerTransition(int id)
{
    int lien = -1;
    for (const Trans &t : std::as_const(m_transitions))
        if (t.id == id)
            lien = t.lien;
    if (lien < 0)
        return false;
    m_transitions.erase(std::remove_if(m_transitions.begin(), m_transitions.end(),
                                       [&](const Trans &t) { return t.id == id || (lien && t.id == lien); }),
                        m_transitions.end());
    memoriser(tr("Supprimer une transition"));
    return true;
}

int Moteur::imagesEnPlus(const Clip &c, bool avant) const
{
    if (c.estTitre || c.estImage || c.figee >= 0)
        return ILLIMITE; // une image fixe se répète autant qu'il faut
    return avant ? c.entree : std::max(0, c.dureeSource - 1 - c.sortie);
}

QVector<TransitionPose> Moteur::calculerTransitions() const
{
    // La transition est toujours centrée sur la jonction : le clip de gauche continue après la coupe (images en
    // plus après sa sortie) pendant que celui de droite commence avant (images en plus avant son entrée). S'il
    // manque des images dans un fichier, sa dernière (ou première) image est répétée, comme dans Premiere.
    QVector<TransitionPose> l;
    for (const Trans &t : m_transitions) {
        const int ia = indexDe(t.gauche), ib = indexDe(t.droite);
        if (ia < 0 || ib < 0)
            continue;
        const Clip &a = m_clips[ia], &b = m_clips[ib];
        TransitionPose p;
        p.id = t.id;
        p.gauche = t.gauche;
        p.droite = t.droite;
        p.genre = t.genre;
        p.duree = t.duree;
        p.lien = t.lien;
        p.piste = a.piste;
        p.son = !pisteVideoId(a.piste);
        p.coupe = a.fin();
        // au plus la moitié de chaque clip (une transition de chaque côté reste possible)
        const int avant = std::min(t.duree / 2, a.duree() / 2);
        const int apres = std::min(t.duree - t.duree / 2, b.duree() / 2);
        const int d = avant + apres;
        if (d >= 2) {
            p.dureeEffective = d;
            p.debut = p.coupe - avant;
            p.figees = std::max(0, avant - imagesEnPlus(b, true)) + std::max(0, apres - imagesEnPlus(a, false));
        } else {
            p.debut = p.coupe;
        }
        l << p;
    }
    return l;
}

QVector<TransitionPose> Moteur::transitions() const
{
    return calculerTransitions();
}

const TransitionPose *Moteur::transition(int id) const
{
    static TransitionPose t;
    for (const auto &x : calculerTransitions())
        if (x.id == id) {
            t = x;
            return &t;
        }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Annuler / rétablir

void Moteur::finirLot(const QString &action)
{
    m_lot = std::max(0, m_lot - 1);
    if (m_lot == 0) {
        trier();
        nettoyerTransitions();
        if (action.isEmpty())
            reconstruire(); // rien de posé : pas d'étape d'annulation
        else
            memoriser(action);
    }
}

void Moteur::memoriser(const QString &action, const QString &fusion)
{
    separerCoupes();
    if (m_lot > 0)
        return; // mémorisé en une fois par finirLot()
    const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
    if (!fusion.isEmpty() && m_etat == m_historique.size() - 1 && m_etat > 0
        && m_historique[m_etat].fusion == fusion && m_historique[m_etat].assistant == m_assistantAgit
        && maintenant - m_derniereFusion < s_delaiFusion) {
        m_historique[m_etat] = Etat{m_pistes, m_clips, m_transitions, m_marqueurs, action, fusion, m_assistantAgit}; // même retouche
    } else {
        m_historique.resize(m_etat + 1); // ce qui avait été annulé est oublié
        m_historique << Etat{m_pistes, m_clips, m_transitions, m_marqueurs, action, fusion, m_assistantAgit};
        m_etat = int(m_historique.size()) - 1;
        if (m_historique.size() > 200) { // garder les 200 dernières modifications
            m_historique.removeFirst();
            --m_etat;
            --m_etatEnregistre; // peut devenir -1 : l'état enregistré n'est plus dans l'historique
        }
    }
    m_derniereFusion = maintenant;
    reconstruire();
}

bool Moteur::annuler()
{
    if (!peutAnnuler())
        return false;
    --m_etat;
    m_pistes = m_historique[m_etat].pistes;
    m_clips = m_historique[m_etat].clips;
    m_transitions = m_historique[m_etat].transitions;
    m_marqueurs = m_historique[m_etat].marqueurs;
    m_derniereFusion = 0;
    rouvrirSources();
    reconstruire();
    return true;
}

bool Moteur::restaurer(const Instantane &e, const QString &action)
{
    m_pistes = e.pistes;
    m_clips = e.clips;
    m_transitions = e.transitions;
    m_marqueurs = e.marqueurs;
    if (std::any_of(m_clips.cbegin(), m_clips.cend(), [](const Clip &c) { return c.contenu || (!c.source && !c.estTitre); })) {
        // l'état actuel de l'historique reste tel quel : c'est « memoriser » qui ajoute celui-ci
        const Etat actuel = m_historique.value(m_etat);
        rouvrirSources();
        m_historique[m_etat] = actuel;
    }
    memoriser(action);
    return true;
}

bool Moteur::retablir()
{
    if (!peutRetablir())
        return false;
    ++m_etat;
    m_pistes = m_historique[m_etat].pistes;
    m_clips = m_historique[m_etat].clips;
    m_transitions = m_historique[m_etat].transitions;
    m_marqueurs = m_historique[m_etat].marqueurs;
    m_derniereFusion = 0;
    rouvrirSources();
    reconstruire();
    return true;
}

void Moteur::reprendreHistorique(const Historique &h)
{
    if (h.etats.isEmpty() || h.etat < 0 || h.etat >= h.etats.size())
        return;
    m_historique = h.etats;
    m_etat = h.etat;
    m_etatEnregistre = h.enregistre;
    m_pistes = m_historique[m_etat].pistes;
    m_clips = m_historique[m_etat].clips;
    m_transitions = m_historique[m_etat].transitions;
    m_marqueurs = m_historique[m_etat].marqueurs;
    m_derniereFusion = 0;
    rouvrirSources();
    reconstruire();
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

// ---------------------------------------------------------------------------------------------------------------
// Construction des pistes MLT

void Moteur::construireTracteur()
{
    QVector<int> structure;
    for (const PisteInfo &p : std::as_const(m_pistes))
        structure << p.id;
    if (m_tracteur && structure == m_structure)
        return;
    // nouvelles pistes : on refait le tracteur (fond noir, pistes vidéo de V1 vers le haut, pistes audio)
    auto tracteur = std::make_unique<Mlt::Tractor>(*m_profil);
    auto fond = std::make_unique<Mlt::Playlist>(*m_profil);
    tracteur->set_track(*fond, 0);
    QHash<int, std::shared_ptr<Mlt::Playlist>> listes;
    std::vector<std::unique_ptr<Mlt::Transition>> melanges;
    int n = 1;
    for (const PisteInfo &p : std::as_const(m_pistes)) {
        auto l = std::make_shared<Mlt::Playlist>(*m_profil);
        tracteur->set_track(*l, n);
        listes.insert(p.id, l);
        if (p.video) { // posée sur ce qui est dessous (transparence comprise, modes de fusion)
            auto image = std::make_unique<Mlt::Transition>(*m_profil, "pixane_melange");
            image->set("always_active", 1);
            image->set("fill", 1);
            image->set("distort", 0);
            tracteur->plant_transition(*image, 0, n);
            melanges.push_back(std::move(image));
        } else { // son additionné
            auto son = std::make_unique<Mlt::Transition>(*m_profil, "mix");
            son->set("always_active", 1);
            son->set("sum", 1);
            tracteur->plant_transition(*son, 0, n);
            melanges.push_back(std::move(son));
        }
        ++n;
    }
    const bool enMarche = m_sortie && !m_sortie->is_stopped();
    if (enMarche)
        m_sortie->stop();
    if (m_sortie) {
        // les morceaux calculés coupaient l'ancien tracteur : refaits plus tard (majLecture)
        if (m_lecture && m_mesureNiveau)
            m_lecture->detach(*m_mesureNiveau);
        m_lecture.reset();
        m_morceaux.clear();
        m_prets.clear();
        if (m_mesureNiveau && m_mesureNiveau->is_valid())
            tracteur->attach(*m_mesureNiveau);
        m_sortie->connect(*tracteur);
    }
    m_filtres.clear();
    m_melanges = std::move(melanges);
    m_listes = listes;
    m_fond = std::move(fond);
    m_tracteur = std::move(tracteur);
    m_structure = structure;
    if (enMarche) {
        m_tracteur->set_speed(0);
        m_tracteur->seek(m_position);
        m_sortie->start();
    }
}

std::shared_ptr<Mlt::Producer> Moteur::producteurTitre(const Clip &c, int avant, int apres)
{
    const QSize taille = tailleImage();
    const QString cle = QString::fromUtf8(QJsonDocument(c.titre.versJson()).toJson(QJsonDocument::Compact))
                        + QStringLiteral("|%1|%2|%3|%4x%5|%6|%7")
                              .arg(c.duree())
                              .arg(avant)
                              .arg(apres)
                              .arg(taille.width())
                              .arg(taille.height())
                              .arg(m_profil->fps())
                              .arg(c.entree - c.dureeSource / 2) // coupé ou rogné au début : pas la même image
                        + (modeles::aHorloge(c.titre) ? QStringLiteral("|%1").arg(c.debut) : QString()); // temps qui défile
    if (auto p = m_titresPrets.value(cle))
        return p;
    if (m_titresPrets.size() > 300) {
        for (const auto &x : std::as_const(m_titresPrets))
            m_vivants.push_back(x);
        m_titresPrets.clear();
    }

    if (titres::defile(c.titre)) { // générique, texte défilant : image transparente où le filtre fait glisser le texte
        const auto d = titres::preparerDefilement(c.titre, taille, m_profil->fps());
        const int longueur = avant + c.duree() + apres;
        auto p = std::make_shared<Mlt::Producer>(*m_profil, "color", "#00000000");
        p->set("length", longueur);
        p->set("out", longueur - 1);
        Mlt::Filter f(*m_profil, "pixane_defile");
        if (f.is_valid()) {
            f.set("fichier", d.fichier.toUtf8().constData());
            f.set("horizontal", d.horizontal ? 1 : 0);
            f.set("depart", d.depart);
            f.set("pas", d.pas);
            f.set("decalage", c.entree - c.dureeSource / 2 - avant);
            f.set("largeur", taille.width());
            f.set("hauteur", taille.height());
            f.set("bande_y", d.bandeY);
            f.set("bande_h", d.bandeH);
            f.set("bande", d.bande.name(QColor::HexArgb).toUtf8().constData());
            p->attach(f);
        }
        m_titresPrets.insert(cle, p);
        return p;
    }
    const auto morceaux = titres::preparer(titres::decale(c.titre, c.entree - c.dureeSource / 2), taille,
                                           m_profil->fps(), c.duree(), c.debut);
    // une image par morceau, lue au moment voulu par le filtre pixane_sequence (un lecteur par image remplissait la
    // mémoire avec les longs titres animés en 4K et bloquait l'exportation)
    QByteArray liste;
    if (!morceaux.isEmpty() && avant > 0)
        liste += QByteArray::number(avant) + '|' + morceaux.first().fichier.toUtf8() + char(10);
    for (const auto &m : morceaux)
        liste += QByteArray::number(m.duree) + '|' + m.fichier.toUtf8() + char(10);
    if (!morceaux.isEmpty() && apres > 0)
        liste += QByteArray::number(apres) + '|' + morceaux.last().fichier.toUtf8() + char(10);
    const int longueur = avant + c.duree() + apres;
    auto p = std::make_shared<Mlt::Producer>(*m_profil, "color", "#00000000");
    p->set("length", longueur);
    p->set("out", longueur - 1);
    if (!morceaux.isEmpty()) {
        Mlt::Filter f(*m_profil, "pixane_sequence");
        f.set("liste", liste.constData());
        p->attach(f);
    }
    m_titresPrets.insert(cle, p);
    return p;
}

std::shared_ptr<Mlt::Producer> Moteur::producteurParticules(const Clip &c, int avant, int apres)
{
    // image transparente sur laquelle le filtre dessine ; le temps suit l'entrée du clip (coupé, il continue)
    const int longueur = avant + c.duree() + apres;
    auto p = std::make_shared<Mlt::Producer>(*m_profil, "color", "#00000000");
    p->set("length", longueur);
    p->set("out", longueur - 1);
    m_vivants.push_back(p);
    Mlt::Filter f(*m_profil, "pixane_particules");
    if (!f.is_valid())
        return p;
    const Titre &t = c.titre;
    const double ips = m_profil->fps() > 0 ? m_profil->fps() : 25;
    f.set("type", t.style.toUtf8().constData());
    f.set("couleur", t.couleur.name(QColor::HexRgb).toUtf8().constData());
    f.set("couleur2", t.couleur2.name(QColor::HexRgb).toUtf8().constData());
    f.set("quantite", t.quantite);
    f.set("taille", t.taille);
    f.set("vitesse", t.vitesse);
    f.set("vent", t.vent);
    f.set("ips", ips);
    f.set("depart", (c.entree - c.dureeSource / 2 - avant) / ips);
    p->attach(f);
    return p;
}

std::shared_ptr<Mlt::Producer> Moteur::producteurVisualiseur(const Clip &c, int avant, int apres)
{
    // image transparente sur laquelle le filtre dessine les barres
    const int longueur = avant + c.duree() + apres;
    auto p = std::make_shared<Mlt::Producer>(*m_profil, "color", "#00000000");
    p->set("length", longueur);
    p->set("out", longueur - 1);
    m_vivants.push_back(p);
    Mlt::Filter f(*m_profil, "pixane_visualiseur");
    if (!f.is_valid())
        return p;
    const Titre &t = c.titre;
    visu::Reglages r;
    titres::reglagesVisualiseur(t, r);
    f.set("style", r.style);
    f.set("couleur", t.couleur.name(QColor::HexRgb).toUtf8().constData());
    f.set("couleur2", t.couleur2.name(QColor::HexRgb).toUtf8().constData());
    f.set("x", r.x);
    f.set("y", r.y);
    f.set("l", r.l);
    f.set("h", r.h);
    f.set("cote", r.cote);
    f.set("barres", r.barres);
    f.set("gain", r.gain);
    const double ips = m_profil->fps();
    f.set("ips", ips);

    // les sons qui jouent pendant le visualiseur (position 0 du filtre = image c.debut - avant du montage)
    const int zero = c.debut - avant + m_decalageContenu;
    QSet<int> pistesMuettes;
    for (const PisteInfo &pi : std::as_const(m_pistes))
        if (!pi.video && pi.muette)
            pistesMuettes.insert(pi.id);
    QStringList segments;
    for (const Clip &s : std::as_const(m_montage)) {
        if (!s.estSon || !s.actif || pistesMuettes.contains(s.piste) || (t.pisteSon && s.piste != t.pisteSon))
            continue;
        const int deb = std::max(s.debut, zero), fin = std::min(s.fin(), zero + longueur);
        if (fin <= deb)
            continue;
        const QString spectre = Spectres::instance().fichier(pistesson::reference(s.chemin, s.pisteSon));
        if (spectre.isEmpty())
            continue; // calcul lancé : le visualiseur sera refait quand il sera prêt
        // image du fichier (vitesse normale) à « deb », et sens / vitesse de lecture
        const ClipPose pose = versPose(s);
        const double image0 = pose.imageFichier(s.entree + (deb - s.debut));
        const double image1 = pose.imageFichier(s.entree + (deb - s.debut) + 1);
        segments << QStringLiteral("%1;%2;%3;%4;%5")
                        .arg(deb - zero)
                        .arg(fin - zero)
                        .arg(image0 / ips, 0, 'f', 6)
                        .arg(image1 - image0, 0, 'f', 6)
                        .arg(QDir::toNativeSeparators(spectre));
    }
    f.set("segments", segments.join(QLatin1Char('\n')).toUtf8().constData());
    p->attach(f);
    return p;
}

std::shared_ptr<Mlt::Producer> Moteur::imageFigee(const Clip &c, int image)
{
    const QString cle = c.chemin + QStringLiteral("|%1").arg(image);
    if (auto p = m_figees.value(cle))
        return p;
    auto p = std::make_shared<Mlt::Producer>(*m_profil, c.chemin.toUtf8().constData());
    p->set("length", 24 * 3600 * 60);
    p->set("out", 24 * 3600 * 60 - 1);
    figer(*p, *m_profil, image);
    if (m_figees.size() > 100) {
        for (const auto &x : std::as_const(m_figees))
            m_vivants.push_back(x);
        m_figees.clear();
    }
    m_figees.insert(cle, p);
    return p;
}

double Moteur::gainCourbe(int courbe, double t)
{
    if (t <= 0)
        return 0;
    if (courbe == 1)
        return std::sin(t * M_PI / 2);
    if (courbe == 2)
        return std::pow(10.0, -50 * (1 - t) / 20);
    if (courbe == Fondu::DOUCE) { // cosinus au carré : part et arrive sans marche
        const double s = std::sin(t * M_PI / 2);
        return s * s;
    }
    return t;
}

// Place libre après un clip de son pour l'écho de sa fin douce, en images (2 s au plus) : jusqu'au clip suivant de la piste,
// ou dans le silence final.
int Moteur::queueResonance(const QVector<Clip> &clips, int finClip, int piste, int silenceFin) const
{
    int suivant = -1;
    for (const Clip &x : clips)
        if (x.piste == piste && x.debut >= finClip && (suivant < 0 || x.debut < suivant))
            suivant = x.debut;
    return std::clamp(suivant < 0 ? silenceFin : suivant - finClip, 0, int(std::lround(2 * m_profil->fps())));
}

int Moteur::remplirPiste(Mlt::Playlist &liste, int piste, bool video, std::vector<std::unique_ptr<Mlt::Filter>> &filtres,
                         const Contenu *dedans)
{
    const QVector<Clip> clips = m_clips; // copie (légère) : construire un élément fusionné échange m_clips un moment
    const QVector<TransitionPose> trans = calculerTransitions();
    const QSize taille = tailleImage();
    // images en plus à prendre avant / après chaque clip pour ses transitions
    QHash<int, int> enPlusAvant, enPlusApres;
    QVector<TransitionPose> ici;
    for (const auto &t : trans)
        if (t.piste == piste && t.dureeEffective > 0) {
            enPlusApres[t.gauche] = t.debut + t.dureeEffective - t.coupe;
            enPlusAvant[t.droite] = t.coupe - t.debut;
            ici << t;
        }

    if (dedans) { // images en plus avant le premier et après le dernier clip de l'élément
        enPlusAvant[clips.first().id] = dedans->margeAvant;
        enPlusApres[clips.last().id] = dedans->margeApres;
    }
    // espace vide ; dans un élément fusionné, une image transparente : il peut recevoir des effets et des transitions
    auto vide = [&](int n) {
        if (n <= 0)
            return;
        if (!dedans || !video) {
            liste.blank(n - 1);
            return;
        }
        auto p = std::make_shared<Mlt::Producer>(*m_profil, "color", "#00000000");
        p->set("length", n);
        p->set("out", n - 1);
        m_vivants.push_back(p);
        liste.append(*p, 0, n - 1);
    };

    QHash<int, int> indexListe;
    int t = dedans ? dedans->margeAvant : 0;
    for (const Clip &c : clips) {
        if (c.piste != piste)
            continue;
        if (c.debut > t)
            vide(c.debut - t);
        const int avant = enPlusAvant.value(c.id), apres = enPlusApres.value(c.id);
        if (!c.actif) { // désactivé : un vide de la même longueur (ni image ni son)
            vide(avant + c.duree() + apres);
            indexListe[c.id] = liste.count() - 1;
            t = c.fin();
            continue;
        }
        // clip avec des effets : posé dans une enveloppe qui porte les filtres (gardés aussi pendant les
        // transitions, qui recoupent l'enveloppe)
        std::shared_ptr<Mlt::Playlist> enveloppe;
        if (!c.estSon && !c.effets.neutres()) { // titres aussi : placés et agrandis à la souris
            enveloppe = std::make_shared<Mlt::Playlist>(*m_profil);
            m_vivants.push_back(enveloppe);
        }
        Mlt::Playlist *cible = enveloppe ? enveloppe.get() : &liste;
        // vidéo plus lente que le montage (25 i/s dans du 29,97, ralenti) : l'image la plus proche de la dernière image du
        // clip peut être celle d'après la coupe ; pixane_bornes l'interdit. Pas à la fin du fichier : rien ne suit.
        auto borner = [&](Mlt::Playlist &ou, int premiere, int derniere) {
            if (c.estSon || c.inverse || c.contenu || !c.source || derniere >= c.dureeSource - 1)
                return;
            const double n = c.source->get_double("meta.media.frame_rate_num"), d = c.source->get_double("meta.media.frame_rate_den");
            if (n > 0 && d > 0 && n / d * c.vitesse >= m_profil->fps() - 1e-3)
                return;
            std::unique_ptr<Mlt::Producer> morceau(ou.get_clip(ou.count() - 1));
            if (!morceau || !morceau->is_valid())
                return;
            Mlt::Filter f(*m_profil, "pixane_bornes");
            f.set("premiere", premiere);
            f.set("suivante", derniere + 1);
            morceau->attach(f);
        };
        // volume de chaque canal (5.1, 7.1…), posé sur le morceau : avant tout mélange, puis canaux demandés (aperçu : stéréo)
        auto mixer = [&](Mlt::Playlist &ou) {
            if (!c.estSon || c.contenu || c.mix.neutre())
                return;
            const int n = versPose(c).nombreCanaux();
            std::unique_ptr<Mlt::Producer> morceau(ou.get_clip(ou.count() - 1));
            Mlt::Filter f(*m_profil, "pixane_canaux"), conversion(*m_profil, "swresample");
            if (n <= 2 || !morceau || !morceau->is_valid() || !f.is_valid() || !conversion.is_valid())
                return;
            QByteArray gains;
            for (int k = 0; k < n; ++k)
                gains += (k ? "|" : "") + QByteArray::number(c.mix.gain(k), 'f', 5);
            f.set("canaux", n);
            f.set("gains", gains.constData());
            morceau->attach(f);
            morceau->attach(conversion);
        };
        const std::shared_ptr<Mlt::Playlist> fusionne = c.contenu ? producteurContenu(c) : nullptr;
        const std::shared_ptr<Mlt::Playlist> sansVoix = sonFinSansVoix(c);
        auto lecteurClip = [&]() -> Mlt::Producer & { return fusionne ? *fusionne : sansVoix ? *sansVoix : apercu(c); };
        // première ou dernière image répétée (transition sans images en plus)
        auto repeter = [&](Mlt::Playlist &ou, int image, int n) {
            if (!fusionne)
                ou.append(*imageFigee(c, int(versPose(c).imageFichier(image))), 0, n - 1);
            else
                for (int k = 0; k < n; ++k)
                    ou.append(*fusionne, image, image);
        };
        if (c.estTitre) {
            auto p = c.titre.estVisualiseur()   ? producteurVisualiseur(c, avant, apres)
                     : c.titre.estParticules() ? producteurParticules(c, avant, apres)
                                               : producteurTitre(c, avant, apres);
            cible->append(*p, 0, avant + c.duree() + apres - 1);
        } else if (c.estImage || c.figee >= 0) {
            // image fixe : toujours depuis le début du fichier (le filtre « freeze » la répète)
            cible->append(*c.source, 0, avant + c.duree() + apres - 1);
        } else {
            const int dispoAvant = std::min(avant, c.entree);
            const int dispoApres = std::min(apres, std::max(0, c.dureeSource - 1 - c.sortie));
            if (dispoAvant == avant && dispoApres == apres) {
                cible->append(lecteurClip(), c.entree - avant, c.sortie + apres);
                borner(*cible, c.entree - avant, c.sortie + apres);
                mixer(*cible);
            } else {
                // il manque des images pour la transition : première / dernière image répétée (son : silence)
                auto garde = std::make_shared<Mlt::Playlist>(*m_profil);
                m_vivants.push_back(garde); // gardé en vie (voir m_vivants)
                Mlt::Playlist &morceaux = *garde;
                // son : un vrai silence (un morceau du fichier, volume à zéro) ; avec un vide, le mélange de MLT
                // ne se fait pas et le son serait coupé net au milieu de la transition
                auto silence = [&](int n) {
                    if (n <= 0)
                        return;
                    const int in = c.entree, out = std::min(c.sortie, c.entree + n - 1);
                    for (int reste = n; reste > 0;) {
                        const int k = std::min(reste, out - in + 1);
                        std::unique_ptr<Mlt::Producer> morceau(lecteurClip().cut(in, in + k - 1));
                        Mlt::Filter muet(*m_profil, "pixane_volume");
                        muet.set("gain", 0.0);
                        morceau->attach(muet);
                        morceaux.append(*morceau);
                        reste -= k;
                    }
                };
                if (avant > dispoAvant) {
                    if (c.estSon)
                        silence(avant - dispoAvant);
                    else
                        repeter(morceaux, 0, avant - dispoAvant);
                }
                morceaux.append(lecteurClip(), c.entree - dispoAvant, c.sortie + dispoApres);
                borner(morceaux, c.entree - dispoAvant, c.sortie + dispoApres);
                mixer(morceaux);
                if (apres > dispoApres) {
                    if (c.estSon)
                        silence(apres - dispoApres);
                    else
                        repeter(morceaux, c.dureeSource - 1, apres - dispoApres);
                }
                cible->append(morceaux, 0, avant + c.duree() + apres - 1);
            }
        }
        if (enveloppe) {
            for (int k = 0; k < c.effets.textes.size(); ++k) { // d'abord : les textes enlevés de l'image d'origine
                Mlt::Filter f(*m_profil, "pixane_texte");
                f.set("texte", texteefface::chemin(c.chemin, c.effets.textes, k).toUtf8().constData());
                f.set("decalage", c.entree - avant);
                f.set("vitesse", c.vitesse);
                f.set("inverse", c.inverse ? 1 : 0);
                f.set("duree_fichier", c.dureeFichier > 0 ? c.dureeFichier : c.dureeSource);
                f.set("figee", c.figee);
                f.set("ips", m_profil->fps());
                enveloppe->attach(f);
            }
            if (c.effets.detourer) { // avant les autres effets : l'image recadrée / tournée garde la découpe
                Mlt::Filter f(*m_profil, "pixane_detourage");
                f.set("masque", detourage::cheminMasque(c.chemin).toUtf8().constData());
                f.set("decalage", c.entree - avant);
                f.set("vitesse", c.vitesse);
                f.set("inverse", c.inverse ? 1 : 0);
                f.set("duree_fichier", c.dureeFichier > 0 ? c.dureeFichier : c.dureeSource);
                f.set("figee", c.figee);
                f.set("ips", m_profil->fps());
                enveloppe->attach(f);
            }
            appliquerEffets(*enveloppe, c.effets, avant, c.duree(), c.chemin, c.entree);
            liste.append(*enveloppe, 0, avant + c.duree() + apres - 1);
        }
        // clip vidéo ou titre (effets compris : leur image est déjà à la taille du montage), sans mode de fusion :
        // pixane_melange le pose tel quel (rapide) quand l'image a la bonne forme, sinon « affine »
        if (!c.estSon && c.effets.fusion <= 0) {
            std::unique_ptr<Mlt::Producer> morceau(liste.get_clip(liste.count() - 1));
            if (morceau && morceau->is_valid()) {
                Mlt::Filter f(*m_profil, "pixane_mode");
                f.set("mode", enveloppe ? -3 : -1);
                if (fusionne)
                    f.set("melee", 1);
                morceau->attach(f);
            }
        }
        indexListe[c.id] = liste.count() - 1;
        t = c.fin();
    }
    int silenceFin = 0; // fin douce du dernier clip : du noir sans son après lui (compte seulement s'il termine le montage)
    if (!dedans && !video) {
        const Clip *dernier = nullptr;
        for (const Clip &c : clips)
            if (c.piste == piste && (!dernier || c.debut > dernier->debut))
                dernier = &c;
        if (dernier && dernier->actif && dernier->fermeture.duree > 0 && dernier->fermeture.courbe == Fondu::DOUCE)
            silenceFin = dernier->fermeture.silence;
        vide(silenceFin);
        t += silenceFin;
    }
    const int longueur = t;

    // transitions : de la dernière à la première (les numéros des clips précédents ne bougent pas)
    std::sort(ici.begin(), ici.end(), [](const auto &a, const auto &b) { return a.coupe > b.coupe; });
    for (const auto &x : std::as_const(ici)) {
        const int i = indexListe.value(x.gauche, -1);
        if (i < 0 || indexListe.value(x.droite, -1) != i + 1)
            continue;
        if (video) {
            std::unique_ptr<Mlt::Transition> image(
                transitions::creer(*m_profil, x.genre, x.dureeEffective, taille));
            liste.mix(i, x.dureeEffective, image.get());
        } else { // son : fondu croisé
            liste.mix(i, x.dureeEffective);
            Mlt::Transition son(*m_profil, "mix");
            if (x.genre == QLatin1String("puissance")) {
                son.set("start", -2.0); // MLT : sinus / cosinus (puissance constante), sur toute la durée
            } else {
                son.set("start", 0.0);
                son.set("end", 1.0);
            }
            liste.mix_add(i + 1, &son);
        }
    }

    // fondus (posés sur la piste, aux positions de la ligne de temps)
    auto ajouterFiltre = [&](const char *service, int debut, int duree, const QByteArray &propriete,
                             const QByteArray &valeurs, const QString &couleur, bool alpha) {
        auto f = std::make_unique<Mlt::Filter>(*m_profil, service);
        if (!f->is_valid())
            return;
        f->set(propriete.constData(), valeurs.constData());
        if (!couleur.isEmpty())
            f->set("couleur", couleur.toUtf8().constData());
        if (alpha)
            f->set("mode", "alpha");
        f->set_in_and_out(debut, debut + duree - 1);
        liste.attach(*f);
        filtres.push_back(std::move(f));
    };
    // volume des clips de son (constant ou suivant des points)
    if (!video)
        for (const Clip &c : clips) {
            if (c.piste != piste || (c.pointsVolume.isEmpty() && std::abs(c.volumeDb) < 0.01))
                continue;
            const ClipPose pose = versPose(c);
            auto gain = [](double db) {
                return db <= VOLUME_MIN + 0.01 ? 0.0 : std::min(4.0, std::pow(10.0, db / 20.0));
            };
            QByteArray cles;
            const int n = c.duree();
            // un point toutes les 6 images entre les points (le volume varie en décibels, pas en gain)
            const int pas = c.pointsVolume.isEmpty() ? n : 6;
            for (int k = 0; k < n; k += pas)
                cles += QByteArray::number(k) + '=' + QByteArray::number(gain(pose.volumeA(c.entree + k)), 'f', 5) + ';';
            for (auto it = c.pointsVolume.cbegin(); it != c.pointsVolume.cend(); ++it)
                if (it.key() > c.entree && it.key() < c.sortie && (it.key() - c.entree) % pas)
                    cles += QByteArray::number(it.key() - c.entree) + '='
                            + QByteArray::number(gain(it.value()), 'f', 5) + ';';
            cles += QByteArray::number(n - 1) + '=' + QByteArray::number(gain(pose.volumeA(c.sortie)), 'f', 5);
            ajouterFiltre("pixane_volume", c.debut, n, "gain", cles, QString(), false);
        }
    // canaux : un côté seul recopié sur les deux (filtre channelcopy du module core de MLT, LGPL), ou mono (mono)
    if (!video)
        for (const Clip &c : clips) {
            if (c.piste != piste || c.canaux <= 0 || !c.actif)
                continue;
            auto f = std::make_unique<Mlt::Filter>(*m_profil, c.canaux == 3 ? "mono" : "channelcopy");
            if (!f->is_valid())
                continue;
            if (c.canaux == 3) {
                f->set("channels", 2);
            } else {
                f->set("from", c.canaux == 1 ? 0 : 1);
                f->set("to", c.canaux == 1 ? 1 : 0);
            }
            f->set_in_and_out(c.debut, c.fin() - 1);
            liste.attach(*f);
            filtres.push_back(std::move(f));
        }
    // réduction du bruit de fond : coupe-bas à 80 Hz (FFmpeg, LGPL), puis notre débruiteur (son_calcul.h)
    if (!video)
        for (const Clip &c : clips) {
            if (c.piste != piste || c.debruitage <= 0)
                continue;
            auto bas = std::make_unique<Mlt::Filter>(*m_profil, "avfilter.highpass");
            auto bruit = std::make_unique<Mlt::Filter>(*m_profil, "pixane_debruit");
            if (!bruit->is_valid())
                continue;
            bruit->set("force", c.debruitage);
            for (auto *f : {bas.get(), bruit.get()}) {
                if (!f->is_valid())
                    continue;
                if (f == bas.get())
                    f->set("av.f", 80);
                f->set_in_and_out(c.debut, c.fin() - 1);
                liste.attach(*f);
            }
            filtres.push_back(std::move(bas));
            filtres.push_back(std::move(bruit));
        }
    // effets du son ajoutés au clip (écho, salle, téléphone…) : filtres de FFmpeg (LGPL) sur la durée du clip
    if (!video)
        for (const Clip &c : clips) {
            if (c.piste != piste || !c.actif)
                continue;
            for (const EffetAjoute &a : c.effets.pile) {
                if (!a.actif || !effets::estSon(a.id.toStdString()))
                    continue;
                for (const effets::FiltreSon &fs : effets::filtresSon(
                         a.id.toStdString(), std::vector<double>(a.valeurs.cbegin(), a.valeurs.cend()))) {
                    auto f = std::make_unique<Mlt::Filter>(*m_profil, ("avfilter." + fs.nom).c_str());
                    if (!f->is_valid())
                        continue;
                    for (const auto &[cle, valeur] : fs.reglages)
                        f->set(("av." + cle).c_str(), valeur.c_str());
                    f->set_in_and_out(c.debut, c.fin() - 1);
                    liste.attach(*f);
                    filtres.push_back(std::move(f));
                }
            }
        }
    for (const Clip &c : clips) {
        if (c.piste != piste)
            continue;
        for (bool ouverture : {true, false}) {
            const Fondu &f = ouverture ? c.ouverture : c.fermeture;
            const int n = std::min(f.duree, c.duree());
            if (n <= 0)
                continue;
            const int debut = ouverture ? c.debut : c.fin() - n, finClip = c.fin();
            const QByteArray cles = ouverture ? "0=0;" + QByteArray::number(n) + "=1"
                                              : "0=1;" + QByteArray::number(n - 1) + "=0";
            if (video) {
                const bool alpha = f.genre == QLatin1String("transparent");
                const QString couleur = f.genre == QLatin1String("blanc") ? QStringLiteral("#ffffff")
                                                                          : QStringLiteral("#000000");
                ajouterFiltre("pixane_fondu", debut, n, "niveau", cles, couleur, alpha);
                if (f.genre == QLatin1String("flou") || f.genre == QLatin1String("film"))
                    filtres.back()->set("mode", f.genre.toUtf8().constData()); // flou / brûlure de film
            } else if (f.courbe == 0) {
                ajouterFiltre("pixane_volume", debut, n, "gain", cles, QString(), false);
            } else {
                // puissance constante (sinus : plus doux à l'oreille) ou exponentiel (régulier en décibels) :
                // une clé toutes les 2 images
                QByteArray c;
                const int fin = ouverture ? n : n - 1; // mêmes bornes que le fondu linéaire
                const bool douce = !ouverture && f.courbe == Fondu::DOUCE;
                const double relance = douce && f.relanceA > 0 ? std::pow(10.0, f.relance / 20) : 1;
                for (int k = 0;; k += relance > 1 ? 1 : 2) {
                    const int i = std::min(k, fin);
                    double t = fin > 0 ? double(i) / fin : 1.0; // avancée du fondu, 0 -> 1
                    if (!ouverture)
                        t = 1 - t; // niveau : 1 -> 0
                    double g = gainCourbe(f.courbe, t);
                    if (relance > 1) { // 0,15 s pour monter, sans à-coup
                        const double u = std::clamp((i - (n - std::min(f.relanceA, n))) / std::max(1.0, 0.15 * m_profil->fps()), 0.0, 1.0);
                        g *= 1 + (relance - 1) * u * u * (3 - 2 * u);
                    }
                    c += QByteArray::number(i) + '=' + QByteArray::number(g, 'f', 5) + ';';
                    if (i == fin)
                        break;
                }
                c.chop(1);
                ajouterFiltre("pixane_volume", debut, n, "gain", c, QString(), false);
                if (const int apres = douce ? queueResonance(clips, finClip, piste, dedans ? 0 : silenceFin) : 0;
                    douce && f.resonance > 0) { // après le fondu : l'écho déborde du clip, dans le noir s'il y en a
                    const double ips = m_profil->fps();
                    auto r = std::make_unique<Mlt::Filter>(*m_profil, "pixane_resonance");
                    if (r->is_valid()) {
                        r->set("force", f.resonance);
                        r->set("montee", std::max(0.0, n / ips - 4)); // secondes depuis le début du fondu
                        r->set("duree", (n + apres) / ips);
                        r->set("ips", ips);
                        r->set_in_and_out(debut, debut + n + apres - 1);
                        liste.attach(*r);
                        filtres.push_back(std::move(r));
                    }
                }
            }
        }
    }
    // passage par le noir / le blanc : l'image s'efface vers la couleur puis revient
    if (video)
        for (const auto &x : std::as_const(ici)) {
            const QString couleur = transitions::couleurPassage(x.genre);
            if (couleur.isEmpty())
                continue;
            const int d = x.dureeEffective, m = d / 2;
            const QByteArray cles =
                "0=1;" + QByteArray::number(m) + "=0;" + QByteArray::number(d - 1) + "=1";
            ajouterFiltre("pixane_fondu", x.debut, d, "niveau", cles, couleur, false);
        }
    return longueur;
}

std::shared_ptr<Mlt::Playlist> Moteur::producteurContenu(const Clip &c)
{
    auto liste = std::make_shared<Mlt::Playlist>(*m_profil);
    m_vivants.push_back(liste);
    const auto contenu = c.contenu;
    if (contenu->clips.isEmpty())
        return liste;
    // le contenu devient le montage le temps de remplir la liste
    QVector<Clip> clips = contenu->clips;
    for (Clip &x : clips)
        x.piste = c.piste; // l'élément a pu changer de piste
    QVector<Trans> trans = contenu->transitions;
    std::swap(m_clips, clips);
    std::swap(m_transitions, trans);
    const int decalage = m_decalageContenu;
    m_decalageContenu += c.debut - c.entree;
    std::vector<std::unique_ptr<Mlt::Filter>> filtres; // la liste les garde
    remplirPiste(*liste, c.piste, !c.estSon, filtres, contenu.get());
    m_decalageContenu = decalage;
    std::swap(m_clips, clips);
    std::swap(m_transitions, trans);
    return liste;
}

void Moteur::reconstruire()
{
    appliquerTailleSortie(); // la taille du montage a peut-être changé (premier clip, projet ouvert)
    // L'aperçu dessine peut-être encore une image prise dans les anciennes pistes : ce qui n'appartenait qu'à
    // elles (morceaux, caches vidés) reste en vie une reconstruction de plus.
    m_anciens = std::move(m_vivants);
    m_vivants.clear();
    construireTracteur();
    m_montage = tousLesClips();
    m_decalageContenu = 0;
    m_tracteur->lock();
    int finMontage = 0;
    for (const PisteInfo &pisteInfo : std::as_const(m_pistes)) {
        const int piste = pisteInfo.id;
        const bool video = pisteInfo.video;
        Mlt::Playlist &liste = *m_listes.value(piste);
        for (auto &f : m_filtres[piste])
            liste.detach(*f);
        m_filtres[piste].clear();
        liste.clear();
        // piste vidéo : image seulement ; piste audio : son seulement (hide : 1 = image, 2 = son, 3 = les deux)
        liste.set("hide", video ? (pisteInfo.masquee ? 3 : 2) : (pisteInfo.muette ? 3 : 1));
        if (!video && !pisteInfo.son.sansEgaliseur()) { // égaliseur et compresseur de la piste
            auto f = std::make_unique<Mlt::Filter>(*m_profil, "pixane_egaliseur");
            if (f->is_valid()) {
                QByteArray b;
                for (double g : pisteInfo.son.bandes)
                    b += QByteArray::number(g, 'f', 2) + ' ';
                f->set("bandes", b.trimmed().constData());
                f->set("compresseur", pisteInfo.son.compresseur);
                liste.attach(*f);
                m_filtres[piste].push_back(std::move(f));
            }
        }
        if (!video) { // plugins VST3 / CLAP de la piste, dans l'ordre
            std::vector<hoteson::Element> l;
            for (const PluginSon &ps : pisteInfo.son.plugins)
                if (ps.actif)
                    l.push_back({ps.genre.toStdString(), ps.chemin.toUtf8().toStdString(), ps.id.toStdString(),
                                 ps.etat.toStdString()});
            if (!l.empty()) {
                auto f = std::make_unique<Mlt::Filter>(*m_profil, "pixane_plugins");
                if (f->is_valid()) {
                    f->set("plugins", hoteson::ecrireListe(l).c_str());
                    liste.attach(*f);
                    m_filtres[piste].push_back(std::move(f));
                }
            }
        }

        finMontage = std::max(finMontage, remplirPiste(liste, piste, video, m_filtres[piste]));
    }
    m_montage.clear();
    m_fond->clear();
    if (finMontage > 0)
        m_fond->append(*m_noir, 0, finMontage - 1); // aussi long que le montage
    m_tracteur->unlock();
    m_tracteur->refresh();
    if (!m_sortie && !m_clips.isEmpty()) {
        demarrerSortie();
        majLecture();
    } else if (m_sortie) {
        if (m_position >= duree())
            m_position = std::max(0, duree() - 1);
        majLecture();
        lecteur().seek(m_position);
        rafraichir();
    }
    if (!m_silencieux) {
        tenirFichiers();
        m_liberation->start();
        emit montageChange();
    }
}

// Les images n'en font pas partie : Pixane Photo doit pouvoir les réenregistrer pendant le montage.
void Moteur::tenirFichiers()
{
    QSet<QString> f;
    listerFichiers(m_clips, f, false);
    m_tenus.removeIf([&](const QHash<QString, std::shared_ptr<FichierTenu>>::iterator &it) { return !f.contains(it.key()); });
    for (const QString &c : std::as_const(f))
        if (!m_tenus.contains(c))
            m_tenus.insert(c, std::make_shared<FichierTenu>(c));
}

void Moteur::listerFichiers(const QVector<Clip> &clips, QSet<QString> &fichiers, bool images)
{
    for (const Clip &c : clips) {
        if (c.contenu)
            listerFichiers(c.contenu->clips, fichiers, images);
        else if (!c.chemin.isEmpty() && (images || !c.estImage))
            fichiers.insert(c.chemin);
    }
}

QStringList Moteur::fichiersDuMontage() const
{
    QSet<QString> f;
    listerFichiers(m_clips, f);
    return QStringList(f.cbegin(), f.cend());
}

bool Moteur::refermer(QVector<Clip> &clips, const QSet<QString> &garder)
{
    bool fait = false;
    for (int i = 0; i < clips.size(); ++i) {
        const Clip &c = clips.at(i); // lecture seule : ne recopie la liste que s'il y a quelque chose à refermer
        if (c.contenu) {
            QVector<Clip> dedans = c.contenu->clips;
            if (refermer(dedans, garder)) {
                auto k = std::make_shared<Contenu>(*c.contenu); // partagé : remplacé, jamais modifié
                k->clips = dedans;
                clips[i].contenu = k;
                fait = true;
            }
        } else if (c.source && !c.chemin.isEmpty() && !garder.contains(c.chemin)) {
            clips[i].source.reset();
            fait = true;
        }
    }
    return fait;
}

void Moteur::refermer(Historique &h)
{
    for (Etat &e : h.etats)
        refermer(e.clips, {});
}

void Moteur::refermer(Instantane &e) const
{
    QSet<QString> garder;
    listerFichiers(m_clips, garder);
    refermer(e.clips, garder);
}

void Moteur::libererFichiers()
{
    if (enLecture()) // rien ne s'arrête pendant la lecture : repris à la pause
        return;
    QSet<QString> garder;
    listerFichiers(m_clips, garder);
    bool fait = refermer(m_pressePapier, garder);
    for (Etat &e : m_historique)
        fait = refermer(e.clips, garder) || fait;
    for (auto it = m_lecteursImages.begin(); it != m_lecteursImages.end();) {
        const bool utile = garder.contains(it.key());
        fait = fait || !utile;
        it = utile ? std::next(it) : m_lecteursImages.erase(it);
    }
    for (auto it = m_figees.begin(); it != m_figees.end();) { // « chemin|image »
        const bool utile = garder.contains(it.key().left(it.key().lastIndexOf(QLatin1Char('|'))));
        fait = fait || !utile;
        it = utile ? std::next(it) : m_figees.erase(it);
    }
    if (!fait)
        return;
    // les pistes d'avant tiennent encore ces fichiers (voir reconstruire) : la sortie s'arrête le temps de les lâcher
    const bool enMarche = m_sortie && !m_sortie->is_stopped();
    if (enMarche)
        m_sortie->stop();
    m_anciens.clear();
    if (enMarche) {
        m_sortie->start();
        lecteur().seek(m_position);
        rafraichir();
    }
    emit fichiersLiberes();
}

std::shared_ptr<Mlt::Producer> Moteur::lecteurPartage(const Clip &c, Lecteurs &lecteurs)
{
    if (c.figee >= 0 || std::abs(c.vitesse - 1) > 1e-6 || c.inverse) { // lecteur à part
        auto p = creerSource(c);
        return p && p->is_valid() ? p : nullptr;
    }
    const QString cle = c.chemin + (c.estImage ? QStringLiteral("|image") : c.estSon ? QStringLiteral("|son%1").arg(c.pisteSon) : QStringLiteral("|video"));
    if (auto p = lecteurs.value(cle))
        return p;
    auto p = std::make_shared<Mlt::Producer>(*m_profil, c.chemin.toUtf8().constData());
    if (!p->is_valid())
        return nullptr;
    if (c.estImage) {
        p->set("length", c.dureeSource);
        p->set("out", c.dureeSource - 1);
        figer(*p, *m_profil);
    } else if (c.estSon && !estFichierSon(c.chemin) && aUnFlux(*p, "video")) {
        p->set("video_index", -1); // le son d'une vidéo : sans décoder l'image
    } else if (QString::fromUtf8(p->get("mlt_service")) == QLatin1String("pixane_lottie")) {
        preparerAnimation(*p, c.dureeSource);
    }
    if (c.estSon) {
        pistesson::choisir(*p, c.pisteSon);
        if (const auto sons = pistesson::lire(*p); !sons.isEmpty())
            pistesson::noter(c.chemin, sons);
    }
    lecteurs.insert(cle, p);
    return p;
}

void Moteur::rouvrirSources()
{
    Lecteurs lecteurs;
    QSet<QString> absents;
    std::function<bool(QVector<Clip> &)> ouvrir = [&](QVector<Clip> &clips) { // faux : rien à changer
        bool change = false;
        for (int i = int(clips.size()) - 1; i >= 0; --i) {
            const Clip &c = clips.at(i);
            if (c.contenu) {
                QVector<Clip> dedans = c.contenu->clips;
                if (!ouvrir(dedans))
                    continue;
                change = true;
                if (dedans.isEmpty()) {
                    clips.removeAt(i);
                    continue;
                }
                auto k = std::make_shared<Contenu>(*c.contenu);
                // clip du bord absent : plus d'images en plus de ce côté (comme à l'ouverture d'un projet)
                if (dedans.first().debut != k->margeAvant)
                    k->margeAvant = 0;
                if (dedans.last().fin() + k->margeApres != c.dureeSource)
                    k->margeApres = 0;
                k->clips = dedans;
                clips[i].contenu = k;
            } else if (!c.source && !c.estTitre && !c.chemin.isEmpty()) {
                change = true;
                auto p = QFileInfo::exists(c.chemin) ? lecteurPartage(c, lecteurs) : nullptr;
                if (p) {
                    clips[i].source = p;
                } else {
                    absents.insert(c.chemin);
                    clips.removeAt(i);
                }
            }
        }
        return change;
    };
    if (!ouvrir(m_clips))
        return;
    if (!absents.isEmpty())
        nettoyerTransitions();
    if (m_etat >= 0 && m_etat < m_historique.size()) {
        m_historique[m_etat].clips = m_clips;
        m_historique[m_etat].transitions = m_transitions;
    }
    if (!absents.isEmpty())
        emit fichiersAbsents(QStringList(absents.cbegin(), absents.cend()));
}

void Moteur::qualiteArret(bool arret)
{
    if (arret == m_arret)
        return;
    const bool avant = proxysUtilises();
    m_arret = arret;
    m_glisse = false;
    if (m_finGlisse)
        m_finGlisse->stop();
    basculerProxys(avant);
    if (m_qualite > 1)
        appliquerTailleSortie(); // lecture : qualité choisie ; arrêt : image nette
}

void Moteur::basculerProxys(bool avant)
{
    if (proxysUtilises() != avant && !m_proxys.isEmpty() && m_tracteur) {
        m_silencieux = true;
        reconstruire(); // refait aussi la lecture (majLecture)
        m_silencieux = false;
    } else {
        majLecture();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Questions sur le montage

QImage Moteur::imageDuClip(int id, int position, QSize taille) const
{
    const int i = indexDe(id);
    if (i < 0 || m_clips[i].chemin.isEmpty() || m_clips[i].estSon || m_clips[i].estTitre)
        return {};
    const Clip &c = m_clips[i];
    // lecteurs gardés ouverts : demandes répétées (images des caméras pendant la lecture)
    std::shared_ptr<Mlt::Producer> lecteur = m_lecteursImages.value(c.chemin);
    if (!lecteur) {
        if (m_lecteursImages.size() >= 12)
            m_lecteursImages.clear();
        lecteur = std::make_shared<Mlt::Producer>(*m_profil, c.chemin.toUtf8().constData());
        if (!lecteur->is_valid())
            return {};
        if (c.estImage) {
            lecteur->set("length", c.dureeSource);
            lecteur->set("out", c.dureeSource - 1);
        }
        lecteur->set("audio_index", -1);
        m_lecteursImages.insert(c.chemin, lecteur);
    }
    Mlt::Producer &p = *lecteur;
    const ClipPose cp = versPose(c);
    const int k = std::clamp(position - c.debut, 0, std::max(0, cp.duree() - 1));
    if (!c.estImage)
        p.seek(int(std::lround(cp.imageFichier(c.entree + k))));
    std::unique_ptr<Mlt::Frame> f(p.get_frame());
    if (!f)
        return {};
    mlt_image_format format = mlt_image_rgba;
    int l = taille.width(), h = taille.height();
    const uint8_t *o = f->get_image(format, l, h);
    if (!o || format != mlt_image_rgba)
        return {};
    return QImage(o, l, h, l * 4, QImage::Format_RGBA8888).copy();
}

ClipPose Moteur::versPose(const Clip &c)
{
    ClipPose p;
    p.id = c.id;
    p.nom = c.nom;
    p.chemin = c.estTitre ? QString() : c.chemin;
    p.piste = c.piste;
    p.debut = c.debut;
    p.entree = c.entree;
    p.sortie = c.sortie;
    p.dureeSource = c.dureeSource;
    p.lien = c.lien;
    p.estTitre = c.estTitre;
    p.estImage = c.estImage;
    p.estSon = c.estSon;
    p.titre = c.titre;
    p.ouverture = c.ouverture;
    p.fermeture = c.fermeture;
    p.volumeDb = c.volumeDb;
    p.pointsVolume = c.pointsVolume;
    p.vitesse = c.vitesse;
    p.inverse = c.inverse;
    p.dureeFichier = c.dureeFichier;
    p.figee = c.figee;
    p.separation = c.separation;
    p.debruitage = c.debruitage;
    p.actif = c.actif;
    p.couleur = c.couleur;
    p.canaux = c.canaux;
    p.pisteSon = c.pisteSon;
    p.mix = c.mix;
    p.effets = c.effets;
    p.motion = c.motion;
    return p;
}

double cles::valeur(const Cles &c, int image, double sinon)
{
    if (c.isEmpty())
        return sinon;
    const auto apres = c.lowerBound(image);
    if (apres == c.cbegin())
        return apres->valeur;
    if (apres == c.cend())
        return std::prev(apres)->valeur;
    if (apres.key() == image)
        return apres->valeur;
    const auto avant = std::prev(apres);
    double t = double(image - avant.key()) / (apres.key() - avant.key());
    switch (avant->forme) {
    case 1: t = t * t * (3 - 2 * t); break;
    case 2: t = t * t; break;
    case 3: t = 1 - (1 - t) * (1 - t); break;
    case 4: t = 0; break;
    default: break;
    }
    return avant->valeur + (apres->valeur - avant->valeur) * t;
}

QStringList cles::formes()
{
    return {QObject::tr("Régulière"), QObject::tr("Douce"),
            QObject::tr("Qui accélère"), QObject::tr("Qui ralentit"),
            QObject::tr("Par saut")};
}

const std::vector<std::pair<QString, double Effets::*>> &effetsAnimables()
{
    static const std::vector<std::pair<QString, double Effets::*>> l{
        {QStringLiteral("luminosite"), &Effets::luminosite}, {QStringLiteral("contraste"), &Effets::contraste},
        {QStringLiteral("saturation"), &Effets::saturation}, {QStringLiteral("temperature"), &Effets::temperature},
        {QStringLiteral("teinte"), &Effets::teinte},
        {QStringLiteral("gauche"), &Effets::gauche},         {QStringLiteral("droite"), &Effets::droite},
        {QStringLiteral("haut"), &Effets::haut},             {QStringLiteral("bas"), &Effets::bas},
        {QStringLiteral("zoom"), &Effets::zoom},             {QStringLiteral("x"), &Effets::x},
        {QStringLiteral("y"), &Effets::y},                   {QStringLiteral("rotation"), &Effets::rotation},
        {QStringLiteral("opacite"), &Effets::opacite},       {QStringLiteral("flou"), &Effets::flou},
        {QStringLiteral("nettete"), &Effets::nettete},       {QStringLiteral("vignette"), &Effets::vignette},
        {QStringLiteral("grain"), &Effets::grain},           {QStringLiteral("glitch"), &Effets::glitch},
        {QStringLiteral("tolerance"), &Effets::tolerance},   {QStringLiteral("douceur"), &Effets::douceurFond},
        {QStringLiteral("debordement"), &Effets::reflet},    {QStringLiteral("masque_x"), &Effets::masqueX},
        {QStringLiteral("masque_y"), &Effets::masqueY},      {QStringLiteral("masque_l"), &Effets::masqueL},
        {QStringLiteral("masque_h"), &Effets::masqueH},      {QStringLiteral("masque_douceur"), &Effets::masqueDouceur}};
    return l;
}

double Effets::a(const QString &nom, int image) const
{
    for (const auto &[n, champ] : effetsAnimables())
        if (n == nom)
            return cles::valeur(cles.value(nom), image, this->*champ);
    return 0;
}

bool Effets::couleurs() const
{
    for (const char *n : {"luminosite", "contraste", "saturation", "temperature", "teinte"})
        if (aDesCles(QLatin1String(n)))
            return true;
    for (const auto &c : courbes)
        if (c.size() >= 2)
            return true;
    return std::abs(luminosite) > 0.01 || std::abs(contraste) > 0.01 || std::abs(saturation - 100) > 0.01
           || std::abs(temperature) > 0.01 || std::abs(teinte) > 0.01 || !ombres.neutre() || !moyens.neutre()
           || !lumieres.neutre() || !lut.isEmpty();
}

bool Effets::style() const
{
    for (const char *n : {"flou", "nettete", "vignette", "grain", "glitch"})
        if (aDesCles(QLatin1String(n)))
            return true;
    return flou > 0.01 || nettete > 0.01 || vignette > 0.01 || grain > 0.01 || glitch > 0.01 || debruit > 0.01;
}

bool Effets::recadre() const
{
    for (const char *n : {"gauche", "droite", "haut", "bas"})
        if (aDesCles(QLatin1String(n)))
            return true;
    return gauche + droite + haut + bas > 0.01;
}

bool Effets::cadre() const
{
    auto bouge = [](double z, double x, double y) { return std::abs(z - 100) > 0.01 || std::abs(x) > 0.01 || std::abs(y) > 0.01; };
    for (const char *n : {"zoom", "x", "y", "rotation", "opacite"})
        if (aDesCles(QLatin1String(n)))
            return true;
    return bouge(zoom, x, y) || (anime && bouge(zoomFin, xFin, yFin)) || std::abs(rotation) > 0.01
           || std::abs(opacite - 100) > 0.01;
}

QJsonObject Effets::versJson() const
{
    QJsonObject o;
    auto mettre = [&o](const char *cle, double v, double neutre) {
        if (std::abs(v - neutre) > 1e-6)
            o.insert(QLatin1String(cle), v);
    };
    mettre("luminosite", luminosite, 0);
    mettre("contraste", contraste, 0);
    mettre("saturation", saturation, 100);
    mettre("temperature", temperature, 0);
    mettre("teinte", teinte, 0);
    {
        QJsonArray roues;
        bool utile = false;
        for (const couleurs::Roue *w : {&ombres, &moyens, &lumieres}) {
            roues.append(QJsonArray{w->x, w->y, w->niveau});
            utile = utile || !w->neutre();
        }
        if (utile)
            o.insert("roues", roues);
        QJsonArray lc;
        bool courbe = false;
        for (const auto &c : courbes) {
            QJsonArray pts;
            for (const auto &[x, y] : c)
                pts.append(QJsonArray{x, y});
            lc.append(pts);
            courbe = courbe || c.size() >= 2;
        }
        if (courbe)
            o.insert("courbes", lc);
        if (!lut.isEmpty()) {
            o.insert("lut", lut);
            mettre("force_lut", forceLut, 100);
        }
    }
    mettre("gauche", gauche, 0);
    mettre("droite", droite, 0);
    mettre("haut", haut, 0);
    mettre("bas", bas, 0);
    mettre("zoom", zoom, 100);
    mettre("x", x, 0);
    mettre("y", y, 0);
    if (anime) {
        o.insert("anime", true);
        o.insert("zoom_fin", zoomFin);
        o.insert("x_fin", xFin);
        o.insert("y_fin", yFin);
    }
    mettre("rotation", rotation, 0);
    if (miroir > 0)
        o.insert("miroir", miroir);
    if (lumieresHdr > 0)
        o.insert("lumieres_hdr", lumieresHdr);
    mettre("opacite", opacite, 100);
    if (fusion > 0)
        o.insert("fusion", fusion);
    mettre("flou", flou, 0);
    mettre("nettete", nettete, 0);
    mettre("vignette", vignette, 0);
    mettre("grain", grain, 0);
    mettre("glitch", glitch, 0);
    mettre("debruit", debruit, 0);
    if (incruster) {
        o.insert("incruster", true);
        o.insert("couleur_fond", QStringLiteral("#%1").arg(couleurFond & 0xFFFFFF, 6, 16, QLatin1Char('0')));
        mettre("tolerance", tolerance, -1);
        mettre("douceur_fond", douceurFond, -1);
        mettre("reflet", reflet, -1);
    }
    if (masque > 0) {
        o.insert("masque", masque);
        if (masqueInverse)
            o.insert("masque_inverse", true);
        mettre("masque_x", masqueX, -1000);
        mettre("masque_y", masqueY, -1000);
        mettre("masque_l", masqueL, -1000);
        mettre("masque_h", masqueH, -1000);
        mettre("masque_douceur", masqueDouceur, -1000);
    }
    if (!cles.isEmpty()) {
        QJsonObject co;
        for (auto it = cles.cbegin(); it != cles.cend(); ++it) {
            QJsonArray l;
            for (auto k = it->cbegin(); k != it->cend(); ++k)
                l.append(QJsonArray{k.key(), k->valeur, k->forme});
            co.insert(it.key(), l);
        }
        o.insert("cles", co);
    }
    if (!pile.isEmpty()) {
        QJsonArray l;
        for (const EffetAjoute &a : pile) {
            QJsonArray v;
            for (double x : a.valeurs)
                v.append(x);
            QJsonObject eo{{"id", a.id}, {"valeurs", v}};
            if (!a.actif)
                eo.insert("actif", false);
            l.append(eo);
        }
        o.insert("pile", l);
    }
    if (!cadrage.isEmpty())
        o.insert("cadrage", cadrage);
    if (detourer)
        o.insert("detourer", true);
    if (!textes.isEmpty()) {
        QJsonArray couches;
        for (const auto &c : textes) {
            QJsonArray z;
            for (const QRectF &r : c.zones)
                z.append(QJsonArray{r.left(), r.top(), r.right(), r.bottom()});
            QJsonObject co{{"mode", c.mode}, {"zones", z}};
            if (!c.pinceau.isNull())
                co.insert("pinceau", texteefface::pinceauVersTexte(c.pinceau));
            if (c.debut >= 0)
                co.insert("debut", c.debut);
            if (c.fin >= 0)
                co.insert("fin", c.fin);
            if (c.suite)
                co.insert("suite", true);
            if (c.suivi >= 0)
                co.insert("suivi", c.suivi);
            if (c.fines)
                co.insert("fines", true);
            couches.append(co);
        }
        o.insert("textes", couches);
    }
    return o;
}

Effets Effets::depuisJson(const QJsonObject &o)
{
    Effets e;
    auto lire = [&o](const char *cle, double neutre, double mini, double maxi) {
        return std::clamp(o.value(QLatin1String(cle)).toDouble(neutre), mini, maxi);
    };
    e.luminosite = lire("luminosite", 0, -100, 100);
    e.contraste = lire("contraste", 0, -100, 100);
    e.saturation = lire("saturation", 100, 0, 200);
    e.temperature = lire("temperature", 0, -100, 100);
    e.teinte = lire("teinte", 0, -100, 100);
    {
        const QJsonArray roues = o.value("roues").toArray();
        couleurs::Roue *w[3] = {&e.ombres, &e.moyens, &e.lumieres};
        for (int k = 0; k < 3 && k < roues.size(); ++k) {
            const QJsonArray a = roues[k].toArray();
            if (a.size() == 3)
                *w[k] = {std::clamp(a[0].toDouble(), -1.0, 1.0), std::clamp(a[1].toDouble(), -1.0, 1.0),
                         std::clamp(a[2].toDouble(), -100.0, 100.0)};
        }
        const QJsonArray lc = o.value("courbes").toArray();
        for (int k = 0; k < 4 && k < lc.size(); ++k) {
            for (const QJsonValue &v : lc[k].toArray()) {
                const QJsonArray a = v.toArray();
                if (a.size() == 2)
                    e.courbes[k].emplace_back(std::clamp(a[0].toDouble(), 0.0, 1.0), std::clamp(a[1].toDouble(), 0.0, 1.0));
            }
            std::sort(e.courbes[k].begin(), e.courbes[k].end());
        }
        e.lut = o.value("lut").toString();
        e.forceLut = lire("force_lut", 100, 0, 100);
    }
    e.gauche = lire("gauche", 0, 0, 100);
    e.droite = lire("droite", 0, 0, 100);
    e.haut = lire("haut", 0, 0, 100);
    e.bas = lire("bas", 0, 0, 100);
    e.zoom = lire("zoom", 100, 1, 1000);
    e.x = lire("x", 0, -200, 200);
    e.y = lire("y", 0, -200, 200);
    e.anime = o.value("anime").toBool();
    e.zoomFin = lire("zoom_fin", 100, 1, 1000);
    e.xFin = lire("x_fin", 0, -200, 200);
    e.yFin = lire("y_fin", 0, -200, 200);
    e.rotation = lire("rotation", 0, -360, 360);
    e.miroir = std::clamp(o.value("miroir").toInt(), 0, 3);
    if (const int n = o.value("lumieres_hdr").toInt(); n > 0)
        e.lumieresHdr = std::clamp(n, 203, 1000);
    e.opacite = lire("opacite", 100, 0, 100);
    e.fusion = std::clamp(o.value("fusion").toInt(), 0, 9);
    e.flou = lire("flou", 0, 0, 100);
    e.nettete = lire("nettete", 0, 0, 100);
    e.vignette = lire("vignette", 0, 0, 100);
    e.grain = lire("grain", 0, 0, 100);
    e.glitch = lire("glitch", 0, 0, 100);
    e.debruit = lire("debruit", 0, 0, 100);
    e.incruster = o.value("incruster").toBool();
    if (const QString c = o.value("couleur_fond").toString(); c.startsWith(QLatin1Char('#')))
        e.couleurFond = int(c.mid(1).toUInt(nullptr, 16) & 0xFFFFFF);
    e.tolerance = lire("tolerance", 35, 0, 100);
    e.douceurFond = lire("douceur_fond", 15, 0, 100);
    e.reflet = lire("reflet", 50, 0, 100);
    e.masque = std::clamp(o.value("masque").toInt(), 0, 2);
    e.masqueInverse = o.value("masque_inverse").toBool();
    e.masqueX = lire("masque_x", 50, -100, 200);
    e.masqueY = lire("masque_y", 50, -100, 200);
    e.masqueL = lire("masque_l", 60, 0, 300);
    e.masqueH = lire("masque_h", 60, 0, 300);
    e.masqueDouceur = lire("masque_douceur", 10, 0, 100);
    const QJsonObject co = o.value("cles").toObject();
    for (const auto &[nom, champ] : effetsAnimables()) {
        Cles c;
        for (const QJsonValue &v : co.value(nom).toArray()) {
            const QJsonArray a = v.toArray();
            if (a.size() >= 2)
                c.insert(a[0].toInt(), Cle{a[1].toDouble(), std::clamp(a.size() > 2 ? a[2].toInt() : 1, 0, 4)});
        }
        if (!c.isEmpty())
            e.cles.insert(nom, c);
    }
    for (auto it = co.constBegin(); it != co.constEnd(); ++it) { // réglages des effets ajoutés
        if (!it.key().startsWith(QLatin1String("pile.")))
            continue;
        Cles c;
        for (const QJsonValue &v : it.value().toArray()) {
            const QJsonArray a = v.toArray();
            if (a.size() >= 2)
                c.insert(a[0].toInt(), Cle{a[1].toDouble(), std::clamp(a.size() > 2 ? a[2].toInt() : 1, 0, 4)});
        }
        if (!c.isEmpty())
            e.cles.insert(it.key(), c);
    }
    for (const QJsonValue &v : o.value("pile").toArray()) {
        const QJsonObject eo = v.toObject();
        EffetAjoute a;
        a.id = eo.value("id").toString();
        if (!effets::definition(a.id.toStdString()))
            continue; // effet inconnu (projet d'une version plus récente)
        for (const QJsonValue &x : eo.value("valeurs").toArray())
            a.valeurs << x.toDouble();
        a.actif = eo.value("actif").toBool(true);
        e.pile << a;
    }
    e.cadrage = o.value("cadrage").toString();
    if (e.cadrage != QLatin1String("remplir") && e.cadrage != QLatin1String("origine"))
        e.cadrage.clear();
    e.detourer = o.value("detourer").toBool();
    // « textes » : une couche par texte enlevé ; « texte » : une seule couche (projets du début)
    QJsonArray couches = o.value("textes").toArray();
    if (couches.isEmpty() && o.value("texte").isObject())
        couches.append(o.value("texte"));
    for (const QJsonValue &cv : std::as_const(couches)) {
        const QJsonObject tx = cv.toObject();
        texteefface::Couche c;
        c.mode = std::clamp(tx.value("mode").toInt(), 0, 2);
        for (const QJsonValue &v : tx.value("zones").toArray()) {
            const QJsonArray a = v.toArray();
            if (a.size() != 4)
                continue;
            QRectF r(QPointF(std::clamp(a[0].toDouble(), 0.0, 1.0), std::clamp(a[1].toDouble(), 0.0, 1.0)),
                     QPointF(std::clamp(a[2].toDouble(), 0.0, 1.0), std::clamp(a[3].toDouble(), 0.0, 1.0)));
            r = r.normalized();
            if (r.width() > 1e-4 && r.height() > 1e-4)
                c.zones << r;
        }
        c.pinceau = texteefface::pinceauDepuisTexte(tx.value("pinceau").toString());
        c.debut = tx.value("debut").toDouble(-1);
        c.fin = tx.value("fin").toDouble(-1);
        c.suite = tx.value("suite").toBool() && !e.textes.isEmpty();
        c.suivi = c.mode == 2 ? tx.value("suivi").toDouble(-1) : -1;
        c.fines = c.suivi >= 0 && tx.value("fines").toBool();
        if (!c.vide())
            e.textes << c;
    }
    return e;
}

double ClipPose::imageFichier(double imageSource) const
{
    if (figee >= 0)
        return figee;
    const double f = imageSource * vitesse;
    return std::clamp(inverse ? dureeFichier - 1 - f : f, 0.0, std::max(0.0, dureeFichier - 1.0));
}

double ClipPose::volumeA(int imageSource) const
{
    if (pointsVolume.isEmpty())
        return volumeDb;
    auto it = pointsVolume.lowerBound(imageSource);
    if (it == pointsVolume.cbegin())
        return it.value();
    if (it == pointsVolume.cend())
        return std::prev(it).value();
    if (it.key() == imageSource)
        return it.value();
    const auto a = std::prev(it);
    const double t = double(imageSource - a.key()) / double(it.key() - a.key());
    return a.value() + (it.value() - a.value()) * t;
}

ClipPose Moteur::poseComplete(const Clip &c) const
{
    ClipPose p = versPose(c);
    std::function<void(const Clip &)> ajouter = [&](const Clip &e) {
        for (const Clip &x : deplier(e))
            if (x.contenu) {
                ajouter(x);
            } else {
                p.morceaux << versPose(x);
                p.morceaux.last().id = c.id; // pour l'extérieur, c'est l'élément
            }
    };
    ajouter(c);
    return p;
}

QVector<ClipPose> Moteur::clipsDeplies() const
{
    QVector<ClipPose> l;
    for (const Clip &c : m_clips) {
        const ClipPose p = poseComplete(c);
        if (c.contenu)
            l << p.morceaux;
        else
            l << p;
    }
    return l;
}

ClipPose Moteur::clipPrincipal() const
{
    const QVector<ClipPose> liste = clipsDeplies();
    QHash<QString, qint64> durees; // par fichier (l'image et le son d'une vidéo comptés à part)
    auto cle = [](const ClipPose &c) { return (c.estSon ? QStringLiteral("s|") : QStringLiteral("i|")) + c.chemin; };
    auto rang = [](const ClipPose &c) {
        return c.estSon ? 0 : c.motion.vide() && !projets_motion::source(c.chemin).isEmpty() ? 1 : c.estImage ? 2 : 3;
    };
    for (const ClipPose &c : liste)
        if (!c.estTitre && !c.chemin.isEmpty())
            durees[cle(c)] += c.duree();
    ClipPose p;
    for (const ClipPose &c : liste) {
        if (c.estTitre || c.chemin.isEmpty())
            continue;
        // à égalité : le premier sur la ligne de temps
        const auto note = [&](const ClipPose &x) { return std::tuple(rang(x), durees.value(cle(x)), -x.debut, -x.id); };
        if (p.chemin.isEmpty() || note(c) > note(p))
            p = c;
    }
    return p;
}

QVector<ClipPose> Moteur::clips() const
{
    QVector<ClipPose> l;
    for (const Clip &c : m_clips)
        l << poseComplete(c);
    return l;
}

QVector<ClipPose> Moteur::clipsDe(int piste) const
{
    QVector<ClipPose> l;
    for (const Clip &c : m_clips)
        if (c.piste == piste)
            l << poseComplete(c);
    return l;
}

QVector<ClipPose> Moteur::clipsV1() const
{
    return clipsDe(pisteVideo(0));
}

ClipPose Moteur::clip(int id) const
{
    const int i = indexDe(id);
    return i < 0 ? ClipPose{} : poseComplete(m_clips[i]);
}

int Moteur::clipA(int position, int piste) const
{
    for (int k = int(m_pistes.size()) - 1; k >= 0; --k) { // pistes vidéo du haut d'abord
        const PisteInfo &p = m_pistes[k];
        if (piste >= 0 ? p.id != piste : !p.video)
            continue;
        for (const Clip &c : m_clips)
            if (c.piste == p.id && position >= c.debut && position < c.fin())
                return c.id;
    }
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
        .arg(QLocale().toString(m_profil->fps(), 'g', 4))
        + (enHdr() ? QStringLiteral(" · ") + hdr::nom(m_lumiere) : QString());
}

double Moteur::rapportAffichage() const
{
    const double r = m_profil->dar();
    return r > 0 ? r : 16.0 / 9.0;
}

QSizeF Moteur::tailleAffichee(const QString &chemin) const
{
    if (chemin.isEmpty() || estFichierSon(chemin))
        return {};
    if (const auto it = m_tailles.constFind(chemin); it != m_tailles.cend())
        return *it;
    QSizeF t;
    Mlt::Profile profil; // à part : ne change rien au montage
    Mlt::Producer p(profil, chemin.toUtf8().constData());
    if (p.is_valid() && QString::fromUtf8(p.get("mlt_service")) != QLatin1String("color")) {
        p.probe(); // la rotation des vidéos de téléphone est comprise dans meta.media.width / height
        const int l = p.get_int("meta.media.width"), h = p.get_int("meta.media.height");
        const double sn = p.get_double("meta.media.sample_aspect_num"), sd = p.get_double("meta.media.sample_aspect_den");
        const double aspect = sn > 0 && sd > 0 ? sn / sd : 1;
        if (l > 0 && h > 0)
            t = QSizeF(l * aspect, h);
    }
    if (!t.isEmpty()) // fichier absent : essayé de nouveau plus tard
        m_tailles.insert(chemin, t);
    return t;
}

bool Moteur::tailleDifferente(const QString &chemin) const
{
    // le premier clip vidéo donne sa taille au montage
    if (estFichierSon(chemin) || (!m_profilFixe && !estImageFixe(chemin)))
        return false;
    const QSizeF t = tailleAffichee(chemin);
    if (t.isEmpty())
        return false;
    const double h = m_profil->height(), l = h * rapportAffichage();
    return std::abs(t.width() / l - 1) > 0.01 || std::abs(t.height() / h - 1) > 0.01;
}

double Moteur::facteurCadrage(const QString &cadrage, const QString &chemin) const
{
    if (cadrage.isEmpty())
        return 1;
    const QSizeF t = tailleAffichee(chemin);
    if (t.isEmpty())
        return 1;
    const double h = m_profil->height(), l = h * rapportAffichage();
    const double x = l / t.width(), y = h / t.height();
    return cadrage == QLatin1String("remplir") ? std::max(x, y) / std::min(x, y) : 1 / std::min(x, y);
}

bool Moteur::reglerCadrage(int id, const QString &cadrage)
{
    if (clipVerrouille(id))
        return false;
    const int i = indexDe(id);
    if (i < 0 || m_clips[i].estSon || m_clips[i].estTitre || m_clips[i].effets.cadrage == cadrage)
        return false;
    m_clips[i].effets.cadrage = cadrage;
    memoriser(tr("Taille dans le montage"));
    return true;
}

QSize Moteur::tailleImage() const
{
    return QSize(m_profil->width(), m_profil->height());
}

QImage Moteur::imageDuMontage(int position)
{
    QTemporaryDir dossier;
    const QString xml = dossier.filePath(QStringLiteral("image.mlt"));
    if (!dossier.isValid() || !enregistrerMontage(xml))
        return {};
    Mlt::Profile profil;
    Mlt::Producer p(profil, "xml", xml.toUtf8().constData());
    profil.set_explicit(1);
    if (!p.is_valid())
        return {};
    p.seek(std::clamp(position, 0, std::max(0, p.get_playtime() - 1)));
    std::unique_ptr<Mlt::Frame> f(p.get_frame());
    if (!f || !f->is_valid())
        return {};
    f->set("consumer.rescale", "bicubic");
    mlt_image_format format = mlt_image_rgba;
    int l = profil.width(), h = profil.height();
    const uint8_t *o = f->get_image(format, l, h);
    if (!o || format != mlt_image_rgba)
        return {};
    return QImage(o, l, h, l * 4, QImage::Format_RGBX8888).copy();
}

bool Moteur::enregistrerMontage(const QString &chemin, bool originaux)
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
    // l'aperçu attend pendant l'écriture (il lit les mêmes producteurs dans un autre fil)
    m_tracteur->lock();
    xml.connect(*m_tracteur);
    xml.run();
    m_tracteur->unlock();
    if (QFileInfo(chemin).size() <= 0)
        return false;
    // l'exportation se fait TOUJOURS avec les originaux : les copies allégées sont remplacées par leurs sources
    if ((originaux || !copiesPourApercu()) && !m_cheminsProxys.isEmpty()) {
        QFile f(chemin);
        if (!f.open(QIODevice::ReadOnly))
            return false;
        QString xmlTexte = QString::fromUtf8(f.readAll());
        f.close();
        for (auto it = m_cheminsProxys.cbegin(); it != m_cheminsProxys.cend(); ++it)
            xmlTexte.replace(it.value().toHtmlEscaped(), it.key().toHtmlEscaped()); // noms uniques (empreinte)
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        f.write(xmlTexte.toUtf8());
    } else if (!originaux && !proxysUtilises() && !m_cheminsProxys.isEmpty()) {
        // à l'arrêt, le montage lit les originaux : l'aperçu calculé prend quand même les copies allégées, pour les
        // images seulement (un lecteur de son a video_index = -1 et garde l'original)
        QFile f(chemin);
        if (!f.open(QIODevice::ReadOnly))
            return false;
        QString xmlTexte = QString::fromUtf8(f.readAll());
        f.close();
        static const QRegularExpression bloc(QStringLiteral("<(producer|chain)\\b.*?</\\1>"),
                                             QRegularExpression::DotMatchesEverythingOption);
        QString sortie;
        qsizetype depuis = 0;
        for (auto it = bloc.globalMatch(xmlTexte); it.hasNext();) {
            const auto m = it.next();
            QString b = m.captured(0);
            if (!b.contains(QLatin1String("<property name=\"video_index\">-1</property>")))
                for (auto p = m_cheminsProxys.cbegin(); p != m_cheminsProxys.cend(); ++p)
                    b.replace(p.key().toHtmlEscaped(), p.value().toHtmlEscaped());
            sortie += xmlTexte.mid(depuis, m.capturedStart() - depuis) + b;
            depuis = m.capturedEnd();
        }
        sortie += xmlTexte.mid(depuis);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        f.write(sortie.toUtf8());
    }
    return true;
}

bool Moteur::finSansVoix(const Clip &c)
{
    return c.estSon && !c.contenu && !c.chemin.isEmpty() && c.separation.isEmpty() && c.mix.neutre() && c.fermeture.duree > 0
           && c.fermeture.courbe == Fondu::DOUCE && c.fermeture.sansVoix > 0;
}

// Fin douce sans la voix : le son d'origine, puis la musique seule, raccordés en 0,08 s aux mêmes positions que le fichier
// (voix + musique redonnent l'original : le raccord ne s'entend pas). Vide tant que la séparation n'est pas prête.
std::shared_ptr<Mlt::Playlist> Moteur::sonFinSansVoix(const Clip &c)
{
    if (!finSansVoix(c) || !Separations::prete(pistesson::reference(c.chemin, c.pisteSon)))
        return {};
    Clip musique = c;
    musique.separation = QStringLiteral("sans_voix");
    Mlt::Producer &fin = apercu(musique), &debut = apercu(c);
    const int passage = std::max(2, int(std::lround(0.08 * m_profil->fps())));
    const int k = std::max(c.entree, c.sortie + 1 - c.fermeture.sansVoix); // première image sans la voix
    auto l = std::make_shared<Mlt::Playlist>(*m_profil);
    m_vivants.push_back(l);
    const int dernier = std::max(c.sortie, c.dureeSource - 1);
    if (k < passage || k + passage > c.sortie) { // tout le clip (ou presque) : la musique seule
        l->append(fin, 0, dernier);
        return l;
    }
    // la musique séparée est passée en 44 100 Hz puis revient en 48 000 Hz : chaque conversion la retarde un peu. L'original est
    // retardé d'autant, sinon les deux se creusent pendant le raccord (mesuré le 28/12/2026 ; 44 100 Hz : aucun écart)
    const int piste = c.source ? c.source->get_int("audio_index") : -1;
    const int hz = piste < 0 ? 0 : c.source->get_int(QStringLiteral("meta.media.%1.codec.sample_rate").arg(piste).toUtf8().constData());
    if (const int ecart = hz == 48000 ? 34 : hz == 96000 ? 18 : 0) {
        auto cale = std::make_shared<Mlt::Playlist>(*m_profil);
        m_vivants.push_back(cale);
        cale->append(debut, 0, dernier);
        Mlt::Filter retard(*m_profil, "pixane_retard");
        retard.set("echantillons", ecart);
        cale->attach(retard);
        l->append(*cale, 0, k + passage - 1);
    } else {
        l->append(debut, 0, k + passage - 1);
    }
    l->append(fin, k, dernier);
    l->mix(0, passage);
    Mlt::Transition son(*m_profil, "mix");
    son.set("start", 0.0);
    son.set("end", 1.0);
    l->mix_add(1, &son);
    return l;
}

Mlt::Producer &Moteur::apercu(const Clip &c)
{
    if (c.estSon && !c.separation.isEmpty()) { // voix ou musique seule, quand la séparation est prête
        const QString f = Separations::fichier(pistesson::reference(c.chemin, c.pisteSon), c.separation);
        if (!f.isEmpty()) {
            const QString cle = QString::number(c.inverse ? -c.vitesse : c.vitesse, 'g', 6) + QLatin1Char('|') + f;
            if (auto p = m_separes.value(cle))
                return *p;
            Clip copie = c;
            copie.chemin = f;
            copie.pisteSon = 0;
            copie.figee = -1;
            if (auto p = creerSource(copie); p && p->is_valid()) {
                m_separes.insert(cle, p);
                return *p;
            }
        }
    }
    if (proxysUtilises() && !c.estSon && !c.estImage && !c.estTitre && c.figee < 0) {
        auto it = m_proxys.constFind(c.chemin);
        if (it != m_proxys.cend()) {
            if (std::abs(c.vitesse - 1) < 1e-6 && !c.inverse)
                return **it;
            const QByteArray v = QByteArray::number(c.inverse ? -c.vitesse : c.vitesse, 'g', 6);
            const QString cle = QString::fromLatin1(v) + QLatin1Char('|') + c.chemin;
            if (auto p = m_proxysVitesse.value(cle))
                return *p;
            auto p = std::make_shared<Mlt::Producer>(
                *m_profil, "timewarp", (v + ':' + m_cheminsProxys.value(c.chemin).toUtf8()).constData());
            if (p->is_valid()) {
                p->set("audio_index", -1);
                m_proxysVitesse.insert(cle, p);
                return *p;
            }
        }
    }
    return *c.source;
}

void Moteur::ajouterProxy(const QString &source, const QString &copie)
{
    auto p = std::make_shared<Mlt::Producer>(*m_profil, "avformat", copie.toUtf8().constData());
    if (!p->is_valid())
        return;
    p->set("audio_index", -1);
    if (copie.endsWith(QLatin1String("-2.mkv"))) // MJPEG (voir proxys::fichier)
        couleursMjpeg(*p, 709);
    // la copie remplace l'ancienne (gardée en vie une reconstruction de plus, comme les pistes)
    if (auto ancien = m_proxys.value(source))
        m_vivants.push_back(ancien);
    for (auto it = m_proxysVitesse.begin(); it != m_proxysVitesse.end();)
        if (it.key().section(QLatin1Char('|'), 1) == source) {
            m_vivants.push_back(it.value());
            it = m_proxysVitesse.erase(it);
        } else {
            ++it;
        }
    m_proxys.insert(source, p);
    m_cheminsProxys.insert(source, copie);
    if (proxysUtilises())
        reconstruire();
}

void Moteur::cadenceChangee()
{
    m_lecteursImages.clear();
    for (auto it = m_proxys.begin(); it != m_proxys.end(); ++it) {
        auto p = std::make_shared<Mlt::Producer>(*m_profil, "avformat",
                                                 m_cheminsProxys.value(it.key()).toUtf8().constData());
        if (!p->is_valid())
            continue;
        p->set("audio_index", -1);
        if (m_cheminsProxys.value(it.key()).endsWith(QLatin1String("-2.mkv")))
            couleursMjpeg(*p, 709);
        m_vivants.push_back(it.value()); // gardé en vie une reconstruction de plus
        it.value() = p;
    }
    for (const auto &p : std::as_const(m_proxysVitesse))
        m_vivants.push_back(p);
    m_proxysVitesse.clear();
    for (const auto &p : std::as_const(m_separes))
        m_vivants.push_back(p);
    m_separes.clear();
}

void Moteur::oublierProxys()
{
    for (const auto &p : std::as_const(m_proxys))
        m_vivants.push_back(p);
    for (const auto &p : std::as_const(m_proxysVitesse))
        m_vivants.push_back(p);
    m_proxys.clear();
    m_proxysVitesse.clear();
    m_cheminsProxys.clear();
    reconstruire();
}

void Moteur::setProxysActifs(bool actifs)
{
    if (actifs == m_proxysActifs)
        return;
    const bool avant = proxysUtilises();
    m_proxysActifs = actifs;
    if (proxysUtilises() != avant && !m_proxys.isEmpty())
        reconstruire();
}

// ---------------------------------------------------------------------------------------------------------------
// Projet (fichier .pixvid)

namespace {

QJsonObject fonduVersJson(const Fondu &f)
{
    QJsonObject o{{"duree", f.duree}, {"genre", f.genre}, {"son", f.son}};
    if (f.courbe > 0)
        o.insert("courbe", f.courbe);
    if (f.sansVoix > 0)
        o.insert("sansVoix", f.sansVoix);
    if (f.relance > 0)
        o.insert("relance", f.relance);
    if (f.relanceA > 0)
        o.insert("relanceA", f.relanceA);
    if (f.resonance > 0)
        o.insert("resonance", f.resonance);
    if (f.silence > 0)
        o.insert("silence", f.silence);
    return o;
}

Fondu fonduDepuisJson(const QJsonValue &v)
{
    Fondu f;
    const QJsonObject o = v.toObject();
    f.duree = std::max(0, o.value("duree").toInt());
    f.genre = o.value("genre").toString(f.genre);
    f.son = o.value("son").toBool(true);
    f.courbe = std::clamp(o.value("courbe").toInt(), 0, 3);
    f.sansVoix = std::max(0, o.value("sansVoix").toInt());
    f.relance = std::clamp(o.value("relance").toDouble(), 0.0, 12.0);
    f.relanceA = std::max(0, o.value("relanceA").toInt());
    f.resonance = std::clamp(o.value("resonance").toInt(), 0, 100);
    f.silence = std::clamp(o.value("silence").toInt(), 0, 6000);
    return f;
}

} // namespace

QJsonObject Moteur::versJson(const QString &dossier) const
{
    QJsonObject profil{{"largeur", m_profil->width()},
                       {"hauteur", m_profil->height()},
                       {"ips_num", m_profil->frame_rate_num()},
                       {"ips_den", m_profil->frame_rate_den()},
                       {"aspect_num", m_profil->sample_aspect_num()},
                       {"aspect_den", m_profil->sample_aspect_den()},
                       {"affichage_num", m_profil->display_aspect_num()},
                       {"affichage_den", m_profil->display_aspect_den()},
                       {"progressif", m_profil->progressive()},
                       {"espace_couleur", m_profil->colorspace()},
                       {"fixe", m_profilFixe}};
    if (!m_lumiere.isEmpty())
        profil["lumiere"] = m_lumiere;
    QJsonArray pistes;
    for (const PisteInfo &p : m_pistes)
    {
        QJsonObject o{{"id", p.id}, {"video", p.video}, {"masquee", p.masquee}, {"muette", p.muette}};
        if (p.verrouillee)
            o.insert("verrouillee", true);
        if (!p.son.neutre()) {
            QJsonArray b;
            for (double g : p.son.bandes)
                b.append(g);
            o.insert("egaliseur", b);
            o.insert("compresseur", p.son.compresseur);
            QJsonArray pl;
            for (const PluginSon &ps : p.son.plugins)
                pl.append(QJsonObject{{"genre", ps.genre}, {"chemin", ps.chemin}, {"id", ps.id}, {"nom", ps.nom},
                                      {"etat", QString::fromLatin1(ps.etat.toBase64())}, {"actif", ps.actif}});
            if (!pl.isEmpty())
                o.insert("plugins", pl);
        }
        if (p.angle)
            o.insert("angle", p.angle);
        pistes.append(o);
    }
    const QDir d(dossier);
    auto transVersJson = [](const QVector<Trans> &l) {
        QJsonArray a;
        for (const Trans &t : l)
            a.append(QJsonObject{{"id", t.id},
                                 {"gauche", t.gauche},
                                 {"droite", t.droite},
                                 {"genre", t.genre},
                                 {"duree", t.duree},
                                 {"lien", t.lien}});
        return a;
    };
    std::function<QJsonObject(const Clip &)> clipVersJson = [&](const Clip &c) {
        QJsonObject o{{"id", c.id},
                      {"piste", c.piste},
                      {"debut", c.debut},
                      {"entree", c.entree},
                      {"sortie", c.sortie},
                      {"duree_source", c.dureeSource},
                      {"lien", c.lien},
                      {"nom", c.nom},
                      {"ouverture", fonduVersJson(c.ouverture)},
                      {"fermeture", fonduVersJson(c.fermeture)}};
        if (c.volumeDb != 0)
            o.insert("volume_db", c.volumeDb);
        if (std::abs(c.vitesse - 1) > 1e-6)
            o.insert("vitesse", c.vitesse);
        if (c.inverse)
            o.insert("inverse", true);
        if (c.figee >= 0)
            o.insert("figee", c.figee);
        if (!c.separation.isEmpty())
            o.insert("separation", c.separation);
        if (c.debruitage > 0)
            o.insert("debruitage", c.debruitage);
        if (!c.actif)
            o.insert("actif", false);
        if (c.couleur > 0)
            o.insert("couleur", c.couleur);
        if (c.canaux > 0)
            o.insert("canaux", c.canaux);
        if (c.pisteSon > 0)
            o.insert("piste_son", c.pisteSon);
        if (!c.mix.neutre())
            o.insert("mix", c.mix.versJson());
        if (c.dureeFichier != c.dureeSource)
            o.insert("duree_fichier", c.dureeFichier);
        if (!c.effets.neutres())
            o.insert("effets", c.effets.versJson());
        if (!c.pointsVolume.isEmpty()) {
            QJsonArray pts;
            for (auto it = c.pointsVolume.cbegin(); it != c.pointsVolume.cend(); ++it)
                pts.append(QJsonArray{it.key(), it.value()});
            o.insert("points_volume", pts);
        }
        if (c.estTitre) {
            o.insert("genre", "titre");
            o.insert("titre", c.titre.versJson());
        } else if (c.contenu) { // élément fusionné : ses clips dedans
            QJsonArray dedans;
            for (const Clip &x : c.contenu->clips)
                dedans.append(clipVersJson(x));
            o.insert("genre", "fusion");
            o.insert("son", c.estSon);
            o.insert("contenu", QJsonObject{{"clips", dedans},
                                            {"transitions", transVersJson(c.contenu->transitions)},
                                            {"marge_avant", c.contenu->margeAvant},
                                            {"marge_apres", c.contenu->margeApres}});
        } else {
            o.insert("genre", c.estImage ? "image" : c.estSon ? "son" : "video");
            o.insert("chemin", QDir::fromNativeSeparators(c.chemin));
            if (!dossier.isEmpty())
                o.insert("relatif", d.relativeFilePath(c.chemin));
            if (!c.motion.vide()) {
                QJsonObject l{{"projet", c.motion.projet}, {"origine", c.motion.origine}, {"empreinte", c.motion.empreinte}, {"decalage", c.motion.decalage}};
                if (!dossier.isEmpty()) {
                    l.insert("projet_relatif", d.relativeFilePath(c.motion.projet));
                    l.insert("origine_relatif", d.relativeFilePath(c.motion.origine));
                }
                o.insert("lien_motion", l);
            }
            if (!c.estSon)
                if (const QJsonObject m = projets_motion::versJson(c.chemin); !m.isEmpty())
                    o.insert("motion", m); // pour le refaire si le dossier de travail est vidé
        }
        return o;
    };
    QJsonArray clips;
    for (const Clip &c : m_clips)
        clips.append(clipVersJson(c));
    QJsonArray marqueurs;
    for (const Marqueur &m : m_marqueurs) {
        QJsonObject o{{"position", m.position}};
        if (!m.nom.isEmpty())
            o.insert("nom", m.nom);
        if (m.couleur)
            o.insert("couleur", m.couleur);
        marqueurs.append(o);
    }
    return QJsonObject{{"profil", profil},
                       {"pistes", pistes},
                       {"clips", clips},
                       {"transitions", transVersJson(m_transitions)},
                       {"marqueurs", marqueurs},
                       {"position", m_position}};
}

void Moteur::vider()
{
    // montage vide, profil à nouveau libre (le prochain clip vidéo le décidera)
    if (m_sortie) {
        m_ecoute.reset();
        m_sortie->stop();
        m_sortie.reset();
    }
    m_lecteursImages.clear();
    m_clips.clear();
    m_transitions.clear();
    m_marqueurs.clear();
    m_pistes.clear();
    for (bool video : {true, true, false, false}) {
        PisteInfo p;
        p.id = m_prochainId++;
        p.video = video;
        m_pistes << p;
    }
    nommerPistes();
    m_profilFixe = false;
    m_lumiere.clear();
    m_position = 0;
    m_titresPrets.clear();
    m_figees.clear();
    m_historique.clear();
    m_historique << Etat{m_pistes, {}, {}, {}, QString(), QString()};
    m_etat = m_etatEnregistre = 0;
    reconstruire();
    m_anciens.clear(); // la sortie est arrêtée : les fichiers du montage fermé sont lâchés tout de suite
    libererFichiers();
}

bool Moteur::depuisJson(const QJsonObject &o, const QString &dossier, QStringList *manquants)
{
    if (!o.contains("pistes") || !o.contains("clips"))
        return false;
    vider();

    // profil du montage (taille, cadence) : avant de créer les lecteurs
    const QJsonObject pr = o.value("profil").toObject();
    if (pr.value("largeur").toInt() > 0 && pr.value("hauteur").toInt() > 0 && pr.value("ips_num").toInt() > 0) {
        const double avant = m_profil->fps();
        auto apres = qScopeGuard([this, avant] {
            if (std::abs(m_profil->fps() - avant) > 1e-6)
                cadenceChangee();
        });
        m_profil->set_width(pr.value("largeur").toInt());
        m_profil->set_height(pr.value("hauteur").toInt());
        m_profil->set_frame_rate(pr.value("ips_num").toInt(), std::max(1, pr.value("ips_den").toInt(1)));
        m_profil->set_sample_aspect(std::max(1, pr.value("aspect_num").toInt(1)),
                                    std::max(1, pr.value("aspect_den").toInt(1)));
        m_profil->set_display_aspect(std::max(1, pr.value("affichage_num").toInt(16)),
                                     std::max(1, pr.value("affichage_den").toInt(9)));
        m_profil->set_progressive(pr.value("progressif").toInt(1));
        m_profil->set_colorspace(pr.value("espace_couleur").toInt(709));
        couleursDuMontage(*m_profil);
        m_profil->set_explicit(1);
        m_profilFixe = pr.value("fixe").toBool(true);
        m_lumiere = pr.value("lumiere").toString(QStringLiteral("sdr")); // ancien projet : normal, sans question
    }

    int maxId = 0;
    QVector<PisteInfo> pistes;
    for (const QJsonValue &v : o.value("pistes").toArray()) {
        const QJsonObject p = v.toObject();
        PisteInfo info;
        info.id = p.value("id").toInt();
        info.video = p.value("video").toBool(true);
        info.masquee = p.value("masquee").toBool();
        info.muette = p.value("muette").toBool();
        info.verrouillee = p.value("verrouillee").toBool();
        info.angle = std::max(-1, p.value("angle").toInt());
        {
            const QJsonArray b = p.value("egaliseur").toArray();
            for (int k = 0; k < 5 && k < b.size(); ++k)
                info.son.bandes[k] = std::clamp(b[k].toDouble(), -12.0, 12.0);
            info.son.compresseur = std::clamp(p.value("compresseur").toInt(), 0, 3);
            for (const QJsonValue &v : p.value("plugins").toArray()) {
                const QJsonObject o = v.toObject();
                PluginSon ps{o.value("genre").toString(), o.value("chemin").toString(), o.value("id").toString(),
                             o.value("nom").toString(), QByteArray::fromBase64(o.value("etat").toString().toLatin1()),
                             o.value("actif").toBool(true)};
                if ((ps.genre == QLatin1String("vst3") || ps.genre == QLatin1String("clap")) && !ps.chemin.isEmpty())
                    info.son.plugins << ps;
            }
        }
        if (info.id <= 0)
            continue;
        pistes << info;
        maxId = std::max(maxId, info.id);
    }
    // pistes vidéo d'abord, puis audio ; au moins une de chaque
    std::stable_sort(pistes.begin(), pistes.end(), [](const PisteInfo &a, const PisteInfo &b) {
        return a.video > b.video;
    });
    for (bool video : {true, false})
        if (std::none_of(pistes.begin(), pistes.end(), [video](const PisteInfo &p) { return p.video == video; })) {
            PisteInfo p;
            p.id = ++maxId + 100000;
            p.video = video;
            video ? pistes.prepend(p) : pistes.append(p);
        }
    m_pistes = pistes;
    nommerPistes();

    const QDir d(dossier);
    Lecteurs lecteurs;
    QSet<QString> absents;
    const int ips = std::max(1, int(std::lround(m_profil->fps())));
    auto lireTransitions = [&](const QJsonArray &a) {
        QVector<Trans> l;
        for (const QJsonValue &v : a) {
            const QJsonObject j = v.toObject();
            Trans t;
            t.id = j.value("id").toInt();
            t.gauche = j.value("gauche").toInt();
            t.droite = j.value("droite").toInt();
            t.genre = j.value("genre").toString(QStringLiteral("fondu"));
            t.duree = std::max(2, j.value("duree").toInt(ips));
            t.lien = j.value("lien").toInt();
            if (t.id <= 0)
                continue;
            maxId = std::max({maxId, t.id, t.lien});
            l << t;
        }
        return l;
    };
    // « parent » : clip rangé dans un élément fusionné (sa piste est celle de l'élément)
    std::function<bool(const QJsonObject &, Clip &, const Clip *)> lireClip = [&](const QJsonObject &j, Clip &c, const Clip *parent) {
        c.id = j.value("id").toInt();
        c.piste = parent ? parent->piste : j.value("piste").toInt();
        c.debut = std::max(0, j.value("debut").toInt());
        c.entree = std::max(0, j.value("entree").toInt());
        c.sortie = std::max(c.entree, j.value("sortie").toInt());
        c.dureeSource = std::max(c.sortie + 1, j.value("duree_source").toInt());
        c.lien = j.value("lien").toInt();
        c.nom = j.value("nom").toString();
        c.ouverture = fonduDepuisJson(j.value("ouverture"));
        c.fermeture = fonduDepuisJson(j.value("fermeture"));
        c.volumeDb = std::clamp(j.value("volume_db").toDouble(), VOLUME_MIN, VOLUME_MAX);
        c.vitesse = std::clamp(j.value("vitesse").toDouble(1), VITESSE_MIN, VITESSE_MAX);
        c.inverse = j.value("inverse").toBool();
        c.figee = j.value("figee").toInt(-1);
        c.separation = j.value("separation").toString();
        c.debruitage = std::clamp(j.value("debruitage").toInt(), 0, 3);
        c.actif = j.value("actif").toBool(true);
        c.couleur = std::clamp(j.value("couleur").toInt(), 0, 8);
        c.canaux = std::clamp(j.value("canaux").toInt(), 0, 3);
        c.pisteSon = std::clamp(j.value("piste_son").toInt(), 0, 63);
        c.mix = ReglageCanaux::depuisJson(j.value("mix").toObject());
        c.dureeFichier = std::max(1, j.value("duree_fichier").toInt(c.dureeSource));
        c.effets = Effets::depuisJson(j.value("effets").toObject());
        for (const auto &v : j.value("points_volume").toArray()) {
            const QJsonArray pt = v.toArray();
            if (pt.size() == 2)
                c.pointsVolume.insert(pt[0].toInt(), std::clamp(pt[1].toDouble(), VOLUME_MIN, VOLUME_MAX));
        }
        if (c.id <= 0 || indexPiste(c.piste) < 0)
            return false;
        const QString genre = j.value("genre").toString();
        if (genre == QLatin1String("titre")) {
            c.estTitre = true;
            c.titre = Titre::depuisJson(j.value("titre").toObject());
            if (c.nom.isEmpty())
                c.nom = titres::nomTitre(c.titre);
        } else if (genre == QLatin1String("fusion")) {
            c.estSon = j.value("son").toBool();
            const QJsonObject k = j.value("contenu").toObject();
            auto contenu = std::make_shared<Contenu>();
            contenu->margeAvant = std::max(0, k.value("marge_avant").toInt());
            contenu->margeApres = std::max(0, k.value("marge_apres").toInt());
            for (const QJsonValue &x : k.value("clips").toArray())
                if (Clip d; lireClip(x.toObject(), d, &c)) // un fichier absent laisse un vide à sa place
                    contenu->clips << d;
            if (contenu->clips.isEmpty())
                return false;
            // clip du bord absent : plus d'images en plus de ce côté (la place des autres ne change pas)
            if (contenu->clips.first().debut != contenu->margeAvant)
                contenu->margeAvant = 0;
            if (contenu->clips.last().fin() + contenu->margeApres != c.dureeSource)
                contenu->margeApres = 0;
            contenu->transitions = lireTransitions(k.value("transitions").toArray());
            c.contenu = contenu;
        } else {
            // le fichier : à son chemin complet, sinon à côté du projet (projet déplacé avec ses médias)
            QString chemin = j.value("chemin").toString();
            const QString relatif = j.value("relatif").toString();
            if (const QJsonObject l = j.value("lien_motion").toObject(); !l.isEmpty()) {
                auto trouver = [&](const char *cle, const char *cleRelatif) {
                    const QString p = l.value(QLatin1String(cle)).toString(), q = l.value(QLatin1String(cleRelatif)).toString();
                    return !QFileInfo::exists(p) && !q.isEmpty() && !dossier.isEmpty() && QFileInfo::exists(d.absoluteFilePath(q))
                               ? QDir::cleanPath(d.absoluteFilePath(q)) : p;
                };
                c.motion = {trouver("projet", "projet_relatif"), trouver("origine", "origine_relatif"), l.value("empreinte").toString(),
                            l.value("decalage").toInt()};
                // fichier calculé perdu et impossible à refaire : la vidéo d'origine revient à sa place
                if (!QFileInfo::exists(chemin) && (relatif.isEmpty() || dossier.isEmpty() || !QFileInfo::exists(d.absoluteFilePath(relatif)))
                    && QFileInfo::exists(c.motion.origine) && c.motion.origine != chemin) {
                    chemin = c.motion.origine;
                    decalerImages(c, c.motion.decalage);
                    c.dureeSource = c.dureeFichier = std::max(c.sortie + 1, c.dureeSource);
                }
            }
            if (!QFileInfo::exists(chemin) && !relatif.isEmpty() && !dossier.isEmpty()
                && QFileInfo::exists(d.absoluteFilePath(relatif)))
                chemin = QDir::cleanPath(d.absoluteFilePath(relatif));
            if (!QFileInfo::exists(chemin)) {
                absents.insert(QDir::toNativeSeparators(j.value("chemin").toString()));
                return false;
            }
            c.chemin = chemin;
            c.estImage = genre == QLatin1String("image");
            c.estSon = genre == QLatin1String("son");
            if (c.nom.isEmpty())
                c.nom = QFileInfo(chemin).fileName();
            const bool aPart = c.figee >= 0 || std::abs(c.vitesse - 1) > 1e-6 || c.inverse;
            const auto p = lecteurPartage(c, lecteurs);
            if (!p) {
                absents.insert(QDir::toNativeSeparators(chemin));
                return false;
            }
            c.source = p;
            const int reel = c.estImage || c.estTitre ? -1 : imagesreelles::corriger(chemin, m_profil->fps(), p->get_length());
            if (!aPart && !c.estImage && reel > c.dureeSource) {
                // projet d'avant 0.10 : longueur comptée à 25 i/s pour une vidéo à 30 i/s (fin du fichier perdue)
                c.dureeSource = reel;
                c.dureeFichier = c.dureeSource;
            }
            // projet d'avant le 21/12/2026 : une image de trop à la fin (MLT y montrait une image plus ancienne)
            if (reel > 0 && c.figee < 0 && c.dureeFichier > reel && c.dureeFichier - reel <= 3) {
                c.dureeFichier = reel;
                if (!aPart) {
                    c.dureeSource = reel;
                    c.entree = std::min(c.entree, c.dureeSource - 1);
                    c.sortie = std::clamp(c.sortie, c.entree, c.dureeSource - 1);
                }
            }
        }
        maxId = std::max({maxId, c.id, c.lien});
        return true;
    };
    for (const QJsonValue &v : o.value("clips").toArray())
        if (Clip c; lireClip(v.toObject(), c, nullptr))
            m_clips << c;
    // un même endroit ne peut avoir qu'un clip (fichier abîmé) : le dernier lu gagne
    trier();
    for (int i = int(m_clips.size()) - 1; i > 0; --i)
        if (m_clips[i].piste == m_clips[i - 1].piste && m_clips[i - 1].fin() > m_clips[i].debut)
            m_clips.removeAt(i - 1);

    m_transitions = lireTransitions(o.value("transitions").toArray());
    nettoyerTransitions();
    for (const QJsonValue &v : o.value("marqueurs").toArray()) {
        const QJsonObject j = v.toObject();
        Marqueur mq{std::max(0, j.value("position").toInt()), j.value("nom").toString(),
                    std::clamp(j.value("couleur").toInt(), 0, COULEURS_MARQUEUR - 1)};
        if (std::none_of(m_marqueurs.cbegin(), m_marqueurs.cend(),
                         [&](const Marqueur &x) { return x.position == mq.position; }))
            m_marqueurs << mq;
    }
    std::sort(m_marqueurs.begin(), m_marqueurs.end(),
              [](const Marqueur &a, const Marqueur &b) { return a.position < b.position; });
    m_prochainId = std::max(m_prochainId, maxId + 1);
    if (!m_clips.isEmpty())
        m_profilFixe = true;
    if (manquants)
        *manquants = QStringList(absents.begin(), absents.end());

    // état de départ de l'historique : le projet ouvert
    m_historique.clear();
    m_historique << Etat{m_pistes, m_clips, m_transitions, m_marqueurs, QString(), QString()};
    m_etat = m_etatEnregistre = 0;
    m_position = std::max(0, o.value("position").toInt());
    reconstruire();
    if (m_sortie) {
        m_position = std::clamp(m_position, 0, std::max(0, duree() - 1));
        allerA(m_position);
    }
    return true;
}

void Moteur::oublierTitres()
{
    m_titresPrets.clear();
    reconstruire();
}

void Moteur::marquerEnregistre()
{
    m_etatEnregistre = m_etat;
    emit montageChange();
}

// ---------------------------------------------------------------------------------------------------------------
// Lecture

bool Moteur::enLecture() const
{
    return m_sortie && lecteur().get_speed() != 0.0;
}

// En lecture : plusieurs images calculées en même temps (4 fils au plus), bien plus fluide en 4K. À l'arrêt : un seul
// fil (le montage peut changer pendant que l'image se calcule). Changer le nombre de fils relance la sortie.
void Moteur::fils(bool lecture)
{
    const int voulu = lecture ? -std::clamp(QThread::idealThreadCount() / 2, 1, 4) : 1;
    if (!m_sortie || m_sortie->get_int("real_time") == voulu)
        return;
    const bool enMarche = !m_sortie->is_stopped();
    if (enMarche)
        m_sortie->stop();
    m_sortie->set("real_time", voulu);
    if (enMarche)
        m_sortie->start();
}

void Moteur::lire()
{
    if (!m_sortie || duree() <= 0)
        return;
    if (m_position >= duree() - 1)
        allerA(0); // relire depuis le début
    qualiteArret(false);
    fils(true);
    lecteur().set_speed(1);
    m_sortie->purge();
    m_sortie->set("refresh", 1);
    emit lectureChangee(true);
}

double Moteur::vitesseLecture() const
{
    return m_sortie ? lecteur().get_speed() : 0.0;
}

void Moteur::lireVitesse(double vitesse)
{
    if (!m_sortie || duree() <= 0)
        return;
    vitesse = std::clamp(vitesse, -8.0, 8.0);
    if (vitesse == 0) {
        pause();
        return;
    }
    if (vitesse > 0 && m_position >= duree() - 1)
        allerA(0);
    qualiteArret(false);
    fils(true);
    lecteur().set_speed(vitesse);
    m_sortie->purge();
    m_sortie->set("refresh", 1);
    emit lectureChangee(true);
}

void Moteur::pause()
{
    if (!m_sortie)
        return;
    // un seul fil AVANT la vitesse 0 : arrêter la sortie pendant qu'elle vide sa file en plusieurs fils pouvait la
    // bloquer (lecture + pause ou modification, 09/12/2026)
    fils(false);
    lecteur().set_speed(0);
    qualiteArret(true);
    m_sortie->purge();
    lecteur().seek(m_position);
    m_sortie->set("refresh", 1);
    m_liberation->start(); // fichiers retirés pendant la lecture
    emit lectureChangee(false);
}

void Moteur::relancerSon()
{
    if (!m_sortie || m_sortie->is_stopped())
        return;
    m_sortie->stop();
    m_sortie->start();
    m_sortie->set("refresh", 1);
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
    // à l'arrêt, tête de lecture déplacée : copies allégées pendant le geste (rapide), pleine qualité ensuite
    if (m_arret && m_proxysActifs && !m_proxys.isEmpty()) {
        if (!m_finGlisse) {
            m_finGlisse = new QTimer(this);
            m_finGlisse->setSingleShot(true);
            m_finGlisse->setInterval(500);
            connect(m_finGlisse, &QTimer::timeout, this, [this] {
                if (!m_glisse || !m_arret)
                    return;
                const bool avant = proxysUtilises();
                m_glisse = false;
                basculerProxys(avant);
            });
        }
        if (!m_glisse) {
            const bool avant = proxysUtilises();
            m_glisse = true;
            basculerProxys(avant);
        }
        m_finGlisse->start();
    }
    lecteur().seek(m_position);
    rafraichir();
}

QSize Moteur::tailleSortie() const
{
    // à l'arrêt, image nette (pleine taille) ; la qualité réduite ne sert qu'en lecture, pour la fluidité
    const int d = m_arret ? 1 : std::max(1, m_qualite);
    return QSize(std::max(16, m_profil->width() / d / 2 * 2), std::max(16, m_profil->height() / d / 2 * 2));
}

// La sortie a son propre profil : régler sa taille (« width », « height ») change le profil qu'elle a reçu. Avec le
// profil du montage, la qualité 1/16 rétrécissait tout le montage (3840 → 240 → 16 de large) et l'aperçu ne
// revenait jamais à la pleine taille. Ici, le profil de la sortie suit le montage (cadence, proportions) et seule sa
// taille change.
void Moteur::appliquerTailleSortie()
{
    if (!m_sortie || !m_profilSortie)
        return;
    Mlt::Profile &ps = *m_profilSortie;
    const bool cadence = ps.frame_rate_num() != m_profil->frame_rate_num() || ps.frame_rate_den() != m_profil->frame_rate_den();
    ps.set_frame_rate(m_profil->frame_rate_num(), m_profil->frame_rate_den());
    ps.set_sample_aspect(m_profil->sample_aspect_num(), m_profil->sample_aspect_den());
    ps.set_display_aspect(m_profil->display_aspect_num(), m_profil->display_aspect_den());
    ps.set_progressive(m_profil->progressive());
    ps.set_colorspace(m_profil->colorspace());
    const QSize t = tailleSortie();
    if (!cadence && m_sortie->get_int("width") == t.width() && m_sortie->get_int("height") == t.height())
        return;
    const bool enMarche = !m_sortie->is_stopped();
    if (enMarche)
        m_sortie->stop();
    // le profil (à nous) d'abord : MLT ne recopie pas toujours « width » / « height » dans le profil de la sortie
    ps.set_width(t.width());
    ps.set_height(t.height());
    m_sortie->set("width", t.width());
    m_sortie->set("height", t.height());
    m_sortie->set("display_ratio", double(m_profil->width()) / std::max(1, m_profil->height()));
    if (enMarche)
        m_sortie->start();
}

void Moteur::reglerQualiteApercu(int diviseur)
{
    const bool automatique = diviseur <= 0;
    diviseur = std::clamp(diviseur, 1, 16);
    if (diviseur == m_qualite && automatique == m_qualiteAuto)
        return;
    const bool avant = proxysUtilises();
    m_qualite = diviseur;
    m_qualiteAuto = automatique;
    appliquerTailleSortie();
    if (m_tracteur)
        basculerProxys(avant);
    rafraichir();
    emit qualiteChangee();
}

bool Moteur::copiesPourApercu() const
{
    return m_proxysActifs && (m_qualiteAuto || m_profil->height() / m_qualite <= proxys::HAUTEUR);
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
    const QSize ts = tailleSortie();
    QImage image = imageDeTrame(f, ts.width(), ts.height());
    if (image.isNull())
        return;
    if (enLecture())
        emit niveauSon(f.get_double("pixane.niveau.0"), f.get_double("pixane.niveau.1"));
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
    // profil à part (copie de celui du montage) : voir appliquerTailleSortie
    m_profilSortie = std::make_unique<Mlt::Profile>(mlt_profile_clone(m_profil->get_profile()));
    m_sortie = std::make_unique<Mlt::Consumer>(*m_profilSortie, "rtaudio");
    if (!m_sortie->is_valid())
        m_sortie = std::make_unique<Mlt::Consumer>(*m_profilSortie, "sdl2_audio");
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_SINGE"))   // crash test : sans bruit
        m_sortie->set("volume", 0.0);
    m_sortie->set("mlt_image_format", "rgba");
    m_sortie->set("real_time", 1); // sauter des images plutôt que ralentir ; plusieurs fils en lecture (fils())
    m_sortie->set("terminate_on_pause", 0);
    m_sortie->set("rescale", "bilinear");
    m_sortie->set("width", tailleSortie().width());
    m_sortie->set("height", tailleSortie().height());
    m_sortie->set("channels", 2);
    m_sortie->set("frequency", 48000);
    // niveau du son mesuré sur le mélange de toutes les pistes (indicateur de niveau)
    m_mesureNiveau = std::make_unique<Mlt::Filter>(*m_profil, "pixane_niveau");
    if (m_mesureNiveau->is_valid())
        m_tracteur->attach(*m_mesureNiveau);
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
