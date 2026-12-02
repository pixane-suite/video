#include "cadreur.h"

#include "moniteur.h"
#include "titres.h"

#include <QContextMenuEvent>
#include <QJsonDocument>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

Cadreur::Cadreur(Moteur *moteur, EcranVideo *ecran)
    : QWidget(ecran)
    , m_moteur(moteur)
    , m_ecran(ecran)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setGeometry(ecran->rect());
    ecran->installEventFilter(this);
    m_envoi.setSingleShot(true);
    m_envoi.setInterval(70); // pendant le glisser : l'aperçu suit sans recalculer à chaque pixel
    connect(&m_envoi, &QTimer::timeout, this, &Cadreur::envoyer);
    connect(m_moteur, &Moteur::imagePrete, this, &Cadreur::maj);
    connect(m_moteur, &Moteur::montageChange, this, &Cadreur::maj);
    connect(m_moteur, &Moteur::lectureChangee, this, &Cadreur::maj);
}

bool Cadreur::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_ecran && e->type() == QEvent::Resize)
        setGeometry(m_ecran->rect());
    return QWidget::eventFilter(o, e);
}

void Cadreur::setClip(int id)
{
    m_clip = id;
    m_prise = Aucune;
    maj();
}

void Cadreur::setRecadrer(bool oui)
{
    if (m_recadrer == oui)
        return;
    m_recadrer = oui;
    emit recadrerChange(oui);
    maj();
}

bool Cadreur::actif() const
{
    if (!m_clip || m_moteur->enLecture() || m_ecran->image().isNull())
        return false;
    const ClipPose c = m_moteur->clip(m_clip);
    if (c.id != m_clip || c.estSon)
        return false;
    const int pos = m_moteur->position();
    return pos >= c.debut && pos < c.fin();
}

void Cadreur::maj()
{
    const bool a = actif() || m_prise != Aucune;
    setAttribute(Qt::WA_TransparentForMouseEvents, !a);
    if (!a)
        unsetCursor();
    update();
}

bool Cadreur::mouvementAnime(const Effets &e) const
{
    return e.anime || e.aDesCles(QStringLiteral("zoom")) || e.aDesCles(QStringLiteral("x")) || e.aDesCles(QStringLiteral("y"));
}

QRectF Cadreur::boiteTitre(const ClipPose &c) const
{
    if (c.titre.estParticules() || c.titre.estVisualiseur())
        return QRectF(0, 0, 1, 1);
    const QString cle = QString::fromUtf8(QJsonDocument(c.titre.versJson()).toJson(QJsonDocument::Compact))
                        + QString::number(c.duree());
    if (m_boites.contains(cle))
        return m_boites.value(cle);
    // le titre au milieu du clip (tout est arrivé), en petit
    const QSize t(384, std::max(1, int(std::lround(384 / std::max(0.1, m_moteur->rapportAffichage())))));
    const QImage im = titres::apercu(c.titre, t, m_moteur->ips(), std::max(2, c.duree()), c.duree() / 2);
    int x0 = im.width(), y0 = im.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < im.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x)
            if (qAlpha(l[x]) > 16) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = y;
            }
    }
    const QRectF r = x1 >= x0 && !im.isNull()
                         ? QRectF(double(x0) / im.width(), double(y0) / im.height(), double(x1 - x0 + 1) / im.width(),
                                  double(y1 - y0 + 1) / im.height())
                         : QRectF(0, 0, 1, 1);
    if (m_boites.size() > 200)
        m_boites.clear();
    m_boites.insert(cle, r);
    return r;
}

bool Cadreur::zones(QRectF &image, QRectF &visible) const
{
    if (!actif() && m_prise == Aucune)
        return false;
    const ClipPose c = m_moteur->clip(m_clip);
    const Effets &e = m_prise != Aucune ? m_enCours : c.effets;
    // valeurs à l'image montrée (mouvement animé, images clés)
    const int dans = std::clamp(m_moteur->position() - c.debut, 0, std::max(0, c.duree() - 1));
    auto val = [&](const char *nom, double fixe, double fin) {
        const QString n = QString::fromLatin1(nom);
        if (e.aDesCles(n))
            return e.a(n, c.entree + dans);
        if (e.anime && c.duree() > 1)
            return fixe + (fin - fixe) * dans / (c.duree() - 1);
        return fixe;
    };
    const double k = c.estTitre ? 1 : m_moteur->facteurCadrage(e.cadrage, c.chemin);
    const double z = val("zoom", e.zoom, e.zoomFin) * k / 100;
    const QPointF centre(0.5 + val("x", e.x, e.xFin) / 100, 0.5 + val("y", e.y, e.yFin) / 100);
    double fl = 1, fh = 1; // image du clip ajustée dans celle du montage
    if (!c.estTitre) {
        const QSizeF s = m_moteur->tailleAffichee(c.chemin);
        const double am = std::max(0.01, m_moteur->rapportAffichage());
        if (!s.isEmpty()) {
            const double as = s.width() / s.height();
            if (as > am)
                fh = am / as;
            else
                fl = as / am;
        }
    }
    image = QRectF(centre.x() - fl * z / 2, centre.y() - fh * z / 2, fl * z, fh * z);
    visible = QRectF(image.left() + image.width() * e.gauche / 100, image.top() + image.height() * e.haut / 100,
                     image.width() * (100 - e.gauche - e.droite) / 100, image.height() * (100 - e.haut - e.bas) / 100);
    if (c.estTitre && !m_recadrer) {
        // le texte du titre, déplacé et agrandi comme l'image entière
        const QRectF b = boiteTitre(c);
        const QRectF t(image.left() + b.left() * image.width(), image.top() + b.top() * image.height(),
                       b.width() * image.width(), b.height() * image.height());
        visible = t.intersected(visible);
    }
    return visible.width() > 0 && visible.height() > 0;
}

QRectF Cadreur::versEcran(const QRectF &f) const
{
    const QRectF e = m_ecran->cadre();
    return {e.left() + f.left() * e.width(), e.top() + f.top() * e.height(), f.width() * e.width(), f.height() * e.height()};
}

Cadreur::Prise Cadreur::priseA(QPointF p) const
{
    QRectF image, visible;
    if (!zones(image, visible))
        return Aucune;
    const QRectF r = versEcran(visible);
    const double m = std::max(6.0, fontMetrics().height() * 0.55); // tolérance autour des poignées
    const bool g = std::abs(p.x() - r.left()) < m, d = std::abs(p.x() - r.right()) < m;
    const bool h = std::abs(p.y() - r.top()) < m, b = std::abs(p.y() - r.bottom()) < m;
    const bool dansX = p.x() > r.left() - m && p.x() < r.right() + m, dansY = p.y() > r.top() - m && p.y() < r.bottom() + m;
    if (h && g)
        return HG;
    if (h && d)
        return HD;
    if (b && g)
        return BG;
    if (b && d)
        return BD;
    if (m_recadrer) { // bords : seulement pour recadrer
        if (g && dansY)
            return G;
        if (d && dansY)
            return D;
        if (h && dansX)
            return H;
        if (b && dansX)
            return B;
    }
    return r.contains(p) ? Interieur : Aucune;
}

void Cadreur::majCurseur(Prise p)
{
    switch (p) {
    case HG:
    case BD:
        setCursor(Qt::SizeFDiagCursor);
        break;
    case HD:
    case BG:
        setCursor(Qt::SizeBDiagCursor);
        break;
    case G:
    case D:
        setCursor(Qt::SizeHorCursor);
        break;
    case H:
    case B:
        setCursor(Qt::SizeVerCursor);
        break;
    case Interieur:
        setCursor(Qt::SizeAllCursor);
        break;
    default:
        unsetCursor();
    }
}

void Cadreur::paintEvent(QPaintEvent *)
{
    QRectF image, visible;
    if (!zones(image, visible))
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setClipRect(m_ecran->cadre().adjusted(-8, -8, 8, 8));
    const QRectF ri = versEcran(image), rv = versEcran(visible);
    if (m_recadrer) {
        // ce qui sera retiré : assombri, et le bord de l'image entière en pointillés
        QPainterPath dehors;
        dehors.addRect(ri);
        QPainterPath dedans;
        dedans.addRect(rv);
        p.fillPath(dehors.subtracted(dedans), QColor(0, 0, 0, 140));
        p.setPen(QPen(QColor(255, 255, 255, 140), 1, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(ri);
    }
    // cadre bien visible sur une image claire ou sombre : noir dessous, blanc dessus
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0, 0, 0, 160), 3));
    p.drawRect(rv);
    p.setPen(QPen(Qt::white, 1.4, m_recadrer ? Qt::SolidLine : Qt::DashLine));
    p.drawRect(rv);
    const double t = std::max(7.0, fontMetrics().height() * 0.5);
    QVector<QPointF> poignees{rv.topLeft(), rv.topRight(), rv.bottomLeft(), rv.bottomRight()};
    if (m_recadrer)
        poignees << QPointF(rv.center().x(), rv.top()) << QPointF(rv.center().x(), rv.bottom())
                 << QPointF(rv.left(), rv.center().y()) << QPointF(rv.right(), rv.center().y());
    p.setPen(QPen(QColor(0, 0, 0, 180), 1));
    p.setBrush(Qt::white);
    for (const QPointF &q : std::as_const(poignees))
        p.drawRect(QRectF(q.x() - t / 2, q.y() - t / 2, t, t));
}

void Cadreur::mousePressEvent(QMouseEvent *e)
{
    const Prise pr = e->button() == Qt::LeftButton ? priseA(e->position()) : Aucune;
    if (pr == Aucune) {
        e->ignore(); // l'écran garde son zoom / son déplacement
        return;
    }
    const ClipPose c = m_moteur->clip(m_clip);
    if (!m_recadrer && mouvementAnime(c.effets)) {
        setToolTip(tr("Ce clip a un mouvement animé (Ken Burns ou images clés) : réglez-le dans PROPRIÉTÉS."));
        e->ignore();
        return;
    }
    m_effetsDepart = m_enCours = c.effets;
    zones(m_imageDepart, m_visibleDepart);
    m_depart = e->position();
    m_prise = pr;
    e->accept();
}

void Cadreur::mouseMoveEvent(QMouseEvent *e)
{
    if (m_prise == Aucune) {
        majCurseur(actif() ? priseA(e->position()) : Aucune);
        e->ignore();
        return;
    }
    const QRectF ec = m_ecran->cadre();
    if (ec.width() < 1 || ec.height() < 1)
        return;
    // déplacement en fractions de l'image du montage
    const QPointF d((e->position().x() - m_depart.x()) / ec.width(), (e->position().y() - m_depart.y()) / ec.height());
    Effets n = m_effetsDepart;
    if (!m_recadrer) {
        if (m_prise == Interieur) {
            n.x = m_effetsDepart.x + d.x() * 100;
            n.y = m_effetsDepart.y + d.y() * 100;
            // aimanté au centre de l'image et à ses bords
            const double aimant = 6.0 / ec.width() * 100;
            if (std::abs(n.x) < aimant)
                n.x = 0;
            if (std::abs(n.y) < aimant * ec.width() / ec.height())
                n.y = 0;
        } else {
            // coin : agrandir / réduire depuis le centre
            const QPointF c = versEcran(m_imageDepart).center();
            const double avant = std::hypot(m_depart.x() - c.x(), m_depart.y() - c.y());
            const double apres = std::hypot(e->position().x() - c.x(), e->position().y() - c.y());
            if (avant > 2)
                n.zoom = std::clamp(m_effetsDepart.zoom * apres / avant, 2.0, 1000.0);
            if (std::abs(n.zoom - 100) < 1.5)
                n.zoom = 100;
        }
    } else {
        const QRectF im = m_imageDepart;
        if (im.width() <= 0 || im.height() <= 0)
            return;
        const double dx = d.x() / im.width() * 100, dy = d.y() / im.height() * 100;
        const double mini = 2; // au moins 2 % de l'image gardés
        auto borne = [](double v, double maxi) { return std::clamp(v, 0.0, std::max(0.0, maxi)); };
        if (m_prise == Interieur) { // déplacer la découpe sans changer sa taille
            const double l = 100 - m_effetsDepart.gauche - m_effetsDepart.droite, h = 100 - m_effetsDepart.haut - m_effetsDepart.bas;
            n.gauche = borne(m_effetsDepart.gauche + dx, 100 - l);
            n.droite = 100 - l - n.gauche;
            n.haut = borne(m_effetsDepart.haut + dy, 100 - h);
            n.bas = 100 - h - n.haut;
        } else {
            if (m_prise == G || m_prise == HG || m_prise == BG)
                n.gauche = borne(m_effetsDepart.gauche + dx, 100 - n.droite - mini);
            if (m_prise == D || m_prise == HD || m_prise == BD)
                n.droite = borne(m_effetsDepart.droite - dx, 100 - n.gauche - mini);
            if (m_prise == H || m_prise == HG || m_prise == HD)
                n.haut = borne(m_effetsDepart.haut + dy, 100 - n.bas - mini);
            if (m_prise == B || m_prise == BG || m_prise == BD)
                n.bas = borne(m_effetsDepart.bas - dy, 100 - n.haut - mini);
        }
        auto rond = [](double &v) { v = std::round(v * 10) / 10; };
        rond(n.gauche);
        rond(n.droite);
        rond(n.haut);
        rond(n.bas);
    }
    n.x = std::round(n.x * 100) / 100;
    n.y = std::round(n.y * 100) / 100;
    n.zoom = std::round(n.zoom * 10) / 10;
    m_enCours = n;
    m_aEnvoyer = true;
    if (!m_envoi.isActive())
        m_envoi.start();
    update();
}

void Cadreur::envoyer()
{
    if (!m_aEnvoyer)
        return;
    m_aEnvoyer = false;
    m_moteur->reglerEffets(m_clip, m_enCours);
}

void Cadreur::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_prise == Aucune) {
        e->ignore();
        return;
    }
    m_envoi.stop();
    envoyer();
    m_prise = Aucune;
    maj();
}

void Cadreur::mouseDoubleClickEvent(QMouseEvent *e)
{
    e->ignore(); // double-clic : aperçu agrandi, comme sans cadre
}

void Cadreur::contextMenuEvent(QContextMenuEvent *e)
{
    if (priseA(e->pos()) == Aucune) {
        e->ignore();
        return;
    }
    const ClipPose c = m_moteur->clip(m_clip);
    QMenu menu(this);
    QAction *recadrer = menu.addAction(tr("Recadrer à la souris"));
    recadrer->setCheckable(true);
    recadrer->setChecked(m_recadrer);
    menu.addSeparator();
    QAction *place = menu.addAction(tr("Remettre à sa place (taille et position d'origine)"));
    place->setEnabled(std::abs(c.effets.zoom - 100) > 0.01 || std::abs(c.effets.x) > 0.01 || std::abs(c.effets.y) > 0.01);
    QAction *sansRecadrage = menu.addAction(tr("Enlever le recadrage"));
    sansRecadrage->setEnabled(c.effets.recadre());
    QAction *choix = menu.exec(e->globalPos());
    Effets n = c.effets;
    if (choix == recadrer) {
        setRecadrer(!m_recadrer);
        return;
    }
    if (choix == place) {
        n.zoom = 100;
        n.x = n.y = 0;
    } else if (choix == sansRecadrage) {
        n.gauche = n.droite = n.haut = n.bas = 0;
    } else {
        return;
    }
    m_moteur->reglerEffets(m_clip, n);
}
