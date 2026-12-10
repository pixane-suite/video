#include "barre_perso.h"

#include <QAction>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

QString sansEsperluette(QString t)
{
    t.remove(QRegularExpression(QStringLiteral("&(?!&)")));
    return t.replace(QStringLiteral("&&"), QStringLiteral("&"));
}

// parcourt les commandes d'un menu et de ses sous-menus
// titre : texte d'un sous-menu dans le chemin (le texte affiché, ou son texte français pour un identifiant)
void parcourir(QMenu *menu, const QString &chemin, const std::function<void(QAction *, const QString &)> &f,
               const std::function<QString(const QString &)> &titre = {})
{
    for (QAction *a : menu->actions()) {
        if (a->isSeparator())
            continue;
        if (a->menu()) {
            const QString t = sansEsperluette(a->text());
            parcourir(a->menu(), chemin + QLatin1Char('/') + (titre ? titre(t) : t), f, titre);
            continue;
        }
        f(a, chemin);
    }
}

} // namespace

void DialogueBarre::nommer(QMenuBar *menus, const std::function<QString(const QString &)> &francais)
{
    QSet<QString> pris;
    for (QAction *a : menus->parentWidget()->findChildren<QAction *>())
        if (!a->objectName().isEmpty())
            pris.insert(a->objectName());
    for (QAction *m : menus->actions()) {
        if (!m->menu())
            continue;
        parcourir(m->menu(), francais(sansEsperluette(m->text())), [&](QAction *a, const QString &chemin) {
            if (!a->objectName().isEmpty() || a->text().isEmpty())
                return;
            QString id = chemin + QLatin1Char('/') + francais(sansEsperluette(a->text()));
            const QString base = id;
            for (int n = 2; pris.contains(id); ++n)
                id = base + QStringLiteral("#%1").arg(n);
            a->setObjectName(id);
            pris.insert(id);
        }, francais);
    }
}

QAction *DialogueBarre::trouver(QMenuBar *menus, const QString &id)
{
    if (id.isEmpty() || id == SEPARATEUR)
        return nullptr;
    return menus->parentWidget()->findChild<QAction *>(id);
}

QIcon DialogueBarre::iconeLettres(const QString &texte, const QColor &couleur)
{
    // initiales des deux premiers mots qui comptent (« Lier les clips choisis » -> « LC »)
    QString lettres;
    for (const QString &mot : sansEsperluette(texte).split(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}]+")),
                                                         Qt::SkipEmptyParts)) {
        if (mot.size() <= 3 && lettres.size() > 0)
            continue; // « de », « la », « les »…
        lettres += mot.at(0).toUpper();
        if (lettres.size() == 2)
            break;
    }
    if (lettres.isEmpty())
        lettres = QStringLiteral("?");
    QIcon icone;
    for (int t : {16, 24, 32, 48, 64}) {
        QPixmap px(t, t);
        px.fill(Qt::transparent);
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        const qreal e = std::max<qreal>(1.2, t / 16.0);
        p.setPen(QPen(couleur, e));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(e / 2 + t * 0.06, e / 2 + t * 0.06, t - e - t * 0.12, t - e - t * 0.12), t * 0.22, t * 0.22);
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(std::max(6, int(t * (lettres.size() == 1 ? 0.55 : 0.42))));
        p.setFont(f);
        p.drawText(QRectF(0, 0, t, t), Qt::AlignCenter, lettres);
        p.end();
        icone.addPixmap(px);
    }
    return icone;
}

void DialogueBarre::remplir(QToolBar *barre, QMenuBar *menus, const QStringList &ids, const QStringList &avecTexte)
{
    for (QAction *x : barre->actions()) // copies des commandes sans icône (voir plus bas) : refaites à chaque fois
        if (x->property("pixane_copie").toBool())
            x->deleteLater();
    barre->clear();
    const QColor couleur = barre->palette().color(QPalette::ButtonText);
    bool avant = false; // pas de séparateur en tête ni deux de suite
    for (const QString &id : ids) {
        if (id == SEPARATEUR) {
            if (avant)
                barre->addSeparator();
            avant = false;
            continue;
        }
        QAction *a = trouver(menus, id);
        if (!a)
            continue;
        // icône seule, le nom dans la bulle ; une commande sans icône est montrée par une copie dessinée avec ses
        // initiales (la commande des menus reste sans icône)
        QAction *montree = a;
        if (a->icon().isNull()) {
            auto *c = new QAction(iconeLettres(a->text(), couleur), a->text(), barre);
            c->setProperty("pixane_copie", true);
            c->setCheckable(a->isCheckable());
            c->setChecked(a->isChecked());
            c->setEnabled(a->isEnabled());
            c->setToolTip(a->toolTip());
            connect(c, &QAction::triggered, a, [a] { a->trigger(); });
            connect(a, &QAction::changed, c, [a, c] {
                c->setEnabled(a->isEnabled());
                c->setChecked(a->isChecked());
                c->setText(a->text());
                c->setToolTip(a->toolTip());
            });
            montree = c;
        }
        barre->addAction(montree);
        avant = true;
        if (auto *b = qobject_cast<QToolButton *>(barre->widgetForAction(montree)))
            b->setToolButtonStyle(avecTexte.contains(id) ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    }
}

DialogueBarre::DialogueBarre(QMenuBar *menus, const QStringList &actuels, const QStringList &defaut, QWidget *parent)
    : QDialog(parent)
    , m_menus(menus)
    , m_defaut(defaut)
{
    setWindowTitle(tr("Personnaliser la barre d'outils"));
    auto *explication = new QLabel(tr("Choisissez les commandes les plus utilisées : elles seront à un clic, dans la "
                                      "barre du haut. Double-clic pour ajouter ou retirer."),
                                   this);
    explication->setWordWrap(true);

    m_disponibles = new QTreeWidget(this);
    m_disponibles->setHeaderLabels({tr("Commandes des menus"), tr("Raccourci")});
    m_disponibles->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_disponibles->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_disponibles->header()->setStretchLastSection(false);
    for (QAction *m : menus->actions()) {
        if (!m->menu())
            continue;
        auto *haut = new QTreeWidgetItem(m_disponibles, {sansEsperluette(m->text())});
        haut->setFlags(Qt::ItemIsEnabled);
        parcourir(m->menu(), QString(), [&](QAction *a, const QString &chemin) {
            if (a->objectName().isEmpty())
                return;
            QString texte = sansEsperluette(a->text());
            if (!chemin.isEmpty())
                texte = chemin.mid(1) + QStringLiteral(" › ") + texte;
            auto *it = new QTreeWidgetItem(haut, {texte, a->shortcut().toString(QKeySequence::NativeText)});
            it->setIcon(0, a->icon());
            it->setData(0, Qt::UserRole, a->objectName());
            it->setToolTip(0, a->toolTip());
        });
    }
    m_disponibles->expandAll();

    m_barre = new QListWidget(this);
    auto *gauche = new QVBoxLayout;
    gauche->addWidget(new QLabel(tr("Commandes disponibles"), this));
    gauche->addWidget(m_disponibles, 1);
    auto *droite = new QVBoxLayout;
    droite->addWidget(new QLabel(tr("Dans la barre d'outils (dans l'ordre)"), this));
    droite->addWidget(m_barre, 1);

    auto bouton = [this](const QString &texte, auto quoi) {
        auto *b = new QPushButton(texte, this);
        connect(b, &QPushButton::clicked, this, quoi);
        return b;
    };
    auto *milieu = new QVBoxLayout;
    milieu->addStretch();
    milieu->addWidget(bouton(tr("Ajouter →"), [this] { ajouter(); }));
    milieu->addWidget(bouton(tr("← Retirer"), [this] { retirer(); }));
    milieu->addSpacing(12);
    milieu->addWidget(bouton(tr("Monter"), [this] { deplacer(-1); }));
    milieu->addWidget(bouton(tr("Descendre"), [this] { deplacer(1); }));
    milieu->addSpacing(12);
    milieu->addWidget(bouton(tr("Ajouter un séparateur"), [this] {
        auto *it = new QListWidgetItem(QStringLiteral("──────────"));
        it->setData(Qt::UserRole, SEPARATEUR);
        const int r = m_barre->currentRow();
        m_barre->insertItem(r < 0 ? m_barre->count() : r + 1, it);
        m_barre->setCurrentItem(it);
    }));
    milieu->addWidget(bouton(tr("Par défaut"), [this] { montrer(m_defaut); }));
    milieu->addStretch();

    auto *listes = new QHBoxLayout;
    listes->addLayout(gauche, 3);
    listes->addLayout(milieu);
    listes->addLayout(droite, 2);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_disponibles, &QTreeWidget::itemDoubleClicked, this, [this] { ajouter(); });
    connect(m_barre, &QListWidget::itemDoubleClicked, this, [this] { retirer(); });

    auto *v = new QVBoxLayout(this);
    v->addWidget(explication);
    v->addLayout(listes, 1);
    v->addWidget(boutons);
    const int em = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(em * 62, em * 40);
    montrer(actuels);
}

void DialogueBarre::montrer(const QStringList &ids)
{
    m_barre->clear();
    for (const QString &id : ids) {
        if (id == SEPARATEUR) {
            auto *it = new QListWidgetItem(QStringLiteral("──────────"), m_barre);
            it->setData(Qt::UserRole, SEPARATEUR);
            continue;
        }
        QAction *a = trouver(m_menus, id);
        if (!a)
            continue;
        auto *it = new QListWidgetItem(a->icon(), sansEsperluette(a->text()), m_barre);
        it->setData(Qt::UserRole, id);
    }
}

void DialogueBarre::ajouter()
{
    QTreeWidgetItem *it = m_disponibles->currentItem();
    if (!it)
        return;
    const QString id = it->data(0, Qt::UserRole).toString();
    if (id.isEmpty())
        return;
    for (int r = 0; r < m_barre->count(); ++r)
        if (m_barre->item(r)->data(Qt::UserRole).toString() == id) { // déjà dans la barre : la montrer
            m_barre->setCurrentRow(r);
            return;
        }
    QAction *a = trouver(m_menus, id);
    auto *n = new QListWidgetItem(a ? a->icon() : QIcon(), a ? sansEsperluette(a->text()) : id);
    n->setData(Qt::UserRole, id);
    const int r = m_barre->currentRow();
    m_barre->insertItem(r < 0 ? m_barre->count() : r + 1, n);
    m_barre->setCurrentItem(n);
}

void DialogueBarre::retirer()
{
    delete m_barre->takeItem(m_barre->currentRow());
}

void DialogueBarre::deplacer(int sens)
{
    const int r = m_barre->currentRow();
    if (r < 0 || r + sens < 0 || r + sens >= m_barre->count())
        return;
    QListWidgetItem *it = m_barre->takeItem(r);
    m_barre->insertItem(r + sens, it);
    m_barre->setCurrentRow(r + sens);
}

QStringList DialogueBarre::choisis() const
{
    QStringList l;
    for (int r = 0; r < m_barre->count(); ++r)
        l << m_barre->item(r)->data(Qt::UserRole).toString();
    return l;
}
