#include "dialogue_bandeau.h"

#include "editeur_titre.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QSvgRenderer>
#include <QVBoxLayout>

#include <thread>

#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.h>

#pragma comment(lib, "windowsapp")

namespace logo {

namespace {
// Première page d'un PDF (les fichiers .ai d'Illustrator en contiennent un), dessinée par Windows, fond transparent.
QImage lirePdf(const QString &chemin)
{
    QImage im;
    std::thread fil([&] { // à part : les attentes de Windows sont interdites dans le fil de la fenêtre
        try {
            namespace s = winrt::Windows::Storage;
            winrt::init_apartment();
            const auto fichier = s::StorageFile::GetFileFromPathAsync(
                                     winrt::hstring(QDir::toNativeSeparators(chemin).toStdWString())).get();
            const auto doc = winrt::Windows::Data::Pdf::PdfDocument::LoadFromFileAsync(fichier).get();
            const auto page = doc.GetPage(0);
            const double l = page.Size().Width, h = page.Size().Height;
            winrt::Windows::Data::Pdf::PdfPageRenderOptions options;
            options.BackgroundColor(winrt::Windows::UI::Color{0, 255, 255, 255});
            if (l >= h)
                options.DestinationWidth(1600);
            else
                options.DestinationHeight(1600);
            s::Streams::InMemoryRandomAccessStream flux;
            page.RenderToStreamAsync(flux, options).get();
            QByteArray o(qsizetype(flux.Size()), Qt::Uninitialized);
            s::Streams::DataReader lecteur(flux.GetInputStreamAt(0));
            lecteur.LoadAsync(uint32_t(o.size())).get();
            lecteur.ReadBytes(winrt::array_view<uint8_t>(reinterpret_cast<uint8_t *>(o.data()), uint32_t(o.size())));
            im.loadFromData(o);
        } catch (...) {
        }
    });
    fil.join();
    return im;
}
} // namespace

QImage lire(const QString &chemin)
{
    const QString ext = QFileInfo(chemin).suffix().toLower();
    if (ext == QLatin1String("ai") || ext == QLatin1String("pdf"))
        return lirePdf(QFileInfo(chemin).absoluteFilePath());
    if (ext == QLatin1String("svg") || ext == QLatin1String("svgz")) {
        QSvgRenderer svg(chemin);
        if (!svg.isValid() || svg.defaultSize().isEmpty())
            return {};
        QImage im(svg.defaultSize().scaled(1200, 1200, Qt::KeepAspectRatio), QImage::Format_ARGB32_Premultiplied);
        im.fill(Qt::transparent);
        QPainter p(&im);
        svg.render(&p);
        p.end();
        return im;
    }
    QImageReader r(chemin);
    r.setAutoTransform(true);
    r.setDecideFormatFromContent(true);
    return r.read();
}

QByteArray choisir(QWidget *parent)
{
    auto tr = [](const char *t) { return QCoreApplication::translate("logo", t); };
    const QString chemin = QFileDialog::getOpenFileName(
        parent, tr("Choisir le logo"), QSettings().value("titres/dossier_logo", QDir::homePath()).toString(),
        tr("Logos (*.png *.svg *.svgz *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff *.ai *.pdf)"));
    if (chemin.isEmpty())
        return {};
    QSettings().setValue("titres/dossier_logo", QFileInfo(chemin).absolutePath());
    const QByteArray o = titres::logoPng(lire(chemin));
    if (o.isEmpty())
        QMessageBox::warning(parent, tr("Choisir le logo"),
                             tr("Ce fichier ne se lit pas. Choisissez une image PNG, SVG, JPEG ou WebP, ou un fichier "
                                "AI enregistré avec la compatibilité PDF."));
    return o;
}

} // namespace logo

DialogueBandeau::DialogueBandeau(const QString &nomVideo, QSize taille, QWidget *parent)
    : QDialog(parent)
    , m_titre(titres::parDefaut(QStringLiteral("clip")))
    , m_taille(taille)
{
    setWindowTitle(tr("Bandeau artiste et titre"));
    auto *v = new QVBoxLayout(this);
    const int em = fontMetrics().horizontalAdvance(QLatin1Char('M')), ligne = fontMetrics().lineSpacing();

    m_apercu = new QLabel(this);
    m_apercu->setAlignment(Qt::AlignCenter);
    m_apercu->setFixedSize(em * 44, em * 13);
    v->addWidget(m_apercu, 0, Qt::AlignHCenter);
    m_apercu->setToolTip(tr("Cliquer pour revoir l'animation"));
    m_apercu->setCursor(Qt::PointingHandCursor);
    m_apercu->installEventFilter(this);
    m_origine = new QLabel(tr("Style refait d'après un modèle d'Envato Elements"), this);
    m_origine->setObjectName("discret");
    v->addWidget(m_origine, 0, Qt::AlignHCenter);
    m_style = new QComboBox(this);
    for (const auto &s : titres::stylesClip())
        m_style->addItem(s.nom, s.cle);
    m_style->setCurrentIndex(std::max(0, m_style->findData(m_titre.styleClip)));
    connect(m_style, &QComboBox::activated, this, [this] {
        titres::reglerStyleClip(m_titre, m_style->currentData().toString());
        majStyle();
        majApercu();
        jouer();
    });
    m_lecture.setInterval(40);
    m_lecture.setTimerType(Qt::PreciseTimer);
    connect(&m_lecture, &QTimer::timeout, this, [this] { // une machine lente saute des images
        const int i = int(m_depuis.elapsed() / 40);
        if (i >= 180)
            m_lecture.stop();
        dessinerApercu(i >= 180 ? 90 : i);
    });

    QString artiste, nom, annee;
    titres::lireNomClip(nomVideo, artiste, nom, annee);
    m_artiste = new QLineEdit(artiste, this);
    m_nom = new QLineEdit(nom, this);
    m_annee = new QLineEdit(annee, this);
    m_annee->setMaxLength(20);
    m_annee->setPlaceholderText(tr("facultatif"));
    auto *f = new QFormLayout;
    f->setVerticalSpacing(8);
    f->addRow(tr("Style"), m_style);
    f->addRow(tr("Artiste"), m_artiste);
    f->addRow(tr("Titre"), m_nom);
    f->addRow(tr("Année"), m_annee);
    v->addLayout(f);

    v->addSpacing(ligne / 2);
    auto *section = new QLabel(tr("OPTIONS (gardées pour la prochaine fois)"), this);
    section->setObjectName("titre_section");
    v->addWidget(section);
    auto *o = m_options = new QFormLayout;
    o->setVerticalSpacing(8);
    m_choisirLogo = new QPushButton(tr("Choisir le logo…"), this);
    m_choisirLogo->setToolTip(tr("PNG, SVG, JPEG, WebP, AI ou PDF. Quelle que soit sa taille, le logo est ramené dans sa "
                                 "zone du bandeau, sans être déformé."));
    m_enleverLogo = new QPushButton(tr("Enlever"), this);
    m_etatLogo = new QLabel(this);
    auto *ll = new QHBoxLayout;
    ll->setSpacing(8);
    ll->addWidget(m_choisirLogo);
    ll->addWidget(m_enleverLogo);
    ll->addWidget(m_etatLogo, 1);
    o->addRow(tr("Logo"), ll);
    m_arrivee = new QComboBox(this);
    m_effet = new QComboBox(this);
    for (const auto &a : titres::arriveesLogo())
        m_arrivee->addItem(a.nom, a.cle);
    for (const auto &e : titres::effetsLogo())
        m_effet->addItem(e.nom, e.cle);
    m_arrivee->setCurrentIndex(std::max(0, m_arrivee->findData(m_titre.arriveeLogo)));
    m_effet->setCurrentIndex(std::max(0, m_effet->findData(m_titre.effetLogo)));
    m_arriveeTexte = new QComboBox(this);
    m_effetTexte = new QComboBox(this);
    for (const auto &a : titres::arriveesTexte())
        m_arriveeTexte->addItem(a.nom, a.cle);
    for (const auto &e : titres::effetsTexte())
        m_effetTexte->addItem(e.nom, e.cle);
    m_arriveeTexte->setCurrentIndex(std::max(0, m_arriveeTexte->findData(m_titre.arriveeTexte)));
    m_effetTexte->setCurrentIndex(std::max(0, m_effetTexte->findData(m_titre.effetTexte)));
    m_couleurEffet = new QPushButton(this);
    m_couleurEffet->setFixedSize(ligne * 2 + 12, ligne + 12);
    m_couleurEffet->setToolTip(tr("Choisir la couleur"));
    connect(m_couleurEffet, &QPushButton::clicked, this, [this] {
        const QColor n = QColorDialog::getColor(m_titre.couleurEffet, this, tr("Choisir la couleur"));
        if (n.isValid())
            m_titre.couleurEffet = n;
        majApercu();
    });
    // arrivée et effet sur une même ligne
    auto cote = [&](QWidget *a, QWidget *b, QWidget *c) {
        auto *boite = new QWidget(this);
        auto *q = new QHBoxLayout(boite);
        q->setContentsMargins(0, 0, 0, 0);
        q->setSpacing(8);
        q->addWidget(a, 1);
        auto *e = new QLabel(tr("Effet"), this);
        q->addWidget(e);
        q->addWidget(b, 1);
        if (c)
            q->addWidget(c);
        return boite;
    };
    for (auto *c : {m_arrivee, m_effet, m_arriveeTexte, m_effetTexte}) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(10);
    }
    o->addRow(tr("Arrivée du logo"), m_ligneArriveeLogo = cote(m_arrivee, m_effet, nullptr));
    o->addRow(tr("Arrivée du texte"), m_ligneArriveeTexte = cote(m_arriveeTexte, m_effetTexte, m_couleurEffet));
    auto *lc = new QHBoxLayout;
    lc->setSpacing(8);
    const QString noms[6] = {tr("Barres"), tr("Titre"), tr("Artiste"), tr("Épaisseur du logo"), tr("Contour du logo"),
                             tr("Deuxième couleur")};
    auto *ll2 = new QHBoxLayout;
    ll2->setSpacing(8);
    for (int i : {0, 1, 2, 5, 3, 4}) {
        QHBoxLayout *rangee = i < 3 ? lc : ll2;
        auto *b = m_couleurs[i] = new QPushButton(this);
        b->setFixedSize(ligne * 2 + 12, ligne + 12);
        b->setToolTip(tr("Choisir la couleur"));
        rangee->addWidget(m_nomsCouleurs[i] = new QLabel(noms[i], this));
        rangee->addWidget(b);
        rangee->addSpacing(em);
        connect(b, &QPushButton::clicked, this, [this, i] {
            QColor &c = i == 0   ? m_titre.couleurBarre
                        : i == 1 ? m_titre.couleur
                        : i == 2 ? m_titre.couleurArtiste
                        : i == 3 ? m_titre.couleurTranche
                        : i == 4 ? m_titre.couleurLisere
                                 : m_titre.couleurClip2;
            const QColor n = QColorDialog::getColor(c, this, tr("Choisir la couleur"),
                                                    i == 4 ? QColorDialog::ShowAlphaChannel : QColorDialog::ColorDialogOptions());
            if (n.isValid())
                c = n;
            majApercu();
        });
    }
    lc->addStretch();
    ll2->addStretch();
    o->addRow(tr("Couleurs"), lc);
    o->addRow(QString(), ll2);
    m_police = new QFontComboBox(this);
    m_police->setCurrentFont(QFont(m_titre.police));
    m_gras = new QCheckBox(tr("Gras"), this);
    m_gras->setChecked(m_titre.gras);
    m_ombre = new QCheckBox(tr("Ombre"), this);
    m_ombre->setChecked(m_titre.ombre);
    auto *lp = new QHBoxLayout;
    lp->setSpacing(8);
    lp->addWidget(m_police, 1);
    lp->addWidget(m_gras);
    lp->addWidget(m_ombre);
    o->addRow(tr("Police"), lp);
    m_partTitre = EditeurTitre::casePart(this);
    m_partTitre->setValue(m_titre.partTitre);
    m_partArtiste = EditeurTitre::casePart(this);
    m_partArtiste->setValue(m_titre.partArtiste);
    auto *lt = new QHBoxLayout;
    lt->setSpacing(8);
    lt->addWidget(new QLabel(tr("Titre et année"), this));
    lt->addWidget(m_partTitre, 1);
    lt->addSpacing(em);
    lt->addWidget(new QLabel(tr("Artiste"), this));
    lt->addWidget(m_partArtiste, 1);
    o->addRow(tr("Taille"), lt);
    v->addLayout(o);

    auto *boutons = new QDialogButtonBox(this);
    auto *ajouter = boutons->addButton(tr("Ajouter"), QDialogButtonBox::AcceptRole);
    ajouter->setDefault(true);
    ajouter->setMinimumWidth(em * 9);
    boutons->addButton(tr("Annuler"), QDialogButtonBox::RejectRole);
    v->addSpacing(ligne / 2);
    v->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::accepted, this, &DialogueBandeau::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &DialogueBandeau::reject);

    for (auto *e : {m_artiste, m_nom, m_annee})
        connect(e, &QLineEdit::textChanged, this, &DialogueBandeau::lire);
    connect(m_police, &QFontComboBox::currentFontChanged, this, &DialogueBandeau::lire);
    for (auto *q : {m_partTitre, m_partArtiste})
        connect(q, &QSpinBox::valueChanged, this, &DialogueBandeau::lire);
    for (auto *c : {m_gras, m_ombre})
        connect(c, &QCheckBox::toggled, this, &DialogueBandeau::lire);
    for (auto *c : {m_arrivee, m_effet, m_arriveeTexte, m_effetTexte})
        connect(c, &QComboBox::activated, this, &DialogueBandeau::lire);
    connect(m_choisirLogo, &QPushButton::clicked, this, [this] {
        if (const QByteArray o = logo::choisir(this); !o.isEmpty()) {
            m_titre.logo = o;
            majApercu();
        }
    });
    connect(m_enleverLogo, &QPushButton::clicked, this, [this] {
        m_titre.logo.clear();
        majApercu();
    });
    majStyle();
    lire();
    m_artiste->setFocus();
}

void DialogueBandeau::lire()
{
    m_titre.sousTexte = m_artiste->text();
    m_titre.texte = m_nom->text();
    m_titre.annee = m_annee->text();
    m_titre.police = m_police->currentFont().family();
    m_titre.gras = m_gras->isChecked();
    m_titre.ombre = m_ombre->isChecked();
    m_titre.partTitre = m_partTitre->value();
    m_titre.partArtiste = m_partArtiste->value();
    m_titre.arriveeLogo = m_arrivee->currentData().toString();
    m_titre.effetLogo = m_effet->currentData().toString();
    m_titre.arriveeTexte = m_arriveeTexte->currentData().toString();
    m_titre.effetTexte = m_effetTexte->currentData().toString();
    majApercu();
}

void DialogueBandeau::majStyle()
{
    const bool aNous = !m_titre.styleClip.isEmpty(); // deux couleurs, et leurs propres arrivées
    m_origine->setText(aNous ? QString() : tr("Style refait d'après un modèle d'Envato Elements"));
    m_options->setRowVisible(m_ligneArriveeLogo, !aNous);
    m_options->setRowVisible(m_ligneArriveeTexte, !aNous);
    m_nomsCouleurs[0]->setText(aNous ? tr("Première couleur") : tr("Barres"));
    for (int i : {3, 4, 5}) {
        m_nomsCouleurs[i]->setVisible(aNous == (i == 5));
        m_couleurs[i]->setVisible(aNous == (i == 5));
    }
}

void DialogueBandeau::jouer()
{
    if (!qEnvironmentVariableIsEmpty("PIXANE_CAPTURE")) // captures : toujours la même image
        return;
    m_depuis.start();
    m_lecture.start();
}

void DialogueBandeau::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    jouer();
}

bool DialogueBandeau::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_apercu && e->type() == QEvent::MouseButtonPress)
        jouer();
    return QDialog::eventFilter(o, e);
}

void DialogueBandeau::majApercu()
{
    const QColor couleurs[6] = {m_titre.couleurBarre, m_titre.couleur, m_titre.couleurArtiste, m_titre.couleurTranche,
                                m_titre.couleurLisere, m_titre.couleurClip2};
    for (int i = 0; i < 6; ++i)
        EditeurTitre::peindreBouton(m_couleurs[i], couleurs[i]);
    EditeurTitre::peindreBouton(m_couleurEffet, m_titre.couleurEffet);
    m_couleurEffet->setEnabled(!m_titre.effetTexte.isEmpty());
    m_enleverLogo->setEnabled(!m_titre.logo.isEmpty());
    m_etatLogo->setText(m_titre.logo.isEmpty()                        ? tr("aucun")
                        : m_titre.logo == titres::logoExemple() ? tr("logo d'exemple")
                                                                : QString());
    if (!m_lecture.isActive())
        dessinerApercu(90);
}

void DialogueBandeau::dessinerApercu(int numero)
{
    // le bas de l'image, au milieu du bandeau, sur un fond de vidéo neutre
    Titre t = m_titre;
    if (t.texte.isEmpty() && t.sousTexte.isEmpty()) {
        t.texte = tr("Titre du morceau");
        t.sousTexte = tr("Artiste");
    }
    const double dpr = devicePixelRatioF();
    const QSize s = m_apercu->size() * dpr;
    const QSize image(s.width() * 2, int(s.width() * 2 * 9 / 16.0));
    const QImage im = titres::apercu(t, image, 25, 180, numero);
    QPixmap pm(s);
    QLinearGradient g(0, 0, s.width(), s.height());
    g.setColorAt(0, QColor(0x4a, 0x51, 0x60));
    g.setColorAt(1, QColor(0x2a, 0x2e, 0x38));
    QPainter p(&pm);
    p.fillRect(pm.rect(), g);
    // deux tiers de la largeur de l'image : le bandeau se voit en grand
    const double z = s.width() / (image.width() * 0.62);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(0, s.height() - image.height() * z * 0.99, image.width() * z, image.height() * z), im);
    p.end();
    pm.setDevicePixelRatio(dpr);
    m_apercu->setPixmap(pm);
}

void DialogueBandeau::accept()
{
    titres::garderOptionsClip(m_titre);
    QDialog::accept();
}
