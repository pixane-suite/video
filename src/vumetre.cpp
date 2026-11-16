#include "vumetre.h"

#include "theme.h"

#include <QPainter>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace {
constexpr double BAS = -60; // dB en bas de l'échelle
double versDb(double v)
{
    return v <= 0.000001 ? -90 : 20 * std::log10(v);
}
} // namespace

VuMetre::VuMetre(QWidget *parent)
    : QWidget(parent)
{
    setToolTip(tr("Niveau du son pendant la lecture (crêtes, en dB). Rouge : trop fort, le son risque de saturer."));
    m_horloge.start();
    m_minuterie = new QTimer(this);
    m_minuterie->setInterval(33);
    connect(m_minuterie, &QTimer::timeout, this, &VuMetre::avancer);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
}

QSize VuMetre::sizeHint() const
{
    return {fontMetrics().horizontalAdvance(QStringLiteral("-60")) + 26, 200};
}

void VuMetre::niveaux(double gauche, double droite)
{
    const qint64 t = m_horloge.elapsed();
    const double v[2] = {versDb(gauche), versDb(droite)};
    for (int k = 0; k < 2; ++k) {
        m_db[k] = std::max(m_db[k], v[k]); // monte tout de suite, redescend doucement (avancer)
        if (v[k] >= m_crete[k]) {
            m_crete[k] = v[k];
            m_creteDepuis[k] = t;
        }
    }
    if (!m_minuterie->isActive()) {
        m_dernier = t;
        m_minuterie->start();
    }
    update();
}

void VuMetre::silence()
{
    // la minuterie fait redescendre les barres jusqu'en bas, puis s'arrête
    if (!m_minuterie->isActive()) {
        m_dernier = m_horloge.elapsed();
        m_minuterie->start();
    }
}

void VuMetre::avancer()
{
    const qint64 t = m_horloge.elapsed();
    const double dt = (t - m_dernier) / 1000.0;
    m_dernier = t;
    bool calme = true;
    for (int k = 0; k < 2; ++k) {
        m_db[k] = std::max(-90.0, m_db[k] - 24 * dt); // 24 dB par seconde
        if (t - m_creteDepuis[k] > 1500)
            m_crete[k] = std::max(-90.0, m_crete[k] - 30 * dt);
        calme = calme && m_db[k] <= BAS && m_crete[k] <= BAS;
    }
    if (calme)
        m_minuterie->stop();
    update();
}

void VuMetre::paintEvent(QPaintEvent *)
{
    const auto &c = theme::courantes();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int marge = fontMetrics().height() / 2 + 2;
    const QRectF zone(2, marge, width() - 4, height() - 2 * marge);
    const double echelle = fontMetrics().horizontalAdvance(QStringLiteral("-60")) + 4;
    const double largeurBarre = (zone.width() - echelle - 3) / 2;
    auto yDe = [&](double db) {
        const double f = (std::clamp(db, BAS, 0.0) - BAS) / -BAS;
        return zone.bottom() - f * zone.height();
    };
    // graduations
    p.setPen(QColor(c.discret));
    QFont petite = font();
    petite.setPointSizeF(font().pointSizeF() * 0.8);
    p.setFont(petite);
    for (int db : {0, -6, -12, -24, -36, -48, -60}) {
        const double y = yDe(db);
        p.drawText(QRectF(zone.left(), y - 8, echelle - 3, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(db));
    }
    for (int k = 0; k < 2; ++k) {
        const QRectF barre(zone.left() + echelle + k * (largeurBarre + 3), zone.top(), largeurBarre, zone.height());
        p.fillRect(barre, QColor(c.pastille));
        p.setPen(QPen(QColor(c.bordure), 1));
        p.drawRect(barre.adjusted(0.5, 0.5, -0.5, -0.5));
        const double haut = yDe(m_db[k]);
        if (m_db[k] > BAS) {
            const QColor vert(c.vert), jaune(0xF5, 0xC5, 0x42), rouge(c.rouge);
            QLinearGradient g(barre.bottomLeft(), barre.topLeft());
            g.setColorAt(0, vert);
            g.setColorAt(48.0 / 60, vert);
            g.setColorAt(49.0 / 60, jaune);
            g.setColorAt(56.5 / 60, jaune);
            g.setColorAt(57.0 / 60, rouge);
            g.setColorAt(1, rouge);
            p.fillRect(QRectF(barre.left(), haut, barre.width(), barre.bottom() - haut), g);
        }
        if (m_crete[k] > BAS) {
            const double y = yDe(m_crete[k]);
            p.fillRect(QRectF(barre.left(), y - 1, barre.width(), 2),
                       m_crete[k] > -3 ? QColor(c.rouge) : QColor(c.texte));
        }
    }
}
