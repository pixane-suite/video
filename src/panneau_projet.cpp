#include "panneau_projet.h"

#include "dialogue_infos_fichier.h"
#include "icones.h"
#include "medias.h"
#include "panneau_exports.h"
#include "temps.h"
#include "theme.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QScrollBar>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
constexpr int ROLE_CHEMIN = Qt::UserRole;
constexpr int ROLE_TRI = Qt::UserRole + 1;
constexpr int ROLE_GLISSER = Qt::UserRole + 2;
constexpr int ROLE_MONTAGE = Qt::UserRole + 3; // ligne « Montage » (réglages du montage), toujours en tête

enum Colonne { NOM, TYPE, UTILISE, DUREE, IMAGE, TAILLE, MODIFIE, DOSSIER, NB_COLONNES };

// Trie les nombres comme des nombres (durée, taille…).
class Element : public QTreeWidgetItem
{
public:
    using QTreeWidgetItem::QTreeWidgetItem;
    bool operator<(const QTreeWidgetItem &autre) const override
    {
        const bool montant = !treeWidget() || treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder;
        if (data(0, ROLE_MONTAGE).toBool() != autre.data(0, ROLE_MONTAGE).toBool()) // « Montage » d'abord
            return data(0, ROLE_MONTAGE).toBool() == montant;
        const int c = treeWidget() ? treeWidget()->sortColumn() : 0;
        const QVariant a = data(c, ROLE_TRI), b = autre.data(c, ROLE_TRI);
        if (a.isValid() && b.isValid())
            return a.toDouble() < b.toDouble();
        return text(c).localeAwareCompare(autre.text(c)) < 0;
    }
};

// Liste qui se glisse vers la ligne de temps, comme MÉDIAS.
class Arbre : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;

protected:
    QStringList mimeTypes() const override { return {QStringLiteral("application/x-pixane-media")}; }
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        for (const auto *it : items) {
            const QByteArray octets = it->data(0, ROLE_GLISSER).toByteArray();
            if (octets.isEmpty())
                continue;
            auto *m = new QMimeData;
            m->setData(QStringLiteral("application/x-pixane-media"), octets);
            return m;
        }
        return nullptr;
    }
};

QString taille(qint64 octets)
{
    return QLocale().formattedDataSize(octets, 1, QLocale::DataSizeTraditionalFormat);
}
} // namespace

PanneauProjet::PanneauProjet(Moteur *moteur, Medias *medias, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
    , m_medias(medias)
{
    m_resume = new QLabel(this);
    m_resume->setObjectName("discret");
    m_resume->setWordWrap(true);
    m_arbre = new Arbre(this);
    m_arbre->setObjectName("arbre_projet");
    m_arbre->setColumnCount(NB_COLONNES);
    m_arbre->setHeaderLabels({tr("Nom"), tr("Type"), tr("Utilisé"), tr("Durée"), tr("Image"), tr("Taille"), tr("Modifié"),
                              tr("Dossier")});
    m_arbre->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_arbre->setContextMenuPolicy(Qt::CustomContextMenu);
    m_arbre->setDragEnabled(true);
    m_arbre->setDragDropMode(QAbstractItemView::DragOnly);
    m_arbre->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_arbre->setUniformRowHeights(true);
    m_arbre->setExpandsOnDoubleClick(false);
    m_arbre->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_arbre->header()->setStretchLastSection(false);
    m_arbre->header()->setSectionsMovable(true);
    m_arbre->header()->setFirstSectionMovable(false);
    const int lettre = fontMetrics().averageCharWidth();
    const int largeurs[NB_COLONNES] = {30, 10, 11, 14, 14, 12, 18, 40};
    for (int i = 0; i < NB_COLONNES; ++i)
        m_arbre->setColumnWidth(i, largeurs[i] * lettre);
    m_arbre->setSortingEnabled(true);
    m_arbre->sortByColumn(NOM, Qt::AscendingOrder);
    if (const QByteArray etat = QSettings().value("projet/colonnes").toByteArray(); !etat.isEmpty())
        m_arbre->header()->restoreState(etat);
    auto retenir = [this] { QSettings().setValue("projet/colonnes", m_arbre->header()->saveState()); };
    connect(m_arbre->header(), &QHeaderView::sectionResized, this, retenir);
    connect(m_arbre->header(), &QHeaderView::sectionMoved, this, retenir);
    connect(m_arbre->header(), &QHeaderView::sortIndicatorChanged, this, retenir);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(8, 0, 8, 8);
    v->addWidget(m_resume);
    v->addWidget(m_arbre, 1);

    m_attente = new QTimer(this);
    m_attente->setSingleShot(true);
    m_attente->setInterval(200);
    connect(m_attente, &QTimer::timeout, this, [this] {
        if (isVisible())
            actualiser();
    });
    auto demander = [this] { m_attente->start(); };
    connect(m_moteur, &Moteur::montageChange, this, demander);
    connect(m_medias, &Medias::change, this, demander);

    connect(m_arbre, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *it) {
        const QString c = it->data(0, ROLE_CHEMIN).toString();
        if (it->data(0, ROLE_MONTAGE).toBool())
            emit reglagesMontageDemande();
        else if (!it->parent())
            it->setExpanded(!it->isExpanded());
        else if (QFileInfo::exists(c))
            emit ajouterDemande({c});
    });
    connect(m_arbre, &QTreeWidget::itemSelectionChanged, this, [this] {
        const QStringList l = choisis();
        if (l.isEmpty())
            return;
        const InfosMedia infos = m_medias->infos(l.first());
        emit selection(infos.valide ? infos : m_connus.value(l.first()));
    });
    connect(m_arbre, &QTreeWidget::customContextMenuRequested, this, &PanneauProjet::menu);
}

void PanneauProjet::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    actualiser();
}

void PanneauProjet::setProjet(const QString &chemin, bool modifie)
{
    if (chemin == m_projet && modifie == m_modifie)
        return;
    m_projet = chemin;
    m_modifie = modifie;
    m_attente->start();
}

QStringList PanneauProjet::choisis() const
{
    QStringList l;
    for (const auto *it : m_arbre->selectedItems())
        if (it->parent() && !it->data(0, ROLE_MONTAGE).toBool())
            l << it->data(0, ROLE_CHEMIN).toString();
    return l;
}

QVector<PanneauProjet::Fichier> PanneauProjet::lire()
{
    QVector<Fichier> l;
    QHash<QString, int> rang;
    auto trouver = [&](const QString &chemin) -> Fichier & {
        const QString cle = QDir::cleanPath(QDir::fromNativeSeparators(chemin)).toLower();
        if (!rang.contains(cle)) {
            rang.insert(cle, int(l.size()));
            Fichier f;
            f.chemin = chemin;
            const QFileInfo fi(chemin);
            f.present = fi.exists();
            f.octets = f.present ? fi.size() : 0;
            l << f;
        }
        return l[rang.value(cle)];
    };
    for (const QString &c : m_medias->chemins()) {
        Fichier &f = trouver(c);
        f.media = true;
        f.infos = m_medias->infos(c);
    }
    QSet<QString> comptes; // image et son liés d'un même fichier : une seule utilisation
    for (const ClipPose &c : m_moteur->clipsDeplies()) {
        if (c.estTitre || c.chemin.isEmpty())
            continue;
        Fichier &f = trouver(c.chemin);
        if (!f.clip)
            f.clip = c.id;
        const QString groupe = QStringLiteral("%1|%2").arg(f.chemin).arg(c.lien);
        if (c.lien && comptes.contains(groupe))
            continue;
        comptes.insert(groupe);
        ++f.utilise;
    }
    for (Fichier &f : l) {
        if (f.infos.valide || !f.present)
            continue;
        if (!m_connus.contains(f.chemin))
            m_connus.insert(f.chemin, m_moteur->analyser(f.chemin, QSize(240, 135)));
        f.infos = m_connus.value(f.chemin);
    }
    return l;
}

void PanneauProjet::actualiser()
{
    const QVector<Fichier> l = lire();
    QString signature = m_projet + QLatin1Char('|') + (m_modifie ? "1" : "0");
    for (const Fichier &f : l)
        signature += QStringLiteral("|%1,%2,%3,%4,%5").arg(f.chemin).arg(f.utilise).arg(f.clip).arg(f.octets).arg(f.present);
    if (signature == m_signature)
        return;
    m_signature = signature;

    const QStringList avant = choisis();
    const int haut = m_arbre->verticalScrollBar()->value(), gauche = m_arbre->horizontalScrollBar()->value();
    const bool ouvert = !m_arbre->topLevelItem(0) || m_arbre->topLevelItem(0)->isExpanded();
    QSignalBlocker muet(m_arbre);
    m_arbre->setSortingEnabled(false);
    m_arbre->clear();
    m_clips.clear();

    const auto &c = theme::courantes();
    auto *racine = new Element(m_arbre);
    const QFileInfo fp(m_projet);
    racine->setText(NOM, m_projet.isEmpty() ? tr("Sans titre") : fp.fileName() + (m_modifie ? "*" : ""));
    QFont gras = m_arbre->font();
    gras.setBold(true);
    racine->setFont(NOM, gras);
    racine->setIcon(NOM, qApp->windowIcon());
    racine->setText(TYPE, tr("Projet"));
    racine->setData(0, ROLE_CHEMIN, m_projet);
    racine->setToolTip(NOM, m_projet.isEmpty() ? tr("Projet pas encore enregistré") : QDir::toNativeSeparators(m_projet));
    if (!m_projet.isEmpty()) {
        racine->setText(TAILLE, taille(fp.size()));
        racine->setText(MODIFIE, QLocale().toString(fp.lastModified(), QLocale::ShortFormat));
        racine->setText(DOSSIER, QDir::toNativeSeparators(fp.absolutePath()));
    }

    { // le montage lui-même : taille, cadence, durée ; double-clic = Réglages du montage
        auto *it = new Element(racine);
        const QSize t = m_moteur->tailleImage();
        const double ips = m_moteur->ips();
        it->setData(0, ROLE_MONTAGE, true);
        it->setText(NOM, tr("Montage"));
        it->setIcon(NOM, icones::icone("ligne_temps"));
        it->setText(TYPE, tr("Montage · %1 i/s").arg(QLocale().toString(ips, 'g', 5)));
        it->setText(IMAGE, m_moteur->clips().isEmpty() && !m_moteur->profilFixe()
                               ? tr("automatique")
                               : QStringLiteral("%1 × %2").arg(t.width()).arg(t.height()));
        it->setText(DUREE, temps::code(m_moteur->duree(), ips));
        const QString aide = tr("Réglages du montage (taille de l'image, cadence) : double-clic pour les changer");
        for (int k = 0; k < NB_COLONNES; ++k)
            it->setToolTip(k, aide);
        it->setFont(NOM, gras);
    }

    int utilises = 0, absents = 0;
    qint64 total = 0;
    for (const Fichier &f : l) {
        m_clips.insert(f.chemin, f.clip);
        utilises += f.utilise > 0;
        absents += !f.present;
        total += f.octets;
        const QFileInfo fi(f.chemin);
        auto *it = new Element(racine);
        const QString genre = f.infos.genre;
        it->setText(NOM, fi.fileName());
        // une couleur par sorte de fichier, comme sur la ligne de temps : vidéo (accent), son (vert), image (turquoise)
        const bool estSon = genre == QLatin1String("son"), estImage = genre == QLatin1String("image");
        const QColor teinte = estSon ? QColor(0x3F, 0xAE, 0x6A) : estImage ? QColor(0x2D, 0xC6, 0xC6) : QColor(c.accent);
        it->setIcon(NOM, icones::icone(estSon ? "son" : estImage ? "image" : "film", teinte.name(), teinte.name()));
        it->setData(0, ROLE_CHEMIN, f.chemin);
        it->setToolTip(NOM, QDir::toNativeSeparators(f.chemin));
        it->setText(UTILISE, f.utilise == 0 ? tr("non") : tr("%1 fois").arg(f.utilise));
        it->setData(UTILISE, ROLE_TRI, f.utilise);
        if (f.utilise == 0)
            it->setForeground(UTILISE, QColor(c.discret));
        if (!f.present) {
            it->setText(TYPE, tr("introuvable"));
            for (int k = 0; k < NB_COLONNES; ++k)
                it->setForeground(k, QColor(c.rouge));
            it->setText(DOSSIER, QDir::toNativeSeparators(fi.absolutePath()));
            continue;
        }
        it->setText(TYPE, genre == QLatin1String("son") ? tr("Son") : genre == QLatin1String("image") ? tr("Image") : tr("Vidéo"));
        it->setForeground(TYPE, teinte);
        const bool dure = f.infos.valide && genre != QLatin1String("image") && f.infos.ips > 0;
        it->setText(DUREE, dure ? temps::code(f.infos.duree, f.infos.ips) : QString());
        it->setData(DUREE, ROLE_TRI, dure ? f.infos.duree / f.infos.ips : 0.0);
        if (f.infos.largeur > 0)
            it->setText(IMAGE, QStringLiteral("%1 × %2").arg(f.infos.largeur).arg(f.infos.hauteur));
        it->setData(IMAGE, ROLE_TRI, double(f.infos.largeur) * f.infos.hauteur);
        it->setText(TAILLE, taille(f.octets));
        it->setData(TAILLE, ROLE_TRI, double(f.octets));
        it->setText(MODIFIE, QLocale().toString(fi.lastModified(), QLocale::ShortFormat));
        it->setData(MODIFIE, ROLE_TRI, double(fi.lastModified().toSecsSinceEpoch()));
        it->setText(DOSSIER, QDir::toNativeSeparators(fi.absolutePath()));
        if (f.infos.valide)
            it->setData(0, ROLE_GLISSER, Medias::donneesGlisser(f.infos, f.chemin));
        it->setSelected(avant.contains(f.chemin));
    }
    racine->setExpanded(ouvert);
    m_arbre->setSortingEnabled(true);
    m_arbre->verticalScrollBar()->setValue(haut);
    m_arbre->horizontalScrollBar()->setValue(gauche);
    QStringList resume{l.size() == 1 ? tr("1 fichier") : tr("%1 fichiers").arg(l.size()), tr("%1 sur la ligne de temps").arg(utilises), taille(total)};
    if (absents)
        resume << (absents == 1 ? tr("1 introuvable") : tr("%1 introuvables").arg(absents));
    m_resume->setText(resume.join(QStringLiteral(" · ")));
}

void PanneauProjet::menu(const QPoint &pos)
{
    const auto *sous = m_arbre->itemAt(pos);
    if (!sous)
        return;
    const QString chemin = sous->data(0, ROLE_CHEMIN).toString();
    QMenu menu(this);
    if (sous->data(0, ROLE_MONTAGE).toBool()) {
        menu.addAction(icones::icone("reglages"), tr("Réglages du montage…"), this,
                       &PanneauProjet::reglagesMontageDemande);
        menu.exec(m_arbre->viewport()->mapToGlobal(pos));
        return;
    }
    if (!sous->parent()) { // le projet
        menu.addAction(icones::icone("enregistrer"), tr("Enregistrer le projet"), this, &PanneauProjet::enregistrerDemande);
        if (!chemin.isEmpty())
            menu.addAction(icones::icone("dossier"), tr("Afficher dans l'Explorateur"), this,
                           [chemin] { PanneauExports::montrerDansExplorateur(chemin); });
        menu.exec(m_arbre->viewport()->mapToGlobal(pos));
        return;
    }
    QStringList presents, deMedias;
    const QStringList tous = m_medias->chemins();
    for (const QString &c : choisis()) {
        if (QFileInfo::exists(c))
            presents << c;
        if (tous.contains(c))
            deMedias << c;
    }
    auto *poser = menu.addAction(icones::icone("ligne_temps"), tr("Poser sur la ligne de temps"), this,
                                 [this, presents] { emit ajouterDemande(presents); });
    poser->setEnabled(!presents.isEmpty());
    const int clip = m_clips.value(chemin);
    auto *montrer = menu.addAction(icones::icone("oeil"), tr("Montrer sur la ligne de temps"), this,
                                   [this, clip] { emit montrerDemande(clip); });
    montrer->setEnabled(clip != 0);
    menu.addAction(icones::icone("dossier"), tr("Afficher dans l'Explorateur"), this,
                   [chemin] { PanneauExports::montrerDansExplorateur(chemin); });
    menu.addAction(icones::icone("info"), tr("Informations sur le fichier…"), this, [this, chemin] {
        DialogueInfosFichier(chemin, this).exec();
    })->setEnabled(QFileInfo::exists(chemin));
    menu.addSeparator();
    auto *retirer = menu.addAction(icones::icone("supprimer"), tr("Retirer des médias"), this, [this, deMedias] {
        m_medias->retirer(deMedias);
    });
    retirer->setEnabled(!deMedias.isEmpty());
    menu.addAction(tr("Retirer les médias non utilisés"), m_medias, &Medias::retirerInutilises)
        ->setEnabled(!m_medias->inutilises().isEmpty());
    menu.exec(m_arbre->viewport()->mapToGlobal(pos));
}

void PanneauProjet::majIcones()
{
    m_signature.clear();
    if (isVisible())
        actualiser();
}
