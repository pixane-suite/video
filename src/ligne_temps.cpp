#include "ligne_temps.h"

#include "temps.h"
#include "theme.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>

#include <cmath>

namespace {
constexpr int ENTETE = 64;       // colonne des noms de pistes
constexpr int REGLE = 26;        // hauteur de la règle
constexpr int PISTE = 54;        // hauteur d'une piste
constexpr int ESPACE = 6;
constexpr int BARRE = 12;        // barre de défilement
constexpr int BORD = 7;          // largeur (en pixels) de la zone de rognage sur chaque bord d'un clip
constexpr int AIMANT = 8;        // distance (en pixels) à laquelle un bord s'aimante
} // namespace

LigneTemps::LigneTemps(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    setMinimumHeight(REGLE + 2 * (PISTE + ESPACE) + BARRE + 12);
    setMouseTracking(true); // pour changer le curseur au-dessus des bords
    setFocusPolicy(Qt::ClickFocus);
    m_defilement = new QScrollBar(Qt::Horizontal, this);
    connect(m_defilement, &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));

    connect(m_moteur, &Moteur::montageChange, this, [this] {
        const bool premier = m_clips.isEmpty();
        m_clips = m_moteur->clipsV1();
        if (!clip(m_selection))
            choisir(0); // le clip choisi n'existe plus
        if (premier && !m_clips.isEmpty())
            ajusterAuMontage();
        majDefilement();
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
}

const ClipPose *LigneTemps::clip(int id) const
{
    for (const ClipPose &c : m_clips)
        if (c.id == id)
            return &c;
    return nullptr;
}

void LigneTemps::choisir(int id)
{
    if (id == m_selection)
        return;
    m_selection = id;
    emit selectionChangee(id);
    update();
}

int LigneTemps::largeurUtile() const
{
    return std::max(1, width() - ENTETE - 8);
}

double LigneTemps::xDe(int image) const
{
    return ENTETE + image * m_pixelsParImage - m_defilement->value();
}

int LigneTemps::imageA(double x) const
{
    return std::max(0, int(std::lround((x - ENTETE + m_defilement->value()) / m_pixelsParImage)));
}

QRectF LigneTemps::rectClip(const ClipPose &c) const
{
    return QRectF(xDe(c.debut) + 1, REGLE + ESPACE + 3, std::max(2.0, c.duree() * m_pixelsParImage - 2), PISTE - 6);
}

LigneTemps::Touche LigneTemps::toucheA(const QPointF &p) const
{
    if (p.x() < ENTETE || p.y() >= height() - BARRE)
        return {};
    if (p.y() < REGLE)
        return {0, Geste::Tete};
    for (const ClipPose &c : m_clips) {
        const QRectF r = rectClip(c);
        if (p.y() < r.top() || p.y() > r.bottom() || p.x() < r.left() - BORD || p.x() > r.right() + BORD)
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

int LigneTemps::aimanter(int image, int saufId, int *repere) const
{
    if (repere)
        *repere = -1;
    if (!m_magnetisme)
        return image;
    QVector<int> reperes = {0, m_tete};
    for (const ClipPose &c : m_clips)
        if (c.id != saufId)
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
    if (repere && meilleur != image)
        *repere = meilleur;
    else if (repere && distance <= AIMANT)
        *repere = meilleur;
    return meilleur;
}

void LigneTemps::majDefilement()
{
    const int total = int(std::ceil((m_moteur->duree() + m_moteur->ips() * 10) * m_pixelsParImage));
    m_defilement->setRange(0, std::max(0, total - largeurUtile()));
    m_defilement->setPageStep(largeurUtile());
    m_defilement->setSingleStep(40);
}

void LigneTemps::suivreTete()
{
    const double x = xDe(m_tete);
    if (x > width() - 40 || x < ENTETE)
        m_defilement->setValue(int(m_tete * m_pixelsParImage - largeurUtile() * 0.1));
}

void LigneTemps::zoomer(double facteur)
{
    const double ancien = m_pixelsParImage;
    m_pixelsParImage = std::clamp(m_pixelsParImage * facteur, 0.02, 40.0);
    // garder la tête de lecture au même endroit à l'écran
    const double xTete = m_tete * ancien - m_defilement->value();
    majDefilement();
    m_defilement->setValue(int(m_tete * m_pixelsParImage - xTete));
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
    m_defilement->setGeometry(ENTETE, height() - BARRE, width() - ENTETE, BARRE);
    majDefilement();
}

void LigneTemps::paintEvent(QPaintEvent *)
{
    const auto &c = theme::courantes();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(c.fond));
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;

    // --- pistes
    const QString noms[] = {QStringLiteral("V1"), QStringLiteral("A1")};
    const QString genres[] = {tr("Vidéo"), tr("Son")};
    for (int i = 0; i < 2; ++i) {
        const QRectF ligne(0, REGLE + ESPACE + i * (PISTE + ESPACE), width(), PISTE);
        QPainterPath fond;
        fond.addRoundedRect(ligne.adjusted(ENTETE, 0, -4, 0), 6, 6);
        p.fillPath(fond, QColor(c.panneau));
        p.setPen(QColor(c.bordure));
        p.drawPath(fond);
        QPainterPath etiquette;
        etiquette.addRoundedRect(QRectF(6, ligne.top(), ENTETE - 12, PISTE), 6, 6);
        p.fillPath(etiquette, QColor(c.pastille));
        p.setPen(QColor(c.texte));
        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(6, ligne.top() + 8, ENTETE - 12, 20), Qt::AlignCenter, noms[i]);
        f.setBold(false);
        f.setPointSizeF(f.pointSizeF() * 0.8);
        p.setFont(f);
        p.setPen(QColor(c.discret));
        p.drawText(QRectF(6, ligne.top() + 28, ENTETE - 12, 18), Qt::AlignCenter, genres[i]);
        p.setFont(font());
    }

    // --- clips (V1 : image + son du fichier ; A1 : vide pour l'instant, musique plus tard)
    p.save();
    p.setClipRect(QRect(ENTETE, 0, width() - ENTETE, height()));
    QColor remplissage(c.accent);
    remplissage.setAlphaF(c.sombre ? 0.30 : 0.18);
    QColor remplissageChoisi(c.accent);
    remplissageChoisi.setAlphaF(c.sombre ? 0.55 : 0.38);
    auto dessinerClip = [&](ClipPose clip, bool fantome) {
        const QRectF r = rectClip(clip);
        if (r.right() < ENTETE || r.left() > width())
            return;
        const bool choisi = clip.id == m_selection;
        QPainterPath forme;
        forme.addRoundedRect(r, 5, 5);
        if (fantome) {
            p.setPen(QPen(QColor(c.accent), 1.5, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawPath(forme);
            return;
        }
        p.fillPath(forme, choisi ? remplissageChoisi : remplissage);
        p.setPen(QPen(QColor(c.accent), choisi ? 2.2 : 1.2));
        p.drawPath(forme);
        if (r.width() > 24) {
            p.setPen(QColor(c.texte));
            const QRectF texte = r.adjusted(8, 4, -6, -4);
            p.drawText(texte, Qt::AlignLeft | Qt::AlignTop,
                       p.fontMetrics().elidedText(clip.nom, Qt::ElideRight, int(texte.width())));
            p.setPen(QColor(c.discret));
            p.drawText(texte, Qt::AlignLeft | Qt::AlignBottom,
                       p.fontMetrics().elidedText(temps::code(clip.duree(), ips), Qt::ElideRight, int(texte.width())));
        }
    };
    for (const ClipPose &clip : std::as_const(m_clips)) {
        ClipPose montre = clip;
        if (clip.id == m_idGeste && m_bouge && m_apercu >= 0) {
            if (m_geste == Geste::Deplacer) {
                dessinerClip(clip, true); // place d'origine en pointillé
                montre.debut = m_apercu;
            } else if (m_geste == Geste::RognerGauche) {
                montre.entree += m_apercu - clip.debut;
                montre.debut = m_apercu;
            } else if (m_geste == Geste::RognerDroite) {
                montre.sortie = clip.entree + (m_apercu - clip.debut) - 1;
            }
        }
        if (clip.id != m_idGeste || !m_bouge || m_geste != Geste::Deplacer)
            dessinerClip(montre, false);
    }
    if (m_geste == Geste::Deplacer && m_bouge && m_apercu >= 0) // le clip déplacé, par-dessus les autres
        if (const ClipPose *clip0 = clip(m_idGeste)) {
            ClipPose montre = *clip0;
            montre.debut = m_apercu;
            dessinerClip(montre, false);
        }
    // repère magnétique atteint
    if (m_repere >= 0 && m_bouge) {
        p.setPen(QPen(QColor(c.texte), 1, Qt::DashLine));
        const double x = xDe(m_repere);
        p.drawLine(QPointF(x, REGLE), QPointF(x, height() - BARRE - 2));
    }
    p.restore();

    // --- règle : un repère tous les « pas » choisis selon le zoom
    p.save();
    p.setClipRect(QRect(ENTETE, 0, width() - ENTETE, REGLE + 2));
    // pas possibles : quelques images, puis des secondes entières (repères toujours « ronds »)
    const int parSeconde = std::max(1, int(std::lround(ips)));
    QVector<int> pas = {1, 2, 5, 10};
    for (int s : {1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600})
        pas << s * parSeconde;
    int pasImages = pas.last();
    for (int n : std::as_const(pas))
        if (n < parSeconde || n % parSeconde == 0)
            if (n * m_pixelsParImage >= 90) {
                pasImages = n;
                break;
            }
    const int premier = std::max(0, imageA(ENTETE) - pasImages) / pasImages * pasImages;
    QFont petite = font();
    petite.setPointSizeF(petite.pointSizeF() * 0.8);
    p.setFont(petite);
    for (int image = premier; xDe(image) < width(); image += pasImages) {
        const double x = xDe(image);
        p.setPen(QColor(c.bordure));
        p.drawLine(QPointF(x, REGLE - 8), QPointF(x, REGLE));
        for (int k = 1; k < 5; ++k) { // petits repères intermédiaires
            const double xk = x + k * pasImages * m_pixelsParImage / 5;
            p.drawLine(QPointF(xk, REGLE - 4), QPointF(xk, REGLE));
        }
        p.setPen(QColor(c.discret));
        p.drawText(QPointF(x + 4, REGLE - 10), temps::code(image, ips));
    }
    p.restore();

    // --- tête de lecture
    const double x = xDe(m_tete);
    if (x >= ENTETE - 1 && x <= width()) {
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

void LigneTemps::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const Touche t = toucheA(e->position());
    m_appui = e->position();
    m_bouge = false;
    m_apercu = -1;
    m_repere = -1;
    m_geste = t.geste;
    m_idGeste = t.id;
    if (t.geste == Geste::Aucun)
        return;
    if (t.geste == Geste::Tete) {
        choisir(0);
        m_moteur->avancer(0); // met en pause si besoin
        m_tete = imageA(e->position().x());
        m_moteur->allerA(m_tete);
        update();
        return;
    }
    choisir(t.id);
    if (const ClipPose *c = clip(t.id))
        m_decalage = imageA(e->position().x()) - c->debut;
}

void LigneTemps::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton)) {
        // survol : curseur selon ce qui est sous la souris
        const Touche t = toucheA(e->position());
        setCursor(t.geste == Geste::RognerGauche || t.geste == Geste::RognerDroite ? Qt::SizeHorCursor
                  : t.geste == Geste::Deplacer                                     ? Qt::OpenHandCursor
                                                                                   : Qt::ArrowCursor);
        return;
    }
    if (std::abs(e->position().x() - m_appui.x()) >= 3)
        m_bouge = true;
    const int image = imageA(e->position().x());
    switch (m_geste) {
    case Geste::Tete:
        m_tete = image;
        m_moteur->allerA(m_tete); // on « frotte » la tête de lecture
        update();
        break;
    case Geste::Deplacer:
        if (m_bouge) {
            setCursor(Qt::ClosedHandCursor);
            const ClipPose *c = clip(m_idGeste);
            if (!c)
                break;
            int debut = std::max(0, image - m_decalage);
            // l'un ou l'autre bord du clip s'aimante
            int repDebut = -1, repFin = -1;
            const int aDebut = aimanter(debut, c->id, &repDebut);
            const int aFin = aimanter(debut + c->duree(), c->id, &repFin);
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
            update();
        }
        break;
    case Geste::RognerGauche:
    case Geste::RognerDroite: {
        m_bouge = true;
        const bool gauche = m_geste == Geste::RognerGauche;
        int pos = aimanter(image, m_idGeste, &m_repere);
        m_apercu = m_moteur->rognageAutorise(m_idGeste, gauche, pos);
        if (m_apercu != pos)
            m_repere = -1;
        update();
        break;
    }
    default:
        break;
    }
}

void LigneTemps::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const Geste geste = m_geste;
    const int id = m_idGeste, apercu = m_apercu;
    const bool bouge = m_bouge;
    m_geste = Geste::Aucun;
    m_idGeste = 0;
    m_apercu = m_repere = -1;
    m_bouge = false;
    setCursor(Qt::ArrowCursor);
    if (bouge && apercu >= 0) {
        if (geste == Geste::Deplacer)
            m_moteur->deplacer(id, apercu);
        else if (geste == Geste::RognerGauche)
            m_moteur->rogner(id, true, apercu);
        else if (geste == Geste::RognerDroite)
            m_moteur->rogner(id, false, apercu);
    }
    update();
}

void LigneTemps::leaveEvent(QEvent *)
{
    if (m_geste == Geste::Aucun)
        setCursor(Qt::ArrowCursor);
}

void LigneTemps::wheelEvent(QWheelEvent *e)
{
    const int pas = e->angleDelta().y() != 0 ? e->angleDelta().y() : e->angleDelta().x();
    if (e->modifiers() & Qt::ControlModifier)
        zoomer(pas > 0 ? 1.25 : 0.8);
    else
        m_defilement->setValue(m_defilement->value() - pas);
    e->accept();
}
