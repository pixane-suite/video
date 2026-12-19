#include "vignettes_panneaux.h"

#include <QApplication>
#include <QEvent>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace vignettes_panneaux {

QImage cadrer(const QImage &image, QSize taille)
{
    if (image.isNull())
        return {};
    const QImage g = image.scaled(taille, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    return g.copy(QRect(QPoint((g.width() - taille.width()) / 2, (g.height() - taille.height()) / 2), taille))
        .convertToFormat(QImage::Format_RGBA8888);
}

QImage photo(Photo p, QSize taille)
{
    const char *nom = p == Photo::Effet ? ":/exemples/voilier.jpg" : p == Photo::Avant ? ":/exemples/cote.jpg" : ":/exemples/ville.jpg";
    QImage im = cadrer(QImage(QString::fromLatin1(nom)), taille);
    if (im.isNull()) { // photo illisible : jamais d'image vide
        im = QImage(taille, QImage::Format_RGBA8888);
        im.fill(p == Photo::Apres ? QColor(0x6E, 0x7C, 0xFF) : QColor(0xF2, 0x8C, 0x3A));
    }
    return im;
}

QPixmap arrondir(const QImage &image)
{
    QPixmap pm(image.size());
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(pm.rect()).adjusted(1, 1, -1, -1), 12, 12);
    p.setClipPath(forme);
    p.drawImage(0, 0, image);
    p.end();
    pm.setDevicePixelRatio(2);
    return pm;
}

bool mesImages()
{
    return QSettings().value(QStringLiteral("vignettes_mes_images"), false).toBool();
}

void setMesImages(bool oui)
{
    QSettings().setValue(QStringLiteral("vignettes_mes_images"), oui);
}

} // namespace vignettes_panneaux

namespace {

// « Effets d'animation » coupés dans Windows : les vignettes ne bougent pas
bool animationsPermises()
{
#ifdef Q_OS_WIN
    BOOL oui = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &oui, 0))
        return oui;
#endif
    return true;
}

} // namespace

AnimateurVignettes::AnimateurVignettes(QListWidget *liste, Dessin dessin)
    : QObject(liste), m_liste(liste), m_dessin(std::move(dessin))
{
    liste->setMouseTracking(true);
    liste->viewport()->installEventFilter(this);
    m_minuterie.setInterval(40);
    connect(&m_minuterie, &QTimer::timeout, this, &AnimateurVignettes::avancer);
}

bool AnimateurVignettes::eventFilter(QObject *objet, QEvent *e)
{
    if (e->type() == QEvent::MouseMove) {
        auto *s = static_cast<QMouseEvent *>(e);
        suivre(s->buttons() == Qt::NoButton ? m_liste->itemAt(s->position().toPoint()) : nullptr);
    } else if (e->type() == QEvent::Leave || e->type() == QEvent::Hide || e->type() == QEvent::MouseButtonPress) {
        arreter();
    }
    return QObject::eventFilter(objet, e);
}

void AnimateurVignettes::suivre(QListWidgetItem *element)
{
    if (element == m_element)
        return;
    arreter();
    if (!element || !animationsPermises())
        return;
    m_element = element;
    m_depart = element->icon();
    m_temps.start();
    m_minuterie.start();
}

void AnimateurVignettes::arreter()
{
    m_minuterie.stop();
    if (m_element)
        m_element->setIcon(m_depart);
    m_element = nullptr;
}

void AnimateurVignettes::avancer()
{
    if (!m_element)
        return;
    const QImage im = m_dessin(m_element, m_temps.elapsed() / 1000.0);
    if (im.isNull())
        m_minuterie.stop();
    else
        m_element->setIcon(QIcon(vignettes_panneaux::arrondir(im)));
}
