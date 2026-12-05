#include "bouton_couleur.h"

#include <QColorDialog>
#include <QPainter>
#include <QPainterPath>

BoutonCouleur::BoutonCouleur(const QColor &couleur, QWidget *parent, bool transparence)
    : QPushButton(parent)
    , m_couleur(couleur)
    , m_transparence(transparence)
{
    const int h = fontMetrics().height();
    setFixedSize(h * 3 + 12, h + 12);
    connect(this, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(m_couleur, this, tr("Choisir la couleur"),
                                                m_transparence ? QColorDialog::ShowAlphaChannel
                                                               : QColorDialog::ColorDialogOptions());
        if (c.isValid() && c != m_couleur) {
            setCouleur(c);
            emit couleurChangee(c);
        }
    });
}

void BoutonCouleur::setCouleur(const QColor &c)
{
    m_couleur = c;
    setToolTip(c.name(c.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb).toUpper());
    update();
}

void BoutonCouleur::paintEvent(QPaintEvent *e)
{
    QPushButton::paintEvent(e);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(6, 5, -6, -5);
    QPainterPath forme;
    forme.addRoundedRect(r, 4, 4);
    p.save();
    p.setClipPath(forme);
    const int c = 6;
    for (int y = 0; y < r.height(); y += c)
        for (int x = 0; x < r.width(); x += c)
            p.fillRect(QRectF(r.left() + x, r.top() + y, c, c), ((x / c + y / c) % 2) ? QColor(200, 200, 200) : Qt::white);
    p.fillRect(r, m_couleur);
    p.restore();
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.drawPath(forme);
}
