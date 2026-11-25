#include "dialogue_texte.h"

#include "texte_efface.h"

#include <QApplication>
#include <QButtonGroup>
#include <QToolButton>
#include <QWheelEvent>

#include <functional>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

// Image avec les zones : glisser pour tracer un rectangle, clic droit (ou Suppr) pour en retirer un.
class VueZones : public QWidget
{
public:
    explicit VueZones(QWidget *parent)
        : QWidget(parent)
    {
        setMinimumSize(480, 270);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
    }
    QImage image;
    QVector<QRectF> zones; // fractions de l'image
    QVector<QRectF> deja;  // textes déjà enlevés (gris, on n'y touche pas)
    QImage dejaPeint;      // zones peintes des textes déjà enlevés (gris)
    int choisie = -1;
    enum Outil { Rectangle, Pinceau, Gomme };
    Outil outil = Rectangle;
    double taille = 0.03; // diamètre du pinceau, en part de la largeur de l'image
    // zone peinte : toute l'image en petit (640 de large), l'opacité dit ce qui est peint
    QImage peint;
    std::function<void()> emit_taille = [] {}; // la taille a changé (molette)

    void preparerPeinture()
    {
        if (image.isNull())
            return;
        const QSize t(640, std::max(1, int(std::lround(640.0 * image.height() / image.width()))));
        if (peint.size() != t) {
            QImage n(t, QImage::Format_ARGB32_Premultiplied);
            n.fill(Qt::transparent);
            if (!peint.isNull()) {
                QPainter p(&n);
                p.drawImage(n.rect(), peint);
            }
            peint = n;
        }
    }
    bool rienDePeint() const
    {
        if (peint.isNull())
            return true;
        for (int y = 0; y < peint.height(); ++y) {
            const QRgb *l = reinterpret_cast<const QRgb *>(peint.constScanLine(y));
            for (int x = 0; x < peint.width(); ++x)
                if (qAlpha(l[x]) > 127)
                    return false;
        }
        return true;
    }
    QImage peintGris() const // blanc = zone
    {
        if (rienDePeint())
            return {};
        QImage g(peint.size(), QImage::Format_Grayscale8);
        for (int y = 0; y < peint.height(); ++y) {
            const QRgb *l = reinterpret_cast<const QRgb *>(peint.constScanLine(y));
            uchar *d = g.scanLine(y);
            for (int x = 0; x < peint.width(); ++x)
                d[x] = qAlpha(l[x]) > 127 ? 255 : 0;
        }
        return g;
    }
    void peindre(QPointF de, QPointF a)
    {
        preparerPeinture();
        if (peint.isNull())
            return;
        QPainter p(&peint);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setCompositionMode(outil == Gomme ? QPainter::CompositionMode_Clear : QPainter::CompositionMode_Source);
        const QPointF u = versFraction(de), v = versFraction(a);
        p.setPen(QPen(Qt::white, std::max(1.0, taille * peint.width()), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(QPointF(u.x() * peint.width(), u.y() * peint.height()), QPointF(v.x() * peint.width(), v.y() * peint.height()));
        update();
    }
    // image colorée d'un masque (opacité, ou gris blanc = zone)
    static QImage teinte(const QImage &masque, QColor c, bool gris)
    {
        QImage r(masque.size(), QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < masque.height(); ++y) {
            QRgb *d = reinterpret_cast<QRgb *>(r.scanLine(y));
            for (int x = 0; x < masque.width(); ++x) {
                const bool dedans = gris ? qGray(masque.pixel(x, y)) > 127 : qAlpha(masque.pixel(x, y)) > 127;
                d[x] = dedans ? qPremultiply(c.rgba()) : 0;
            }
        }
        return r;
    }

    QRectF cadreImage() const
    {
        if (image.isNull())
            return rect();
        QSizeF t = image.size();
        t.scale(size(), Qt::KeepAspectRatio);
        return QRectF(QPointF((width() - t.width()) / 2, (height() - t.height()) / 2), t);
    }
    QPointF versFraction(QPointF p) const
    {
        const QRectF c = cadreImage();
        return {std::clamp((p.x() - c.left()) / c.width(), 0.0, 1.0), std::clamp((p.y() - c.top()) / c.height(), 0.0, 1.0)};
    }
    QRectF versEcran(const QRectF &z) const
    {
        const QRectF c = cadreImage();
        return {c.left() + z.left() * c.width(), c.top() + z.top() * c.height(), z.width() * c.width(), z.height() * c.height()};
    }
    int zoneA(QPointF p) const
    {
        for (int i = int(zones.size()) - 1; i >= 0; --i)
            if (versEcran(zones[i]).contains(p))
                return i;
        return -1;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().color(QPalette::Base));
        if (!image.isNull())
            p.drawImage(cadreImage(), image);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor accent = palette().color(QPalette::Highlight);
        if (!dejaPeint.isNull())
            p.drawImage(cadreImage(), teinte(dejaPeint, QColor(128, 128, 128, 110), true));
        if (!peint.isNull()) {
            QColor c = accent;
            c.setAlpha(120);
            p.drawImage(cadreImage(), teinte(peint, c, false));
        }
        for (const QRectF &z : std::as_const(deja)) {
            const QRectF r = versEcran(z);
            p.fillRect(r, QColor(128, 128, 128, 70));
            p.setPen(QPen(QColor(160, 160, 160), 1.5, Qt::DashLine));
            p.drawRect(r);
        }
        for (int i = 0; i < zones.size(); ++i) {
            const QRectF r = versEcran(zones[i]);
            QColor fond = accent;
            fond.setAlpha(i == choisie ? 90 : 50);
            p.fillRect(r, fond);
            p.setPen(QPen(i == choisie ? Qt::white : accent, 2));
            p.drawRect(r);
        }
        if (m_trace && outil == Rectangle) {
            p.setPen(QPen(Qt::white, 1.5, Qt::DashLine));
            p.drawRect(QRectF(m_depart, m_actuel).normalized());
        }
        if (outil != Rectangle && underMouse()) { // taille du pinceau sous la souris
            const double r = taille * cadreImage().width() / 2;
            p.setPen(QPen(Qt::white, 1.2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(m_actuel, r, r);
            p.setPen(QPen(Qt::black, 1.2, Qt::DotLine));
            p.drawEllipse(m_actuel, r, r);
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        setFocus();
        const int z = zoneA(e->position());
        if (e->button() == Qt::RightButton) {
            if (z >= 0) {
                zones.removeAt(z);
                choisie = -1;
                update();
            }
            return;
        }
        if (e->button() != Qt::LeftButton)
            return;
        if (outil != Rectangle) {
            m_trace = true;
            m_depart = m_actuel = e->position();
            peindre(m_actuel, m_actuel);
            return;
        }
        if (z >= 0) {
            choisie = z;
            update();
            return;
        }
        choisie = -1;
        m_trace = true;
        m_depart = m_actuel = e->position();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QPointF avant = m_actuel;
        m_actuel = e->position();
        if (m_trace && outil != Rectangle)
            peindre(avant, m_actuel);
        else
            update();
        setCursor(outil != Rectangle ? Qt::BlankCursor
                  : zoneA(e->position()) >= 0 ? Qt::PointingHandCursor
                                              : Qt::CrossCursor);
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (!m_trace || e->button() != Qt::LeftButton)
            return;
        m_trace = false;
        if (outil != Rectangle)
            return;
        const QRectF r = QRectF(versFraction(m_depart), versFraction(e->position())).normalized();
        if (r.width() > 0.005 && r.height() > 0.005) {
            zones << r;
            choisie = int(zones.size()) - 1;
        }
        update();
    }
    void leaveEvent(QEvent *) override { update(); }
    void wheelEvent(QWheelEvent *e) override // molette : taille du pinceau
    {
        if (outil == Rectangle) {
            QWidget::wheelEvent(e);
            return;
        }
        taille = std::clamp(taille * (e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15), 0.004, 0.2);
        emit_taille();
        update();
    }
    void keyPressEvent(QKeyEvent *e) override
    {
        if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && choisie >= 0 && choisie < zones.size()) {
            zones.removeAt(choisie);
            choisie = -1;
            update();
            return;
        }
        QWidget::keyPressEvent(e);
    }

private:
    bool m_trace = false;
    QPointF m_depart, m_actuel;
};

DialogueTexte::DialogueTexte(const QString &source, double t0, double t1, double seconde, const QVector<QRectF> &deja,
                             const QImage &dejaPeint, const QStringList &couches, int mode, QWidget *parent)
    : QDialog(parent)
    , m_source(source)
    , m_couches(couches)
    , m_deja(deja)
    , m_t0(std::min(t0, t1))
    , m_t1(std::max(t0, t1))
{
    setWindowTitle(tr("Enlever un texte (IA)"));
    auto *v = new QVBoxLayout(this);
    auto *aide = new QLabel(tr("Les textes trouvés sur cette image sont encadrés. Gardez ceux à enlever : un clic droit "
                               "(ou Suppr) retire un cadre, et vous pouvez tracer vos propres rectangles avec la "
                               "souris, ou peindre sur le texte avec le pinceau. Seul ce qui est dans les cadres et la "
                               "peinture est enlevé, pendant tout le clip."),
                            this);
    aide->setWordWrap(true);
    v->addWidget(aide);
    m_vue = new VueZones(this);
    m_vue->deja = deja;
    m_vue->dejaPeint = dejaPeint;
    v->addWidget(m_vue, 1);

    // outils : rectangle, pinceau, gomme (et taille du pinceau, aussi à la molette)
    auto *outils = new QHBoxLayout;
    auto *groupe = new QButtonGroup(this);
    const QList<QPair<QString, QString>> noms{
        {tr("Rectangle"), tr("Tracer un cadre autour du texte")},
        {tr("Pinceau"), tr("Peindre sur le texte à enlever (forme libre)")},
        {tr("Gomme"), tr("Effacer une partie de la peinture")}};
    outils->addWidget(new QLabel(tr("Outil :"), this));
    for (int i = 0; i < noms.size(); ++i) {
        auto *b = new QToolButton(this);
        b->setText(noms[i].first);
        b->setToolTip(noms[i].second);
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        groupe->addButton(b, i);
        outils->addWidget(b);
    }
    auto *tailleTexte = new QLabel(tr("Taille :"), this);
    auto *taille = new QSlider(Qt::Horizontal, this);
    taille->setRange(4, 200); // millièmes de la largeur de l'image
    taille->setValue(int(std::lround(m_vue->taille * 1000)));
    taille->setToolTip(tr("Taille du pinceau (aussi à la molette de la souris sur l'image)"));
    taille->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("M")) * 14);
    tailleTexte->setEnabled(false);
    taille->setEnabled(false);
    outils->addSpacing(fontMetrics().horizontalAdvance(QStringLiteral("M")));
    outils->addWidget(tailleTexte);
    outils->addWidget(taille);
    outils->addStretch(1);
    v->addLayout(outils);
    connect(groupe, &QButtonGroup::idClicked, this, [this, taille, tailleTexte](int id) {
        m_vue->outil = VueZones::Outil(id);
        taille->setEnabled(id != 0);
        tailleTexte->setEnabled(id != 0);
        m_vue->update();
    });
    connect(taille, &QSlider::valueChanged, this, [this](int x) {
        m_vue->taille = x / 1000.0;
        m_vue->update();
    });
    m_vue->emit_taille = [this, taille] {
        const QSignalBlocker b(taille);
        taille->setValue(int(std::lround(m_vue->taille * 1000)));
    };
    if (!deja.isEmpty()) {
        auto *gris = new QLabel(tr("Les cadres gris sont les textes déjà enlevés : ils restent enlevés. Le texte choisi "
                                   "maintenant s'y ajoute."),
                                this);
        gris->setObjectName("discret");
        gris->setWordWrap(true);
        v->addWidget(gris);
    }

    auto *ligne = new QHBoxLayout;
    m_temps = new QSlider(Qt::Horizontal, this);
    m_temps->setRange(0, std::max(1, int(std::lround((m_t1 - m_t0) * 10))));
    m_temps->setValue(int(std::lround((std::clamp(seconde, m_t0, m_t1) - m_t0) * 10)));
    m_temps->setToolTip(tr("Autre image du clip (si le texte n'est pas encore là sur celle-ci)"));
    m_heure = new QLabel(this);
    auto *chercher = new QPushButton(tr("Chercher les textes sur cette image"), this);
    ligne->addWidget(new QLabel(tr("Image :"), this));
    ligne->addWidget(m_temps, 1);
    ligne->addWidget(m_heure);
    ligne->addWidget(chercher);
    v->addLayout(ligne);

    auto *f = new QFormLayout;
    m_mode = new QComboBox(this);
    m_mode->addItem(tr("Les lettres seulement (titres, noms)"));
    m_mode->addItem(tr("Tout le bloc autour du texte (logo avec un dessin)"));
    m_mode->addItem(tr("Tout le rectangle, même sans texte (logo d'une chaîne…)"));
    m_mode->setCurrentIndex(std::clamp(mode, 0, 2));
    f->addRow(tr("À enlever :"), m_mode);
    auto *tout = new QPushButton(tr("Tout retirer (cadres et peinture)"), this);
    f->addRow(QString(), tout);
    v->addLayout(f);
    m_etat = new QLabel(this);
    m_etat->setObjectName("discret");
    m_etat->setWordWrap(true);
    v->addWidget(m_etat);
    auto *note = new QLabel(tr("Le décor caché par le texte est cherché dans les autres images de la vidéo ; ce qui "
                               "n'est visible nulle part est inventé par l'IA. Le calcul se fait en arrière-plan "
                               "(plusieurs minutes pour une vidéo 4K) ; votre fichier n'est pas modifié."),
                            this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    v->addWidget(note);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    boutons->button(QDialogButtonBox::Ok)->setText(tr("Enlever le texte"));
    v->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(tout, &QPushButton::clicked, this, [this] {
        m_vue->zones.clear();
        m_vue->choisie = -1;
        m_vue->peint = QImage();
        m_vue->preparerPeinture();
        m_vue->update();
    });
    auto heure = [this] {
        const double s = m_t0 + m_temps->value() / 10.0;
        m_heure->setText(QStringLiteral("%1:%2").arg(int(s) / 60).arg(s - 60 * (int(s) / 60), 4, 'f', 1, QLatin1Char('0')));
    };
    connect(m_temps, &QSlider::valueChanged, this, heure);
    connect(m_temps, &QSlider::sliderReleased, this, [this] { charger(m_t0 + m_temps->value() / 10.0, false); });
    connect(chercher, &QPushButton::clicked, this, [this] { charger(m_t0 + m_temps->value() / 10.0, true); });
    heure();
    const QSize ecran = parent ? parent->size() : QSize(1280, 800);
    resize(std::min(1100, ecran.width() * 9 / 10), std::min(800, ecran.height() * 9 / 10));
    // première image : les textes trouvés sont proposés
    charger(m_t0 + m_temps->value() / 10.0, true);
}

void DialogueTexte::charger(double seconde, bool ajouterTrouves)
{
    m_etat->setText(tr("Lecture de l'image…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QApplication::processEvents();
    QString image, erreur;
    QVector<QRectF> trouves;
    const bool ok = texteefface::reperer(m_source, seconde, image, trouves, erreur, m_couches);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        m_etat->setText(tr("Impossible de lire cette image.") + (erreur.isEmpty() ? QString() : QStringLiteral(" ") + erreur));
        return;
    }
    m_vue->image = QImage(image);
    m_vue->preparerPeinture();
    int ajoutes = 0;
    if (ajouterTrouves)
        for (const QRectF &t : std::as_const(trouves)) {
            bool deja = false;
            for (const QRectF &z : m_vue->zones + m_deja) {
                const QRectF i = z.intersected(t);
                if (i.width() * i.height() > 0.5 * std::min(z.width() * z.height(), t.width() * t.height()))
                    deja = true;
            }
            if (!deja) {
                m_vue->zones << t;
                ++ajoutes;
            }
        }
    m_vue->update();
    if (ajouterTrouves)
        m_etat->setText(ajoutes ? tr("%n texte(s) trouvé(s) et encadré(s).", nullptr, ajoutes)
                                : tr("Aucun nouveau texte trouvé sur cette image : tracez un rectangle autour du texte, ou "
                                     "choisissez une autre image."));
    else
        m_etat->clear();
}

QVector<QRectF> DialogueTexte::zones() const
{
    return m_vue->zones;
}

QImage DialogueTexte::pinceau() const
{
    return m_vue->peintGris();
}

int DialogueTexte::mode() const
{
    return m_mode->currentIndex();
}
