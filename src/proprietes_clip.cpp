#include "proprietes_clip.h"

#include "editeur_titre.h"
#include "moteur.h"
#include "temps.h"
#include "transitions.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

namespace {

QLabel *titreSection(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("titre_section");
    return l;
}

QScrollArea *defilement(QWidget *contenu, QWidget *parent)
{
    auto *zone = new QScrollArea(parent);
    zone->setWidgetResizable(true);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // le contenu suit la largeur du panneau
    zone->setFrameShape(QFrame::NoFrame);
    zone->setWidget(contenu);
    return zone;
}

} // namespace

ProprietesClip::ProprietesClip(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    // assez large pour l'éditeur de titre (calculé d'après la police : suit la taille de l'interface)
    setMinimumWidth(fontMetrics().averageCharWidth() * 58);
    m_pages = new QStackedWidget(this);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->addWidget(m_pages);

    // page 0 : informations d'un média (ou rien de choisi)
    m_infos = new QLabel(this);
    m_infos->setObjectName("discret");
    m_infos->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_infos->setWordWrap(true);
    m_infos->setMargin(10);
    m_infos->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pages->addWidget(defilement(m_infos, this));

    // page 1 : un clip (titre éventuel, fondus)
    auto *pageClip = new QWidget(this);
    auto *vc = new QVBoxLayout(pageClip);
    vc->setContentsMargins(10, 8, 10, 10);
    vc->setSpacing(8);
    m_titreClip = new QLabel(pageClip);
    m_titreClip->setWordWrap(true);
    vc->addWidget(m_titreClip);
    m_blocTitre = new QWidget(pageClip);
    auto *vt = new QVBoxLayout(m_blocTitre);
    vt->setContentsMargins(0, 4, 0, 4);
    vt->addWidget(titreSection(tr("TITRE"), m_blocTitre));
    m_editeur = new EditeurTitre(m_blocTitre);
    vt->addWidget(m_editeur);
    vc->addWidget(m_blocTitre);
    vc->addWidget(titreSection(tr("FONDU D'OUVERTURE"), pageClip));
    m_ouverture = creerFondu(pageClip, true);
    vc->addWidget(titreSection(tr("FONDU DE FERMETURE"), pageClip));
    m_fermeture = creerFondu(pageClip, false);
    auto *astuce = new QLabel(tr("Astuce : on peut aussi tirer les petites poignées rondes en haut des coins du "
                                 "clip, sur la ligne de temps."),
                              pageClip);
    astuce->setObjectName("discret");
    astuce->setWordWrap(true);
    vc->addWidget(astuce);
    vc->addStretch();
    m_pages->addWidget(defilement(pageClip, this));

    m_attente = new QTimer(this);
    m_attente->setSingleShot(true);
    m_attente->setInterval(350);
    connect(m_attente, &QTimer::timeout, this, [this] { m_moteur->modifierTitre(m_clip, m_editeur->titre()); });
    connect(m_editeur, &EditeurTitre::titreModifie, this, [this] { m_attente->start(); });

    // page 2 : une transition
    auto *pageTrans = new QWidget(this);
    auto *ft = new QFormLayout(pageTrans);
    ft->setContentsMargins(10, 8, 10, 10);
    ft->setVerticalSpacing(10);
    ft->addRow(titreSection(tr("TRANSITION"), pageTrans));
    m_genreTransition = new QComboBox(pageTrans);
    m_genreTransition->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_genreTransition->setMinimumContentsLength(8);
    for (const auto &g : transitions::genres())
        m_genreTransition->addItem(QIcon(QPixmap::fromImage(transitions::apercu(g.cle, QSize(32, 18)))), g.nom,
                                   g.cle);
    m_dureeTransition = new QDoubleSpinBox(pageTrans);
    m_dureeTransition->setRange(0.1, 30);
    m_dureeTransition->setDecimals(2);
    m_dureeTransition->setSingleStep(0.25);
    m_dureeTransition->setSuffix(tr(" s"));
    m_noteTransition = new QLabel(pageTrans);
    m_noteTransition->setObjectName("discret");
    m_noteTransition->setWordWrap(true);
    auto *supprimer = new QPushButton(tr("Retirer la transition"), pageTrans);
    ft->addRow(tr("Genre"), m_genreTransition);
    ft->addRow(tr("Durée"), m_dureeTransition);
    ft->addRow(m_noteTransition);
    ft->addRow(supprimer);
    m_pages->addWidget(defilement(pageTrans, this));
    auto envoyer = [this] {
        if (m_maj || !m_transition)
            return;
        const int images = std::max(2, int(std::lround(m_dureeTransition->value() * m_moteur->ips())));
        m_moteur->modifierTransition(m_transition, m_genreTransition->currentData().toString(), images);
    };
    connect(m_genreTransition, &QComboBox::activated, this, envoyer);
    connect(m_dureeTransition, &QDoubleSpinBox::valueChanged, this, envoyer);
    connect(supprimer, &QPushButton::clicked, this, [this] { emit supprimerTransitionDemande(m_transition); });

    connect(m_moteur, &Moteur::montageChange, this, [this] {
        if (m_pages->currentIndex() == 1)
            majClip();
        else if (m_pages->currentIndex() == 2)
            majTransition();
    });
    vider();
}

ProprietesClip::ReglageFondu ProprietesClip::creerFondu(QWidget *parent, bool ouverture)
{
    ReglageFondu r;
    auto *bloc = new QWidget(parent);
    auto *f = new QFormLayout(bloc);
    f->setContentsMargins(0, 0, 0, 4);
    r.forme = f;
    r.duree = new QDoubleSpinBox(bloc);
    r.duree->setRange(0, 600);
    r.duree->setDecimals(2);
    r.duree->setSingleStep(0.25);
    r.duree->setSuffix(tr(" s"));
    r.duree->setSpecialValueText(tr("aucun"));
    r.genre = new QComboBox(bloc);
    r.genre->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    r.genre->setMinimumContentsLength(8);
    for (const auto &g : transitions::genresFondu())
        r.genre->addItem(g.nom, g.cle);
    r.son = new QCheckBox(tr("Le son suit le fondu"), bloc);
    f->addRow(tr("Durée"), r.duree);
    f->addRow(ouverture ? tr("Depuis") : tr("Vers"), r.genre);
    f->addRow(QString(), r.son);
    parent->layout()->addWidget(bloc);
    connect(r.duree, &QDoubleSpinBox::valueChanged, this, [this, ouverture] { envoyerFondu(ouverture); });
    connect(r.genre, &QComboBox::activated, this, [this, ouverture] { envoyerFondu(ouverture); });
    connect(r.son, &QCheckBox::toggled, this, [this, ouverture] { envoyerFondu(ouverture); });
    return r;
}

void ProprietesClip::envoyerFondu(bool ouverture)
{
    if (m_maj || !m_clip)
        return;
    const ReglageFondu &r = ouverture ? m_ouverture : m_fermeture;
    Fondu f;
    f.duree = int(std::lround(r.duree->value() * m_moteur->ips()));
    f.genre = r.genre->currentData().toString();
    f.son = r.son->isChecked();
    m_moteur->reglerFondu(m_clip, ouverture, f);
}

void ProprietesClip::vider()
{
    m_clip = m_transition = 0;
    m_infos->setText(tr("Choisis un média, un clip ou une transition pour voir ses réglages."));
    m_pages->setCurrentIndex(0);
}

void ProprietesClip::montrerMedia(const InfosMedia &i)
{
    if (!i.valide)
        return;
    m_clip = m_transition = 0;
    const QString genre = i.genre == QLatin1String("son")     ? tr("Son")
                          : i.genre == QLatin1String("image") ? tr("Image")
                                                              : tr("Vidéo");
    QString html = QStringLiteral("<b style='font-size:11pt'>%1</b><br><br>").arg(i.nom.toHtmlEscaped());
    auto ligne = [&html](const QString &nom, const QString &valeur) {
        if (!valeur.isEmpty())
            html += QStringLiteral("%1 : <b>%2</b><br>").arg(nom, valeur.toHtmlEscaped());
    };
    ligne(tr("Genre"), genre);
    if (i.genre == QLatin1String("video"))
        ligne(tr("Durée"), temps::code(i.duree, i.ips));
    if (i.largeur > 0)
        ligne(tr("Image"), QStringLiteral("%1 × %2").arg(i.largeur).arg(i.hauteur));
    if (i.ips > 0 && i.genre == QLatin1String("video"))
        ligne(tr("Cadence"), tr("%1 images/s").arg(QLocale().toString(i.ips, 'g', 4)));
    ligne(tr("Codec vidéo"), i.codecVideo.toUpper());
    ligne(tr("Codec son"), i.codecAudio.toUpper());
    m_infos->setText(html);
    m_pages->setCurrentIndex(0);
}

void ProprietesClip::montrerClip(int id)
{
    if (!id) {
        if (m_pages->currentIndex() == 1)
            vider();
        return;
    }
    if (m_clip != id && m_attente->isActive()) { // retouche de titre en attente : l'envoyer d'abord
        m_attente->stop();
        m_moteur->modifierTitre(m_clip, m_editeur->titre());
    }
    m_clip = id;
    m_transition = 0;
    const ClipPose c = m_moteur->clip(id);
    m_editeur->montrer(c.titre);
    m_pages->setCurrentIndex(1);
    majClip();
}

void ProprietesClip::majClip()
{
    const ClipPose c = m_moteur->clip(m_clip);
    if (!c.id) {
        vider();
        return;
    }
    m_maj = true;
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    m_titreClip->setText(QStringLiteral("<b style='font-size:11pt'>%1</b><br><span>%2 · %3</span>")
                             .arg(c.nom.toHtmlEscaped(), m_moteur->piste(c.piste).nom,
                                  temps::code(c.duree(), ips)));
    m_blocTitre->setVisible(c.estTitre);
    if (c.estTitre && !m_attente->isActive() && !(m_editeur->titre() == c.titre))
        m_editeur->montrer(c.titre); // Annuler / Rétablir
    for (bool ouverture : {true, false}) {
        const ReglageFondu &r = ouverture ? m_ouverture : m_fermeture;
        const Fondu &f = ouverture ? c.ouverture : c.fermeture;
        r.duree->setMaximum(c.duree() / ips);
        r.duree->setValue(f.duree / ips);
        r.genre->setCurrentIndex(std::max(0, r.genre->findData(f.genre)));
        r.son->setChecked(f.son);
        // son : ni couleur ni « le son suit » (c'est déjà le son)
        r.forme->setRowVisible(r.genre, !c.estSon);
        r.forme->setRowVisible(r.son, !c.estSon);
    }
    m_maj = false;
}

void ProprietesClip::montrerTransition(int id)
{
    if (!id)
        return;
    if (m_attente->isActive()) {
        m_attente->stop();
        m_moteur->modifierTitre(m_clip, m_editeur->titre());
    }
    m_transition = id;
    m_clip = 0;
    m_pages->setCurrentIndex(2);
    majTransition();
}

void ProprietesClip::majTransition()
{
    const TransitionPose *t = m_moteur->transition(m_transition);
    if (!t) {
        vider();
        return;
    }
    m_maj = true;
    const double ips = m_moteur->ips() > 0 ? m_moteur->ips() : 25;
    m_genreTransition->setCurrentIndex(std::max(0, m_genreTransition->findData(t->genre)));
    m_genreTransition->setEnabled(!t->son); // son : toujours un fondu croisé
    m_dureeTransition->setValue(t->duree / ips);
    QStringList notes;
    if (t->son)
        notes << tr("Fondu croisé du son (il suit la transition de l'image).");
    if (t->dureeEffective == 0)
        notes << tr("Impossible ici : les clips sont trop courts.");
    else if (t->dureeEffective < t->duree)
        notes << tr("Raccourcie à %1 s : une transition prend au plus la moitié de chaque clip.")
                     .arg(QLocale().toString(t->dureeEffective / ips, 'f', 2));
    if (t->figees > 0)
        notes << tr("La transition est centrée sur la coupe. Les fichiers n'ont pas assez d'images en plus : "
                    "%1 image(s) sont répétées (la dernière du clip de gauche, la première du clip de droite). "
                    "Rogner un peu les clips évite cela.")
                     .arg(t->figees);
    m_noteTransition->setText(notes.join(QStringLiteral("\n\n")));
    m_maj = false;
}
