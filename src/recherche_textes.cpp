#include "recherche_textes.h"

#include <QDialogButtonBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace texteefface {

QVector<Trouve> lireTrouves(const QString &sortie)
{
    QVector<Trouve> r;
    for (const QString &l : sortie.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString t = l.trimmed();
        if (!t.startsWith(QLatin1String("texte ")))
            continue;
        const QStringList m = t.split(QLatin1Char(' '));
        if (m.size() < 8)
            continue;
        Trouve x;
        x.debut = m[1].toDouble();
        x.fin = m[2].toDouble();
        x.zone = QRectF(QPointF(m[3].toDouble(), m[4].toDouble()), QPointF(m[5].toDouble(), m[6].toDouble()));
        x.image = m.mid(7).join(QLatin1Char(' ')); // un chemin peut contenir des espaces
        if (x.fin >= x.debut && x.zone.width() > 0 && x.zone.height() > 0)
            r << x;
    }
    return r;
}

} // namespace texteefface

DialogueTextesTrouves::DialogueTextesTrouves(const QVector<texteefface::Trouve> &textes, double t0, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Textes trouvés dans le clip"));
    auto *v = new QVBoxLayout(this);
    auto *aide = new QLabel(tr("Cochez les textes à enlever. Une enseigne ou une marque qui fait partie du décor peut être "
                               "dans la liste : laissez-la décochée. Pour régler un texte de près (cadre, début, fin), "
                               "choisissez-le puis « Montrer »."),
                            this);
    aide->setWordWrap(true);
    v->addWidget(aide);
    m_liste = new QListWidget(this);
    m_liste->setIconSize(QSize(240, 90));
    m_liste->setSpacing(2);
    const auto heure = [](double s) {
        s = std::max(0.0, s);
        return QStringLiteral("%1:%2").arg(int(s) / 60).arg(QLocale().toString(s - 60 * (int(s) / 60), 'f', 1).rightJustified(4, QLatin1Char('0')));
    };
    for (const auto &t : textes) {
        auto *item = new QListWidgetItem(tr("de %1 à %2 (%3 s)")
                                             .arg(heure(t.debut - t0), heure(t.fin - t0), QLocale().toString(t.fin - t.debut, 'f', 1)),
                                         m_liste);
        const QPixmap p(t.image);
        if (!p.isNull())
            item->setIcon(QIcon(p.scaled(m_liste->iconSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
    }
    v->addWidget(m_liste, 1);
    auto *b = new QDialogButtonBox(this);
    auto *enlever = b->addButton(tr("Enlever les textes cochés"), QDialogButtonBox::AcceptRole);
    auto *montrer = b->addButton(tr("Montrer"), QDialogButtonBox::ActionRole);
    montrer->setToolTip(tr("Revenir à la fenêtre d'effacement sur ce texte : cadre, début et fin déjà réglés"));
    b->addButton(tr("Annuler"), QDialogButtonBox::RejectRole);
    v->addWidget(b);
    const auto maj = [this, enlever, montrer] {
        enlever->setEnabled(!coches().isEmpty());
        montrer->setEnabled(m_liste->currentRow() >= 0);
    };
    connect(m_liste, &QListWidget::itemChanged, this, maj);
    connect(m_liste, &QListWidget::currentRowChanged, this, maj);
    const auto voir = [this] {
        m_montrer = m_liste->currentRow();
        if (m_montrer >= 0)
            accept();
    };
    connect(montrer, &QPushButton::clicked, this, voir);
    connect(m_liste, &QListWidget::itemDoubleClicked, this, voir);
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    maj();
    resize(660, 560);
    aide->ensurePolished();
    const QMargins m = v->contentsMargins(); // hauteur de l'aide à cette largeur (sinon la dernière ligne est coupée)
    aide->setMinimumHeight(aide->heightForWidth(660 - m.left() - m.right()));
}

QVector<int> DialogueTextesTrouves::coches() const
{
    QVector<int> r;
    for (int i = 0; i < m_liste->count(); ++i)
        if (m_liste->item(i)->checkState() == Qt::Checked)
            r << i;
    return r;
}

void DialogueTextesTrouves::cocher(int i, bool oui)
{
    if (auto *item = m_liste->item(i))
        item->setCheckState(oui ? Qt::Checked : Qt::Unchecked);
}
