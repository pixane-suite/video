#include "carte_proprietes.h"

#include "icones.h"
#include "theme.h"

#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QVBoxLayout>

namespace {

QString tr(const char *s) { return QCoreApplication::translate("CarteProp", s); }

void marquer(QWidget *w, bool ouverte)       // le thème change la bordure (« ouverte »)
{
    w->setProperty("ouverte", ouverte);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

class Tete : public QWidget                  // haut cliquable d'une carte ou d'une ligne (souris et clavier)
{
public:
    explicit Tete(QWidget *parent) : QWidget(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
    }
    std::function<void()> clic;

protected:
    void mousePressEvent(QMouseEvent *e) override { e->setAccepted(e->button() == Qt::LeftButton); }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint()) && clic)
            clic();
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) && clic)
            clic();
        else
            QWidget::keyPressEvent(e);
    }
    void paintEvent(QPaintEvent *) override
    {
        if (!hasFocus())
            return;
        QPainter p(this);
        p.setPen(QPen(QColor(theme::courantes().accent), 1, Qt::DotLine));
        p.drawRect(rect().adjusted(1, 1, -2, -2));
    }
};

} // namespace

CarteProp::CarteProp(const QString &i, const QString &titre, const QString &icone, const QString &resume, QWidget *parent)
    : QFrame(parent), id(i), m_nom(titre)
{
    setObjectName("carte_prop");
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(1, 1, 1, 1);
    v->setSpacing(0);
    auto *tete = new Tete(this);
    tete->setAccessibleName(titre);
    tete->clic = [this] { if (clic) clic(); };
    auto *h = new QHBoxLayout(tete);
    h->setContentsMargins(10, 7, 12, 7);
    h->setSpacing(10);
    auto *im = new QLabel(tete);
    im->setPixmap(icones::icone(icone, 22).pixmap(22, 22));
    h->addWidget(im);
    auto *textes = new QVBoxLayout;
    textes->setSpacing(0);
    auto *nom = new QLabel(titre, tete);
    nom->setObjectName("carte_titre");
    textes->addWidget(nom);
    m_resume = new QLabel(tete);
    m_resume->setObjectName("carte_resume");
    m_resume->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // jamais plus large que le panneau
    textes->addWidget(m_resume);
    h->addLayout(textes, 1);
    m_point = new QLabel(QStringLiteral("●"), tete);
    m_point->setObjectName("carte_point");
    m_point->setToolTip(tr("Quelque chose a été réglé ici"));
    m_point->hide();
    h->addWidget(m_point);
    v->addWidget(tete);
    m_corps = new QWidget(this);
    m_pile = new QVBoxLayout(m_corps);
    m_pile->setContentsMargins(5, 0, 5, 6);
    m_pile->setSpacing(6);
    v->addWidget(m_corps);
    m_corps->hide();
    setResume(resume);
}

void CarteProp::setResume(const QString &t)
{
    m_resume->setText(t);
    m_resume->setToolTip(t);
    m_resume->setVisible(!t.isEmpty());
}

void CarteProp::setModifiee(bool oui) { m_point->setVisible(oui); }

void CarteProp::ouvrir(bool oui)
{
    if (m_ouverte == oui)
        return;
    m_ouverte = oui;
    m_corps->setVisible(oui);
    marquer(this, oui);
}

// ---- poignée d'ordre : tirer vers le haut ou le bas ; un simple clic propose Monter / Descendre (clavier, petits écrans)
class Poignee : public QLabel
{
public:
    Poignee(LigneProp *l, const std::function<void(int)> &d) : QLabel(QStringLiteral("⠿"), l), m_ligne(l), m_deplacer(d)
    {
        setObjectName("carte_resume");
        setProperty("cible", "poignee_effet");      // captures des tutoriels
        setCursor(Qt::SizeVerCursor);
        setToolTip(tr("Tirer pour changer l'ordre ; cliquer pour monter ou descendre"));
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        m_depart = e->globalPosition().y();
        m_tire = false;
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (std::abs(e->globalPosition().y() - m_depart) > 5)
            m_tire = true;
        if (!m_tire)
            return;
        const auto l = m_ligne->soeurs();
        const int c = cible(e->globalPosition().toPoint());
        if (!m_trait) {
            m_trait = new QFrame(m_ligne->parentWidget());
            m_trait->setStyleSheet(QStringLiteral("background: %1;").arg(theme::courantes().accent));
        }
        const QRect r = l[c]->geometry();
        m_trait->setGeometry(r.x(), c > l.indexOf(m_ligne) ? r.bottom() + 2 : r.y() - 4, r.width(), 3);
        m_trait->show();
        m_trait->raise();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        delete m_trait;
        m_trait = nullptr;
        const auto l = m_ligne->soeurs();
        const int ici = l.indexOf(m_ligne);
        const auto deplacer = m_deplacer;    // la ligne est refaite pendant l'appel
        if (m_tire) {
            if (const int c = cible(e->globalPosition().toPoint()); c != ici)
                deplacer(c);
            return;
        }
        QMenu m;
        QAction *haut = m.addAction(tr("Monter (s'applique plus tôt)"));
        QAction *bas = m.addAction(tr("Descendre (s'applique plus tard)"));
        haut->setEnabled(ici > 0);
        bas->setEnabled(ici + 1 < l.size());
        const QAction *a = m.exec(e->globalPosition().toPoint());
        if (a)
            deplacer(a == haut ? ici - 1 : ici + 1);
    }

private:
    int cible(const QPoint &global) const
    {
        const auto l = m_ligne->soeurs();
        const int y = m_ligne->parentWidget()->mapFromGlobal(global).y();
        int meilleure = 0;
        for (int i = 0; i < l.size(); ++i)
            if (std::abs(l[i]->geometry().center().y() - y) < std::abs(l[meilleure]->geometry().center().y() - y))
                meilleure = i;
        return meilleure;
    }
    LigneProp *m_ligne;
    std::function<void(int)> m_deplacer;
    double m_depart = 0;
    bool m_tire = false;
    QFrame *m_trait = nullptr;
};

LigneProp::LigneProp(const QString &titre, QWidget *parent) : QGroupBox(parent)
{
    setObjectName("ligne_prop");
    setProperty("titre", titre);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(1, 1, 1, 1);
    v->setSpacing(0);
    auto *tete = new Tete(this);
    tete->setAccessibleName(titre);
    tete->clic = [this] { if (clic) clic(); };
    m_haut = new QHBoxLayout(tete);
    m_haut->setContentsMargins(8, 4, 6, 4);
    m_haut->setSpacing(6);
    m_fleche = new QLabel(QStringLiteral("▸"), tete);
    m_fleche->setObjectName("carte_resume");
    m_haut->addWidget(m_fleche);
    auto *nom = new QLabel(titre, tete);
    nom->setObjectName("carte_titre");
    nom->setToolTip(titre);
    nom->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_haut->addWidget(nom, 1);
    v->addWidget(tete);
    m_corps = new QWidget(this);
    m_form = new QFormLayout(m_corps);
    m_form->setContentsMargins(5, 2, 4, 6);
    v->addWidget(m_corps);
    m_corps->hide();
}

void LigneProp::ouvrir(bool oui)
{
    if (m_ouverte == oui)
        return;
    m_ouverte = oui;
    m_corps->setVisible(oui);
    m_fleche->setText(oui ? QStringLiteral("▾") : QStringLiteral("▸"));
    marquer(this, oui);
}

void LigneProp::ajouterBouton(QWidget *w) { m_haut->addWidget(w); }

void LigneProp::permettreOrdre(const std::function<void(int)> &deplacer) { m_haut->insertWidget(0, new Poignee(this, deplacer)); }

static void lignesDe(QLayout *p, QList<LigneProp *> &l)      // aussi dans les mises en page imbriquées
{
    for (int i = 0; p && i < p->count(); ++i)
        if (QLayout *sous = p->itemAt(i)->layout())
            lignesDe(sous, l);
        else if (auto *x = dynamic_cast<LigneProp *>(p->itemAt(i)->widget()))
            l << x;
}

QList<LigneProp *> LigneProp::soeurs() const
{
    QList<LigneProp *> l;
    if (parentWidget())
        lignesDe(parentWidget()->layout(), l);
    return l;
}

OeilProp::OeilProp(QWidget *parent) : QCheckBox(parent)
{
    setCursor(Qt::PointingHandCursor);
    setObjectName("oeil_effet");
    setToolTip(tr("Montrer / cacher"));
}

QSize OeilProp::sizeHint() const { return {24, 24}; }

void OeilProp::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const auto &c = theme::courantes();
    if (underMouse() || hasFocus()) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(c.survol));
        p.setRenderHint(QPainter::Antialiasing);
        p.drawRoundedRect(rect(), 5, 5);
    }
    const QString couleur = isChecked() ? c.texte : c.discret;
    icones::icone("oeil", couleur, couleur, 18).paint(&p, rect().adjusted(3, 3, -3, -3));
    if (!isChecked()) {
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(couleur), 1.6));
        p.drawLine(6, height() - 6, width() - 6, 6);
    }
}
