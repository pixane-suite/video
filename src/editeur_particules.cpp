#include "editeur_particules.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>

namespace {

void peindre(QPushButton *b, const QColor &c)
{
    QPixmap px(28, 16);
    px.fill(c);
    {
        QPainter p(&px);
        p.setPen(QColor(0, 0, 0, 90));
        p.drawRect(px.rect().adjusted(0, 0, -1, -1));
    }
    b->setIcon(QIcon(px));
    b->setIconSize(px.size());
    b->setProperty("couleur", c);
}

} // namespace

void EditeurParticules::couleursDe(const QString &sorte, QColor &c1, QColor &c2)
{
    static const QHash<QString, QPair<QColor, QColor>> couleurs = {
        {"neige", {Qt::white, QColor(0xDD, 0xEE, 0xFF)}},
        {"pluie", {QColor(0xC8, 0xD6, 0xE8), QColor(0x9F, 0xB6, 0xD0)}},
        {"confettis", {QColor(0xA7, 0x8B, 0xFA), QColor(0x4F, 0x7C, 0xFF)}},
        {"etincelles", {QColor(0xFF, 0xE8, 0x8A), QColor(0xFF, 0x5A, 0x1F)}},
        {"braises", {QColor(0xFF, 0xB3, 0x47), QColor(0xFF, 0x3D, 0x00)}},
        {"poussiere", {QColor(0xFF, 0xF2, 0xD6), QColor(0xFF, 0xE0, 0xA0)}},
        {"bulles", {QColor(0xDD, 0xEE, 0xFF), Qt::white}},
        {"etoiles", {Qt::white, QColor(0xFF, 0xE7, 0xA0)}}};
    const auto c = couleurs.value(sorte, {Qt::white, QColor(0xFF, 0xB0, 0x2E)});
    c1 = c.first;
    c2 = c.second;
}

EditeurParticules::EditeurParticules(QWidget *parent)
    : QWidget(parent)
{
    auto *f = new QFormLayout(this);
    f->setContentsMargins(0, 0, 0, 0);
    m_sorte = new QComboBox(this);
    for (const titres::Modele &m : titres::sortesParticules())
        m_sorte->addItem(m.nom, m.cle);
    f->addRow(tr("Sorte"), m_sorte);
    auto curseur = [this, f](const QString &nom, int mini, int maxi, const QString &aide) {
        auto *c = new QSlider(Qt::Horizontal, this);
        c->setRange(mini, maxi);
        c->setToolTip(aide);
        f->addRow(nom, c);
        connect(c, &QSlider::valueChanged, this, &EditeurParticules::lire);
        return c;
    };
    m_quantite = curseur(tr("Quantité"), 1, 100, tr("Nombre de particules"));
    m_taille = curseur(tr("Taille"), 20, 300, tr("Taille des particules (100 = normale)"));
    m_vitesse = curseur(tr("Vitesse"), 10, 400, tr("Vitesse du mouvement (100 = normale)"));
    m_vent = curseur(tr("Vent"), -100, 100, tr("Vers la gauche ou vers la droite"));
    auto *ligne = new QWidget(this);
    auto *h = new QHBoxLayout(ligne);
    h->setContentsMargins(0, 0, 0, 0);
    m_couleur = new QPushButton(ligne);
    m_couleur2 = new QPushButton(ligne);
    m_couleur->setToolTip(tr("Couleur principale"));
    m_couleur2->setToolTip(tr("Deuxième couleur (fin de vie des étincelles, mélange des braises et confettis…)"));
    h->addWidget(m_couleur);
    h->addWidget(m_couleur2);
    h->addStretch();
    f->addRow(tr("Couleurs"), ligne);
    for (QPushButton *b : {m_couleur, m_couleur2})
        connect(b, &QPushButton::clicked, this, [this, b] {
            const QColor c = QColorDialog::getColor(b->property("couleur").value<QColor>(), this, tr("Couleur des particules"));
            if (c.isValid()) {
                peindre(b, c);
                lire();
            }
        });
    connect(m_sorte, &QComboBox::activated, this, [this] {
        // nouvelle sorte : ses couleurs conseillées
        QColor c1, c2;
        couleursDe(m_sorte->currentData().toString(), c1, c2);
        m_maj = true;
        peindre(m_couleur, c1);
        peindre(m_couleur2, c2);
        m_maj = false;
        lire();
    });
    auto *note = new QLabel(tr("Fonction à l'essai. Les particules sont sur leur propre piste, au-dessus du montage : "
                               "rallongez, coupez ou déplacez le clip comme un titre."),
                            this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    f->addRow(note);
}

void EditeurParticules::montrer(const Titre &titre)
{
    m_titre = titre;
    m_maj = true;
    m_sorte->setCurrentIndex(std::max(0, m_sorte->findData(titre.style)));
    m_quantite->setValue(titre.quantite);
    m_taille->setValue(titre.taille);
    m_vitesse->setValue(titre.vitesse);
    m_vent->setValue(titre.vent);
    peindre(m_couleur, titre.couleur);
    peindre(m_couleur2, titre.couleur2);
    m_maj = false;
}

void EditeurParticules::lire()
{
    if (m_maj)
        return;
    m_titre.style = m_sorte->currentData().toString();
    m_titre.quantite = m_quantite->value();
    m_titre.taille = m_taille->value();
    m_titre.vitesse = m_vitesse->value();
    m_titre.vent = m_vent->value();
    m_titre.couleur = m_couleur->property("couleur").value<QColor>();
    m_titre.couleur2 = m_couleur2->property("couleur").value<QColor>();
    emit titreModifie(m_titre);
}
