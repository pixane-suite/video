#include "ligne_temps.h"

#include "dossiers.h"
#include "pixane_photo.h"
#include "zoom_souris.h"
#include <climits>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QLabel>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QProcess>
#include <QDesktopServices>
#include <QInputDialog>

#include "dialogue_infos_fichier.h"
#include "cadrage.h"
#include "icones.h"
#include "ondes.h"
#include "separation.h"
#include "vignettes.h"
#include "panneau_effets.h"
#include "panneau_transitions.h"
#include "temps.h"
#include "theme.h"
#include "transitions.h"

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QLocale>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QSettings>
#include <QToolTip>
#include <QCollator>
#include <QRegularExpression>
#include "medias.h"
#include "projets_motion.h"

#include <cmath>

namespace {
constexpr int ENTETE = 108;       // colonne des noms de pistes
constexpr int REGLE = 26;        // hauteur de la règle
constexpr int ESPACE = 4;        // entre deux pistes
constexpr int BARRE = 12;        // barres de défilement
constexpr int BORD = 7;          // largeur (en pixels) de la zone de rognage sur chaque bord d'un clip
constexpr int AIMANT = 8;        // distance (en pixels) à laquelle un bord s'aimante
constexpr double RAYON = 5;      // poignées de fondu
const QColor VIOLET(0x8B, 0x6C, 0xFF); // titres
const QColor VERT(0x3F, 0xAE, 0x6A);   // sons
} // namespace

LigneTemps::LigneTemps(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    setMinimumHeight(REGLE + fontMetrics().lineSpacing() * 5 + BARRE + 12);
    m_hauteur = std::clamp(QSettings().value("ligne_temps/hauteur", 100).toInt(), 40, 200);
    setMouseTracking(true); // pour changer le curseur au-dessus des bords
    setFocusPolicy(Qt::ClickFocus);
    setAcceptDrops(true);
    m_defilement = new QScrollBar(Qt::Horizontal, this);
    connect(m_defilement, &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));
    m_defilementV = new QScrollBar(Qt::Vertical, this);
    connect(m_defilementV, &QScrollBar::valueChanged, this, [this] {
        majRangees();
        update();
    });

    connect(&Ondes::instance(), &Ondes::pretes, this, qOverload<>(&QWidget::update));
    connect(&Separations::instance(), &Separations::pret, this, qOverload<>(&QWidget::update));
    connect(&Vignettes::instance(), &Vignettes::pretes, this, qOverload<>(&QWidget::update));
    auto majApercu = [this] { // morceaux d'aperçu calculés (vert) et chargés à calculer (orange)
        m_apercuPrets = m_moteur->morceauxPrets();
        m_apercuCharges.clear();
        if (m_apercuPrets.contains(true))
            for (int k = 0; k < m_moteur->nombreMorceaux(); ++k)
                m_apercuCharges << m_moteur->morceauCharge(k);
        update();
    };
    connect(m_moteur, &Moteur::apercuChange, this, majApercu);
    connect(m_moteur, &Moteur::montageChange, this, majApercu);
    connect(m_moteur, &Moteur::montageChange, this, [this] {
        const bool premier = m_clips.isEmpty();
        m_clips = m_moteur->clips();
        m_transitions = m_moteur->transitions();
        m_marqueurs = m_moteur->marqueurs();
        majDefilement();
        if (!clip(m_selection))
            choisir(0); // le clip choisi n'existe plus
        if (m_transitionChoisie && !m_moteur->transition(m_transitionChoisie))
            choisirTransition(0);
        if (premier && !m_clips.isEmpty())
            ajusterAuMontage();
        update();
    });
    connect(m_moteur, &Moteur::imagePrete, this, [this](const QImage &, int position) {
        if (position != m_tete && m_geste != Geste::Tete) {
            m_tete = position;
            if (m_moteur->enLecture())
                suivreTete();
            update();
        }
    });
    majDefilement();
}

const ClipPose *LigneTemps::clip(int id) const
{
    for (const ClipPose &c : m_clips)
        if (c.id == id)
            return &c;
    return nullptr;
}

QVector<int> LigneTemps::lies(int id) const
{
    const ClipPose *c = clip(id);
    if (!c)
        return {};
    if (!c->lien)
        return {id};
    QVector<int> l;
    for (const ClipPose &x : m_clips)
        if (x.lien == c->lien)
            l << x.id;
    return l;
}

QVector<int> LigneTemps::selectionMultiple() const
{
    QVector<int> l;
    if (m_selection && clip(m_selection))
        l << m_selection;
    for (int id : m_autres)
        if (id != m_selection && clip(id) && !l.contains(id))
            l << id;
    return l;
}

void LigneTemps::fusionner(const QVector<int> &ids)
{
    if (std::any_of(ids.begin(), ids.end(), [this](int id) { return m_moteur->clipVerrouille(id); })) {
        emit message(tr("Un des clips choisis est sur une piste verrouillée : cliquez sur son cadenas, puis recommencez."));
        return;
    }
    const QVector<int> crees = m_moteur->fusionner(ids);
    if (crees.isEmpty()) {
        emit message(tr("Choisis au moins deux clips d'une même piste (Ctrl + clic, ou clic droit sur la piste > Choisir "
                        "tous les clips de la piste) pour les fusionner."));
        return;
    }
    choisir(crees.first());
    emit message(tr("Clips fusionnés en un seul élément (Ctrl+Maj+G pour les remettre)."));
}

void LigneTemps::defusionner(int id)
{
    int element = 0;
    for (int l : m_moteur->lies(id))
        if (m_moteur->clip(l).fusionne())
            element = l;
    if (!element)
        return;
    const ClipPose e = m_moteur->clip(element);
    Effets neutre;
    neutre.fusion = e.effets.fusion;
    if (m_moteur->defusionner(element)) {
        choisir(0);
        emit message(e.effets == neutre ? tr("Les clips d'origine sont remis.")
                                        : tr("Les clips d'origine sont remis, sans les effets posés sur l'élément fusionné "
                                             "(Ctrl+Z pour revenir)."));
    }
}

QVector<int> LigneTemps::groupeChoisi() const
{
    QVector<int> g;
    for (int s : selectionMultiple())
        for (int x : lies(s))
            if (!g.contains(x))
                g << x;
    return g;
}

int LigneTemps::choisirPiste(int piste)
{
    QVector<int> l;
    for (const ClipPose &c : std::as_const(m_clips))
        if (c.piste == piste)
            l << c.id;
    if (l.isEmpty())
        return 0;
    choisir(0);
    choisir(l.first());
    m_autres = l.mid(1);
    update();
    return int(l.size());
}

QVector<int> LigneTemps::groupeDeplace(int id) const
{
    QVector<int> g = lies(id);
    const QVector<int> choisis = selectionMultiple();
    if (choisis.size() > 1 && choisis.contains(id))
        for (int s : choisis)
            for (int x : lies(s))
                if (!g.contains(x))
                    g << x;
    return g;
}

void LigneTemps::choisir(int id)
{
    if (id && m_transitionChoisie)
        choisirTransition(0);
    if (!id || !groupeChoisi().contains(id)) { // un autre clip (ou rien) : la sélection multiple s'arrête
        if (!m_autres.isEmpty())
            update();
        m_autres.clear();
    } else if (id != m_selection && !m_autres.isEmpty()) {
        // un des clips choisis (ou le son lié de l'un d'eux) devient le principal : tous les autres restent choisis
        m_autres = selectionMultiple();
        m_autres.removeAll(id);
    }
    if (id == m_selection)
        return;
    m_selection = id;
    emit selectionChangee(id);
    update();
}

void LigneTemps::choisirTransition(int id)
{
    if (id && m_selection)
        choisir(0);
    if (id == m_transitionChoisie)
        return;
    m_transitionChoisie = id;
    emit transitionChangee(id);
    update();
}

// ---------------------------------------------------------------------------------------------------------------
// Géométrie

int LigneTemps::largeurUtile() const
{
    return std::max(1, width() - ENTETE - BARRE - 4);
}

double LigneTemps::xDe(int image) const
{
    return ENTETE + image * m_pixelsParImage - m_defilement->value();
}

int LigneTemps::imageA(double x) const
{
    return std::max(0, int(std::lround((x - ENTETE + m_defilement->value()) / m_pixelsParImage)));
}

double LigneTemps::hauteurPiste(bool video) const
{
    // proportionnelle à la taille du texte ; au moins une ligne de texte
    const int ligne = fontMetrics().lineSpacing();
    return std::max<double>(ligne + 8, std::round(ligne * (video ? 3.0 : 2.4) * m_hauteur / 100.0) + 8);
}

int LigneTemps::hauteurTotale() const
{
    double h = 6;
    for (const PisteInfo &p : m_moteur->pistes())
        h += hauteurPiste(p.video) + canauxDeplies(p) * hauteurCanal() + ESPACE;
    return int(std::ceil(h));
}

void LigneTemps::setHauteurPistes(int pourcent)
{
    pourcent = std::clamp(pourcent, 40, 200);
    if (pourcent == m_hauteur)
        return;
    m_hauteur = pourcent;
    QSettings().setValue("ligne_temps/hauteur", m_hauteur);
    majDefilement();
    update();
}

void LigneTemps::majRangees()
{
    // de haut en bas : pistes vidéo de la plus haute à V1, puis pistes audio A1, A2…
    const auto pistes = m_moteur->pistes();
    QVector<PisteInfo> ordre;
    for (int i = int(pistes.size()) - 1; i >= 0; --i)
        if (pistes[i].video)
            ordre << pistes[i];
    for (const PisteInfo &p : pistes)
        if (!p.video)
            ordre << p;
    m_rangees.clear();
    double y = REGLE + ESPACE - m_defilementV->value();
    for (const PisteInfo &p : std::as_const(ordre)) {
        if (!p.video && !m_rangees.isEmpty() && m_rangees.last().piste.video)
            y += 6; // petit écart entre les pistes vidéo et audio
        Rangee r;
        r.piste = p;
        r.haut = y;
        r.base = hauteurPiste(p.video);
        r.hauteur = r.base + canauxDeplies(p) * hauteurCanal();
        m_rangees << r;
        y += r.hauteur + ESPACE;
    }
}

const LigneTemps::Rangee *LigneTemps::rangee(int piste) const
{
    for (const Rangee &r : m_rangees)
        if (r.piste.id == piste)
            return &r;
    return nullptr;
}

int LigneTemps::pisteA(double y) const
{
    for (const Rangee &r : m_rangees)
        if (y >= r.haut - ESPACE / 2.0 - 3 && y < r.haut + r.hauteur + ESPACE / 2.0 + 3)
            return r.piste.id;
    return 0;
}

int LigneTemps::pisteMemeGenre(int piste, bool video) const
{
    // piste de même rang (V2 <-> A2) du genre voulu, sinon la première
    const auto pistes = m_moteur->pistes();
    const PisteInfo info = m_moteur->piste(piste);
    if (!info.id)
        return 0;
    if (info.video == video)
        return piste;
    int rang = 0;
    for (const PisteInfo &p : pistes) {
        if (p.id == piste)
            break;
        rang += p.video == info.video;
    }
    const int id = video ? m_moteur->pisteVideo(rang) : m_moteur->pisteAudio(rang);
    return id ? id : (video ? m_moteur->pisteVideo(0) : m_moteur->pisteAudio(0));
}

QRectF LigneTemps::rectClip(const ClipPose &c) const
{
    const Rangee *r = rangee(c.piste);
    if (!r)
        return {};
    return QRectF(xDe(c.debut) + 1, r->haut + 2, std::max(2.0, c.duree() * m_pixelsParImage - 2), r->base - 4);
}

// --- canaux d'un son 5.1, 7.1… développés sous les clips de sa piste

double LigneTemps::hauteurCanal() const
{
    return fontMetrics().lineSpacing() + 9;
}

int LigneTemps::canauxDeplies(const PisteInfo &p) const
{
    if (p.video || !m_depliees.contains(p.id))
        return 0;
    int n = 0;
    for (const ClipPose &c : m_clips)
        if (c.piste == p.id)
            n = std::max(n, c.nombreCanaux());
    return n > 2 ? n : 0;
}

void LigneTemps::deplierCanaux(int piste, bool oui)
{
    if (oui)
        m_depliees.insert(piste);
    else
        m_depliees.remove(piste);
    majDefilement();
    if (const Rangee *r = oui ? rangee(piste) : nullptr) { // la montrer en entier
        const double depasse = r->haut + r->hauteur - (height() - BARRE - 4);
        if (depasse > 0)
            m_defilementV->setValue(m_defilementV->value() + int(std::ceil(std::min(depasse, std::max(0.0, r->haut - REGLE - 4)))));
    }
    update();
}

QRectF LigneTemps::rectDeplier(const ClipPose &c) const
{
    const int n = c.nombreCanaux();
    const QRectF r = rectClip(c);
    if (n <= 2 || r.isNull())
        return {};
    const double l = fontMetrics().horizontalAdvance(pistesson::format(n)) + 26, h = fontMetrics().lineSpacing() + 2;
    const double droite = std::min<double>(r.right(), width() - BARRE - 4) - 9; // reste visible quand le clip dépasse
    if (droite - l < std::max<double>(r.left(), ENTETE) + 12)
        return {};
    return QRectF(droite - l, r.bottom() - h - 4, l, h);
}

LigneTemps::Canal LigneTemps::rectCanal(const ClipPose &c, int canal) const
{
    const Rangee *r = rangee(c.piste);
    if (!r || r->hauteur <= r->base || canal < 0 || canal >= c.nombreCanaux())
        return {};
    const QRectF clip = rectClip(c);
    const double h = hauteurCanal();
    Canal x;
    x.ligne = QRectF(clip.left(), r->haut + r->base + canal * h, clip.width(), h - 3);
    const double droite = std::min<double>(clip.right(), width() - BARRE - 4), cote = std::min(18.0, x.ligne.height() - 2);
    double g = std::max<double>(clip.left(), ENTETE) + 5; // les réglages restent visibles quand le clip commence avant
    // ce qui ne tient pas dans le clip n'est pas montré (zoomer, ou clic droit)
    auto place = [&](double l) {
        QRectF p;
        if (g + l <= droite - 4)
            p = QRectF(g, x.ligne.top() + (x.ligne.height() - cote) / 2, l, cote);
        g += l + 5;
        return p;
    };
    x.muet = place(cote);
    x.seul = place(cote);
    double largeur = 0;
    for (const QString &t : pistesson::nomsCanaux(c.nombreCanaux(), true))
        largeur = std::max<double>(largeur, fontMetrics().horizontalAdvance(t));
    x.nom = place(largeur + 4);
    x.volume = place(90);
    x.db = place(fontMetrics().horizontalAdvance(QStringLiteral("-60,0 dB")) + 4);
    return x;
}

QRectF LigneTemps::rectCanalDuClip(int id, int canal, const QString &partie) const
{
    const ClipPose *c = clip(id);
    if (!c)
        return {};
    if (canal < 0)
        return rectDeplier(*c);
    const Canal x = rectCanal(*c, canal);
    return partie == QLatin1String("muet") ? x.muet : partie == QLatin1String("seul") ? x.seul : partie == QLatin1String("volume") ? x.volume : x.ligne;
}

double LigneTemps::dbDuCanal(const QRectF &k, double x) const
{
    // -60 dB à gauche, 0 dB aux trois quarts, +12 dB à droite : réglage fin autour du son d'origine
    const double f = std::clamp((x - k.left()) / std::max(1.0, k.width()), 0.0, 1.0);
    const double db = f >= 0.75 ? (f - 0.75) * 48 : -60 * std::pow(1 - f / 0.75, 1.6);
    return std::abs(db) < 0.9 ? 0 : std::clamp(std::round(db * 2) / 2, Moteur::VOLUME_MIN, Moteur::VOLUME_MAX);
}

void LigneTemps::menuCanal(QMenu &menu, int id, int k)
{
    const ClipPose c = m_moteur->clip(id);
    const bool libre = !m_moteur->clipVerrouille(id);
    const QString nom = pistesson::nomsCanaux(c.nombreCanaux()).value(k);
    menu.addSection(nom);
    menu.addAction(tr("Volume…"), this, [this, id, k, nom] {
        ReglageCanaux r = m_moteur->clip(id).mix;
        bool ok = false;
        const double db = QInputDialog::getDouble(this, nom, tr("Volume (dB, 0 = son d'origine) :"), r.volume(k), Moteur::VOLUME_MIN, Moteur::VOLUME_MAX, 1, &ok);
        if (!ok)
            return;
        r.db.resize(std::max<qsizetype>(r.db.size(), k + 1));
        r.db[k] = db;
        m_moteur->reglerMix(id, r);
    })->setEnabled(libre);
    menu.addAction(tr("Volume à 0 dB"), this, [this, id, k] {
        ReglageCanaux r = m_moteur->clip(id).mix;
        if (k < r.db.size())
            r.db[k] = 0;
        m_moteur->reglerMix(id, r);
    })->setEnabled(libre && std::abs(c.mix.volume(k)) > 0.01);
    for (const bool seul : {false, true}) {
        QAction *a = menu.addAction(seul ? tr("Écouter seul") : tr("Couper ce canal"), this, [this, id, k, seul] {
            ReglageCanaux r = m_moteur->clip(id).mix;
            (seul ? r.seuls : r.muets) ^= 1u << k;
            m_moteur->reglerMix(id, r);
        });
        a->setCheckable(true);
        a->setChecked((seul ? c.mix.seuls : c.mix.muets) >> k & 1);
        a->setEnabled(libre);
    }
    menu.addAction(tr("Remettre tous les canaux comme à l'origine"), this, [this, id] { m_moteur->reglerMix(id, {}); })->setEnabled(libre && !c.mix.neutre());
    menu.addAction(tr("Replier les canaux"), this, [this, piste = c.piste] { deplierCanaux(piste, false); });
}

QRectF LigneTemps::rectDuClip(int id) const
{
    const ClipPose *c = clip(id);
    return c ? rectClip(*c).intersected(QRectF(rect())) : QRectF();
}

QRectF LigneTemps::rectDeTransition(int id) const
{
    for (const TransitionPose &t : m_transitions)
        if (t.id == id)
            return rectTransition(t);
    return {};
}

QRectF LigneTemps::rectTete() const
{
    return QRectF(xDe(m_tete) - 12, 0, 24, height());
}

QRectF LigneTemps::rectTransition(const TransitionPose &t) const
{
    const Rangee *r = rangee(t.piste);
    if (!r)
        return {};
    const double haut = r->haut + r->base * 0.30;
    if (t.dureeEffective <= 0) // impossible ici : petite marque sur la coupe
        return QRectF(xDe(t.coupe) - 6, haut, 12, r->base * 0.40);
    const double l = std::max(12.0, t.dureeEffective * m_pixelsParImage);
    const double x = xDe(t.debut) + (t.dureeEffective * m_pixelsParImage - l) / 2;
    return QRectF(x, haut, l, r->base * 0.40);
}

QRectF LigneTemps::croixTransition(const QRectF &bande) const
{
    const double d = std::clamp(bande.height() * 0.95, 14.0, 20.0);
    return QRectF(bande.right() - d * 0.5, bande.top() - d * 0.75, d, d);
}

QRectF LigneTemps::rectBouton(const Rangee &r) const
{
    const double c = std::min(22.0, r.base - 8);
    return QRectF(ENTETE - 12 - c, r.haut + (r.base - c) / 2, c, c);
}

QRectF LigneTemps::rectVerrou(const Rangee &r) const
{
    const QRectF b = rectBouton(r);
    return b.translated(-b.width() - 4, 0);
}

bool LigneTemps::estSurClip(Geste g) const
{
    return g == Geste::Deplacer || g == Geste::RognerGauche || g == Geste::RognerDroite || g == Geste::FonduOuverture
           || g == Geste::FonduFermeture || g == Geste::VolumeLigne || g == Geste::VolumePoint;
}

void LigneTemps::setOutil(Outil o)
{
    if (m_outil == o)
        return;
    m_outil = o;
    m_survolClip = 0;
    m_survolX = -1;
    update();
    emit outilChange(o);
}

double LigneTemps::yVolume(const QRectF &r, double db) const
{
    // -60 dB en bas du clip, +12 dB en haut ; 0 dB aux cinq sixièmes
    const double h = std::max(4.0, r.height() - 10);
    const double f = (std::clamp(db, Moteur::VOLUME_MIN, Moteur::VOLUME_MAX) - Moteur::VOLUME_MIN)
                     / (Moteur::VOLUME_MAX - Moteur::VOLUME_MIN);
    return r.bottom() - 5 - f * h;
}

double LigneTemps::dbDeY(const QRectF &r, double y) const
{
    const double h = std::max(4.0, r.height() - 10);
    const double f = (r.bottom() - 5 - y) / h;
    return std::clamp(Moteur::VOLUME_MIN + f * (Moteur::VOLUME_MAX - Moteur::VOLUME_MIN), Moteur::VOLUME_MIN,
                      Moteur::VOLUME_MAX);
}

int LigneTemps::sourceA(const ClipPose &c, double x) const
{
    return std::clamp(c.entree + imageA(x) - c.debut, c.entree, c.sortie);
}

double LigneTemps::xDeSource(const ClipPose &c, int image) const
{
    return xDe(c.debut + image - c.entree);
}

QPointF LigneTemps::poigneeFondu(const ClipPose &c, bool ouverture) const
{
    const QRectF r = rectClip(c);
    const int n = ouverture ? c.ouverture.duree : c.fermeture.duree;
    const double d = std::min(r.width() / 2, n * m_pixelsParImage);
    return ouverture ? QPointF(r.left() + RAYON + 2 + d, r.top() + RAYON + 2)
                     : QPointF(r.right() - RAYON - 2 - d, r.top() + RAYON + 2);
}

LigneTemps::Touche LigneTemps::toucheA(const QPointF &p) const
{
    if (p.y() >= height() - BARRE || p.x() >= width() - BARRE)
        return {};
    if (p.x() < ENTETE) { // en-tête des pistes : bouton œil / son
        if (p.y() < REGLE)
            return {};
        for (const Rangee &r : m_rangees)
            if (rectBouton(r).adjusted(-2, -3, 2, 3).contains(p))
                return {r.piste.id, Geste::BoutonPiste};
            else if (rectVerrou(r).adjusted(-2, -3, 2, 3).contains(p))
                return {r.piste.id, Geste::VerrouPiste};
        return {};
    }
    if (p.y() < REGLE) {
        const int m = marqueurA(p.x());
        return m >= 0 ? Touche{m, Geste::Marqueur} : Touche{0, Geste::Tete};
    }
    // transitions d'abord (posées par-dessus les clips) : × pour la retirer, bords pour la durée, milieu pour choisir
    if (m_transitionChoisie)
        for (const auto &t : m_transitions)
            if (t.id == m_transitionChoisie && croixTransition(rectTransition(t)).adjusted(-2, -2, 2, 2).contains(p))
                return {t.id, Geste::TransitionCroix};
    for (const auto &t : m_transitions) {
        const QRectF r = rectTransition(t);
        if (!r.adjusted(-6, -2, 6, 2).contains(p))
            continue;
        if (t.dureeEffective > 0 && r.width() > 16 && (p.x() < r.left() + 8 || p.x() > r.right() - 8))
            return {t.id, Geste::TransitionBord};
        return {t.id, Geste::Transition};
    }
    // canaux développés, et la flèche qui les montre
    for (const ClipPose &c : m_clips) {
        if (c.nombreCanaux() <= 2)
            continue;
        if (rectDeplier(c).adjusted(-2, -2, 2, 2).contains(p) && !rectDeplier(c).isNull())
            return {c.id, Geste::Deplier};
        for (int k = 0; k < c.nombreCanaux(); ++k) {
            const Canal x = rectCanal(c, k);
            if (x.ligne.isNull())
                break;
            if (!x.ligne.adjusted(0, -1, 0, 2).contains(p))
                continue;
            if (!x.muet.isNull() && x.muet.adjusted(-2, -3, 2, 3).contains(p))
                return {c.id, Geste::CanalMuet, k};
            if (!x.seul.isNull() && x.seul.adjusted(-2, -3, 2, 3).contains(p))
                return {c.id, Geste::CanalSeul, k};
            if (!x.volume.isNull() && x.volume.adjusted(-4, -3, 4, 3).contains(p))
                return {c.id, Geste::CanalVolume, k};
            return {c.id, Geste::CanalLigne, k};
        }
    }
    // poignées de fondu (clip assez large)
    for (const ClipPose &c : m_clips) {
        const QRectF r = rectClip(c);
        if (r.width() < 30 || !r.adjusted(0, -2, 0, 2).contains(p))
            continue;
        for (bool ouverture : {true, false}) {
            const QPointF q = poigneeFondu(c, ouverture);
            if (std::hypot(p.x() - q.x(), p.y() - q.y()) <= RAYON + 3)
                return {c.id, ouverture ? Geste::FonduOuverture : Geste::FonduFermeture};
        }
    }
    if (const ClipPose *s = clip(m_selection); s && s->estSon) {
        const QRectF r = rectClip(*s);
        if (r.width() > 3 * BORD && r.adjusted(0, -3, 0, 3).contains(p)) {
            for (auto it = s->pointsVolume.cbegin(); it != s->pointsVolume.cend(); ++it) {
                if (it.key() < s->entree || it.key() > s->sortie)
                    continue;
                const QPointF q(xDeSource(*s, it.key()), yVolume(r, it.value()));
                if (std::hypot(p.x() - q.x(), p.y() - q.y()) <= 6)
                    return {s->id, Geste::VolumePoint, it.key()};
            }
            if (p.x() > r.left() + BORD && p.x() < r.right() - BORD
                && std::abs(p.y() - yVolume(r, s->volumeA(sourceA(*s, p.x())))) <= 4)
                return {s->id, Geste::VolumeLigne};
        }
    }
    // d'abord le clip vraiment sous la souris ; la marge autour des bords ne sert que s'il n'y en a pas (sinon, entre
    // deux clips qui se touchent, le bord gauche du second choisissait le premier)
    for (const bool marge : {false, true})
    for (const ClipPose &c : m_clips) {
        const QRectF r = rectClip(c);
        const double m = marge ? BORD : 0;
        if (p.y() < r.top() || p.y() > r.bottom() || p.x() < r.left() - m || p.x() > r.right() + m)
            continue;
        const double bord = std::min<double>(BORD, r.width() / 3); // petits clips : garder de quoi les attraper
        if (p.x() <= r.left() + bord && p.x() >= r.left() - BORD)
            return {c.id, Geste::RognerGauche};
        if (p.x() >= r.right() - bord && p.x() <= r.right() + BORD)
            return {c.id, Geste::RognerDroite};
        if (p.x() >= r.left() && p.x() <= r.right())
            return {c.id, Geste::Deplacer};
    }
    return {0, Geste::Tete};
}

int LigneTemps::marqueurA(double x) const
{
    int meilleur = -1;
    double distance = 7;
    for (const Marqueur &m : m_marqueurs) {
        const double d = std::abs(xDe(m.position) - x);
        if (d < distance) {
            distance = d;
            meilleur = m.position;
        }
    }
    return meilleur;
}

void LigneTemps::editerMarqueur(int position)
{
    const auto l = m_moteur->marqueurs();
    const auto it = std::find_if(l.cbegin(), l.cend(), [position](const Marqueur &m) { return m.position == position; });
    if (it == l.cend())
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Marqueur"));
    auto *f = new QFormLayout(&d);
    auto *nom = new QLineEdit(it->nom, &d);
    nom->setPlaceholderText(tr("Nom (sert de titre de chapitre)"));
    f->addRow(tr("Nom :"), nom);
    auto *couleurs = new QHBoxLayout;
    auto *groupe = new QButtonGroup(&d);
    for (int i = 0; i < Moteur::COULEURS_MARQUEUR; ++i) {
        auto *b = new QToolButton(&d);
        b->setCheckable(true);
        b->setChecked(i == it->couleur);
        const int cote = fontMetrics().height();
        b->setFixedSize(cote + 8, cote + 8);
        b->setStyleSheet(QStringLiteral("QToolButton{background:%1;border-radius:4px;border:2px solid transparent}"
                                        "QToolButton:checked{border:2px solid palette(text)}")
                             .arg(Moteur::couleurMarqueur(i).name()));
        groupe->addButton(b, i);
        couleurs->addWidget(b);
    }
    couleurs->addStretch();
    f->addRow(tr("Couleur :"), couleurs);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    auto *supprimer = boutons->addButton(tr("Supprimer le marqueur"), QDialogButtonBox::DestructiveRole);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(supprimer, &QPushButton::clicked, &d, [&d] { d.done(2); });
    f->addRow(boutons);
    const int r = d.exec();
    if (r == 2)
        m_moteur->supprimerMarqueur(position);
    else if (r == QDialog::Accepted)
        m_moteur->modifierMarqueur(position, Marqueur{position, nom->text().simplified(), std::max(0, groupe->checkedId())});
}

int LigneTemps::aimanter(int image, const QVector<int> &sauf, int *repere) const
{
    if (repere)
        *repere = -1;
    if (!m_magnetisme)
        return image;
    QVector<int> reperes = {0, m_tete};
    for (const Marqueur &m : m_marqueurs)
        if (m_geste != Geste::Marqueur || m.position != m_idGeste)
            reperes << m.position;
    for (const ClipPose &c : m_clips)
        if (!sauf.contains(c.id))
            reperes << c.debut << c.fin();
    int meilleur = image;
    double distance = AIMANT + 1;
    for (int r : std::as_const(reperes)) {
        const double d = std::abs(r - image) * m_pixelsParImage;
        if (d < distance) {
            distance = d;
            meilleur = r;
        }
    }
    if (repere && distance <= AIMANT)
        *repere = meilleur;
    return meilleur;
}

bool LigneTemps::coupeSous(const QPointF &p, int &gauche, int &droite) const
{
    const int piste = pisteA(p.y());
    if (!piste)
        return false;
    const int distance = std::max(1, int(30 / m_pixelsParImage)); // à moins de 30 pixels de la coupe
    return m_moteur->coupePres(imageA(p.x()), piste, gauche, droite, distance);
}

void LigneTemps::majDefilement()
{
    const int total = int(std::ceil((m_moteur->duree() + m_moteur->ips() * 10) * m_pixelsParImage));
    m_defilement->setRange(0, std::max(0, total - largeurUtile()));
    m_defilement->setPageStep(largeurUtile());
    m_defilement->setSingleStep(40);
    const int visible = height() - REGLE - BARRE - 4;
    const int depasse = std::max(0, hauteurTotale() - visible);
    m_defilementV->setRange(0, depasse);
    m_defilementV->setPageStep(std::max(1, visible));
    m_defilementV->setSingleStep(20);
    m_defilementV->setVisible(depasse > 0);
    majRangees();
}

void LigneTemps::suivreTete()
{
    const double x = xDe(m_tete);
    if (x > width() - BARRE - 40 || x < ENTETE)
        m_defilement->setValue(int(m_tete * m_pixelsParImage - largeurUtile() * 0.1));
}

void LigneTemps::zoomer(double facteur, double ancreX)
{
    // l'image sous « ancreX » (la souris ; sinon la tête de lecture) reste au même endroit à l'écran
    const double ancien = m_pixelsParImage;
    m_pixelsParImage = std::clamp(m_pixelsParImage * facteur, 0.02, 40.0);
    double image, xEcran;
    if (ancreX >= 0) {
        image = (ancreX - ENTETE + m_defilement->value()) / ancien;
        xEcran = ancreX - ENTETE;
    } else {
        image = m_tete;
        xEcran = m_tete * ancien - m_defilement->value();
        if (xEcran < 0 || xEcran > largeurUtile())
            xEcran = largeurUtile() / 2.0; // tête de lecture hors de vue : la ramener au milieu
    }
    majDefilement();
    m_defilement->setValue(int(std::lround(image * m_pixelsParImage - xEcran)));
    update();
}

void LigneTemps::ajusterAuMontage()
{
    const int duree = std::max(1, m_moteur->duree());
    m_pixelsParImage = std::clamp(largeurUtile() * 0.9 / duree, 0.02, 40.0);
    majDefilement();
    m_defilement->setValue(0);
    update();
}

void LigneTemps::resizeEvent(QResizeEvent *)
{
    m_defilement->setGeometry(ENTETE, height() - BARRE, width() - ENTETE - BARRE, BARRE);
    m_defilementV->setGeometry(width() - BARRE, REGLE, BARRE, height() - REGLE - BARRE);
    majDefilement();
}

// ---------------------------------------------------------------------------------------------------------------
// Dessin

void LigneTemps::paintEvent(QPaintEvent *)
{
    majRangees();
    const auto &c = theme::courantes();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(c.fond));
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    const QRect zonePistes(0, REGLE, width() - BARRE, height() - REGLE - BARRE);
    const auto pistes = m_moteur->pistes();

    // piste décalée de « decalage » rangs dans le même genre (clips liés déplacés vers une autre piste)
    auto rang = [&](int piste) {
        const PisteInfo info = m_moteur->piste(piste);
        int r = 0;
        for (const PisteInfo &x : pistes) {
            if (x.id == piste)
                return r;
            r += x.video == info.video;
        }
        return 0;
    };
    auto decalee = [&](int piste, int decalage) {
        const bool video = m_moteur->piste(piste).video;
        const int r = std::max(0, rang(piste) + decalage);
        const int id = video ? m_moteur->pisteVideo(r) : m_moteur->pisteAudio(r);
        return id ? id : piste;
    };

    // --- pistes
    p.save();
    p.setClipRect(zonePistes);
    for (const Rangee &r : std::as_const(m_rangees)) {
        const QRectF ligne(0, r.haut, width() - BARRE, r.hauteur);
        QPainterPath fond;
        fond.addRoundedRect(ligne.adjusted(ENTETE, 0, -4, 0), 6, 6);
        QColor couleurFond(c.panneau);
        // piste visée par un déplacement, un dépôt de média ou de transition
        const bool visee = (m_geste == Geste::Deplacer && m_bouge && m_pisteApercu == r.piste.id)
                           || (m_coupeVisee >= 0 && m_pisteVisee == r.piste.id)
                           || (m_depot.debut >= 0 && m_depot.piste == r.piste.id);
        if (visee)
            couleurFond = QColor(c.survol);
        p.fillPath(fond, couleurFond);
        p.setPen(QColor(c.bordure));
        p.drawPath(fond);
        // en-tête : nom de la piste et bouton œil / son
        QPainterPath etiquette;
        etiquette.addRoundedRect(QRectF(6, r.haut, ENTETE - 12, r.hauteur), 6, 6);
        const bool pisteChoisie = r.piste.id == m_pisteChoisie;
        p.fillPath(etiquette, QColor(c.pastille));
        if (pisteChoisie) { // piste choisie : bord et nom en couleur d'accent
            p.setPen(QPen(QColor(c.accent), 1.5));
            p.drawPath(etiquette);
        }
        p.setPen(pisteChoisie ? QColor(c.accent) : r.piste.video ? QColor(c.texte) : VERT);
        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(14, r.haut, rectVerrou(r).left() - 16, r.base), Qt::AlignVCenter | Qt::AlignLeft, r.piste.nom);
        p.setFont(font());
        {   // cadenas : ouvert et pâle, ou fermé et bien visible
            const QRectF v = rectVerrou(r);
            p.setOpacity(r.piste.verrouillee ? 1 : 0.35);
            icones::icone(r.piste.verrouillee ? "cadenas" : "cadenas_ouvert", int(v.width())).paint(&p, v.toAlignedRect());
            p.setOpacity(1);
        }
        const QRectF b = rectBouton(r);
        const bool coupe = r.piste.video ? r.piste.masquee : r.piste.muette;
        const QIcon icone = icones::icone(r.piste.video ? "oeil" : "son", int(b.width()));
        p.setOpacity(coupe ? 0.35 : 0.9);
        icone.paint(&p, b.toAlignedRect());
        p.setOpacity(1);
        if (coupe) { // barré
            p.setPen(QPen(QColor(c.rouge), 1.8));
            p.drawLine(b.bottomLeft() + QPointF(2, -2), b.topRight() + QPointF(-2, 2));
        }
    }
    p.restore();

    // --- clips
    p.save();
    p.setClipRect(QRect(ENTETE, REGLE, width() - ENTETE - BARRE, height() - REGLE - BARRE));
    const QVector<int> groupe = groupeChoisi(); // les clips liés de tous les clips choisis
    auto dessinerClip = [&](const ClipPose &clip, bool fantome) {
        const QRectF r = rectClip(clip);
        if (r.isNull() || r.right() < ENTETE || r.left() > width())
            return;
        const bool choisi = clip.id && (clip.id == m_selection || m_autres.contains(clip.id));
        const bool lie = !choisi && clip.id && groupe.contains(clip.id);
        QColor teinte = clip.estTitre ? VIOLET : clip.estSon ? VERT : QColor(c.accent);
        if (clip.couleur > 0 && clip.couleur < couleursClips().size())
            teinte = couleursClips().at(clip.couleur).second;
        if (!clip.actif) // désactivé : grisé
            teinte = QColor(c.discret);
        QPainterPath forme;
        forme.addRoundedRect(r, 5, 5);
        if (fantome) {
            p.setPen(QPen(teinte, 1.5, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawPath(forme);
            return;
        }
        QColor remplissage(teinte);
        remplissage.setAlphaF(choisi ? (c.sombre ? 0.55f : 0.38f)
                                     : lie ? (c.sombre ? 0.42f : 0.28f) : (c.sombre ? 0.30f : 0.18f));
        p.fillPath(forme, remplissage);
        // vignettes du fichier sous la ligne du nom (vidéos et photos), si la piste est assez haute
        auto vignettes = [&](const ClipPose &clip, const QRectF &r) {
            if (clip.estSon || clip.estTitre || clip.chemin.isEmpty())
                return;
            const double haut = r.top() + p.fontMetrics().lineSpacing() + 5, bas = r.bottom() - 3;
            if (bas - haut >= 14) {
                const Vignettes::Bande b = Vignettes::instance().bande(clip.chemin, clip.estImage);
                if (b.valide()) {
                    p.save();
                    p.setClipPath(forme, Qt::IntersectClip);
                    p.setOpacity(0.9);
                    const double h = bas - haut;
                    const double l = h * b.largeur / std::max(1, b.image.height());
                    const double x0 = std::max<double>(r.left() + 1, ENTETE);
                    const double x1 = std::min<double>(r.right() - 1, width() - BARRE);
                    // une vignette par case, alignées sur le début du clip
                    double x = r.left() + 1 + std::floor((x0 - r.left() - 1) / l) * l;
                    for (; x < x1; x += l) {
                        const double s = clip.entree + (x + l / 2 - r.left()) / m_pixelsParImage;
                        const QImage v = b.a(clip.imageFichier(std::min<double>(s, clip.sortie)) / ips);
                        p.drawImage(QRectF(x, haut, l, h), v);
                    }
                    p.restore();
                }
            }
        };
        if (clip.fusionne()) { // élément fusionné : les vignettes de chacun de ses clips, et leurs limites
            p.save();
            p.setClipPath(forme, Qt::IntersectClip);
            for (const ClipPose &m : clip.morceaux) {
                const QRectF rm = rectClip(m);
                if (rm.right() < ENTETE || rm.left() > width())
                    continue;
                if (m.estTitre || clip.estSon) {
                    QColor t(m.estTitre ? VIOLET : VERT);
                    t.setAlphaF(0.22f);
                    p.fillRect(rm.adjusted(0, p.fontMetrics().lineSpacing() + 5, 0, -3), t);
                }
                p.save();
                p.setClipRect(rm, Qt::IntersectClip); // pas sur l'espace qui suit
                vignettes(m, rm);
                p.restore();
                QColor bord(teinte);
                bord.setAlphaF(0.7f);
                p.setPen(QPen(bord, 1, Qt::DashLine));
                for (double x : {rm.left(), rm.right()})
                    if (x > r.left() + 2 && x < r.right() - 2)
                        p.drawLine(QPointF(x, r.top() + p.fontMetrics().lineSpacing() + 5), QPointF(x, r.bottom() - 3));
            }
            p.restore();
        } else {
            vignettes(clip, r);
        }
        // fondus : rampe en diagonale dans le coin
        p.save();
        p.setClipPath(forme, Qt::IntersectClip);
        for (bool ouverture : {true, false}) {
            const int n = ouverture ? clip.ouverture.duree : clip.fermeture.duree;
            if (n <= 0)
                continue;
            const double d = std::min(r.width(), n * m_pixelsParImage);
            QPainterPath rampe;
            if (ouverture) {
                rampe.moveTo(r.left(), r.top());
                rampe.lineTo(r.left() + d, r.top());
                rampe.lineTo(r.left(), r.bottom());
            } else {
                rampe.moveTo(r.right(), r.top());
                rampe.lineTo(r.right() - d, r.top());
                rampe.lineTo(r.right(), r.bottom());
            }
            rampe.closeSubpath();
            const QString genre = ouverture ? clip.ouverture.genre : clip.fermeture.genre;
            QColor ombre = (genre == QLatin1String("blanc") || genre == QLatin1String("film")) && !clip.estSon
                               ? QColor(255, 255, 255, 90)
                                                                            : QColor(0, 0, 0, 90);
            if (genre == QLatin1String("transparent") && !clip.estSon)
                ombre = QColor(c.fond).darker(105);
            p.fillPath(rampe, ombre);
            p.setPen(QPen(teinte, 1));
            p.drawLine(ouverture ? QPointF(r.left(), r.bottom()) : QPointF(r.right(), r.bottom()),
                       ouverture ? QPointF(r.left() + d, r.top()) : QPointF(r.right() - d, r.top()));
        }
        p.restore();
        if (clip.estSon && (!clip.chemin.isEmpty() || clip.fusionne())) {
            ClipPose vol = clip;
            if (clip.id == m_idGeste && (m_geste == Geste::VolumeLigne || m_geste == Geste::VolumePoint)) {
                vol.volumeDb = m_volDb;
                vol.pointsVolume = m_volPoints;
            }
            p.save();
            p.setClipPath(forme, Qt::IntersectClip);
            const double x0 = std::max<double>(r.left(), ENTETE), x1 = std::min<double>(r.right(), width() - BARRE);
            auto formeOnde = [&](const ClipPose &clip, const ClipPose &vol, const QRectF &r, double x0, double x1) {
            // voix / musique séparées : la forme d'onde du son vraiment joué
            const QString separe = clip.separation.isEmpty() ? QString() : Separations::fichier(clip.refSon(), clip.separation);
            // canaux réglés : la forme d'onde de ce qui s'entend encore
            const ReglageCanaux &mix = clip.id && clip.id == m_idGeste && m_geste == Geste::CanalVolume ? m_mix : clip.mix;
            const QVector<QByteArray> canaux = separe.isEmpty() && !mix.neutre() ? Ondes::instance().picsCanaux(clip.refSon()) : QVector<QByteArray>();
            const QByteArray pics = canaux.isEmpty() ? Ondes::instance().pics(separe.isEmpty() ? clip.refSon() : separe) : canaux.first();
            QVector<double> gains;
            for (int k = 0; k < canaux.size(); ++k)
                gains << std::sqrt(mix.gain(k));
            if (!pics.isEmpty()) {
                // forme d'onde (crêtes), réduite ou grossie selon le volume du clip
                QColor onde(teinte);
                onde.setAlphaF(c.sombre ? 0.75f : 0.6f);
                p.setPen(QPen(onde, 1));
                const double milieu = r.center().y(), demi = r.height() / 2 - 3;
                const double parImage = Ondes::PAR_SECONDE / ips;
                for (double x = x0; x < x1; x += 1) {
                    const double s0 = clip.entree + (x - r.left()) / m_pixelsParImage;
                    const double s1 = s0 + 1 / m_pixelsParImage;
                    // images du fichier à vitesse normale (clip ralenti, accéléré ou à l'envers)
                    const double f0 = clip.imageFichier(s0), f1 = clip.imageFichier(s1);
                    const int i0 = std::clamp(int(std::min(f0, f1) * parImage), 0, int(pics.size()) - 1);
                    const int i1 = std::clamp(int(std::ceil(std::max(f0, f1) * parImage)), i0 + 1, int(pics.size()));
                    int crete = 0;
                    for (int i = i0; i < i1; ++i)
                        if (canaux.isEmpty())
                            crete = std::max(crete, int(quint8(pics[i])));
                        else
                            for (int k = 0; k < canaux.size(); ++k)
                                crete = std::max(crete, std::min(255, int(quint8(canaux[k][i]) * gains[k])));
                    const double db = vol.volumeA(int(s0));
                    const double gain = db <= Moteur::VOLUME_MIN + 0.01 ? 0 : std::pow(10.0, db / 20.0);
                    const double h = std::min(1.0, crete / 255.0 * std::sqrt(gain)) * demi;
                    if (h >= 0.5)
                        p.drawLine(QPointF(x, milieu - h), QPointF(x, milieu + h));
                }
            }
            };
            if (clip.fusionne()) {
                for (const ClipPose &m : clip.morceaux) {
                    const QRectF rm = rectClip(m);
                    if (!m.chemin.isEmpty())
                        formeOnde(m, m, rm, std::max(x0, rm.left()), std::min(x1, rm.right()));
                }
            } else {
                formeOnde(clip, vol, r, x0, x1);
            }
            // ligne du volume (jaune) et ses points
            const QColor jaune(0xF5, 0xC5, 0x42);
            QPolygonF ligne;
            for (double x = x0; x <= x1 + 2; x += 3) {
                const double xx = std::min(x, x1);
                ligne << QPointF(xx, yVolume(r, vol.volumeA(sourceA(clip, xx))));
            }
            p.setPen(QPen(jaune, choisi ? 1.6 : 1.1));
            p.drawPolyline(ligne);
            if (choisi) {
                p.setBrush(jaune);
                p.setPen(QPen(QColor(c.fond), 1));
                for (auto it = vol.pointsVolume.cbegin(); it != vol.pointsVolume.cend(); ++it)
                    if (it.key() >= clip.entree && it.key() <= clip.sortie)
                        p.drawEllipse(QPointF(xDeSource(clip, it.key()), yVolume(r, it.value())), 3.5, 3.5);
                p.setBrush(Qt::NoBrush);
            }
            p.restore();
        }
        p.setPen(QPen(teinte, choisi ? 2.2 : lie ? 1.6 : 1.2));
        p.drawPath(forme);
        if (r.width() > 24) {
            p.setPen(QColor(c.texte));
            const QRectF texte = r.adjusted(8 + (choisi ? 10 : 0), 3, -6 - (choisi ? 10 : 0), -3);
            QString nom = clip.nom;
            if (clip.estTitre && !clip.titre.texte.isEmpty())
                nom = QStringLiteral("T  ") + clip.titre.texte.section(QLatin1Char('\n'), 0, 0);
            if (!clip.effets.neutres())
                nom = QStringLiteral("fx · ") + nom;
            // vitesse, marche arrière, image figée : rappelés devant le nom
            if (clip.figee >= 0)
                nom = tr("Image figée") + QStringLiteral(" · ") + nom;
            else if (std::abs(clip.vitesse - 1) > 1e-6 || clip.inverse)
                nom = (clip.inverse ? QStringLiteral("◀ ") : QString())
                      + QLocale().toString(clip.vitesse * 100, 'g', 4) + QStringLiteral(" % · ") + nom;
            p.drawText(texte, Qt::AlignLeft | Qt::AlignTop,
                       p.fontMetrics().elidedText(nom, Qt::ElideRight, int(texte.width())));
            if (texte.height() > p.fontMetrics().lineSpacing() * 2) {
                p.setPen(QColor(c.discret));
                p.drawText(texte, Qt::AlignLeft | Qt::AlignBottom,
                           p.fontMetrics().elidedText(temps::code(clip.duree(), ips), Qt::ElideRight,
                                                      int(texte.width())));
            }
        }
        // 5.1, 7.1… : flèche qui montre ou cache les canaux, puis une ligne par canal
        if (const QRectF b = rectDeplier(clip); !b.isNull()) {
            const bool ouvert = m_depliees.contains(clip.piste);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, clip.mix.neutre() ? 130 : 175));
            p.drawRoundedRect(b, b.height() / 2, b.height() / 2);
            p.setBrush(Qt::NoBrush);
            p.setPen(clip.mix.neutre() ? QColor(Qt::white) : QColor(0xF5, 0xC5, 0x42)); // jaune : canaux réglés
            p.drawText(b.adjusted(8, 0, -16, 0), Qt::AlignLeft | Qt::AlignVCenter, pistesson::format(clip.nombreCanaux()));
            const QPointF q(b.right() - 11, b.center().y() + (ouvert ? 2 : -1.5));
            const double s = ouvert ? -3.5 : 3.5;
            p.drawPolyline(QPolygonF{q + QPointF(-4, 0), q + QPointF(0, s), q + QPointF(4, 0)});
        }
        const int nc = clip.nombreCanaux();
        if (nc > 2 && !rectCanal(clip, 0).ligne.isNull()) {
            const ReglageCanaux mix = clip.id == m_idGeste && m_geste == Geste::CanalVolume ? m_mix : clip.mix;
            const QStringList noms = pistesson::nomsCanaux(nc, true);
            const QVector<QByteArray> cretes = Ondes::instance().picsCanaux(clip.refSon());
            const double parImage = Ondes::PAR_SECONDE / ips;
            for (int k = 0; k < nc; ++k) {
                const Canal x = rectCanal(clip, k);
                const bool entendu = mix.entendu(k);
                QPainterPath fondCanal;
                fondCanal.addRoundedRect(x.ligne, 4, 4);
                QColor f(teinte);
                f.setAlphaF(entendu ? (c.sombre ? 0.20f : 0.12f) : 0.05f);
                p.fillPath(fondCanal, f);
                p.save();
                p.setClipPath(fondCanal, Qt::IntersectClip);
                // forme d'onde du canal, à droite de ses réglages
                const QRectF dernier = !x.db.isNull() ? x.db : !x.volume.isNull() ? x.volume : !x.nom.isNull() ? x.nom : !x.seul.isNull() ? x.seul : x.muet;
                const double g0 = std::max({x.ligne.left(), double(ENTETE), dernier.isNull() ? 0.0 : dernier.right() + 4});
                const double g1 = std::min<double>(x.ligne.right(), width() - BARRE);
                if (k < cretes.size() && !cretes[k].isEmpty()) {
                    const QByteArray &pics = cretes[k];
                    QColor onde(entendu ? teinte : QColor(c.discret));
                    onde.setAlphaF(entendu ? (c.sombre ? 0.8f : 0.7f) : 0.3f);
                    p.setPen(QPen(onde, 1));
                    const double gain = std::sqrt(std::pow(10.0, mix.volume(k) / 20.0)), demi = x.ligne.height() / 2 - 1;
                    for (double px = std::ceil(g0); px < g1; px += 1) {
                        const double s0 = clip.entree + (px - x.ligne.left()) / m_pixelsParImage;
                        const double f0 = clip.imageFichier(s0), f1 = clip.imageFichier(s0 + 1 / m_pixelsParImage);
                        const int i0 = std::clamp(int(std::min(f0, f1) * parImage), 0, int(pics.size()) - 1);
                        const int i1 = std::clamp(int(std::ceil(std::max(f0, f1) * parImage)), i0 + 1, int(pics.size()));
                        int crete = 0;
                        for (int i = i0; i < i1; ++i)
                            crete = std::max(crete, int(quint8(pics[i])));
                        const double h = std::min(1.0, crete / 255.0 * gain) * demi;
                        if (h >= 0.5)
                            p.drawLine(QPointF(px, x.ligne.center().y() - h), QPointF(px, x.ligne.center().y() + h));
                    }
                }
                p.restore();
                // couper, écouter seul
                if (!x.muet.isNull()) {
                    const bool coupe = mix.muets >> k & 1;
                    p.setOpacity(coupe ? 0.45 : 0.9);
                    icones::icone("son", int(x.muet.width())).paint(&p, x.muet.toAlignedRect());
                    p.setOpacity(1);
                    if (coupe) {
                        p.setPen(QPen(QColor(c.rouge), 1.8));
                        p.drawLine(x.muet.bottomLeft() + QPointF(2, -2), x.muet.topRight() + QPointF(-2, 2));
                    }
                }
                if (!x.seul.isNull()) {
                    const bool seul = mix.seuls >> k & 1;
                    p.setPen(QPen(seul ? QColor(0xF5, 0xC5, 0x42) : QColor(c.discret), 1));
                    p.setBrush(seul ? QBrush(QColor(0xF5, 0xC5, 0x42)) : QBrush(Qt::NoBrush));
                    p.drawRoundedRect(x.seul.adjusted(1, 1, -1, -1), 4, 4);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(seul ? QColor(Qt::black) : QColor(c.texte));
                    p.drawText(x.seul, Qt::AlignCenter, QStringLiteral("S"));
                }
                if (!x.nom.isNull()) {
                    p.setPen(entendu ? QColor(c.texte) : QColor(c.discret));
                    p.drawText(x.nom, Qt::AlignLeft | Qt::AlignVCenter, noms.value(k));
                }
                if (!x.volume.isNull()) {
                    const double db = mix.volume(k), y = x.volume.center().y();
                    const double part = db >= 0 ? 0.75 + db / 48 : 0.75 * (1 - std::pow(-db / 60, 1 / 1.6));
                    const double px = x.volume.left() + part * x.volume.width();
                    p.setPen(QPen(QColor(c.bordure), 3, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(QPointF(x.volume.left(), y), QPointF(x.volume.right(), y));
                    p.setPen(QPen(entendu ? teinte : QColor(c.discret), 3, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(QPointF(x.volume.left(), y), QPointF(px, y));
                    p.setPen(QPen(QColor(c.fond), 1));
                    p.setBrush(entendu ? teinte : QColor(c.discret));
                    p.drawEllipse(QPointF(px, y), 5, 5);
                    p.setBrush(Qt::NoBrush);
                }
                if (!x.db.isNull()) {
                    p.setPen(QColor(c.discret));
                    p.drawText(x.db, Qt::AlignLeft | Qt::AlignVCenter,
                               mix.volume(k) <= Moteur::VOLUME_MIN + 0.01 ? tr("muet") : tr("%1 dB").arg(QLocale().toString(mix.volume(k), 'f', 1)));
                }
            }
        }
        // images clés des effets : petits losanges en bas du clip
        if (!clip.effets.cles.isEmpty() && r.width() > 8) {
            QSet<int> vues;
            for (const Cles &l : clip.effets.cles)
                for (auto it = l.cbegin(); it != l.cend(); ++it)
                    if (it.key() >= clip.entree && it.key() <= clip.sortie)
                        vues.insert(it.key());
            p.save();
            p.setClipPath(forme, Qt::IntersectClip);
            p.setPen(QPen(QColor(c.fond), 1));
            p.setBrush(QColor(255, 210, 74));
            for (int k : std::as_const(vues)) {
                const QPointF q(xDeSource(clip, k), r.bottom() - 6);
                p.drawPolygon(QPolygonF{q + QPointF(0, -4.5), q + QPointF(4.5, 0), q + QPointF(0, 4.5), q + QPointF(-4.5, 0)});
            }
            p.restore();
        }
        // poignées de fondu sur le clip choisi
        if (choisi && r.width() >= 30)
            for (bool ouverture : {true, false}) {
                const QPointF q = poigneeFondu(clip, ouverture);
                p.setPen(QPen(QColor(c.fond), 1.5));
                p.setBrush(teinte);
                p.drawEllipse(q, RAYON, RAYON);
                p.setBrush(Qt::NoBrush);
            }
    };

    const QVector<int> deplaces = m_geste == Geste::Deplacer && m_bouge && m_apercu >= 0 ? groupeDeplace(m_idGeste)
                                  : m_geste == Geste::Suite && m_bouge && m_glisse != 0 ? m_suite
                                                                                          : QVector<int>();
    const QVector<int> glisses = m_geste == Geste::Contenu && m_bouge ? lies(m_idGeste) : QVector<int>();
    for (const ClipPose &clip : std::as_const(m_clips)) {
        ClipPose montre = clip;
        if (deplaces.contains(clip.id) && !m_copie) {
            dessinerClip(clip, true); // place d'origine en pointillé
            continue;
        }
        if (glisses.contains(clip.id)) { // un autre passage du fichier, à la même place
            montre.entree += m_glisse;
            montre.sortie += m_glisse;
        }
        if (m_geste == Geste::Coupe && m_bouge && m_apercu >= 0 && (clip.id == m_idGeste || clip.id == m_idCoupe2)) {
            if (clip.id == m_idGeste) {
                montre.sortie = clip.entree + (m_apercu - clip.debut) - 1;
            } else {
                montre.entree += m_apercu - clip.debut;
                montre.debut = m_apercu;
            }
        }
        if (clip.id == m_idGeste && m_bouge && m_apercu >= 0) {
            if (m_geste == Geste::RognerGauche || m_geste == Geste::RognerDecalerG) {
                montre.entree += m_apercu - clip.debut;
                montre.debut = m_apercu;
            } else if (m_geste == Geste::RognerDroite || m_geste == Geste::RognerDecalerD) {
                montre.sortie = clip.entree + (m_apercu - clip.debut) - 1;
            } else if (m_geste == Geste::FonduOuverture) {
                montre.ouverture.duree = m_apercu;
            } else if (m_geste == Geste::FonduFermeture) {
                montre.fermeture.duree = m_apercu;
            }
        }
        dessinerClip(montre, false);
    }

    // pistes verrouillées : hachures par-dessus leurs clips
    for (const Rangee &r : std::as_const(m_rangees)) {
        if (!r.piste.verrouillee)
            continue;
        const QRectF zone(ENTETE, r.haut, width() - ENTETE, r.hauteur);
        p.save();
        p.setClipRect(zone.intersected(QRectF(ENTETE, REGLE, width() - ENTETE - BARRE, height() - REGLE - BARRE)));
        QColor h(c.texte);
        h.setAlphaF(0.10f);
        p.setPen(QPen(h, 1.5));
        for (double x = zone.left() - zone.height(); x < zone.right(); x += 9)
            p.drawLine(QPointF(x, zone.bottom()), QPointF(x + zone.height(), zone.top()));
        p.restore();
    }
    // rasoir : trait de la coupe sous la souris
    if (m_outil == Outil::Rasoir && m_survolX >= 0 && m_survolClip)
        for (int id : lies(m_survolClip))
            if (const ClipPose *sc = clip(id)) {
                const QRectF r = rectClip(*sc);
                p.setPen(QPen(QColor(c.rouge), 2));
                p.drawLine(QPointF(m_survolX, r.top() - 2), QPointF(m_survolX, r.bottom() + 2));
            }

    // --- transitions : bande arrondie à cheval sur la jonction
    for (const auto &t0 : std::as_const(m_transitions)) {
        TransitionPose t = t0;
        if (m_geste == Geste::TransitionBord && m_bouge && m_apercu > 0
            && (t.id == m_idGeste || (t.lien && t.lien == m_idGeste))) {
            // aperçu de la nouvelle durée (centrée sur la coupe)
            t.dureeEffective = m_apercu;
            t.debut = t.coupe - m_apercu / 2;
        }
        const QRectF r = rectTransition(t);
        if (r.isNull() || r.right() < ENTETE || r.left() > width())
            continue;
        const bool choisie = t.id == m_transitionChoisie || (m_transitionChoisie && t.lien == m_transitionChoisie);
        const bool impossible = t.dureeEffective <= 0;
        QPainterPath forme;
        forme.addRoundedRect(r, 4, 4);
        QColor fond = impossible ? QColor(c.rouge) : QColor(c.panneau);
        fond.setAlphaF(0.92f);
        p.fillPath(forme, fond);
        const QColor teinte = t.son ? VERT : QColor(c.accent);
        if (!impossible && r.width() > 14) { // hachures
            p.save();
            p.setClipPath(forme, Qt::IntersectClip);
            QColor h(teinte);
            h.setAlphaF(0.35f);
            p.setPen(QPen(h, 1.2));
            for (double x = r.left() - r.height(); x < r.right(); x += 7)
                p.drawLine(QPointF(x, r.bottom()), QPointF(x + r.height(), r.top()));
            p.restore();
        }
        p.setPen(QPen(impossible ? QColor(c.rouge) : teinte, choisie ? 2.2 : 1.2));
        p.drawPath(forme);
        // poignées des bords (glisser : durée)
        if (!impossible && r.width() > 16) {
            p.setPen(Qt::NoPen);
            p.setBrush(teinte);
            const double hp = r.height() * 0.6;
            for (double x : {r.left() + 2.5, r.right() - 5.5})
                p.drawRoundedRect(QRectF(x, r.center().y() - hp / 2, 3, hp), 1.5, 1.5);
            p.setBrush(Qt::NoBrush);
        }
        // trait de la jonction
        p.setPen(QPen(QColor(c.texte), 1, Qt::DotLine));
        p.drawLine(QPointF(xDe(t.coupe), r.top() - 3), QPointF(xDe(t.coupe), r.bottom() + 3));
        if (r.width() > 60 && !t.son) {
            p.setPen(QColor(c.texte));
            QFont f = font();
            f.setPointSizeF(f.pointSizeF() * 0.8);
            p.setFont(f);
            p.drawText(r.adjusted(4, 0, -4, 0), Qt::AlignCenter,
                       p.fontMetrics().elidedText(transitions::nom(t.genre), Qt::ElideRight, int(r.width() - 8)));
            p.setFont(font());
        }
    }

    // × de la transition choisie : un clic la retire
    if (m_transitionChoisie)
        for (const auto &t : std::as_const(m_transitions))
            if (t.id == m_transitionChoisie) {
                const QRectF x = croixTransition(rectTransition(t));
                if (x.right() < ENTETE)
                    break;
                p.setRenderHint(QPainter::Antialiasing);
                p.setPen(QPen(QColor(c.fond), 1.5));
                p.setBrush(QColor(c.rouge));
                p.drawEllipse(x);
                const double m = x.width() * 0.3;
                p.setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(x.left() + m, x.top() + m), QPointF(x.right() - m, x.bottom() - m));
                p.drawLine(QPointF(x.right() - m, x.top() + m), QPointF(x.left() + m, x.bottom() - m));
                p.setBrush(Qt::NoBrush);
                break;
            }
    // clips déplacés : par-dessus le reste, à leur nouvelle place
    if (m_geste == Geste::Suite)
        for (int id : deplaces)
            if (const ClipPose *s = clip(id)) {
                ClipPose montre = *s;
                montre.debut += m_glisse;
                dessinerClip(montre, false);
            }
    if (!deplaces.isEmpty() && m_geste == Geste::Deplacer)
        if (const ClipPose *c0 = clip(m_idGeste)) {
            const int delta = m_apercu - c0->debut;
            const int decalage = rang(m_pisteApercu) - rang(c0->piste);
            for (int id : deplaces) {
                ClipPose montre = *clip(id);
                montre.debut = std::max(0, montre.debut + delta);
                montre.piste = id == m_idGeste ? m_pisteApercu : decalee(montre.piste, decalage);
                dessinerClip(montre, false);
            }
        }
    // média glissé depuis MÉDIAS : sa place future
    if (m_depot.debut >= 0) {
        auto fantome = [&](int piste, bool son) {
            ClipPose g;
            g.piste = piste;
            g.debut = m_depot.debut;
            g.entree = 0;
            g.sortie = m_depot.duree - 1;
            g.estSon = son;
            g.nom = m_depot.chemin.section(QLatin1Char('/'), -1);
            if (m_depot.fichiers.size() > 1)
                g.nom += QStringLiteral("  + %1").arg(m_depot.fichiers.size() - 1);
            dessinerClip(g, false);
        };
        if (m_depot.video)
            fantome(pisteMemeGenre(m_depot.piste, true), false);
        if (m_depot.son)
            fantome(pisteMemeGenre(m_depot.piste, false), true);
    }
    // clip visé par un dépôt d'effet
    if (m_clipVise)
        if (const ClipPose *cv = clip(m_clipVise)) {
            p.setPen(QPen(QColor(c.accent), 3));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(rectClip(*cv).adjusted(1, 1, -1, -1), 5, 5);
        }
    // coupe visée par un dépôt de transition
    if (m_coupeVisee >= 0 && m_pisteVisee)
        if (const Rangee *rv = rangee(m_pisteVisee)) {
            const double x = xDe(m_coupeVisee);
            p.setPen(QPen(QColor(c.accent), 3));
            p.drawLine(QPointF(x, rv->haut), QPointF(x, rv->haut + rv->hauteur));
        }
    // marqueurs : trait léger à travers les pistes
    for (const Marqueur &m : std::as_const(m_marqueurs)) {
        const int pos = m_geste == Geste::Marqueur && m.position == m_idGeste && m_apercu >= 0 ? m_apercu : m.position;
        QColor couleur = Moteur::couleurMarqueur(m.couleur);
        couleur.setAlphaF(0.45f);
        p.setPen(QPen(couleur, 1, Qt::DashLine));
        const double x = xDe(pos);
        p.drawLine(QPointF(x, REGLE), QPointF(x, height() - BARRE - 2));
    }
    // repère magnétique atteint
    if (m_repere >= 0 && (m_bouge || m_depot.debut >= 0)) {
        p.setPen(QPen(QColor(c.texte), 1, Qt::DashLine));
        const double x = xDe(m_repere);
        p.drawLine(QPointF(x, REGLE), QPointF(x, height() - BARRE - 2));
    }
    p.restore();

    // --- règle : un repère tous les « pas » choisis selon le zoom
    p.save();
    p.fillRect(QRectF(0, 0, width(), REGLE), QColor(c.fond));
    p.setClipRect(QRect(ENTETE, 0, width() - ENTETE - BARRE, REGLE + 2));
    // pas possibles : quelques images, puis des secondes entières (repères toujours « ronds »)
    const int parSeconde = std::max(1, int(std::lround(ips)));
    QVector<int> pas = {1, 2, 5, 10};
    for (int s : {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600})
        pas << s * parSeconde;
    QFont petite = font();
    petite.setPointSizeF(petite.pointSizeF() * 0.8);
    // le temps est centré sur son repère : assez de place entre deux repères pour l'écrire en entier
    const double ecartMin = std::max(90, QFontMetrics(petite).horizontalAdvance(QStringLiteral("00:00:00:00")) + 28);
    int pasImages = pas.last();
    for (int n : std::as_const(pas))
        if (n < parSeconde || n % parSeconde == 0)
            if (n * m_pixelsParImage >= ecartMin) {
                pasImages = n;
                break;
            }
    const int premier = std::max(0, imageA(ENTETE) - pasImages) / pasImages * pasImages;
    p.setFont(petite);
    // petits repères réguliers : autant que possible, au moins 7 pixels d'écart
    int sous = 1;
    for (int n : {20, 15, 10, 8, 5, 4, 2})
        if (pasImages * m_pixelsParImage / n >= 7) {
            sous = n;
            break;
        }
    for (int image = premier; xDe(image) < width(); image += pasImages) {
        const double x = std::round(xDe(image)) + 0.5;
        // grand repère en bas de la règle, le temps centré juste au-dessus
        p.setPen(QPen(QColor(c.discret), 1));
        p.drawLine(QPointF(x, REGLE - 8), QPointF(x, REGLE));
        p.setPen(QColor(c.bordure).lighter(c.sombre ? 170 : 100));
        for (int k = 1; k < sous; ++k) { // petits repères réguliers
            const double xk = std::round(xDe(image) + k * pasImages * m_pixelsParImage / sous) + 0.5;
            p.drawLine(QPointF(xk, REGLE - 4), QPointF(xk, REGLE));
        }
        p.setPen(QColor(c.discret));
        const QString texte = temps::code(image, ips);
        const double l = p.fontMetrics().horizontalAdvance(texte);
        p.drawText(QPointF(x - l / 2, REGLE - 11), texte);
    }
    // aperçu calculé : trait vert sous la règle (prêt), orange (passage chargé pas encore calculé)
    {
        const int lm = m_moteur->longueurMorceau();
        for (int k = 0; k < m_apercuPrets.size(); ++k) {
            const bool pret = m_apercuPrets[k], charge = m_apercuCharges.value(k);
            if (!pret && !charge)
                continue;
            const double x0 = xDe(k * lm), x1 = xDe((k + 1) * lm);
            if (x1 < ENTETE || x0 > width())
                continue;
            p.fillRect(QRectF(x0, REGLE - 3, x1 - x0, 3), pret ? QColor(0x3d, 0xc4, 0x6a) : QColor(0xf5, 0x9e, 0x0b));
        }
    }
    // marqueurs : drapeau de couleur et nom
    for (int i = 0; i < m_marqueurs.size(); ++i) {
        const Marqueur &m = m_marqueurs[i];
        const int pos = m_geste == Geste::Marqueur && m.position == m_idGeste && m_apercu >= 0 ? m_apercu : m.position;
        const double x = xDe(pos);
        if (x < ENTETE - 8 || x > width() - BARRE + 8)
            continue;
        QPainterPath drapeau;
        drapeau.moveTo(x - 5, 3);
        drapeau.lineTo(x + 5, 3);
        drapeau.lineTo(x + 5, REGLE - 9);
        drapeau.lineTo(x, REGLE - 3);
        drapeau.lineTo(x - 5, REGLE - 9);
        drapeau.closeSubpath();
        p.fillPath(drapeau, Moteur::couleurMarqueur(m.couleur));
        p.setPen(QPen(QColor(c.fond), 1));
        p.drawPath(drapeau);
        if (!m.nom.isEmpty()) {
            // le nom, jusqu'au marqueur suivant
            const double fin = i + 1 < m_marqueurs.size() ? xDe(m_marqueurs[i + 1].position) - 8 : width() - BARRE;
            const QRectF zone(x + 8, 0, std::max(0.0, fin - x - 8), REGLE - 12);
            if (zone.width() > 20) {
                QRectF fondNom = p.fontMetrics().boundingRect(zone.toRect(), Qt::AlignLeft | Qt::AlignVCenter,
                    p.fontMetrics().elidedText(m.nom, Qt::ElideRight, int(zone.width())));
                p.fillRect(fondNom.adjusted(-2, 0, 2, 0), QColor(c.fond));
                p.setPen(QColor(c.texte));
                p.drawText(zone, Qt::AlignLeft | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(m.nom, Qt::ElideRight, int(zone.width())));
            }
        }
    }
    p.restore();

    // --- tête de lecture
    const double x = xDe(m_tete);
    if (x >= ENTETE - 1 && x <= width() - BARRE) {
        p.setPen(QPen(QColor(c.accent), 2));
        p.drawLine(QPointF(x, REGLE - 2), QPointF(x, height() - BARRE - 2));
        QPainterPath poignee;
        poignee.moveTo(x - 6, 2);
        poignee.lineTo(x + 6, 2);
        poignee.lineTo(x + 6, REGLE - 10);
        poignee.lineTo(x, REGLE - 3);
        poignee.lineTo(x - 6, REGLE - 10);
        poignee.closeSubpath();
        p.fillPath(poignee, QColor(c.accent));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Souris

void LigneTemps::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const Touche t = toucheA(e->position());
    m_appui = e->position();
    m_bouge = false;
    m_apercu = -1;
    m_pisteApercu = 0;
    m_repere = -1;
    m_geste = t.geste;
    m_idGeste = t.id;
    m_glisse = 0;
    if (const int pc = pisteA(e->position().y()); pc && e->position().y() >= REGLE && pc != m_pisteChoisie) {
        m_pisteChoisie = pc; // la piste cliquée devient la piste choisie (étiquette en couleur d'accent)
        update();
    }
    if (t.geste == Geste::VerrouPiste) {
        m_moteur->verrouillerPiste(t.id, !m_moteur->pisteVerrouillee(t.id));
        m_geste = Geste::Aucun;
        return;
    }
    if (t.geste == Geste::Deplier) {
        m_geste = Geste::Aucun;
        if (const ClipPose *c = clip(t.id))
            deplierCanaux(c->piste, !m_depliees.contains(c->piste));
        return;
    }
    if (t.geste == Geste::CanalMuet || t.geste == Geste::CanalSeul || t.geste == Geste::CanalVolume || t.geste == Geste::CanalLigne) {
        m_geste = Geste::Aucun;
        choisir(t.id);
        if (t.geste == Geste::CanalLigne)
            return;
        if (m_moteur->clipVerrouille(t.id)) {
            emit message(tr("Piste verrouillée : cliquez sur son cadenas pour pouvoir modifier ce clip."));
            return;
        }
        m_mix = m_moteur->clip(t.id).mix;
        if (t.geste == Geste::CanalVolume) { // suivi par la souris
            m_geste = t.geste;
            m_idGeste = t.id;
            m_pointGeste = t.point;
            m_mix.db.resize(std::max<qsizetype>(m_mix.db.size(), t.point + 1));
            return;
        }
        (t.geste == Geste::CanalMuet ? m_mix.muets : m_mix.seuls) ^= 1u << t.point;
        m_moteur->reglerMix(t.id, m_mix);
        return;
    }
    const ClipPose *sous = estSurClip(t.geste) ? clip(t.id) : nullptr;
    const bool surPistes = e->position().y() >= REGLE && e->position().x() >= ENTETE;
    // Ctrl + clic ou Maj + clic sur un clip (outil Sélection) : l'ajouter à la sélection, ou l'en retirer
    // (partout sur le clip, bords et poignées compris ; Ctrl + clic sur la ligne de volume d'un seul clip choisi : un point)
    const bool ajout = e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier);
    const bool surVolume = t.geste == Geste::VolumeLigne || t.geste == Geste::VolumePoint;
    if (m_outil == Outil::Selection && sous && ajout
        && (!surVolume || !m_autres.isEmpty() || (e->modifiers() & Qt::ShiftModifier))) {
        m_geste = Geste::Aucun;
        QVector<int> choisis = selectionMultiple();
        if (groupeChoisi().contains(t.id)) { // lui, ou un clip lié à lui
            choisis.removeAll(t.id);
            for (int x : lies(t.id))
                choisis.removeAll(x);
        } else {
            choisis << t.id;
        }
        const int principal = choisis.isEmpty() ? 0 : choisis.contains(m_selection) ? m_selection : choisis.first();
        choisis.removeAll(principal);
        m_autres.clear();
        if (principal != m_selection) {
            m_selection = principal;
            emit selectionChangee(principal);
        }
        m_autres = choisis;
        emit message(m_autres.isEmpty() ? QString()
                                        : tr("%n clip(s) choisi(s) : Suppr pour les supprimer, glisser l'un d'eux pour "
                                             "les déplacer ensemble.",
                                             nullptr, int(selectionMultiple().size())));
        update();
        return;
    }
    if (sous && m_moteur->clipVerrouille(t.id) && t.geste != Geste::Deplacer) {
        // piste verrouillée : on peut choisir le clip (et lire ses réglages), rien changer
        choisir(t.id);
        m_geste = Geste::Aucun;
        emit message(tr("Piste verrouillée : cliquez sur son cadenas pour pouvoir modifier ce clip."));
        return;
    }
    if (m_outil != Outil::Selection && (sous || (surPistes && t.geste == Geste::Tete))) {
        const int image = imageA(e->position().x());
        const bool maj = e->modifiers() & Qt::ShiftModifier;
        switch (m_outil) {
        case Outil::Rasoir:
            if (sous) {
                m_geste = Geste::Aucun;
                choisir(t.id);
                m_moteur->couperA(aimanter(image, {}, nullptr), maj ? 0 : t.id); // Maj : toutes les pistes
                return;
            }
            break;
        case Outil::Decaler:
            if (t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite) {
                m_geste = t.geste == Geste::RognerGauche ? Geste::RognerDecalerG : Geste::RognerDecalerD;
                choisir(t.id);
                return;
            }
            break;
        case Outil::Coupe:
            if (t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite) {
                const bool droite = t.geste == Geste::RognerDroite;
                for (const ClipPose &x : std::as_const(m_clips))
                    if (x.piste == sous->piste && x.id != sous->id
                        && (droite ? x.debut == sous->fin() : x.fin() == sous->debut)) {
                        m_geste = Geste::Coupe;
                        m_idGeste = droite ? sous->id : x.id;
                        m_idCoupe2 = droite ? x.id : sous->id;
                        choisir(t.id);
                        return;
                    }
            }
            break;
        case Outil::Contenu:
            if (sous && !sous->estTitre && !sous->estImage && sous->figee < 0) {
                m_geste = Geste::Contenu;
                m_decalage = image;
                choisir(t.id);
                return;
            }
            break;
        case Outil::Suite: {
            const int depuis = sous ? sous->debut : image;
            m_suite = m_moteur->clipsDepuis(depuis, maj ? pisteA(e->position().y()) : 0);
            if (m_suite.isEmpty()) {
                m_geste = Geste::Aucun;
                return;
            }
            m_geste = Geste::Suite;
            m_decalage = image;
            update();
            return;
        }
        case Outil::Texte:
            m_geste = Geste::Aucun;
            emit titreDemande(image);
            return;
        default:
            break;
        }
    }
    switch (t.geste) {
    case Geste::Aucun:
        return;
    case Geste::BoutonPiste: { // œil / son : masquer ou couper la piste
        const PisteInfo p = m_moteur->piste(t.id);
        m_moteur->reglerPiste(p.id, p.video ? !p.masquee : p.masquee, p.video ? p.muette : !p.muette);
        m_geste = Geste::Aucun;
        return;
    }
    case Geste::Marqueur:
        m_moteur->avancer(0); // met en pause si besoin
        return;
    case Geste::Tete:
        choisir(0);
        choisirTransition(0);
        m_moteur->avancer(0); // met en pause si besoin
        m_tete = imageA(e->position().x());
        m_moteur->allerA(m_tete);
        update();
        return;
    case Geste::Transition:
        choisirTransition(t.id);
        m_geste = Geste::Aucun;
        return;
    case Geste::TransitionCroix:
        m_geste = Geste::Aucun;
        choisirTransition(0);
        m_moteur->supprimerTransition(t.id);
        update();
        return;
    case Geste::TransitionBord:
        choisirTransition(t.id);
        return;
    case Geste::VolumeLigne:
    case Geste::VolumePoint: {
        const ClipPose *c = clip(t.id);
        if (!c)
            return;
        m_volDb = m_volDepartDb = c->volumeDb;
        m_volPoints = m_volDepartPoints = c->pointsVolume;
        m_volDepartY = e->position().y();
        m_pointGeste = t.point;
        if (t.geste == Geste::VolumeLigne && (e->modifiers() & Qt::ControlModifier)) {
            // Ctrl + clic : nouveau point sur la ligne, qu'on peut tout de suite glisser
            const int s = sourceA(*c, e->position().x());
            m_volPoints.insert(s, c->volumeA(s));
            if (c->pointsVolume.isEmpty()) // premier point : le volume constant devient deux points aux bords
                for (int bord : {c->entree, c->sortie})
                    if (bord != s)
                        m_volPoints.insert(bord, c->volumeDb);
            m_volDepartPoints = m_volPoints;
            m_pointGeste = s;
            m_geste = Geste::VolumePoint;
            m_bouge = true;
        }
        update();
        return;
    }
    default:
        break;
    }
    choisir(t.id);
    if (const ClipPose *c = clip(t.id))
        m_decalage = imageA(e->position().x()) - c->debut;
}

void LigneTemps::mouseMoveEvent(QMouseEvent *e)
{
    m_sourisX = e->position().x() >= ENTETE ? e->position().x() : -1;
    if (!(e->buttons() & Qt::LeftButton)) {
        // survol : curseur selon ce qui est sous la souris
        const Touche t = toucheA(e->position());
        setCursor(t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite
                          || t.geste == Geste::FonduOuverture || t.geste == Geste::FonduFermeture
                          || t.geste == Geste::TransitionBord
                      ? Qt::SizeHorCursor
                  : t.geste == Geste::Deplacer                                    ? Qt::OpenHandCursor
                  : t.geste == Geste::Transition || t.geste == Geste::BoutonPiste
                          || t.geste == Geste::Deplier || t.geste == Geste::CanalMuet || t.geste == Geste::CanalSeul
                          || t.geste == Geste::TransitionCroix                    ? Qt::PointingHandCursor
                  : t.geste == Geste::CanalVolume                                 ? Qt::SizeHorCursor
                  : t.geste == Geste::VolumeLigne                                 ? Qt::SizeVerCursor
                  : t.geste == Geste::VolumePoint                                 ? Qt::SizeAllCursor
                                                                                  : Qt::ArrowCursor);
        QString aide;
        if (t.geste == Geste::FonduOuverture)
            aide = tr("Fondu d'ouverture : glisser pour régler sa durée");
        else if (t.geste == Geste::FonduFermeture)
            aide = tr("Fondu de fermeture : glisser pour régler sa durée");
        else if (t.geste == Geste::TransitionBord)
            aide = tr("Glisser pour changer la durée de la transition");
        else if (t.geste == Geste::TransitionCroix)
            aide = tr("Retirer la transition");
        else if (t.geste == Geste::Transition)
            aide = tr("Transition : cliquer pour la choisir (× ou Suppr pour la retirer) ; tirer un bord pour sa durée");
        else if (t.geste == Geste::VolumeLigne)
            aide = tr("Volume : glisser pour monter ou baisser ; Ctrl + clic pour ajouter un point");
        else if (t.geste == Geste::Deplier) {
            const ClipPose *c = clip(t.id);
            aide = c && m_depliees.contains(c->piste) ? tr("Replier les canaux") : tr("Développer : une ligne par canal, avec son volume");
        } else if (t.geste == Geste::CanalMuet)
            aide = tr("Couper ou remettre ce canal");
        else if (t.geste == Geste::CanalSeul)
            aide = tr("Écouter seul : les autres canaux se taisent, à l'exportation aussi");
        else if (t.geste == Geste::CanalVolume)
            aide = tr("Volume de ce canal : glisser ; double-clic pour revenir à 0 dB");
        else if (t.geste == Geste::VolumePoint)
            aide = tr("Point de volume : glisser pour le déplacer ; clic droit pour le retirer");
        else if (t.geste == Geste::BoutonPiste)
            aide = m_moteur->piste(t.id).video ? tr("Afficher / masquer la piste") : tr("Couper / remettre le son");
        else if (t.geste == Geste::VerrouPiste)
            aide = m_moteur->pisteVerrouillee(t.id) ? tr("Piste verrouillée : cliquer pour pouvoir la modifier")
                                                    : tr("Verrouiller la piste (ses clips ne peuvent plus être modifiés)");
        else if (e->position().x() < ENTETE && pisteA(e->position().y()))
            aide = tr("Clic droit : ajouter ou supprimer des pistes");
        // outil choisi
        const ClipPose *sous = estSurClip(t.geste) ? clip(t.id) : nullptr;
        const bool surPistes = e->position().y() >= REGLE && e->position().x() >= ENTETE && t.geste != Geste::Aucun;
        const int ancien = m_survolClip;
        m_survolClip = 0;
        if (sous && m_moteur->clipVerrouille(sous->id)) {
            if (t.geste != Geste::Deplacer)
                setCursor(Qt::ForbiddenCursor);
        } else if (m_outil == Outil::Rasoir && sous) {
            setCursor(Qt::CrossCursor);
            m_survolClip = sous->id;
            m_survolX = xDe(aimanter(imageA(e->position().x()), {}, nullptr));
            aide = tr("Clic : couper ici ; Maj + clic : couper toutes les pistes");
            update();
        } else if (m_outil == Outil::Decaler && sous) {
            if (t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite)
                aide = tr("Glisser : rogner, la suite de la piste avance ou recule (pas de trou)");
        } else if (m_outil == Outil::Coupe && sous) {
            if (t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite) {
                setCursor(Qt::SplitHCursor);
                aide = tr("Glisser : déplacer la coupe (un clip s'allonge, l'autre raccourcit)");
            }
        } else if (m_outil == Outil::Contenu && sous) {
            setCursor(Qt::SizeHorCursor);
            aide = tr("Glisser : voir un autre passage du fichier, le clip ne bouge pas");
        } else if (m_outil == Outil::Suite && surPistes) {
            setCursor(Qt::SizeHorCursor);
            aide = tr("Glisser : déplacer tout ce qui suit ; Maj : seulement cette piste");
        } else if (m_outil == Outil::Texte && surPistes) {
            setCursor(Qt::IBeamCursor);
            aide = tr("Clic : ajouter un titre ici");
        }
        if (ancien && !m_survolClip)
            update();
        setToolTip(aide);
        return;
    }
    if (std::abs(e->position().x() - m_appui.x()) >= 3 || std::abs(e->position().y() - m_appui.y()) >= 6)
        m_bouge = true;
    const int image = imageA(e->position().x());
    const ClipPose *c = clip(m_idGeste);
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    switch (m_geste) {
    case Geste::Tete:
        m_tete = image;
        m_moteur->allerA(m_tete); // on « frotte » la tête de lecture
        update();
        break;
    case Geste::Marqueur:
        if (m_bouge) {
            m_apercu = aimanter(std::max(0, image), {}, &m_repere);
            setCursor(Qt::SizeHorCursor);
            update();
        }
        break;
    case Geste::Deplacer:
        if (m_bouge && c) {
            m_copie = e->modifiers() & Qt::AltModifier; // Alt : copie (l'original reste à sa place)
            setCursor(m_copie ? Qt::DragCopyCursor : Qt::ClosedHandCursor);
            const QVector<int> groupe = groupeDeplace(c->id);
            int debut = std::max(0, image - m_decalage);
            // l'un ou l'autre bord du clip s'aimante
            int repDebut = -1, repFin = -1;
            const int aDebut = aimanter(debut, groupe, &repDebut);
            const int aFin = aimanter(debut + c->duree(), groupe, &repFin);
            if (repDebut >= 0 && (repFin < 0 || std::abs(aDebut - debut) <= std::abs(aFin - debut - c->duree()))) {
                debut = aDebut;
                m_repere = repDebut;
            } else if (repFin >= 0) {
                debut = aFin - c->duree();
                m_repere = repFin;
            } else {
                m_repere = -1;
            }
            m_apercu = std::max(0, debut);
            // autre piste du même genre (image -> piste vidéo, son -> piste audio)
            const int piste = pisteA(e->position().y());
            m_pisteApercu = (piste && m_moteur->piste(piste).video == !c->estSon) ? piste : c->piste;
            update();
        }
        break;
    case Geste::RognerDecalerG:
    case Geste::RognerDecalerD:
        if (c) {
            m_bouge = true;
            const bool gauche = m_geste == Geste::RognerDecalerG;
            const int pos = aimanter(image, lies(m_idGeste), &m_repere);
            m_apercu = gauche ? std::clamp(pos, 0, c->fin() - 1) : std::max(c->debut + 1, pos);
            const int ecart = gauche ? c->debut - m_apercu : m_apercu - c->fin();
            QToolTip::showText(e->globalPosition().toPoint(),
                               tr("Suite décalée de %1%2").arg(ecart >= 0 ? QStringLiteral("+") : QStringLiteral("-"),
                                                               temps::code(std::abs(ecart), ips)),
                               this);
            update();
        }
        break;
    case Geste::Coupe:
        if (c) {
            const ClipPose *d = clip(m_idCoupe2);
            if (!d)
                break;
            m_bouge = true;
            const int pos = aimanter(image, {c->id, d->id}, &m_repere);
            // pas au-delà de la source de l'un ou de l'autre, au moins une image chacun
            const int mini = std::max(c->debut + 1, d->debut - d->entree);
            const int maxi = std::min(d->fin() - 1, c->debut + (c->dureeSource - c->entree));
            m_apercu = std::clamp(pos, mini, std::max(mini, maxi));
            QToolTip::showText(e->globalPosition().toPoint(), temps::code(m_apercu, ips), this);
            update();
        }
        break;
    case Geste::Contenu:
        if (c) {
            m_bouge = true;
            // le film glisse sous la fenêtre du clip : vers la droite, on voit plus tôt dans le fichier
            m_glisse = m_moteur->glissementAutorise(c->id, m_decalage - image);
            QToolTip::showText(e->globalPosition().toPoint(),
                               (m_glisse >= 0 ? QStringLiteral("+") : QStringLiteral("-")) + temps::code(std::abs(m_glisse), ips)
                                   + QStringLiteral(" · ") + temps::code(c->entree + m_glisse, ips),
                               this);
            update();
        }
        break;
    case Geste::Suite: {
        m_bouge = true;
        int delta = image - m_decalage;
        // le premier clip de la suite s'aimante
        int premier = INT_MAX;
        for (int id : std::as_const(m_suite))
            if (const ClipPose *s = clip(id))
                premier = std::min(premier, s->debut);
        if (premier != INT_MAX)
            delta = aimanter(premier + delta, m_suite, &m_repere) - premier;
        m_glisse = m_moteur->decalageAutorise(m_suite, delta);
        if (m_glisse != delta)
            m_repere = -1;
        setCursor(Qt::ClosedHandCursor);
        QToolTip::showText(e->globalPosition().toPoint(),
                           (m_glisse >= 0 ? QStringLiteral("+") : QStringLiteral("-")) + temps::code(std::abs(m_glisse), ips), this);
        update();
        break;
    }
    case Geste::RognerGauche:
    case Geste::RognerDroite: {
        m_bouge = true;
        const bool gauche = m_geste == Geste::RognerGauche;
        int pos = aimanter(image, lies(m_idGeste), &m_repere);
        m_apercu = m_moteur->rognageAutorise(m_idGeste, gauche, pos);
        if (m_apercu != pos)
            m_repere = -1;
        update();
        break;
    }
    case Geste::FonduOuverture:
    case Geste::FonduFermeture:
        if (c) {
            m_bouge = true;
            const int n = m_geste == Geste::FonduOuverture ? image - c->debut : c->fin() - image;
            m_apercu = std::clamp(n, 0, c->duree());
            QToolTip::showText(e->globalPosition().toPoint(), temps::code(m_apercu, ips), this);
            update();
        }
        break;
    case Geste::CanalVolume:
        if (c && (m_bouge || std::abs(e->position().x() - m_appui.x()) >= 2)) {
            m_bouge = true;
            m_mix.db[m_pointGeste] = dbDuCanal(rectCanal(*c, m_pointGeste).volume, e->position().x());
            QToolTip::showText(e->globalPosition().toPoint(), tr("%1 dB").arg(QLocale().toString(m_mix.db[m_pointGeste], 'f', 1)), this);
            update();
        }
        break;
    case Geste::VolumeLigne:
    case Geste::VolumePoint:
        if (c) {
            m_bouge = true;
            const QRectF r = rectClip(*c);
            QString texte;
            if (m_geste == Geste::VolumeLigne) {
                // toute la ligne monte ou descend (les points avec)
                const double ecart = dbDeY(r, r.center().y() + e->position().y() - m_volDepartY) - dbDeY(r, r.center().y());
                m_volDb = std::clamp(m_volDepartDb + ecart, Moteur::VOLUME_MIN, Moteur::VOLUME_MAX);
                m_volPoints.clear();
                for (auto it = m_volDepartPoints.cbegin(); it != m_volDepartPoints.cend(); ++it)
                    m_volPoints.insert(it.key(), std::clamp(it.value() + ecart, Moteur::VOLUME_MIN, Moteur::VOLUME_MAX));
                texte = m_volPoints.isEmpty() ? tr("%1 dB").arg(m_volDb, 0, 'f', 1) : tr("%1 dB").arg(ecart, 0, 'f', 1);
            } else {
                // le point suit la souris, sans dépasser ses voisins
                m_volPoints = m_volDepartPoints;
                m_volPoints.remove(m_pointGeste);
                int s = sourceA(*c, e->position().x());
                auto suivant = m_volPoints.lowerBound(m_pointGeste);
                const int maxi = suivant == m_volPoints.cend() ? c->sortie : suivant.key() - 1;
                const int mini = suivant == m_volPoints.cbegin() ? c->entree : std::prev(suivant).key() + 1;
                s = std::clamp(s, mini, std::max(mini, maxi));
                const double db = dbDeY(r, e->position().y());
                m_volPoints.insert(s, db);
                texte = tr("%1 dB").arg(db, 0, 'f', 1);
            }
            QToolTip::showText(e->globalPosition().toPoint(), texte, this);
            update();
        }
        break;
    case Geste::TransitionBord:
        for (const auto &t : std::as_const(m_transitions))
            if (t.id == m_idGeste) {
                m_bouge = true;
                // durée = deux fois l'écart à la jonction (la transition reste centrée)
                m_apercu = std::max(2, 2 * std::abs(image - t.coupe));
                QToolTip::showText(e->globalPosition().toPoint(), temps::code(m_apercu, ips), this);
                update();
            }
        break;
    default:
        break;
    }
}

void LigneTemps::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const Geste geste = m_geste;
    const int id = m_idGeste, apercu = m_apercu, piste = m_pisteApercu;
    const bool bouge = m_bouge;
    const int glisse = m_glisse, coupe2 = m_idCoupe2;
    const QVector<int> suite = m_suite;
    if (geste == Geste::RognerDecalerG || geste == Geste::RognerDecalerD || geste == Geste::Coupe
        || geste == Geste::Contenu || geste == Geste::Suite) {
        m_geste = Geste::Aucun;
        m_idGeste = m_idCoupe2 = 0;
        m_apercu = m_repere = -1;
        m_glisse = 0;
        m_suite.clear();
        m_bouge = false;
        setCursor(Qt::ArrowCursor);
        if (bouge) {
            if (geste == Geste::RognerDecalerG || geste == Geste::RognerDecalerD) {
                if (apercu >= 0)
                    m_moteur->rognerDecaler(id, geste == Geste::RognerDecalerG, apercu);
            } else if (geste == Geste::Coupe) {
                if (apercu >= 0)
                    m_moteur->deplacerCoupe(id, coupe2, apercu);
            } else if (geste == Geste::Contenu) {
                m_moteur->glisserContenu(id, glisse);
            } else {
                m_moteur->decaler(suite, glisse);
            }
        }
        update();
        return;
    }
    if (geste == Geste::CanalVolume) {
        m_geste = Geste::Aucun;
        m_idGeste = 0;
        m_bouge = false;
        if (!bouge) // simple clic : le volume de cet endroit
            if (const ClipPose *c = clip(id))
                m_mix.db[m_pointGeste] = dbDuCanal(rectCanal(*c, m_pointGeste).volume, e->position().x());
        m_moteur->reglerMix(id, m_mix);
        update();
        return;
    }
    if ((geste == Geste::VolumeLigne || geste == Geste::VolumePoint) && bouge) {
        m_geste = Geste::Aucun;
        m_idGeste = 0;
        m_bouge = false;
        m_moteur->reglerVolume(id, m_volDb, m_volPoints);
        update();
        return;
    }
    m_geste = Geste::Aucun;
    m_idGeste = 0;
    m_apercu = m_repere = -1;
    m_pisteApercu = 0;
    m_bouge = false;
    m_copie = false;
    setCursor(Qt::ArrowCursor);
    if (geste == Geste::Marqueur) {
        const auto l = m_moteur->marqueurs();
        const auto it = std::find_if(l.cbegin(), l.cend(), [id](const Marqueur &m) { return m.position == id; });
        if (bouge && apercu >= 0 && it != l.cend()) {
            Marqueur n = *it;
            n.position = apercu;
            if (!m_moteur->modifierMarqueur(id, n))
                update();
        } else {
            m_moteur->allerA(id); // clic : la tête de lecture va au marqueur
        }
        return;
    }
    if (bouge && apercu >= 0) {
        if (geste == Geste::Deplacer && (e->modifiers() & Qt::AltModifier)) { // Alt : copie, l'original reste
            const QVector<int> l = m_moteur->dupliquer(id, apercu, piste);
            if (!l.isEmpty())
                choisir(l.first());
        } else if (geste == Geste::Deplacer)
            m_moteur->deplacer(id, apercu, piste, groupeDeplace(id));
        else if (geste == Geste::RognerGauche)
            m_moteur->rogner(id, true, apercu);
        else if (geste == Geste::RognerDroite)
            m_moteur->rogner(id, false, apercu);
        else if (geste == Geste::FonduOuverture || geste == Geste::FonduFermeture) {
            const bool ouverture = geste == Geste::FonduOuverture;
            Fondu f = ouverture ? m_moteur->clip(id).ouverture : m_moteur->clip(id).fermeture;
            f.duree = apercu;
            m_moteur->reglerFondu(id, ouverture, f);
        } else if (geste == Geste::TransitionBord) {
            if (const TransitionPose *t = m_moteur->transition(id))
                m_moteur->modifierTransition(id, t->genre, apercu);
        }
    }
    update();
}

void LigneTemps::mouseDoubleClickEvent(QMouseEvent *e)
{
    const Touche t = toucheA(e->position());
    if (e->button() == Qt::LeftButton && t.geste == Geste::CanalVolume && !m_moteur->clipVerrouille(t.id)) { // retour à 0 dB
        m_geste = Geste::Aucun;
        ReglageCanaux r = m_moteur->clip(t.id).mix;
        if (t.point < r.db.size())
            r.db[t.point] = 0;
        m_moteur->reglerMix(t.id, r);
        return;
    }
    if (e->button() == Qt::LeftButton && (t.geste == Geste::Deplier || t.geste == Geste::CanalMuet || t.geste == Geste::CanalSeul)) {
        mousePressEvent(e); // deux clics rapides : deux fois
        return;
    }
    if (e->button() == Qt::LeftButton && t.geste == Geste::Marqueur) {
        m_geste = Geste::Aucun;
        editerMarqueur(t.id);
        return;
    }
    if (e->button() == Qt::LeftButton && (t.geste == Geste::Transition || t.geste == Geste::TransitionBord)) {
        m_geste = Geste::Aucun;
        emit dureeTransitionDemandee(t.id);
        return;
    }
    if (e->button() == Qt::LeftButton && m_outil == Outil::Selection && t.id && t.geste == Geste::Deplacer) {
        m_geste = Geste::Aucun;
        emit clipOuvert(t.id);
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

void LigneTemps::contextMenuEvent(QContextMenuEvent *e)
{
    const int piste = pisteA(e->pos().y());
    const Touche t = toucheA(e->pos());
    QMenu menu(this);
    if (t.geste == Geste::Marqueur) {
        menu.addAction(tr("Modifier le marqueur…"), this, [this, pos = t.id] { editerMarqueur(pos); });
        menu.addAction(icones::icone("supprimer"), tr("Supprimer le marqueur"), this,
                       [this, pos = t.id] { m_moteur->supprimerMarqueur(pos); });
        menu.exec(e->globalPos());
        return;
    }
    if (t.geste == Geste::Tete) {
        menu.addAction(tr("Ajouter un marqueur ici"), this,
                       [this, pos = imageA(e->pos().x())] { m_moteur->ajouterMarqueur(pos); });
        if (!m_marqueurs.isEmpty())
            menu.addAction(tr("Supprimer tous les marqueurs"), this, [this] { m_moteur->supprimerMarqueurs(); });
        menu.exec(e->globalPos());
        return;
    }
    if (t.geste == Geste::CanalMuet || t.geste == Geste::CanalSeul || t.geste == Geste::CanalVolume || t.geste == Geste::CanalLigne) {
        choisir(t.id);
        menuCanal(menu, t.id, t.point);
        menu.exec(e->globalPos());
        return;
    }
    if (t.geste == Geste::VolumePoint) {
        menu.addAction(icones::icone("supprimer"), tr("Retirer ce point de volume"), this, [this, t] {
            const ClipPose c = m_moteur->clip(t.id);
            QMap<int, double> pts = c.pointsVolume;
            pts.remove(t.point);
            m_moteur->reglerVolume(t.id, pts.isEmpty() ? c.volumeA(t.point) : c.volumeDb, pts);
        });
        menu.addSeparator();
    }
    if (t.id && (t.geste == Geste::Deplacer || t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite
                 || t.geste == Geste::Deplier || t.geste == Geste::VolumeLigne || t.geste == Geste::VolumePoint)) {
        choisir(t.id);
        menuClip(menu, t.id, e->pos().x());
        menu.addSeparator();
    } else if (t.id && (t.geste == Geste::Transition || t.geste == Geste::TransitionBord)) {
        choisirTransition(t.id);
        menu.addAction(icones::icone("supprimer"), tr("Retirer la transition"), this,
                       [this, id = t.id] { m_moteur->supprimerTransition(id); });
        menu.addSeparator();
    }
    menu.addAction(icones::icone("ajouter"), tr("Ajouter une piste vidéo"), this,
                   [this] { m_moteur->ajouterPiste(true); });
    menu.addAction(icones::icone("ajouter"), tr("Ajouter une piste audio"), this,
                   [this] { m_moteur->ajouterPiste(false); });
    auto *mh = menu.addMenu(icones::icone("hauteur"), tr("Hauteur des pistes"));
    for (const auto &[pc, nom] : {std::pair{60, tr("Petite")}, std::pair{100, tr("Moyenne")}, std::pair{150, tr("Grande")}}) {
        auto *a = mh->addAction(nom, this, [this, pc] { setHauteurPistes(pc); });
        a->setCheckable(true);
        a->setChecked(m_hauteur == pc);
    }
    menu.addSeparator();
    if (piste) {
        const PisteInfo info = m_moteur->piste(piste);
        if (!info.video)
            menu.addAction(info.son.neutre() ? tr("Égaliseur, compresseur et plugins de la piste %1…").arg(info.nom)
                                             : tr("Égaliseur, compresseur et plugins de la piste %1 (réglés)…").arg(info.nom),
                           this, [this, piste] { emit sonPisteDemande(piste); });
        menu.addAction(tr("Fusionner tous les clips de la piste %1").arg(info.nom), this, [this, piste] {
            choisirPiste(piste);
            fusionner(selectionMultiple());
        })->setEnabled(std::count_if(m_clips.cbegin(), m_clips.cend(), [piste](const ClipPose &c) { return c.piste == piste; }) > 1);
        menu.addAction(tr("Choisir tous les clips de la piste %1").arg(info.nom), this, [this, piste] {
            if (const int n = choisirPiste(piste))
                emit message(tr("%n clip(s) choisi(s) : Suppr pour les supprimer, glisser l'un d'eux pour "
                                "les déplacer ensemble.",
                                nullptr, n));
        });
        auto *a = menu.addAction(icones::icone("supprimer"), tr("Supprimer la piste %1").arg(info.nom), this,
                                 [this, piste] {
                                     if (!m_moteur->supprimerPiste(piste))
                                         emit message(tr("Il faut garder au moins une piste vidéo et une piste audio."));
                                 });
        int memeGenre = 0;
        for (const PisteInfo &p : m_moteur->pistes())
            memeGenre += p.video == info.video;
        a->setEnabled(memeGenre > 1);
    }
    menu.exec(e->globalPos());
}

void LigneTemps::leaveEvent(QEvent *)
{
    m_sourisX = -1;
    if (m_survolClip) {
        m_survolClip = 0;
        update();
    }
    if (m_geste == Geste::Aucun)
        setCursor(Qt::ArrowCursor);
}

void LigneTemps::wheelEvent(QWheelEvent *e)
{
    // roulette : défiler à gauche / à droite ; Alt : zoom autour de la souris ; Maj : monter / descendre dans les
    // pistes ; Ctrl : hauteur des pistes
    const QPoint d = e->angleDelta();
    const int pas = d.y() ? d.y() : d.x(); // Windows donne parfois la roulette en x avec Alt ou Maj
    if (e->modifiers() & Qt::AltModifier) {
        if (pas)
            zoomer(std::pow(1.25, pas / 120.0), std::max<double>(ENTETE, e->position().x()));
    } else if (e->modifiers() & Qt::ControlModifier) {
        setHauteurPistes(m_hauteur + (pas > 0 ? 10 : -10));
    } else if (e->modifiers() & Qt::ShiftModifier) {
        m_defilementV->setValue(m_defilementV->value() - pas / 2);
    } else if (d.x() != 0 && d.y() == 0) { // roulette horizontale, pavé tactile
        m_defilement->setValue(m_defilement->value() - d.x());
    } else if (d.y() != 0) { // vers l'avant : vers la gauche (plus tôt) ; vers l'arrière : vers la droite
        m_defilement->setValue(m_defilement->value() - d.y());
    }
    e->accept();
}

// ---------------------------------------------------------------------------------------------------------------
// Glisser-déposer : médias (panneau MÉDIAS) et transitions (panneau TRANSITIONS)

// Fichiers de l'Explorateur que la ligne de temps peut recevoir, dans l'ordre de leurs noms (2 avant 10).
static QStringList fichiersRecus(const QMimeData *m)
{
    QStringList l;
    static const QStringList extensions = [] {
        QStringList x;
        for (auto i = QRegularExpression(QStringLiteral("\\*\\.(\\w+)")).globalMatch(Medias::filtreFichiers()); i.hasNext();)
            x << i.next().captured(1);
        return x;
    }();
    for (const QUrl &u : m->urls()) {
        const QFileInfo f(u.toLocalFile());
        if (u.isLocalFile() && f.isFile() && extensions.contains(f.suffix().toLower()))
            l << f.absoluteFilePath();
    }
    QCollator ordre;
    ordre.setNumericMode(true);
    std::sort(l.begin(), l.end(), ordre);
    return l;
}

// Toujours une copie : accepter un « déplacement » (touche Maj) laisserait l'Explorateur effacer l'original.
static void accepterCopie(QDropEvent *e)
{
    e->setDropAction(Qt::CopyAction);
    e->accept();
}

void LigneTemps::entrerFichiers(const QStringList &fichiers)
{
    m_depot = Depot{};
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    for (const QString &f : fichiers) { // le premier lisible donne la place montrée
        if (projets_motion::estProjet(f)) { // durée connue seulement une fois calculé
            m_depot.video = true;
            m_depot.duree = int(std::lround(5 * ips));
        } else {
            const InfosMedia i = m_moteur->analyser(f, QSize(32, 18));
            if (!i.valide)
                continue;
            m_depot.video = i.genre != QLatin1String("son");
            m_depot.son = i.genre != QLatin1String("image") && !i.codecAudio.isEmpty();
            // (durée d'un son : comptée à 25 images par seconde)
            m_depot.duree = i.genre == QLatin1String("image")
                                ? int(std::lround(5 * ips))
                                : std::max(1, int(std::lround(i.duree / (i.genre == QLatin1String("video") && i.ips > 0 ? i.ips : 25) * ips)));
        }
        m_depot.chemin = f;
        m_depot.fichiers = fichiers;
        return;
    }
}

void LigneTemps::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls() && !e->mimeData()->hasFormat(TYPE_MEDIA)) {
        entrerFichiers(fichiersRecus(e->mimeData()));
        if (!m_depot.fichiers.isEmpty())
            accepterCopie(e);
        return;
    }
    if (e->mimeData()->hasFormat(PanneauTransitions::TYPE_MIME) || e->mimeData()->hasFormat(PanneauEffets::TYPE_MIME)) {
        e->acceptProposedAction();
        return;
    }
    if (e->mimeData()->hasFormat(TYPE_MEDIA)) {
        // lignes : chemin, durée (images du fichier), images par seconde, genre, son (0 / 1)
        const QStringList l = QString::fromUtf8(e->mimeData()->data(TYPE_MEDIA)).split(QLatin1Char('\n'));
        if (l.size() < 5)
            return;
        const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
        m_depot = Depot{};
        m_depot.chemin = l[0];
        const QString genre = l[3];
        m_depot.video = genre != QLatin1String("son");
        m_depot.son = genre != QLatin1String("image") && l[4] == QLatin1String("1");
        if (genre == QLatin1String("image")) {
            m_depot.duree = int(std::lround(5 * ips));
        } else {
            const double ipsFichier = l[2].toDouble() > 0 ? l[2].toDouble() : ips;
            m_depot.duree = std::max(1, int(std::lround(l[1].toDouble() / ipsFichier * ips)));
        }
        e->acceptProposedAction();
    }
}

void LigneTemps::dragMoveEvent(QDragMoveEvent *e)
{
    if (e->mimeData()->hasFormat(PanneauEffets::TYPE_MIME)) {
        const Touche t = toucheA(e->position());
        const ClipPose *c = t.id > 0 ? clip(t.id) : nullptr;
        m_clipVise = c ? c->id : 0;
        if (m_clipVise)
            e->acceptProposedAction();
        else
            e->ignore();
        update();
        return;
    }
    const bool fichiers = !m_depot.fichiers.isEmpty();
    if ((fichiers || e->mimeData()->hasFormat(TYPE_MEDIA)) && !m_depot.chemin.isEmpty()) {
        int piste = pisteA(e->position().y());
        if (fichiers) { // on ne sait pas toujours quel genre de fichier on tient : la bonne piste est prise toute seule
            if (!piste && !m_rangees.isEmpty())
                piste = (e->position().y() < m_rangees.first().haut ? m_rangees.first() : m_rangees.last()).piste.id;
            piste = pisteMemeGenre(piste, m_depot.video);
        }
        // vidéo ou image : pistes vidéo seulement ; son : pistes audio seulement
        if (!piste || m_moteur->piste(piste).video != m_depot.video || (fichiers && m_moteur->piste(piste).verrouillee)) {
            m_depot.debut = -1;
            m_repere = -1;
            e->ignore();
            update();
            return;
        }
        m_depot.piste = piste;
        int debut = std::max(0, imageA(e->position().x()));
        int rep = -1, repFin = -1;
        const int aimante = aimanter(debut, {}, &rep);
        const int aimanteFin = aimanter(debut + m_depot.duree, {}, &repFin);
        if (rep >= 0)
            debut = aimante;
        else if (repFin >= 0)
            debut = std::max(0, aimanteFin - m_depot.duree);
        m_repere = rep >= 0 ? rep : repFin;
        m_depot.debut = debut;
        if (fichiers)
            accepterCopie(e);
        else
            e->acceptProposedAction();
        update();
        return;
    }
    int gauche = 0, droite = 0;
    if (e->mimeData()->hasFormat(PanneauTransitions::TYPE_MIME) && coupeSous(e->position(), gauche, droite)) {
        const ClipPose *a = clip(gauche);
        m_coupeVisee = a ? a->fin() : -1;
        m_pisteVisee = a ? a->piste : 0;
        e->acceptProposedAction();
    } else {
        m_coupeVisee = -1;
        m_pisteVisee = 0;
        e->ignore();
    }
    update();
}

void LigneTemps::dragLeaveEvent(QDragLeaveEvent *)
{
    m_clipVise = 0;
    m_coupeVisee = -1;
    m_pisteVisee = 0;
    m_depot = Depot{};
    m_repere = -1;
    update();
}

void LigneTemps::dropEvent(QDropEvent *e)
{
    if (e->mimeData()->hasFormat(PanneauEffets::TYPE_MIME)) {
        const int id = m_clipVise;
        m_clipVise = 0;
        update();
        if (const ClipPose *c = id ? clip(id) : nullptr) {
            const QRectF r = rectClip(*c);
            emit effetDepose(id, QString::fromUtf8(e->mimeData()->data(PanneauEffets::TYPE_MIME)),
                             e->position().x() < r.center().x());
            e->acceptProposedAction();
        }
        return;
    }
    if (!m_depot.fichiers.isEmpty()) {
        const Depot d = m_depot;
        m_depot = Depot{};
        m_repere = -1;
        if (d.debut >= 0) {
            accepterCopie(e);
            emit fichiersDeposes(d.fichiers, d.debut, d.piste);
        }
        update();
        return;
    }
    if (e->mimeData()->hasFormat(TYPE_MEDIA) && m_depot.debut >= 0) {
        const Depot d = m_depot;
        m_depot = Depot{};
        m_repere = -1;
        emit mediaDepose(d.chemin, d.debut, d.piste);
        e->acceptProposedAction();
        update();
        return;
    }
    m_coupeVisee = -1;
    m_pisteVisee = 0;
    int gauche = 0, droite = 0;
    if (e->mimeData()->hasFormat(PanneauTransitions::TYPE_MIME) && coupeSous(e->position(), gauche, droite)) {
        emit transitionDeposee(gauche, droite,
                               QString::fromUtf8(e->mimeData()->data(PanneauTransitions::TYPE_MIME)));
        e->acceptProposedAction();
    }
    update();
}

QVector<QPair<QString, QColor>> LigneTemps::couleursClips()
{
    return {{tr("Couleur de son genre"), QColor()},     {tr("Violet"), QColor(0xA7, 0x8B, 0xFA)},
            {tr("Bleu"), QColor(0x4F, 0x7C, 0xFF)},     {tr("Turquoise"), QColor(0x2D, 0xC6, 0xC6)},
            {tr("Vert"), QColor(0x3D, 0xC4, 0x6A)},     {tr("Jaune"), QColor(0xF5, 0xC5, 0x18)},
            {tr("Orange"), QColor(0xF5, 0x8A, 0x0B)},   {tr("Rouge"), QColor(0xEF, 0x44, 0x44)},
            {tr("Rose"), QColor(0xEC, 0x5C, 0xB4)}};
}

void LigneTemps::menuClip(QMenu &menu, int id, int x)
{
    const ClipPose *v = clip(id);
    if (!v)
        return;
    const ClipPose c = *v;
    const bool image = !c.estSon && !c.estTitre;           // vidéo ou photo
    const bool video = image && !c.estImage;
    const bool fichier = !c.estTitre && !c.chemin.isEmpty();
    // son du clip : lui-même, ou le son lié à la vidéo
    const ClipPose *son = nullptr;
    for (int l : m_moteur->lies(id))
        if (const ClipPose *s = clip(l); s && s->estSon)
            son = s;
    if (c.estSon)
        son = v; // ce clip-là, pas un autre son lié
    const int position = imageA(x);

    // --- modifier
    menu.addAction(icones::icone("couper"), tr("Couper"), this, [this, id] {
        if (m_moteur->copier(id))
            m_moteur->supprimer(id, false);
    });
    menu.addAction(tr("Copier"), this, [this, id] { m_moteur->copier(id); });
    menu.addAction(tr("Coller les effets"), this, [this, id] { m_moteur->collerEffets(id); })->setEnabled(m_moteur->peutColler());
    if (image) {
        QAction *a = menu.addAction(tr("Retirer les effets"), this, [this, id] {
            Effets n;
            n.cadrage = m_moteur->clip(id).effets.cadrage; // la taille dans le montage reste
            m_moteur->reglerEffets(id, n);
        });
        Effets neutre;
        neutre.cadrage = c.effets.cadrage;
        a->setEnabled(!(c.effets == neutre));
    }
    menu.addAction(icones::icone("supprimer"), tr("Supprimer (laisser l'espace)"), this, [this, id] { m_moteur->supprimer(id, false); });
    menu.addAction(tr("Supprimer et refermer l'espace"), this, [this, id] { m_moteur->supprimer(id, true); });
    menu.addSeparator();

    // --- le fichier
    if (fichier) {
        menu.addAction(tr("Ouvrir le fichier d'origine"), this, [chemin = c.chemin] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
        })->setEnabled(QFileInfo::exists(c.chemin));
        menu.addAction(tr("Afficher dans l'Explorateur"), this, [chemin = c.chemin] {
            QProcess::startDetached(QStringLiteral("explorer.exe"), {QStringLiteral("/select,"), QDir::toNativeSeparators(chemin)});
        })->setEnabled(QFileInfo::exists(c.chemin));
        menu.addAction(tr("Montrer dans MÉDIAS"), this, [this, chemin = c.chemin] { emit montrerMedia(chemin); });
        if (!c.estImage && !c.estSon && !c.estTitre && zoomsouris::disponible(c.chemin)) {
            QAction *z = menu.addAction(tr("Zoom qui suit la souris à chaque clic"), this, [this, id](bool oui) {
                const ClipPose cl = m_moteur->clip(id);
                if (!oui) {
                    m_moteur->reglerEffets(id, zoomsouris::retirer(cl.effets));
                    return;
                }
                const InfosMedia infos = m_moteur->analyser(cl.chemin, QSize(16, 9));
                const auto k = zoomsouris::cles(cl.chemin, infos.ips > 0 ? infos.ips : 30, cl.dureeSource);
                m_moteur->reglerEffets(id, zoomsouris::appliquer(cl.effets, k));
                emit message(tr("%n clic(s) mis en valeur : images clés de zoom et de position (panneau PROPRIÉTÉS).",
                                nullptr, zoomsouris::clics(cl.chemin)));
            });
            z->setCheckable(true);
            z->setChecked(zoomsouris::applique(c.effets));
        }
        if (c.estImage && pixane_photo::imageOuvrable(c.chemin)) {
            menu.addAction(tr("Ouvrir dans Pixane Photo"), this, [this, chemin = c.chemin] { ouvrirDansPhoto(chemin); })
                ->setEnabled(QFileInfo::exists(c.chemin));
        } else if (!c.estImage && !c.estSon && !c.estTitre) {
            menu.addAction(tr("Envoyer l'image affichée à Pixane Photo"), this, [this, id] { imageVersPhoto(id); })
                ->setEnabled(QFileInfo::exists(c.chemin));
            menu.addAction(tr("Modifier dans Pixane Motion"), this, [this, id] { emit motionDemande(id, 0); })
                ->setEnabled(QFileInfo::exists(c.chemin));
            if (!c.motion.vide()) {
                menu.addAction(tr("Mettre à jour depuis Pixane Motion"), this, [this, id] { emit motionDemande(id, 1); })
                    ->setEnabled(QFileInfo::exists(c.motion.projet));
                menu.addAction(tr("Revenir au clip d'origine"), this, [this, id] { emit motionDemande(id, 2); })
                    ->setEnabled(QFileInfo::exists(c.motion.origine));
            }
        }
        menu.addAction(icones::icone("info"), tr("Informations sur le fichier…"), this, [this, chemin = c.chemin] {
            DialogueInfosFichier(chemin, this).exec();
        })->setEnabled(QFileInfo::exists(c.chemin));
    }
    menu.addAction(tr("Renommer…"), this, [this, id] {
        bool ok = false;
        const QString nom = QInputDialog::getText(this, tr("Renommer le clip"), tr("Nom du clip :"), QLineEdit::Normal,
                                                  m_moteur->clip(id).nom, &ok);
        if (ok)
            m_moteur->renommer(id, nom);
    });
    menu.addSeparator();

    // --- état, lien, couleur
    QAction *actif = menu.addAction(tr("Clip activé"), this, [this, id, a = c.actif] { m_moteur->reglerActif(id, !a); });
    actif->setCheckable(true);
    actif->setChecked(c.actif);
    actif->setToolTip(tr("Décoché : le clip reste sur la ligne de temps, mais on ne le voit ni ne l'entend"));
    {
        QVector<int> choisis = selectionMultiple();
        if (!choisis.contains(id))
            choisis << id;
        QVector<int> groupe;
        for (int x : choisis)
            for (int m : lies(x))
                if (!groupe.contains(m))
                    groupe << m;
        if (groupe.size() > lies(id).size())
            menu.addAction(tr("Lier les clips choisis"), this, [this, choisis] {
                if (!m_moteur->lier(choisis))
                    emit message(tr("Un des clips choisis est sur une piste verrouillée : cliquez sur son cadenas, puis recommencez."));
            });
    }
    {
        QVector<int> choisis = selectionMultiple();
        if (!choisis.contains(id))
            choisis << id;
        QHash<int, int> parPiste;
        bool plusieurs = false, fusionne = false;
        for (int x : choisis)
            for (int m : lies(x))
                if (const ClipPose *q = clip(m)) {
                    plusieurs = plusieurs || (parPiste.contains(q->piste) && parPiste.value(q->piste) != m);
                    parPiste.insert(q->piste, m);
                }
        for (int m : lies(id))
            fusionne = fusionne || (clip(m) && clip(m)->fusionne());
        if (plusieurs)
            menu.addAction(tr("Fusionner les clips choisis"), this, [this, choisis] { fusionner(choisis); });
        if (fusionne)
            menu.addAction(tr("Défusionner"), this, [this, id] { defusionner(id); });
    }
    if (lies(id).size() > 1)
        menu.addAction(tr("Délier l'image et le son"), this, [this, id] { m_moteur->delier(id); });
    auto *mc = menu.addMenu(tr("Couleur"));
    const auto couleurs = couleursClips();
    for (int k = 0; k < couleurs.size(); ++k) {
        QPixmap px(14, 14);
        px.fill(Qt::transparent);
        {
            QPainter pp(&px);
            pp.setRenderHint(QPainter::Antialiasing);
            pp.setPen(Qt::NoPen);
            const QColor teinte = k ? couleurs[k].second : c.estTitre ? QColor(0xA7, 0x8B, 0xFA) : c.estSon ? QColor(0x3D, 0xC4, 0x6A) : QColor(theme::courantes().accent);
            pp.setBrush(teinte);
            pp.drawRoundedRect(QRectF(1, 1, 12, 12), 3, 3);
        }
        QAction *a = mc->addAction(QIcon(px), couleurs[k].first, this, [this, id, k] { m_moteur->reglerCouleur(id, k); });
        a->setCheckable(true);
        a->setChecked(c.couleur == k);
    }
    menu.addSeparator();

    // --- temps
    menu.addAction(icones::icone("couper"), tr("Couper ici"), this, [this, id, position] { m_moteur->couperA(position, id); });
    if (!c.estSon)
        menu.addAction(tr("Vitesse et durée…"), this, [this, id] { vitesseEtDuree(id); })->setEnabled(!c.estTitre && !c.estImage && !c.fusionne() && c.figee < 0);
    if (video && !c.fusionne()) {
        menu.addAction(tr("Couper aux changements de plan…"), this, [this, id] { emit plansDemande(id); });
        auto *mf = menu.addMenu(tr("Image figée"));
        mf->addAction(tr("Figer tout le clip sur l'image d'ici"), this, [this, id, position] { m_moteur->figerImage(position, id); })
            ->setEnabled(c.figee < 0);
        mf->addAction(tr("Figer à partir d'ici (jusqu'à la fin du clip)"), this, [this, id, position] {
            m_moteur->commencerLot();
            if (m_moteur->couperA(position, id)) {
                // le morceau de droite : celui qui commence ici, sur la piste du clip
                for (const ClipPose &d : m_moteur->clips())
                    if (d.piste == m_moteur->clip(id).piste && d.debut == position && !d.estSon)
                        m_moteur->figerImage(position, d.id);
            }
            m_moteur->finirLot(tr("Figer à partir d'ici"));
        })->setEnabled(c.figee < 0 && position > c.debut && position < c.fin());
    }
    if (image && fichier) {
        auto *sm = menu.addMenu(tr("Taille dans le montage"));
        sm->setToolTipsVisible(true);
        for (const auto &ch : cadrage::choix()) {
            QAction *a = sm->addAction(ch.nom, this, [this, id, cle = ch.cle] { m_moteur->reglerCadrage(id, cle); });
            a->setCheckable(true);
            a->setChecked(c.effets.cadrage == ch.cle);
            a->setToolTip(ch.explication);
        }
    }
    menu.addSeparator();

    // --- son
    if (son) {
        const ClipPose s = *son;
        auto *ms = menu.addMenu(icones::icone("son"), tr("Son"));
        ms->setToolTipsVisible(true);
        ms->addAction(tr("Volume…"), this, [this, sid = s.id] {
            bool ok = false;
            const double db = QInputDialog::getDouble(this, tr("Volume du clip"), tr("Volume (dB, 0 = son d'origine) :"),
                                                      m_moteur->clip(sid).volumeDb, -60, 24, 1, &ok);
            if (ok)
                m_moteur->reglerVolume(sid, db, {});
        });
        ms->addAction(tr("Volume à 0 dB"), this, [this, sid = s.id] { m_moteur->reglerVolume(sid, 0, {}); });
        if (!s.pointsVolume.isEmpty())
            ms->addAction(tr("Retirer tous les points de volume"), this, [this, sid = s.id] {
                const ClipPose cs = m_moteur->clip(sid);
                m_moteur->reglerVolume(sid, cs.volumeA(cs.entree), {});
            });
        ms->addAction(tr("Égaliser le volume…"), this, [this, id] { emit volumeEgaliseDemande(id); })->setEnabled(!s.fusionne());
        if (const auto sons = s.fusionne() ? QVector<pistesson::Piste>() : pistesson::de(s.chemin); sons.size() > 1) {
            auto *mp = ms->addMenu(tr("Piste de son du fichier"));
            for (int k = 0; k < sons.size(); ++k) {
                QAction *a = mp->addAction(QStringLiteral("%1. %2").arg(k + 1).arg(pistesson::nom(sons[k])), this, [this, sid = s.id, k] {
                    if (!m_moteur->reglerPisteSon(sid, k) && m_moteur->clip(sid).pisteSon != k)
                        emit message(tr("Ce son est séparé en plusieurs clips : annulez la séparation pour choisir une autre piste."));
                });
                a->setCheckable(true);
                a->setChecked(s.pisteSon == k);
            }
        }
        if (const int n = s.nombreCanaux(); n > 2) {
            const bool ouvert = m_depliees.contains(s.piste);
            ms->addAction(ouvert ? tr("Replier les canaux") : tr("Développer les canaux (%1)").arg(pistesson::format(n)), this,
                          [this, piste = s.piste, ouvert] { deplierCanaux(piste, !ouvert); });
            ms->addAction(tr("Séparer en %1 pistes, une par canal").arg(n), this, [this, sid = s.id] {
                const QVector<int> l = m_moteur->separerCanaux(sid);
                if (l.isEmpty())
                    return;
                m_depliees.remove(m_moteur->clip(l.first()).piste);
                majDefilement();
                choisir(l.first());
                emit message(tr("Un clip par canal, chacun sur sa piste. Ils restent liés à l'image ; Ctrl+L pour les délier."));
            })->setEnabled(!s.mix.seuls && !m_moteur->clipVerrouille(s.id));
            if (!s.mix.neutre())
                ms->addAction(tr("Remettre tous les canaux comme à l'origine"), this, [this, sid = s.id] { m_moteur->reglerMix(sid, {}); });
        }
        auto *mcan = ms->addMenu(tr("Canaux"));
        const QString canaux[] = {tr("Stéréo (d'origine)"), tr("Gauche seul, sur les deux côtés"), tr("Droite seul, sur les deux côtés"), tr("Mono (gauche et droite mélangés)")};
        for (int k = 0; k < 4; ++k) {
            QAction *a = mcan->addAction(canaux[k], this, [this, sid = s.id, k] { m_moteur->reglerCanaux(sid, k); });
            a->setCheckable(true);
            a->setChecked(s.canaux == k);
        }
        auto *mb = ms->addMenu(tr("Réduire le bruit de fond"));
        const QString niveaux[] = {tr("Non"), tr("Un peu"), tr("Moyennement"), tr("Beaucoup")};
        for (int k = 0; k < 4; ++k) {
            QAction *a = mb->addAction(niveaux[k], this, [this, sid = s.id, k] { m_moteur->reglerDebruitage(sid, k); });
            a->setCheckable(true);
            a->setChecked(s.debruitage == k);
        }
        auto *mv = ms->addMenu(tr("Voix et musique (IA)"));
        mv->setEnabled(!s.fusionne()); // se règle sur les clips d'origine
        const QPair<QString, QString> choix[] = {{QStringLiteral("sans_voix"), tr("Enlever la voix (garder la musique)")},
                                                 {QStringLiteral("voix"), tr("Garder seulement la voix")},
                                                 {QString(), tr("Son d'origine")}};
        for (const auto &ch : choix) {
            QAction *a = mv->addAction(ch.second, this, [this, id, m = ch.first] { emit separationDemandee(id, m); });
            a->setCheckable(true);
            a->setChecked(s.separation == ch.first);
        }
        ms->addSeparator();
        ms->addAction(tr("Marqueurs sur le rythme de la musique…"), this, [this, id] { emit rythmeDemande(id); })->setEnabled(!s.fusionne());
        ms->addAction(tr("Ajouter un visualiseur audio"), this, [this, id] { emit visualiseurDemande(id); });
    }

    if ((video || c.estImage) && fichier && !c.fusionne()) {
        QAction *a = menu.addAction(tr("Convertir en HDR…"), this, [this, id] {
            const QVector<int> choisis = selectionMultiple();
            emit hdrDemande(choisis.contains(id) ? choisis : QVector<int>{id});
        });
        a->setCheckable(c.effets.lumieresHdr > 0);
        a->setChecked(c.effets.lumieresHdr > 0);
    }

    // --- IA sur l'image
    if (video && fichier) {
        auto *mi = menu.addMenu(tr("Enlever un texte ou un élément (IA)"));
        mi->addAction(c.effets.textes.isEmpty() ? tr("Enlever un texte (IA)…") : tr("Enlever un autre texte (IA)…"),
                      this, [this, id] { emit texteDemande(id, 1); });
        mi->addAction(tr("Enlever un élément (IA)…"), this, [this, id] { emit texteDemande(id, 3); });
        if (!c.effets.textes.isEmpty())
            mi->addAction(tr("Avant / après…"), this, [this, id] { emit texteDemande(id, 4); });
        if (c.effets.textes.size() > 1)
            mi->addAction(tr("Remettre le dernier texte ou élément enlevé"), this, [this, id] { emit texteDemande(id, 2); });
        if (!c.effets.textes.isEmpty())
            mi->addAction(tr("Remettre l'image d'origine (textes et éléments)"), this, [this, id] { emit texteDemande(id, 0); });
    }
}

void LigneTemps::vitesseEtDuree(int id)
{
    const ClipPose c = m_moteur->clip(id);
    if (c.id != id || c.estTitre || c.estSon)
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Vitesse et durée"));
    auto *f = new QFormLayout(&d);
    auto *vitesse = new QDoubleSpinBox(&d);
    vitesse->setRange(5, 1000);
    vitesse->setDecimals(1);
    vitesse->setSuffix(QStringLiteral(" %"));
    vitesse->setValue(c.vitesse * 100);
    vitesse->setToolTip(tr("50 % = ralenti, deux fois plus long ; 200 % = accéléré, deux fois plus court"));
    auto *duree = new QLabel(&d);
    auto *inverse = new QCheckBox(tr("Marche arrière"), &d);
    inverse->setChecked(c.inverse);
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    // durée du clip à vitesse normale (même partie du fichier)
    const double normale = c.duree() * c.vitesse;
    auto maj = [&] {
        const int images = std::max(1, int(std::lround(normale / (vitesse->value() / 100))));
        duree->setText(temps::code(images, ips));
    };
    connect(vitesse, &QDoubleSpinBox::valueChanged, &d, maj);
    maj();
    f->addRow(tr("Vitesse"), vitesse);
    f->addRow(tr("Nouvelle durée"), duree);
    f->addRow(QString(), inverse);
    auto *note = new QLabel(tr("Les clips qui suivent ne bougent pas : s'il n'y a pas la place, le clip est raccourci."), &d);
    note->setObjectName("discret");
    note->setWordWrap(true);
    f->addRow(note);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    f->addRow(b);
    if (d.exec() == QDialog::Accepted)
        m_moteur->reglerVitesse(id, vitesse->value() / 100, inverse->isChecked());
}

// Pixane Photo (logiciel de la Suite) : ouvrir une image, ou l'image affichée d'une vidéo enregistrée en PNG
void LigneTemps::ouvrirDansPhoto(const QString &fichier)
{
    if (pixane_photo::ouvrir(fichier))
        return;
    QMessageBox b(QMessageBox::Information, tr("Pixane Photo"),
                  tr("Pixane Photo n'est pas installé sur cet ordinateur. C'est le logiciel de retouche photo gratuit de "
                     "la Suite Pixane."),
                  QMessageBox::Close, this);
    QPushButton *page = b.addButton(tr("Télécharger Pixane Photo"), QMessageBox::AcceptRole);
    b.exec();
    if (b.clickedButton() == page)
        QDesktopServices::openUrl(QUrl(pixane_photo::pageTelechargement()));
}

void LigneTemps::imageVersPhoto(int id)
{
    const ClipPose c = m_moteur->clip(id);
    int pos = m_moteur->position();
    if (pos < c.debut || pos >= c.fin())
        pos = c.debut;
    const InfosMedia infos = m_moteur->analyser(c.chemin, QSize(16, 9));
    const QSize taille = infos.largeur > 0 ? QSize(infos.largeur, infos.hauteur) : m_moteur->tailleImage();
    const QImage im = m_moteur->imageDuClip(id, pos, taille);
    if (im.isNull()) {
        QMessageBox::warning(this, tr("Pixane Photo"), tr("Impossible de lire l'image de ce clip."));
        return;
    }
    // dans le dossier des exportations : on la retrouve facilement pour la reposer sur la ligne de temps
    const int k = pos - c.debut + c.entree;
    const QString nom = tr("%1 - image %2.png").arg(QFileInfo(c.chemin).completeBaseName()).arg(k);
    QDir().mkpath(dossiers::exportations());
    const QString fichier = QDir(dossiers::exportations()).filePath(nom);
    if (!im.save(fichier, "PNG")) {
        QMessageBox::warning(this, tr("Pixane Photo"), tr("Impossible d'enregistrer l'image :\n%1").arg(fichier));
        return;
    }
    emit message(tr("Image enregistrée : %1").arg(QDir::toNativeSeparators(fichier)));
    ouvrirDansPhoto(fichier);
}
