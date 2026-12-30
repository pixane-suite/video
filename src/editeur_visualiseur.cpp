#include "editeur_visualiseur.h"

#include <QSignalBlocker>

#include "editeur_titre.h"
#include "visu_dessin.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>

EditeurVisualiseur::EditeurVisualiseur(QWidget *parent)
    : QWidget(parent)
{
    const int ligne = fontMetrics().lineSpacing();
    auto *f = new QFormLayout(this);
    f->setContentsMargins(0, 0, 0, 0);

    m_apercu = new QLabel(this);
    m_apercu->setAlignment(Qt::AlignCenter);
    m_apercu->setToolTip(tr("Aperçu avec une musique d'exemple ; dans le moniteur, le visualiseur suit le vrai son"));
    f->addRow(m_apercu);

    m_style = new QComboBox(this);
    for (const auto &s : titres::stylesVisualiseur())
        m_style->addItem(s.nom, s.cle);
    f->addRow(tr("Style"), m_style);

    m_piste = new QComboBox(this);
    m_piste->setToolTip(tr("Le son qui fait bouger les barres : tout ce qu'on entend, ou une seule piste audio "
                           "(par exemple la musique, sans la voix)"));
    f->addRow(tr("Son écouté"), m_piste);

    auto *couleurs = new QHBoxLayout;
    m_couleur = new QPushButton(this);
    m_couleur2 = new QPushButton(this);
    for (auto *b : {m_couleur, m_couleur2}) {
        b->setFixedSize(ligne * 3, ligne + 10);
        couleurs->addWidget(b);
    }
    m_couleur->setToolTip(tr("Couleur à gauche (ou en haut du cercle)"));
    m_couleur2->setToolTip(tr("Couleur à droite (ou en bas du cercle) : dégradé entre les deux"));
    couleurs->addStretch();
    f->addRow(tr("Couleurs"), couleurs);

    m_barres = new QSpinBox(this);
    m_barres->setRange(8, 160);
    f->addRow(tr("Barres"), m_barres);

    auto curseur = [this](int min, int max, const QString &suffixe) {
        auto *s = new QSlider(Qt::Horizontal, this);
        s->setRange(min, max);
        s->setToolTip(suffixe);
        return s;
    };
    m_largeur = curseur(10, 100, tr("Largeur en % de l'image"));
    m_hauteur = curseur(10, 100, tr("Hauteur en % de l'image"));
    m_gain = curseur(25, 400, tr("Sensibilité : plus haut, les barres montent plus (100 % = normal)"));
    f->addRow(tr("Largeur"), m_largeur);
    f->addRow(tr("Hauteur"), m_hauteur);
    f->addRow(tr("Sensibilité"), m_gain);

    auto *grilleW = new QWidget(this);
    auto *grille = new QGridLayout(grilleW);
    grille->setContentsMargins(0, 0, 0, 0);
    grille->setSpacing(3);
    grilleW->setStyleSheet(QStringLiteral(
        "QToolButton { border: 1px solid palette(placeholder-text); border-radius: 4px; background: transparent; }"
        "QToolButton:hover { border-color: palette(highlight); }"
        "QToolButton:checked { background: palette(highlight); border-color: palette(highlight); }"));
    const QString noms[9] = {tr("En haut à gauche"), tr("En haut"),   tr("En haut à droite"),
                             tr("À gauche"),        tr("Au centre"), tr("À droite"),
                             tr("En bas à gauche"), tr("En bas"),    tr("En bas à droite")};
    for (int i = 0; i < 9; ++i) {
        auto *b = new QToolButton(grilleW);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setFixedSize(ligne + 10, ligne + 4);
        b->setToolTip(noms[i]);
        grille->addWidget(b, i / 3, i % 3);
        m_positions[i] = b;
        connect(b, &QToolButton::clicked, this, [this] {
            placer();
            lire();
        });
    }
    grille->setColumnStretch(3, 1);
    f->addRow(tr("Place"), grilleW);

    auto *note = new QLabel(tr("Le visualiseur est un clip comme un titre : le déplacer, le rogner ou le couper sur la "
                               "ligne de temps. Fondus : plus bas. Il dessine le son qui joue au même moment."),
                            this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    f->addRow(note);

    connect(m_style, &QComboBox::activated, this, [this] {
        placer();
        lire();
    });
    connect(m_piste, &QComboBox::activated, this, &EditeurVisualiseur::lire);
    connect(m_barres, &QSpinBox::valueChanged, this, &EditeurVisualiseur::lire);
    for (auto *s : {m_largeur, m_hauteur, m_gain})
        connect(s, &QSlider::valueChanged, this, &EditeurVisualiseur::lire);
    auto choisir = [this](QPushButton *b, QColor Titre::*champ) {
        const QColor c = QColorDialog::getColor(m_titre.*champ, this, tr("Choisir la couleur"));
        if (!c.isValid())
            return;
        m_titre.*champ = c;
        EditeurTitre::peindreBouton(b, c);
        dessinerApercu();
        emit titreModifie(m_titre);
    };
    connect(m_couleur, &QPushButton::clicked, this, [this, choisir] { choisir(m_couleur, &Titre::couleur); });
    connect(m_couleur2, &QPushButton::clicked, this, [this, choisir] { choisir(m_couleur2, &Titre::couleur2); });

    m_anime = new QTimer(this);
    m_anime->setInterval(50);
    connect(m_anime, &QTimer::timeout, this, [this] {
        m_temps += 0.05;
        dessinerApercu();
    });
    setPistes({});
}

void EditeurVisualiseur::setPistes(const QVector<QPair<int, QString>> &pistes)
{
    m_maj = true;
    m_piste->clear();
    m_piste->addItem(tr("Tout le son du montage"), 0);
    for (const auto &p : pistes)
        m_piste->addItem(tr("Piste %1").arg(p.second), p.first);
    m_piste->setCurrentIndex(std::max(0, m_piste->findData(m_titre.pisteSon)));
    m_maj = false;
}

void EditeurVisualiseur::placer()
{
    constexpr int COTE = 45; // % : un peu moins de la moitié de l'image
    int colonne = 1;
    for (int i = 0; i < 9; ++i)
        if (m_positions[i]->isChecked())
            colonne = i % 3;
    const QSignalBlocker bloque(m_largeur);
    const bool cercle = m_style->currentData().toString() == QLatin1String("cercle"); // bouge dans sa zone
    if (colonne != 1 && !cercle && m_largeur->value() > 50) {
        m_largeurAvant = m_largeur->value();
        m_largeur->setValue(COTE);
    } else if ((colonne == 1 || cercle) && m_largeurAvant > 0) { // de retour au milieu : la largeur d'avant
        if (m_largeur->value() == COTE)
            m_largeur->setValue(m_largeurAvant);
        m_largeurAvant = 0;
    }
}

void EditeurVisualiseur::montrer(const Titre &titre)
{
    m_titre = titre;
    m_largeurAvant = 0;
    majChamps();
}

void EditeurVisualiseur::majChamps()
{
    m_maj = true;
    m_style->setCurrentIndex(std::max(0, m_style->findData(m_titre.style)));
    m_piste->setCurrentIndex(std::max(0, m_piste->findData(m_titre.pisteSon)));
    m_barres->setValue(m_titre.barres);
    m_largeur->setValue(m_titre.largeurZone);
    m_hauteur->setValue(m_titre.hauteurZone);
    m_gain->setValue(m_titre.gain);
    m_positions[std::clamp(m_titre.position, 0, 8)]->setChecked(true);
    EditeurTitre::peindreBouton(m_couleur, m_titre.couleur);
    EditeurTitre::peindreBouton(m_couleur2, m_titre.couleur2);
    m_maj = false;
    dessinerApercu();
}

void EditeurVisualiseur::lire()
{
    if (m_maj)
        return;
    m_titre.style = m_style->currentData().toString();
    m_titre.pisteSon = m_piste->currentData().toInt();
    m_titre.barres = m_barres->value();
    m_titre.largeurZone = m_largeur->value();
    m_titre.hauteurZone = m_hauteur->value();
    m_titre.gain = m_gain->value();
    for (int i = 0; i < 9; ++i)
        if (m_positions[i]->isChecked())
            m_titre.position = i;
    dessinerApercu();
    emit titreModifie(m_titre);
}

void EditeurVisualiseur::dessinerApercu()
{
    // image 16:9 à la largeur du panneau, fond sombre
    const int l = std::max(160, std::min(width() > 0 ? width() : 320, 420));
    const QSize taille(l, l * 9 / 16);
    const qreal ratio = devicePixelRatioF();
    QImage im(taille * ratio, QImage::Format_RGBA8888);
    im.fill(QColor(0x14, 0x16, 0x1c));
    visu::Reglages r;
    titres::reglagesVisualiseur(m_titre, r);
    float bandes[visu::BANDES];
    visu::exemple(m_temps, bandes);
    visu::dessiner(im.bits(), im.width(), im.height(), r, bandes);
    QPixmap pm = QPixmap::fromImage(im);
    pm.setDevicePixelRatio(ratio);
    m_apercu->setPixmap(pm);
}

void EditeurVisualiseur::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    m_anime->start();
}

void EditeurVisualiseur::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    m_anime->stop();
}
