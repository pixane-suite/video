#include "panneau_transitions.h"

#include "panneau_effets.h"
#include "transitions.h"

#include <cmath>

#include <QMimeData>
#include <QPainter>
#include <QPainterPath>

PanneauTransitions::PanneauTransitions(QWidget *parent)
    : QListWidget(parent)
{
    setViewMode(QListView::IconMode);
    setResizeMode(QListView::Adjust);
    setMovement(QListView::Static);
    setWrapping(true);
    setSpacing(4);
    setWordWrap(true);
    setIconSize(QSize(96, 54));
    setGridSize(QSize(124, 112));
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragOnly);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setToolTip(tr("Glisser une transition sur une coupe de la ligne de temps, ou double-cliquer dessus pour la "
                  "poser sur la coupe la plus proche de la tête de lecture"));
    for (const auto &g : transitions::genres()) {
        // aperçu aux coins arrondis
        const QImage brut = transitions::apercu(g.cle, QSize(96, 54) * 2);
        QPixmap pm(brut.size());
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(pm.rect()).adjusted(1, 1, -1, -1), 12, 12);
        p.setClipPath(forme);
        p.drawImage(0, 0, brut);
        p.end();
        pm.setDevicePixelRatio(2);
        auto *item = new QListWidgetItem(QIcon(pm), g.nom, this);
        item->setData(Qt::UserRole, g.cle);
        item->setToolTip(g.nom);
    }
    // transitions du son (fin, début ou coupe d'un clip de son) : onde verte
    int k = 0;
    for (const auto &g : transitions::transitionsSon()) {
        QPixmap pm(QSize(96, 54) * 2);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath forme;
        forme.addRoundedRect(QRectF(pm.rect()).adjusted(1, 1, -1, -1), 12, 12);
        p.fillPath(forme, QColor(28, 30, 38));
        p.setClipPath(forme);
        p.setPen(QPen(QColor(0x3F, 0xAE, 0x6A), 4));
        // forme de la courbe : le volume qui baisse, selon le genre
        QPainterPath courbe;
        for (int x = 0; x <= pm.width(); x += 2) {
            const double t = double(x) / pm.width();
            const double g2 = k == 0 ? 1 - t : k == 1 ? std::cos(t * 1.5707963) : std::pow(10.0, -50 * t / 20);
            const double y = pm.height() - 12 - g2 * (pm.height() - 24);
            if (x == 0)
                courbe.moveTo(x, y);
            else
                courbe.lineTo(x, y);
        }
        p.drawPath(courbe);
        p.end();
        pm.setDevicePixelRatio(2);
        ++k;
        auto *item = new QListWidgetItem(QIcon(pm), g.nom, this);
        item->setData(Qt::UserRole, g.cle);
        item->setToolTip(transitions::aideTransitionSon());
    }
    connect(this, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) { emit appliquer(item->data(Qt::UserRole).toString()); });
}

QMimeData *PanneauTransitions::mimeData(const QList<QListWidgetItem *> &items) const
{
    auto *m = new QMimeData;
    if (!items.isEmpty()) {
        const QString cle = items.first()->data(Qt::UserRole).toString();
        // transition du son : se dépose sur un clip (comme un effet), sinon sur une coupe
        m->setData(cle.startsWith(QLatin1String(transitions::PREFIXE_SON)) ? PanneauEffets::TYPE_MIME : TYPE_MIME,
                   cle.toUtf8());
    }
    return m;
}
