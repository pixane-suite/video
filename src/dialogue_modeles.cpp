#include "dialogue_modeles.h"

#include "champs_modele.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QHeaderView>
#include <QTreeWidget>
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

    // à gauche : catégories qui s'ouvrent et se ferment (modèles, bandeaux, arrivées et effets)
    m_arbre = new QTreeWidget(this);
    m_arbre->setHeaderHidden(true);
    m_arbre->setIconSize(QSize(em * 9, em * 9 * 9 / 32));
    m_arbre->setIndentation(em);
    m_arbre->setUniformRowHeights(false);
    m_arbre->setFixedWidth(em * 22);
    connect(m_arbre, &QTreeWidget::itemExpanded, this, &DialogueModeles::vignettes);

    m_apercu = new QLabel(this);
    m_apercu->setAlignment(Qt::AlignCenter);
    { // aperçu grand : la moitié de l'écran environ
        const QRect ecran = (parent ? parent->screen() : screen())->availableGeometry();
        const int l = std::clamp(std::min(ecran.width() - em * 22 - 120, (ecran.height() - ligne * 22) * 16 / 9), em * 40, em * 80);
        m_apercu->setFixedSize(l, l * 9 / 16);
    }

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
    m_zoom = new QCheckBox(tr("Agrandir le titre dans l'aperçu"), this);
    m_zoom->setChecked(true);
    m_zoom->setToolTip(tr("Montre le titre en grand pour bien voir son arrivée et ses effets ; décoché : l'image entière, "
                          "à sa place"));
    connect(m_zoom, &QCheckBox::toggled, this, [this] { relancer(); });
    droite->addWidget(m_zoom, 0, Qt::AlignHCenter);
    droite->addSpacing(ligne / 2);
    droite->addWidget(defile, 1);
    auto *h = new QHBoxLayout;
    h->setSpacing(14);
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(6);
    gauche->addWidget(m_arbre, 1);
    h->addLayout(gauche);
    h->addLayout(droite, 1);
    auto *v = new QVBoxLayout(this);
    v->addLayout(h, 1);

    auto *bas = new QHBoxLayout;
    auto *garder = m_garder = new QPushButton(tr("Enregistrer comme mon modèle…"), this);
    garder->setToolTip(tr("Garde le logo, les couleurs, la police et les textes sous un nom, pour les retrouver dans la liste"));
    m_enlever = new QPushButton(tr("Enlever"), this);
    m_enlever->setToolTip(tr("Enlève ce modèle de la liste (les titres déjà posés ne changent pas)"));
    bas->addWidget(garder);
    bas->addWidget(m_enlever);
    bas->addStretch();
    auto *ajouter = m_ajouter = new QPushButton(tr("Ajouter"), this);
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
    connect(m_arbre, &QTreeWidget::currentItemChanged, this, &DialogueModeles::choisirLigne);
    connect(m_arbre, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *it) {
        if (it && it->parent())
            accept();
    });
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
        // agrandi : dessiné deux fois plus grand (le zoom reste net)
        const QSize s = m_taille.scaled(m_apercu->size() * devicePixelRatioF() * (m_zoom->isChecked() ? 2 : 1), Qt::KeepAspectRatio);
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

namespace {
constexpr int GENRE = Qt::UserRole, VALEUR = Qt::UserRole + 1;
}

void DialogueModeles::remplirListe(const QString &choix)
{
    QSignalBlocker b(m_arbre);
    m_arbre->clear();
    m_animations = m_arriveesLogo = m_effetsLogo = m_arriveesTexte = m_effetsTexte = nullptr; // détruits par clear()
    m_entrees = m_edition ? QVector<modeles::Entree>() : modeles::tous();
    QHash<QString, QTreeWidgetItem *> categories;
    auto categorie = [&](const QString &nom) {
        QTreeWidgetItem *&c = categories[nom];
        if (!c) {
            c = new QTreeWidgetItem(m_arbre, {nom});
            c->setFlags(Qt::ItemIsEnabled);
            QFont f = c->font(0);
            f.setBold(true);
            c->setFont(0, f);
        }
        return c;
    };
    QTreeWidgetItem *choisi = nullptr;
    for (int i = 0; i < m_entrees.size(); ++i) {
        const auto &e = m_entrees[i];
        auto *it = new QTreeWidgetItem(categorie(e.amoi ? tr("Mes modèles") : e.famille), {e.nom});
        it->setData(0, GENRE, QStringLiteral("modele"));
        it->setData(0, VALEUR, i);
        it->setToolTip(0, e.amoi ? tr("%1 (mon modèle)").arg(e.nom) : e.nom);
        if (!choisi || e.id == choix || (e.amoi && e.nom == choix))
            if (!choisi || e.id == choix || e.nom == choix)
                choisi = it;
    }
    // arrivées et effets : changent le titre en cours, sans changer de modèle
    const bool simple = !m_titre.estModele() && !m_titre.estClip();
    auto options = [&](const QString &nom, const char *genre, const QVector<titres::Modele> &l) {
        QTreeWidgetItem *c = categorie(nom);
        for (const auto &o : l) {
            if (simple && o.cle.isEmpty() && QByteArray(genre) == "arrivee_texte")
                continue;
            auto *it = new QTreeWidgetItem(c, {o.nom});
            it->setData(0, GENRE, QString::fromLatin1(genre));
            it->setData(0, VALEUR, o.cle);
        }
    };
    // toujours là, cachée pour un modèle ou un bandeau (ils ont leurs propres animations : « Arrivées du texte »)
    options(tr("Arrivées et sorties"), "animation", titres::animations());
    m_animations = categories.value(tr("Arrivées et sorties"));
    majCategories();
    options(tr("Arrivées du texte"), "arrivee_texte", titres::arriveesTexte());
    options(tr("Effets du texte"), "effet_texte", titres::effetsTexte());
    m_arriveesTexte = categories.value(tr("Arrivées du texte"));
    m_effetsTexte = categories.value(tr("Effets du texte"));
    bool logo = !m_edition || m_titre.estClip();
    for (const auto &c : modeles::champs(m_titre))
        logo = logo || c.genre == modeles::Champ::Logo;
    if (logo) {
        options(tr("Arrivées du logo"), "arrivee_logo", titres::arriveesLogo());
        options(tr("Effets du logo"), "effet_logo", titres::effetsLogo());
    }
    m_arriveesLogo = categories.value(tr("Arrivées du logo"));
    m_effetsLogo = categories.value(tr("Effets du logo"));
    majCategories();
    if (choisi) {
        choisi->parent()->setExpanded(true);
        m_arbre->setCurrentItem(choisi);
    } else if (m_arbre->topLevelItemCount() > 0) {
        m_arbre->topLevelItem(0)->setExpanded(true);
    }
    for (int i = 0; i < m_arbre->topLevelItemCount(); ++i)
        if (m_arbre->topLevelItem(i)->isExpanded())
            vignettes(m_arbre->topLevelItem(i));
    b.unblock();
    choisirLigne();
}

void DialogueModeles::vignettes(QTreeWidgetItem *c)
{
    for (int i = 0; c && i < c->childCount(); ++i) {
        QTreeWidgetItem *it = c->child(i);
        if (it->data(0, GENRE).toString() != QLatin1String("modele") || !it->icon(0).isNull())
            continue;
        const QPixmap pm = vignette(m_entrees.value(it->data(0, VALEUR).toInt()).titre, m_arbre->iconSize(), devicePixelRatioF());
        QIcon ic(pm);
        ic.addPixmap(pm, QIcon::Selected); // pas teintée quand elle est choisie
        it->setIcon(0, ic);
    }
}

void DialogueModeles::choisir(const QString &id)
{
    for (QTreeWidgetItemIterator it(m_arbre); *it; ++it)
        if ((*it)->data(0, GENRE).toString() == QLatin1String("modele") && m_entrees.value((*it)->data(0, VALEUR).toInt()).id == id) {
            (*it)->parent()->setExpanded(true);
            m_arbre->setCurrentItem(*it);
        }
}

void DialogueModeles::modifier(const Titre &t)
{
    m_edition = true;
    m_titre = t;
    setWindowTitle(tr("Arrivées et effets du titre"));
    m_ajouter->setText(tr("Appliquer"));
    m_garder->setVisible(t.estModele());
    m_enlever->setVisible(false);
    remplirListe(QString());
    montrer();
    relancer();
}

void DialogueModeles::choisirLigne()
{
    QTreeWidgetItem *it = m_arbre->currentItem();
    if (!it || !it->parent())
        return;
    const QString genre = it->data(0, GENRE).toString();
    if (genre != QLatin1String("modele")) {
        const QString v = it->data(0, VALEUR).toString();
        const bool simple = !m_titre.estModele() && !m_titre.estClip();
        if (simple && (genre == QLatin1String("animation") || genre == QLatin1String("arrivee_texte")))
            m_titre.entree = m_titre.sortie = v;
        else if (genre == QLatin1String("animation")) // modèle : arrivée de son texte
            modeles::reglerTexte(m_titre, QStringLiteral("arrivee_texte"), v);
        else
            modeles::reglerTexte(m_titre, genre, v);
        m_image = 0;
        montrer();
        relancer();
        return;
    }
    const int i = it->data(0, VALEUR).toInt();
    if (i < 0 || i >= m_entrees.size())
        return;
    m_indice = i;
    m_titre = m_entrees[i].titre;
    m_enlever->setEnabled(m_entrees[i].amoi);
    majCategories();
    m_image = 0;
    montrer();
    relancer();
}

void DialogueModeles::majCategories()
{
    if (m_animations)
        m_animations->setHidden(m_titre.estModele() || m_titre.estClip());
    // logo : bandeau artiste et titre, ou modèle avec un champ logo
    bool logo = m_titre.estClip();
    for (const auto &c : modeles::champs(m_titre))
        logo = logo || c.genre == modeles::Champ::Logo;
    const bool aNous = m_titre.estClip() && !m_titre.styleClip.isEmpty(); // ces styles ont leurs propres arrivées
    for (QTreeWidgetItem *c : {m_arriveesLogo, m_effetsLogo})
        if (c)
            c->setHidden(!logo || aNous);
    for (QTreeWidgetItem *c : {m_arriveesTexte, m_effetsTexte})
        if (c)
            c->setHidden(aNous);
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
    if (m_zoom->isChecked()) {
        // zoom sur le titre : sa place sur l'image du milieu (tout est arrivé), avec de la marge pour les arrivées
        const size_t milieu = size_t(n / 2);
        if (a->cadre.isNull() && a->prete[milieu]) {
            const QImage &m = a->images[milieu];
            int x0 = m.width(), y0 = m.height(), x1 = -1, y1 = -1;
            for (int y = 0; y < m.height(); y += 2) {
                const QRgb *l = reinterpret_cast<const QRgb *>(m.constScanLine(y));
                for (int x = 0; x < m.width(); x += 2)
                    if (qAlpha(l[x]) > 16) {
                        x0 = std::min(x0, x);
                        x1 = std::max(x1, x);
                        y0 = std::min(y0, y);
                        y1 = y;
                    }
            }
            QRectF c = x1 >= x0 ? QRectF(x0, y0, x1 - x0 + 1, y1 - y0 + 1) : QRectF(m.rect());
            c.adjust(-c.width() * 0.15 - 8, -c.height() * 0.6 - 8, c.width() * 0.15 + 8, c.height() * 0.6 + 8);
            // proportions de l'aperçu, au moins 40 % de l'image
            const double ratio = double(pm.width()) / pm.height();
            double l = std::max({c.width(), c.height() * ratio, m.width() * 0.4});
            l = std::min(l, double(m.width()));
            const double h = l / ratio;
            QRectF z(c.center().x() - l / 2, c.center().y() - h / 2, l, h);
            z.moveLeft(std::clamp(z.left(), 0.0, std::max(0.0, m.width() - l)));
            z.moveTop(std::clamp(z.top(), 0.0, std::max(0.0, m.height() - h)));
            a->cadre = z.toRect();
        }
        if (!a->cadre.isNull()) {
            const QRect r(QPoint(), pm.size());
            peindreFond(p, r);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(r, im, a->cadre);
            p.end();
            pm.setDevicePixelRatio(dpr);
            m_apercu->setPixmap(pm);
            return;
        }
    }
    const QImage vue = im.size() == pm.size() || im.width() <= pm.width() ? im : im.scaled(pm.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QRect r(QPoint((pm.width() - vue.width()) / 2, (pm.height() - vue.height()) / 2), vue.size());
    peindreFond(p, r);
    p.drawImage(r.topLeft(), vue);
    p.end();
    pm.setDevicePixelRatio(dpr);
    m_apercu->setPixmap(pm);
}

void DialogueModeles::enregistrer()
{
    const int i = m_edition ? -1 : m_indice;
    const bool amoi = i >= 0 && i < m_entrees.size() && m_entrees[i].amoi;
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
    const int i = m_indice;
    if (m_edition || i < 0 || i >= m_entrees.size() || !m_entrees[i].amoi)
        return;
    if (QMessageBox::question(this, tr("Modèles de titres"), tr("Enlever « %1 » de la liste ?").arg(m_entrees[i].nom))
        != QMessageBox::Yes)
        return;
    modeles::supprimer(m_entrees[i].id);
    remplirListe(QString());
}

void DialogueModeles::accept()
{
    if (!m_edition)
        modeles::garderOptions(m_titre);
    QDialog::accept();
}
