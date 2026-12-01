#include "titre_panneau.h"

#include "icones.h"

#include <QAction>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

TitrePanneau::TitrePanneau(QMainWindow *fenetre, QDockWidget *panneau)
    : QWidget(panneau), m_fenetre(fenetre), m_panneau(panneau)
{
    // dans une boîte : caché directement, le contenu ferait aussi rétrécir la largeur du panneau
    m_contenu = panneau->widget();
    auto *boite = new QWidget(panneau);
    auto *v = new QVBoxLayout(boite);
    v->setContentsMargins(0, 0, 0, 0);
    v->addWidget(m_contenu);
    panneau->setWidget(boite);
    m_contenu->show();

    auto *l = new QHBoxLayout(this);
    l->setContentsMargins(4, 4, 4, 2);
    l->setSpacing(0);
    auto bouton = [this](const char *nom) {
        auto *b = new QToolButton(this);
        b->setObjectName(QLatin1String(nom));
        b->setAutoRaise(true);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };
    m_fleche = bouton("titre_panneau");
    m_fleche->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_fleche->setText(panneau->windowTitle());
    l->addWidget(m_fleche);
    l->addStretch(1);
    m_detacher = bouton("bouton_panneau");
    m_detacher->setToolTip(tr("Détacher le panneau, ou le remettre dans la fenêtre"));
    l->addWidget(m_detacher);
    m_fermer = bouton("bouton_panneau");
    m_fermer->setToolTip(tr("Fermer le panneau (menu Affichage pour le remettre)"));
    l->addWidget(m_fermer);
    for (auto *b : {m_fleche, m_detacher, m_fermer})
        b->setIconSize(QSize(14, 14));
    connect(m_fleche, &QToolButton::clicked, this, [this] { replier(!m_replie); });
    connect(m_detacher, &QToolButton::clicked, this, [this] { m_panneau->setFloating(!m_panneau->isFloating()); });
    connect(m_fermer, &QToolButton::clicked, m_panneau, &QDockWidget::close);
    // détaché, remis, mis en onglet, montré ou caché : les hauteurs suivent
    auto plusTard = [fenetre] { QTimer::singleShot(0, fenetre, [fenetre] { accorder(fenetre); }); };
    connect(panneau, &QDockWidget::topLevelChanged, this, plusTard);
    connect(panneau, &QDockWidget::dockLocationChanged, this, plusTard);
    connect(panneau->toggleViewAction(), &QAction::toggled, this, plusTard);
    panneau->setTitleBarWidget(this);
    majIcones();
}

QSize TitrePanneau::minimumSizeHint() const
{
    return {60, QWidget::minimumSizeHint().height()};
}

void TitrePanneau::majIcones()
{
    m_fleche->setIcon(icones::icone(m_replie ? QStringLiteral("image_suiv") : QStringLiteral("deplie")));
    m_fleche->setToolTip(m_replie ? tr("Déplier le panneau") : tr("Réduire le panneau"));
    m_detacher->setIcon(icones::icone(QStringLiteral("detacher")));
    m_fermer->setIcon(icones::icone(QStringLiteral("fermer")));
}

void TitrePanneau::replier(bool oui)
{
    if (oui == m_replie)
        return;
    // détaché ou en onglet : rien à gagner, le panneau reste ouvert
    if (oui && (m_panneau->isFloating() || !m_fenetre->tabifiedDockWidgets(m_panneau).isEmpty()))
        return;
    if (oui)
        m_hauteur = m_panneau->height();
    m_replie = oui;
    accorder(m_fenetre);
    if (!oui && !m_panneau->isFloating())
        m_fenetre->resizeDocks({m_panneau}, {qMax(m_hauteur, 220)}, Qt::Vertical);
}

void TitrePanneau::accorder(QMainWindow *fenetre)
{
    const auto titres = fenetre->findChildren<TitrePanneau *>();
    for (TitrePanneau *t : titres)
        if (t->m_replie && (t->m_panneau->isFloating() || !fenetre->tabifiedDockWidgets(t->m_panneau).isEmpty()))
            t->m_replie = false;
    for (TitrePanneau *t : titres) {
        // dans une colonne où tout est replié, le dernier panneau garde la place restante
        bool seul = true, dernier = true;
        for (auto *d : fenetre->findChildren<QDockWidget *>()) {
            if (d == t->m_panneau || d->isFloating() || d->isHidden()
                || fenetre->dockWidgetArea(d) != fenetre->dockWidgetArea(t->m_panneau))
                continue;
            auto *autre = qobject_cast<TitrePanneau *>(d->titleBarWidget());
            if (!autre || !autre->m_replie)
                seul = false;
            else if (d->y() > t->m_panneau->y())
                dernier = false;
        }
        t->m_contenu->setVisible(!t->m_replie);
        const int barre = t->sizeHint().height();
        t->m_panneau->setMinimumHeight(t->m_replie ? barre : 0);
        t->m_panneau->setMaximumHeight(t->m_replie && !(seul && dernier) ? barre : QWIDGETSIZE_MAX);
        t->majIcones();
    }
}
