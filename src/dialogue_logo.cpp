#include "dialogue_logo.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

class ZoneLogo : public QWidget
{
public:
    QImage fond, image;
    QString chemin;
    double rapport = 16.0 / 9, x = 0.82, y = 0.05, l = 0.14;
    std::function<void()> change;

    explicit ZoneLogo(QWidget *p) : QWidget(p)
    {
        setMinimumSize(fontMetrics().height() * 32, fontMetrics().height() * 18);
        setMouseTracking(true);
    }
    void charger(const QString &f)
    {
        chemin = f;
        QImageReader r(f);
        r.setAutoTransform(true);
        image = f.isEmpty() ? QImage() : r.read();
        update();
    }
    QRectF cadre() const // l'image de la vidéo dans la zone
    {
        QSizeF t(width(), width() / rapport);
        if (t.height() > height())
            t = QSizeF(height() * rapport, height());
        return QRectF(QPointF((width() - t.width()) / 2, (height() - t.height()) / 2), t);
    }
    QRectF place() const
    {
        const QRectF c = cadre();
        const double h = image.isNull() ? 0 : l * c.width() * image.height() / image.width();
        return QRectF(c.left() + x * c.width(), c.top() + y * c.height(), l * c.width(), h);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF c = cadre();
        p.fillRect(rect(), palette().window());
        if (fond.isNull())
            p.fillRect(c, Qt::black);
        else
            p.drawImage(c, fond);
        if (image.isNull())
            return;
        const QRectF r = place();
        p.drawImage(r, image);
        p.setPen(QPen(palette().highlight().color(), 1, Qt::DashLine));
        p.drawRect(r);
        p.fillRect(QRectF(r.bottomRight() - QPointF(6, 6), QSizeF(12, 12)), palette().highlight());
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        const QRectF r = place();
        m_coin = QRectF(r.bottomRight() - QPointF(10, 10), QSizeF(20, 20)).contains(e->position());
        m_prise = r.contains(e->position()) || m_coin ? e->position() - r.topLeft() : QPointF(-1, -1);
        if (!m_coin && !r.contains(e->position()) && !image.isNull()) { // clic à côté : le logo vient là
            const QRectF c = cadre();
            x = (e->position().x() - r.width() / 2 - c.left()) / c.width();
            y = (e->position().y() - r.height() / 2 - c.top()) / c.height();
            m_prise = QPointF(r.width() / 2, r.height() / 2);
            fini();
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        const QRectF r = place(), c = cadre();
        setCursor(QRectF(r.bottomRight() - QPointF(10, 10), QSizeF(20, 20)).contains(e->position()) ? Qt::SizeFDiagCursor
                  : r.contains(e->position())                                                     ? Qt::SizeAllCursor
                                                                                                  : Qt::ArrowCursor);
        if (!(e->buttons() & Qt::LeftButton) || m_prise.x() < 0 || image.isNull())
            return;
        if (m_coin) {
            l = std::clamp((e->position().x() - r.left()) / c.width(), 0.02, 1.0);
        } else {
            x = (e->position().x() - m_prise.x() - c.left()) / c.width();
            y = (e->position().y() - m_prise.y() - c.top()) / c.height();
        }
        fini();
    }
    void wheelEvent(QWheelEvent *e) override
    {
        if (image.isNull())
            return;
        const QRectF avant = place();
        l = std::clamp(l * (e->angleDelta().y() > 0 ? 1.08 : 1 / 1.08), 0.02, 1.0);
        const QRectF apres = place(), c = cadre(); // garde le milieu du logo
        x += (avant.center().x() - apres.center().x()) / c.width();
        y += (avant.center().y() - apres.center().y()) / c.height();
        fini();
    }

private:
    void fini()
    {
        x = std::clamp(x, -0.5, 1.0);
        y = std::clamp(y, -0.5, 1.0);
        update();
        if (change)
            change();
    }
    QPointF m_prise{-1, -1};
    bool m_coin = false;
};

DialogueLogo::DialogueLogo(const QImage &fond, double rapport, const QString &logo, double x, double y, double l, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Logo sur la vidéo"));
    auto *v = new QVBoxLayout(this);
    auto *note = new QLabel(tr("Glissez le logo pour le placer ; le coin en bas à droite ou la roulette l'agrandit ou le rétrécit. "
                               "Il est posé sur toute la vidéo exportée. Prenez une image à fond transparent (PNG)."), this);
    note->setWordWrap(true);
    v->addWidget(note);
    m_zone = new ZoneLogo(this);
    m_zone->fond = fond;
    m_zone->rapport = rapport > 0 ? rapport : 16.0 / 9;
    m_zone->x = x;
    m_zone->y = y;
    m_zone->l = l;
    m_zone->charger(logo);
    v->addWidget(m_zone, 1);
    auto *h = new QHBoxLayout;
    auto *choisir = new QPushButton(tr("Choisir l'image…"), this);
    auto *retirer = new QPushButton(tr("Retirer le logo"), this);
    m_taille = new QSlider(Qt::Horizontal, this);
    m_taille->setRange(2, 100);
    m_taille->setValue(qRound(l * 100));
    h->addWidget(choisir);
    h->addWidget(retirer);
    h->addWidget(new QLabel(tr("Taille"), this));
    h->addWidget(m_taille, 1);
    v->addLayout(h);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    v->addWidget(b);
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(choisir, &QPushButton::clicked, this, &DialogueLogo::choisir);
    connect(retirer, &QPushButton::clicked, this, [this] { m_zone->charger(QString()); });
    connect(m_taille, &QSlider::valueChanged, this, [this](int t) {
        m_zone->l = t / 100.0;
        m_zone->update();
    });
    m_zone->change = [this] {
        const QSignalBlocker b(m_taille);
        m_taille->setValue(qRound(m_zone->l * 100));
    };
    if (logo.isEmpty())
        QMetaObject::invokeMethod(this, &DialogueLogo::choisir, Qt::QueuedConnection);
}

void DialogueLogo::choisir()
{
    QSettings r;
    const QString f = QFileDialog::getOpenFileName(this, tr("Choisir le logo"), r.value("export/dossier_logo").toString(),
                                                   tr("Images (*.png *.webp *.jpg *.jpeg *.bmp *.tif *.tiff)"));
    if (f.isEmpty())
        return;
    r.setValue("export/dossier_logo", QFileInfo(f).absolutePath());
    m_zone->charger(f);
}

QString DialogueLogo::logo() const { return m_zone->image.isNull() ? QString() : m_zone->chemin; }
double DialogueLogo::x() const { return m_zone->x; }
double DialogueLogo::y() const { return m_zone->y; }
double DialogueLogo::largeur() const { return m_zone->l; }
