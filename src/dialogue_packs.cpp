#include "dialogue_packs.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

DialoguePacks::DialoguePacks(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Packs Pixane"));
    setAcceptDrops(true);
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(m * 62, m * 34);
    auto *v = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("Un pack réunit des LUT, des animations Lottie, des vidéos d'effets et des modèles de titres, "
                                "à partager en un fichier .pixpack. Ajoutez ceux que vous avez reçus (ou glissez-les ici) ; "
                                "vérifiez leur licence avant de les utiliser."),
                             this);
    intro->setWordWrap(true);
    v->addWidget(intro);
    auto *h = new QHBoxLayout;
    m_liste = new QListWidget(this);
    m_liste->setMaximumWidth(m * 20);
    h->addWidget(m_liste);
    auto *droite = new QVBoxLayout;
    m_fiche = new QLabel(this);
    m_fiche->setWordWrap(true);
    m_fiche->setTextFormat(Qt::PlainText);
    droite->addWidget(m_fiche);
    m_contenu = new QListWidget(this);
    m_contenu->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_contenu->setToolTip(tr("Animations et vidéos du pack : double-clic pour les ajouter aux MÉDIAS"));
    droite->addWidget(m_contenu, 1);
    m_importer = new QPushButton(tr("Ajouter aux médias"), this);
    m_importer->setToolTip(tr("Ajouter les animations et vidéos choisies (toutes si rien n'est choisi) au panneau MÉDIAS"));
    droite->addWidget(m_importer, 0, Qt::AlignLeft);
    h->addLayout(droite, 1);
    v->addLayout(h, 1);

    auto *boutons = new QHBoxLayout;
    auto *boutonAjouter = new QPushButton(tr("Ajouter un pack…"), this);
    auto *creer = new QPushButton(tr("Créer un pack…"), this);
    creer->setToolTip(tr("Réunir les LUT, animations, vidéos et modèles de titres d'un dossier en un fichier .pixpack"));
    m_retirer = new QPushButton(tr("Retirer"), this);
    auto *ouvrir = new QPushButton(tr("Ouvrir le dossier"), this);
    auto *fermer = new QPushButton(tr("Fermer"), this);
    for (QPushButton *b : {boutonAjouter, creer, m_retirer, ouvrir, fermer, m_importer})
        b->setAutoDefault(false);
    boutons->addWidget(boutonAjouter);
    boutons->addWidget(creer);
    boutons->addWidget(m_retirer);
    boutons->addWidget(ouvrir);
    boutons->addStretch(1);
    boutons->addWidget(fermer);
    v->addLayout(boutons);

    connect(m_liste, &QListWidget::currentRowChanged, this, &DialoguePacks::montrer);
    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);
    connect(boutonAjouter, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, tr("Ajouter un pack"), QString(),
                                                       tr("Packs Pixane (*.pixpack *.zip)"));
        if (!f.isEmpty())
            ajouter(f);
    });
    connect(creer, &QPushButton::clicked, this, &DialoguePacks::creer);
    connect(m_retirer, &QPushButton::clicked, this, [this] {
        const packs::Pack *p = courant();
        if (!p || QMessageBox::question(this, windowTitle(), tr("Retirer le pack « %1 » ? Les clips qui utilisent ses "
                                                                "fichiers ne les trouveront plus.").arg(p->nom))
                      != QMessageBox::Yes)
            return;
        packs::retirer(p->dossier);
        remplir();
    });
    connect(ouvrir, &QPushButton::clicked, this, [this] {
        const packs::Pack *p = courant();
        const QString d = p ? p->dossier : packs::racine();
        QDir().mkpath(d);
        QDesktopServices::openUrl(QUrl::fromLocalFile(d));
    });
    auto importerChoix = [this] {
        const packs::Pack *p = courant();
        if (!p || !importer)
            return;
        QStringList f;
        for (int i = 0; i < m_contenu->count(); ++i)
            if (m_contenu->item(i)->isSelected())
                f << m_contenu->item(i)->data(Qt::UserRole).toString();
        if (f.isEmpty())
            f = p->lotties + p->videos;
        if (!f.isEmpty())
            importer(f);
    };
    connect(m_importer, &QPushButton::clicked, this, importerChoix);
    connect(m_contenu, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        if (importer)
            importer({it->data(Qt::UserRole).toString()});
    });
    remplir();
}

const packs::Pack *DialoguePacks::courant() const
{
    const int i = m_liste->currentRow();
    return i >= 0 && i < m_packs.size() ? &m_packs[i] : nullptr;
}

void DialoguePacks::remplir(const QString &choisir)
{
    m_packs = packs::installes();
    m_liste->clear();
    int ligne = 0;
    for (int i = 0; i < m_packs.size(); ++i) {
        m_liste->addItem(m_packs[i].nom);
        if (m_packs[i].nom == choisir)
            ligne = i;
    }
    if (!m_packs.isEmpty())
        m_liste->setCurrentRow(ligne);
    montrer();
}

void DialoguePacks::montrer()
{
    const packs::Pack *p = courant();
    m_contenu->clear();
    m_retirer->setEnabled(p);
    m_importer->setEnabled(p && !(p->lotties.isEmpty() && p->videos.isEmpty()));
    if (!p) {
        m_fiche->setText(tr("Aucun pack ajouté. Pixane Video n'en livre pas : ajoutez ceux que vous avez reçus, ou créez "
                            "les vôtres avec vos LUT, animations, vidéos et modèles de titres."));
        return;
    }
    QStringList t;
    t << p->nom + (p->version.isEmpty() ? QString() : QStringLiteral(" ") + p->version);
    if (!p->auteur.isEmpty())
        t << tr("Auteur : %1").arg(p->auteur);
    t << tr("Licence : %1").arg(p->licence.isEmpty() ? tr("non indiquée (demandez à l'auteur)") : p->licence);
    if (!p->description.isEmpty())
        t << p->description;
    t << tr("%1 LUT (bouton LUT de l'étalonnage), %2 animation(s) Lottie, %3 vidéo(s) ou image(s), %4 modèle(s) de "
            "titre (fenêtre Modèles de titres)")
             .arg(p->luts.size()).arg(p->lotties.size()).arg(p->videos.size()).arg(p->titres.size());
    m_fiche->setText(t.join(QLatin1Char('\n')));
    for (const QString &f : p->lotties + p->videos) {
        auto *it = new QListWidgetItem(QDir(p->dossier).relativeFilePath(f), m_contenu);
        it->setData(Qt::UserRole, f);
    }
}

void DialoguePacks::ajouter(const QString &chemin)
{
    QString nom;
    const QString erreur = packs::installer(chemin, &nom);
    if (!erreur.isEmpty()) {
        QMessageBox::warning(this, windowTitle(), erreur);
        return;
    }
    remplir(nom);
}

void DialoguePacks::creer()
{
    const QString source = QFileDialog::getExistingDirectory(this, tr("Dossier qui contient les fichiers du pack"));
    if (source.isEmpty())
        return;
    const packs::Pack contenu = packs::lire(source);
    if (contenu.vide()) {
        QMessageBox::warning(this, windowTitle(), tr("Ce dossier ne contient ni LUT (.cube), ni animation Lottie, ni "
                                                     "vidéo, ni modèle de titre."));
        return;
    }
    QDialog d(this);
    d.setWindowTitle(tr("Créer un pack"));
    auto *f = new QFormLayout(&d);
    auto *nom = new QLineEdit(QFileInfo(source).fileName(), &d);
    auto *auteur = new QLineEdit(&d);
    auto *licence = new QComboBox(&d);
    licence->setEditable(true);
    licence->addItems({QStringLiteral("CC-BY-4.0"), QStringLiteral("CC0-1.0"), QStringLiteral("CC-BY-SA-4.0"),
                       QStringLiteral("CC-BY-NC-4.0"), tr("Usage personnel seulement")});
    auto *description = new QLineEdit(&d);
    auto *version = new QLineEdit(QStringLiteral("1.0"), &d);
    f->addRow(QString(), new QLabel(tr("%1 LUT, %2 animation(s), %3 vidéo(s) ou image(s), %4 modèle(s) de titre trouvés.")
                                        .arg(contenu.luts.size()).arg(contenu.lotties.size()).arg(contenu.videos.size())
                                        .arg(contenu.titres.size()),
                                    &d));
    f->addRow(tr("Nom"), nom);
    f->addRow(tr("Auteur"), auteur);
    f->addRow(tr("Licence"), licence);
    f->addRow(tr("Description"), description);
    f->addRow(tr("Version"), version);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted || nom->text().trimmed().isEmpty())
        return;
    const QString sortie = QFileDialog::getSaveFileName(this, tr("Enregistrer le pack"),
                                                        QDir::home().filePath(nom->text().trimmed() + QStringLiteral(".pixpack")),
                                                        tr("Packs Pixane (*.pixpack)"));
    if (sortie.isEmpty())
        return;
    const QJsonObject fiche{{"nom", nom->text().trimmed()}, {"auteur", auteur->text().trimmed()},
                            {"licence", licence->currentText().trimmed()}, {"description", description->text().trimmed()},
                            {"version", version->text().trimmed()}};
    const QString erreur = packs::creer(source, fiche, sortie);
    if (!erreur.isEmpty())
        QMessageBox::warning(this, windowTitle(), erreur);
    else
        QMessageBox::information(this, windowTitle(), tr("Pack enregistré : %1").arg(QDir::toNativeSeparators(sortie)));
}

void DialoguePacks::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls()) { // une copie, jamais un déplacement : l'Explorateur effacerait l'original
        e->setDropAction(Qt::CopyAction);
        e->accept();
    }
}

void DialoguePacks::dropEvent(QDropEvent *e)
{
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile())
            ajouter(u.toLocalFile());
}
