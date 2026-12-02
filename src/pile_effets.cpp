#include "pile_effets.h"

#include "effets_image.h"
#include "effets_noms.h"
#include "icones.h"
#include "moteur.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr QSize VIGNETTE(224, 126);

// image d'exemple quand le clip n'en donne pas : dégradé avec des formes claires
QImage imageExemple()
{
    QImage im(VIGNETTE, QImage::Format_RGBA8888);
    QPainter p(&im);
    QLinearGradient g(0, 0, 0, im.height());
    g.setColorAt(0, QColor(40, 70, 120));
    g.setColorAt(1, QColor(15, 20, 35));
    p.fillRect(im.rect(), g);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(250, 230, 180));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(70, 45), 18, 18);
    p.setBrush(QColor(230, 90, 90));
    p.drawRoundedRect(QRectF(120, 60, 70, 45), 8, 8);
    p.setBrush(QColor(90, 200, 140));
    p.drawRect(QRectF(20, 95, 80, 20));
    p.end();
    return im;
}

} // namespace

// ------------------------------------------------------------------ galerie

DialogueEffets::DialogueEffets(const QImage &image, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Ajouter un effet"));
    resize(900, 640);
    auto *v = new QVBoxLayout(this);
    auto *haut = new QHBoxLayout;
    m_recherche = new QLineEdit(this);
    m_recherche->setPlaceholderText(tr("Rechercher un effet…"));
    m_recherche->setClearButtonEnabled(true);
    m_categorie = new QComboBox(this);
    m_categorie->addItem(tr("Toutes les catégories"), QString());
    for (const QString &c : EffetsNoms::categories())
        m_categorie->addItem(EffetsNoms::categorie(c), c);
    haut->addWidget(m_recherche, 1);
    haut->addWidget(m_categorie);
    v->addLayout(haut);

    m_liste = new QListWidget(this);
    m_liste->setViewMode(QListView::IconMode);
    m_liste->setIconSize(VIGNETTE);
    m_liste->setResizeMode(QListView::Adjust);
    m_liste->setMovement(QListView::Static);
    m_liste->setSpacing(6);
    m_liste->setWordWrap(true);
    m_liste->setUniformItemSizes(true);
    v->addWidget(m_liste, 1);
    m_description = new QLabel(this);
    m_description->setWordWrap(true);
    m_description->setMinimumHeight(m_description->fontMetrics().height() * 2 + 4);
    v->addWidget(m_description);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    QPushButton *ajouter = boutons->addButton(tr("Ajouter"), QDialogButtonBox::AcceptRole);
    ajouter->setEnabled(false);
    v->addWidget(boutons);

    // une vignette par effet : l'image du clip avec l'effet (réglages par défaut)
    QImage base = image.isNull() ? imageExemple() : image.convertToFormat(QImage::Format_RGBA8888);
    base = base.scaled(VIGNETTE, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
               .copy(QRect(QPoint(0, 0), VIGNETTE))
               .convertToFormat(QImage::Format_RGBA8888);
    for (const QString &cat : EffetsNoms::categories())
        for (const effets::Definition &d : effets::catalogue()) {
            if (cat != QLatin1String(d.categorie))
                continue;
            QImage im = base.copy();
            effets::appliquer(d.id, im.bits(), im.width(), im.height(), {}, 1.3, 7);
            auto *it = new QListWidgetItem(QIcon(QPixmap::fromImage(im)), EffetsNoms::effet(d.id), m_liste);
            it->setData(Qt::UserRole, QString::fromLatin1(d.id));
            it->setData(Qt::UserRole + 1, cat);
            it->setToolTip(EffetsNoms::description(d.id));
            it->setSizeHint(QSize(VIGNETTE.width() + 12, VIGNETTE.height() + fontMetrics().height() * 2 + 14));
        }
    connect(m_recherche, &QLineEdit::textChanged, this, &DialogueEffets::filtrer);
    connect(m_categorie, &QComboBox::currentIndexChanged, this, &DialogueEffets::filtrer);
    connect(m_liste, &QListWidget::currentItemChanged, this, [this, ajouter](QListWidgetItem *it) {
        ajouter->setEnabled(it);
        m_choisi = it ? it->data(Qt::UserRole).toString() : QString();
        m_description->setText(it ? QStringLiteral("<b>%1</b> — %2").arg(it->text(), EffetsNoms::description(m_choisi)) : QString());
    });
    connect(m_liste, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        m_choisi = it->data(Qt::UserRole).toString();
        accept();
    });
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_recherche->setFocus();
}

void DialogueEffets::filtrer()
{
    const QString texte = m_recherche->text().trimmed();
    const QString cat = m_categorie->currentData().toString();
    for (int i = 0; i < m_liste->count(); ++i) {
        QListWidgetItem *it = m_liste->item(i);
        const bool ok = (cat.isEmpty() || it->data(Qt::UserRole + 1).toString() == cat)
                        && (texte.isEmpty() || it->text().contains(texte, Qt::CaseInsensitive)
                            || EffetsNoms::description(it->data(Qt::UserRole).toString()).contains(texte, Qt::CaseInsensitive));
        it->setHidden(!ok);
    }
}

// ------------------------------------------------------------------ pile

PileEffets::PileEffets(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    auto *ajout = new QPushButton(icones::icone("ajouter"), tr("Ajouter un effet…"), this);
    ajout->setToolTip(tr("Lueur, rayons de lumière, VHS, vieux film, tourbillon, bande dessinée… : plus de 30 effets, "
                         "à empiler et régler."));
    connect(ajout, &QPushButton::clicked, this, &PileEffets::ajouter);
    v->addWidget(ajout);
    m_liste = new QVBoxLayout;
    m_liste->setContentsMargins(0, 0, 0, 0);
    v->addLayout(m_liste);
}

void PileEffets::montrer(int clip)
{
    m_clip = clip;
    reconstruire();
}

void PileEffets::reconstruire()
{
    const QVector<EffetAjoute> pile = m_clip ? m_moteur->clip(m_clip).effets.pile : QVector<EffetAjoute>();
    QStringList forme;
    for (const EffetAjoute &a : pile)
        forme << a.id + (a.actif ? "+" : "-");
    if (forme == m_forme && m_liste->count() == pile.size()) {
        // même pile : seulement les valeurs
        m_maj = true;
        for (int i = 0; i < pile.size(); ++i) {
            QWidget *w = m_liste->itemAt(i)->widget();
            for (QSlider *s : w->findChildren<QSlider *>()) {
                const int k = s->property("reglage").toInt();
                if (k < pile[i].valeurs.size())
                    s->setValue(int(std::lround(pile[i].valeurs[k])));
            }
            for (QComboBox *c : w->findChildren<QComboBox *>()) {
                const int k = c->property("reglage").toInt();
                if (k < pile[i].valeurs.size())
                    c->setCurrentIndex(int(pile[i].valeurs[k]));
            }
        }
        m_maj = false;
        return;
    }
    m_forme = forme;
    while (QLayoutItem *it = m_liste->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater(); // peut être en train d'envoyer son signal (case, bouton)
        }
        delete it;
    }
    m_maj = true;
    for (int i = 0; i < pile.size(); ++i) {
        const EffetAjoute &a = pile[i];
        const effets::Definition *d = effets::definition(a.id.toStdString());
        if (!d)
            continue;
        auto *cadre = new QWidget(this);
        cadre->setObjectName("effet_ajoute");
        auto *v = new QVBoxLayout(cadre);
        v->setContentsMargins(0, 6, 0, 6);
        auto *entete = new QHBoxLayout;
        auto *actif = new QCheckBox(EffetsNoms::effet(a.id), cadre);
        actif->setChecked(a.actif);
        actif->setToolTip(EffetsNoms::description(a.id) + "\n" + tr("Décocher pour voir le clip sans cet effet."));
        QFont gras = actif->font();
        gras.setBold(true);
        actif->setFont(gras);
        connect(actif, &QCheckBox::toggled, this, [this, i](bool oui) { activer(i, oui); });
        entete->addWidget(actif, 1);
        auto bouton = [&](const QString &texte, const QString &aide, int sens, bool permis) {
            auto *b = new QToolButton(cadre);
            if (sens == 0)
                b->setIcon(icones::icone("supprimer"));
            else
                b->setText(texte);
            b->setToolTip(aide);
            b->setAutoRaise(true);
            b->setEnabled(permis);
            connect(b, &QToolButton::clicked, this, [this, i, sens] { deplacer(i, sens); });
            entete->addWidget(b);
        };
        bouton(QStringLiteral("▲"), tr("Monter (appliqué plus tôt)"), -1, i > 0);
        bouton(QStringLiteral("▼"), tr("Descendre (appliqué plus tard)"), 1, i < pile.size() - 1);
        bouton(QString(), tr("Retirer cet effet"), 0, true);
        v->addLayout(entete);
        auto *f = new QFormLayout;
        f->setContentsMargins(0, 0, 0, 0);
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
        for (int k = 0; k < int(d->reglages.size()); ++k) {
            const effets::Reglage &r = d->reglages[k];
            const double valeur = k < a.valeurs.size() ? a.valeurs[k] : r.defaut;
            const QString nom = EffetsNoms::reglage(QString::fromLatin1(r.cle));
            if (r.choix > 0) {
                auto *c = new QComboBox(cadre);
                c->addItems(EffetsNoms::choix(a.id, QString::fromLatin1(r.cle)));
                c->setCurrentIndex(int(valeur));
                c->setProperty("reglage", k);
                connect(c, &QComboBox::currentIndexChanged, this, [this, i, k](int n) { changer(i, k, n); });
                f->addRow(nom, c);
                continue;
            }
            auto *ligne = new QWidget(cadre);
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            auto *s = new QSlider(Qt::Horizontal, ligne);
            s->setRange(int(r.min), int(r.max));
            s->setValue(int(std::lround(valeur)));
            s->setProperty("reglage", k);
            auto *n = new QSpinBox(ligne);
            n->setRange(int(r.min), int(r.max));
            n->setValue(s->value());
            n->setFixedWidth(n->fontMetrics().horizontalAdvance(QStringLiteral("-0000")) + 28);
            connect(s, &QSlider::valueChanged, n, &QSpinBox::setValue);
            connect(n, &QSpinBox::valueChanged, s, &QSlider::setValue);
            connect(s, &QSlider::valueChanged, this, [this, i, k](int x) { changer(i, k, x); });
            h->addWidget(s, 1);
            h->addWidget(n);
            f->addRow(nom, ligne);
        }
        v->addLayout(f);
        m_liste->addWidget(cadre);
    }
    m_maj = false;
}

void PileEffets::ajouter()
{
    if (!m_clip)
        return;
    const ClipPose c = m_moteur->clip(m_clip);
    const int pos = std::clamp(m_moteur->position(), c.debut, c.debut + c.duree() - 1);
    DialogueEffets d(m_moteur->imageDuClip(m_clip, pos, QSize(448, 252)), window());
    if (d.exec() != QDialog::Accepted || d.choisi().isEmpty())
        return;
    Effets e = c.effets;
    EffetAjoute a;
    a.id = d.choisi();
    for (double x : effets::valeursParDefaut(a.id.toStdString()))
        a.valeurs << x;
    e.pile << a;
    m_moteur->reglerEffets(m_clip, e);
    reconstruire();
}

void PileEffets::changer(int index, int reglage, double valeur)
{
    if (m_maj || !m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    if (index >= e.pile.size())
        return;
    EffetAjoute &a = e.pile[index];
    const QVector<double> defaut = [&] {
        QVector<double> v;
        for (double x : effets::valeursParDefaut(a.id.toStdString()))
            v << x;
        return v;
    }();
    while (a.valeurs.size() < defaut.size())
        a.valeurs << defaut[a.valeurs.size()];
    if (reglage >= a.valeurs.size())
        return;
    a.valeurs[reglage] = valeur;
    m_moteur->reglerEffets(m_clip, e);
}

void PileEffets::deplacer(int index, int sens)
{
    if (!m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    if (index < 0 || index >= e.pile.size())
        return;
    if (sens == 0)
        e.pile.removeAt(index);
    else if (index + sens >= 0 && index + sens < e.pile.size())
        e.pile.swapItemsAt(index, index + sens);
    else
        return;
    m_moteur->reglerEffets(m_clip, e);
    reconstruire();
}

void PileEffets::activer(int index, bool oui)
{
    if (m_maj || !m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    if (index >= e.pile.size())
        return;
    e.pile[index].actif = oui;
    m_moteur->reglerEffets(m_clip, e);
    m_forme.clear(); // l'en-tête change
    reconstruire();
}
