#include "pile_effets.h"

#include "effets_image.h"
#include "effets_noms.h"
#include "icones.h"
#include "moteur.h"
#include "ofx_hote.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <cmath>
#include <cstring>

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

// image (peut-être transparente, plugin OpenFX) posée sur un damier
QImage surDamier(const QImage &im)
{
    QImage r(im.size(), QImage::Format_RGBA8888);
    QPainter p(&r);
    const int c = 8;
    for (int y = 0; y < r.height(); y += c)
        for (int x = 0; x < r.width(); x += c)
            p.fillRect(x, y, c, c, ((x / c + y / c) % 2) ? QColor(70, 70, 70) : QColor(110, 110, 110));
    p.drawImage(0, 0, im);
    p.end();
    return r;
}

QString versQt(const std::string &s) { return QString::fromStdString(s); }

const ofx::Plugin *pluginOfx(const QString &id)
{
    return effets::estOfx(id.toStdString()) ? ofx::plugin(id.mid(int(std::strlen(ofx::PREFIXE))).toStdString()) : nullptr;
}

QString nomEffet(const QString &id)
{
    if (effets::estOfx(id.toStdString())) {
        const ofx::Plugin *p = pluginOfx(id);
        return p ? versQt(p->libelle) : id.mid(int(std::strlen(ofx::PREFIXE)));
    }
    return EffetsNoms::effet(id);
}

QString descriptionEffet(const QString &id)
{
    if (effets::estOfx(id.toStdString())) {
        const ofx::Plugin *p = pluginOfx(id);
        if (!p)
            return PileEffets::tr("Plugin OpenFX introuvable : il n'est plus installé sur cet ordinateur.");
        return PileEffets::tr("Plugin OpenFX (%1)").arg(p->groupe.empty() ? versQt(p->id) : versQt(p->groupe));
    }
    return EffetsNoms::description(id);
}

// une ligne de réglage affichée (effet Pixane ou paramètre OpenFX, une ligne par valeur)
struct Ligne {
    enum Genre { Entier, Reel, Case, Choix } genre = Entier;
    QString nom;
    double min = 0, max = 100, defaut = 0;
    QStringList choix;
};

QVector<Ligne> lignesDe(const QString &id)
{
    QVector<Ligne> l;
    if (effets::estOfx(id.toStdString())) {
        const ofx::Plugin *p = pluginOfx(id);
        if (!p)
            return l;
        const QStringList composantes{PileEffets::tr("rouge"), PileEffets::tr("vert"), PileEffets::tr("bleu"), PileEffets::tr("opacité")};
        for (const ofx::Parametre &q : p->parametres)
            for (int i = 0; i < q.dimensions; ++i) {
                Ligne g;
                g.nom = versQt(q.libelle);
                const bool couleur = q.type == ofx::Type::Couleur || q.type == ofx::Type::CouleurAlpha;
                if (q.dimensions > 1)
                    g.nom += QStringLiteral(" (%1)").arg(couleur ? composantes[std::min(i, 3)]
                                                                 : QString(QChar(i < 3 ? "xyz"[i] : 'w')));
                g.genre = q.type == ofx::Type::Case ? Ligne::Case : q.type == ofx::Type::Choix ? Ligne::Choix
                        : (q.type == ofx::Type::Entier || q.type == ofx::Type::Entier2D) ? Ligne::Entier : Ligne::Reel;
                g.min = q.min, g.max = q.max;
                g.defaut = i < int(q.defaut.size()) ? q.defaut[i] : 0;
                for (const std::string &c : q.choix)
                    g.choix << versQt(c);
                l << g;
            }
        return l;
    }
    if (const effets::Definition *d = effets::definition(id.toStdString()))
        for (const effets::Reglage &r : d->reglages) {
            Ligne g;
            g.nom = EffetsNoms::reglage(QString::fromLatin1(r.cle));
            g.genre = r.choix > 0 ? Ligne::Choix : Ligne::Entier;
            g.min = r.min, g.max = r.max, g.defaut = r.defaut;
            if (r.choix > 0)
                g.choix = EffetsNoms::choix(id, QString::fromLatin1(r.cle));
            l << g;
        }
    return l;
}

constexpr int PAS_REEL = 1000; // crans du curseur des réglages à virgule

} // namespace

// ------------------------------------------------------------------ galerie

DialogueEffets::DialogueEffets(const QImage &image, QWidget *parent, bool son)
    : QDialog(parent)
{
    setWindowTitle(son ? tr("Ajouter un effet au son") : tr("Ajouter un effet"));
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
    const std::vector<ofx::Plugin> &plugins = son ? std::vector<ofx::Plugin>() : ofx::plugins();
    if (!plugins.empty())
        m_categorie->addItem(tr("Plugins OpenFX"), QStringLiteral("ofx"));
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
    if (son) {
        m_categorie->hide();
        // une vignette par effet du son : onde dessinée, avec la couleur de la piste son
        const QColor accent = palette().color(QPalette::Highlight);
        int n = 0;
        for (const effets::Definition &d : effets::catalogue()) {
            if (!effets::estSon(d.id))
                continue;
            QPixmap pm(VIGNETTE);
            pm.fill(QColor(28, 30, 38));
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(accent, 2.2));
            QPainterPath onde;
            const double h = VIGNETTE.height() / 2.0;
            for (int x = 8; x < VIGNETTE.width() - 8; ++x) {
                const double t = x / double(VIGNETTE.width());
                const double y = h + std::sin(t * (10 + n % 5 * 4) + n) * h * (0.25 + 0.5 * std::abs(std::sin(t * 3.1 + n)));
                if (x == 8)
                    onde.moveTo(x, y);
                else
                    onde.lineTo(x, y);
            }
            p.drawPath(onde);
            p.end();
            ++n;
            auto *it = new QListWidgetItem(QIcon(pm), EffetsNoms::effet(d.id), m_liste);
            it->setData(Qt::UserRole, QString::fromLatin1(d.id));
            it->setData(Qt::UserRole + 1, QStringLiteral("son"));
            it->setToolTip(EffetsNoms::description(d.id));
            it->setSizeHint(QSize(VIGNETTE.width() + 12, VIGNETTE.height() + fontMetrics().height() * 2 + 14));
        }
    }
    for (const QString &cat : son ? QStringList() : EffetsNoms::categories())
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
    // plugins OpenFX installés sur l'ordinateur (vignette calculée par le plugin)
    for (const ofx::Plugin &p : plugins) {
        const QString id = QString::fromLatin1(ofx::PREFIXE) + versQt(p.id);
        QImage im = base.copy();
        effets::appliquer(id.toStdString(), im.bits(), im.width(), im.height(), effets::valeursParDefaut(id.toStdString()), 1.3, 7);
        im = surDamier(im);
        auto *it = new QListWidgetItem(QIcon(QPixmap::fromImage(im)), versQt(p.libelle), m_liste);
        it->setData(Qt::UserRole, id);
        it->setData(Qt::UserRole + 1, QStringLiteral("ofx"));
        it->setToolTip(descriptionEffet(id));
        it->setSizeHint(QSize(VIGNETTE.width() + 12, VIGNETTE.height() + fontMetrics().height() * 2 + 14));
    }
    connect(m_recherche, &QLineEdit::textChanged, this, &DialogueEffets::filtrer);
    connect(m_categorie, &QComboBox::currentIndexChanged, this, &DialogueEffets::filtrer);
    connect(m_liste, &QListWidget::currentItemChanged, this, [this, ajouter](QListWidgetItem *it) {
        ajouter->setEnabled(it);
        m_choisi = it ? it->data(Qt::UserRole).toString() : QString();
        m_description->setText(it ? QStringLiteral("<b>%1</b> — %2").arg(it->text(), descriptionEffet(m_choisi)) : QString());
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
                            || descriptionEffet(it->data(Qt::UserRole).toString()).contains(texte, Qt::CaseInsensitive));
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
        // même pile : seulement les valeurs (à la tête de lecture pour les réglages animés)
        const Effets ef = m_moteur->clip(m_clip).effets;
        const int image = imageCle();
        m_maj = true;
        for (int i = 0; i < pile.size(); ++i) {
            QWidget *w = m_liste->itemAt(i)->widget();
            for (QWidget *x : w->findChildren<QWidget *>()) {
                if (auto *b = qobject_cast<QToolButton *>(x); b && b->property("cle").isValid()) {
                    const QString nom = cles::pile(i, b->property("cle").toInt());
                    const bool anime = ef.aDesCles(nom);
                    const bool ici = anime && ef.cles.value(nom).contains(image);
                    b->setChecked(ici);
                    b->setText(ici ? QStringLiteral("◆") : QStringLiteral("◇"));
                    b->setStyleSheet(anime ? QStringLiteral("color: #ffb020; font-weight: bold;") : QString());
                    continue;
                }
                const QVariant pr = x->property("reglage");
                if (!pr.isValid() || pr.toInt() >= pile[i].valeurs.size())
                    continue;
                const QString nom = cles::pile(i, pr.toInt());
                const double v = ef.aDesCles(nom) ? cles::valeur(ef.cles.value(nom), image, pile[i].valeurs[pr.toInt()])
                                                  : pile[i].valeurs[pr.toInt()];
                if (auto *n = qobject_cast<QSpinBox *>(x))
                    n->setValue(int(std::lround(v)));
                else if (auto *d = qobject_cast<QDoubleSpinBox *>(x))
                    d->setValue(v);
                else if (auto *c = qobject_cast<QComboBox *>(x))
                    c->setCurrentIndex(int(v));
                else if (auto *k = qobject_cast<QCheckBox *>(x))
                    k->setChecked(v > 0.5);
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
        const QVector<Ligne> lignes = lignesDe(a.id);
        const bool manque = effets::estOfx(a.id.toStdString()) ? !pluginOfx(a.id) : !effets::definition(a.id.toStdString());
        auto *cadre = new QWidget(this);
        cadre->setObjectName("effet_ajoute");
        auto *v = new QVBoxLayout(cadre);
        v->setContentsMargins(0, 6, 0, 6);
        auto *entete = new QHBoxLayout;
        auto *actif = new QCheckBox(nomEffet(a.id), cadre);
        actif->setChecked(a.actif);
        actif->setToolTip(descriptionEffet(a.id) + "\n" + tr("Décocher pour voir le clip sans cet effet."));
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
        if (manque) {
            auto *m = new QLabel(descriptionEffet(a.id), cadre);
            m->setWordWrap(true);
            v->addWidget(m);
        }
        auto *f = new QFormLayout;
        f->setContentsMargins(0, 0, 0, 0);
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
        for (int k = 0; k < lignes.size(); ++k) {
            const Ligne &g = lignes[k];
            const double valeur = k < a.valeurs.size() ? a.valeurs[k] : g.defaut;
            if (g.genre == Ligne::Choix) {
                auto *c = new QComboBox(cadre);
                c->addItems(g.choix);
                c->setCurrentIndex(int(valeur));
                c->setProperty("reglage", k);
                connect(c, &QComboBox::currentIndexChanged, this, [this, i, k](int n) { changer(i, k, n); });
                f->addRow(g.nom, c);
                continue;
            }
            if (g.genre == Ligne::Case) {
                auto *c = new QCheckBox(cadre);
                c->setChecked(valeur > 0.5);
                c->setProperty("reglage", k);
                connect(c, &QCheckBox::toggled, this, [this, i, k](bool oui) { changer(i, k, oui ? 1 : 0); });
                f->addRow(g.nom, c);
                continue;
            }
            auto *ligne = new QWidget(cadre);
            auto *h = new QHBoxLayout(ligne);
            h->setContentsMargins(0, 0, 0, 0);
            auto *s = new QSlider(Qt::Horizontal, ligne);
            if (g.genre == Ligne::Entier) {
                s->setRange(int(g.min), int(g.max));
                s->setValue(int(std::lround(valeur)));
                auto *n = new QSpinBox(ligne);
                n->setRange(int(g.min), int(g.max));
                n->setValue(s->value());
                n->setProperty("reglage", k);
                n->ensurePolished(); // largeur avec les marges du thème (sinon le nombre est coupé : « 7 » pour 70)
                n->setFixedWidth(std::max(n->sizeHint().width(),
                                          n->fontMetrics().horizontalAdvance(QStringLiteral("-0000")) + 28));
                connect(s, &QSlider::valueChanged, n, &QSpinBox::setValue);
                connect(n, &QSpinBox::valueChanged, s, &QSlider::setValue);
                connect(n, &QSpinBox::valueChanged, this, [this, i, k](int x) { changer(i, k, x); });
                h->addWidget(s, 1);
                h->addWidget(n);
            } else {
                // réglage à virgule (plugins OpenFX) : curseur en PAS_REEL crans entre min et max
                const double mn = g.min, mx = g.max;
                s->setRange(0, PAS_REEL);
                auto *n = new QDoubleSpinBox(ligne);
                n->setDecimals(mx - mn > 100 ? 1 : 3);
                n->setRange(std::min(mn, valeur), std::max(mx, valeur));
                n->setSingleStep((mx - mn) / 100);
                n->setValue(valeur);
                n->setProperty("reglage", k);
                n->ensurePolished(); // largeur avec les marges du thème (sinon le nombre est coupé : « 7 » pour 70)
                n->setFixedWidth(std::max(n->sizeHint().width(),
                                          n->fontMetrics().horizontalAdvance(QStringLiteral("-0000.000")) + 28));
                auto versCurseur = [mn, mx](double x) { return int(std::lround((x - mn) / (mx - mn) * PAS_REEL)); };
                s->setValue(versCurseur(valeur));
                connect(s, &QSlider::valueChanged, n, [n, mn, mx](int x) { n->setValue(mn + (mx - mn) * x / PAS_REEL); });
                connect(n, &QDoubleSpinBox::valueChanged, s, [s, versCurseur](double x) {
                    const QSignalBlocker b(s);
                    s->setValue(versCurseur(x));
                });
                connect(n, &QDoubleSpinBox::valueChanged, this, [this, i, k](double x) { changer(i, k, x); });
                h->addWidget(s, 1);
                h->addWidget(n);
            }
            // image clé : la valeur à la tête de lecture ; deux ou plus : le réglage change au fil du clip
            auto *cle = new QToolButton(ligne);
            cle->setText(QStringLiteral("◇"));
            cle->setCheckable(true);
            cle->setAutoRaise(true);
            cle->setProperty("cle", k);
            cle->setToolTip(tr("Image clé : la valeur à la tête de lecture. Avec deux images clés ou plus, le réglage "
                               "change au fil du clip."));
            connect(cle, &QToolButton::clicked, this, [this, i, k] { basculerCle(i, k); });
            h->addWidget(cle);
            f->addRow(g.nom, ligne);
        }
        v->addLayout(f);
        m_liste->addWidget(cadre);
    }
    m_maj = false;
    reconstruire(); // même forme maintenant : valeurs à la tête de lecture et boutons d'images clés
}

int PileEffets::imageCle() const
{
    if (!m_clip)
        return 0;
    const ClipPose c = m_moteur->clip(m_clip);
    return c.entree + std::clamp(m_moteur->position() - c.debut, 0, std::max(0, c.duree() - 1));
}

void PileEffets::majPosition()
{
    if (m_clip && aDesCles())
        reconstruire();
}

bool PileEffets::aDesCles() const
{
    if (!m_clip)
        return false;
    const Effets e = m_moteur->clip(m_clip).effets;
    for (auto it = e.cles.cbegin(); it != e.cles.cend(); ++it)
        if (it.key().startsWith(QLatin1String("pile.")) && !it->isEmpty())
            return true;
    return false;
}

void PileEffets::basculerCle(int index, int reglage)
{
    if (!m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    if (index >= e.pile.size() || reglage >= e.pile[index].valeurs.size())
        return;
    const QString nom = cles::pile(index, reglage);
    const int k = imageCle();
    double &fixe = e.pile[index].valeurs[reglage];
    Cles &l = e.cles[nom];
    if (l.contains(k)) {
        const double v = cles::valeur(l, k, fixe);
        l.remove(k);
        if (l.isEmpty()) { // plus d'images clés : la valeur d'ici devient fixe
            e.cles.remove(nom);
            fixe = v;
        }
    } else {
        Cle cle;
        cle.valeur = cles::valeur(l, k, fixe);
        if (auto it = l.lowerBound(k); it != l.begin())
            cle.forme = std::prev(it)->forme;
        l.insert(k, cle);
    }
    m_moteur->reglerEffets(m_clip, e);
}

void PileEffets::ajouter()
{
    if (!m_clip)
        return;
    const ClipPose c = m_moteur->clip(m_clip);
    const int pos = std::clamp(m_moteur->position(), c.debut, c.debut + c.duree() - 1);
    DialogueEffets d(c.estSon ? QImage() : m_moteur->imageDuClip(m_clip, pos, QSize(448, 252)), window(), c.estSon);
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
    const QString nom = cles::pile(index, reglage);
    if (e.aDesCles(nom)) { // réglage animé : la valeur va dans l'image clé de la tête de lecture (créée au besoin)
        Cles &l = e.cles[nom];
        const int k = imageCle();
        Cle cle = l.value(k, Cle{});
        if (!l.contains(k))
            if (auto it = l.lowerBound(k); it != l.begin())
                cle.forme = std::prev(it)->forme;
        cle.valeur = valeur;
        l.insert(k, cle);
    } else {
        a.valeurs[reglage] = valeur;
    }
    m_moteur->reglerEffets(m_clip, e);
}

void PileEffets::deplacer(int index, int sens)
{
    if (!m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    if (index < 0 || index >= e.pile.size())
        return;
    // les images clés suivent leur effet : nouveau rang de chaque effet (-1 : retiré)
    QVector<int> rang(e.pile.size());
    for (int r = 0; r < rang.size(); ++r)
        rang[r] = r;
    if (sens == 0) {
        e.pile.removeAt(index);
        rang[index] = -1;
        for (int r = index + 1; r < rang.size(); ++r)
            rang[r] = r - 1;
    } else if (index + sens >= 0 && index + sens < e.pile.size()) {
        e.pile.swapItemsAt(index, index + sens);
        std::swap(rang[index], rang[index + sens]);
    } else {
        return;
    }
    QMap<QString, Cles> autres;
    for (auto it = e.cles.cbegin(); it != e.cles.cend(); ++it) {
        const QStringList p = it.key().split(QLatin1Char('.'));
        if (p.size() == 3 && p[0] == QLatin1String("pile")) {
            const int r = p[1].toInt();
            if (r >= 0 && r < rang.size() && rang[r] >= 0)
                autres.insert(cles::pile(rang[r], p[2].toInt()), it.value());
        } else {
            autres.insert(it.key(), it.value());
        }
    }
    e.cles = autres;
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
