#include "panneau_transitions.h"

#include "transitions.h"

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
    connect(this, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) { emit appliquer(item->data(Qt::UserRole).toString()); });
}

QMimeData *PanneauTransitions::mimeData(const QList<QListWidgetItem *> &items) const
{
    auto *m = new QMimeData;
    if (!items.isEmpty())
        m->setData(TYPE_MIME, items.first()->data(Qt::UserRole).toString().toUtf8());
    return m;
}
