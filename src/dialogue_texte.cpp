#include "dialogue_texte.h"

#include "dossiers.h"
#include "modeles_ia.h"
#include "recherche_textes.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QToolButton>
#include <QWheelEvent>

#include <cmath>
#include <functional>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineF>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

// Image avec les zones : glisser pour tracer un rectangle (ou déplacer celui sous la souris, ou tirer un de ses coins),
// clic droit (ou Suppr) pour en retirer un ; roulette : zoom sous la souris, bouton du milieu ou Espace : déplacer la vue.
class VueZones : public QWidget
{
public:
    explicit VueZones(QWidget *parent)
        : QWidget(parent)
    {
        setMinimumSize(480, 270);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
    }
    QImage image;
    QVector<QRectF> zones; // fractions de l'image
    QVector<QRectF> deja;  // déjà enlevés (gris, on n'y touche pas)
    QVector<QImage> dejaPeint; // zones peintes déjà enlevées (gris)
    int choisie = -1;
    enum Outil { Rectangle, Pinceau, Gomme };
    Outil outil = Rectangle;
    double taille = 0.03; // diamètre du pinceau, en part de la largeur de l'image
    // zone peinte : toute l'image (1920 de large au plus), l'opacité dit ce qui est peint
    QImage peint;
    std::function<void()> emit_taille = [] {}; // la taille a changé (Ctrl + molette)
    std::function<void()> emit_zoom = [] {};
    std::function<void()> emit_choix = [] {}; // cadres ou peinture changés
    QImage suivi;             // masque de l'élément suivi (rouge)
    bool sansChoix = false;   // autre image que celle où l'élément est montré : cadres et peinture cachés

    // ---- zoom : 1 = toute l'image dans la vue
    double zoom() const { return m_zoom; }
    double echelle() const // pixels de l'écran par pixel de l'image
    {
        return image.isNull() ? 1.0 : cadreImage().width() * devicePixelRatioF() / image.width();
    }
    void reglerZoom(double z, QPointF ancre)
    {
        const double maxi = image.isNull() ? 8.0 : std::max(8.0, 8.0 * image.width() / std::max(1.0, ajuste().width()));
        const QPointF f = fractionLibre(ancre);
        m_zoom = std::clamp(z, 1.0, maxi);
        const QSizeF t = ajuste() * m_zoom;
        // le point sous la souris ne bouge pas
        m_centre = QPointF(f.x() - (ancre.x() - width() / 2.0) / t.width(), f.y() - (ancre.y() - height() / 2.0) / t.height());
        borner();
        emit_zoom();
        update();
    }
    void ajuster()
    {
        m_zoom = 1;
        m_centre = QPointF(0.5, 0.5);
        emit_zoom();
        update();
    }
    void zoomReel() // un pixel de l'image = un pixel de l'écran
    {
        if (!image.isNull())
            reglerZoom(image.width() / devicePixelRatioF() / std::max(1.0, ajuste().width()), rect().center());
    }

    void reprendre(const QImage &gris) // zone peinte d'avant (gris, blanc = zone)
    {
        if (gris.isNull())
            return;
        peint = teinte(gris, Qt::white, true);
    }
    void preparerPeinture()
    {
        if (image.isNull())
            return;
        const int l = std::clamp(image.width(), 640, 1920);
        const QSize t(l, std::max(1, int(std::lround(double(l) * image.height() / image.width()))));
        if (peint.size() != t) {
            QImage n(t, QImage::Format_ARGB32_Premultiplied);
            n.fill(Qt::transparent);
            if (!peint.isNull()) {
                QPainter p(&n);
                p.drawImage(n.rect(), peint);
            }
            peint = n;
        }
    }
    bool rienDePeint() const
    {
        if (peint.isNull())
            return true;
        for (int y = 0; y < peint.height(); ++y) {
            const QRgb *l = reinterpret_cast<const QRgb *>(peint.constScanLine(y));
            for (int x = 0; x < peint.width(); ++x)
                if (qAlpha(l[x]) > 127)
                    return false;
        }
        return true;
    }
    QImage peintGris() const // blanc = zone
    {
        if (rienDePeint())
            return {};
        QImage g(peint.size(), QImage::Format_Grayscale8);
        for (int y = 0; y < peint.height(); ++y) {
            const QRgb *l = reinterpret_cast<const QRgb *>(peint.constScanLine(y));
            uchar *d = g.scanLine(y);
            for (int x = 0; x < peint.width(); ++x)
                d[x] = qAlpha(l[x]) > 127 ? 255 : 0;
        }
        return g;
    }
    void peindre(QPointF de, QPointF a)
    {
        preparerPeinture();
        if (peint.isNull())
            return;
        QPainter p(&peint);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setCompositionMode(outil == Gomme ? QPainter::CompositionMode_Clear : QPainter::CompositionMode_Source);
        const QPointF u = versFraction(de), v = versFraction(a);
        p.setPen(QPen(Qt::white, std::max(1.0, taille * peint.width()), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(u.x() * peint.width(), u.y() * peint.height()), QPointF(v.x() * peint.width(), v.y() * peint.height()));
        update();
    }
    // image colorée d'un masque (opacité, ou gris blanc = zone)
    static QImage teinte(const QImage &masque, QColor c, bool gris)
    {
        QImage r(masque.size(), QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < masque.height(); ++y) {
            QRgb *d = reinterpret_cast<QRgb *>(r.scanLine(y));
            for (int x = 0; x < masque.width(); ++x) {
                const bool dedans = gris ? qGray(masque.pixel(x, y)) > 127 : qAlpha(masque.pixel(x, y)) > 127;
                d[x] = dedans ? qPremultiply(c.rgba()) : 0;
            }
        }
        return r;
    }

    QSizeF ajuste() const
    {
        QSizeF t = image.isNull() ? QSizeF(16, 9) : QSizeF(image.size());
        t.scale(size(), Qt::KeepAspectRatio);
        return t;
    }
    QRectF cadreImage() const
    {
        if (image.isNull())
            return rect();
        const QSizeF t = ajuste() * m_zoom;
        return QRectF(QPointF(width() / 2.0 - m_centre.x() * t.width(), height() / 2.0 - m_centre.y() * t.height()), t);
    }
    QPointF fractionLibre(QPointF p) const
    {
        const QRectF c = cadreImage();
        return {(p.x() - c.left()) / c.width(), (p.y() - c.top()) / c.height()};
    }
    void borner() // l'image couvre toujours la place de l'image entière : le point sous la souris reste en place
    {
        const double m = 0.5 / std::max(1.0, m_zoom);
        m_centre = QPointF(std::clamp(m_centre.x(), m, 1 - m), std::clamp(m_centre.y(), m, 1 - m));
    }
    int coinA(QPointF p) const // coin de la zone choisie sous la souris (0 à 3), -1 sinon
    {
        if (choisie < 0 || choisie >= zones.size())
            return -1;
        const QRectF r = versEcran(zones[choisie]);
        const QPointF c[4] = {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()};
        for (int i = 0; i < 4; ++i)
            if (QLineF(c[i], p).length() < 8)
                return i;
        return -1;
    }
    QPointF versFraction(QPointF p) const
    {
        const QRectF c = cadreImage();
        return {std::clamp((p.x() - c.left()) / c.width(), 0.0, 1.0), std::clamp((p.y() - c.top()) / c.height(), 0.0, 1.0)};
    }
    QRectF versEcran(const QRectF &z) const
    {
        const QRectF c = cadreImage();
        return {c.left() + z.left() * c.width(), c.top() + z.top() * c.height(), z.width() * c.width(), z.height() * c.height()};
    }
    int zoneA(QPointF p) const
    {
        for (int i = int(zones.size()) - 1; i >= 0; --i)
            if (versEcran(zones[i]).contains(p))
                return i;
        return -1;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().color(QPalette::Base));
        if (!image.isNull()) {
            const QRectF c = cadreImage();
            p.setRenderHint(QPainter::SmoothPixmapTransform, c.width() < image.width() * 2.0);
            // seulement la partie visible de l'image
            const QRectF vu = c.intersected(QRectF(rect()));
            const double kx = image.width() / c.width(), ky = image.height() / c.height();
            p.drawImage(vu, image,
                        QRectF((vu.left() - c.left()) * kx, (vu.top() - c.top()) * ky, vu.width() * kx, vu.height() * ky));
        }
        p.setRenderHint(QPainter::Antialiasing);
        const QColor accent = palette().color(QPalette::Highlight);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        for (const QImage &d : std::as_const(dejaPeint))
            p.drawImage(cadreImage(), d);
        if (!suivi.isNull())
            p.drawImage(cadreImage(), suivi);
        if (!peint.isNull() && !sansChoix) {
            QImage couleur = peint;
            {
                QPainter q(&couleur);
                q.setCompositionMode(QPainter::CompositionMode_SourceIn);
                QColor c = accent;
                c.setAlpha(120);
                q.fillRect(couleur.rect(), c);
            }
            p.drawImage(cadreImage(), couleur);
        }
        for (const QRectF &z : std::as_const(deja)) {
            const QRectF r = versEcran(z);
            p.fillRect(r, QColor(128, 128, 128, 70));
            p.setPen(QPen(QColor(160, 160, 160), 1.5, Qt::DashLine));
            p.drawRect(r);
        }
        for (int i = 0; i < zones.size() && !sansChoix; ++i) {
            const QRectF r = versEcran(zones[i]);
            QColor fond = accent;
            fond.setAlpha(i == choisie ? 90 : 50);
            p.fillRect(r, fond);
            p.setPen(QPen(i == choisie ? Qt::white : accent, 2));
            p.drawRect(r);
            if (i == choisie && outil == Rectangle) // coins à tirer
                for (const QPointF &c : {r.topLeft(), r.topRight(), r.bottomRight(), r.bottomLeft()})
                    p.fillRect(QRectF(c - QPointF(4, 4), QSizeF(8, 8)), Qt::white);
        }
        if (m_trace && outil == Rectangle) {
            p.setPen(QPen(Qt::white, 1.5, Qt::DashLine));
            p.drawRect(QRectF(m_depart, m_actuel).normalized());
        }
        if (outil != Rectangle && underMouse()) { // taille du pinceau sous la souris
            const double r = taille * cadreImage().width() / 2;
            p.setPen(QPen(Qt::white, 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(m_actuel, r, r);
            p.setPen(QPen(Qt::black, 1.2, Qt::DotLine));
            p.drawEllipse(m_actuel, r, r);
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        setFocus();
        if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && m_espace)) {
            m_glisse = true;
            m_actuel = e->position();
            setCursor(Qt::ClosedHandCursor);
            return;
        }
        const int z = zoneA(e->position());
        if (e->button() == Qt::RightButton) {
            if (z >= 0) {
                zones.removeAt(z);
                choisie = -1;
                emit_choix();
                update();
            }
            return;
        }
        if (e->button() != Qt::LeftButton)
            return;
        m_depart = m_actuel = e->position();
        if (outil != Rectangle) {
            m_trace = true;
            peindre(m_actuel, m_actuel);
            return;
        }
        m_coin = coinA(e->position());
        if (m_coin >= 0 || z >= 0) { // tirer un coin, ou déplacer la zone
            if (m_coin < 0)
                choisie = z;
            m_deplace = true;
            m_origine = zones[choisie];
            update();
            return;
        }
        choisie = -1;
        m_trace = true;
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPointF avant = m_actuel;
        m_actuel = e->position();
        if (m_glisse) {
            const QSizeF t = ajuste() * m_zoom;
            m_centre -= QPointF((m_actuel.x() - avant.x()) / t.width(), (m_actuel.y() - avant.y()) / t.height());
            borner();
            update();
            return;
        }
        if (m_deplace && choisie >= 0 && choisie < zones.size()) {
            const QPointF d = fractionLibre(m_actuel) - fractionLibre(m_depart);
            QRectF r = m_origine;
            if (m_coin < 0) {
                r.moveTo(std::clamp(r.x() + d.x(), 0.0, 1 - r.width()), std::clamp(r.y() + d.y(), 0.0, 1 - r.height()));
            } else {
                const QPointF f = versFraction(m_actuel);
                const double petit = 0.001;
                if (m_coin == 0 || m_coin == 3)
                    r.setLeft(std::min(f.x(), r.right() - petit));
                else
                    r.setRight(std::max(f.x(), r.left() + petit));
                if (m_coin <= 1)
                    r.setTop(std::min(f.y(), r.bottom() - petit));
                else
                    r.setBottom(std::max(f.y(), r.top() + petit));
            }
            zones[choisie] = r;
            update();
            return;
        }
        if (m_trace && outil != Rectangle)
            peindre(avant, m_actuel);
        else
            update();
        const int c = outil == Rectangle ? coinA(e->position()) : -1;
        setCursor(m_espace               ? Qt::OpenHandCursor
                  : outil != Rectangle   ? Qt::BlankCursor
                  : c == 0 || c == 2     ? Qt::SizeFDiagCursor
                  : c == 1 || c == 3     ? Qt::SizeBDiagCursor
                  : zoneA(m_actuel) >= 0 ? Qt::SizeAllCursor
                                         : Qt::CrossCursor);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_glisse) {
            m_glisse = false;
            unsetCursor();
            return;
        }
        if (e->button() != Qt::LeftButton)
            return;
        if (m_deplace)
            emit_choix();
        m_deplace = false;
        m_coin = -1;
        if (!m_trace)
            return;
        m_trace = false;
        if (outil != Rectangle) {
            emit_choix();
            return;
        }
        const QRectF r = QRectF(versFraction(m_depart), versFraction(e->position())).normalized();
        const QRectF ecran = versEcran(r);
        if (ecran.width() >= 4 && ecran.height() >= 4 && r.width() > 0.001 && r.height() > 0.001) {
            zones << r;
            choisie = int(zones.size()) - 1;
            emit_choix();
        }
        update();
    }
    void leaveEvent(QEvent *) override { update(); }
    void wheelEvent(QWheelEvent *e) override // molette : zoom sous la souris ; avec Ctrl : taille du pinceau
    {
        const double pas = e->angleDelta().y() / 120.0;
        if (pas == 0)
            return;
        if (e->modifiers() & Qt::ControlModifier) {
            if (outil != Rectangle) {
                taille = std::clamp(taille * std::pow(1.15, pas), 0.002, 0.2);
                emit_taille();
                update();
            }
        } else {
            reglerZoom(m_zoom * std::pow(1.25, pas), e->position());
        }
        e->accept();
    }
    void resizeEvent(QResizeEvent *) override
    {
        borner();
        emit_zoom();
    }
    void keyReleaseEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) {
            m_espace = false;
            unsetCursor();
        }
        QWidget::keyReleaseEvent(e);
    }
    void focusOutEvent(QFocusEvent *) override { m_espace = false; }
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Space) {
            m_espace = true;
            setCursor(m_glisse ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
            return;
        }
        if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && choisie >= 0 && choisie < zones.size()) {
            zones.removeAt(choisie);
            choisie = -1;
            emit_choix();
            update();
            return;
        }
        QWidget::keyPressEvent(e);
    }

private:
    bool m_trace = false, m_glisse = false, m_espace = false, m_deplace = false;
    int m_coin = -1;
    double m_zoom = 1;
    QPointF m_centre{0.5, 0.5}; // point de l'image au milieu de la vue (fraction)
    QPointF m_depart, m_actuel;
    QRectF m_origine; // zone déplacée, avant
};

// Partie à traiter, sous la glissière du temps : bande de couleur du début à la fin, dont les bouts se tirent.
class BarrePartie : public QWidget
{
public:
    explicit BarrePartie(QWidget *parent)
        : QWidget(parent)
    {
        setFixedHeight(std::max(12, fontMetrics().height() * 3 / 4));
        setMouseTracking(true);
    }
    int maxi = 1, debut = 0, fin = 1;
    std::function<void(int, int)> change = [](int, int) {};

protected:
    static constexpr int MARGE = 8;
    double x(int i) const { return MARGE + double(i) / std::max(1, maxi) * (width() - 2 * MARGE); }
    int image(double px) const
    {
        return std::clamp(int(std::lround((px - MARGE) / std::max(1, width() - 2 * MARGE) * maxi)), 0, maxi);
    }
    int bout(double px) const // 1 = début, 2 = fin, 0 = aucun
    {
        const double a = std::abs(px - x(debut)), b = std::abs(px - x(fin));
        if (std::min(a, b) > 10)
            return 0;
        return a < b || (a == b && px < x(debut)) ? 1 : 2;
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF fond(MARGE, height() / 2.0 - 3, width() - 2 * MARGE, 6);
        p.setPen(Qt::NoPen);
        QColor c = palette().color(QPalette::WindowText);
        c.setAlpha(40);
        p.setBrush(c);
        p.drawRoundedRect(fond, 3, 3);
        p.setBrush(palette().color(QPalette::Highlight));
        p.drawRoundedRect(QRectF(x(debut), fond.top(), std::max(2.0, x(fin) - x(debut)), 6), 3, 3);
        p.setBrush(palette().color(QPalette::WindowText));
        for (int i : {debut, fin})
            p.drawRoundedRect(QRectF(x(i) - 2.5, 0, 5, height()), 2, 2);
    }
    void mousePressEvent(QMouseEvent *e) override { m_bout = bout(e->position().x()); }
    void mouseReleaseEvent(QMouseEvent *) override { m_bout = 0; }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        setCursor(m_bout || bout(e->position().x()) ? Qt::SizeHorCursor : Qt::ArrowCursor);
        const int i = image(e->position().x());
        if (m_bout == 1)
            change(std::min(i, fin), fin);
        else if (m_bout == 2)
            change(debut, std::max(i, debut));
    }

private:
    int m_bout = 0;
};

DialogueTexte::DialogueTexte(const QString &source, double t0, double t1, double seconde, double ips,
                             const QVector<texteefface::Couche> &deja, const QStringList &couches, bool element,
                             const texteefface::Couche &garde, double depart, QWidget *parent)
    : QDialog(parent)
    , m_source(source)
    , m_couches(couches)
    , m_deja(deja)
    , m_t0(std::min(t0, t1))
    , m_t1(std::max(t0, t1))
    , m_ips(ips > 0 ? ips : 25)
    , m_element(element)
{
    const bool suite = depart >= 0;
    setWindowTitle(element ? tr("Enlever un élément (IA)") : tr("Enlever un texte (IA)"));
    auto *v = new QVBoxLayout(this);
    auto *aide = new QLabel(
        suite     ? tr("Partie suivante : les cadres et la peinture sont gardés. Déplacez-les si besoin, puis choisissez la "
                         "fin de cette partie.")
        : element ? tr("Peignez l'élément à enlever (objet, tache, logo…) ou tracez un rectangle autour, avec un peu de "
                       "marge (ombre comprise), puis choisissez le début et la fin. S'il bouge, cochez « Suivre l'élément » : "
                       "un cadre autour de lui, un autre autour de son ombre, sur une seule image.")
                  : tr("Les textes trouvés sur cette image sont encadrés. Gardez ceux à enlever : un clic droit (ou Suppr) "
                       "retire un cadre ; vous pouvez tracer vos propres rectangles ou peindre sur le texte. Seul ce qui "
                       "est dans les cadres et la peinture est enlevé, du début à la fin choisis."),
        this);
    aide->setWordWrap(true);
    v->addWidget(aide);
    m_vue = new VueZones(this);
    if (suite) {
        m_vue->zones = garde.zones;
        m_vue->reprendre(garde.pinceau);
    }
    v->addWidget(m_vue, 1);

    // outils : rectangle, pinceau, gomme (et taille du pinceau, aussi à la molette)
    auto *outils = new QHBoxLayout;
    auto *groupe = new QButtonGroup(this);
    const QList<QPair<QString, QString>> noms{
        {tr("Rectangle"), tr("Tracer un cadre (le glisser le déplace, ses coins l'agrandissent)")},
        {tr("Pinceau"), tr("Peindre ce qui est à enlever (forme libre)")},
        {tr("Gomme"), tr("Effacer une partie de la peinture")}};
    outils->addWidget(new QLabel(tr("Outil :"), this));
    for (int i = 0; i < noms.size(); ++i) {
        auto *b = new QToolButton(this);
        b->setText(noms[i].first);
        b->setToolTip(noms[i].second);
        b->setCheckable(true);
        b->setChecked(i == (element ? 1 : 0));
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        groupe->addButton(b, i);
        outils->addWidget(b);
    }
    auto *tailleTexte = new QLabel(tr("Taille :"), this);
    auto *taille = new QSlider(Qt::Horizontal, this);
    taille->setRange(2, 200); // millièmes de la largeur de l'image
    taille->setValue(int(std::lround(m_vue->taille * 1000)));
    taille->setToolTip(tr("Taille du pinceau (aussi avec Ctrl + molette sur l'image)"));
    taille->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("M")) * 14);
    tailleTexte->setEnabled(element);
    taille->setEnabled(element);
    m_vue->outil = element ? VueZones::Pinceau : VueZones::Rectangle;
    outils->addSpacing(fontMetrics().horizontalAdvance(QStringLiteral("M")));
    outils->addWidget(tailleTexte);
    outils->addWidget(taille);
    outils->addStretch(1);
    auto bouton = [this](const QString &texte, const QString &bulle) {
        auto *b = new QToolButton(this);
        b->setText(texte);
        b->setToolTip(bulle);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        return b;
    };
    auto *moins = bouton(QStringLiteral("−"), tr("Voir de plus loin (molette de la souris sur l'image)"));
    auto *plus = bouton(QStringLiteral("+"), tr("Voir de plus près (molette de la souris sur l'image)"));
    auto *ajuster = bouton(tr("Toute l'image"), tr("Voir toute l'image"));
    auto *reel = bouton(QStringLiteral("100 %"), tr("Un pixel de la vidéo = un pixel de l'écran"));
    auto *pourcent = new QLabel(this);
    pourcent->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("0000 %")));
    pourcent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    outils->addWidget(new QLabel(tr("Zoom :"), this));
    for (QWidget *w : {static_cast<QWidget *>(moins), static_cast<QWidget *>(pourcent), static_cast<QWidget *>(plus),
                       static_cast<QWidget *>(ajuster), static_cast<QWidget *>(reel)})
        outils->addWidget(w);
    connect(moins, &QToolButton::clicked, this, [this] { m_vue->reglerZoom(m_vue->zoom() / 1.5, m_vue->rect().center()); });
    connect(plus, &QToolButton::clicked, this, [this] { m_vue->reglerZoom(m_vue->zoom() * 1.5, m_vue->rect().center()); });
    connect(ajuster, &QToolButton::clicked, this, [this] { m_vue->ajuster(); });
    connect(reel, &QToolButton::clicked, this, [this] { m_vue->zoomReel(); });
    m_vue->setToolTip(tr("Molette : zoom · bouton du milieu ou Espace + glisser : déplacer la vue"));
    m_vue->emit_zoom = [this, pourcent] { pourcent->setText(QStringLiteral("%1 %").arg(std::lround(m_vue->echelle() * 100))); };
    v->addLayout(outils);
    connect(groupe, &QButtonGroup::idClicked, this, [this, taille, tailleTexte](int id) {
        m_vue->outil = VueZones::Outil(id);
        taille->setEnabled(id != 0);
        tailleTexte->setEnabled(id != 0);
        m_vue->update();
    });
    connect(taille, &QSlider::valueChanged, this, [this](int x) {
        m_vue->taille = x / 1000.0;
        m_vue->update();
    });
    m_vue->emit_taille = [this, taille] {
        const QSignalBlocker b(taille);
        taille->setValue(int(std::lround(m_vue->taille * 1000)));
    };
    if (!deja.isEmpty()) {
        auto *gris = new QLabel(tr("En gris : ce qui est déjà enlevé (et le restera). Le nouveau choix s'y ajoute."), this);
        gris->setObjectName("discret");
        gris->setWordWrap(true);
        v->addWidget(gris);
    }

    // l'image montrée, et la partie à traiter juste en dessous
    const int derniere = std::max(1, int(std::lround((m_t1 - m_t0) * m_ips)));
    m_debut = suite ? std::clamp(int(std::lround((depart - m_t0) * m_ips)), 0, derniere) : 0;
    m_fin = derniere;
    auto *grille = new QGridLayout;
    m_temps = new QSlider(Qt::Horizontal, this);
    m_temps->setRange(0, derniere);
    m_temps->setPageStep(std::max(1, int(std::lround(m_ips))));
    m_temps->setValue(int(std::lround((std::clamp(seconde, m_t0, m_t1) - m_t0) * m_ips)));
    m_temps->setToolTip(tr("Autre image du clip (si le texte n'est pas encore là sur celle-ci)"));
    m_heure = new QLabel(this);
    auto *avant = bouton(QStringLiteral("◀"), tr("Image précédente"));
    auto *apres = bouton(QStringLiteral("▶"), tr("Image suivante"));
    grille->addWidget(new QLabel(tr("Image :"), this), 0, 0);
    grille->addWidget(avant, 0, 1);
    grille->addWidget(m_temps, 0, 2);
    grille->addWidget(apres, 0, 3);
    grille->addWidget(m_heure, 0, 4);
    m_barre = new BarrePartie(this);
    m_barre->maxi = derniere;
    m_barre->setToolTip(tr("Partie à traiter : tirez le début ou la fin"));
    grille->addWidget(new QLabel(tr("Partie :"), this), 1, 0);
    grille->addWidget(m_barre, 1, 2);
    grille->setColumnStretch(2, 1);
    v->addLayout(grille);
    auto *ligne = new QHBoxLayout;
    auto *ici0 = new QPushButton(tr("Début ici"), this);
    ici0->setToolTip(tr("La partie à traiter commence à l'image montrée"));
    auto *ici1 = new QPushButton(tr("Fin ici"), this);
    ici1->setToolTip(tr("La partie à traiter finit à l'image montrée (comprise)"));
    auto *clip = new QPushButton(tr("Tout le clip"), this);
    m_partie = new QLabel(this);
    ligne->addWidget(ici0);
    ligne->addWidget(ici1);
    ligne->addWidget(clip);
    ligne->addWidget(m_partie, 1);
    auto *chercher = new QPushButton(tr("Chercher les textes sur cette image"), this);
    chercher->setVisible(!element);
    m_partout = new QPushButton(tr("Chercher dans tout le clip"), this);
    m_partout->setToolTip(tr("Parcourt tout le clip et montre la liste des textes, avec leur début et leur fin"));
    m_partout->setVisible(!element);
    connect(m_partout, &QPushButton::clicked, this, &DialogueTexte::chercherPartout);
    auto *tout = new QPushButton(tr("Tout retirer (cadres et peinture)"), this);
    ligne->addWidget(chercher);
    ligne->addWidget(m_partout);
    ligne->addWidget(tout);
    v->addLayout(ligne);
    connect(ici0, &QPushButton::clicked, this, [this] {
        m_debut = m_temps->value();
        m_fin = std::max(m_fin, m_debut);
        majPartie();
    });
    connect(ici1, &QPushButton::clicked, this, [this] {
        m_fin = m_temps->value();
        m_debut = std::min(m_debut, m_fin);
        majPartie();
    });
    connect(clip, &QPushButton::clicked, this, [this] {
        m_debut = 0;
        m_fin = m_temps->maximum();
        majPartie();
    });
    m_barre->change = [this](int d, int f) {
        m_debut = d;
        m_fin = f;
        majPartie();
    };
    connect(avant, &QToolButton::clicked, this, [this] { m_temps->setValue(m_temps->value() - 1); });
    connect(apres, &QToolButton::clicked, this, [this] { m_temps->setValue(m_temps->value() + 1); });

    // élément qui bouge : montré sur une image, suivi sur les autres
    auto *ligneSuivi = new QHBoxLayout;
    m_suivre = new QCheckBox(tr("Suivre l'élément qui bouge (IA)"), this);
    m_suivre->setToolTip(tr("Montrez l'élément sur une seule image (un cadre par élément, ou un peu de peinture dessus) : il "
                            "est retrouvé sur toutes les autres images de la partie"));
    m_voir = new QPushButton(tr("Voir le suivi"), this);
    m_voir->setToolTip(tr("Calcule le suivi et le montre en rouge : déplacez la glissière pour le vérifier"));
    ligneSuivi->addWidget(m_suivre);
    m_fines = new QCheckBox(tr("Inclure les parties fines (cordes, fils, antennes)"), this);
    m_fines->setToolTip(tr("Trop fines pour être suivies : tout ce qui est à l'intérieur de la silhouette tendue autour de l'élément "
                           "est enlevé aussi (comme un élastique). Pour un bateau, une grue, un vélo… ; inutile pour une personne"));
    ligneSuivi->addWidget(m_voir);
    ligneSuivi->addSpacing(12);
    ligneSuivi->addWidget(m_fines);
    ligneSuivi->addStretch(1);
    m_suivre->setVisible(element);
    m_voir->setVisible(element);
    m_fines->setVisible(element);
    connect(m_fines, &QCheckBox::toggled, this, [this] { oublierSuivi(); });
    v->addLayout(ligneSuivi);
    connect(m_suivre, &QCheckBox::toggled, this, [this](bool coche) {
        if (coche && demanderSuivi && !demanderSuivi(this)) {
            m_suivre->setChecked(false);
            return;
        }
        if (coche && m_reference < 0 && !choix().vide())
            m_reference = m_temps->value();
        oublierSuivi();
    });
    connect(m_voir, &QPushButton::clicked, this, &DialogueTexte::voirSuivi);
    m_vue->emit_choix = [this] {
        if (m_vue->zones.isEmpty() && m_vue->rienDePeint()) {
            m_reference = -1;
            m_autreImage = false;
        } else if (m_reference >= 0 && m_reference != m_temps->value()) {
            m_autreImage = true;
        }
        if (!m_vue->zones.isEmpty() || !m_vue->rienDePeint())
            m_reference = m_temps->value();
        oublierSuivi();
    };
    if (suite) {
        m_reference = m_debut;
        m_suivre->setChecked(garde.suivi >= 0);
        m_fines->setChecked(garde.fines);
    }

    auto *f = new QFormLayout;
    m_mode = new QComboBox(this);
    m_mode->addItem(tr("Les lettres seulement (titres, noms)"));
    m_mode->addItem(tr("Tout le bloc autour du texte (logo avec un dessin)"));
    m_mode->addItem(tr("Tout le rectangle, même sans texte (logo d'une chaîne…)"));
    m_mode->setCurrentIndex(element ? 2 : std::clamp(garde.mode, 0, 2));
    f->addRow(tr("À enlever :"), m_mode);
    f->setRowVisible(m_mode, !element);
    v->addLayout(f);
    m_etat = new QLabel(this);
    m_etat->setObjectName("discret");
    m_etat->setWordWrap(true);
    v->addWidget(m_etat);
    auto *note = new QLabel(tr("Le décor caché est cherché dans les autres images de la vidéo ; ce qui n'est visible "
                               "nulle part est inventé par l'IA. Avant le début et après la fin, l'endroit doit être "
                               "libre : il sert de décor. Le calcul se fait en arrière-plan (plusieurs minutes pour une "
                               "vidéo 4K) ; votre fichier n'est pas modifié."),
                            this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    v->addWidget(note);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *ok = boutons->button(QDialogButtonBox::Ok);
    ok->setText(element ? tr("Enlever l'élément") : tr("Enlever le texte"));
    QFont gras = ok->font(); // le bouton principal est en gras (feuille de style) : lui laisser la place
    gras.setWeight(QFont::DemiBold);
    ok->setMinimumWidth(QFontMetrics(gras).horizontalAdvance(ok->text()) + 40);
    boutons->button(QDialogButtonBox::Cancel)->setText(suite ? tr("Terminer") : tr("Annuler"));
    m_suivante = new QPushButton(tr("Enlever et passer à la partie suivante"), this);
    m_suivante->setAutoDefault(false);
    m_suivante->setToolTip(tr("Enlève cette partie, puis revient ici à la suite, avec les mêmes cadres"));
    boutons->addButton(m_suivante, QDialogButtonBox::ActionRole);
    v->addWidget(boutons);
    // rien de choisi : le dire plutôt que fermer sans rien faire
    auto valider = [this](bool suivante) {
        if (choix().vide()) {
            m_etat->setText(tr("Rien n'est choisi : tracez un rectangle ou peignez ce qui est à enlever."));
            return;
        }
        if (m_suivre->isChecked() && (m_reference < m_debut || m_reference > m_fin)) {
            m_etat->setText(tr("L'élément est montré à %1, hors de la partie à traiter : changez la partie, ou montrez-le sur "
                               "une image de la partie.").arg(heure(temps(m_reference))));
            return;
        }
        m_suite = suivante;
        accept();
    };
    connect(boutons, &QDialogButtonBox::accepted, this, [valider] { valider(false); });
    connect(m_suivante, &QPushButton::clicked, this, [valider] { valider(true); });
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(tout, &QPushButton::clicked, this, [this] {
        m_vue->zones.clear();
        m_vue->choisie = -1;
        m_vue->peint = QImage();
        m_vue->preparerPeinture();
        m_vue->emit_choix();
        m_vue->update();
    });
    // l'image suit la glissière (après un court repos, pour ne pas lire chaque image traversée)
    auto *repos = new QTimer(this);
    repos->setSingleShot(true);
    repos->setInterval(180);
    connect(repos, &QTimer::timeout, this, [this, repos] {
        if (m_temps->isSliderDown())
            return repos->start(); // encore en train de glisser
        charger(false);
    });
    connect(m_temps, &QSlider::valueChanged, this, [this, repos] {
        m_heure->setText(heure(temps(m_temps->value())));
        repos->start();
    });
    connect(chercher, &QPushButton::clicked, this, [this] { charger(true); });
    m_heure->setText(heure(temps(m_temps->value())));
    m_heure->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("000:00.00")));
    majPartie();
    const QSize ecran = parent ? parent->size() : QSize(1280, 800);
    resize(std::min(1200, ecran.width() * 9 / 10), std::min(900, ecran.height() * 95 / 100));
    // première image : les textes trouvés sont proposés
    charger(!element && !suite);
}

QString DialogueTexte::heure(double s)
{
    return QStringLiteral("%1:%2").arg(int(s) / 60).arg(s - 60 * (int(s) / 60), 5, 'f', 2, QLatin1Char('0'));
}

void DialogueTexte::majPartie()
{
    m_barre->debut = m_debut;
    m_barre->fin = m_fin;
    m_barre->update();
    m_partie->setText(tr("de %1 à %2 (%3 s)")
                          .arg(heure(temps(m_debut)), heure(temps(m_fin)),
                               QLocale().toString((m_fin - m_debut + 1) / m_ips, 'f', 2)));
    m_suivante->setEnabled(m_fin < m_temps->maximum());
    if (m_suivre)
        oublierSuivi();
}

void DialogueTexte::chercherPartout()
{
    if (m_balayage) { // « Arrêter »
        m_balayage->kill();
        return;
    }
    const QString dossier = dossiers::travail(QStringLiteral("texte")) + QStringLiteral("/recherche");
    QDir(dossier).removeRecursively(); // vignettes de la recherche d'avant
    QDir().mkpath(dossier);
    // une image toutes les demi-secondes ; un peu moins sur un très long clip
    const double pas = m_t1 - m_t0 > 1200 ? 1.0 : 0.5;
    m_balayage = new QProcess(this);
    m_balayage->setProcessChannelMode(QProcess::SeparateChannels);
    auto *sortie = new QByteArray;
    connect(m_balayage, &QProcess::readyReadStandardOutput, this, [this, sortie] {
        const QByteArray lu = m_balayage->readAllStandardOutput();
        *sortie += lu;
        const qsizetype i = lu.lastIndexOf("progression ");
        if (i >= 0)
            m_etat->setText(tr("Recherche des textes dans tout le clip : %1 %").arg(lu.mid(i + 12, 3).trimmed().toInt()));
    });
    connect(m_balayage, &QProcess::finished, this, [this, sortie](int code, QProcess::ExitStatus statut) {
        m_balayage->deleteLater();
        m_balayage = nullptr;
        m_partout->setText(tr("Chercher dans tout le clip"));
        const QString texte = QString::fromUtf8(*sortie);
        delete sortie;
        if (statut != QProcess::NormalExit)
            m_etat->setText(tr("Recherche arrêtée."));
        else if (code != 0)
            m_etat->setText(tr("La recherche n'a pas pu se faire."));
        else
            proposer(texte);
    });
    m_partout->setText(tr("Arrêter"));
    m_etat->setText(tr("Recherche des textes dans tout le clip : %1 %").arg(0));
    m_balayage->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
                      QStringList{QStringLiteral("balayer"), m_source, QString::number(m_t0, 'f', 3), QString::number(m_t1, 'f', 3),
                                  QString::number(pas, 'f', 2), modelesia::chemin(modelesia::reperageTexte()), dossier}
                          + m_couches);
}

void DialogueTexte::proposer(const QString &sortie)
{
    const auto textes = texteefface::lireTrouves(sortie);
    if (textes.isEmpty()) {
        m_etat->setText(tr("Aucun texte trouvé dans le clip."));
        return;
    }
    m_etat->setText(tr("%n texte(s) trouvé(s) dans le clip.", nullptr, int(textes.size())));
    DialogueTextesTrouves d(textes, m_t0, this);
    if (d.exec() != QDialog::Accepted)
        return;
    const auto image = [this](double s) { return std::clamp(int(std::lround((s - m_t0) * m_ips)), 0, m_temps->maximum()); };
    if (d.aMontrer() >= 0) {
        const auto &t = textes[d.aMontrer()];
        m_vue->zones = {t.zone};
        m_vue->choisie = 0;
        m_debut = image(t.debut);
        m_fin = image(t.fin);
        majPartie();
        m_temps->setValue(image((t.debut + t.fin) / 2));
        return;
    }
    for (int i : d.coches()) {
        texteefface::Couche c{{textes[i].zone}, m_mode->currentIndex(), {}};
        if (image(textes[i].debut) > 0)
            c.debut = textes[i].debut;
        if (image(textes[i].fin) < m_temps->maximum())
            c.fin = textes[i].fin;
        m_plusieurs << c;
    }
    if (!m_plusieurs.isEmpty())
        accept();
}

DialogueTexte::~DialogueTexte()
{
    if (m_balayage) {
        m_balayage->disconnect(this);
        m_balayage->kill();
        m_balayage->waitForFinished(3000);
    }
    if (m_calcul) {
        m_calcul->disconnect(this);
        m_calcul->kill();
        m_calcul->waitForFinished(3000);
    }
}

void DialogueTexte::oublierSuivi()
{
    if (m_calcul)
        m_calcul->kill();
    m_suivi.z.clear();
    if (m_etat && m_suivre->isChecked())
        m_etat->setText(m_autreImage ? tr("Attention : tout doit être montré sur la même image. Celle qui compte est la "
                                              "dernière touchée, à %1.").arg(heure(temps(m_reference)))
                        : m_reference >= 0 ? tr("Élément montré à l'image %1.").arg(heure(temps(m_reference)))
                                           : QString());
    majSuivi();
}

void DialogueTexte::majSuivi()
{
    m_voir->setEnabled(m_suivre->isChecked());
    m_fines->setEnabled(m_suivre->isChecked());
    m_voir->setText(m_calcul ? tr("Arrêter") : tr("Voir le suivi"));
    const bool vu = m_suivre->isChecked() && !m_suivi.z.isEmpty();
    const QImage m = vu ? m_suivi.masque(temps(m_temps->value())) : QImage();
    m_vue->suivi = m.isNull() ? QImage() : VueZones::teinte(m, QColor(255, 40, 40, 130), true);
    m_vue->sansChoix = vu;
    m_vue->update();
}

void DialogueTexte::voirSuivi()
{
    if (m_calcul) {
        m_calcul->kill();
        return;
    }
    const auto c = choix();
    if (c.vide()) {
        m_etat->setText(tr("Rien n'est choisi : tracez un rectangle ou peignez ce qui est à enlever."));
        return;
    }
    if (m_reference < m_debut || m_reference > m_fin) {
        m_etat->setText(tr("L'élément est montré à %1, hors de la partie à traiter : changez la partie, ou montrez-le sur "
                           "une image de la partie.").arg(heure(temps(m_reference))));
        return;
    }
    m_calcul = new QProcess(this);
    m_calcul->setProcessChannelMode(QProcess::MergedChannels);
    const QString fichier = texteefface::cheminMasques(m_source, c);
    connect(m_calcul, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_calcul && m_calcul->canReadLine()) {
            const QString l = QString::fromUtf8(m_calcul->readLine()).trimmed();
            if (l.startsWith(QLatin1String("progression ")))
                m_etat->setText(tr("Suivi de l'élément : %1 %").arg(l.mid(12).toInt()));
        }
    });
    connect(m_calcul, &QProcess::finished, this, [this, fichier](int code, QProcess::ExitStatus fin) {
        m_calcul->deleteLater();
        m_calcul = nullptr;
        if (fin != QProcess::NormalExit) { // arrêté
            m_etat->clear();
        } else if (code != 0 || !m_suivi.ouvrir(fichier)) {
            m_etat->setText(tr("Le suivi n'a pas pu être calculé."));
        } else {
            m_etat->setText(tr("En rouge : l'élément suivi. Déplacez la glissière pour vérifier ; s'il en manque, ajoutez un "
                               "cadre sur la même image, ou finissez la partie plus tôt.")
                            + (m_suivi.absents() ? QStringLiteral(" ") + tr("Pas trouvé sur %n image(s).", nullptr, m_suivi.absents())
                                                 : QString()));
        }
        majSuivi();
    });
    m_calcul->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
                    texteefface::commandeSuivi(m_source, c, temps(m_debut), temps(m_fin), m_couches));
    m_etat->setText(tr("Suivi de l'élément : %1 %").arg(0));
    majSuivi();
}

void DialogueTexte::charger(bool ajouterTrouves)
{
    const double seconde = temps(m_temps->value());
    const QString etat = m_etat->text();
    m_etat->setText(tr("Lecture de l'image…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QApplication::processEvents();
    QString image, erreur;
    QVector<QRectF> trouves;
    const bool ok = texteefface::reperer(m_source, seconde, image, trouves, erreur, m_couches, ajouterTrouves);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        m_etat->setText(tr("Impossible de lire cette image.") + (erreur.isEmpty() ? QString() : QStringLiteral(" ") + erreur));
        return;
    }
    m_vue->image = QImage(image);
    m_vue->preparerPeinture();
    m_vue->emit_zoom();
    majSuivi();
    // en gris : ce qui est déjà enlevé sur cette image-là
    m_vue->deja.clear();
    m_vue->dejaPeint.clear();
    for (const auto &c : std::as_const(m_deja)) {
        double x = seconde, y = seconde;
        if (!c.limiter(x, y))
            continue;
        m_vue->deja += c.zones;
        if (!c.pinceau.isNull())
            m_vue->dejaPeint << VueZones::teinte(c.pinceau, QColor(128, 128, 128, 110), true);
    }
    int ajoutes = 0;
    if (ajouterTrouves)
        for (const QRectF &t : std::as_const(trouves)) {
            bool deja = false;
            for (const QRectF &z : m_vue->zones + m_vue->deja) {
                const QRectF i = z.intersected(t);
                if (i.width() * i.height() > 0.5 * std::min(z.width() * z.height(), t.width() * t.height()))
                    deja = true;
            }
            if (!deja) {
                m_vue->zones << t;
                ++ajoutes;
            }
        }
    m_vue->update();
    if (ajouterTrouves)
        m_etat->setText(ajoutes ? tr("%n texte(s) trouvé(s) et encadré(s).", nullptr, ajoutes)
                                : tr("Aucun nouveau texte trouvé sur cette image : tracez un rectangle autour du texte, ou "
                                     "choisissez une autre image."));
    else if (!m_suivi.z.isEmpty() || m_calcul)
        m_etat->setText(etat);
    else
        m_etat->clear();
}

texteefface::Couche DialogueTexte::choix() const
{
    texteefface::Couche c{m_vue->zones, m_element ? 2 : m_mode->currentIndex(), m_vue->peintGris()};
    // au bord du clip : rien de choisi (le texte continue peut-être dans le reste du fichier)
    if (m_debut > 0)
        c.debut = temps(m_debut);
    if (m_fin < m_temps->maximum())
        c.fin = temps(m_fin);
    if (m_element && m_suivre->isChecked())
        c.suivi = temps(std::max(0, m_reference));
    c.fines = c.suivi >= 0 && m_fines->isChecked();
    return c;
}

QWidget *DialogueTexte::vue() const
{
    return m_vue;
}
