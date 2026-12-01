#include "moniteur.h"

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
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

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
            [this, moteur](const QImage &image, int) { montrer(image, moteur->rapportAffichage()); });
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
    const int marge = m_noir ? 0 : 16; // plein écran : toute la place, fond noir
    if (m_noir) {
        p.fillRect(rect(), Qt::black);
    } else {
        p.setBrush(QColor(c.canevas));
        p.drawRoundedRect(rect(), 8, 8);
    }

    // cadre de l'image, aux proportions du montage
    QSizeF taille(width() - marge, (width() - marge) / m_rapport);
    if (taille.height() > height() - marge)
        taille = QSizeF((height() - marge) * m_rapport, height() - marge);
    const QRectF cadre((width() - taille.width()) / 2, (height() - taille.height()) / 2, taille.width(),
                       taille.height());
    p.setBrush(Qt::black);
    p.drawRect(cadre);
    if (!m_image.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(cadre, m_image);
    } else {
        p.setPen(QColor(c.discret));
        p.drawText(cadre, Qt::AlignCenter | Qt::TextWordWrap,
                   tr("Importez une vidéo, puis double-cliquez dessus pour la poser sur la ligne de temps."));
    }
}

Moniteur::Moniteur(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    m_ecran = new EcranVideo(this);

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
    m_temps->setToolTip(tr("Position (heures:minutes:secondes:image)"));
    m_total = new QLabel(QStringLiteral("/ ") + temps::code(0, 25), this);
    m_total->setObjectName("code_temps_total");
    m_total->setToolTip(tr("Durée du montage"));

    auto *barre = new QHBoxLayout;
    barre->setContentsMargins(8, 4, 8, 4);
    barre->addWidget(m_temps);
    barre->addWidget(m_total);
    barre->addStretch();
    for (auto *b : {m_debut, m_prec, m_lecture, m_suiv, m_fin})
        barre->addWidget(b);
    barre->addStretch();
    barre->addSpacing(m_temps->sizeHint().width() + m_total->sizeHint().width()); // boutons bien centrés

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
        m_ecran->montrer(image, m_moteur->rapportAffichage());
        majTemps(position);
    });
    connect(m_moteur, &Moteur::lectureChangee, this, [this] { majIcones(); });
    connect(m_moteur, &Moteur::montageChange, this, [this] { majTemps(m_moteur->position()); });
    majIcones();
}

void Moniteur::majIcones()
{
    m_debut->setIcon(icones::icone("debut"));
    m_prec->setIcon(icones::icone("image_prec"));
    m_lecture->setIcon(icones::icone(m_moteur->enLecture() ? "pause" : "lecture", 28));
    m_suiv->setIcon(icones::icone("image_suiv"));
    m_fin->setIcon(icones::icone("fin"));
    m_ecran->update();
}

void Moniteur::majTemps(int position)
{
    m_temps->setText(temps::code(position, m_moteur->ips()));
    m_total->setText(QStringLiteral("/ ") + temps::code(m_moteur->duree(), m_moteur->ips()));
}
