#include "avant_apres.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>

// Deux images côte à côte (l'une sur l'autre si la zone est large), même cadrage : molette = zoom, glisser = déplacer.
class VueAvantApres : public QWidget
{
public:
    explicit VueAvantApres(QWidget *parent)
        : QWidget(parent)
    {
        setMinimumSize(560, 320);
    }
    QImage avant, apres;
    QString nomAvant, nomApres;
    QPointF centre{0.5, 0.5}; // fractions de l'image
    double part = 1;          // largeur montrée, en part de l'image

    void cadrer(QRectF z) // la zone, avec du décor autour
    {
        if (avant.isNull())
            return;
        const double rapport = double(avant.width()) / avant.height();
        const QRectF c = place(0);
        const double vue = c.width() / std::max(1.0, c.height()); // largeur / hauteur d'une des deux vues
        const double large = std::max(z.width() * 1.6, z.height() * 1.6 * vue / rapport);
        part = std::clamp(large, 0.02, 1.0);
        centre = z.center();
        update();
    }

protected:
    QRectF place(int i) const // rectangle de l'écran de la vue i (0 : avant, 1 : après)
    {
        const bool dessus = avant.isNull() || width() < 1.5 * height();
        const double e = 6;
        return dessus ? QRectF(0, i * (height() + e) / 2, width(), (height() - e) / 2)
                      : QRectF(i * (width() + e) / 2, 0, (width() - e) / 2, height());
    }
    QRectF source(const QRectF &c) const // partie de l'image montrée
    {
        const double l = part * avant.width(), h = l * c.height() / std::max(1.0, c.width());
        // jamais de vide sur un bord quand l'image est assez grande pour remplir la vue
        const auto place = [](double c, double taille, double large) {
            return large >= taille ? (taille - large) / 2 : std::clamp(c * taille - large / 2, 0.0, taille - large);
        };
        return QRectF(place(centre.x(), avant.width(), l), place(centre.y(), avant.height(), h), l, h);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(20, 20, 22));
        for (int i = 0; i < 2; ++i) {
            const QImage &im = i ? apres : avant;
            const QRectF c = place(i);
            if (!im.isNull()) {
                const QRectF s = source(c);
                p.setRenderHint(QPainter::SmoothPixmapTransform, s.width() > c.width()); // agrandi : pixels nets
                p.save();
                p.setClipRect(c);
                const double k = c.width() / s.width();
                p.drawImage(QRectF(c.left() - s.left() * k, c.top() - s.top() * k, im.width() * k, im.height() * k), im);
                p.restore();
            }
            const QString nom = i ? nomApres : nomAvant;
            const QRectF e(c.left() + 8, c.top() + 8, fontMetrics().horizontalAdvance(nom) + 16, fontMetrics().height() + 8);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 170));
            p.drawRoundedRect(e, 5, 5);
            p.setPen(Qt::white);
            p.drawText(e, Qt::AlignCenter, nom);
        }
    }
    void wheelEvent(QWheelEvent *e) override
    {
        part = std::clamp(part * std::pow(1.2, -e->angleDelta().y() / 120.0), 0.02, 1.0);
        update();
    }
    void mousePressEvent(QMouseEvent *e) override { m_prise = e->position(); }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton) || avant.isNull())
            return;
        const double k = part / std::max(1.0, place(0).width()); // fraction de la largeur par pixel de l'écran
        const QPointF d = e->position() - m_prise;
        m_prise = e->position();
        centre -= QPointF(d.x() * k, d.y() * k * avant.width() / avant.height());
        centre = QPointF(std::clamp(centre.x(), 0.0, 1.0), std::clamp(centre.y(), 0.0, 1.0));
        update();
    }

private:
    QPointF m_prise;
};

DialogueAvantApres::DialogueAvantApres(const QString &source, double t0, double t1, double seconde, double ips,
                                       const QVector<texteefface::Couche> &choisies, const QStringList &couches, QWidget *parent)
    : QDialog(parent)
    , m_source(source)
    , m_couches(couches)
    , m_t0(std::min(t0, t1))
    , m_ips(ips)
{
    setWindowTitle(tr("Avant / après"));
    auto *v = new QVBoxLayout(this);
    m_vue = new VueAvantApres(this);
    m_vue->nomAvant = tr("Avant");
    m_vue->nomApres = tr("Après");
    m_vue->setToolTip(tr("Molette : zoom · glisser : déplacer les deux vues ensemble"));
    v->addWidget(m_vue, 1);
    auto *ligne = new QHBoxLayout;
    const auto bouton = [this](const QString &texte, const QString &bulle) {
        auto *b = new QToolButton(this);
        b->setText(texte);
        b->setToolTip(bulle);
        b->setAutoRepeat(true);
        return b;
    };
    auto *avant = bouton(QStringLiteral("◀"), tr("Image précédente"));
    auto *apres = bouton(QStringLiteral("▶"), tr("Image suivante"));
    m_temps = new QSlider(Qt::Horizontal, this);
    m_temps->setRange(0, std::max(1, int(std::lround(std::abs(t1 - t0) * ips))));
    m_temps->setPageStep(std::max(1, int(std::lround(ips))));
    m_heure = new QLabel(this);
    m_heure->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("000:00.00")));
    ligne->addWidget(new QLabel(tr("Image :"), this));
    ligne->addWidget(avant);
    ligne->addWidget(m_temps, 1);
    ligne->addWidget(apres);
    ligne->addWidget(m_heure);
    ligne->addSpacing(16);
    ligne->addWidget(new QLabel(tr("Éclaircir :"), this));
    m_clair = new QSlider(Qt::Horizontal, this);
    m_clair->setRange(0, 100);
    m_clair->setFixedWidth(140);
    m_clair->setToolTip(tr("Éclaircit les deux vues (pas la vidéo) : les restes se voient mieux dans les parties sombres"));
    ligne->addWidget(m_clair);
    v->addLayout(ligne);
    m_etat = new QLabel(this);
    m_etat->setObjectName("discret");
    v->addWidget(m_etat);
    auto *b = new QDialogButtonBox(this);
    auto *zone = b->addButton(tr("Voir la zone enlevée"), QDialogButtonBox::ActionRole);
    auto *tout = b->addButton(tr("Toute l'image"), QDialogButtonBox::ActionRole);
    b->addButton(tr("Fermer"), QDialogButtonBox::RejectRole);
    v->addWidget(b);

    // zone de la dernière couche visible à cette image, sinon de la dernière
    const auto cadre = [this, choisies] {
        const double s = m_t0 + m_temps->value() / m_ips;
        QRectF r;
        for (int i = int(choisies.size()) - 1; i >= 0; --i) {
            const auto &c = choisies[i];
            QRectF u;
            for (const QRectF &z : c.zones)
                u = u.united(z);
            if (!c.pinceau.isNull() && u.isNull())
                u = QRectF(0, 0, 1, 1);
            if (r.isNull())
                r = u;
            if ((c.debut < 0 || s >= c.debut) && (c.fin < 0 || s <= c.fin))
                return u;
        }
        return r.isNull() ? QRectF(0, 0, 1, 1) : r;
    };
    connect(zone, &QPushButton::clicked, this, [this, cadre] { m_vue->cadrer(cadre()); });
    connect(tout, &QPushButton::clicked, this, [this] { m_vue->cadrer(QRectF(0, 0, 1, 1)); });
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(avant, &QToolButton::clicked, this, [this] { m_temps->setValue(m_temps->value() - 1); });
    connect(apres, &QToolButton::clicked, this, [this] { m_temps->setValue(m_temps->value() + 1); });
    connect(m_clair, &QSlider::valueChanged, this, [this] { montrer(); });
    auto *repos = new QTimer(this); // l'image suit la glissière après un court repos
    repos->setSingleShot(true);
    repos->setInterval(180);
    connect(repos, &QTimer::timeout, this, [this, repos] { m_temps->isSliderDown() ? repos->start() : charger(); });
    connect(m_temps, &QSlider::valueChanged, this, [this, repos] {
        const double s = m_temps->value() / m_ips;
        m_heure->setText(QStringLiteral("%1:%2").arg(int(s) / 60).arg(s - 60 * (int(s) / 60), 5, 'f', 2, QLatin1Char('0')));
        repos->start();
    });
    // à l'ouverture : une image où quelque chose est enlevé
    double montree = std::clamp(seconde, m_t0, std::max(t0, t1));
    bool dedans = false;
    for (const auto &c : choisies)
        dedans = dedans || ((c.debut < 0 || montree >= c.debut) && (c.fin < 0 || montree <= c.fin));
    if (!dedans && !choisies.isEmpty()) {
        double x = m_t0, y = std::max(t0, t1);
        if (choisies.last().limiter(x, y))
            montree = (x + y) / 2;
    }
    const QSize ecran = parent ? parent->size() : QSize(1280, 800);
    resize(std::min(1300, ecran.width() * 9 / 10), std::min(900, ecran.height() * 9 / 10));
    m_temps->setValue(int(std::lround((montree - m_t0) * m_ips)));
    repos->stop();
    charger();
    QTimer::singleShot(0, this, [this, cadre] { m_vue->cadrer(cadre()); }); // une fois la fenêtre à sa taille
}

void DialogueAvantApres::charger()
{
    const double s = m_t0 + m_temps->value() / m_ips;
    m_etat->setText(tr("Lecture de l'image…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    QString fichier, erreur;
    QVector<QRectF> rien;
    bool ok = texteefface::reperer(m_source, s, fichier, rien, erreur, {}, false);
    if (ok)
        m_avant = QImage(fichier).copy();
    ok = ok && texteefface::reperer(m_source, s, fichier, rien, erreur, m_couches, false);
    if (ok)
        m_apres = QImage(fichier).copy();
    QApplication::restoreOverrideCursor();
    m_etat->setText(ok ? QString() : tr("Impossible de lire cette image.") + QLatin1Char(' ') + erreur);
    montrer();
}

QImage DialogueAvantApres::eclairci(const QImage &image, int force)
{
    if (force <= 0 || image.isNull())
        return image;
    QImage r = image.convertToFormat(QImage::Format_RGB888);
    std::array<uchar, 256> t;
    const double g = 1.0 / (1.0 + 2.2 * force / 100.0);
    for (int i = 0; i < 256; ++i)
        t[i] = uchar(std::lround(255 * std::pow(i / 255.0, g)));
    for (int y = 0; y < r.height(); ++y) {
        uchar *l = r.scanLine(y);
        for (int x = 0; x < 3 * r.width(); ++x)
            l[x] = t[l[x]];
    }
    return r;
}

void DialogueAvantApres::montrer()
{
    m_vue->avant = eclairci(m_avant, m_clair->value());
    m_vue->apres = eclairci(m_apres, m_clair->value());
    m_vue->update();
}

QWidget *DialogueAvantApres::vue() const
{
    return m_vue;
}
