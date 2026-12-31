#include "proprietes_clip.h"

#include "carte_proprietes.h"

#include "projets_motion.h"

#include "packs.h"
#include "pile_effets.h"
#include <functional>
#include <QCoreApplication>
#include <QMouseEvent>
#include <QSettings>
#include "editeur_particules.h"

#include "editeur_visualiseur.h"

#include "editeur_titre.h"
#include "etalonnage.h"
#include "cadrage.h"
#include "detourage.h"
#include "image_calcul.h"
#include "moteur.h"
#include "temps.h"
#include "transitions.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QMenu>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QScrollBar>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <climits>
#include <cmath>

namespace {

// bouton qui montre une couleur (gardée dans sa propriété « couleur »)
void peindreCouleur(QPushButton *b, const QColor &c)
{
    b->setProperty("couleur", c);
    b->setText(c.name().toUpper());
    b->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; }")
                         .arg(c.name(), c.lightness() > 140 ? QStringLiteral("#000") : QStringLiteral("#fff")));
}

// petit titre dans une carte (« Ouverture », « Fermeture »)
QLabel *titreSection(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("titre_section");
    return l;
}

// plusieurs nombres sur une ligne : le nom de chacun au-dessus de lui (Horizontal, Vertical ; Largeur, Hauteur…)
QWidget *rangeeNommee(std::initializer_list<std::pair<QString, QWidget *>> cases, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *g = new QGridLayout(w);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(4);
    g->setVerticalSpacing(1);
    int colonne = 0;
    for (const auto &[nom, c] : cases) {
        auto *l = new QLabel(nom, w);
        l->setObjectName("discret");
        QFont f = l->font();
        f.setPointSizeF(f.pointSizeF() * 0.9);
        l->setFont(f);
        g->addWidget(l, 0, colonne);
        g->addWidget(c, 1, colonne);
        g->setColumnStretch(colonne++, 1);
    }
    return w;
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
    setMinimumWidth(fontMetrics().averageCharWidth() * 63);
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
    auto *cherche = new QLineEdit(pageClip);
    cherche->setObjectName("chercher_reglage");
    cherche->setPlaceholderText(tr("Chercher un réglage…"));
    cherche->setClearButtonEnabled(true);
    cherche->setFocusPolicy(Qt::ClickFocus);     // les touches de lecture (Espace, J K L) ne tombent jamais dedans
    connect(cherche, &QLineEdit::textChanged, this, [this](const QString &t) { m_filtre = t; appliquerCartes(); });
    vc->addWidget(cherche);
    auto *lieuCles = new QVBoxLayout;       // images clés du clip : au-dessus des cartes, elles servent à toutes
    vc->addLayout(lieuCles);
    m_ouverte = QSettings().value("proprietes/carte", QStringLiteral("place")).toString();
    // cartes dans l'ordre du panneau (même présentation que Pixane Motion)
    auto carte = [&](const char *id, const QString &titre, const char *icone, const QString &resume) {
        auto *k = new CarteProp(QString::fromLatin1(id), titre, QString::fromLatin1(icone), resume, pageClip);
        k->clic = [this, k] {
            m_ouverte = k->ouverte() ? QString() : k->id;
            QSettings().setValue("proprietes/carte", m_ouverte);
            appliquerCartes();
            if (!m_ouverte.isEmpty())
                montrerCarte(k);
        };
        vc->addWidget(k);
        m_cartes << k;
        return k->pile();
    };
    QVBoxLayout *cTitre = carte("titre", tr("Titre"), "texte", tr("Texte, police, couleurs, animation"));
    QVBoxLayout *cTitreMotion = carte("titre_motion", tr("Titre Pixane Motion"), "texte", tr("Texte et couleurs du modèle"));
    QVBoxLayout *cVisu = carte("visualiseur", tr("Visualiseur audio"), "son", tr("Forme, couleurs, place"));
    QVBoxLayout *cParticules = carte("particules", tr("Particules"), "effets_prop", tr("Genre, quantité, vitesse"));
    QVBoxLayout *cPlace = carte("place", tr("Position et taille"), "place_prop", tr("Place, zoom, rotation, recadrage, opacité"));
    QVBoxLayout *cCouleurs = carte("couleurs", tr("Couleurs"), "couleurs_prop", tr("Luminosité, contraste, température"));
    QVBoxLayout *cEtalonnage = carte("etalonnage", tr("Étalonnage"), "anim_prop", tr("Roues, courbes, LUT"));
    QVBoxLayout *cEffets = carte("effets", tr("Effets"), "effets_prop", tr("Aucun effet"));
    QVBoxLayout *cMasque = carte("masque", tr("Détourage et masque"), "masque_prop", tr("Personne, fond vert, masque"));
    QVBoxLayout *cVolume = carte("volume", tr("Volume"), "son", tr("Niveau, bruit de fond"));
    QVBoxLayout *cVitesse = carte("vitesse", tr("Vitesse"), "vitesse_prop", tr("Ralenti, accéléré, marche arrière"));
    QVBoxLayout *cFondus = carte("fondus", tr("Fondus"), "fondu_prop", tr("Ouverture, fermeture"));
    QVBoxLayout *cMotion = carte("motion", tr("Pixane Motion"), "calque", tr("Modifier, mettre à jour, revenir"));
    m_blocTitre = new QWidget(pageClip);
    auto *vt = new QVBoxLayout(m_blocTitre);
    vt->setContentsMargins(0, 4, 0, 4);
    m_editeur = new EditeurTitre(m_blocTitre);
    vt->addWidget(m_editeur);
    cTitre->addWidget(m_blocTitre);
    // visualiseur audio
    m_blocMotion = new QWidget(pageClip);
    {
        auto *vm = new QVBoxLayout(m_blocMotion);
        vm->setContentsMargins(0, 4, 0, 4);
        m_modifierMotion = new QPushButton(tr("Modifier le texte, les couleurs…"), m_blocMotion);
        auto *ouvrir = new QPushButton(tr("Ouvrir dans Pixane Motion"), m_blocMotion);
        vm->addWidget(m_modifierMotion);
        vm->addWidget(ouvrir);
        connect(m_modifierMotion, &QPushButton::clicked, this, [this] { emit titreMotionDemande(m_clip); });
        connect(ouvrir, &QPushButton::clicked, this, [this] {
            const QString s = projets_motion::source(m_moteur->clip(m_clip).chemin);
            if (!QFileInfo::exists(s))
                emit message(tr("Le modèle de ce titre n'est plus sur cet ordinateur."));
            else if (!projets_motion::ouvrirDansMotion(s))
                emit message(tr("Pixane Motion est introuvable."));
        });
    }
    cTitreMotion->addWidget(m_blocMotion);
    m_blocClipMotion = new QWidget(pageClip);
    {
        auto *vm = new QVBoxLayout(m_blocClipMotion);
        vm->setContentsMargins(0, 4, 0, 4);
        const std::pair<QString, int> actions[] = {{tr("Modifier dans Pixane Motion"), 0},
                                                   {tr("Mettre à jour depuis Pixane Motion"), 1},
                                                   {tr("Revenir au clip d'origine"), 2}};
        for (const auto &[nom, action] : actions) {
            auto *b = new QPushButton(nom, m_blocClipMotion);
            vm->addWidget(b);
            connect(b, &QPushButton::clicked, this, [this, action] { emit motionDemande(m_clip, action); }, Qt::QueuedConnection);
        }
    }
    cMotion->addWidget(m_blocClipMotion);

    m_blocVisu = new QWidget(pageClip);
    auto *vz = new QVBoxLayout(m_blocVisu);
    vz->setContentsMargins(0, 4, 0, 4);
    m_editeurVisu = new EditeurVisualiseur(m_blocVisu);
    vz->addWidget(m_editeurVisu);
    cVisu->addWidget(m_blocVisu);
    m_blocParticules = new QWidget(pageClip);
    {
        auto *vp = new QVBoxLayout(m_blocParticules);
        vp->setContentsMargins(0, 0, 0, 0);
        m_editeurParticules = new EditeurParticules(m_blocParticules);
        vp->addWidget(m_editeurParticules);
    }
    cParticules->addWidget(m_blocParticules);

    // volume d'un clip de son
    m_blocVolume = new QWidget(pageClip);
    auto *vv = new QVBoxLayout(m_blocVolume);
    vv->setContentsMargins(0, 0, 0, 4);
    auto *lv = new QHBoxLayout;
    m_curseurVolume = new QSlider(Qt::Horizontal, m_blocVolume);
    m_curseurVolume->setRange(int(Moteur::VOLUME_MIN * 10), int(Moteur::VOLUME_MAX * 10));
    m_volume = new QDoubleSpinBox(m_blocVolume);
    m_volume->setRange(Moteur::VOLUME_MIN, Moteur::VOLUME_MAX);
    m_volume->setDecimals(1);
    m_volume->setSingleStep(0.5);
    m_volume->setSuffix(tr(" dB"));
    m_volume->setSpecialValueText(tr("muet"));
    auto *zero = new QPushButton(tr("0 dB"), m_blocVolume);
    zero->setToolTip(tr("Remettre le volume d'origine"));
    lv->addWidget(m_curseurVolume, 1);
    lv->addWidget(m_volume);
    lv->addWidget(zero);
    vv->addLayout(lv);
    {
        m_lignePisteSon = new QWidget(m_blocVolume);
        auto *hb = new QHBoxLayout(m_lignePisteSon);
        hb->setContentsMargins(0, 0, 0, 0);
        hb->addWidget(new QLabel(tr("Piste de son"), m_lignePisteSon));
        m_pisteSon = new QComboBox(m_lignePisteSon);
        m_pisteSon->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_pisteSon->setMinimumContentsLength(10);
        m_pisteSon->setToolTip(tr("Le fichier contient plusieurs pistes de son (5.1, stéréo, langues…) : celle que joue ce clip."));
        hb->addWidget(m_pisteSon, 1);
        vv->addWidget(m_lignePisteSon);
        connect(m_pisteSon, &QComboBox::activated, this, [this](int n) {
            const int id = m_clip;
            if (id && !m_moteur->reglerPisteSon(id, n))
                montrerClip(id); // refusé : la liste remontre la vraie piste
        });
    }
    {
        auto *hb = new QHBoxLayout;
        hb->addWidget(new QLabel(tr("Réduire le bruit de fond"), m_blocVolume));
        m_debruitage = new QComboBox(m_blocVolume);
        m_debruitage->addItems({tr("Non"), tr("Un peu"), tr("Moyennement"), tr("Beaucoup")});
        m_debruitage->setToolTip(tr("Pour une voix : enlève le souffle, le ronflement et le bruit de fond constant "
                                    "(ventilateur, frigo, vent léger). « Beaucoup » peut rendre la voix métallique."));
        hb->addWidget(m_debruitage, 1);
        vv->addLayout(hb);
        connect(m_debruitage, &QComboBox::activated, this, [this](int n) {
            if (m_clip)
                m_moteur->reglerDebruitage(m_clip, n);
        });
    }
    m_noteVolume = new QLabel(m_blocVolume);
    m_noteVolume->setObjectName("discret");
    m_noteVolume->setWordWrap(true);
    vv->addWidget(m_noteVolume);
    cVolume->addWidget(m_blocVolume);
    connect(m_curseurVolume, &QSlider::valueChanged, this, [this](int v) {
        if (!m_maj)
            m_volume->setValue(v / 10.0);
    });
    connect(m_volume, &QDoubleSpinBox::valueChanged, this, [this](double db) {
        if (m_maj || !m_clip)
            return;
        const ClipPose c = m_moteur->clip(m_clip);
        // avec des points : toute la ligne monte ou descend du même écart
        if (c.pointsVolume.isEmpty()) {
            m_moteur->reglerVolume(m_clip, db, {});
        } else {
            const double ecart = db - c.pointsVolume.first();
            QMap<int, double> pts;
            for (auto it = c.pointsVolume.cbegin(); it != c.pointsVolume.cend(); ++it)
                pts.insert(it.key(), it.value() + ecart);
            m_moteur->reglerVolume(m_clip, c.volumeDb, pts);
        }
    });
    connect(zero, &QPushButton::clicked, this, [this] {
        if (m_clip)
            m_moteur->reglerVolume(m_clip, 0, {});
    });

    // vitesse : ralenti, accéléré, marche arrière
    m_blocVitesse = new QWidget(pageClip);
    auto *fv = new QFormLayout(m_blocVitesse);
    fv->setContentsMargins(0, 0, 0, 4);
    auto *lvit = new QHBoxLayout;
    m_vitesse = new QDoubleSpinBox(m_blocVitesse);
    m_vitesse->setRange(Moteur::VITESSE_MIN * 100, Moteur::VITESSE_MAX * 100);
    m_vitesse->setDecimals(0);
    m_vitesse->setSingleStep(5);
    m_vitesse->setSuffix(tr(" %"));
    m_vitesse->setKeyboardTracking(false); // envoyé à la fin de la saisie, pas à chaque chiffre
    fv->addRow(tr("Vitesse"), m_vitesse);
    lvit->setSpacing(4);
    for (int pc : {25, 50, 100, 200, 400}) {
        auto *b = new QPushButton(QStringLiteral("%1 %").arg(pc), m_blocVitesse);
        b->setToolTip(pc < 100 ? tr("Ralenti") : pc > 100 ? tr("Accéléré") : tr("Vitesse normale"));
        b->setObjectName("etroit"); // les cinq sur une ligne, même dans un panneau étroit
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        b->setMinimumWidth(b->fontMetrics().horizontalAdvance(b->text()) + 4);
        connect(b, &QPushButton::clicked, this, [this, pc] { m_vitesse->setValue(pc); });
        lvit->addWidget(b, 1);
    }
    fv->addRow(lvit);
    m_inverse = new QCheckBox(tr("Marche arrière"), m_blocVitesse);
    fv->addRow(QString(), m_inverse);
    m_noteVitesse = new QLabel(m_blocVitesse);
    m_noteVitesse->setObjectName("discret");
    m_noteVitesse->setWordWrap(true);
    fv->addRow(m_noteVitesse);
    cVitesse->addWidget(m_blocVitesse);
    connect(m_vitesse, &QDoubleSpinBox::valueChanged, this, &ProprietesClip::envoyerVitesse);
    connect(m_inverse, &QCheckBox::toggled, this, &ProprietesClip::envoyerVitesse);

    // effets de base (vidéo, photo, image figée)
    m_blocEffets = new QWidget(pageClip);
    auto *ve = new QVBoxLayout(m_blocEffets);
    ve->setContentsMargins(0, 0, 0, 4);
    auto formulaire = [&](QVBoxLayout *ou, QWidget *&bloc) {
        bloc = new QWidget(pageClip);
        auto *f = new QFormLayout(bloc);
        f->setContentsMargins(0, 0, 0, 4);
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
        ou->addWidget(bloc);
        return f;
    };
    QFormLayout *fp = formulaire(cPlace, m_blocPlace);
    QFormLayout *fc = formulaire(cCouleurs, m_blocCouleurs);
    QFormLayout *fd = formulaire(cMasque, m_blocDetourage);
    auto *fe = new QFormLayout;
    fe->setRowWrapPolicy(QFormLayout::WrapLongRows); // panneau étroit : le nom passe au-dessus, rien n'est coupé
    ve->addLayout(fe);
    // une case (et un curseur pour les couleurs) reliée à un réglage
    m_blocFin = new QWidget(m_blocEffets); // réglages de la fin du mouvement Ken Burns (pas d'images clés)
    // images clés : aller à la précédente / la suivante, et la façon d'aller vers la suivante
    m_ligneCles = new QWidget(m_blocEffets);
    {
        auto *h = new QHBoxLayout(m_ligneCles);
        h->setContentsMargins(0, 0, 0, 0);
        auto *prec = new QToolButton(m_ligneCles);
        prec->setText(QStringLiteral("◀◆"));
        prec->setToolTip(tr("Aller à l'image clé précédente"));
        auto *suiv = new QToolButton(m_ligneCles);
        suiv->setText(QStringLiteral("◆▶"));
        suiv->setToolTip(tr("Aller à l'image clé suivante"));
        m_formeCle = new QComboBox(m_ligneCles);
        m_formeCle->addItems(cles::formes());
        m_formeCle->setToolTip(tr("Comment la valeur va de l'image clé sous la tête de lecture vers la suivante"));
        h->addWidget(new QLabel(tr("Images clés"), m_ligneCles));
        h->addWidget(prec);
        h->addWidget(suiv);
        h->addWidget(new QLabel(tr("Passage"), m_ligneCles));
        h->addWidget(m_formeCle, 1);
        connect(prec, &QToolButton::clicked, this, [this] { allerCle(false); });
        connect(suiv, &QToolButton::clicked, this, [this] { allerCle(true); });
        connect(m_formeCle, &QComboBox::activated, this, [this](int forme) {
            if (!m_clip)
                return;
            Effets e = m_moteur->clip(m_clip).effets;
            const int k = imageCle();
            for (auto it = e.cles.begin(); it != e.cles.end(); ++it)
                if (it->contains(k))
                    (*it)[k].forme = forme;
            m_moteur->reglerEffets(m_clip, e);
        });
    }
    lieuCles->addWidget(m_ligneCles);
    auto caseEffet = [this](QWidget *parent, double Effets::*champ, double mini, double maxi, const QString &suffixe,
                            bool curseur) -> QWidget * {
        auto *s = new QDoubleSpinBox(parent);
        s->setRange(mini, maxi);
        s->setDecimals(2); // nombres à virgule permis (recadrage, zoom, position…) ; la flèche avance de 1
        s->setSuffix(suffixe);
        s->setKeyboardTracking(false);
        s->ensurePolished();
        // juste la place du plus long nombre utile : deux cases, leur nom et leur losange tiennent côte à côte
        s->setMinimumWidth(s->fontMetrics().horizontalAdvance(QStringLiteral("-100,00") + suffixe) + 54);
        s->setSizePolicy(curseur ? QSizePolicy::Fixed : QSizePolicy::Ignored, QSizePolicy::Fixed);
        if (curseur)
            s->setFixedWidth(s->minimumWidth());
        QString nom;
        if (parent != m_blocFin)
            for (const auto &[n, c] : effetsAnimables())
                if (c == champ)
                    nom = n;
        QToolButton *cle = nullptr;
        if (!nom.isEmpty()) {
            cle = new QToolButton(parent);
            cle->setText(QStringLiteral("◇"));
            cle->setCheckable(true);
            cle->setAutoRaise(true);
            cle->setToolTip(tr("Image clé : la valeur à la tête de lecture. Avec deux images clés ou plus, le réglage "
                               "change au fil du clip."));
        }
        m_casesEffets.push_back({s, champ, nom, cle});
        connect(s, &QDoubleSpinBox::valueChanged, this, &ProprietesClip::envoyerEffets);
        if (cle) {
            const CaseEffet ce = m_casesEffets.back();
            connect(cle, &QToolButton::clicked, this, [this, ce] { basculerCle(ce); });
        }
        if (!curseur && !cle)
            return s;
        auto *ligne = new QWidget(parent);
        auto *h = new QHBoxLayout(ligne);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(2);
        if (!curseur) {
            h->addWidget(s, 1);
            h->addWidget(cle);
            return ligne;
        }
        auto *c = new QSlider(Qt::Horizontal, ligne);
        c->setRange(int(mini), int(maxi));
        connect(c, &QSlider::valueChanged, s, [s](int v) { s->setValue(v); });
        connect(s, &QDoubleSpinBox::valueChanged, c, [c](double v) {
            const QSignalBlocker b(c);
            c->setValue(int(std::lround(v)));
        });
        h->addWidget(c, 1);
        h->addWidget(s);
        if (cle)
            h->addWidget(cle);
        return ligne;
    };
    fc->addRow(tr("Luminosité"), caseEffet(m_blocEffets, &Effets::luminosite, -100, 100, QString(), true));
    fc->addRow(tr("Contraste"), caseEffet(m_blocEffets, &Effets::contraste, -100, 100, QString(), true));
    fc->addRow(tr("Saturation"), caseEffet(m_blocEffets, &Effets::saturation, 0, 200, tr(" %"), true));
    fc->addRow(tr("Température"), caseEffet(m_blocEffets, &Effets::temperature, -100, 100, QString(), true));
    fc->addRow(tr("Teinte"), caseEffet(m_blocEffets, &Effets::teinte, -100, 100, QString(), true));
    {
        auto *auto_ = new QPushButton(tr("Balance des blancs automatique"), m_blocEffets);
        auto_->setToolTip(tr("Règle la température et la teinte pour que les gris de l'image sous la tête de lecture "
                             "redeviennent neutres"));
        connect(auto_, &QPushButton::clicked, this, &ProprietesClip::balanceAuto);
        fc->addRow(auto_);
    }
    auto rangee = [&](std::initializer_list<std::pair<QString, QWidget *>> cases) {
        return rangeeNommee(cases, m_blocEffets);
    };
    m_cadrage = new QComboBox(m_blocEffets);
    for (const auto &c : cadrage::choix()) {
        m_cadrage->addItem(c.nom, c.cle);
        m_cadrage->setItemData(m_cadrage->count() - 1, c.explication, Qt::ToolTipRole);
    }
    connect(m_cadrage, &QComboBox::currentIndexChanged, this, &ProprietesClip::envoyerEffets);
    fp->addRow(tr("Taille"), m_cadrage);
    fp->addRow(tr("Zoom"), caseEffet(m_blocEffets, &Effets::zoom, 10, 1000, tr(" %"), true));
    fp->addRow(tr("Position"), rangee({{tr("Horizontal"), caseEffet(m_blocEffets, &Effets::x, -200, 200, tr(" %"), false)},
                                       {tr("Vertical"), caseEffet(m_blocEffets, &Effets::y, -200, 200, tr(" %"), false)}}));
    fp->addRow(tr("Rotation"), caseEffet(m_blocEffets, &Effets::rotation, -360, 360, tr(" °"), true));
    fp->addRow(tr("Opacité"), caseEffet(m_blocEffets, &Effets::opacite, 0, 100, tr(" %"), true));
    fp->addRow(tr("Recadrer"), rangee({{tr("À gauche"), caseEffet(m_blocEffets, &Effets::gauche, 0, 100, tr(" %"), false)},
                                       {tr("À droite"), caseEffet(m_blocEffets, &Effets::droite, 0, 100, tr(" %"), false)}}));
    fp->addRow(QString(), rangee({{tr("En haut"), caseEffet(m_blocEffets, &Effets::haut, 0, 100, tr(" %"), false)},
                                  {tr("En bas"), caseEffet(m_blocEffets, &Effets::bas, 0, 100, tr(" %"), false)}}));
    {
        auto *w = new QWidget(m_blocEffets);
        auto *h = new QVBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(2);
        m_miroirH = new QCheckBox(tr("De gauche à droite"), w);
        m_miroirV = new QCheckBox(tr("De haut en bas"), w);
        m_miroirH->setToolTip(tr("Miroir : l'image est retournée de gauche à droite (la droite passe à gauche)"));
        m_miroirV->setToolTip(tr("L'image est retournée de haut en bas (la tête en bas)"));
        h->addWidget(m_miroirH);
        h->addWidget(m_miroirV);
        for (QCheckBox *c : {m_miroirH, m_miroirV})
            connect(c, &QCheckBox::toggled, this, &ProprietesClip::envoyerEffets);
        fp->addRow(tr("Retourner"), w);
    }
    m_fusion = new QComboBox(m_blocEffets);
    m_fusion->addItems(modesFusion());
    m_fusion->setToolTip(tr("Comment ce clip se mélange aux pistes du dessous. « Écran » ou « Addition » : une vidéo "
                            "de feu, d'étincelles, de fumée ou de lumière filmée sur fond noir se pose sans le noir ; "
                            "« Produit » enlève le blanc (papier, dessin)."));
    connect(m_fusion, &QComboBox::activated, this, [this](int i) {
        if (m_maj || !m_clip)
            return;
        Effets e = m_moteur->clip(m_clip).effets;
        e.fusion = i;
        m_moteur->reglerEffets(m_clip, e);
    });
    fp->addRow(tr("Fusion"), m_fusion);
    {
        QWidget *d = caseEffet(m_blocEffets, &Effets::debruit, 0, 100, QString(), true);
        d->setToolTip(tr("Enlève le bruit de l'image (grain des vidéos filmées dans le noir, compression) ; trop fort, "
                         "l'image devient lisse comme de la cire."));
        fe->addRow(tr("Réduire le bruit"), d);
    }
    fe->addRow(tr("Flou"), caseEffet(m_blocEffets, &Effets::flou, 0, 100, QString(), true));
    fe->addRow(tr("Netteté"), caseEffet(m_blocEffets, &Effets::nettete, 0, 100, QString(), true));
    fe->addRow(tr("Vignette"), caseEffet(m_blocEffets, &Effets::vignette, 0, 100, QString(), true));
    fe->addRow(tr("Grain"), caseEffet(m_blocEffets, &Effets::grain, 0, 100, QString(), true));
    fe->addRow(tr("Glitch"), caseEffet(m_blocEffets, &Effets::glitch, 0, 100, QString(), true));
    m_anime = new QCheckBox(tr("Mouvement (Ken Burns)"), m_blocEffets);
    m_anime->setToolTip(tr("Le zoom et la position ci-dessus sont ceux du début du clip ; ils glissent doucement "
                           "vers ceux de la fin."));
    fp->addRow(m_anime);
    auto *ff = new QFormLayout(m_blocFin);
    ff->setContentsMargins(0, 0, 0, 0);
    ff->setRowWrapPolicy(QFormLayout::WrapLongRows);
    ff->addRow(tr("Zoom à la fin"), caseEffet(m_blocFin, &Effets::zoomFin, 10, 1000, tr(" %"), true));
    ff->addRow(tr("Position à la fin"),
               rangee({{tr("Horizontal"), caseEffet(m_blocFin, &Effets::xFin, -200, 200, tr(" %"), false)},
                       {tr("Vertical"), caseEffet(m_blocFin, &Effets::yFin, -200, 200, tr(" %"), false)}}));
    fp->addRow(m_blocFin);
    connect(m_anime, &QCheckBox::toggled, this, [this](bool oui) {
        m_blocFin->setVisible(oui);
        envoyerEffets();
    });
    m_detourer = new QCheckBox(tr("Détourer la personne (IA)"), m_blocEffets);
    m_detourer->setToolTip(tr("Garde la ou les personnes et rend le reste transparent : posez le clip sur une piste "
                              "au-dessus d'un autre fond. Calculé en arrière-plan par la carte graphique."));
    fd->addRow(m_detourer);
    m_noteDetourage = new QLabel(m_blocEffets);
    m_noteDetourage->setObjectName("discret");
    m_noteDetourage->setWordWrap(true);
    fd->addRow(m_noteDetourage);
    connect(m_detourer, &QCheckBox::toggled, this, &ProprietesClip::envoyerEffets);
    auto *remise = new QPushButton(tr("Retirer les effets"), m_blocEffets);
    connect(remise, &QPushButton::clicked, this, [this] {
        if (!m_clip)
            return;
        Effets e; // la taille dans le montage n'est pas un effet : gardée
        e.cadrage = m_moteur->clip(m_clip).effets.cadrage;
        m_moteur->reglerEffets(m_clip, e);
    });
    remise->setToolTip(tr("Remet à zéro tous les réglages de ce clip : place, couleurs, étalonnage, effets, masque"));
    m_remise = remise;

    // effets Pixane ajoutés (pile : lueur, VHS, tourbillon…)
    m_blocPile = new QWidget(pageClip);
    {
        auto *v = new QVBoxLayout(m_blocPile);
        v->setContentsMargins(0, 0, 0, 4);
        m_pile = new PileEffets(m_moteur, m_blocPile);
        v->addWidget(m_pile);
    }
    cEffets->addWidget(m_blocPile);      // les effets ajoutés d'abord, puis les réglages simples
    cEffets->addWidget(m_blocEffets);

    // étalonnage : roues, courbes, LUT
    m_blocEtalonnage = new QWidget(pageClip);
    {
        auto *v = new QVBoxLayout(m_blocEtalonnage);
        v->setContentsMargins(0, 0, 0, 4);
        auto *hr = new QHBoxLayout;
        hr->setSpacing(4);
        const QString noms[3] = {tr("Ombres"), tr("Tons moyens"), tr("Lumières")};
        for (int k = 0; k < 3; ++k) {
            m_roues[k] = new RoueCouleur(noms[k], m_blocEtalonnage);
            hr->addWidget(m_roues[k], 1);
            connect(m_roues[k], &RoueCouleur::modifiee, this, &ProprietesClip::envoyerEtalonnage);
        }
        v->addLayout(hr);
        auto *hc = new QHBoxLayout;
        hc->addWidget(new QLabel(tr("Courbe"), m_blocEtalonnage));
        m_canal = new QComboBox(m_blocEtalonnage);
        m_canal->addItems({tr("Luminance"), tr("Rouge"), tr("Vert"), tr("Bleu")});
        hc->addWidget(m_canal, 1);
        auto *droite = new QPushButton(tr("Remettre droite"), m_blocEtalonnage);
        hc->addWidget(droite);
        v->addLayout(hc);
        m_courbe = new EditeurCourbe(m_blocEtalonnage);
        v->addWidget(m_courbe);
        connect(m_canal, &QComboBox::currentIndexChanged, m_courbe, &EditeurCourbe::choisirCanal);
        connect(droite, &QPushButton::clicked, m_courbe, &EditeurCourbe::remettre);
        connect(m_courbe, &EditeurCourbe::modifiee, this, &ProprietesClip::envoyerEtalonnage);
        auto *hl = new QHBoxLayout;
        auto *choisirLut = new QPushButton(tr("LUT (.cube)…"), m_blocEtalonnage);
        choisirLut->setToolTip(tr("Appliquer une table de couleurs (LUT 3D au format .cube) : un « look » de film, "
                                  "ou la conversion d'une vidéo filmée en profil plat (log)"));
        m_nomLut = new QLabel(m_blocEtalonnage);
        m_nomLut->setObjectName("discret");
        m_retirerLut = new QPushButton(tr("Retirer"), m_blocEtalonnage);
        hl->addWidget(choisirLut);
        hl->addWidget(m_nomLut, 1);
        hl->addWidget(m_retirerLut);
        v->addLayout(hl);
        auto *hf = new QHBoxLayout;
        hf->addWidget(new QLabel(tr("Force de la LUT"), m_blocEtalonnage));
        m_forceLut = new QSlider(Qt::Horizontal, m_blocEtalonnage);
        m_forceLut->setRange(0, 100);
        hf->addWidget(m_forceLut, 1);
        v->addLayout(hf);
        connect(m_forceLut, &QSlider::valueChanged, this, &ProprietesClip::envoyerEtalonnage);
        connect(choisirLut, &QPushButton::clicked, this, [this, choisirLut] {
            if (!m_clip)
                return;
            QString f;
            QVector<packs::Pack> avecLut;
            for (const packs::Pack &p : packs::installes())
                if (!p.luts.isEmpty())
                    avecLut << p;
            if (avecLut.isEmpty()) {
                f = QFileDialog::getOpenFileName(this, tr("Choisir une LUT"), QString(), tr("LUT 3D (*.cube)"));
            } else { // LUT des packs Pixane, ou un fichier
                QMenu menu(this);
                QAction *fichier = menu.addAction(tr("Choisir un fichier…"));
                menu.addSeparator();
                for (const packs::Pack &p : std::as_const(avecLut)) {
                    QMenu *sous = menu.addMenu(p.nom);
                    for (const QString &l : p.luts)
                        sous->addAction(QFileInfo(l).completeBaseName())->setData(l);
                }
                QAction *a = menu.exec(choisirLut->mapToGlobal(QPoint(0, choisirLut->height())));
                if (!a)
                    return;
                f = a == fichier ? QFileDialog::getOpenFileName(this, tr("Choisir une LUT"), QString(), tr("LUT 3D (*.cube)"))
                                 : a->data().toString();
            }
            if (f.isEmpty())
                return;
            if (!couleurs::lut(f.toUtf8().toStdString())) {
                QMessageBox::warning(this, tr("LUT"), tr("Ce fichier n'est pas une LUT 3D .cube lisible."));
                return;
            }
            Effets e = m_moteur->clip(m_clip).effets;
            e.lut = f;
            m_moteur->reglerEffets(m_clip, e);
        });
        connect(m_retirerLut, &QPushButton::clicked, this, [this] {
            if (!m_clip)
                return;
            Effets e = m_moteur->clip(m_clip).effets;
            e.lut.clear();
            m_moteur->reglerEffets(m_clip, e);
        });
        auto *raz = new QPushButton(tr("Retirer l'étalonnage"), m_blocEtalonnage);
        v->addWidget(raz);
        connect(raz, &QPushButton::clicked, this, [this] {
            if (!m_clip)
                return;
            Effets e = m_moteur->clip(m_clip).effets;
            e.ombres = e.moyens = e.lumieres = couleurs::Roue{};
            for (auto &c : e.courbes)
                c.clear();
            e.lut.clear();
            e.forceLut = 100;
            m_moteur->reglerEffets(m_clip, e);
        });
    }
    cEtalonnage->addWidget(m_blocEtalonnage);

    // fond vert et masque
    m_blocIncruste = new QWidget(pageClip);
    {
        auto *v = new QVBoxLayout(m_blocIncruste);
        v->setContentsMargins(0, 0, 0, 4);
        m_incruster = new QCheckBox(tr("Enlever le fond vert (ou d'une autre couleur)"), m_blocIncruste);
        m_incruster->setToolTip(tr("Rend transparent le fond uni filmé derrière la personne : posez le clip sur une "
                                   "piste au-dessus du nouveau fond."));
        v->addWidget(m_incruster);
        m_reglagesFond = new QWidget(m_blocIncruste);
        auto *ff = new QFormLayout(m_reglagesFond);
        ff->setContentsMargins(0, 0, 0, 0);
        ff->setRowWrapPolicy(QFormLayout::WrapLongRows);
        auto *ligne = new QWidget(m_reglagesFond);
        auto *hl = new QHBoxLayout(ligne);
        hl->setContentsMargins(0, 0, 0, 0);
        m_couleurFond = new QPushButton(ligne);
        m_couleurFond->setToolTip(tr("Choisir la couleur du fond"));
        auto *trouver = new QPushButton(tr("Trouver"), ligne);
        trouver->setToolTip(tr("Cherche la couleur du fond dans l'image sous la tête de lecture"));
        hl->addWidget(m_couleurFond, 1);
        hl->addWidget(trouver);
        ff->addRow(tr("Couleur du fond"), ligne);
        ff->addRow(tr("Tolérance"), caseEffet(m_reglagesFond, &Effets::tolerance, 0, 100, QString(), true));
        ff->addRow(tr("Douceur des bords"), caseEffet(m_reglagesFond, &Effets::douceurFond, 0, 100, QString(), true));
        ff->addRow(tr("Retirer le reflet"), caseEffet(m_reglagesFond, &Effets::reflet, 0, 100, QString(), true));
        auto *note = new QLabel(tr("Tolérance : à monter si des morceaux du fond restent, à baisser si la personne "
                                   "devient transparente."),
                                m_reglagesFond);
        note->setObjectName("discret");
        note->setWordWrap(true);
        ff->addRow(note);
        v->addWidget(m_reglagesFond);
        connect(m_incruster, &QCheckBox::toggled, this, [this](bool oui) {
            if (m_maj || !m_clip)
                return;
            if (oui && !m_moteur->clip(m_clip).effets.incruster) // la première fois : la couleur est cherchée
                trouverCouleurFond();
            envoyerIncruste();
        });
        connect(trouver, &QPushButton::clicked, this, [this] {
            trouverCouleurFond();
            envoyerIncruste();
        });
        connect(m_couleurFond, &QPushButton::clicked, this, [this] {
            const QColor c = QColorDialog::getColor(m_couleurFond->property("couleur").value<QColor>(), this,
                                                    tr("Couleur du fond"));
            if (!c.isValid())
                return;
            peindreCouleur(m_couleurFond, c);
            envoyerIncruste();
        });

        auto *fm = new QFormLayout;
        fm->setContentsMargins(0, 6, 0, 0);
        m_masque = new QComboBox(m_blocIncruste);
        m_masque->addItem(tr("Aucun"));
        m_masque->addItem(tr("Rectangle"));
        m_masque->addItem(tr("Ellipse"));
        m_masque->setToolTip(tr("Ne garde qu'une partie de l'image (le reste devient transparent) : pour cacher un "
                                "élément, dédoubler une personne, faire un rond autour d'un visage…"));
        fm->addRow(tr("Masque"), m_masque);
        v->addLayout(fm);
        m_reglagesMasque = new QWidget(m_blocIncruste);
        auto *fmr = new QFormLayout(m_reglagesMasque);
        fmr->setContentsMargins(0, 0, 0, 0);
        fmr->setRowWrapPolicy(QFormLayout::WrapLongRows);
        auto paire = [&](const QString &a, QWidget *wa, const QString &b, QWidget *wb) {
            return rangeeNommee({{a, wa}, {b, wb}}, m_reglagesMasque);
        };
        fmr->addRow(tr("Centre"), paire(tr("Horizontal"), caseEffet(m_reglagesMasque, &Effets::masqueX, -100, 200, tr(" %"), false),
                                        tr("Vertical"), caseEffet(m_reglagesMasque, &Effets::masqueY, -100, 200, tr(" %"), false)));
        fmr->addRow(tr("Taille"), paire(tr("Largeur"), caseEffet(m_reglagesMasque, &Effets::masqueL, 0, 300, tr(" %"), false),
                                        tr("Hauteur"), caseEffet(m_reglagesMasque, &Effets::masqueH, 0, 300, tr(" %"), false)));
        fmr->addRow(tr("Bord doux"), caseEffet(m_reglagesMasque, &Effets::masqueDouceur, 0, 100, QString(), true));
        m_masqueInverse = new QCheckBox(tr("Inverser (garder l'extérieur)"), m_reglagesMasque);
        fmr->addRow(m_masqueInverse);
        v->addWidget(m_reglagesMasque);
        connect(m_masque, &QComboBox::activated, this, [this] { envoyerIncruste(); });
        connect(m_masqueInverse, &QCheckBox::toggled, this, [this] { envoyerIncruste(); });
        auto *raz = new QPushButton(tr("Retirer le fond vert et le masque"), m_blocIncruste);
        v->addWidget(raz);
        connect(raz, &QPushButton::clicked, this, [this] {
            if (!m_clip)
                return;
            Effets e = m_moteur->clip(m_clip).effets;
            const Effets neutre;
            e.incruster = false;
            e.masque = 0;
            e.masqueInverse = false;
            for (const char *n : {"tolerance", "douceur", "debordement", "masque_x", "masque_y", "masque_l", "masque_h",
                                  "masque_douceur"})
                e.cles.remove(QLatin1String(n));
            e.tolerance = neutre.tolerance;
            e.douceurFond = neutre.douceurFond;
            e.reflet = neutre.reflet;
            e.masqueX = neutre.masqueX;
            e.masqueY = neutre.masqueY;
            e.masqueL = neutre.masqueL;
            e.masqueH = neutre.masqueH;
            e.masqueDouceur = neutre.masqueDouceur;
            m_moteur->reglerEffets(m_clip, e);
        });
    }
    cMasque->addWidget(m_blocIncruste);

    auto *blocFondus = new QWidget(pageClip);
    auto *vfo = new QVBoxLayout(blocFondus);
    vfo->setContentsMargins(0, 0, 0, 0);
    vfo->addWidget(titreSection(tr("Ouverture"), blocFondus));
    m_ouverture = creerFondu(blocFondus, true);
    vfo->addWidget(titreSection(tr("Fermeture"), blocFondus));
    m_fermeture = creerFondu(blocFondus, false);
    cFondus->addWidget(blocFondus);
    auto *astuce = new QLabel(tr("Astuce : on peut aussi tirer les petites poignées rondes en haut des coins du "
                                 "clip, sur la ligne de temps."),
                              blocFondus);
    astuce->setObjectName("discret");
    astuce->setWordWrap(true);
    vfo->addWidget(astuce);
    vc->addWidget(m_remise);
    vc->addStretch();
    m_zone = defilement(pageClip, this);
    m_pages->addWidget(m_zone);

    m_attente = new QTimer(this);
    m_attente->setSingleShot(true);
    m_attente->setInterval(350);
    connect(m_attente, &QTimer::timeout, this, [this] { m_moteur->modifierTitre(m_clip, titreEnCours()); });
    connect(m_editeur, &EditeurTitre::titreModifie, this, [this] { m_attente->start(); });
    connect(m_editeurVisu, &EditeurVisualiseur::titreModifie, this, [this] { m_attente->start(); });
    connect(m_editeurParticules, &EditeurParticules::titreModifie, this, [this] { m_attente->start(); });

    // page 2 : une transition
    auto *pageTrans = new QWidget(this);
    auto *ft = new QFormLayout(pageTrans);
    ft->setContentsMargins(10, 8, 10, 10);
    ft->setVerticalSpacing(10);
    ft->addRow(titreSection(tr("Transition"), pageTrans));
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
    {
        auto *garder = new QPushButton(tr("Pour les nouvelles transitions aussi"), pageTrans);
        garder->setToolTip(tr("Les transitions posées ensuite auront cette durée (double-clic sur une transition de la "
                              "ligne de temps : taper sa durée)"));
        connect(garder, &QPushButton::clicked, this, [this] {
            QSettings().setValue("transitions/duree", m_dureeTransition->value());
            emit message(tr("Nouvelles transitions : %1 s.").arg(QLocale().toString(m_dureeTransition->value(), 'f', 2)));
        });
        ft->addRow(QString(), garder);
    }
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

    connect(m_moteur, &Moteur::imagePrete, this, [this] { // images clés : valeurs à la tête de lecture
        if (m_pages->currentIndex() != 1 || !m_clip || m_blocEffets->isHidden())
            return;
        const ClipPose c = m_moteur->clip(m_clip);
        if (!c.effets.cles.isEmpty())
            majCles(c);
    });
    noterTitres();
    connect(m_moteur, &Moteur::montageChange, this, &ProprietesClip::noterTitres);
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
    r.courbe = new QComboBox(bloc);
    r.courbe->addItem(tr("Linéaire (gain constant)"));
    r.courbe->addItem(tr("Puissance constante (doux)"));
    r.courbe->addItem(tr("Exponentiel"));
    r.courbe->addItem(tr("Fin douce"));
    r.courbe->setToolTip(tr("Linéaire : le volume baisse régulièrement. Puissance constante : plus naturel à l'oreille, "
                            "sans creux au milieu. Exponentiel : régulier en décibels, le son disparaît surtout à la fin.") + QLatin1Char(' ')
                         + tr("Fin douce : la descente part et arrive sans marche (5 secondes ou plus)."));
    f->addRow(tr("Durée"), r.duree);
    f->addRow(ouverture ? tr("Depuis") : tr("Vers"), r.genre);
    f->addRow(QString(), r.son);
    f->addRow(tr("Forme"), r.courbe);
    connect(r.courbe, &QComboBox::activated, this, [this, ouverture] { envoyerFondu(ouverture); });
    if (!ouverture) { // options de la fin douce
        auto nombre = [&](double maxi, double pas, const QString &suffixe, const QString &aide) {
            auto *s = new QDoubleSpinBox(bloc);
            s->setRange(0, maxi);
            s->setDecimals(1);
            s->setSingleStep(pas);
            s->setSuffix(suffixe);
            s->setSpecialValueText(tr("non"));
            s->setToolTip(aide);
            connect(s, &QDoubleSpinBox::valueChanged, this, [this] { envoyerFondu(false); });
            return s;
        };
        r.sansVoix = nombre(600, 0.5, tr(" s"), tr("La voix est enlevée par l'IA sur les dernières secondes du clip : seule la musique finit. "
                                                    "Le reste du clip garde sa voix."));
        r.relance = nombre(12, 0.5, tr(" dB"), tr("Quand la voix et la rythmique s'arrêtent ensemble, le son tombe d'un coup : ce réglage le remonte."));
        r.relanceA = nombre(600, 0.1, tr(" s"), tr("Moment de la chute, en secondes avant la fin du clip."));
        auto *ici = new QPushButton(tr("Ici"), bloc);
        ici->setToolTip(tr("Prendre la place de la tête de lecture."));
        connect(ici, &QPushButton::clicked, this, [this] {
            const int avant = m_moteur->clip(m_clip).fin() - m_moteur->position();
            if (avant > 0 && avant <= m_moteur->clip(m_clip).duree())
                m_fermeture.relanceA->setValue(avant / m_moteur->ips());
            else
                emit message(tr("Placez d'abord la tête de lecture dans ce clip, à l'endroit où le son tombe."));
        });
        r.ligneRelanceA = new QWidget(bloc);
        auto *l = new QHBoxLayout(r.ligneRelanceA);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(r.relanceA, 1);
        l->addWidget(ici);
        r.resonance = new QSpinBox(bloc);
        r.resonance->setRange(0, 100);
        r.resonance->setSingleStep(10);
        r.resonance->setSuffix(tr(" %"));
        r.resonance->setSpecialValueText(tr("non"));
        r.resonance->setToolTip(tr("Un léger écho monte sur la fin et s'éteint après elle. 50 % reste naturel. Avec un silence final, il a la place de finir."));
        connect(r.resonance, &QSpinBox::valueChanged, this, [this] { envoyerFondu(false); });
        r.silence = nombre(10, 0.5, tr(" s"), tr("Du noir sans son après ce clip, s'il termine le montage. Aucun clip à ajouter."));
        f->addRow(tr("Sans la voix à la fin"), r.sansVoix);
        f->addRow(tr("Compenser une chute"), r.relance);
        f->addRow(tr("Chute avant la fin"), r.ligneRelanceA);
        f->addRow(tr("Résonance"), r.resonance);
        f->addRow(tr("Silence final"), r.silence);
    }
    parent->layout()->addWidget(bloc);
    connect(r.duree, &QDoubleSpinBox::valueChanged, this, [this, ouverture] { envoyerFondu(ouverture); });
    connect(r.genre, &QComboBox::activated, this, [this, ouverture] { envoyerFondu(ouverture); });
    connect(r.son, &QCheckBox::toggled, this, [this, ouverture] { envoyerFondu(ouverture); });
    return r;
}

void ProprietesClip::envoyerEffets()
{
    if (m_maj || !m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets; // garde ce qui n'est pas dans ces cases (textes enlevés)
    const int k = imageCle();
    for (const auto &c : m_casesEffets) {
        if (!c.nom.isEmpty() && e.aDesCles(c.nom)) { // réglage animé : la valeur devient une image clé ici
            if (std::abs(e.a(c.nom, k) - c.s->value()) > 1e-6) {
                Cle cle = e.cles[c.nom].value(k, Cle{});
                if (!e.cles[c.nom].contains(k)) // forme de la clé d'avant, sinon douce
                    if (auto it = e.cles[c.nom].lowerBound(k); it != e.cles[c.nom].begin())
                        cle.forme = std::prev(it)->forme;
                cle.valeur = c.s->value();
                e.cles[c.nom].insert(k, cle);
            }
        } else {
            e.*c.champ = c.s->value();
        }
    }
    e.anime = m_anime->isChecked();
    e.miroir = (m_miroirH->isChecked() ? 1 : 0) | (m_miroirV->isChecked() ? 2 : 0);
    e.detourer = m_detourer->isChecked();
    e.cadrage = m_cadrage->currentData().toString();
    m_moteur->reglerEffets(m_clip, e);
}

void ProprietesClip::envoyerEtalonnage()
{
    if (m_maj || !m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    e.ombres = m_roues[0]->roue();
    e.moyens = m_roues[1]->roue();
    e.lumieres = m_roues[2]->roue();
    for (int k = 0; k < 4; ++k) {
        e.courbes[k] = m_courbe->courbe(k);
        // une droite de (0,0) à (1,1) sans autre point : rien à faire
        if (e.courbes[k].size() == 2 && e.courbes[k][0] == std::pair{0.0, 0.0} && e.courbes[k][1] == std::pair{1.0, 1.0})
            e.courbes[k].clear();
    }
    e.forceLut = m_forceLut->value();
    m_moteur->reglerEffets(m_clip, e);
}

void ProprietesClip::envoyerIncruste()
{
    if (m_maj || !m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    e.incruster = m_incruster->isChecked();
    e.couleurFond = int(m_couleurFond->property("couleur").value<QColor>().rgb() & 0xFFFFFF);
    e.masque = m_masque->currentIndex();
    e.masqueInverse = m_masqueInverse->isChecked();
    m_moteur->reglerEffets(m_clip, e);
}

void ProprietesClip::trouverCouleurFond()
{
    if (!m_clip)
        return;
    // image du fichier, sans les effets (la couleur du fond est celle filmée)
    const QImage im = m_moteur->imageDuClip(m_clip, m_moteur->position(), QSize(320, 180))
                          .convertToFormat(QImage::Format_RGBA8888);
    if (im.isNull())
        return;
    const uint32_t c = image::couleurDuFond(im.constBits(), im.width(), im.height());
    peindreCouleur(m_couleurFond, QColor(QRgb(0xFF000000u | c)));
}

void ProprietesClip::balanceAuto()
{
    if (!m_clip)
        return;
    const QImage im = m_moteur->imageDuClip(m_clip, m_moteur->position(), QSize(192, 108));
    if (im.isNull())
        return;
    // moyenne des tons moyens (ni noirs ni blancs brûlés) : elle doit devenir grise
    double s[3] = {0, 0, 0};
    int n = 0;
    for (int y = 0; y < im.height(); ++y)
        for (int x = 0; x < im.width(); ++x) {
            const QRgb p = im.pixel(x, y);
            const int lu = (77 * qRed(p) + 150 * qGreen(p) + 29 * qBlue(p)) >> 8;
            if (lu < 30 || lu > 235)
                continue;
            s[0] += qRed(p);
            s[1] += qGreen(p);
            s[2] += qBlue(p);
            ++n;
        }
    if (n < 50 || s[0] <= 0 || s[2] <= 0 || s[1] <= 0)
        return;
    // température : rouge × (1 + 0,18 t) = bleu × (1 − 0,18 t) ; teinte : vert × (1 − 0,18 v) = moyenne rouge / bleu
    const double t = std::clamp((s[2] - s[0]) / (0.18 * (s[0] + s[2])), -1.0, 1.0);
    const double rb = (s[0] * (1 + 0.18 * t) + s[2] * (1 - 0.18 * t)) / 2;
    const double v = std::clamp((1 - rb / s[1]) / 0.18, -1.0, 1.0);
    for (const auto &c : m_casesEffets) {
        if (c.champ == &Effets::temperature)
            c.s->setValue(std::round(t * 100));
        else if (c.champ == &Effets::teinte)
            c.s->setValue(std::round(v * 100));
    }
}

int ProprietesClip::imageCle() const
{
    const ClipPose c = m_moteur->clip(m_clip);
    return c.entree + std::clamp(m_moteur->position() - c.debut, 0, std::max(0, c.duree() - 1));
}

void ProprietesClip::majCles(const ClipPose &c)
{
    const bool avant = m_maj;
    m_maj = true;
    const int k = imageCle();
    bool ici = false, aucune = true;
    for (const auto &ce : m_casesEffets) {
        ce.s->setValue(ce.nom.isEmpty() ? c.effets.*ce.champ : c.effets.a(ce.nom, k));
        if (!ce.cle)
            continue;
        const bool anime = c.effets.aDesCles(ce.nom);
        const bool cle = anime && c.effets.cles.value(ce.nom).contains(k);
        ce.cle->setChecked(cle);
        ce.cle->setText(cle ? QStringLiteral("◆") : QStringLiteral("◇"));
        ce.cle->setStyleSheet(anime ? QStringLiteral("color: #ffb020; font-weight: bold;") : QString()); // réglage animé
        if (cle && !ici) {
            m_formeCle->setCurrentIndex(c.effets.cles.value(ce.nom).value(k).forme);
            ici = true;
        }
        aucune = aucune && !anime;
    }
    if (!ici) // forme de la clé d'un effet ajouté sous la tête de lecture
        for (auto it = c.effets.cles.cbegin(); it != c.effets.cles.cend() && !ici; ++it)
            if (it.key().startsWith(QLatin1String("pile.")) && it->contains(k)) {
                m_formeCle->setCurrentIndex(it->value(k).forme);
                ici = true;
            }
    m_formeCle->setEnabled(ici);
    m_ligneCles->setVisible(!aucune || m_pile->aDesCles());
    m_pile->majPosition();
    m_maj = avant;
}

void ProprietesClip::basculerCle(const CaseEffet &ce)
{
    if (!m_clip)
        return;
    Effets e = m_moteur->clip(m_clip).effets;
    const int k = imageCle();
    Cles &l = e.cles[ce.nom];
    if (l.contains(k)) {
        const double v = e.a(ce.nom, k);
        l.remove(k);
        if (l.isEmpty()) { // plus d'images clés : la valeur d'ici devient fixe
            e.cles.remove(ce.nom);
            e.*ce.champ = v;
        }
    } else {
        Cle cle;
        cle.valeur = ce.s->value();
        if (auto it = l.lowerBound(k); it != l.begin())
            cle.forme = std::prev(it)->forme;
        l.insert(k, cle);
        if (ce.nom == QLatin1String("zoom") || ce.nom == QLatin1String("x") || ce.nom == QLatin1String("y"))
            e.anime = false; // les images clés remplacent le mouvement Ken Burns
    }
    m_moteur->reglerEffets(m_clip, e);
}

void ProprietesClip::allerCle(bool suivante)
{
    if (!m_clip)
        return;
    const ClipPose c = m_moteur->clip(m_clip);
    const int k = imageCle();
    int but = suivante ? INT_MAX : INT_MIN;
    auto voir = [&](int image) {
        if (image < c.entree || image > c.sortie)
            return;
        if (suivante && image > k)
            but = std::min(but, image);
        if (!suivante && image < k)
            but = std::max(but, image);
    };
    for (const Cles &l : c.effets.cles)
        for (auto it = l.cbegin(); it != l.cend(); ++it)
            voir(it.key());
    for (auto it = c.pointsVolume.cbegin(); it != c.pointsVolume.cend(); ++it) // points de volume aussi
        voir(it.key());
    if (but != INT_MAX && but != INT_MIN)
        m_moteur->allerA(c.debut + but - c.entree);
}

void ProprietesClip::envoyerVitesse()
{
    if (m_maj || !m_clip)
        return;
    m_moteur->reglerVitesse(m_clip, m_vitesse->value() / 100.0, m_inverse->isChecked());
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
    f.courbe = r.courbe->currentIndex();
    const Fondu avant = ouverture ? m_moteur->clip(m_clip).ouverture : m_moteur->clip(m_clip).fermeture;
    if (!ouverture) { // gardés avec une autre forme : retrouvés si on revient à la fin douce
        const double ips = m_moteur->ips();
        f.sansVoix = int(std::lround(r.sansVoix->value() * ips));
        f.relance = r.relance->value();
        f.relanceA = int(std::lround(r.relanceA->value() * ips));
        f.resonance = r.resonance->value();
        f.silence = int(std::lround(r.silence->value() * ips));
    }
    const int id = m_clip;
    m_moteur->reglerFondu(id, ouverture, f);
    if (f.courbe == Fondu::DOUCE && f.sansVoix > 0 && (avant.sansVoix == 0 || avant.courbe != Fondu::DOUCE))
        emit finSansVoixDemandee(id);
}

void ProprietesClip::vider()
{
    m_clip = m_transition = 0;
    m_pile->montrer(0);
    m_infos->setText(tr("Choisissez un média, un clip ou une transition pour voir ses réglages."));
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

// Retient les titres, visualiseurs et particules qui viennent d'arriver sur la ligne de temps
void ProprietesClip::noterTitres()
{
    QSet<int> la;
    for (const ClipPose &c : m_moteur->clips())
        if (c.estTitre || !c.motion.vide())
            la.insert(c.id);
    m_titresNouveaux = (m_titresNouveaux + (la - m_titresConnus)) & la;
    m_titresConnus = la;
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
        m_moteur->modifierTitre(m_clip, titreEnCours());
    }
    m_clip = id;
    m_transition = 0;
    const ClipPose c = m_moteur->clip(id);
    if (m_titresNouveaux.remove(id))        // titre ajouté : on règle d'abord ce qu'il est, pas ses fondus
        m_ouverte = !c.motion.vide() ? QStringLiteral("titre_motion") : c.titre.estVisualiseur() ? QStringLiteral("visualiseur") : c.titre.estParticules() ? QStringLiteral("particules") : QStringLiteral("titre");
    m_editeur->montrer(c.titre);
    QVector<QPair<int, QString>> pistes;
    for (const PisteInfo &p : m_moteur->pistes())
        if (!p.video)
            pistes << qMakePair(p.id, p.nom);
    m_editeurVisu->setPistes(pistes);
    m_editeurVisu->montrer(c.titre);
    m_editeurParticules->montrer(c.titre);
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
    m_blocTitre->setVisible(c.estTitre && !c.titre.estVisualiseur() && !c.titre.estParticules());
    m_blocClipMotion->setVisible(!c.motion.vide());
    m_blocMotion->setVisible(c.motion.vide() && !c.estTitre && !c.estSon && !projets_motion::source(c.chemin).isEmpty());
    m_blocVisu->setVisible(c.estTitre && c.titre.estVisualiseur());
    m_blocParticules->setVisible(c.estTitre && c.titre.estParticules());
    m_blocVolume->setVisible(c.estSon);
    m_debruitage->setCurrentIndex(std::clamp(c.debruitage, 0, 3));
    {
        const auto sons = c.estSon && !c.fusionne() ? pistesson::de(c.chemin) : QVector<pistesson::Piste>();
        m_lignePisteSon->setVisible(sons.size() > 1);
        m_pisteSon->clear();
        for (int k = 0; k < sons.size(); ++k)
            m_pisteSon->addItem(QStringLiteral("%1. %2").arg(k + 1).arg(pistesson::nom(sons[k])));
        m_pisteSon->setCurrentIndex(c.pisteSon);
    }
    m_blocVitesse->setVisible(!c.estTitre && !c.estImage && !c.fusionne() && c.figee < 0);
    for (QWidget *b : {m_blocEffets, m_blocPlace, m_blocCouleurs, m_blocDetourage, static_cast<QWidget *>(m_remise)})
        b->setVisible(!c.estSon && !c.estTitre);
    m_ligneCles->hide();                     // montrée par majCles s'il y a des images clés
    m_blocEtalonnage->setVisible(!c.estSon && !c.estTitre);
    m_blocPile->setVisible(!c.estTitre); // son : effets du son (écho, salle…)
    m_pile->montrer(c.estTitre ? 0 : c.id); // jamais le clip choisi avant (un effet ajouté irait sur lui)
    m_blocIncruste->setVisible(!c.estSon && !c.estTitre);
    if (!c.estSon && !c.estTitre) {
        m_roues[0]->montrer(c.effets.ombres);
        m_roues[1]->montrer(c.effets.moyens);
        m_roues[2]->montrer(c.effets.lumieres);
        m_courbe->montrer(c.effets.courbes);
        m_nomLut->setText(c.effets.lut.isEmpty() ? tr("aucune") : QFileInfo(c.effets.lut).fileName());
        m_nomLut->setToolTip(c.effets.lut);
        m_retirerLut->setEnabled(!c.effets.lut.isEmpty());
        m_forceLut->setValue(int(std::lround(c.effets.forceLut)));
        m_forceLut->setEnabled(!c.effets.lut.isEmpty());
    }
    if (!c.estSon && !c.estTitre) {
        majCles(c);
        m_anime->setChecked(c.effets.anime);
        m_miroirH->setChecked(c.effets.miroir & 1);
        m_miroirV->setChecked(c.effets.miroir & 2);
        m_blocFin->setVisible(c.effets.anime);
        m_detourer->setChecked(c.effets.detourer);
        m_detourer->setEnabled(!c.fusionne()); // à régler sur les clips d'origine
        m_cadrage->setEnabled(!c.fusionne());
        m_incruster->setChecked(c.effets.incruster);
        m_reglagesFond->setVisible(c.effets.incruster);
        peindreCouleur(m_couleurFond, QColor(QRgb(0xFF000000u | uint32_t(c.effets.couleurFond))));
        m_masque->setCurrentIndex(std::clamp(c.effets.masque, 0, 2));
        m_fusion->setCurrentIndex(std::clamp(c.effets.fusion, 0, int(m_fusion->count()) - 1));
        m_masqueInverse->setChecked(c.effets.masqueInverse);
        m_reglagesMasque->setVisible(c.effets.masque > 0);
        m_cadrage->setCurrentIndex(std::max(0, m_cadrage->findData(c.effets.cadrage)));
        m_noteDetourage->setVisible(c.effets.detourer && !detourage::pret(c.chemin));
        m_noteDetourage->setText(tr("Calcul du détourage en arrière-plan (avancement en bas de la fenêtre) ; la "
                                    "découpe apparaît quand il est fini."));
    }
    if (!m_blocVitesse->isHidden()) {
        m_vitesse->setValue(c.vitesse * 100);
        m_inverse->setChecked(c.inverse);
        QStringList notes;
        notes << tr("Ralenti : le clip dure plus longtemps (jusqu'au clip suivant de la piste, rogner celui-ci pour "
                    "faire de la place).");
        if (std::abs(c.vitesse - 1) > 1e-6)
            notes << tr("Le son ralenti devient plus grave, accéléré plus aigu.");
        if (m_moteur->lies(c.id).size() > 1)
            notes << tr("L'image et le son liés changent ensemble.");
        m_noteVitesse->setText(notes.join(QLatin1Char(' ')));
    }
    if (c.estSon) {
        const double db = c.pointsVolume.isEmpty() ? c.volumeDb : c.pointsVolume.first();
        m_volume->setValue(db);
        m_curseurVolume->setValue(int(std::lround(db * 10)));
        m_noteVolume->setText(c.pointsVolume.isEmpty()
                                  ? tr("Sur la ligne de temps : glisser la ligne jaune du clip ; Ctrl + clic dessus "
                                       "pour ajouter un point (volume qui change dans le temps).")
                                  : tr("Le volume suit %n point(s) posé(s) sur la ligne de temps : ce réglage les "
                                       "monte ou les baisse tous ensemble (valeur du premier point).",
                                       nullptr, int(c.pointsVolume.size())));
    }
    if (c.estTitre && !m_attente->isActive() && !(titreEnCours() == c.titre)) { // Annuler / Rétablir
        m_editeur->montrer(c.titre);
        m_editeurVisu->montrer(c.titre);
        m_editeurParticules->montrer(c.titre);
    }
    for (bool ouverture : {true, false}) {
        const ReglageFondu &r = ouverture ? m_ouverture : m_fermeture;
        const Fondu &f = ouverture ? c.ouverture : c.fermeture;
        r.duree->setMaximum(c.duree() / ips);
        r.duree->setValue(f.duree / ips);
        r.genre->setCurrentIndex(std::max(0, r.genre->findData(f.genre)));
        r.son->setChecked(f.son);
        r.courbe->setCurrentIndex(std::clamp(f.courbe, 0, 3));
        // son : ni couleur ni « le son suit » (c'est déjà le son), mais la forme du fondu
        r.forme->setRowVisible(r.genre, !c.estSon);
        r.forme->setRowVisible(r.son, !c.estSon);
        r.forme->setRowVisible(r.courbe, c.estSon);
        if (!ouverture) {
            const bool douce = c.estSon && f.courbe == Fondu::DOUCE && f.duree > 0;
            r.sansVoix->setMaximum(c.duree() / ips);
            r.relanceA->setMaximum(c.duree() / ips);
            r.sansVoix->setValue(f.sansVoix / ips);
            r.relance->setValue(f.relance);
            r.relanceA->setValue(f.relanceA / ips);
            r.resonance->setValue(f.resonance);
            r.silence->setValue(f.silence / ips);
            r.forme->setRowVisible(r.sansVoix, douce && !c.fusionne());
            r.forme->setRowVisible(r.relance, douce);
            r.forme->setRowVisible(r.ligneRelanceA, douce && f.relance > 0);
            r.forme->setRowVisible(r.resonance, douce);
            r.forme->setRowVisible(r.silence, douce);
        }
    }
    // résumés et points de couleur des cartes
    {
        const Effets &e = c.effets;
        const Effets neutre;
        auto cle = [&e](std::initializer_list<double Effets::*> l) {      // réglage changé ou animé
            const Effets n;
            for (double Effets::*p : l) {
                if (std::abs(e.*p - n.*p) > 1e-6)
                    return true;
                for (const auto &[nom, champ] : effetsAnimables())
                    if (champ == p && e.aDesCles(nom))
                        return true;
            }
            return false;
        };
        QStringList ajoutes;
        for (const EffetAjoute &a : e.pile)
            ajoutes << nomEffet(a.id);
        const bool simples = cle({&Effets::debruit, &Effets::flou, &Effets::nettete, &Effets::vignette, &Effets::grain, &Effets::glitch});
        auto regler = [this](const char *id, bool modifiee, const QString &resume = QString()) {
            for (CarteProp *k : std::as_const(m_cartes))
                if (k->id == QLatin1String(id)) {
                    k->setModifiee(modifiee);
                    if (!resume.isEmpty())
                        k->setResume(resume);
                }
        };
        regler("place", cle({&Effets::zoom, &Effets::x, &Effets::y, &Effets::rotation, &Effets::opacite, &Effets::gauche, &Effets::droite, &Effets::haut, &Effets::bas})
                            || e.anime || e.miroir || e.fusion || !e.cadrage.isEmpty());
        regler("couleurs", cle({&Effets::luminosite, &Effets::contraste, &Effets::saturation, &Effets::temperature, &Effets::teinte}));
        bool courbes = false;
        for (const auto &k : e.courbes)
            courbes = courbes || !k.empty();
        regler("etalonnage", courbes || !e.lut.isEmpty() || !(e.ombres == neutre.ombres) || !(e.moyens == neutre.moyens) || !(e.lumieres == neutre.lumieres));
        regler("effets", simples || !ajoutes.isEmpty(),
               !ajoutes.isEmpty() ? ajoutes.join(QStringLiteral(", ")) : simples ? tr("Flou, netteté, vignette, grain") : tr("Aucun effet"));
        regler("masque", e.incruster || e.masque > 0 || e.detourer);
        regler("volume", std::abs(c.volumeDb) > 1e-6 || !c.pointsVolume.isEmpty() || c.debruitage > 0);
        regler("vitesse", std::abs(c.vitesse - 1) > 1e-6 || c.inverse);
        regler("fondus", c.ouverture.duree > 0 || c.fermeture.duree > 0);
        if (c.id == m_clipCartes && ajoutes.size() > m_nbAjoutes) {        // un effet vient d'être ajouté : sa carte s'ouvre
            m_ouverte = QStringLiteral("effets");
            QSettings().setValue("proprietes/carte", m_ouverte);
        }
        m_clipCartes = c.id;
        m_nbAjoutes = int(ajoutes.size());
    }
    appliquerCartes();
    m_maj = false;
}

void ProprietesClip::montrerTransition(int id)
{
    if (!id)
        return;
    if (m_attente->isActive()) {
        m_attente->stop();
        m_moteur->modifierTitre(m_clip, titreEnCours());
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
    // image : les transitions ; son : gain constant ou puissance constante
    if (m_genreTransition->property("son").toBool() != t->son) {
        m_genreTransition->clear();
        if (t->son)
            for (const auto &g : transitions::genresSon())
                m_genreTransition->addItem(g.nom, g.cle);
        else
            for (const auto &g : transitions::genres())
                m_genreTransition->addItem(QIcon(QPixmap::fromImage(transitions::apercu(g.cle, QSize(32, 18)))), g.nom,
                                           g.cle);
        m_genreTransition->setProperty("son", t->son);
    }
    m_genreTransition->setCurrentIndex(std::max(0, m_genreTransition->findData(t->genre)));
    m_genreTransition->setEnabled(true);
    m_dureeTransition->setValue(t->duree / ips);
    QStringList notes;
    if (t->son)
        notes << (t->lien ? tr("Fondu croisé du son (il suit la transition de l'image).") : tr("Fondu croisé du son."));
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

// Cartes montrées selon le clip (une carte dont tout le contenu est caché disparaît), une seule ouverte ;
// « Chercher un réglage… » : seulement celles qui contiennent ces lettres, toutes ouvertes.
void ProprietesClip::appliquerCartes()
{
    auto simple = [](const QString &x) {     // sans accents ni majuscules
        QString r;
        for (const QChar c : x.normalized(QString::NormalizationForm_D))
            if (c.category() != QChar::Mark_NonSpacing)
                r += c.toLower();
        return r;
    };
    const QString q = simple(m_filtre.trimmed());
    QVector<CarteProp *> l;
    for (CarteProp *k : std::as_const(m_cartes)) {
        bool utile = false;
        for (int i = 0; i < k->pile()->count(); ++i)
            if (QWidget *w = k->pile()->itemAt(i)->widget())
                utile = utile || !w->isHidden();
        QString t = k->titre();
        if (utile && !q.isEmpty())
            for (int i = 0; i < k->pile()->count(); ++i)
                if (QWidget *w = k->pile()->itemAt(i)->widget(); w && !w->isHidden())
                    for (QWidget *x : w->findChildren<QWidget *>())
                        if (auto *e = qobject_cast<QLabel *>(x))
                            t += QLatin1Char(' ') + e->text();
                        else if (auto *b = qobject_cast<QAbstractButton *>(x))
                            t += QLatin1Char(' ') + b->text();
        utile = utile && (q.isEmpty() || simple(t).contains(q));
        k->setVisible(utile);
        if (utile)
            l << k;
    }
    // la carte ouverte n'existe pas pour ce clip (un son, un titre) : la première, sans oublier le choix
    const bool presente = m_ouverte.isEmpty() || std::any_of(l.cbegin(), l.cend(), [this](CarteProp *k) { return k->id == m_ouverte; });
    CarteProp *premiere = l.isEmpty() ? nullptr : l.first();
    for (CarteProp *k : std::as_const(l))
        if (k->id == QLatin1String("volume"))       // un son : son volume d'abord
            premiere = k;
    for (CarteProp *k : std::as_const(l))
        k->ouvrir(!q.isEmpty() || (presente ? k->id == m_ouverte : k == premiere));
}

void ProprietesClip::montrerCarte(CarteProp *k)
{
    QTimer::singleShot(0, k, [this, k] {
        const int y = k->mapTo(m_zone->widget(), QPoint(0, 0)).y();
        QScrollBar *b = m_zone->verticalScrollBar();
        if (y < b->value() || k->height() > m_zone->viewport()->height())
            b->setValue(y);
        else
            m_zone->ensureWidgetVisible(k, 0, 0);
    });
}

Titre ProprietesClip::titreEnCours() const
{
    const Titre t = m_moteur->clip(m_clip).titre;
    return t.estVisualiseur() ? m_editeurVisu->titre() : t.estParticules() ? m_editeurParticules->titre() : m_editeur->titre();
}
