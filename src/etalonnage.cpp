#include "etalonnage.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>

#include <algorithm>
#include <cmath>

// ---------- roue ----------------------------------------------------------------------------------------------

RoueCouleur::RoueCouleur(const QString &nom, QWidget *parent)
    : QWidget(parent)
    , m_nom(nom)
{
    const int ligne = fontMetrics().height();
    setMinimumSize(ligne * 6, ligne * 9);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setToolTip(tr("Tirez le point vers une couleur pour teinter cette partie de l'image ; double clic : retour au "
                  "centre. Le curseur rend cette partie plus sombre ou plus claire."));
    m_niveau = new QSlider(Qt::Horizontal, this);
    m_niveau->setRange(-100, 100);
    connect(m_niveau, &QSlider::valueChanged, this, [this](int v) {
        m_roue.niveau = v;
        update();
        if (!m_maj)
            emit modifiee();
    });
}

void RoueCouleur::montrer(const couleurs::Roue &r)
{
    m_maj = true;
    m_roue = r;
    m_niveau->setValue(int(std::lround(r.niveau)));
    m_maj = false;
    update();
}

QRectF RoueCouleur::cercle() const
{
    const int ligne = fontMetrics().height();
    const double cote = std::min<double>(width() - 4, height() - ligne * 2 - 12);
    return {(width() - cote) / 2, ligne + 4.0, cote, cote};
}

void RoueCouleur::resizeEvent(QResizeEvent *)
{
    const int ligne = fontMetrics().height();
    m_niveau->setGeometry(0, height() - ligne - 6, width(), ligne + 4);
    m_fond = QImage();
}

void RoueCouleur::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF c = cercle();
    const double dpr = devicePixelRatioF();
    const int cote = std::max(8, int(c.width() * dpr));
    if (m_fond.width() != cote) { // la roue : chaque endroit montre la couleur qu'il donne
        m_fond = QImage(cote, cote, QImage::Format_ARGB32_Premultiplied);
        m_fond.fill(Qt::transparent);
        for (int y = 0; y < cote; ++y)
            for (int x = 0; x < cote; ++x) {
                const double u = (x + 0.5) / cote * 2 - 1, v = 1 - (y + 0.5) / cote * 2;
                const double r = std::hypot(u, v);
                if (r > 1)
                    continue;
                double d[3];
                couleurs::direction(u, v, d);
                const double a = std::clamp((1 - r) * cote / 2, 0.0, 1.0); // bord adouci
                const int k[3] = {int(std::lround((0.45 + 0.4 * d[0]) * 255 * a)), int(std::lround((0.45 + 0.4 * d[1]) * 255 * a)),
                                  int(std::lround((0.45 + 0.4 * d[2]) * 255 * a))};
                m_fond.setPixel(x, y, qRgba(k[0], k[1], k[2], int(255 * a)));
            }
        m_fond.setDevicePixelRatio(dpr);
    }
    p.drawImage(c.topLeft(), m_fond);
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.drawLine(QPointF(c.center().x(), c.top() + 4), QPointF(c.center().x(), c.bottom() - 4));
    p.drawLine(QPointF(c.left() + 4, c.center().y()), QPointF(c.right() - 4, c.center().y()));
    const QPointF point(c.center().x() + m_roue.x * c.width() / 2, c.center().y() - m_roue.y * c.height() / 2);
    p.setPen(QPen(Qt::black, 2.5));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(point, 5, 5);
    p.setPen(QPen(Qt::white, 1.5));
    p.drawEllipse(point, 5, 5);
    p.setPen(palette().color(QPalette::WindowText));
    const QString texte = m_roue.niveau == 0 ? m_nom : QStringLiteral("%1  %2%3").arg(m_nom, m_roue.niveau > 0 ? QStringLiteral("+") : QString()).arg(int(m_roue.niveau));
    p.drawText(QRectF(0, 0, width(), fontMetrics().height() + 2), Qt::AlignCenter, texte);
}

void RoueCouleur::placer(QPointF p)
{
    const QRectF c = cercle();
    double x = (p.x() - c.center().x()) / (c.width() / 2), y = -(p.y() - c.center().y()) / (c.height() / 2);
    const double r = std::hypot(x, y);
    if (r > 1) {
        x /= r;
        y /= r;
    }
    if (std::hypot(x, y) < 0.04) // près du centre : neutre
        x = y = 0;
    m_roue.x = x;
    m_roue.y = y;
    update();
    emit modifiee();
}

void RoueCouleur::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && cercle().adjusted(-6, -6, 6, 6).contains(e->position()))
        placer(e->position());
}

void RoueCouleur::mouseMoveEvent(QMouseEvent *e)
{
    if (e->buttons() & Qt::LeftButton)
        placer(e->position());
}

void RoueCouleur::mouseDoubleClickEvent(QMouseEvent *)
{
    m_roue.x = m_roue.y = 0;
    update();
    emit modifiee();
}

// ---------- courbes -------------------------------------------------------------------------------------------

namespace {
const QColor COULEURS_CANAUX[4] = {QColor(235, 235, 235), QColor(255, 80, 80), QColor(90, 220, 110), QColor(90, 150, 255)};
}

EditeurCourbe::EditeurCourbe(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(fontMetrics().height() * 9);
    setMaximumHeight(fontMetrics().height() * 14);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setToolTip(tr("Clic : ajouter un point ou le prendre ; tirer pour le déplacer ; clic droit ou double clic : "
                  "l'enlever."));
    setMouseTracking(false);
}

void EditeurCourbe::montrer(const couleurs::Courbe courbes[4])
{
    for (int k = 0; k < 4; ++k)
        m_courbes[k] = courbes[k];
    update();
}

void EditeurCourbe::choisirCanal(int canal)
{
    m_canal = std::clamp(canal, 0, 3);
    update();
}

void EditeurCourbe::remettre()
{
    m_courbes[m_canal].clear();
    update();
    emit modifiee();
}

couleurs::Courbe &EditeurCourbe::actuelle()
{
    couleurs::Courbe &c = m_courbes[m_canal];
    if (c.size() < 2)
        c = {{0, 0}, {1, 1}};
    return c;
}

QRectF EditeurCourbe::zone() const
{
    return QRectF(rect()).adjusted(6, 6, -6, -6);
}

QPointF EditeurCourbe::versEcran(double x, double y) const
{
    const QRectF z = zone();
    return {z.left() + x * z.width(), z.bottom() - y * z.height()};
}

std::pair<double, double> EditeurCourbe::depuisEcran(QPointF p) const
{
    const QRectF z = zone();
    return {std::clamp((p.x() - z.left()) / z.width(), 0.0, 1.0), std::clamp((z.bottom() - p.y()) / z.height(), 0.0, 1.0)};
}

int EditeurCourbe::pointA(QPointF p) const
{
    const couleurs::Courbe &c = m_courbes[m_canal];
    for (int i = 0; i < int(c.size()); ++i)
        if (QLineF(p, versEcran(c[i].first, c[i].second)).length() <= 8)
            return i;
    return -1;
}

void EditeurCourbe::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF z = zone();
    p.fillRect(z, palette().color(QPalette::Base));
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    for (int i = 1; i < 4; ++i) {
        p.drawLine(QPointF(z.left() + z.width() * i / 4, z.top()), QPointF(z.left() + z.width() * i / 4, z.bottom()));
        p.drawLine(QPointF(z.left(), z.top() + z.height() * i / 4), QPointF(z.right(), z.top() + z.height() * i / 4));
    }
    p.drawLine(versEcran(0, 0), versEcran(1, 1));
    // les autres canaux en léger, celui choisi par-dessus
    for (int pas = 0; pas < 2; ++pas)
        for (int k = 0; k < 4; ++k) {
            if ((k == m_canal) != (pas == 1) || (k != m_canal && m_courbes[k].size() < 2))
                continue;
            QPainterPath chemin;
            for (int i = 0; i <= 128; ++i) {
                const double x = i / 128.0;
                const QPointF q = versEcran(x, couleurs::courbe(m_courbes[k], x));
                i == 0 ? chemin.moveTo(q) : chemin.lineTo(q);
            }
            QColor c = COULEURS_CANAUX[k];
            if (k == 0)
                c = palette().color(QPalette::WindowText);
            c.setAlphaF(k == m_canal ? 1.0f : 0.35f);
            p.setPen(QPen(c, k == m_canal ? 2 : 1.2));
            p.drawPath(chemin);
        }
    QColor c = m_canal == 0 ? palette().color(QPalette::WindowText) : COULEURS_CANAUX[m_canal];
    p.setBrush(c);
    p.setPen(QPen(palette().color(QPalette::Base), 1.5));
    for (const auto &[x, y] : m_courbes[m_canal])
        p.drawEllipse(versEcran(x, y), 4.5, 4.5);
}

void EditeurCourbe::mousePressEvent(QMouseEvent *e)
{
    couleurs::Courbe &c = actuelle();
    int i = pointA(e->position());
    if (e->button() == Qt::RightButton) {
        if (i > 0 && i < int(c.size()) - 1) {
            c.erase(c.begin() + i);
            update();
            emit modifiee();
        }
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (i < 0) { // nouveau point sur la courbe à cet endroit
        const auto [x, y] = depuisEcran(e->position());
        c.emplace_back(x, y);
        std::sort(c.begin(), c.end());
        i = pointA(versEcran(x, y));
        update();
        emit modifiee();
    }
    m_tire = i;
}

void EditeurCourbe::mouseMoveEvent(QMouseEvent *e)
{
    couleurs::Courbe &c = m_courbes[m_canal];
    if (m_tire < 0 || m_tire >= int(c.size()))
        return;
    auto [x, y] = depuisEcran(e->position());
    // un point reste entre ses voisins ; les deux bouts restent aux bords
    const double gauche = m_tire > 0 ? c[size_t(m_tire) - 1].first + 0.01 : 0;
    const double droite = m_tire + 1 < int(c.size()) ? c[size_t(m_tire) + 1].first - 0.01 : 1;
    if (m_tire == 0)
        x = std::min(x, droite);
    else if (m_tire == int(c.size()) - 1)
        x = std::max(x, gauche);
    else
        x = std::clamp(x, gauche, droite);
    c[size_t(m_tire)] = {x, y};
    update();
    emit modifiee();
}

void EditeurCourbe::mouseReleaseEvent(QMouseEvent *)
{
    m_tire = -1;
}

void EditeurCourbe::mouseDoubleClickEvent(QMouseEvent *e)
{
    couleurs::Courbe &c = m_courbes[m_canal];
    const int i = pointA(e->position());
    if (i > 0 && i < int(c.size()) - 1) {
        c.erase(c.begin() + i);
        m_tire = -1;
        update();
        emit modifiee();
    }
}

// ---------- mesures -------------------------------------------------------------------------------------------

Mesures::Mesures(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(tr("Histogramme et vectorscope"));
    setMinimumSize(420, 220);
}

void Mesures::montrer(const QImage &source)
{
    if (source.isNull() || !isVisible())
        return;
    // image réduite : assez pour les mesures, rapide
    const QImage im = source.scaled(320, 180, Qt::KeepAspectRatio, Qt::FastTransformation).convertToFormat(QImage::Format_RGB32);
    int histo[4][256] = {};
    QImage vec(256, 256, QImage::Format_ARGB32_Premultiplied);
    vec.fill(Qt::transparent);
    std::vector<int> compte(256 * 256, 0);
    for (int y = 0; y < im.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x) {
            const int r = qRed(l[x]), g = qGreen(l[x]), b = qBlue(l[x]);
            ++histo[0][r];
            ++histo[1][g];
            ++histo[2][b];
            const int lu = (77 * r + 150 * g + 29 * b) >> 8;
            ++histo[3][lu];
            // Cb / Cr (BT.709) : l'angle donne la teinte, la distance la saturation
            const double cb = -0.1146 * r - 0.3854 * g + 0.5 * b, cr = 0.5 * r - 0.4542 * g - 0.0458 * b;
            const int u = std::clamp(int(128 + cb), 0, 255), v = std::clamp(int(128 - cr), 0, 255);
            ++compte[size_t(v) * 256 + u];
        }
    }
    int maxi = 1;
    for (int k = 0; k < 4; ++k)
        for (int i = 2; i < 254; ++i) // les bords (noir et blanc purs) écraseraient le reste
            maxi = std::max(maxi, histo[k][i]);
    m_histo = QImage(256, 128, QImage::Format_ARGB32_Premultiplied);
    m_histo.fill(Qt::transparent);
    {
        QPainter p(&m_histo);
        p.setCompositionMode(QPainter::CompositionMode_Plus);
        const QColor teintes[4] = {QColor(200, 40, 40, 170), QColor(40, 180, 60, 170), QColor(50, 90, 220, 170),
                                   QColor(160, 160, 160, 120)};
        for (int k = 0; k < 4; ++k) {
            QPainterPath ch;
            ch.moveTo(0, 128);
            for (int i = 0; i < 256; ++i)
                ch.lineTo(i, 128 - std::min(128.0, 128.0 * histo[k][i] / maxi));
            ch.lineTo(255, 128);
            ch.closeSubpath();
            p.fillPath(ch, teintes[k]);
        }
    }
    for (int i = 0; i < 256 * 256; ++i)
        if (compte[size_t(i)]) {
            const int a = std::min(255, 60 + compte[size_t(i)] * 40);
            const int u = i % 256, v = i / 256;
            // la couleur du point : sa teinte, assez claire pour se voir
            const double cb = (u - 128) / 128.0, cr = (128 - v) / 128.0;
            const int r = std::clamp(int(180 + 255 * 0.7 * cr), 0, 255), g = std::clamp(int(180 - 255 * (0.18 * cb + 0.37 * cr)), 0, 255),
                      b = std::clamp(int(180 + 255 * 0.9 * cb), 0, 255);
            vec.setPixel(u, v, qRgba(r * a / 255, g * a / 255, b * a / 255, a));
        }
    m_vecteurs = vec;
    update();
}

void Mesures::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(18, 18, 22));
    const int marge = 10;
    const double cote = std::min<double>(height() - 2 * marge, width() * 0.42);
    const QRectF histo(marge, marge, width() - cote - 3 * marge, height() - 2 * marge);
    const QRectF vec(width() - marge - cote, (height() - cote) / 2, cote, cote);
    p.setPen(QPen(QColor(70, 70, 80), 1));
    for (int i = 1; i < 4; ++i)
        p.drawLine(QPointF(histo.left() + histo.width() * i / 4, histo.top()), QPointF(histo.left() + histo.width() * i / 4, histo.bottom()));
    p.drawRect(histo);
    if (!m_histo.isNull())
        p.drawImage(histo, m_histo);
    // vectorscope : cercle, cibles des six couleurs (75 %), ligne des tons chair
    p.setPen(QPen(QColor(70, 70, 80), 1));
    p.drawEllipse(vec);
    p.drawLine(QPointF(vec.left(), vec.center().y()), QPointF(vec.right(), vec.center().y()));
    p.drawLine(QPointF(vec.center().x(), vec.top()), QPointF(vec.center().x(), vec.bottom()));
    const QColor cibles[6] = {Qt::red, Qt::yellow, Qt::green, Qt::cyan, Qt::blue, Qt::magenta};
    for (const QColor &c : cibles) {
        const double r = c.red() * 0.75, g = c.green() * 0.75, b = c.blue() * 0.75;
        const double cb = -0.1146 * r - 0.3854 * g + 0.5 * b, cr = 0.5 * r - 0.4542 * g - 0.0458 * b;
        const QPointF q(vec.left() + (128 + cb) / 256 * vec.width(), vec.top() + (128 - cr) / 256 * vec.height());
        p.setPen(QPen(c.darker(130), 1.2));
        p.drawRect(QRectF(q - QPointF(5, 5), QSizeF(10, 10)));
    }
    p.setPen(QPen(QColor(200, 150, 110, 140), 1, Qt::DashLine)); // tons chair : vers 123°
    const double angle = 123.0 * 3.14159265358979 / 180;
    p.drawLine(vec.center(), vec.center() + QPointF(std::cos(angle) * cote / 2, -std::sin(angle) * cote / 2));
    if (!m_vecteurs.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(vec, m_vecteurs);
    }
    p.setPen(QColor(150, 150, 160));
    p.drawText(histo.adjusted(6, 4, 0, 0), Qt::AlignLeft | Qt::AlignTop, tr("Histogramme"));
    p.drawText(vec.adjusted(0, -2, 0, 0), Qt::AlignHCenter | Qt::AlignTop, tr("Vectorscope"));
}
