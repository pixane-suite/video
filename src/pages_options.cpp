#include "pages_options.h"

#include <QCoreApplication>
#include <QEvent>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QScreen>
#include <QScrollArea>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace options {

namespace {
const char *const LISTE = "pixane_liste_rubriques";
// largeur des pages (comme le MaxWidth de TwinPanel), en largeur de « M » de la police
int largeurPage(const QWidget *w)
{
    return w->fontMetrics().horizontalAdvance(QLatin1Char('M')) * 52;
}

} // namespace

QTabWidget *rubriques(QWidget *parent, QBoxLayout *dans)
{
    const int em = parent->fontMetrics().horizontalAdvance(QLatin1Char('M'));
    auto *ligne = new QHBoxLayout;
    auto *liste = new QListWidget(parent);
    liste->setObjectName(QStringLiteral("rubriques"));
    liste->setFrameShape(QFrame::NoFrame);
    liste->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    liste->setFixedWidth(em * 8);
    liste->setFocusPolicy(Qt::StrongFocus);
    auto *pages = new QTabWidget(parent);
    pages->setObjectName(QStringLiteral("pages_options"));
    pages->tabBar()->hide();
    pages->setDocumentMode(true);
    pages->setProperty(LISTE, QVariant::fromValue(static_cast<QObject *>(liste)));
    QObject::connect(liste, &QListWidget::currentRowChanged, pages, [pages](int i) {
        if (i >= 0)
            pages->setCurrentIndex(i);
    });
    QObject::connect(pages, &QTabWidget::currentChanged, liste, [liste](int i) {
        if (liste->currentRow() != i)
            liste->setCurrentRow(i);
    });
    ligne->addWidget(liste);
    ligne->addSpacing(em);
    ligne->addWidget(pages, 1);
    dans->addLayout(ligne, 1);
    return pages;
}

QFormLayout *page(QTabWidget *pages, const QString &titre)
{
    const int em = pages->fontMetrics().horizontalAdvance(QLatin1Char('M'));
    auto *w = new QWidget;
    w->setObjectName(QStringLiteral("page_options"));
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, em, 0);
    auto *t = new QLabel(titre, w);
    t->setObjectName(QStringLiteral("titre_page"));
    l->addWidget(t);
    auto *contenu = new QWidget(w);
    contenu->setFixedWidth(largeurPage(pages)); // largeur fixe (comme TwinPanel) : la hauteur des textes est juste
    auto *f = new QFormLayout(contenu);
    f->setContentsMargins(0, 0, 0, 0);
    f->setRowWrapPolicy(QFormLayout::WrapAllRows); // libellé au-dessus du champ
    f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    f->setLabelAlignment(Qt::AlignLeft);
    f->setVerticalSpacing(pages->fontMetrics().height() / 2);
    // à gauche, jusqu'à la largeur prévue ; le reste de la place reste vide à droite (comme TwinPanel)
    auto *ligne = new QHBoxLayout;
    ligne->setContentsMargins(0, 0, 0, 0);
    ligne->addWidget(contenu, 1);
    ligne->addStretch(0);
    l->addLayout(ligne);
    l->addStretch();
    // petit écran : la page défile au lieu de dépasser en bas
    auto *zone = new QScrollArea(pages);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setWidgetResizable(true);
    zone->setObjectName(QStringLiteral("zone_options")); // trop étroite (grand texte) : défile aussi de côté
    zone->setWidget(w);
    pages->addTab(zone, titre);
    if (auto *liste = qobject_cast<QListWidget *>(pages->property(LISTE).value<QObject *>())) {
        liste->addItem(titre);
        // assez large pour la plus longue rubrique (en gras quand elle est choisie), quelle que soit la police
        QFont gras = liste->font();
        gras.setBold(true);
        const int em = QFontMetrics(gras).horizontalAdvance(QLatin1Char('M'));
        liste->setFixedWidth(std::max(liste->width(), QFontMetrics(gras).horizontalAdvance(titre) + em * 4));
        if (liste->count() == 1)
            liste->setCurrentRow(0);
    }
    return f;
}

QWidget *depliable(const QString &titre, QWidget *contenu, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    auto *b = new QToolButton(w);
    b->setObjectName(QStringLiteral("depliable"));
    b->setText(titre);
    b->setCheckable(true);
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setArrowType(Qt::RightArrow);
    b->setAutoRaise(true);
    l->addWidget(b);
    contenu->setParent(w);
    contenu->setVisible(false);
    l->addWidget(contenu);
    QObject::connect(b, &QToolButton::toggled, w, [b, contenu](bool ouvert) {
        b->setArrowType(ouvert ? Qt::DownArrow : Qt::RightArrow);
        contenu->setVisible(ouvert);
        // la hauteur des textes sur plusieurs lignes change : faire recalculer toute la page
        for (QWidget *p = contenu; p; p = p->parentWidget()) {
            p->updateGeometry();
            if (p->layout())
                p->layout()->invalidate();
            // la zone qui défile ne suit pas d'elle-même : sans cela, la page dépliée garde son ancienne hauteur et
            // ses éléments se chevauchent
            if (auto *zone = qobject_cast<QScrollArea *>(p))
                QCoreApplication::postEvent(zone, new QEvent(QEvent::LayoutRequest));
        }
    });
    return w;
}

void ajusterLargeur(QWidget *fenetre, QTabWidget *pages)
{
    auto *liste = qobject_cast<QListWidget *>(pages->property(LISTE).value<QObject *>());
    const int em = fenetre->fontMetrics().horizontalAdvance(QLatin1Char('M'));
    int large = largeurPage(pages) + em * 8 + (liste ? liste->width() : 0);
    if (const QScreen *ecran = fenetre->screen())
        large = std::min(large, ecran->availableGeometry().width());
    fenetre->setMinimumWidth(std::max(fenetre->minimumWidth(), large));
    if (fenetre->width() < large)
        fenetre->resize(large, fenetre->height());
}

QLabel *note(const QString &texte, QWidget *parent)
{
    auto *n = new QLabel(texte, parent);
    n->setObjectName(QStringLiteral("discret"));
    n->setWordWrap(true);
    return n;
}

} // namespace options
