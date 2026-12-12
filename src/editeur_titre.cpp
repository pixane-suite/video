#include "editeur_titre.h"

#include "champs_modele.h"
#include "dialogue_bandeau.h"
#include "dialogue_modeles.h"
#include "modeles_titres.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

EditeurTitre::EditeurTitre(QWidget *parent)
    : QWidget(parent)
{
    m_modele = new QComboBox(this);
    for (const auto &m : titres::modeles())
        m_modele->addItem(m.nom, m.cle);

    const int ligne = fontMetrics().lineSpacing();
    m_texte = new QPlainTextEdit(this);
    m_texte->setTabChangesFocus(true);
    m_texte->setFixedHeight(ligne * 4 + 14);
    m_sousTexte = new QPlainTextEdit(this);
    m_sousTexte->setTabChangesFocus(true);
    m_sousTexte->setFixedHeight(ligne * 2 + 14);
    m_etiquetteSous = new QLabel(tr("Sous-titre"), this);

    m_police = new QFontComboBox(this);
    m_taille = new QSpinBox(this);
    m_taille->setRange(10, 400);
    m_taille->setSuffix(QStringLiteral(" px"));
    m_gras = new QToolButton(this);
    m_gras->setText(QStringLiteral("G"));
    m_gras->setToolTip(tr("Gras"));
    QFont fg = m_gras->font();
    fg.setBold(true);
    m_gras->setFont(fg);
    m_gras->setCheckable(true);
    m_italique = new QToolButton(this);
    m_italique->setText(QStringLiteral("I"));
    m_italique->setToolTip(tr("Italique"));
    QFont fi = m_italique->font();
    fi.setItalic(true);
    m_italique->setFont(fi);
    m_italique->setCheckable(true);
    auto *ligneTaille = new QHBoxLayout;
    ligneTaille->addWidget(m_taille, 1);
    ligneTaille->addWidget(m_gras);
    ligneTaille->addWidget(m_italique);

    m_couleur = new QPushButton(this);
    m_contour = new QCheckBox(tr("Contour"), this);
    m_couleurContour = new QPushButton(this);
    m_epaisseur = new QSpinBox(this);
    m_epaisseur->setRange(1, 40);
    m_epaisseur->setSuffix(QStringLiteral(" px"));
    m_ligneContour = new QWidget(this);
    auto *ligneContour = new QHBoxLayout(m_ligneContour);
    ligneContour->setContentsMargins(0, 0, 0, 0);
    ligneContour->addWidget(m_contour);
    ligneContour->addWidget(m_couleurContour);
    ligneContour->addWidget(m_epaisseur);
    ligneContour->addStretch();
    m_ombre = new QCheckBox(tr("Ombre"), this);
    m_fond = new QCheckBox(tr("Fond"), this);
    m_couleurFond = new QPushButton(this);
    auto *ligneFond = new QHBoxLayout;
    // bandeau artiste et titre : année, logo, couleurs
    m_annee = new QLineEdit(this);
    m_annee->setMaxLength(20);
    m_ligneLogo = new QWidget(this);
    auto *ll = new QHBoxLayout(m_ligneLogo);
    ll->setContentsMargins(0, 0, 0, 0);
    auto *choisirLogo = new QPushButton(tr("Choisir…"), m_ligneLogo);
    choisirLogo->setToolTip(tr("PNG, SVG, JPEG, WebP, AI ou PDF. Quelle que soit sa taille, le logo est ramené dans sa "
                               "zone du bandeau, sans être déformé."));
    m_enleverLogo = new QPushButton(tr("Enlever"), m_ligneLogo);
    ll->addWidget(choisirLogo);
    ll->addWidget(m_enleverLogo);
    ll->addStretch();
    m_arrivee = new QComboBox(this);
    m_effet = new QComboBox(this);
    for (const auto &a : titres::arriveesLogo())
        m_arrivee->addItem(a.nom, a.cle);
    for (const auto &e : titres::effetsLogo())
        m_effet->addItem(e.nom, e.cle);
    m_arriveeTexte = new QComboBox(this);
    m_effetTexte = new QComboBox(this);
    for (const auto &a : titres::arriveesTexte())
        m_arriveeTexte->addItem(a.nom, a.cle);
    for (const auto &e : titres::effetsTexte())
        m_effetTexte->addItem(e.nom, e.cle);
    m_effetTexte->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_effetTexte->setMinimumContentsLength(6);
    m_couleurEffet = new QPushButton(this);
    m_ligneEffet = new QWidget(this);
    auto *le = new QHBoxLayout(m_ligneEffet);
    le->setContentsMargins(0, 0, 0, 0);
    le->addWidget(m_effetTexte, 1);
    le->addWidget(m_couleurEffet);
    m_couleurArtiste = new QPushButton(this);
    m_couleurBarre = new QPushButton(this);
    m_couleurClip2 = new QPushButton(this);
    m_styleClip = new QComboBox(this);
    m_partTitre = casePart(this);
    m_partArtiste = casePart(this);
    for (const auto &s : titres::stylesClip())
        m_styleClip->addItem(s.nom, s.cle);
    m_couleurTranche = new QPushButton(this);
    m_couleurLisere = new QPushButton(this);
    ligneFond->addWidget(m_ombre);
    ligneFond->addSpacing(12);
    ligneFond->addWidget(m_fond);
    ligneFond->addWidget(m_couleurFond);
    ligneFond->addStretch();
    for (auto *b : {m_couleur, m_couleurContour, m_couleurFond, m_couleurArtiste, m_couleurBarre, m_couleurTranche,
                    m_couleurLisere, m_couleurEffet, m_couleurClip2}) {
        b->setFixedSize(ligne * 2 + 12, ligne + 12);
        b->setToolTip(tr("Choisir la couleur"));
    }

    // position : grille de 3 × 3
    m_grillePositions = new QWidget(this);
    auto *grille = new QGridLayout(m_grillePositions);
    grille->setContentsMargins(0, 0, 0, 0);
    grille->setSpacing(3);
    m_grillePositions->setStyleSheet(QStringLiteral(
        "QToolButton { border: 1px solid palette(mid); border-radius: 4px; background: transparent; }"
        "QToolButton:hover { border-color: palette(highlight); }"
        "QToolButton:checked { background: palette(highlight); border-color: palette(highlight); }"));
    const QString nomsPositions[9] = {tr("En haut à gauche"), tr("En haut"),   tr("En haut à droite"),
                                      tr("À gauche"),        tr("Au centre"), tr("À droite"),
                                      tr("En bas à gauche"), tr("En bas"),    tr("En bas à droite")};
    for (int i = 0; i < 9; ++i) {
        auto *b = new QToolButton(m_grillePositions);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setFixedSize(ligne + 10, ligne + 4);
        b->setToolTip(nomsPositions[i]);
        grille->addWidget(b, i / 3, i % 3);
        m_positions[i] = b;
        connect(b, &QToolButton::clicked, this, &EditeurTitre::lire);
    }

    m_entree = new QComboBox(this);
    m_sortie = new QComboBox(this);
    for (const auto &a : titres::animations()) {
        m_entree->addItem(a.nom, a.cle);
        m_sortie->addItem(a.nom, a.cle);
    }
    m_vitesse = new QSpinBox(this);
    m_vitesse->setRange(10, 1000);
    m_etiquetteVitesse = new QLabel(tr("Vitesse"), this);
    // karaoké (sous-titres) : mots colorés au moment où ils sont dits
    m_ligneKaraoke = new QWidget(this);
    auto *lk = new QHBoxLayout(m_ligneKaraoke);
    lk->setContentsMargins(0, 0, 0, 0);
    m_karaoke = new QCheckBox(tr("Karaoké"), m_ligneKaraoke);
    m_karaoke->setToolTip(tr("Les mots se colorent l'un après l'autre au moment où ils sont dits (temps donnés par "
                             "les sous-titres automatiques ; sinon, répartis sur la durée du sous-titre)"));
    m_couleurChantee = new QPushButton(m_ligneKaraoke);
    m_couleurChantee->setFixedSize(ligne * 2 + 12, ligne + 12);
    m_couleurChantee->setToolTip(tr("Couleur des mots déjà dits"));
    lk->addWidget(m_karaoke);
    lk->addWidget(m_couleurChantee);
    lk->addStretch();

    // listes déroulantes étroites : le panneau PROPRIÉTÉS peut être étroit
    for (QComboBox *c : {static_cast<QComboBox *>(m_modele), static_cast<QComboBox *>(m_police), m_entree, m_sortie, m_arrivee, m_effet, m_arriveeTexte, m_effetTexte, m_styleClip}) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(8);
    }
    for (QWidget *w : {m_ligneLogo, m_ligneContour})
        w->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto *f = m_formulaire = new QFormLayout(this);
    m_etiquetteTexte = new QLabel(tr("Texte"), this);
    f->setContentsMargins(0, 0, 0, 0);
    f->setVerticalSpacing(8);
    f->addRow(tr("Modèle"), m_modele);
    f->addRow(tr("Style"), m_styleClip);
    m_champs = new ChampsModele(this);
    f->addRow(m_champs);
    f->addRow(m_etiquetteTexte, m_texte);
    f->addRow(m_etiquetteSous, m_sousTexte);
    f->addRow(tr("Année"), m_annee);
    f->addRow(tr("Logo"), m_ligneLogo);
    f->addRow(tr("Arrivée du logo"), m_arrivee);
    f->addRow(tr("Effet du logo"), m_effet);
    f->addRow(tr("Police"), m_police);
    f->addRow(tr("Taille"), ligneTaille);
    f->addRow(tr("Taille du titre et de l'année"), m_partTitre);
    f->addRow(tr("Taille de l'artiste"), m_partArtiste);
    f->addRow(tr("Couleur"), m_couleur);
    f->addRow(tr("Couleur de l'artiste"), m_couleurArtiste);
    f->addRow(tr("Couleur des barres"), m_couleurBarre);
    f->addRow(tr("Deuxième couleur"), m_couleurClip2);
    f->addRow(tr("Épaisseur du logo"), m_couleurTranche);
    f->addRow(tr("Contour du logo"), m_couleurLisere);
    f->addRow(QString(), m_ligneContour);
    f->addRow(QString(), ligneFond);
    f->addRow(tr("Position"), m_grillePositions);
    f->addRow(tr("Entrée"), m_entree);
    f->addRow(tr("Sortie"), m_sortie);
    f->addRow(tr("Arrivée du texte"), m_arriveeTexte);
    f->addRow(tr("Effet du texte"), m_ligneEffet);
    m_galerie = new QPushButton(tr("Voir les arrivées et les effets…"), this);
    m_galerie->setToolTip(tr("Essayer les arrivées et les effets avec un aperçu animé, avant de les garder"));
    f->addRow(QString(), m_galerie);
    connect(m_galerie, &QPushButton::clicked, this, [this] {
        DialogueModeles d(QString(), QSize(1920, 1080), 25, window());
        d.modifier(m_titre);
        if (d.exec() != QDialog::Accepted)
            return;
        m_titre = d.titre();
        majChamps();
        emit titreModifie(m_titre);
    });
    f->addRow(m_etiquetteVitesse, m_vitesse);
    f->addRow(QString(), m_ligneKaraoke);

    connect(m_champs, &ChampsModele::modifie, this, [this] {
        m_titre = m_champs->titre();
        majChamps();
        emit titreModifie(m_titre);
    });
    connect(m_modele, &QComboBox::activated, this, [this] {
        if (m_modele->currentData().toString() == QLatin1String("modele"))
            return; // le modèle de titre déjà là
        // nouveau modèle : ses réglages, mais on garde le texte tapé
        const Titre ancien = m_titre;
        m_titre = titres::parDefaut(m_modele->currentData().toString());
        if (!ancien.texte.isEmpty())
            m_titre.texte = ancien.texte;
        if (!ancien.sousTexte.isEmpty() && !m_titre.sousTexte.isEmpty())
            m_titre.sousTexte = ancien.sousTexte;
        majChamps();
        emit titreModifie(m_titre);
    });
    connect(m_texte, &QPlainTextEdit::textChanged, this, &EditeurTitre::lire);
    connect(m_sousTexte, &QPlainTextEdit::textChanged, this, &EditeurTitre::lire);
    connect(m_annee, &QLineEdit::textChanged, this, &EditeurTitre::lire);
    connect(choisirLogo, &QPushButton::clicked, this, [this] {
        const QByteArray o = logo::choisir(this);
        if (o.isEmpty())
            return;
        m_titre.logo = o;
        majChamps();
        emit titreModifie(m_titre);
    });
    connect(m_enleverLogo, &QPushButton::clicked, this, [this] {
        m_titre.logo.clear();
        majChamps();
        emit titreModifie(m_titre);
    });
    connect(m_couleurArtiste, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurArtiste, m_titre.couleurArtiste, false); });
    connect(m_couleurBarre, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurBarre, m_titre.couleurBarre, false); });
    connect(m_couleurClip2, &QPushButton::clicked, this, [this] { choisirCouleur(m_couleurClip2, m_titre.couleurClip2, false); });
    connect(m_styleClip, &QComboBox::activated, this, [this] {
        titres::reglerStyleClip(m_titre, m_styleClip->currentData().toString());
        majChamps();
        emit titreModifie(m_titre);
    });
    connect(m_couleurTranche, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurTranche, m_titre.couleurTranche, false); });
    connect(m_couleurLisere, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurLisere, m_titre.couleurLisere, true); });
    connect(m_police, &QFontComboBox::currentFontChanged, this, &EditeurTitre::lire);
    for (auto *q : {m_taille, m_partTitre, m_partArtiste})
        connect(q, &QSpinBox::valueChanged, this, &EditeurTitre::lire);
    connect(m_epaisseur, &QSpinBox::valueChanged, this, &EditeurTitre::lire);
    connect(m_vitesse, &QSpinBox::valueChanged, this, &EditeurTitre::lire);
    for (auto *c : {m_contour, m_ombre, m_fond, m_karaoke})
        connect(c, &QCheckBox::toggled, this, &EditeurTitre::lire);
    for (auto *b : {m_gras, m_italique})
        connect(b, &QToolButton::toggled, this, &EditeurTitre::lire);
    for (auto *c : {m_entree, m_sortie, m_arrivee, m_effet, m_arriveeTexte, m_effetTexte})
        connect(c, &QComboBox::activated, this, &EditeurTitre::lire);
    connect(m_couleur, &QPushButton::clicked, this, [this] { choisirCouleur(m_couleur, m_titre.couleur, false); });
    connect(m_couleurContour, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurContour, m_titre.couleurContour, true); });
    connect(m_couleurFond, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurFond, m_titre.couleurFond, true); });
    connect(m_couleurEffet, &QPushButton::clicked, this, [this] { choisirCouleur(m_couleurEffet, m_titre.couleurEffet, false); });
    connect(m_couleurChantee, &QPushButton::clicked, this,
            [this] { choisirCouleur(m_couleurChantee, m_titre.couleurChantee, false); });
}

void EditeurTitre::peindreBouton(QPushButton *bouton, const QColor &couleur)
{
    // pastille de la couleur (damier sous les couleurs transparentes)
    const QSize s = bouton->size() - QSize(12, 10);
    QPixmap pm(s * bouton->devicePixelRatioF());
    pm.setDevicePixelRatio(bouton->devicePixelRatioF());
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath forme;
    forme.addRoundedRect(QRectF(0.5, 0.5, s.width() - 1, s.height() - 1), 4, 4);
    p.setClipPath(forme);
    for (int y = 0; y < s.height(); y += 6)
        for (int x = 0; x < s.width(); x += 6)
            p.fillRect(x, y, 6, 6, ((x + y) / 6) % 2 ? QColor(200, 200, 200) : QColor(255, 255, 255));
    p.fillRect(QRectF(0, 0, s.width(), s.height()), couleur);
    p.setClipping(false);
    p.setPen(QColor(128, 128, 128));
    p.drawPath(forme);
    p.end();
    bouton->setIcon(QIcon(pm));
    bouton->setIconSize(s);
}

void EditeurTitre::choisirCouleur(QPushButton *bouton, QColor &couleur, bool transparence)
{
    const QColor c = QColorDialog::getColor(couleur, this, tr("Choisir la couleur"),
                                            transparence ? QColorDialog::ShowAlphaChannel
                                                         : QColorDialog::ColorDialogOptions());
    if (!c.isValid())
        return;
    couleur = c;
    peindreBouton(bouton, c);
    emit titreModifie(m_titre);
}

void EditeurTitre::montrer(const Titre &titre)
{
    m_titre = titre;
    majChamps();
}

void EditeurTitre::majChamps()
{
    m_maj = true;
    // modèle de titre : son nom dans la liste, et ses champs à lui
    const bool modele = m_titre.estModele();
    if (const int i = m_modele->findData(QStringLiteral("modele")); i >= 0)
        m_modele->removeItem(i);
    if (modele)
        m_modele->addItem(titres::nomTitre(m_titre), QStringLiteral("modele"));
    m_modele->setCurrentIndex(std::max(0, m_modele->findData(m_titre.modele)));
    m_champs->montrer(modele ? m_titre : Titre());
    m_formulaire->setRowVisible(m_champs, modele);
    m_formulaire->setRowVisible(m_galerie, !m_titre.estVisualiseur() && !titres::defile(m_titre) && !m_titre.karaoke);
    if (m_texte->toPlainText() != m_titre.texte)
        m_texte->setPlainText(m_titre.texte);
    if (m_sousTexte->toPlainText() != m_titre.sousTexte)
        m_sousTexte->setPlainText(m_titre.sousTexte);
    const bool clip = m_titre.estClip();
    const bool defilant = m_titre.modele == QLatin1String("defilant");
    const bool generique = m_titre.modele == QLatin1String("generique");
    const bool machine = m_titre.modele == QLatin1String("machine");
    m_texte->setVisible(!modele);
    m_etiquetteTexte->setVisible(!modele);
    m_sousTexte->setVisible(!generique && !defilant && !modele);
    m_etiquetteSous->setVisible(!generique && !defilant && !modele);
    // bandeau artiste et titre : ses champs à lui, sans ceux qui ne servent pas
    m_etiquetteTexte->setText(clip ? tr("Titre") : tr("Texte"));
    m_etiquetteSous->setText(clip ? tr("Artiste") : tr("Sous-titre"));
    if (m_annee->text() != m_titre.annee)
        m_annee->setText(m_titre.annee);
    for (QWidget *w : {static_cast<QWidget *>(m_annee), m_ligneLogo, static_cast<QWidget *>(m_arrivee), static_cast<QWidget *>(m_effet), static_cast<QWidget *>(m_couleurArtiste),
                       static_cast<QWidget *>(m_couleurBarre), static_cast<QWidget *>(m_couleurTranche),
                       static_cast<QWidget *>(m_couleurLisere)})
        m_formulaire->setRowVisible(w, clip);
    // nos styles de bandeau : deux couleurs, et leurs propres arrivées
    const bool aNous = clip && !m_titre.styleClip.isEmpty();
    for (QWidget *w : {static_cast<QWidget *>(m_arrivee), static_cast<QWidget *>(m_effet), static_cast<QWidget *>(m_couleurTranche),
                       static_cast<QWidget *>(m_couleurLisere)})
        m_formulaire->setRowVisible(w, clip && !aNous);
    m_formulaire->setRowVisible(m_styleClip, clip);
    m_formulaire->setRowVisible(m_partTitre, clip);
    m_formulaire->setRowVisible(m_partArtiste, clip);
    m_partTitre->setValue(m_titre.partTitre);
    m_partArtiste->setValue(m_titre.partArtiste);
    m_formulaire->setRowVisible(m_couleurClip2, aNous);
    m_styleClip->setCurrentIndex(std::max(0, m_styleClip->findData(m_titre.styleClip)));
    peindreBouton(m_couleurClip2, m_titre.couleurClip2);
    if (auto *e = qobject_cast<QLabel *>(m_formulaire->labelForField(m_couleurBarre)))
        e->setText(aNous ? tr("Première couleur") : tr("Couleur des barres"));
    for (QWidget *w : {m_ligneContour, static_cast<QWidget *>(m_entree), static_cast<QWidget *>(m_sortie)})
        m_formulaire->setRowVisible(w, !clip && !modele);
    m_formulaire->setRowVisible(m_grillePositions, !clip);
    m_formulaire->setRowVisible(m_arriveeTexte, clip && !aNous);
    m_formulaire->setRowVisible(m_ligneEffet, !aNous && !modele && !generique && !defilant && !m_titre.karaoke);
    m_couleurEffet->setEnabled(!m_titre.effetTexte.isEmpty());
    m_arriveeTexte->setCurrentIndex(std::max(0, m_arriveeTexte->findData(m_titre.arriveeTexte)));
    m_effetTexte->setCurrentIndex(std::max(0, m_effetTexte->findData(m_titre.effetTexte)));
    peindreBouton(m_couleurEffet, m_titre.couleurEffet);
    m_formulaire->setRowVisible(m_couleur, !modele);
    m_fond->setVisible(!clip && !modele);
    m_couleurFond->setVisible(!clip && !modele);
    m_taille->setSuffix(modele ? QStringLiteral(" %") : QStringLiteral(" px"));
    m_taille->setToolTip(modele ? tr("Taille de l'ensemble (100 % = taille du modèle)")
                                : tr("Hauteur des lettres pour une image de 1080 lignes (proportionnelle pour les autres)"));
    m_enleverLogo->setEnabled(!m_titre.logo.isEmpty());
    m_arrivee->setCurrentIndex(std::max(0, m_arrivee->findData(m_titre.arriveeLogo)));
    m_effet->setCurrentIndex(std::max(0, m_effet->findData(m_titre.effetLogo)));
    peindreBouton(m_couleurArtiste, m_titre.couleurArtiste);
    peindreBouton(m_couleurBarre, m_titre.couleurBarre);
    peindreBouton(m_couleurTranche, m_titre.couleurTranche);
    peindreBouton(m_couleurLisere, m_titre.couleurLisere);
    m_police->setCurrentFont(QFont(m_titre.police));
    m_taille->setValue(m_titre.taille);
    m_gras->setChecked(m_titre.gras);
    m_italique->setChecked(m_titre.italique);
    m_contour->setChecked(m_titre.contour);
    m_epaisseur->setValue(m_titre.epaisseurContour);
    m_ombre->setChecked(m_titre.ombre);
    m_fond->setChecked(m_titre.fond);
    m_positions[std::clamp(m_titre.position, 0, 8)]->setChecked(true);
    m_grillePositions->setEnabled(!generique);
    m_entree->setCurrentIndex(std::max(0, m_entree->findData(m_titre.entree)));
    m_sortie->setCurrentIndex(std::max(0, m_sortie->findData(m_titre.sortie)));
    m_vitesse->setValue(m_titre.vitesse);
    m_vitesse->setVisible(generique || machine || defilant);
    m_etiquetteVitesse->setVisible(generique || machine || defilant);
    m_vitesse->setSuffix(generique || defilant ? tr(" px/s") : tr(" (10 = 1 lettre/s)"));
    peindreBouton(m_couleur, m_titre.couleur);
    peindreBouton(m_couleurContour, m_titre.couleurContour);
    peindreBouton(m_couleurFond, m_titre.couleurFond);
    m_ligneKaraoke->setVisible(m_titre.modele == QLatin1String("legende"));
    m_karaoke->setChecked(m_titre.karaoke);
    peindreBouton(m_couleurChantee, m_titre.couleurChantee);
    m_maj = false;
}

QSpinBox *EditeurTitre::casePart(QWidget *parent)
{
    auto *q = new QSpinBox(parent);
    q->setRange(Titre::PART_MIN, Titre::PART_MAX);
    q->setSingleStep(5);
    q->setSuffix(QStringLiteral(" %"));
    q->setValue(100);
    q->setToolTip(tr("100 % : la taille prévue par le style. L'autre ligne garde la sienne ; un texte trop long est réduit pour tenir."));
    return q;
}

void EditeurTitre::lire()
{
    if (m_maj)
        return;
    if (!m_titre.estModele()) {
        m_titre.texte = m_texte->toPlainText();
        m_titre.sousTexte = m_sousTexte->toPlainText();
    }
    m_titre.annee = m_annee->text();
    if (m_titre.estClip()) {
        m_titre.arriveeLogo = m_arrivee->currentData().toString();
        m_titre.effetLogo = m_effet->currentData().toString();
        m_titre.partTitre = m_partTitre->value();
        m_titre.partArtiste = m_partArtiste->value();
    }
    m_titre.police = m_police->currentFont().family();
    m_titre.taille = m_taille->value();
    m_titre.gras = m_gras->isChecked();
    m_titre.italique = m_italique->isChecked();
    m_titre.contour = m_contour->isChecked();
    m_titre.epaisseurContour = m_epaisseur->value();
    m_titre.ombre = m_ombre->isChecked();
    m_titre.fond = m_fond->isChecked();
    for (int i = 0; i < 9; ++i)
        if (m_positions[i]->isChecked())
            m_titre.position = i;
    m_titre.entree = m_entree->currentData().toString();
    m_titre.sortie = m_sortie->currentData().toString();
    m_titre.vitesse = m_vitesse->value();
    if (!m_titre.estModele()) {
        m_titre.effetTexte = m_effetTexte->currentData().toString();
        m_couleurEffet->setEnabled(!m_titre.effetTexte.isEmpty());
        if (m_titre.estClip())
            m_titre.arriveeTexte = m_arriveeTexte->currentData().toString();
    }
    m_titre.karaoke = m_karaoke->isChecked() && m_titre.modele == QLatin1String("legende");
    if (m_titre.estModele())
        m_champs->montrer(m_titre);
    emit titreModifie(m_titre);
}
