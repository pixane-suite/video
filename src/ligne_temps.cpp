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
} // namespace

LigneTemps::LigneTemps(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    setMinimumHeight(REGLE + 2 * (PISTE + ESPACE) + BARRE + 12);
    setMouseTracking(false);
    setFocusPolicy(Qt::ClickFocus);
    m_defilement = new QScrollBar(Qt::Horizontal, this);
    connect(m_defilement, &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));

    connect(m_moteur, &Moteur::montageChange, this, [this] {
        const bool premier = m_clips.isEmpty();
        m_clips = m_moteur->clipsV1();
        if (premier)
            ajusterAuMontage();
        majDefilement();
        update();
    });
    connect(m_moteur, &Moteur::imagePrete, this, [this](const QImage &, int position) {
        if (position != m_tete) {
            m_tete = position;
            if (m_moteur->enLecture())
                suivreTete();
            update();
        }
    });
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
    return std::max(0, int(std::floor((x - ENTETE + m_defilement->value()) / m_pixelsParImage)));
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
    struct Piste { QString nom; QString icone; };
    const Piste pistes[] = {{QStringLiteral("V1"), tr("Vidéo")}, {QStringLiteral("A1"), tr("Son")}};
    for (int i = 0; i < 2; ++i) {
        const QRectF ligne(0, REGLE + ESPACE + i * (PISTE + ESPACE), width(), PISTE);
        QPainterPath fond;
        fond.addRoundedRect(ligne.adjusted(ENTETE, 0, -4, 0), 6, 6);
        p.fillPath(fond, QColor(c.panneau));
        p.setPen(QColor(c.bordure));
        p.drawPath(fond);
        // nom de la piste
        QPainterPath etiquette;
        etiquette.addRoundedRect(QRectF(6, ligne.top(), ENTETE - 12, PISTE), 6, 6);
        p.fillPath(etiquette, QColor(c.pastille));
        p.setPen(QColor(c.texte));
        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRectF(6, ligne.top() + 8, ENTETE - 12, 20), Qt::AlignCenter, pistes[i].nom);
        f.setBold(false);
        f.setPointSizeF(f.pointSizeF() * 0.8);
        p.setFont(f);
        p.setPen(QColor(c.discret));
        p.drawText(QRectF(6, ligne.top() + 28, ENTETE - 12, 18), Qt::AlignCenter, pistes[i].icone);
        p.setFont(font());
    }

    // --- clips (V1 : image + son du fichier ; A1 : vide pour l'instant, musique plus tard)
    p.save();
    p.setClipRect(QRect(ENTETE, 0, width() - ENTETE, height()));
    const QRectF ligneV1(0, REGLE + ESPACE, width(), PISTE);
    QColor remplissage(c.accent);
    remplissage.setAlphaF(c.sombre ? 0.35 : 0.22);
    for (const ClipPose &clip : std::as_const(m_clips)) {
        const QRectF r(xDe(clip.debut) + 1, ligneV1.top() + 3, std::max(2.0, clip.duree * m_pixelsParImage - 2),
                       PISTE - 6);
        if (r.right() < ENTETE || r.left() > width())
            continue;
        QPainterPath forme;
        forme.addRoundedRect(r, 5, 5);
        p.fillPath(forme, remplissage);
        p.setPen(QPen(QColor(c.accent), 1.2));
        p.drawPath(forme);
        if (r.width() > 24) {
            p.setPen(QColor(c.texte));
            const QRectF texte = r.adjusted(8, 4, -6, -4);
            p.drawText(texte, Qt::AlignLeft | Qt::AlignTop,
                       p.fontMetrics().elidedText(clip.nom, Qt::ElideRight, int(texte.width())));
            p.setPen(QColor(c.discret));
            p.drawText(texte, Qt::AlignLeft | Qt::AlignBottom,
                       p.fontMetrics().elidedText(temps::code(clip.duree, ips), Qt::ElideRight, int(texte.width())));
        }
    }
    p.restore();

    // --- règle : un repère tous les « pas » choisis selon le zoom
    p.save();
    p.setClipRect(QRect(ENTETE, 0, width() - ENTETE, REGLE + 2));
    const double pasSecondes[] = {1.0 / ips, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600};
    double pas = 3600;
    for (double s : pasSecondes)
        if (s * ips * m_pixelsParImage >= 90) {
            pas = s;
            break;
        }
    const int pasImages = std::max(1, int(std::lround(pas * ips)));
    const int premier = imageA(ENTETE) / pasImages * pasImages;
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
    if (e->button() == Qt::LeftButton && e->position().x() >= ENTETE && e->position().y() < height() - BARRE) {
        m_moteur->avancer(0); // met en pause si besoin
        m_tete = imageA(e->position().x());
        m_moteur->allerA(m_tete);
        update();
    }
}

void LigneTemps::mouseMoveEvent(QMouseEvent *e)
{
    if ((e->buttons() & Qt::LeftButton) && e->position().x() >= ENTETE) {
        m_tete = imageA(e->position().x());
        m_moteur->allerA(m_tete); // on « frotte » la tête de lecture
        update();
    }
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
