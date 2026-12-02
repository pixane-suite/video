#include "dialogue_modeles.h"

#include "champs_modele.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSpinBox>
#include <QThread>
#include <QThreadPool>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// fond de vidéo neutre, comme dans la fenêtre du bandeau
void peindreFond(QPainter &p, const QRect &r)
{
    QLinearGradient g(r.topLeft(), r.bottomRight());
    g.setColorAt(0, QColor(0x4a, 0x51, 0x60));
    g.setColorAt(1, QColor(0x2a, 0x2e, 0x38));
    p.fillRect(r, g);
}

// vignette : la partie occupée par le titre
QPixmap vignette(const Titre &t, QSize s, double dpr)
{
    // un moment où tout est arrivé
    const int duree = t.estModele() ? int(modeles::secondes(t) * 25) : 150;
    const int image = t.estModele() ? std::min(duree / 2, int(modeles::dureeEntree(t)) + 6) : 60;
    const QImage im = titres::apercu(t, QSize(960, 540), 25, duree, image);
    QPixmap pm(s * dpr);
    QPainter p(&pm);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    peindreFond(p, pm.rect());
    int x0 = im.width(), y0 = im.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < im.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x)
            if (qAlpha(l[x]) > 16) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = y;
            }
    }
    if (x1 >= x0) {
        const QRect r(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
        QSizeF q = QSizeF(r.size()).scaled(QSizeF(pm.size()) * 0.86, Qt::KeepAspectRatio);
        p.drawImage(QRectF(QPointF(pm.width() - q.width(), pm.height() - q.height()) / 2, q), im, r);
    }
    p.end();
    pm.setDevicePixelRatio(dpr);
    return pm;
}

} // namespace

DialogueModeles::DialogueModeles(const QString &nomVideo, QSize taille, double ips, QWidget *parent)
    : QDialog(parent)
    , m_nomVideo(nomVideo)
    , m_taille(taille)
    , m_ips(ips > 0 ? ips : 25)
{
    setWindowTitle(tr("Modèles de titres"));
    const int em = fontMetrics().horizontalAdvance(QLatin1Char('M')), ligne = fontMetrics().lineSpacing();

    m_liste = new QListWidget(this);
    m_liste->setIconSize(QSize(em * 15, em * 6));
    m_liste->setViewMode(QListView::IconMode);
    m_liste->setMovement(QListView::Static);
    m_liste->setResizeMode(QListView::Adjust);
    m_liste->setWordWrap(true);
    m_liste->setSpacing(6);
    m_liste->setGridSize(QSize(em * 17, em * 6 + ligne * 3));
    m_liste->setFixedWidth(em * 18 + 30);
    m_famille = new QComboBox(this);
    m_famille->setFixedWidth(em * 18 + 30);
    connect(m_famille, &QComboBox::activated, this, &DialogueModeles::filtrer);

    m_apercu = new QLabel(this);
    m_apercu->setAlignment(Qt::AlignCenter);
    m_apercu->setFixedSize(em * 40, em * 40 * 9 / 16);

    m_champs = new ChampsModele(this);
    m_police = new QFontComboBox(this);
    m_police->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_police->setMinimumContentsLength(10);
    m_gras = new QCheckBox(tr("Gras"), this);
    m_ombre = new QCheckBox(tr("Ombre"), this);
    m_tailleTitre = new QSpinBox(this);
    m_tailleTitre->setRange(10, 400);
    m_grille = new QWidget(this);
    auto *grille = new QGridLayout(m_grille);
    grille->setContentsMargins(0, 0, 0, 0);
    grille->setSpacing(3);
    m_grille->setStyleSheet(QStringLiteral(
        "QToolButton { border: 1px solid palette(mid); border-radius: 4px; background: transparent; }"
        "QToolButton:hover { border-color: palette(highlight); }"
        "QToolButton:checked { background: palette(highlight); border-color: palette(highlight); }"));
    const QString noms[9] = {tr("En haut à gauche"), tr("En haut"),   tr("En haut à droite"),
                             tr("À gauche"),        tr("Au centre"), tr("À droite"),
                             tr("En bas à gauche"), tr("En bas"),    tr("En bas à droite")};
    for (int i = 0; i < 9; ++i) {
        auto *b = m_positions[i] = new QToolButton(m_grille);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setFixedSize(ligne + 10, ligne + 4);
        b->setToolTip(noms[i]);
        grille->addWidget(b, i / 3, i % 3);
        connect(b, &QToolButton::clicked, this, &DialogueModeles::lire);
    }
    grille->setColumnStretch(3, 1);

    auto *zone = new QWidget(this);
    auto *vz = new QVBoxLayout(zone);
    vz->setContentsMargins(0, 0, 8, 0);
    vz->addWidget(m_champs);
    auto *f = new QFormLayout;
    f->setVerticalSpacing(8);
    f->setHorizontalSpacing(10);
    auto *lp = new QHBoxLayout;
    lp->setSpacing(8);
    lp->addWidget(m_police, 1);
    lp->addWidget(m_gras);
    lp->addWidget(m_ombre);
    f->addRow(tr("Police"), lp);
    f->addRow(tr("Taille"), m_tailleTitre);
    m_etiquetteGrille = new QLabel(tr("Position"), this);
    f->addRow(m_etiquetteGrille, m_grille);
    vz->addLayout(f);
    vz->addStretch();
    auto *defile = new QScrollArea(this);
    defile->setWidgetResizable(true);
    defile->setFrameShape(QFrame::NoFrame);
    defile->setWidget(zone);
    defile->setMinimumHeight(ligne * 8);

    auto *droite = new QVBoxLayout;
    droite->addWidget(m_apercu, 0, Qt::AlignHCenter);
    droite->addSpacing(ligne / 2);
    droite->addWidget(defile, 1);
    auto *h = new QHBoxLayout;
    h->setSpacing(14);
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(6);
    gauche->addWidget(m_famille);
    gauche->addWidget(m_liste, 1);
    h->addLayout(gauche);
    h->addLayout(droite, 1);
    auto *v = new QVBoxLayout(this);
    v->addLayout(h, 1);

    auto *bas = new QHBoxLayout;
    auto *garder = new QPushButton(tr("Enregistrer comme mon modèle…"), this);
    garder->setToolTip(tr("Garde le logo, les couleurs, la police et les textes sous un nom, pour les retrouver dans la liste"));
    m_enlever = new QPushButton(tr("Enlever"), this);
    m_enlever->setToolTip(tr("Enlève ce modèle de la liste (les titres déjà posés ne changent pas)"));
    bas->addWidget(garder);
    bas->addWidget(m_enlever);
    bas->addStretch();
    auto *ajouter = new QPushButton(tr("Ajouter"), this);
    ajouter->setDefault(true);
    ajouter->setMinimumWidth(em * 9);
    auto *annuler = new QPushButton(tr("Annuler"), this);
    for (auto *b : {garder, m_enlever, annuler})
        b->setAutoDefault(false);
    bas->addWidget(ajouter);
    bas->addWidget(annuler);
    v->addSpacing(ligne / 2);
    v->addLayout(bas);

    connect(ajouter, &QPushButton::clicked, this, &DialogueModeles::accept);
    connect(annuler, &QPushButton::clicked, this, &DialogueModeles::reject);
    connect(garder, &QPushButton::clicked, this, &DialogueModeles::enregistrer);
    connect(m_enlever, &QPushButton::clicked, this, &DialogueModeles::enlever);
    connect(m_liste, &QListWidget::currentRowChanged, this, &DialogueModeles::choisirLigne);
    connect(m_liste, &QListWidget::itemDoubleClicked, this, &DialogueModeles::accept);
    connect(m_champs, &ChampsModele::modifie, this, [this] {
        m_titre = m_champs->titre();
        relancer();
    });
    connect(m_police, &QFontComboBox::currentFontChanged, this, &DialogueModeles::lire);
    connect(m_tailleTitre, &QSpinBox::valueChanged, this, &DialogueModeles::lire);
    for (auto *c : {m_gras, m_ombre})
        connect(c, &QCheckBox::toggled, this, &DialogueModeles::lire);
    m_attente.setSingleShot(true);
    m_attente.setInterval(150); // pendant la frappe : attendre un peu avant de redessiner
    connect(&m_attente, &QTimer::timeout, this, [this] {
        if (m_animation)
            m_animation->arret = true;
        // 25 images par seconde, la durée conseillée du titre
        const int n = std::max(2, titres::dureeConseillee(m_titre, m_taille, 25));
        auto a = m_animation = std::make_shared<Animation>(size_t(n));
        const QSize s = m_taille.scaled(m_apercu->size() * devicePixelRatioF(), Qt::KeepAspectRatio);
        const int milieu = n / 2;
        QVector<int> ordre{milieu}; // l'image du milieu d'abord : on voit tout de suite le résultat
        for (int i = 0; i < n; ++i)
            if (i != milieu)
                ordre << i;
        auto suivante = std::make_shared<std::atomic<int>>(0);
        const int fils = std::clamp(QThread::idealThreadCount() / 2, 1, 6);
        for (int k = 0; k < fils; ++k)
            QThreadPool::globalInstance()->start([a, t = m_titre, s, n, ordre, suivante] {
                for (int i; !a->arret && (i = (*suivante)++) < n;) {
                    const int q = ordre[i];
                    a->images[size_t(q)] = titres::apercu(t, s, 25, n, q);
                    a->prete[size_t(q)] = true;
                }
            });
    });
    m_lecture.setInterval(40);
    m_lecture.setTimerType(Qt::PreciseTimer);
    connect(&m_lecture, &QTimer::timeout, this, &DialogueModeles::image);

    remplirListe(QString());
    m_lecture.start();
    // toutes les options visibles si l'écran est assez haut
    resize(sizeHint().width(), std::min(m_apercu->height() + ligne * 39, int(screen()->availableGeometry().height() * 0.88)));
}

DialogueModeles::~DialogueModeles()
{
    if (m_animation)
        m_animation->arret = true;
}

void DialogueModeles::remplirListe(const QString &choix)
{
    {
        QSignalBlocker b(m_liste);
        m_liste->clear();
        m_entrees = modeles::tous();
        int ligne = 0;
        const QString avant = m_famille->currentData().toString();
        m_famille->clear();
        m_famille->addItem(tr("Toutes les familles"), QStringLiteral("*"));
        for (const auto &e : std::as_const(m_entrees)) {
            const QString f = e.amoi ? tr("Mes modèles") : e.famille;
            if (m_famille->findData(f) < 0)
                m_famille->addItem(f, f);
        }
        for (int i = 0; i < m_entrees.size(); ++i) {
            const auto &e = m_entrees[i];
            auto *it = new QListWidgetItem(e.nom, m_liste); // vignette dessinée quand la ligne se montre
            it->setToolTip(e.amoi ? tr("%1 (mon modèle)").arg(e.nom) : e.nom);
            if (e.id == choix || (e.amoi && e.nom == choix))
                ligne = i;
        }
        auto famille = [this](const modeles::Entree &e) { return e.amoi ? tr("Mes modèles") : e.famille; };
        const QString f = !choix.isEmpty() || avant.isEmpty() ? famille(m_entrees.value(ligne)) : avant;
        m_famille->setCurrentIndex(std::max(0, m_famille->findData(f)));
        m_liste->setCurrentRow(ligne);
    }
    filtrer();
    choisirLigne();
}

void DialogueModeles::filtrer()
{
    const QString f = m_famille->currentData().toString();
    int premiere = -1;
    for (int i = 0; i < m_liste->count() && i < m_entrees.size(); ++i) {
        const auto &e = m_entrees[i];
        const bool vue = f == QLatin1String("*") || f == (e.amoi ? tr("Mes modèles") : e.famille);
        m_liste->setRowHidden(i, !vue);
        QListWidgetItem *it = m_liste->item(i);
        if (vue && it->icon().isNull()) {
            const QPixmap pm = vignette(e.titre, m_liste->iconSize(), devicePixelRatioF());
            QIcon ic(pm);
            ic.addPixmap(pm, QIcon::Selected); // pas teintée quand elle est choisie
            it->setIcon(ic);
        }
        if (vue && premiere < 0)
            premiere = i;
    }
    if (premiere >= 0 && (m_liste->currentRow() < 0 || m_liste->isRowHidden(m_liste->currentRow())))
        m_liste->setCurrentRow(premiere);
}

void DialogueModeles::choisir(const QString &id)
{
    for (int i = 0; i < m_entrees.size(); ++i)
        if (m_entrees[i].id == id)
            m_liste->setCurrentRow(i);
}

void DialogueModeles::choisirLigne()
{
    const int i = m_liste->currentRow();
    if (i < 0 || i >= m_entrees.size())
        return;
    m_titre = m_entrees[i].titre;
    if (m_titre.estClip() && !m_entrees[i].amoi) {
        QString artiste, nom, annee;
        titres::lireNomClip(m_nomVideo, artiste, nom, annee);
        if (!artiste.isEmpty() || !nom.isEmpty()) {
            m_titre.sousTexte = artiste;
            m_titre.texte = nom;
            m_titre.annee = annee;
        }
    }
    m_enlever->setEnabled(m_entrees[i].amoi);
    m_image = 0;
    montrer();
    relancer();
}

void DialogueModeles::montrer()
{
    m_maj = true;
    m_champs->montrer(m_titre);
    m_police->setCurrentFont(QFont(m_titre.police));
    m_gras->setChecked(m_titre.gras);
    m_ombre->setChecked(m_titre.ombre);
    m_tailleTitre->setSuffix(m_titre.estClip() ? QStringLiteral(" px") : QStringLiteral(" %"));
    m_tailleTitre->setValue(m_titre.taille);
    m_grille->setVisible(!m_titre.estClip());
    m_etiquetteGrille->setVisible(!m_titre.estClip());
    m_positions[std::clamp(m_titre.position, 0, 8)]->setChecked(true);
    m_maj = false;
}

void DialogueModeles::lire()
{
    if (m_maj)
        return;
    m_titre.police = m_police->currentFont().family();
    m_titre.gras = m_gras->isChecked();
    m_titre.ombre = m_ombre->isChecked();
    m_titre.taille = m_tailleTitre->value();
    for (int i = 0; i < 9; ++i)
        if (m_positions[i]->isChecked())
            m_titre.position = i;
    m_champs->montrer(m_titre);
    relancer();
}

void DialogueModeles::relancer()
{
    m_attente.start();
}

void DialogueModeles::image()
{
    const auto a = m_animation;
    if (!a)
        return;
    const int n = int(a->images.size());
    if (++m_image >= n)
        m_image = 0;
    if (!a->prete[size_t(m_image)]) // pas encore dessinée : l'image du milieu en attendant
        m_image = std::max(0, m_image - 1);
    const size_t q = a->prete[size_t(m_image)] ? size_t(m_image) : size_t(n / 2);
    if (!a->prete[q])
        return;
    const double dpr = devicePixelRatioF();
    QPixmap pm(m_apercu->size() * dpr);
    pm.fill(Qt::black);
    QPainter p(&pm);
    const QImage &im = a->images[q];
    const QRect r(QPoint((pm.width() - im.width()) / 2, (pm.height() - im.height()) / 2), im.size());
    peindreFond(p, r);
    p.drawImage(r.topLeft(), im);
    p.end();
    pm.setDevicePixelRatio(dpr);
    m_apercu->setPixmap(pm);
}

void DialogueModeles::enregistrer()
{
    const int i = m_liste->currentRow();
    const bool amoi = i >= 0 && m_entrees[i].amoi;
    bool ok = false;
    const QString nom = QInputDialog::getText(this, tr("Enregistrer comme mon modèle"), tr("Nom du modèle"), QLineEdit::Normal,
                                              amoi ? m_entrees[i].nom : QString(), &ok).simplified();
    if (!ok || nom.isEmpty())
        return;
    if (modeles::existe(nom)
        && QMessageBox::question(this, tr("Enregistrer comme mon modèle"), tr("« %1 » existe déjà. Le remplacer ?").arg(nom))
               != QMessageBox::Yes)
        return;
    if (!modeles::enregistrer(nom, m_titre)) {
        QMessageBox::warning(this, tr("Enregistrer comme mon modèle"), tr("Le modèle n'a pas pu être enregistré."));
        return;
    }
    remplirListe(nom);
}

void DialogueModeles::enlever()
{
    const int i = m_liste->currentRow();
    if (i < 0 || !m_entrees[i].amoi)
        return;
    if (QMessageBox::question(this, tr("Modèles de titres"), tr("Enlever « %1 » de la liste ?").arg(m_entrees[i].nom))
        != QMessageBox::Yes)
        return;
    modeles::supprimer(m_entrees[i].id);
    remplirListe(QString());
}

void DialogueModeles::accept()
{
    modeles::garderOptions(m_titre);
    QDialog::accept();
}
