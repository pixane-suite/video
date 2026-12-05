#include "dialogue_logo.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSpinBox>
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
#include <cmath>

class ZoneLogo : public QWidget
{
public:
    QImage fond, image;
    QString chemin;
    double rapport = 16.0 / 9, x = 0.82, y = 0.05, l = 0.14, opacite = 1;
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
        p.setOpacity(opacite);
        p.drawImage(r, image);
        p.setOpacity(1);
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

DialogueLogo::DialogueLogo(const QImage &fond, QSize taille, const ReglagesLogo &r, QWidget *parent)
    : QDialog(parent), m_tailleExport(taille.isValid() && !taille.isEmpty() ? taille : QSize(1920, 1080))
{
    setWindowTitle(tr("Logo sur la vidéo"));
    auto *v = new QVBoxLayout(this);
    auto *note = new QLabel(tr("Glissez le logo pour le placer ; le coin en bas à droite ou la roulette l'agrandit ou le rétrécit. "
                               "Il est posé sur toute la vidéo exportée. Prenez une image à fond transparent (PNG)."), this);
    note->setWordWrap(true);
    v->addWidget(note);
    m_zone = new ZoneLogo(this);
    m_zone->fond = fond;
    m_zone->rapport = double(m_tailleExport.width()) / m_tailleExport.height();
    m_zone->x = r.x;
    m_zone->y = r.y;
    m_zone->l = r.largeur;
    m_zone->opacite = r.opacite / 100.0;
    m_zone->charger(r.fichier);
    v->addWidget(m_zone, 1);

    m_position = new QComboBox(this);
    m_position->addItems({tr("Libre (à la souris)"), tr("En haut, à gauche"), tr("En haut, au milieu"), tr("En haut, à droite"),
                          tr("Au milieu, à gauche"), tr("Au milieu"), tr("Au milieu, à droite"), tr("En bas, à gauche"),
                          tr("En bas, au milieu"), tr("En bas, à droite")});
    m_x = new QSpinBox(this);
    m_y = new QSpinBox(this);
    for (QSpinBox *s : {m_x, m_y}) {
        s->setRange(-20000, 20000);
        s->setSuffix(tr(" px"));
    }
    m_taille = new QDoubleSpinBox(this);
    m_taille->setRange(1, 100);
    m_taille->setDecimals(1);
    m_taille->setSingleStep(0.5);
    m_taille->setSuffix(QStringLiteral(" %"));
    m_taille->setToolTip(tr("Largeur du logo, en % de la largeur de l'image"));
    m_opacite = new QSpinBox(this);
    m_opacite->setRange(0, 100);
    m_opacite->setSuffix(QStringLiteral(" %"));
    m_opacite->setValue(r.opacite);
    m_fondu = new QDoubleSpinBox(this);
    m_fondu->setRange(0, 10);
    m_fondu->setDecimals(1);
    m_fondu->setSingleStep(0.5);
    m_fondu->setSuffix(tr(" s"));
    m_fondu->setSpecialValueText(tr("aucun"));
    m_fondu->setValue(r.fondu);
    m_fondu->setToolTip(tr("Le logo apparaît doucement au début de la vidéo et disparaît doucement à la fin"));
    auto *xy = new QHBoxLayout;
    xy->addWidget(new QLabel(QStringLiteral("X"), this));
    xy->addWidget(m_x, 1);
    xy->addWidget(new QLabel(QStringLiteral("Y"), this));
    xy->addWidget(m_y, 1);
    auto *formes = new QHBoxLayout;
    auto *f1 = new QFormLayout;
    f1->addRow(tr("Position"), m_position);
    f1->addRow(tr("Place (pixels)"), xy);
    auto *f2 = new QFormLayout;
    f2->addRow(tr("Taille"), m_taille);
    f2->addRow(tr("Opacité"), m_opacite);
    f2->addRow(tr("Fondu"), m_fondu);
    formes->addLayout(f1, 1);
    formes->addSpacing(16);
    formes->addLayout(f2, 1);
    v->addLayout(formes);

    auto *h = new QHBoxLayout;
    auto *choisir = new QPushButton(tr("Choisir l'image…"), this);
    auto *retirer = new QPushButton(tr("Retirer le logo"), this);
    h->addWidget(choisir);
    h->addWidget(retirer);
    h->addStretch(1);
    auto *b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    h->addWidget(b);
    v->addLayout(h);
    connect(b, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(choisir, &QPushButton::clicked, this, &DialogueLogo::choisir);
    connect(retirer, &QPushButton::clicked, this, [this] { m_zone->charger(QString()); });
    connect(m_position, &QComboBox::activated, this, &DialogueLogo::placer);
    auto champs = [this] { // un champ a changé : la zone suit
        if (m_maj)
            return;
        m_zone->x = double(m_x->value()) / m_tailleExport.width();
        m_zone->y = double(m_y->value()) / m_tailleExport.height();
        m_zone->l = m_taille->value() / 100.0;
        m_zone->opacite = m_opacite->value() / 100.0;
        m_zone->update();
    };
    for (QSpinBox *s : {m_x, m_y, m_opacite})
        connect(s, &QSpinBox::valueChanged, this, champs);
    connect(m_taille, &QDoubleSpinBox::valueChanged, this, champs);
    connect(m_x, &QSpinBox::valueChanged, this, [this] {
        if (!m_maj)
            m_position->setCurrentIndex(0);
    });
    connect(m_y, &QSpinBox::valueChanged, this, [this] {
        if (!m_maj)
            m_position->setCurrentIndex(0);
    });
    m_zone->change = [this] {
        m_position->setCurrentIndex(0);
        majChamps();
    };
    majChamps();
    if (r.fichier.isEmpty())
        QMetaObject::invokeMethod(this, &DialogueLogo::choisir, Qt::QueuedConnection);
}

void DialogueLogo::majChamps()
{
    m_maj = true;
    m_x->setValue(int(std::lround(m_zone->x * m_tailleExport.width())));
    m_y->setValue(int(std::lround(m_zone->y * m_tailleExport.height())));
    m_taille->setValue(m_zone->l * 100);
    m_maj = false;
}

void DialogueLogo::placer(int i)
{
    if (i <= 0 || m_zone->image.isNull())
        return;
    const double marge = 0.03; // 3 % du bord
    const double l = m_zone->l;
    const double h = l * m_zone->image.height() / m_zone->image.width() * m_tailleExport.width() / m_tailleExport.height();
    const int col = (i - 1) % 3, ligne = (i - 1) / 3;
    m_zone->x = col == 0 ? marge : col == 1 ? (1 - l) / 2 : 1 - l - marge;
    m_zone->y = ligne == 0 ? marge : ligne == 1 ? (1 - h) / 2 : 1 - h - marge;
    m_zone->update();
    majChamps();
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

ReglagesLogo DialogueLogo::reglages() const
{
    ReglagesLogo r;
    r.fichier = m_zone->image.isNull() ? QString() : m_zone->chemin;
    r.x = m_zone->x;
    r.y = m_zone->y;
    r.largeur = m_zone->l;
    r.opacite = m_opacite->value();
    r.fondu = m_fondu->value();
    return r;
}
