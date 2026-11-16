#include "moteur.h"

#include "filtres_pixane.h"
#include "transitions.h"

#include <Mlt.h>

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace {

Mlt::Repository *g_depot = nullptr;

// Fichiers traités comme des images fixes (durée réglable sur la ligne de temps).
bool estImageFixe(const QString &chemin)
{
    static const QSet<QString> extensions = {"jpg", "jpeg", "png", "bmp", "tif", "tiff", "webp", "tga", "psd", "qoi"};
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

// Le lecteur avformat ne donne une image fixe (photo, titre) qu'à sa toute première position : le filtre « freeze »
// (module kdenlive, LGPL) la garde en mémoire et la montre à toutes les positions.
void figer(Mlt::Producer &p, Mlt::Profile &profil)
{
    Mlt::Filter f(profil, "freeze");
    if (!f.is_valid())
        return;
    f.set("frame", 0);
    p.attach(f);
}

} // namespace

bool Moteur::demarrer()
{
    // Sous Windows, MLT cherche ses modules dans « lib\mlt » et ses données dans « share\mlt »
    // à côté du programme.
    g_depot = Mlt::Factory::init(nullptr);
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
    m_tracteur = std::make_unique<Mlt::Tractor>(*m_profil);
    // fond noir sous les pistes : les espaces vides sont noirs (et silencieux)
    m_noir = std::make_unique<Mlt::Producer>(*m_profil, "color:black");
    m_noir->set("length", 24 * 3600 * 60);
    m_noir->set("out", 24 * 3600 * 60 - 1);
    m_noir->set("set.test_audio", 0);
    m_fond = std::make_unique<Mlt::Playlist>(*m_profil);
    for (auto &piste : m_pistes)
        piste = std::make_unique<Mlt::Playlist>(*m_profil);
    m_pisteA1 = std::make_unique<Mlt::Playlist>(*m_profil);
    m_pisteA1->set("hide", 1); // piste son : son image n'est jamais montrée
    m_tracteur->set_track(*m_fond, 0);
    m_tracteur->set_track(*m_pistes[0], 1);
    m_tracteur->set_track(*m_pistes[1], 2);
    m_tracteur->set_track(*m_pisteA1, 3);
    // V1 et V2 posées sur le fond (transparence comprise) ; le son de chaque piste s'ajoute
    for (int b : {1, 2}) {
        auto image = std::make_unique<Mlt::Transition>(*m_profil, "affine");
        image->set("always_active", 1);
        image->set("fill", 1);
        image->set("distort", 0);
        m_tracteur->plant_transition(*image, 0, b);
        m_melanges.push_back(std::move(image));
    }
    for (int b : {1, 2, 3}) {
        auto son = std::make_unique<Mlt::Transition>(*m_profil, "mix");
        son->set("always_active", 1);
        son->set("sum", 1);
        m_tracteur->plant_transition(*son, 0, b);
        m_melanges.push_back(std::move(son));
    }
    m_historique << Etat{{}, {}, QString(), QString()}; // état de départ : montage vide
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

// ---------------------------------------------------------------------------------------------------------------
// Montage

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
    c.piste = 0;
    int fin = 0;
    for (const Clip &x : std::as_const(m_clips))
        if (x.piste == 0)
            fin = std::max(fin, x.fin());
    c.debut = fin;
    if (image) {
        // une image fixe peut durer jusqu'à une heure ; 5 secondes au départ, prises au milieu (de quoi
        // rallonger des deux côtés et faire des transitions)
        const int ips = std::max(1, int(std::lround(m_profil->fps())));
        c.estImage = true;
        c.dureeSource = 3600 * ips;
        p->set("length", c.dureeSource);
        p->set("out", c.dureeSource - 1);
        figer(*p, *m_profil);
        c.entree = c.dureeSource / 2;
        c.sortie = c.entree + SECONDES_IMAGE * ips - 1;
    } else {
        c.dureeSource = std::max(1, p->get_length());
        c.sortie = c.dureeSource - 1;
    }
    m_clips << c;
    trier();
    memoriser(tr("Poser un clip"));
    return c.id;
}

int Moteur::ajouterTitre(const Titre &titre, int position)
{
    m_profilFixe = true;
    Clip c;
    c.id = m_prochainId++;
    c.estTitre = true;
    c.titre = titre;
    c.nom = titres::nomModele(titre.modele);
    c.piste = 1;
    c.debut = std::max(0, position);
    const int ips = std::max(1, int(std::lround(m_profil->fps())));
    c.dureeSource = 24 * 3600 * ips; // un titre peut être aussi long qu'on veut
    c.entree = c.dureeSource / 2;
    c.sortie = c.entree + titres::dureeConseillee(titre, tailleImage(), m_profil->fps()) - 1;
    liberer(c.piste, c.debut, c.fin(), 0);
    m_clips << c;
    trier();
    nettoyerTransitions();
    memoriser(tr("Ajouter un titre"));
    return c.id;
}

bool Moteur::modifierTitre(int id, const Titre &titre)
{
    const int i = indexDe(id);
    if (i < 0 || !m_clips[i].estTitre || m_clips[i].titre == titre)
        return false;
    const bool nouveauModele = m_clips[i].titre.modele != titre.modele;
    m_clips[i].titre = titre;
    m_clips[i].nom = titres::nomModele(titre.modele);
    if (nouveauModele && titre.modele == QLatin1String("generique")) // générique : assez long pour tout défiler
        m_clips[i].sortie = m_clips[i].entree + titres::dureeConseillee(titre, tailleImage(), m_profil->fps()) - 1;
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

void Moteur::trier()
{
    std::stable_sort(m_clips.begin(), m_clips.end(), [](const Clip &a, const Clip &b) {
        return a.piste != b.piste ? a.piste < b.piste : a.debut < b.debut;
    });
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

void Moteur::liberer(int piste, int debut, int fin, int saufId)
{
    // comme en mode « écraser » : ce qui se trouve dans [debut, fin[ est raccourci, coupé ou retiré
    QVector<Clip> resultat;
    for (const Clip &c : std::as_const(m_clips)) {
        if (c.piste != piste || c.id == saufId || c.fin() <= debut || c.debut >= fin) {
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

void Moteur::nettoyerTransitions()
{
    QVector<Trans> gardees;
    for (const Trans &t : std::as_const(m_transitions)) {
        const int a = indexDe(t.gauche), b = indexDe(t.droite);
        if (a >= 0 && b >= 0 && m_clips[a].piste == m_clips[b].piste && m_clips[a].fin() == m_clips[b].debut)
            gardees << t;
    }
    m_transitions = gardees;
}

bool Moteur::deplacer(int id, int debut, int piste)
{
    const int i = indexDe(id);
    if (i < 0)
        return false;
    debut = std::max(0, debut);
    piste = piste < 0 ? m_clips[i].piste : std::clamp(piste, 0, 1);
    if (debut == m_clips[i].debut && piste == m_clips[i].piste)
        return false;
    m_clips[i].debut = debut;
    m_clips[i].piste = piste;
    const Clip c = m_clips[i];
    liberer(c.piste, c.debut, c.fin(), c.id);
    trier();
    nettoyerTransitions();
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
        if (const Clip *v = voisin(c, true))
            mini = std::max(mini, v->fin());
        return std::clamp(position, std::max(0, mini), c.fin() - 1);
    }
    // pas après la fin du fichier, ni sur le clip suivant
    int maxi = c.debut + (c.dureeSource - c.entree);
    if (const Clip *v = voisin(c, false))
        maxi = std::min(maxi, v->debut);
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
    nettoyerTransitions();
    memoriser(tr("Rogner un clip"));
    return true;
}

bool Moteur::couperA(int position, int idPrefere)
{
    QVector<int> aCouper;
    const int p = indexDe(idPrefere);
    if (p >= 0 && position > m_clips[p].debut && position < m_clips[p].fin()) {
        aCouper << idPrefere;
    } else {
        for (const Clip &c : std::as_const(m_clips))
            if (position > c.debut && position < c.fin())
                aCouper << c.id;
    }
    if (aCouper.isEmpty())
        return false; // rien à couper (ou déjà coupé ici)
    for (int id : std::as_const(aCouper)) {
        const int i = indexDe(id);
        Clip apres = m_clips[i];
        apres.id = m_prochainId++;
        apres.entree = m_clips[i].entree + (position - m_clips[i].debut);
        apres.debut = position;
        apres.ouverture = Fondu{};
        m_clips[i].sortie = apres.entree - 1;
        m_clips[i].fermeture = Fondu{};
        for (Trans &t : m_transitions)
            if (t.gauche == id)
                t.gauche = apres.id;
        m_clips.insert(i + 1, apres);
    }
    trier();
    memoriser(tr("Couper un clip"));
    return true;
}

bool Moteur::supprimer(int id, bool refermer)
{
    const int i = indexDe(id);
    if (i < 0)
        return false;
    const Clip c = m_clips[i];
    m_clips.removeAt(i);
    if (refermer)
        for (Clip &x : m_clips)
            if (x.piste == c.piste && x.debut >= c.fin())
                x.debut -= c.duree();
    nettoyerTransitions();
    memoriser(refermer ? tr("Supprimer et refermer") : tr("Supprimer un clip"));
    return true;
}

int Moteur::fonduMaximum(int id) const
{
    const int i = indexDe(id);
    return i < 0 ? 0 : m_clips[i].duree();
}

bool Moteur::reglerFondu(int id, bool ouverture, const Fondu &fondu)
{
    const int i = indexDe(id);
    if (i < 0)
        return false;
    Fondu f = fondu;
    f.duree = std::clamp(f.duree, 0, m_clips[i].duree());
    Fondu &actuel = ouverture ? m_clips[i].ouverture : m_clips[i].fermeture;
    if (actuel == f)
        return false;
    actuel = f;
    memoriser(ouverture ? tr("Régler le fondu d'ouverture") : tr("Régler le fondu de fermeture"),
              QStringLiteral("fondu:%1:%2").arg(id).arg(ouverture));
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Transitions

bool Moteur::coupePres(int position, int piste, int &gauche, int &droite, int distanceMax) const
{
    int meilleur = distanceMax + 1;
    gauche = droite = 0;
    for (const Clip &a : m_clips)
        for (const Clip &b : m_clips)
            if (a.piste == b.piste && (piste < 0 || a.piste == piste) && a.fin() == b.debut && a.id != b.id) {
                const int d = std::abs(a.fin() - position);
                if (d < meilleur) {
                    meilleur = d;
                    gauche = a.id;
                    droite = b.id;
                }
            }
    return gauche != 0;
}

int Moteur::ajouterTransition(int gauche, int droite, const QString &genre, int duree)
{
    const int a = indexDe(gauche), b = indexDe(droite);
    if (a < 0 || b < 0 || m_clips[a].piste != m_clips[b].piste || m_clips[a].fin() != m_clips[b].debut)
        return 0;
    for (Trans &t : m_transitions)
        if (t.gauche == gauche && t.droite == droite) { // déjà une transition ici : la remplacer
            t.genre = genre;
            t.duree = std::max(2, duree);
            memoriser(tr("Changer une transition"));
            return t.id;
        }
    Trans t;
    t.id = m_prochainId++;
    t.gauche = gauche;
    t.droite = droite;
    t.genre = genre;
    t.duree = std::max(2, duree);
    m_transitions << t;
    memoriser(tr("Ajouter une transition"));
    return t.id;
}

bool Moteur::modifierTransition(int id, const QString &genre, int duree)
{
    for (Trans &t : m_transitions)
        if (t.id == id) {
            duree = std::max(2, duree);
            if (t.genre == genre && t.duree == duree)
                return false;
            t.genre = genre;
            t.duree = duree;
            memoriser(tr("Changer une transition"), QStringLiteral("transition:%1").arg(id));
            return true;
        }
    return false;
}

bool Moteur::supprimerTransition(int id)
{
    for (int i = 0; i < m_transitions.size(); ++i)
        if (m_transitions[i].id == id) {
            m_transitions.removeAt(i);
            memoriser(tr("Supprimer une transition"));
            return true;
        }
    return false;
}

int Moteur::imagesEnPlus(const Clip &c, bool avant) const
{
    return avant ? c.entree : std::max(0, c.dureeSource - 1 - c.sortie);
}

QVector<TransitionPose> Moteur::calculerTransitions() const
{
    // La transition se joue de part et d'autre de la coupe : le clip de gauche continue (images en plus après
    // sa sortie) pendant que celui de droite commence plus tôt (images en plus avant son entrée). S'il en
    // manque d'un côté, la transition est décalée ; s'il en manque des deux, elle est raccourcie.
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
        p.piste = a.piste;
        p.coupe = a.fin();
        const int maxAvant = std::min(imagesEnPlus(b, true), (a.duree() - 1) / 2);  // partie avant la coupe
        const int maxApres = std::min(imagesEnPlus(a, false), (b.duree() - 1) / 2); // partie après la coupe
        const int d = std::min(t.duree, maxAvant + maxApres);
        const int avant = std::clamp(d / 2, d - maxApres, maxAvant);
        p.dureeEffective = d >= 2 ? d : 0;
        p.debut = p.coupe - avant;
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

void Moteur::memoriser(const QString &action, const QString &fusion)
{
    const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
    if (!fusion.isEmpty() && m_etat == m_historique.size() - 1 && m_etat > 0
        && m_historique[m_etat].fusion == fusion && maintenant - m_derniereFusion < 2000) {
        m_historique[m_etat] = Etat{m_clips, m_transitions, action, fusion}; // même retouche : une seule étape
    } else {
        m_historique.resize(m_etat + 1); // ce qui avait été annulé est oublié
        m_historique << Etat{m_clips, m_transitions, action, fusion};
        m_etat = int(m_historique.size()) - 1;
        if (m_historique.size() > 200) { // garder les 200 dernières modifications
            m_historique.removeFirst();
            --m_etat;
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
    m_clips = m_historique[m_etat].clips;
    m_transitions = m_historique[m_etat].transitions;
    m_derniereFusion = 0;
    reconstruire();
    return true;
}

bool Moteur::retablir()
{
    if (!peutRetablir())
        return false;
    ++m_etat;
    m_clips = m_historique[m_etat].clips;
    m_transitions = m_historique[m_etat].transitions;
    m_derniereFusion = 0;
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

// ---------------------------------------------------------------------------------------------------------------
// Construction des pistes MLT

std::shared_ptr<Mlt::Producer> Moteur::producteurTitre(const Clip &c, int avant, int apres)
{
    const QSize taille = tailleImage();
    const QString cle = QString::fromUtf8(QJsonDocument(c.titre.versJson()).toJson(QJsonDocument::Compact))
                        + QStringLiteral("|%1|%2|%3|%4x%5|%6")
                              .arg(c.duree())
                              .arg(avant)
                              .arg(apres)
                              .arg(taille.width())
                              .arg(taille.height())
                              .arg(m_profil->fps());
    if (auto p = m_titresPrets.value(cle))
        return p;
    if (m_titresPrets.size() > 300)
        m_titresPrets.clear();

    const auto morceaux = titres::preparer(c.titre, taille, m_profil->fps(), c.duree());
    auto liste = std::make_shared<Mlt::Playlist>(*m_profil);
    QHash<QString, std::shared_ptr<Mlt::Producer>> images; // une seule ouverture par fichier
    auto image = [&](const QString &fichier) {
        auto p = images.value(fichier);
        if (!p) {
            p = std::make_shared<Mlt::Producer>(*m_profil, "avformat", fichier.toUtf8().constData());
            p->set("length", 24 * 3600 * 60);
            p->set("out", 24 * 3600 * 60 - 1);
            figer(*p, *m_profil);
            images.insert(fichier, p);
        }
        return p;
    };
    if (!morceaux.isEmpty() && avant > 0 && morceaux.first().motif.isEmpty())
        liste->append(*image(morceaux.first().fichier), 0, avant - 1);
    else if (avant > 0)
        liste->blank(avant - 1);
    for (const auto &m : morceaux) {
        if (!m.motif.isEmpty()) {
            Mlt::Producer suite(*m_profil, "avformat", m.motif.toUtf8().constData());
            if (suite.is_valid())
                liste->append(suite, 0, m.duree - 1);
            else
                liste->blank(m.duree - 1);
        } else {
            liste->append(*image(m.fichier), 0, m.duree - 1);
        }
    }
    if (!morceaux.isEmpty() && apres > 0 && morceaux.last().motif.isEmpty())
        liste->append(*image(morceaux.last().fichier), 0, apres - 1);
    else if (apres > 0)
        liste->blank(apres - 1);
    std::shared_ptr<Mlt::Producer> p = liste;
    m_titresPrets.insert(cle, p);
    return p;
}

void Moteur::reconstruire()
{
    const QVector<TransitionPose> trans = calculerTransitions();
    const QSize taille = tailleImage();
    m_tracteur->lock();
    int finMontage = 0;
    for (int piste = 0; piste < 2; ++piste) {
        Mlt::Playlist &liste = *m_pistes[piste];
        for (auto &f : m_filtres[piste])
            liste.detach(*f);
        m_filtres[piste].clear();
        liste.clear();

        // images en plus à prendre avant / après chaque clip pour ses transitions
        QHash<int, int> enPlusAvant, enPlusApres;
        QVector<TransitionPose> ici;
        for (const auto &t : trans)
            if (t.piste == piste && t.dureeEffective > 0) {
                enPlusApres[t.gauche] = t.debut + t.dureeEffective - t.coupe;
                enPlusAvant[t.droite] = t.coupe - t.debut;
                ici << t;
            }

        QHash<int, int> indexListe;
        int t = 0;
        for (const Clip &c : std::as_const(m_clips)) {
            if (c.piste != piste)
                continue;
            if (c.debut > t)
                liste.blank(c.debut - t - 1); // espace vide
            const int avant = enPlusAvant.value(c.id), apres = enPlusApres.value(c.id);
            if (c.estTitre) {
                auto p = producteurTitre(c, avant, apres);
                liste.append(*p, 0, avant + c.duree() + apres - 1);
            } else if (c.estImage) {
                // image fixe : toujours depuis le début du fichier (le filtre « freeze » la répète)
                liste.append(*c.source, 0, avant + c.duree() + apres - 1);
            } else {
                liste.append(*c.source, c.entree - avant, c.sortie + apres);
            }
            indexListe[c.id] = liste.count() - 1;
            t = c.fin();
        }
        finMontage = std::max(finMontage, t);

        // transitions : de la dernière à la première (les numéros des clips précédents ne bougent pas)
        std::sort(ici.begin(), ici.end(), [](const auto &a, const auto &b) { return a.coupe > b.coupe; });
        for (const auto &x : std::as_const(ici)) {
            const int i = indexListe.value(x.gauche, -1);
            if (i < 0 || indexListe.value(x.droite, -1) != i + 1)
                continue;
            std::unique_ptr<Mlt::Transition> image(transitions::creer(*m_profil, x.genre, x.dureeEffective, taille));
            liste.mix(i, x.dureeEffective, image.get());
            Mlt::Transition son(*m_profil, "mix");
            son.set("start", 0.0);
            son.set("end", 1.0);
            liste.mix_add(i + 1, &son);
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
            m_filtres[piste].push_back(std::move(f));
        };
        for (const Clip &c : std::as_const(m_clips)) {
            if (c.piste != piste)
                continue;
            for (bool ouverture : {true, false}) {
                const Fondu &f = ouverture ? c.ouverture : c.fermeture;
                const int n = std::min(f.duree, c.duree());
                if (n <= 0)
                    continue;
                const int debut = ouverture ? c.debut : c.fin() - n;
                const QByteArray cles = ouverture ? "0=0;" + QByteArray::number(n) + "=1"
                                                  : "0=1;" + QByteArray::number(n - 1) + "=0";
                const bool alpha = f.genre == QLatin1String("transparent");
                const QString couleur = f.genre == QLatin1String("blanc") ? QStringLiteral("#ffffff")
                                                                          : QStringLiteral("#000000");
                ajouterFiltre("pixane_fondu", debut, n, "niveau", cles, couleur, alpha);
                if (f.son)
                    ajouterFiltre("pixane_volume", debut, n, "gain", cles, QString(), false);
            }
        }
        // passage par le noir / le blanc : l'image s'efface vers la couleur puis revient
        for (const auto &x : std::as_const(ici)) {
            const QString couleur = transitions::couleurPassage(x.genre);
            if (couleur.isEmpty())
                continue;
            const int d = x.dureeEffective, m = d / 2;
            const QByteArray cles = "0=1;" + QByteArray::number(m) + "=0;" + QByteArray::number(d - 1) + "=1";
            ajouterFiltre("pixane_fondu", x.debut, d, "niveau", cles, couleur, false);
        }
    }
    m_fond->clear();
    if (finMontage > 0)
        m_fond->append(*m_noir, 0, finMontage - 1); // aussi long que le montage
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

// ---------------------------------------------------------------------------------------------------------------
// Questions sur le montage

ClipPose Moteur::versPose(const Clip &c)
{
    ClipPose p;
    p.id = c.id;
    p.nom = c.nom;
    p.piste = c.piste;
    p.debut = c.debut;
    p.entree = c.entree;
    p.sortie = c.sortie;
    p.dureeSource = c.dureeSource;
    p.estTitre = c.estTitre;
    p.estImage = c.estImage;
    p.titre = c.titre;
    p.ouverture = c.ouverture;
    p.fermeture = c.fermeture;
    return p;
}

QVector<ClipPose> Moteur::clips() const
{
    QVector<ClipPose> l;
    for (const Clip &c : m_clips)
        l << versPose(c);
    return l;
}

QVector<ClipPose> Moteur::clipsV1() const
{
    QVector<ClipPose> l;
    for (const Clip &c : m_clips)
        if (c.piste == 0)
            l << versPose(c);
    return l;
}

ClipPose Moteur::clip(int id) const
{
    const int i = indexDe(id);
    return i < 0 ? ClipPose{} : versPose(m_clips[i]);
}

int Moteur::clipA(int position, int piste) const
{
    for (int p : {1, 0}) {
        if (piste >= 0 && p != piste)
            continue;
        for (const Clip &c : m_clips)
            if (c.piste == p && position >= c.debut && position < c.fin())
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
    // l'aperçu attend pendant l'écriture (il lit les mêmes producteurs dans un autre fil)
    m_tracteur->lock();
    xml.connect(*m_tracteur);
    xml.run();
    m_tracteur->unlock();
    return QFileInfo(chemin).size() > 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Lecture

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
