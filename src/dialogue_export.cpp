#include "dialogue_export.h"
#include <QRegularExpression>
#include "dialogue_logo.h"
#include "dossiers.h"
#include "icones.h"
#include "temps.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QKeyEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QElapsedTimer>
#include <QPainter>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>

#include <Mlt.h>

#include <cmath>

using exportation::Reglages;

namespace {

QLabel *section(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("titre_section");
    return l;
}

QFormLayout *formulaire(QWidget *parent)
{
    auto *f = new QFormLayout(parent);
    f->setContentsMargins(0, 0, 0, 0);
    f->setVerticalSpacing(8);
    f->setHorizontalSpacing(14);
    f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    return f;
}

void choisir(QComboBox *c, const QVariant &v)
{
    const int i = c->findData(v);
    if (i >= 0)
        c->setCurrentIndex(i);
}

void activer(QComboBox *c, int i, bool oui)
{
    if (auto *m = qobject_cast<QStandardItemModel *>(c->model()))
        if (auto *item = m->item(i))
            item->setEnabled(oui);
}

const QString PERSONNALISE = QStringLiteral("perso");
constexpr int CREE51 = 61; // liste « Canaux » : 5.1 créé à partir de la stéréo

} // namespace

DialogueExport::DialogueExport(QSize tailleMontage, double rapport, int dureeImages, double ips,
                               const QString &codecSon, QWidget *parent)
    : QDialog(parent)
    , m_tailleMontage(tailleMontage)
    , m_codecSon(codecSon)
    , m_rapport(rapport)
    , m_duree(dureeImages)
    , m_ips(ips > 0 ? ips : 25)
{
    setWindowTitle(tr("Exporter le montage"));
    const QFontMetrics fm(font());
    resize(fm.horizontalAdvance(QLatin1Char('m')) * 150, fm.height() * 46);
    if (const QScreen *e = screen()) // pas plus grand que l'écran
        resize(size().boundedTo(e->availableGeometry().size() * 0.92));

    // --- à gauche : les préréglages
    m_liste = new QListWidget(this);
    m_liste->setFixedWidth(fm.horizontalAdvance(QLatin1Char('m')) * 24);
    auto *enregistrer = new QPushButton(tr("Enregistrer…"), this);
    enregistrer->setToolTip(tr("Garder ces réglages comme préréglage, sous un nom à vous"));
    m_supprimer = new QPushButton(tr("Supprimer"), this);
    m_supprimer->setToolTip(tr("Supprimer ce préréglage à vous"));
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(6);
    gauche->addWidget(section(tr("PRÉRÉGLAGES"), this));
    gauche->addWidget(m_liste, 1);
    auto *boutonsListe = new QHBoxLayout;
    boutonsListe->addWidget(enregistrer);
    boutonsListe->addWidget(m_supprimer);
    gauche->addLayout(boutonsListe);
    m_boutonOrigine = new QPushButton(tr("Comme le fichier d'origine"), this);
    m_boutonOrigine->setEnabled(false);
    gauche->addWidget(m_boutonOrigine);
    connect(m_boutonOrigine, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const Reglages r = exportation::depuisFichier(m_origine, reglages(), m_tailleMontage, &ok);
        if (!ok) {
            QMessageBox::warning(this, windowTitle(), tr("Impossible de lire le fichier d'origine :\n%1").arg(m_origine));
            return;
        }
        m_liste->clearSelection();
        charger(r);
        if (m_hdr.possible() && !m_hdr.converti)
            choisirLumiere(m_hdr.genre); // l'original est en HDR : l'exportation aussi (« Normal » reste au choix)
        majResume();
    });

    // --- à droite : les réglages, dans une zone qui défile
    auto *contenu = new QWidget;
    auto *droite = new QVBoxLayout(contenu);
    droite->setContentsMargins(0, 0, 8, 0);
    droite->setSpacing(10);

    m_description = new QLabel(contenu);
    m_description->setObjectName("discret");
    m_description->setWordWrap(true);
    droite->addWidget(m_description);

    // fichier
    droite->addWidget(section(tr("FICHIER"), contenu));
    auto *blocFichier = new QWidget(contenu);
    auto *ff = formulaire(blocFichier);
    m_nom = new QLineEdit(tr("Montage"), blocFichier);
    m_dossier = new QLineEdit(blocFichier);
    QString dossier = dossiers::exportations(); // Préférences, ou le dernier dossier choisi
    if (!QDir(dossier).exists())
        dossier = dossiers::defaut(dossiers::Genre::Exportations);
    m_dossier->setText(QDir::toNativeSeparators(dossier));
    auto *parcourir = new QPushButton(tr("Parcourir…"), blocFichier);
    connect(parcourir, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Dossier des exportations"), m_dossier->text());
        if (!d.isEmpty())
            m_dossier->setText(QDir::toNativeSeparators(d));
    });
    auto *ligneDossier = new QHBoxLayout;
    ligneDossier->addWidget(m_dossier, 1);
    ligneDossier->addWidget(parcourir);
    m_format = new QComboBox(blocFichier);
    for (const auto &f : exportation::formats())
        m_format->addItem(f.nom, f.cle);
    ff->addRow(tr("Nom du fichier"), m_nom);
    ff->addRow(tr("Dossier"), ligneDossier);
    ff->addRow(tr("Format"), m_format);
    // écrits dans le fichier (VLC, Explorateur…) ; une case vide n'est pas écrite
    m_artiste = new QLineEdit(blocFichier);
    m_titre = new QLineEdit(blocFichier);
    m_annee = new QLineEdit(blocFichier);
    m_annee->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\d{0,4}")), m_annee));
    m_annee->setMaximumWidth(fm.horizontalAdvance(QStringLiteral("00000000")));
    for (QLineEdit *e : {m_artiste, m_titre, m_annee})
        e->setToolTip(tr("Écrit dans le fichier exporté, visible dans VLC ou l'Explorateur. Vide : pas écrit."));
    ff->addRow(tr("Artiste"), m_artiste);
    ff->addRow(tr("Titre"), m_titre);
    ff->addRow(tr("Année"), m_annee);
    droite->addWidget(blocFichier);

    // vidéo
    m_blocVideo = new QWidget(contenu);
    auto *vv = new QVBoxLayout(m_blocVideo);
    vv->setContentsMargins(0, 6, 0, 0);
    vv->setSpacing(10);
    vv->addWidget(section(tr("VIDÉO"), m_blocVideo));
    auto *formeVideo = new QWidget(m_blocVideo);
    m_formVideo = formulaire(formeVideo);
    m_codec = new QComboBox(formeVideo);
    m_materiel = new QComboBox(formeVideo);
    m_materiel->addItem(tr("Automatique (le plus rapide)"), "auto");
    m_materiel->addItem(tr("Carte graphique NVIDIA (NVENC)"), "nvidia");
    m_materiel->addItem(tr("Intel Quick Sync"), "intel");
    m_materiel->addItem(tr("Processeur"), "processeur");
    activer(m_materiel, 1, exportation::nvencDisponible());
    activer(m_materiel, 2, exportation::qsvDisponible());
    m_materiel->setToolTip(tr("La carte graphique calcule H.264 et H.265 bien plus vite que le processeur"));
    m_taille = new QComboBox(formeVideo);
    for (int cote : exportation::tailles()) {
        Reglages r;
        r.cote = cote;
        const QSize s = exportation::tailleExport(m_tailleMontage, m_rapport, r);
        QString nom;
        if (cote == 0)
            nom = tr("Comme le montage");
        else if (cote == 2160)
            nom = QStringLiteral("4K");
        else if (cote == -1)
            nom = tr("Vertical 9:16");
        else if (cote == -2)
            nom = tr("Carré 1:1");
        else if (cote > 0)
            nom = QStringLiteral("%1p").arg(cote);
        m_taille->addItem(cote == -3 ? tr("Taille personnalisée…")
                                     : QStringLiteral("%1 · %2 × %3").arg(nom).arg(s.width()).arg(s.height()),
                          cote);
    }
    m_lignePerso = new QWidget(formeVideo);
    auto *hp = new QHBoxLayout(m_lignePerso);
    hp->setContentsMargins(0, 0, 0, 0);
    m_largeur = new QSpinBox(m_lignePerso);
    m_hauteur = new QSpinBox(m_lignePerso);
    for (QSpinBox *s : {m_largeur, m_hauteur}) {
        s->setRange(16, 8192);
        s->setSingleStep(2);
        s->setSuffix(tr(" px"));
    }
    hp->addWidget(m_largeur);
    hp->addWidget(new QLabel(QStringLiteral("×"), m_lignePerso));
    hp->addWidget(m_hauteur);
    hp->addStretch();
    m_mode = new QComboBox(formeVideo);
    m_mode->addItem(tr("Qualité constante (conseillé)"), 0);
    m_mode->addItem(tr("Débit moyen"), 1);
    m_mode->addItem(tr("Qualité constante, débit maximal"), 2);
    m_mode->setToolTip(tr("Qualité constante : même qualité partout, la taille du fichier dépend de l'image.\n"
                          "Débit moyen : taille du fichier connue d'avance (pour un site qui impose un débit) ; les "
                          "passages qui bougent prennent un peu plus, les autres un peu moins.\n"
                          "Qualité constante, débit maximal : la qualité choisie, sans jamais dépasser le débit donné ; "
                          "les passages simples restent légers (souvent le plus petit fichier)."));
    m_ligneQualite = new QWidget(formeVideo);
    auto *hq = new QHBoxLayout(m_ligneQualite);
    hq->setContentsMargins(0, 0, 0, 0);
    auto *leger = new QLabel(tr("Léger"), m_ligneQualite);
    leger->setObjectName("discret");
    auto *maxi = new QLabel(tr("Maximale"), m_ligneQualite);
    maxi->setObjectName("discret");
    m_qualite = new QSlider(Qt::Horizontal, m_ligneQualite);
    m_qualite->setRange(0, 100);
    m_valeurQualite = new QLabel(m_ligneQualite);
    m_valeurQualite->setMinimumWidth(fm.horizontalAdvance(QStringLiteral("100 %")));
    hq->addWidget(leger);
    hq->addWidget(m_qualite, 1);
    hq->addWidget(maxi);
    hq->addWidget(m_valeurQualite);
    m_debit = new QDoubleSpinBox(formeVideo);
    m_debit->setRange(0.5, 500);
    m_debit->setDecimals(1);
    m_debit->setSuffix(tr(" Mb/s"));
    m_debit->setValue(12);
    // compression (chrypox, 21/12/2026) : plus lent, fichier plus petit ou plus beau à taille égale
    m_compression = new QComboBox(formeVideo);
    m_compression->addItem(tr("Rapide"), 0);
    m_compression->addItem(tr("Meilleure (2 passes, plus lent)"), 1);
    m_compression->addItem(tr("Maximale (très lent)"), 2);
    m_compression->setToolTip(tr("Meilleure : VP9 et AV1 lisent la vidéo une première fois pour repérer les passages "
                                 "difficiles, qui reçoivent le débit en priorité (2 passes) ; la carte NVIDIA prend son "
                                 "réglage le plus soigné. Plus belle à taille égale ; calcul 2 à 4 fois plus long.\n"
                                 "Maximale : en plus, l'encodeur cherche plus longtemps, pour un gain faible."));
    m_variante = new QComboBox(formeVideo);
    for (const auto &c : exportation::variantesProres())
        m_variante->addItem(c.nom, c.cle.toInt());
    m_notePerte = new QLabel(formeVideo);
    m_notePerte->setObjectName("discret");
    m_notePerte->setWordWrap(true);
    m_formVideo->addRow(tr("Codec"), m_codec);
    m_lumiere = new QComboBox(formeVideo); // rempli par setHdr : seulement si le montage a une vidéo HDR
    m_lumiere->setToolTip(tr("HDR : lumières et couleurs étendues, pour un écran ou une télé HDR (H.265 ou AV1, 10 bits).\n"
                             "Normal (SDR) : lisible partout."));
    m_noteLumiere = new QLabel(formeVideo);
    m_noteLumiere->setObjectName("discret");
    m_noteLumiere->setWordWrap(true);
    m_formVideo->addRow(tr("Lumière et couleurs"), m_lumiere);
    m_formVideo->addRow(QString(), m_noteLumiere);
    connect(m_lumiere, &QComboBox::activated, this, [this] {
        choisirLumiere(m_lumiere->currentData().toString());
        change();
    });
    m_dixBits = new QCheckBox(tr("10 bits (dégradés plus fins)"), formeVideo);
    m_dixBits->setObjectName("dix_bits");
    m_dixBits->setToolTip(tr("Garde la finesse d'une vidéo 10 bits : ciels, fumées et dégradés sans bandes. Un passage avec un "
                             "effet, un titre ou un logo est calculé en 8 bits. Se lit sur les appareils récents ; pour un vieil "
                             "appareil, laissez cette case vide."));
    m_formVideo->addRow(QString(), m_dixBits);
    connect(m_dixBits, &QCheckBox::toggled, this, &DialogueExport::change);
    m_formVideo->addRow(tr("Calcul"), m_materiel);
    m_formVideo->addRow(tr("Taille de l'image"), m_taille);
    // logo : liste des logos enregistrés (aucun, ceux enregistrés, nouveau…) + bouton pour le placer et le régler
    auto *ligneLogo = new QWidget(formeVideo);
    auto *hLogo = new QHBoxLayout(ligneLogo);
    hLogo->setContentsMargins(0, 0, 0, 0);
    m_choixLogo = new QComboBox(ligneLogo);
    m_boutonLogo = new QPushButton(ligneLogo);
    hLogo->addWidget(m_choixLogo, 1);
    hLogo->addWidget(m_boutonLogo);
    m_formVideo->addRow(tr("Logo"), ligneLogo);
    connect(m_boutonLogo, &QPushButton::clicked, this, [this] { reglerLogo(false); });
    connect(m_choixLogo, &QComboBox::activated, this, [this](int i) {
        const QString cle = m_choixLogo->itemData(i).toString();
        if (cle == QLatin1String("__nouveau")) {
            reglerLogo(true);
            return;
        }
        if (cle == QLatin1String("__aucun")) {
            appliquerLogo(ReglagesLogo{});
        } else if (cle != QLatin1String("__ce")) {
            for (const LogoEnregistre &e : logosEnregistres())
                if (e.nom == cle)
                    appliquerLogo(e.r);
        }
        majLogo();
        change();
    });
    m_formVideo->addRow(QString(), m_lignePerso);
    m_formVideo->addRow(tr("Réglage"), m_mode);
    m_formVideo->addRow(tr("Qualité"), m_ligneQualite);
    m_formVideo->addRow(tr("Débit"), m_debit);
    m_formVideo->addRow(tr("Compression"), m_compression);
    m_formVideo->addRow(tr("Variante"), m_variante);
    m_formVideo->addRow(QString(), m_notePerte);
    vv->addWidget(formeVideo);
    droite->addWidget(m_blocVideo);

    // son
    m_blocSon = new QWidget(contenu);
    auto *vs = new QVBoxLayout(m_blocSon);
    vs->setContentsMargins(0, 6, 0, 0);
    vs->setSpacing(10);
    vs->addWidget(section(tr("SON"), m_blocSon));
    auto *formeSon = new QWidget(m_blocSon);
    m_formSon = formulaire(formeSon);
    m_son = new QComboBox(formeSon);
    m_debitSon = new QComboBox(formeSon);
    m_frequence = new QComboBox(formeSon);
    m_frequence->addItem(tr("48 kHz (vidéo)"), 48000);
    m_frequence->addItem(tr("44,1 kHz (CD, musique)"), 44100);
    m_canaux = new QComboBox(formeSon);
    m_canaux->addItem(tr("Stéréo"), 2);
    m_canaux->addItem(tr("Mono"), 1);
    m_canaux->addItem(tr("5.1 (home cinéma)"), 6);
    m_canaux->addItem(tr("5.1 créé à partir de la stéréo"), CREE51);
    m_canaux->setItemData(2, tr("Les sons 5.1 du montage gardent leurs six canaux."), Qt::ToolTipRole);
    m_canaux->setItemData(3, tr("Pour un montage en stéréo : la voix au centre, l'ambiance à l'arrière, des graves au caisson."), Qt::ToolTipRole);
    m_methode51 = new QComboBox(formeSon);
    m_methode51->addItem(tr("Calcul simple (rapide)"), QStringLiteral("simple"));
    m_methode51->addItem(tr("Voix séparée par l'IA (plus long)"), QStringLiteral("ia"));
    m_methode51->setItemData(0, tr("Ce qui est pareil à gauche et à droite (la voix, souvent) va surtout au centre,\n"
                                   "la réverbération et l'ambiance vont à l'arrière."), Qt::ToolTipRole);
    m_methode51->setItemData(1, tr("L'IA sépare la voix, qui va au centre, et une partie des instruments passe à l'arrière.\n"
                                   "Plus net sur une chanson. Calcul sur cet ordinateur, rien n'est envoyé."), Qt::ToolTipRole);
    m_ligneArriere = new QWidget(formeSon);
    auto *la = new QHBoxLayout(m_ligneArriere);
    la->setContentsMargins(0, 0, 0, 0);
    m_arriere = new QSlider(Qt::Horizontal, m_ligneArriere);
    m_arriere->setRange(0, 100);
    m_arriere->setValue(60);
    m_arriere->setToolTip(tr("Part du son envoyée aux enceintes arrière. 0 % : rien à l'arrière."));
    m_valeurArriere = new QLabel(tr("%1 %").arg(60), m_ligneArriere);
    m_valeurArriere->setMinimumWidth(m_valeurArriere->fontMetrics().horizontalAdvance(QStringLiteral("100 %")));
    la->addWidget(m_arriere, 1);
    la->addWidget(m_valeurArriere);
    m_pistes51 = new QComboBox(formeSon);
    m_pistes51->addItem(tr("5.1 par défaut, stéréo en 2e piste (conseillé)"), QStringLiteral("51"));
    m_pistes51->addItem(tr("Stéréo par défaut, 5.1 en 2e piste"), QStringLiteral("20"));
    m_pistes51->addItem(tr("5.1 seulement"), QStringLiteral("seul"));
    m_note51 = new QLabel(formeSon);
    m_note51->setObjectName("discret");
    m_note51->setWordWrap(true);
    connect(m_arriere, &QSlider::valueChanged, this, [this](int v) {
        m_valeurArriere->setText(tr("%1 %").arg(v));
        change();
    });
    // choisi par l'utilisateur : le codec suit (AC3 : lu par presque tous les ampli et télés), et son meilleur débit
    connect(m_canaux, &QComboBox::activated, this, [this] {
        const QString s = m_son->currentData().toString();
        if (!cree51())
            return;
        QTimer::singleShot(0, this, [this] { m_defile->ensureWidgetVisible(m_note51); }); // l'explication, plus bas
        if (s == QLatin1String("ac3") || s == QLatin1String("eac3"))
            return;
        int i = m_son->findData(QStringLiteral("ac3"));
        for (int k = 0; i < 0 && !exportation::accepte51(s) && k < m_son->count(); ++k)
            if (exportation::accepte51(m_son->itemData(k).toString()))
                i = k;
        if (i < 0)
            return;
        const bool avant = m_chargement;
        m_chargement = true;
        m_son->setCurrentIndex(i);
        majCodec();
        m_debitSon->setCurrentIndex(m_debitSon->count() - 1);
        m_chargement = avant;
        change();
    });
    m_sonie = new QComboBox(formeSon);
    for (const auto &ch : exportation::sonies())
        m_sonie->addItem(ch.nom, ch.cle.toInt());
    m_sonie->setToolTip(tr("Le son final (tous les sons mélangés) est mesuré comme l'entend l'oreille (norme EBU R128),\n"
                           "puis monté ou baissé pour avoir ce volume : chaque vidéo exportée sonne aussi fort que les autres,\n"
                           "sur un ordinateur, un téléphone ou une télé. Le son ne sature jamais (crête sous -1 dB)."));
    m_noteSon = new QLabel(formeSon);
    m_noteSon->setObjectName("discret");
    m_noteSon->setWordWrap(true);
    m_formSon->addRow(tr("Codec"), m_son);
    m_formSon->addRow(tr("Débit"), m_debitSon);
    m_formSon->addRow(tr("Fréquence"), m_frequence);
    m_formSon->addRow(tr("Canaux"), m_canaux);
    m_formSon->addRow(tr("Méthode"), m_methode51);
    m_formSon->addRow(tr("Son à l'arrière"), m_ligneArriere);
    m_formSon->addRow(tr("Pistes de son"), m_pistes51);
    m_formSon->addRow(QString(), m_note51);
    m_formSon->addRow(tr("Volume final"), m_sonie);
    m_formSon->addRow(QString(), m_noteSon);
    vs->addWidget(formeSon);
    droite->addWidget(m_blocSon);

    droite->addStretch();
    // même largeur pour les noms des réglages des trois parties : les cases sont alignées
    int largeurNoms = 0;
    for (QFormLayout *f : {ff, m_formVideo, m_formSon})
        for (int i = 0; i < f->rowCount(); ++i)
            if (auto *it = f->itemAt(i, QFormLayout::LabelRole); it && it->widget())
                largeurNoms = std::max(largeurNoms, it->widget()->sizeHint().width());
    for (QFormLayout *f : {ff, m_formVideo, m_formSon})
        for (int i = 0; i < f->rowCount(); ++i)
            if (auto *it = f->itemAt(i, QFormLayout::LabelRole); it && it->widget())
                it->widget()->setMinimumWidth(largeurNoms);

    // le résumé reste visible sous les réglages
    m_resume = new QLabel(this);
    m_resume->setObjectName("discret");
    m_resume->setWordWrap(true);
    m_resume->setTextInteractionFlags(Qt::TextSelectableByMouse);

    // avertissements : un trait orange à gauche, le texte, un bouton pour corriger
    auto alerte = [this](const char *nom, QLabel *&texte, QPushButton *&bouton) {
        auto *cadre = new QFrame(this);
        cadre->setObjectName(QLatin1String(nom));
        cadre->setStyleSheet(QStringLiteral("QFrame#%1 { border: none; border-left: 4px solid #F59E0B; }").arg(QLatin1String(nom)));
        auto *h = new QHBoxLayout(cadre);
        h->setContentsMargins(10, 2, 0, 2);
        texte = new QLabel(cadre);
        texte->setWordWrap(true);
        bouton = new QPushButton(cadre);
        bouton->setAutoDefault(false);
        h->addWidget(texte, 1);
        h->addWidget(bouton);
        cadre->hide();
        return cadre;
    };
    QPushButton *boutonTaille = nullptr;
    m_alerteTaille = alerte("alerte_taille", m_texteTaille, boutonTaille);
    boutonTaille->setText(tr("Reprendre la taille du montage"));
    connect(boutonTaille, &QPushButton::clicked, this, [this] { choisir(m_taille, 0); });
    m_alerteDebit = alerte("alerte_debit", m_texteDebit, m_boutonDebit);
    connect(m_boutonDebit, &QPushButton::clicked, this, [this] { m_debit->setValue(m_boutonDebit->property("debit").toDouble()); });

    QPushButton *sansBouton = nullptr;
    m_alertePistes = alerte("alerte_pistes", m_textePistes, sansBouton);
    sansBouton->hide(); // rien à corriger ici : les pistes se règlent sur la ligne de temps

    auto *defile = new QScrollArea(this);
    m_defile = defile;
    defile->setWidget(contenu);
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);

    auto *colonne = new QVBoxLayout;
    colonne->setSpacing(10);
    colonne->addWidget(defile, 1);
    colonne->addWidget(m_alertePistes);
    colonne->addWidget(m_alerteTaille);
    colonne->addWidget(m_alerteDebit);
    colonne->addWidget(section(tr("RÉSUMÉ"), this));
    colonne->addWidget(m_resume);
    // --- tout à droite : l'aperçu (rempli par setApercu)
    m_image = new QLabel(this);
    m_image->setAlignment(Qt::AlignCenter);
    m_image->setMinimumSize(fm.horizontalAdvance(QLatin1Char('m')) * 34, fm.height() * 12);
    m_image->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    m_image->installEventFilter(this);
    m_curseur = new QSlider(Qt::Horizontal, this);
    m_curseur->setEnabled(false);
    m_curseur->installEventFilter(this); // Espace : lecture / pause (et pas « Ajouter à la file »)
    m_temps = new QLabel(this);
    m_temps->setObjectName("discret");
    m_temps->setAlignment(Qt::AlignCenter);
    // boutons : début, image précédente, lecture / pause, image suivante, fin (flèches du clavier sur le curseur aussi)
    auto bouton = [this](const char *icone, const QString &aide) {
        auto *b = new QToolButton(this);
        b->setIcon(icones::icone(icone));
        b->setToolTip(aide);
        b->setAutoRaise(true);
        b->setEnabled(false);
        return b;
    };
    auto *debut = bouton("debut", tr("Début"));
    auto *prec = bouton("image_prec", tr("Image précédente (←)"));
    m_lecture = bouton("lecture", tr("Lecture / pause (Espace)"));
    m_lecture->setIcon(icones::icone("lecture", 28));
    auto *suiv = bouton("image_suiv", tr("Image suivante (→)"));
    auto *fin = bouton("fin", tr("Fin"));
    auto *barreLecture = new QHBoxLayout;
    barreLecture->addWidget(m_temps, 1);
    for (QToolButton *b : {debut, prec, m_lecture, suiv, fin})
        barreLecture->addWidget(b);
    barreLecture->addStretch(1);
    m_temps->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    connect(debut, &QToolButton::clicked, this, [this] { m_curseur->setValue(0); });
    connect(fin, &QToolButton::clicked, this, [this] { m_curseur->setValue(m_curseur->maximum()); });
    connect(prec, &QToolButton::clicked, this, [this] { m_curseur->setValue(m_curseur->value() - 1); });
    connect(suiv, &QToolButton::clicked, this, [this] { m_curseur->setValue(m_curseur->value() + 1); });
    connect(m_lecture, &QToolButton::clicked, this, &DialogueExport::lireOuPause);
    connect(m_curseur, &QSlider::rangeChanged, this, [debut, prec, suiv, fin, this] {
        for (QToolButton *b : {debut, prec, m_lecture, suiv, fin})
            b->setEnabled(true);
    });
    // lecture : avance au rythme réel, en sautant des images si le calcul ne suit pas (pas de son)
    m_minuterieLecture = new QTimer(this);
    m_minuterieLecture->setInterval(15);
    connect(m_minuterieLecture, &QTimer::timeout, this, [this] {
        const double ips = m_ips > 0 ? m_ips : 25;
        const int pos = m_departLecture + int(m_horlogeLecture.elapsed() * ips / 1000);
        if (pos >= m_curseur->maximum()) {
            lireOuPause();
            m_curseur->setValue(m_curseur->maximum());
            return;
        }
        if (pos != m_curseur->value()) {
            const QSignalBlocker b(m_curseur);
            m_curseur->setValue(pos);
            rendreApercu();
        }
    });
    auto *colonneApercu = new QVBoxLayout;
    colonneApercu->setSpacing(6);
    colonneApercu->addWidget(section(tr("APERÇU"), this));
    colonneApercu->addWidget(m_image, 1);
    colonneApercu->addWidget(m_curseur);
    colonneApercu->addLayout(barreLecture);
    auto *minuterie = new QTimer(this); // l'image suit le curseur sans le freiner
    minuterie->setSingleShot(true);
    minuterie->setInterval(120);
    connect(minuterie, &QTimer::timeout, this, &DialogueExport::rendreApercu);
    connect(m_curseur, &QSlider::valueChanged, minuterie, qOverload<>(&QTimer::start));

    auto *haut = new QHBoxLayout;
    haut->setSpacing(16);
    haut->addLayout(gauche);
    haut->addLayout(colonne, 2);
    haut->addLayout(colonneApercu, 3);

    auto *boutons = new QDialogButtonBox(this);
    auto *ok = boutons->addButton(tr("Ajouter à la file d'exportation"), QDialogButtonBox::AcceptRole);
    ok->setDefault(true);
    QFont gras = ok->font(); // le bouton principal est en gras (feuille de style) : lui laisser la place
    gras.setWeight(QFont::DemiBold);
    ok->setMinimumWidth(QFontMetrics(gras).horizontalAdvance(ok->text()) + 40);
    boutons->addButton(QDialogButtonBox::Cancel);
    m_boutonRetouche = boutons->addButton(tr("Modifier le montage sur la ligne de temps…"), QDialogButtonBox::ResetRole);
    m_boutonRetouche->setToolTip(tr("Le montage de cette exportation s'ouvre sur la ligne de temps. Votre montage en cours "
                                    "est mis de côté et revient tel quel ensuite."));
    m_boutonRetouche->setAutoDefault(false);
    m_boutonRetouche->hide();
    connect(m_boutonRetouche, &QPushButton::clicked, this, [this] {
        m_retoucheDemandee = true;
        accept(); // mêmes vérifications que le bouton principal (nom, dossier…)
        if (result() != QDialog::Accepted)
            m_retoucheDemandee = false;
    });
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(18, 18, 18, 14);
    v->setSpacing(12);
    v->addLayout(haut, 1);
    v->addWidget(boutons);

    // réglages de la dernière fois (ou ancien choix de préréglage)
    QSettings reglages;
    const QString cle = reglages.value("export/prereglage", "youtube").toString();
    Reglages r;
    const QJsonObject derniers = QJsonDocument::fromJson(reglages.value("export/reglages").toByteArray()).object();
    if (!derniers.isEmpty()) {
        r = Reglages::depuis(derniers);
    } else {
        r = exportation::prereglage(cle).r;
        if (reglages.contains("export/taille") && r.cote >= 0)
            r.cote = reglages.value("export/taille").toInt();
    }
    remplirListe(cle);
    charger(r);
    change();

    connect(m_liste, &QListWidget::currentRowChanged, this, &DialogueExport::choisirPrereglage);
    connect(enregistrer, &QPushButton::clicked, this, &DialogueExport::enregistrerPrereglage);
    connect(m_supprimer, &QPushButton::clicked, this, &DialogueExport::supprimerPrereglage);
    connect(m_format, &QComboBox::currentIndexChanged, this, [this] {
        majFormat();
        change();
    });
    connect(m_codec, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_chargement && !m_lumiere->currentData().toString().isEmpty()
            && !exportation::hdrPossible(m_codec->currentData().toString()))
            m_lumiere->setCurrentIndex(m_lumiere->findData(QString())); // ce codec ne porte pas le HDR
        majCodec();
        change();
    });
    for (QComboBox *c : {m_materiel, m_taille, m_mode, m_compression, m_variante, m_son, m_debitSon, m_frequence, m_canaux, m_methode51, m_pistes51, m_sonie})
        connect(c, &QComboBox::currentIndexChanged, this, [this] {
            majCodec();
            change();
        });
    connect(m_qualite, &QSlider::valueChanged, this, &DialogueExport::change);
    connect(m_debit, &QDoubleSpinBox::valueChanged, this, &DialogueExport::change);
    connect(m_largeur, &QSpinBox::valueChanged, this, &DialogueExport::change);
    connect(m_hauteur, &QSpinBox::valueChanged, this, &DialogueExport::change);
    connect(m_nom, &QLineEdit::textChanged, this, &DialogueExport::majResume);
    connect(m_dossier, &QLineEdit::textChanged, this, &DialogueExport::majResume);
}

void DialogueExport::remplirListe(const QString &selection)
{
    m_liste->blockSignals(true);
    m_liste->clear();
    auto ajouter = [this](const QString &nom, const QString &cle, const QString &bulle) {
        auto *item = new QListWidgetItem(nom, m_liste);
        item->setData(Qt::UserRole, cle);
        item->setToolTip(bulle);
    };
    ajouter(tr("Personnalisé"), PERSONNALISE, tr("Vos propres réglages"));
    for (const auto &p : exportation::prereglages())
        if (p.r.lumiere.isEmpty() || m_hdr.possible()) // HDR : seulement si le montage peut sortir en HDR
            ajouter(p.nom, p.cle, p.description);
    const auto miens = exportation::mesPrereglages();
    if (!miens.isEmpty()) {
        auto *titre = new QListWidgetItem(tr("MES PRÉRÉGLAGES"), m_liste);
        titre->setFlags(Qt::NoItemFlags);
        QFont f = titre->font();
        f.setPointSizeF(f.pointSizeF() * 0.85);
        f.setWeight(QFont::DemiBold);
        titre->setFont(f);
        for (const auto &p : miens)
            ajouter(p.nom, p.cle, p.description);
    }
    int ligne = 0;
    for (int i = 0; i < m_liste->count(); ++i)
        if (m_liste->item(i)->data(Qt::UserRole).toString() == selection)
            ligne = i;
    m_liste->setCurrentRow(ligne);
    m_liste->blockSignals(false);
}

void DialogueExport::choisirPrereglage()
{
    auto *item = m_liste->currentItem();
    const QString cle = item ? item->data(Qt::UserRole).toString() : QString();
    if (cle.isEmpty() || cle == PERSONNALISE) {
        majResume();
        return;
    }
    const Reglages r = exportation::prereglage(cle).r;
    charger(r);
    if (!r.lumiere.isEmpty() && !cle.startsWith(QLatin1String("perso:")))
        choisirLumiere(m_hdr.genre);
    majResume();
}

ReglagesLogo DialogueExport::logoActuel() const
{
    ReglagesLogo rl;
    rl.fichier = m_logo;
    rl.x = m_logoX;
    rl.y = m_logoY;
    rl.largeur = m_logoL;
    rl.opacite = m_logoOpacite;
    rl.fondu = m_logoFondu;
    return rl;
}

void DialogueExport::appliquerLogo(const ReglagesLogo &n)
{
    m_logo = n.fichier;
    m_logoX = n.x;
    m_logoY = n.y;
    m_logoL = n.largeur;
    m_logoOpacite = n.opacite;
    m_logoFondu = n.fondu;
}

void DialogueExport::reglerLogo(bool nouveau)
{
    DialogueLogo d(m_trame.isNull() ? m_fond : m_trame, taille(), nouveau ? ReglagesLogo{} : logoActuel(),
                   nouveau ? QString() : nomLogo(logoActuel()), this);
    if (d.exec() == QDialog::Accepted) {
        appliquerLogo(d.reglages());
        change();
    }
    majLogo(); // liste remise à jour (logo enregistré, supprimé) et choix affiché
}

void DialogueExport::majLogo()
{
    m_logoImage = m_logo.isEmpty() ? QImage() : QImage(m_logo);
    dessinerApercu();
    m_boutonLogo->setText(m_logo.isEmpty() ? tr("Nouveau logo…") : tr("Placer, régler…"));
    const ReglagesLogo actuel = logoActuel();
    const QString nom = nomLogo(actuel);
    m_choixLogo->blockSignals(true);
    m_choixLogo->clear();
    m_choixLogo->addItem(tr("Aucun logo"), QStringLiteral("__aucun"));
    for (const LogoEnregistre &e : logosEnregistres())
        m_choixLogo->addItem(e.nom, e.nom);
    if (!m_logo.isEmpty() && nom.isEmpty()) // logo pas enregistré (préréglage, ou réglé sans nom)
        m_choixLogo->addItem(QFileInfo(m_logo).fileName(), QStringLiteral("__ce"));
    m_choixLogo->insertSeparator(m_choixLogo->count());
    m_choixLogo->addItem(tr("Nouveau logo…"), QStringLiteral("__nouveau"));
    m_choixLogo->setCurrentIndex(m_logo.isEmpty() ? 0 : m_choixLogo->findData(nom.isEmpty() ? QStringLiteral("__ce") : nom));
    m_choixLogo->blockSignals(false);
}

void DialogueExport::charger(const Reglages &r)
{
    m_logo = r.logo;
    m_logoX = r.logoX;
    m_logoY = r.logoY;
    m_logoL = r.logoL;
    m_logoOpacite = r.logoOpacite;
    m_logoFondu = r.logoFondu;
    majLogo();
    m_chargement = true;
    choisir(m_format, r.format);
    majFormat();
    choisir(m_codec, r.video);
    choisir(m_materiel, r.materiel);
    choisir(m_taille, r.cote);
    m_largeur->setValue(r.perso.width());
    m_hauteur->setValue(r.perso.height());
    m_mode->setCurrentIndex(r.debit > 0 ? (r.plafond ? 2 : 1) : 0);
    if (r.debit > 0)
        m_debit->setValue(r.debit);
    m_qualite->setValue(r.qualite);
    choisir(m_variante, r.variante);
    choisir(m_compression, r.compression);
    choisir(m_son, r.son);
    choisir(m_frequence, r.frequence);
    m_dixBits->setChecked(r.dixBits);
    choisir(m_canaux, r.surround.isEmpty() ? r.canaux : CREE51);
    choisir(m_methode51, r.surround.isEmpty() ? QStringLiteral("simple") : r.surround);
    choisir(m_pistes51, r.pistes);
    m_arriere->setValue(r.arriere);
    choisir(m_sonie, r.sonie);
    majCodec(); // débits du codec choisi
    choisir(m_debitSon, r.debitSon);
    majCodec();
    m_chargement = false;
    // un préréglage ne parle pas de HDR : le choix fait dans la fenêtre est gardé
    if (const QString l = m_lumiere->currentData().toString(); !l.isEmpty())
        choisirLumiere(l);
}

void DialogueExport::setHdr(const hdr::Controle &c, bool prefere)
{
    m_hdr = c;
    m_lumiere->clear();
    if (!c.genre.isEmpty()) {
        m_lumiere->addItem((c.converti ? tr("%1, clips convertis") : tr("%1, comme l'original")).arg(hdr::nom(c.genre)), c.genre);
        activer(m_lumiere, 0, c.possible());
    }
    m_lumiere->addItem(tr("Normal (SDR)"), QString());
    m_lumiere->setCurrentIndex(m_lumiere->findData(QString()));
    { // les préréglages HDR apparaissent ou disparaissent
        auto *item = m_liste->currentItem();
        remplirListe(item ? item->data(Qt::UserRole).toString() : QString());
    }
    if (prefere && c.possible())
        choisirLumiere(c.genre);
    majCodec();
    majResume();
}

void DialogueExport::choisirLumiere(const QString &lumiere)
{
    // le HDR demande H.265 ou AV1 : le codec suit
    Reglages r = reglages();
    if (!lumiere.isEmpty() && m_hdr.possible()) {
        r = exportation::enHdr(r, lumiere);
        const bool avant = m_chargement;
        m_chargement = true;
        choisir(m_codec, r.video);
        m_chargement = avant;
    } else {
        r.lumiere.clear();
    }
    m_lumiere->setCurrentIndex(std::max(0, m_lumiere->findData(r.lumiere)));
    majCodec();
}

void DialogueExport::majLumiere()
{
    const bool visible = !m_hdr.genre.isEmpty();
    m_formVideo->setRowVisible(m_lumiere, visible);
    m_formVideo->setRowVisible(m_noteLumiere, visible);
    if (!visible)
        return;
    const QString nom = hdr::nom(m_hdr.genre);
    QString note;
    if (!m_hdr.possible())
        note = tr("%1 pas encore possible avec : %2.").arg(nom, m_hdr.bloque.join(QStringLiteral(", ")));
    else if (!m_lumiere->currentData().toString().isEmpty())
        note = tr("À regarder sur un écran HDR. L'aperçu, ici, montre la version en couleurs normales.");
    if (reglages().lumiere.isEmpty() && m_hdr.converti)
        note += (note.isEmpty() ? QString() : QStringLiteral(" ")) + tr("Les clips convertis en HDR sortiront comme dans l'aperçu, en normal.");
    else if (reglages().lumiere.isEmpty())
        note += (note.isEmpty() ? QString() : QStringLiteral(" "))
                + tr("La vidéo d'origine est en %1 : ses lumières et ses couleurs seront ramenées en normal.").arg(nom);
    m_noteLumiere->setText(note);
}

// seulement où elle sert : H.265 ou AV1, sans HDR (déjà en 10 bits), sur un PC qui sait le faire
void DialogueExport::majDixBits()
{
    m_formVideo->setRowVisible(m_dixBits, exportation::hdrPossible(m_codec->currentData().toString())
                                              && m_lumiere->currentData().toString().isEmpty());
}

void DialogueExport::majFormat()
{
    const auto f = exportation::format(m_format->currentData().toString());
    const bool avant = m_chargement;
    m_chargement = true;
    const QString video = m_codec->currentData().toString();
    m_codec->clear();
    for (const QString &c : f.videos)
        m_codec->addItem(exportation::nomCodec(c), c);
    choisir(m_codec, video);
    const QString son = m_son->currentData().toString();
    m_son->clear();
    for (const QString &c : f.sons)
        m_son->addItem(exportation::nomCodec(c), c);
    if (!f.videos.isEmpty() && !f.sons.isEmpty()) {
        if (exportation::copiePossible(f.cle, m_codecSon))
            m_son->addItem(exportation::nomCodec(QStringLiteral("copie")), QStringLiteral("copie"));
        m_son->addItem(tr("Pas de son"), QString());
    }
    choisir(m_son, son);
    m_blocVideo->setVisible(!f.videos.isEmpty());
    m_blocSon->setVisible(!f.sons.isEmpty());
    for (QLineEdit *e : {m_artiste, m_titre, m_annee}) // GIF, suite d'images, AC3 seul… : pas de place pour elles
        e->setEnabled(etiquettes::formatPossible(f.cle));
    m_chargement = avant;
    majCodec();
}

void DialogueExport::majCodec()
{
    const QString v = m_codec->currentData().toString();
    const bool h26x = v == QLatin1String("h264") || v == QLatin1String("h265");
    const bool qualite = exportation::avecQualite(v);
    majLumiere();
    majDixBits();
    m_formVideo->setRowVisible(m_materiel, h26x);
    activer(m_materiel, 3, v != QLatin1String("h265")); // pas d'encodeur H.265 libre pour le processeur
    m_formVideo->setRowVisible(m_lignePerso, m_taille->currentData().toInt() == -3);
    m_formVideo->setRowVisible(m_mode, qualite);
    m_formVideo->setRowVisible(m_ligneQualite, qualite && m_mode->currentIndex() != 1);
    m_formVideo->setRowVisible(m_debit, qualite && m_mode->currentIndex() != 0);
    if (auto *l = qobject_cast<QLabel *>(m_formVideo->labelForField(m_debit)))
        l->setText(m_mode->currentIndex() == 2 ? tr("Débit maximal") : tr("Débit moyen"));
    m_formVideo->setRowVisible(m_variante, v == QLatin1String("prores"));
    { // compression : VP9, AV1, et H.264 / H.265 par la carte NVIDIA
        Reglages r;
        r.video = v;
        r.materiel = m_materiel->currentData().toString();
        const QString u = exportation::videoUtilisee(r);
        m_formVideo->setRowVisible(m_compression, u == QLatin1String("vp9") || u == QLatin1String("av1")
                                                      || ((u == QLatin1String("h264") || u == QLatin1String("h265"))
                                                          && exportation::materielUtilise(r) == QLatin1String("nvidia")));
    }
    QString note;
    if (v == QLatin1String("gif"))
        note = tr("256 couleurs, sans son : à garder court et petit (480 pixels conseillé).");
    else if (v == QLatin1String("png"))
        note = tr("Une image PNG par image du montage, dans un dossier au nom du fichier.");
    else if (exportation::sansPerte(v))
        note = tr("Sans perte : l'image est gardée telle quelle (très gros fichier).");
    else if (v == QLatin1String("h265") && exportation::materielUtilise(reglages()) == QLatin1String("processeur"))
        note = tr("Sans carte graphique, H.265 n'est pas possible : la vidéo sera en H.264.");
    else if (v == QLatin1String("av1") || v == QLatin1String("vp9"))
        note = tr("Calcul par le processeur : plus lent que la carte graphique.");
    m_notePerte->setText(note);
    m_formVideo->setRowVisible(m_notePerte, !note.isEmpty());
    const QString s = m_son->currentData().toString();
    const bool copie = s == QLatin1String("copie");
    {
        const QSignalBlocker b1(m_canaux), b2(m_debitSon);
        activer(m_canaux, 2, exportation::accepte51(s)); // MP3, DTS : pas de 5.1
        {
            bool possible = !m_codec->currentData().toString().isEmpty(); // fichier vidéo dont un des sons accepte le 5.1
            bool un = false;
            for (int k = 0; k < m_son->count(); ++k)
                un = un || exportation::accepte51(m_son->itemData(k).toString());
            activer(m_canaux, 3, possible && un);
            if (cree51() && !possible)
                m_canaux->setCurrentIndex(0);
        }
        if (canaux() == 6 && !exportation::accepte51(s))
            m_canaux->setCurrentIndex(0);
        // débits acceptés par ce codec : le plus proche du débit choisi
        const int voulu = m_debitSon->count() ? m_debitSon->currentData().toInt() : 320;
        const auto l = exportation::debitsSon(s, canaux());
        m_debitSon->clear();
        int proche = 0;
        for (int i = 0; i < l.size(); ++i) {
            m_debitSon->addItem(tr("%1 kb/s").arg(l[i]), l[i]);
            if (std::abs(l[i] - voulu) < std::abs(l[proche] - voulu))
                proche = i;
        }
        m_debitSon->setCurrentIndex(proche);
    }
    m_formSon->setRowVisible(m_debitSon, exportation::sonCompresse(s));
    const bool cree = cree51() && !s.isEmpty() && !copie;
    m_formSon->setRowVisible(m_methode51, cree);
    m_formSon->setRowVisible(m_ligneArriere, cree);
    m_formSon->setRowVisible(m_pistes51, cree);
    m_formSon->setRowVisible(m_note51, cree);
    if (cree) {
        const QString p = m_pistes51->currentData().toString();
        m_note51->setText(
            p == QLatin1String("20")
                ? tr("La stéréo est lue d'office partout, même sur un ensemble 5.1 : là, il faudra choisir la piste 5.1 dans le lecteur.")
            : p == QLatin1String("seul")
                ? tr("Un appareil stéréo mélange lui-même le 5.1 : tout s'entend, comme dans le son d'origine.")
                : tr("La plupart des lecteurs (Emby…) prennent la piste par défaut, sans regarder vos enceintes. Avec le 5.1 par défaut : "
                     "un ensemble 5.1 joue les six canaux, et un appareil stéréo le mélange lui-même. Rien ne manque : ce mélange redonne le "
                     "son d'origine. La stéréo d'origine reste à choisir dans le lecteur."));
    }
    m_formSon->setRowVisible(m_frequence, !cree && !s.isEmpty() && s != QLatin1String("opus") && !copie);
    m_formSon->setRowVisible(m_canaux, !s.isEmpty() && !copie);
    m_formSon->setRowVisible(m_sonie, !s.isEmpty() && !copie);
    QString noteSon;
    if (copie)
        noteSon = tr("Le son du fichier d'origine (%1) est gardé tel quel, sans être réencodé.").arg(m_codecSon.toUpper());
    else if (s == QLatin1String("ac3") || s == QLatin1String("eac3") || s == QLatin1String("dts"))
        noteSon = tr("Pour un ampli ou une télé : la plupart des navigateurs ne lisent pas ce son.");
    else if (canaux() == 6 && !cree)
        noteSon = tr("Utile si le montage contient des sons 5.1 : un son stéréo reste à l'avant, à gauche et à droite.");
    m_noteSon->setText(noteSon);
    m_formSon->setRowVisible(m_noteSon, !noteSon.isEmpty());
    ajusterTaille();
}

bool DialogueExport::cree51() const
{
    return m_canaux->currentData().toInt() == CREE51;
}

int DialogueExport::canaux() const
{
    return cree51() ? 6 : m_canaux->currentData().toInt();
}

Reglages DialogueExport::reglages() const
{
    Reglages r;
    r.format = m_format->currentData().toString();
    r.video = m_blocVideo->isHidden() && exportation::format(r.format).videos.isEmpty() ? QString()
                                                                                       : m_codec->currentData().toString();
    r.materiel = m_materiel->currentData().toString();
    r.qualite = m_qualite->value();
    r.debit = m_mode->currentIndex() != 0 && exportation::avecQualite(r.video) ? m_debit->value() : 0;
    r.plafond = r.debit > 0 && m_mode->currentIndex() == 2;
    r.variante = m_variante->currentData().toInt();
    r.compression = m_compression->currentData().toInt();
    r.son = m_son->currentData().toString();
    r.debitSon = m_debitSon->currentData().toInt();
    r.frequence = m_frequence->currentData().toInt();
    r.canaux = canaux();
    r.surround = cree51() ? m_methode51->currentData().toString() : QString();
    r.arriere = m_arriere->value();
    r.pistes = m_pistes51->currentData().toString();
    r.sonie = m_sonie->currentData().toInt();
    r.lumiere = m_hdr.possible() ? m_lumiere->currentData().toString() : QString();
    r.dixBits = m_dixBits->isChecked();
    r.cote = m_taille->currentData().toInt();
    r.perso = QSize(m_largeur->value(), m_hauteur->value());
    r.logo = m_logo;
    r.logoX = m_logoX;
    r.logoY = m_logoY;
    r.logoL = m_logoL;
    r.logoOpacite = m_logoOpacite;
    r.logoFondu = m_logoFondu;
    return Reglages::depuis(r.json()); // valeurs rendues sûres
}

// mêmes réglages ; un préréglage HDR vaut pour HDR10 et HLG
static bool pareils(Reglages a, const Reglages &b)
{
    if (!a.lumiere.isEmpty() && !b.lumiere.isEmpty()) {
        a.lumiere = b.lumiere;
        a.video = b.video; // H.265, ou AV1 si ce PC ne sait pas le faire en 10 bits
    }
    return a == b;
}

void DialogueExport::change()
{
    if (m_chargement)
        return;
    m_valeurQualite->setText(QStringLiteral("%1 %").arg(m_qualite->value()));
    // les réglages ne sont plus ceux du préréglage choisi : « Personnalisé »
    auto *item = m_liste->currentItem();
    const QString cle = item ? item->data(Qt::UserRole).toString() : QString();
    if (cle != PERSONNALISE && !pareils(exportation::prereglage(cle).r, reglages())) {
        m_liste->blockSignals(true);
        m_liste->setCurrentRow(0);
        m_liste->blockSignals(false);
    }
    majResume();
}

void DialogueExport::majResume()
{
    dessinerApercu(); // la taille d'exportation a pu changer
    m_valeurQualite->setText(QStringLiteral("%1 %").arg(m_qualite->value()));
    auto *item = m_liste->currentItem();
    const QString cle = item ? item->data(Qt::UserRole).toString() : QString();
    m_supprimer->setEnabled(cle.startsWith(QLatin1String("perso:")));
    const Reglages r = reglages();
    m_description->setText(cle == PERSONNALISE || cle.isEmpty() ? tr("Réglages personnalisés : choisissez le format, "
                                                                     "la vidéo et le son.")
                                                                : exportation::prereglage(cle).description);
    const QSize t = taille();
    const double secondes = m_duree / m_ips;
    const double octets = exportation::tailleEstimee(r, t, m_ips, secondes);
    QStringList lignes;
    lignes << tr("Fichier : %1").arg(QDir::toNativeSeparators(fichier()));
    lignes << exportation::resume(r);
    if (!r.video.isEmpty())
        lignes << tr("Image : %1 × %2, %3 images/s").arg(t.width()).arg(t.height()).arg(QLocale().toString(m_ips, 'g', 4));
    const QString duree = QStringLiteral("%1:%2").arg(int(secondes) / 60).arg(int(secondes) % 60, 2, 10, QLatin1Char('0'));
    lignes << tr("Durée : %1 · taille du fichier : environ %2").arg(duree, QLocale().formattedDataSize(qint64(octets), 1, QLocale::DataSizeTraditionalFormat));
    if (!r.video.isEmpty()) {
        const auto temps = [](double s) {
            const int m = std::max(1, int(std::lround(s / 60)));
            return s < 60 ? tr("moins d'une minute") : m < 60 ? tr("environ %1 min").arg(m)
                                                              : tr("environ %1 h %2").arg(m / 60).arg(m % 60, 2, 10, QLatin1Char('0'));
        };
        const double calcul = exportation::secondesEstimees(r, t, m_duree);
        if (calcul > 0) {
            QString l = tr("Temps de calcul : %1, d'après vos exportations précédentes").arg(temps(calcul));
            if (calcul > 3600 && r.compression > 0) { // trop long : ce que donnerait « Rapide »
                Reglages rapide = r;
                rapide.compression = 0;
                const double x = exportation::secondesEstimees(rapide, t, m_duree);
                l += x > 0 ? tr(" ; en compression « Rapide » : %1").arg(temps(x)) : tr(" ; la compression « Rapide » prend moins de temps");
            }
            lignes << l;
        } else {
            lignes << tr("Temps de calcul : pas encore connu pour ces réglages (retenu après une première exportation)");
        }
    }
    m_resume->setText(lignes.join(QLatin1Char('\n')));
    majAlertes(r, t);
}

void DialogueExport::majAlertes(const Reglages &r, QSize t)
{
    const bool petit = exportation::reduit(m_tailleMontage, t, r);
    if (petit)
        m_texteTaille->setText(tr("Le montage est en %1 × %2, la vidéo exportée sera plus petite : %3 × %4.")
                                   .arg(m_tailleMontage.width()).arg(m_tailleMontage.height()).arg(t.width()).arg(t.height()));
    m_alerteTaille->setVisible(petit);
    const double conseil = exportation::debitConseille(r, t, m_ips);
    if (conseil > 0) {
        m_texteDebit->setText(tr("Débit de %1 Mb/s : trop bas pour %2 × %3, l'image risque d'être abîmée.")
                                  .arg(QLocale().toString(r.debit, 'g', 4)).arg(t.width()).arg(t.height()));
        m_boutonDebit->setText(tr("Mettre %1 Mb/s").arg(QLocale().toString(conseil, 'g', 4)));
        m_boutonDebit->setProperty("debit", conseil);
    }
    m_alerteDebit->setVisible(conseil > 0);

    // pistes : seulement ce qui concerne le fichier demandé (son seul, image sans son…)
    auto noms = [](const QStringList &l) { // trois noms au plus
        return l.size() <= 3 ? l.join(QStringLiteral(", "))
                             : tr("%1… (%2 en tout)").arg(l.mid(0, 3).join(QStringLiteral(", "))).arg(l.size());
    };
    QStringList pistes;
    if (!r.son.isEmpty()) {
        if (m_pistes.aucunSon)
            pistes << tr("Aucun son ne joue dans le montage : le fichier exporté sera muet.");
        if (!m_pistes.coupees.isEmpty())
            pistes << tr("Son coupé, absent de l'exportation : %1.").arg(m_pistes.coupees.join(QStringLiteral(", ")));
        if (!m_pistes.aucunSon && !m_pistes.videosSansSon.isEmpty() && !r.video.isEmpty())
            pistes << tr("Vidéo sans son : %1.").arg(noms(m_pistes.videosSansSon));
        if (!m_pistes.autresSons.isEmpty())
            pistes << tr("Le fichier d'origine a plusieurs pistes de son ; seule celle du montage sera exportée : %1. Pour en "
                         "prendre une autre : clic droit sur le clip > Son > Piste de son du fichier.")
                          .arg(noms(m_pistes.autresSons));
    }
    if (!r.video.isEmpty() && !m_pistes.masquees.isEmpty())
        pistes << tr("Piste masquée, absente de l'exportation : %1.").arg(m_pistes.masquees.join(QStringLiteral(", ")));
    m_textePistes->setText(pistes.join(QLatin1Char('\n')));
    m_alertePistes->setVisible(!pistes.isEmpty());
}

void DialogueExport::setPistes(const ControlePistes &c)
{
    m_pistes = c;
    majResume();
}

QString DialogueExport::nomExport() const
{
    auto *item = m_liste->currentItem();
    const QString cle = item ? item->data(Qt::UserRole).toString() : QString();
    QString nom = cle.isEmpty() || cle == PERSONNALISE
                      ? exportation::resume(reglages()).section(QStringLiteral(" · "), 0, 1)
                      : exportation::prereglage(cle).nom;
    if (!reglages().video.isEmpty()) { // taille et cadence montrées dans la file (chrypox, 06/12/2026)
        const QSize t = taille();
        nom += QStringLiteral(" · %1 × %2 · ").arg(t.width()).arg(t.height())
               + tr("%1 i/s").arg(QLocale().toString(m_ips, 'g', 4));
    }
    return nom;
}

bool DialogueExport::tailleDuMontage() const
{
    return taille() == m_tailleMontage;
}

QSize DialogueExport::taille() const
{
    return exportation::tailleExport(m_tailleMontage, m_rapport, reglages());
}

QStringList DialogueExport::proprietes() const
{
    return exportation::proprietes(reglages(), taille(), m_ips) + (reglages().lumiere.isEmpty() ? QStringList() : m_hdr.proprietes()) + (m_artiste->isEnabled() ? etiquettes::proprietes(infos()) : QStringList());
}

void DialogueExport::setApercu(const QString &montage, int position)
{
    m_profilApercu = std::make_shared<Mlt::Profile>();
    m_apercu = std::make_shared<Mlt::Producer>(*m_profilApercu, "xml", montage.toUtf8().constData());
    if (!m_apercu->is_valid()) {
        m_apercu.reset();
        return;
    }
    const int duree = std::max(1, m_apercu->get_playtime());
    const QSignalBlocker b(m_curseur);
    m_curseur->setRange(0, duree - 1);
    m_curseur->setValue(std::clamp(position, 0, duree - 1));
    m_curseur->setEnabled(true);
    rendreApercu();
}

void DialogueExport::rendreApercu()
{
    if (!m_apercu)
        return;
    const int pos = m_curseur->value();
    m_apercu->seek(pos);
    std::unique_ptr<Mlt::Frame> f(m_apercu->get_frame());
    if (f) {
        mlt_image_format format = mlt_image_rgba;
        const int L = m_profilApercu->width(), H = m_profilApercu->height();
        int l = std::min(L, 960); // image réduite : rapide, assez fine pour l'aperçu
        int h = std::max(2, int(std::lround(double(H) * l / std::max(1, L))) & ~1);
        f->set("consumer.rescale", "bilinear");
        if (const uint8_t *o = f->get_image(format, l, h); o && format == mlt_image_rgba)
            m_trame = QImage(o, l, h, l * 4, QImage::Format_RGBA8888).copy();
    }
    const double ips = m_ips > 0 ? m_ips : 25;
    m_temps->setText(temps::code(pos, ips) + QStringLiteral(" / ") + temps::code(m_curseur->maximum() + 1, ips));
    dessinerApercu();
}

DialogueExport::~DialogueExport()
{
    // les éléments détruits après ce destructeur envoient encore des événements : plus de surveillance
    if (m_image)
        m_image->removeEventFilter(this);
    if (m_curseur)
        m_curseur->removeEventFilter(this);
    if (m_minuterieLecture)
        m_minuterieLecture->stop();
}

void DialogueExport::lireOuPause()
{
    if (!m_apercu)
        return;
    if (m_minuterieLecture->isActive()) {
        m_minuterieLecture->stop();
    } else {
        if (m_curseur->value() >= m_curseur->maximum())
            m_curseur->setValue(0);
        m_departLecture = m_curseur->value();
        m_horlogeLecture.start();
        m_minuterieLecture->start();
    }
    m_lecture->setIcon(icones::icone(m_minuterieLecture->isActive() ? "pause" : "lecture", 28));
}

void DialogueExport::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    ajusterTaille();
}

void DialogueExport::ajusterTaille()
{
    // agrandie juste ce qu'il faut pour voir tous les réglages sans faire défiler (chrypox, 06/12/2026) ; aussi
    // quand un format ou un codec fait apparaître des lignes
    QTimer::singleShot(0, this, [this] {
        if (!isVisible())
            return;
        if (!m_defile || !m_defile->widget())
            return;
        const QSize voulu = m_defile->widget()->sizeHint(), place = m_defile->viewport()->size();
        const int dl = std::max(0, voulu.width() - place.width()), dh = std::max(0, voulu.height() - place.height());
        if (!dl && !dh)
            return;
        QSize t = size() + QSize(dl, dh + (dh ? 4 : 0));
        QRect ecran = screen() ? screen()->availableGeometry() : QRect();
        if (ecran.isValid())
            t = t.boundedTo(ecran.size() - (frameGeometry().size() - size()));
        resize(t);
        if (ecran.isValid()) { // reste dans l'écran
            QRect g = frameGeometry();
            g.moveCenter(ecran.center());
            move(g.topLeft());
        }
    });
}

bool DialogueExport::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_image && e->type() == QEvent::Resize)
        dessinerApercu();
    if (o == m_curseur && e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Space) {
        lireOuPause();
        return true;
    }
    if (o == m_curseur && e->type() == QEvent::MouseButtonPress && m_minuterieLecture->isActive())
        lireOuPause(); // on reprend la main : la lecture s'arrête
    return QDialog::eventFilter(o, e);
}

void DialogueExport::dessinerApercu()
{
    if (!m_image || m_trame.isNull())
        return;
    const QSize zone = m_image->size();
    if (zone.width() < 8 || zone.height() < 8)
        return;
    QSize t = taille();
    if (t.isEmpty() || !t.isValid())
        t = m_trame.size();
    const QSize cadre = t.scaled(zone, Qt::KeepAspectRatio); // l'image exportée
    QPixmap p(cadre);
    p.fill(Qt::black);
    QPainter pe(&p);
    pe.setRenderHint(QPainter::SmoothPixmapTransform);
    const QSize montage = m_trame.size().scaled(cadre, Qt::KeepAspectRatio); // montage ajusté (bandes noires)
    pe.drawImage(QRect(QPoint((cadre.width() - montage.width()) / 2, (cadre.height() - montage.height()) / 2), montage), m_trame);
    if (!m_logoImage.isNull()) {
        const double l = m_logoL * cadre.width();
        pe.setOpacity(m_logoOpacite / 100.0);
        pe.drawImage(QRectF(m_logoX * cadre.width(), m_logoY * cadre.height(), l, l * m_logoImage.height() / m_logoImage.width()),
                     m_logoImage);
    }
    pe.end();
    m_image->setPixmap(p);
}

void DialogueExport::setFichierOrigine(const QString &chemin)
{
    m_origine = chemin;
    m_boutonOrigine->setEnabled(!chemin.isEmpty());
    m_boutonOrigine->setToolTip(chemin.isEmpty() ? QString()
                                                 : tr("Reprendre le format, les codecs, le débit, le son et la taille de :\n%1")
                                                       .arg(QFileInfo(chemin).fileName()));
}

etiquettes::Infos DialogueExport::infos() const
{
    // gardées pour le projet même si ce format ne peut pas les porter
    return {m_artiste->text().trimmed(), m_titre->text().trimmed(), m_annee->text().trimmed()};
}

void DialogueExport::setInfos(const etiquettes::Infos &i)
{
    m_artiste->setText(i.artiste);
    m_titre->setText(i.titre);
    m_annee->setText(i.annee);
}

void DialogueExport::setNom(const QString &nom)
{
    if (!nom.trimmed().isEmpty())
        m_nom->setText(nom.trimmed());
}

QString DialogueExport::fichier() const
{
    QString nom = m_nom->text().trimmed();
    static const QString interdits = QStringLiteral("<>:\"/\\|?*%");
    for (QChar &c : nom)
        if (interdits.contains(c))
            c = QLatin1Char('-');
    const Reglages r = reglages();
    const QString ext = QLatin1Char('.') + exportation::extension(r);
    if (nom.endsWith(ext, Qt::CaseInsensitive))
        nom.chop(ext.size());
    const QDir d(QDir::fromNativeSeparators(m_dossier->text().trimmed()));
    if (exportation::suiteImages(r)) // un dossier au nom du fichier, une image par fichier
        return QDir(d.filePath(nom)).filePath(nom + QStringLiteral("_%05d") + ext);
    return d.filePath(nom + ext);
}

void DialogueExport::enregistrerPrereglage()
{
    bool ok = false;
    const QString nom = QInputDialog::getText(this, tr("Enregistrer le préréglage"), tr("Nom du préréglage :"),
                                              QLineEdit::Normal, QString(), &ok)
                            .trimmed();
    if (!ok || nom.isEmpty())
        return;
    for (const auto &p : exportation::mesPrereglages())
        if (p.nom.compare(nom, Qt::CaseInsensitive) == 0
            && QMessageBox::question(this, windowTitle(), tr("Le préréglage « %1 » existe déjà. Le remplacer ?").arg(p.nom))
                   != QMessageBox::Yes)
            return;
    const Reglages r = reglages();
    exportation::enregistrerPrereglage(nom, r);
    remplirListe(QStringLiteral("perso:") + nom);
    majResume();
}

void DialogueExport::supprimerPrereglage()
{
    auto *item = m_liste->currentItem();
    if (!item || !item->data(Qt::UserRole).toString().startsWith(QLatin1String("perso:")))
        return;
    if (QMessageBox::question(this, windowTitle(), tr("Supprimer le préréglage « %1 » ?").arg(item->text()))
        != QMessageBox::Yes)
        return;
    exportation::supprimerPrereglage(item->text());
    remplirListe(PERSONNALISE);
    majResume();
}

void DialogueExport::setRetouche(bool possible)
{
    m_boutonRetouche->setVisible(possible);
}

void DialogueExport::modifierTache(const Reglages &r, const QString &fichier, const QString &prereglage)
{
    setWindowTitle(tr("Modifier l'exportation"));
    charger(r);
    choisirLumiere(r.lumiere);
    // préréglage d'origine s'il existe encore avec ces réglages, sinon « Personnalisé »
    for (const exportation::Prereglage &p : exportation::prereglages())
        if (p.nom == prereglage && pareils(p.r, r)) {
            remplirListe(p.cle);
            break;
        }
    QString f = QDir::fromNativeSeparators(fichier);
    QFileInfo fi(f);
    if (exportation::suiteImages(r)) // dossier au nom du fichier, images « nom_00001.png »
        fi = QFileInfo(fi.absolutePath());
    m_dossier->setText(QDir::toNativeSeparators(fi.absolutePath()));
    m_nom->setText(exportation::suiteImages(r) ? fi.fileName() : fi.completeBaseName());
    majResume();
}

QString DialogueExport::nomLibre(const QString &nom) const
{
    const QString base = m_nom->text().trimmed();
    QStringList pris;
    for (const QString &f : m_enFile)
        pris << QDir::cleanPath(f).toLower();
    for (int n = 2; n < 1000; ++n) {
        m_nom->setText(QStringLiteral("%1 (%2)").arg(nom).arg(n));
        const QString f = fichier();
        if (!pris.contains(QDir::cleanPath(f).toLower()) && !QFileInfo::exists(f))
            return m_nom->text();
    }
    m_nom->setText(base);
    return base;
}

void DialogueExport::accept()
{
    if (m_nom->text().trimmed().isEmpty()) {
        m_nom->setFocus();
        return;
    }
    // même fichier qu'une exportation de la file pas encore finie : l'une écraserait l'autre
    {
        QStringList pris;
        for (const QString &f : m_enFile)
            pris << QDir::cleanPath(f).toLower();
        if (pris.contains(QDir::cleanPath(fichier()).toLower())) {
            QMessageBox q(QMessageBox::Warning, windowTitle(),
                          tr("Une exportation de la file porte déjà ce nom :\n%1\n\nElles écriraient le même fichier.")
                              .arg(QDir::toNativeSeparators(fichier())),
                          QMessageBox::NoButton, this);
            QPushButton *renommer = q.addButton(tr("Renommer automatiquement"), QMessageBox::AcceptRole);
            QPushButton *remplacer = q.addButton(tr("Garder ce nom"), QMessageBox::DestructiveRole);
            q.addButton(tr("Changer le nom moi-même"), QMessageBox::RejectRole);
            q.setDefaultButton(renommer);
            q.exec();
            if (q.clickedButton() == renommer) {
                QString nom = m_nom->text().trimmed();
                static const QRegularExpression suffixe(QStringLiteral("\\s\\(\\d+\\)$"));
                nom.remove(suffixe);
                nomLibre(nom);
            } else if (q.clickedButton() != remplacer) {
                m_nom->setFocus();
                m_nom->selectAll();
                return;
            }
        }
    }
    const Reglages r = reglages();
    if (r.surround == QLatin1String("ia") && m_modeleVoix && !m_modeleVoix())
        return;
    const QString dossier = QFileInfo(fichier()).absolutePath();
    // pistes image masquées qui portent des clips : le petit message de la fenêtre se rate, on redemande ici
    if (!r.video.isEmpty() && !m_pistes.masquees.isEmpty()) {
        QMessageBox q(QMessageBox::Warning, windowTitle(),
                      tr("Piste masquée : %1.").arg(m_pistes.masquees.join(QStringLiteral(", "))), QMessageBox::NoButton, this);
        q.setObjectName("question_masquees");
        q.setInformativeText(tr("Ce qu'elle contient ne sera pas dans le fichier exporté.\n\nPour la montrer : revenez au montage et cliquez sur l'œil de la piste."));
        QPushButton *exporter = q.addButton(tr("Exporter quand même"), QMessageBox::AcceptRole);
        QPushButton *revenir = q.addButton(tr("Revenir"), QMessageBox::RejectRole);
        q.setDefaultButton(revenir);
        q.exec();
        if (q.clickedButton() != exporter)
            return;
    }
    if (r.cote == -3 && (m_largeur->value() < 16 || m_hauteur->value() < 16))
        return;
    if (exportation::suiteImages(r) && QDir(dossier).exists()
        && !QDir(dossier).entryList({QStringLiteral("*.png")}, QDir::Files).isEmpty()
        && QMessageBox::question(this, windowTitle(),
                                 tr("Le dossier contient déjà des images :\n%1\n\nLes remplacer ?")
                                     .arg(QDir::toNativeSeparators(dossier)))
               != QMessageBox::Yes)
        return;
    if (!QDir().mkpath(dossier)) {
        QMessageBox::warning(this, windowTitle(), tr("Impossible de créer le dossier :\n%1")
                                                      .arg(QDir::toNativeSeparators(dossier)));
        return;
    }
    if (!exportation::suiteImages(r) && QFileInfo::exists(fichier())
        && QMessageBox::question(this, windowTitle(),
                                 tr("Le fichier existe déjà :\n%1\n\nLe remplacer ?")
                                     .arg(QDir::toNativeSeparators(fichier())))
               != QMessageBox::Yes)
        return;
    QSettings reglages;
    auto *item = m_liste->currentItem();
    reglages.setValue("export/prereglage", item ? item->data(Qt::UserRole).toString() : PERSONNALISE);
    reglages.setValue("export/reglages", QJsonDocument(r.json()).toJson(QJsonDocument::Compact));
    reglages.remove("export/taille"); // ancien réglage, remplacé par export/reglages
    dossiers::regler(dossiers::Genre::Exportations,
                     exportation::suiteImages(r) ? QFileInfo(dossier).absolutePath() : dossier);
    QDialog::accept();
}
