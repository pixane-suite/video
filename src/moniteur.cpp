#include "moniteur.h"
#include "cadreur.h"

#include "icones.h"
#include "moteur.h"
#include "temps.h"
#include "theme.h"

#include <QHBoxLayout>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QSettings>
#include <QMouseEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QComboBox>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

EcranVideo::EcranVideo(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(320, 180);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

PleinEcran::PleinEcran(Moteur *moteur, bool fenetre, QWidget *parent)
    : EcranVideo(parent)
    , m_fenetre(fenetre)
{
    setWindowFlag(Qt::Window);
    setAttribute(Qt::WA_DeleteOnClose);
    setFondNoir(true);
    if (fenetre) {
        setWindowTitle(tr("Aperçu – Pixane Video"));
    } else {
        setWindowFlag(Qt::FramelessWindowHint);
        setCursor(Qt::BlankCursor);
    }
    setFocusPolicy(Qt::StrongFocus);
    connect(moteur, &Moteur::imagePrete, this,
            [this, moteur](const QImage &image, int) { // montage vide : MLT rend une image blanche, l'écran reste noir
                montrer(moteur->duree() > 0 ? image : QImage(), moteur->rapportAffichage());
            });
    connect(moteur, &Moteur::montageChange, this, [this, moteur] { // montage vidé : plus d'image
        if (moteur->duree() <= 0)
            montrer(QImage(), moteur->rapportAffichage());
    });
    connect(this, &EcranVideo::doubleClic, this, &PleinEcran::fermer);
}

void PleinEcran::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_F11) {
        emit fermer();
        return;
    }
    emit touche(e->key());
}

void PleinEcran::closeEvent(QCloseEvent *e)
{
    if (m_fenetre)
        QSettings().setValue("apercu/geometrie", saveGeometry());
    EcranVideo::closeEvent(e);
}

void EcranVideo::montrer(const QImage &image, double rapport)
{
    m_image = image;
    m_rapport = rapport > 0 ? rapport : 16.0 / 9.0;
    update();
}

void EcranVideo::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto &c = theme::courantes();
    p.setPen(Qt::NoPen);
    if (m_noir) {
        p.fillRect(rect(), Qt::black);
    } else {
        p.setBrush(QColor(c.canevas));
        p.drawRoundedRect(rect(), 8, 8);
    }

    if (m_zoom > 1) { // l'image agrandie ne déborde pas du fond arrondi
        QPainterPath fond;
        if (m_noir)
            fond.addRect(rect());
        else
            fond.addRoundedRect(rect(), 8, 8);
        p.setClipPath(fond);
    }
    const QRectF cadre = this->cadre();
    p.setBrush(Qt::black);
    p.drawRect(cadre);
    if (!m_image.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        // très agrandie : les pixels restent nets
        if (cadre.width() * devicePixelRatioF() > 4.0 * m_image.width())
            p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(cadre, m_image);
    } else {
        p.setPen(QColor(c.discret));
        p.drawText(cadre, Qt::AlignCenter | Qt::TextWordWrap,
                   tr("Importez une vidéo, puis double-cliquez dessus pour la poser sur la ligne de temps."));
    }
    if (m_zoom > 1) {
        const QRectF r = pastille();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 170));
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        p.setPen(Qt::white);
        p.drawText(r, Qt::AlignCenter, texteZoom());
    }
}

QRectF EcranVideo::cadreEntier() const
{
    // aux proportions du montage
    const int marge = m_noir ? 0 : 16; // plein écran : toute la place
    QSizeF taille(width() - marge, (width() - marge) / m_rapport);
    if (taille.height() > height() - marge)
        taille = QSizeF((height() - marge) * m_rapport, height() - marge);
    return {(width() - taille.width()) / 2, (height() - taille.height()) / 2, taille.width(), taille.height()};
}

QRectF EcranVideo::cadre() const
{
    const QRectF e = cadreEntier();
    const QSizeF t = e.size() * m_zoom;
    const QPointF c = e.center() + m_decalage;
    return {c.x() - t.width() / 2, c.y() - t.height() / 2, t.width(), t.height()};
}

// 100 % : un pixel du montage = un pixel de l'écran
QString EcranVideo::texteZoom() const
{
    const double pc = m_image.isNull() ? m_zoom * 100 : 100.0 * cadre().width() * devicePixelRatioF() / m_image.width();
    return QString::number(qRound(pc)) + QStringLiteral(" %");
}

QRectF EcranVideo::pastille() const
{
    const QFontMetrics fm(font());
    const double l = fm.horizontalAdvance(texteZoom()) + 2.0 * fm.height(), h = fm.height() * 1.6;
    return {width() - l - 12, 12, l, h};
}

// l'image agrandie couvre toujours la place de l'image entière : ainsi, en agrandissant, le point sous la souris ne
// bouge jamais (Christophe, 20/12/2026), même près d'un bord ou dans un aperçu plus large que l'image
void EcranVideo::borner()
{
    const QRectF e = cadreEntier();
    const double x = e.width() * (m_zoom - 1) / 2, y = e.height() * (m_zoom - 1) / 2;
    m_decalage = QPointF(std::clamp(m_decalage.x(), -x, x), std::clamp(m_decalage.y(), -y, y));
}

void EcranVideo::zoomer(double facteur, QPointF souris)
{
    const double avant = m_zoom;
    m_zoom = std::clamp(m_zoom * facteur, 1.0, 20.0);
    if (m_zoom < 1.02)
        m_zoom = 1;
    // le point sous la souris reste sous la souris
    const QPointF centre = cadreEntier().center();
    m_decalage = (souris - centre) - ((souris - centre) - m_decalage) * (m_zoom / avant);
    borner();
    if (m_zoom <= 1)
        imageEntiere();
    update();
}

void EcranVideo::imageEntiere()
{
    m_zoom = 1;
    m_decalage = {};
    m_enGlisse = false;
    if (!m_noir)
        unsetCursor();
    update();
}

void EcranVideo::wheelEvent(QWheelEvent *e)
{
    if (m_image.isNull() || e->angleDelta().y() == 0) {
        e->ignore();
        return;
    }
    zoomer(std::pow(1.2, e->angleDelta().y() / 120.0), e->position());
    e->accept();
}

void EcranVideo::mousePressEvent(QMouseEvent *e)
{
    if (m_zoom <= 1 || (e->button() != Qt::LeftButton && e->button() != Qt::MiddleButton)) {
        e->ignore();
        return;
    }
    if (e->button() == Qt::LeftButton && pastille().contains(e->position())) {
        imageEntiere();
        return;
    }
    m_enGlisse = true;
    m_glisse = e->position();
    if (!m_noir)
        setCursor(Qt::ClosedHandCursor);
}

void EcranVideo::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_enGlisse)
        return;
    m_decalage += e->position() - m_glisse;
    m_glisse = e->position();
    borner();
    update();
}

void EcranVideo::mouseReleaseEvent(QMouseEvent *)
{
    m_enGlisse = false;
    if (!m_noir)
        unsetCursor();
}

void EcranVideo::mouseDoubleClickEvent(QMouseEvent *e)
{
    m_enGlisse = false;
    if (m_zoom > 1 && pastille().contains(e->position()))
        return;
    emit doubleClic();
}

void EcranVideo::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    borner();
}

Moniteur::Moniteur(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    m_ecran = new EcranVideo(this);
    m_cadreur = new Cadreur(moteur, m_ecran);

    auto bouton = [this](const QString &astuce) {
        auto *b = new QToolButton(this);
        b->setToolTip(astuce);
        b->setIconSize(QSize(22, 22));
        b->setAutoRaise(true);
        return b;
    };
    m_debut = bouton(tr("Aller au début (Début)"));
    m_prec = bouton(tr("Image précédente (←)"));
    m_lecture = bouton(tr("Lecture / pause (Espace)"));
    m_suiv = bouton(tr("Image suivante (→)"));
    m_fin = bouton(tr("Aller à la fin (Fin)"));
    m_lecture->setIconSize(QSize(28, 28));

    m_temps = new QLabel(temps::code(0, 25), this);
    m_temps->setObjectName("code_temps");
    m_temps->setToolTip(tr("Position (heures:minutes:secondes:image). Cliquez pour taper un temps : « 1:20:05 », "
                           "« 1000 » (10 s), « +2:00 » (2 s plus loin), puis Entrée"));
    m_temps->setCursor(Qt::IBeamCursor);
    m_temps->installEventFilter(this);
    m_saisie = new QLineEdit(this);
    m_saisie->setObjectName("code_temps");
    m_saisie->hide();
    m_saisie->installEventFilter(this);
    connect(m_saisie, &QLineEdit::returnPressed, this, [this] {
        const int image = temps::lire(m_saisie->text(), m_moteur->ips(), m_moteur->position());
        m_saisie->hide();
        m_temps->show();
        if (image >= 0)
            m_moteur->allerA(image);
    });
    m_total = new QLabel(QStringLiteral("/ ") + temps::code(0, 25), this);
    m_total->setObjectName("code_temps_total");
    m_total->setToolTip(tr("Durée du montage"));

    auto *barre = new QHBoxLayout;
    barre->setContentsMargins(8, 4, 8, 4);
    barre->addWidget(m_temps);
    barre->addWidget(m_saisie);
    barre->addWidget(m_total);
    barre->addStretch();
    for (auto *b : {m_debut, m_prec, m_lecture, m_suiv, m_fin})
        barre->addWidget(b);
    barre->addStretch();
    // recadrer à la souris (sinon : déplacer et agrandir le clip choisi)
    m_recadrer = bouton(tr("Recadrer à la souris : les coins recadrent aussi et l'image ne bouge plus (sans ce bouton : "
                           "poignées des bords pour recadrer, coins pour agrandir, intérieur pour déplacer)"));
    m_recadrer->setCheckable(true);
    connect(m_recadrer, &QToolButton::toggled, m_cadreur, &Cadreur::setRecadrer);
    connect(m_cadreur, &Cadreur::recadrerChange, m_recadrer, &QToolButton::setChecked);
    // qualité de l'aperçu : images calculées plus petites, lecture plus fluide (l'exportation garde la pleine qualité)
    m_qualite = new QComboBox(this);
    for (const auto &[nom, d] : {std::pair{tr("Automatique"), 0}, {tr("Pleine"), 1}, {QStringLiteral("1/2"), 2}, {QStringLiteral("1/4"), 4},
                                 {QStringLiteral("1/8"), 8}, {QStringLiteral("1/16"), 16}})
        m_qualite->addItem(nom, d);
    m_qualite->setToolTip(tr("Qualité de la lecture. Automatique : le plus fluide (image allégée pendant la lecture). Pleine : "
                             "toujours nette, la lecture peut sauter des images. 1/2, 1/4… : images plus petites. À l'arrêt et à "
                             "l'exportation : toujours la pleine qualité."));
    m_qualite->setCurrentIndex(std::max(0, m_qualite->findData(QSettings().value("apercu/qualite", 0).toInt())));
    m_moteur->reglerQualiteApercu(m_qualite->currentData().toInt());
    connect(m_qualite, &QComboBox::activated, this, [this] {
        const int d = m_qualite->currentData().toInt();
        QSettings().setValue("apercu/qualite", d);
        m_moteur->reglerQualiteApercu(d);
    });
    barre->addSpacing(std::max(0, m_temps->sizeHint().width() + m_total->sizeHint().width() - m_recadrer->sizeHint().width()
                                      - m_qualite->sizeHint().width() - barre->spacing()));
    barre->addWidget(m_qualite);
    barre->addWidget(m_recadrer); // boutons de lecture bien centrés

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    v->addWidget(m_ecran, 1);
    v->addLayout(barre);

    connect(m_debut, &QToolButton::clicked, m_moteur, [this] { m_moteur->allerA(0); });
    connect(m_fin, &QToolButton::clicked, m_moteur, [this] { m_moteur->allerA(m_moteur->duree() - 1); });
    connect(m_prec, &QToolButton::clicked, m_moteur, [this] { m_moteur->avancer(-1); });
    connect(m_suiv, &QToolButton::clicked, m_moteur, [this] { m_moteur->avancer(1); });
    connect(m_lecture, &QToolButton::clicked, m_moteur, &Moteur::lireOuPause);
    connect(m_ecran, &EcranVideo::doubleClic, this, &Moniteur::pleinEcranDemande);
    connect(m_moteur, &Moteur::imagePrete, this, [this](const QImage &image, int position) {
        // montage vide : MLT rend encore une image (blanche) ; l'écran reste noir
        m_ecran->montrer(m_moteur->duree() > 0 ? image : QImage(), m_moteur->rapportAffichage());
        majTemps(position);
    });
    connect(m_moteur, &Moteur::lectureChangee, this, [this] { majIcones(); });
    connect(m_moteur, &Moteur::montageChange, this, [this] {
        majTemps(m_moteur->position());
        if (m_moteur->duree() <= 0) // montage vidé (ou projet fermé) : l'écran ne garde pas la dernière image
            m_ecran->montrer(QImage(), m_moteur->rapportAffichage());
    });
    majIcones();
}

void Moniteur::majIcones()
{
    m_debut->setIcon(icones::icone("debut"));
    m_prec->setIcon(icones::icone("image_prec"));
    m_lecture->setIcon(icones::icone(m_moteur->enLecture() ? "pause" : "lecture", 28));
    m_suiv->setIcon(icones::icone("image_suiv"));
    m_fin->setIcon(icones::icone("fin"));
    m_recadrer->setIcon(icones::icone("recadrer"));
    m_ecran->update();
}

void Moniteur::saisirTemps()
{
    m_moteur->pause();
    m_saisie->setText(m_temps->text());
    m_saisie->setFixedWidth(m_temps->width() + m_saisie->fontMetrics().horizontalAdvance(QLatin1Char('0')) * 2);
    m_temps->hide();
    m_saisie->show();
    m_saisie->setFocus();
    m_saisie->selectAll();
}

bool Moniteur::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_temps && e->type() == QEvent::MouseButtonPress) {
        saisirTemps();
        return true;
    }
    if (o == m_saisie && (e->type() == QEvent::FocusOut
                          || (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape))) {
        m_saisie->hide(); // abandon : rien ne bouge
        m_temps->show();
        return e->type() == QEvent::KeyPress;
    }
    return QWidget::eventFilter(o, e);
}

void Moniteur::majTemps(int position)
{
    m_temps->setText(temps::code(position, m_moteur->ips()));
    m_total->setText(QStringLiteral("/ ") + temps::code(m_moteur->duree(), m_moteur->ips()));
}
