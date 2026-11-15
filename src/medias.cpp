#include "medias.h"

#include "icones.h"
#include "theme.h"

#include <QApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QPainterPath>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace {
const QSize TAILLE_VIGNETTE(160, 90);
}

QString Medias::filtreFichiers()
{
    return QObject::tr("Médias (*.mp4 *.mkv *.mov *.avi *.webm *.m4v *.mts *.m2ts *.ts *.mpg *.mpeg *.wmv *.flv "
                       "*.3gp *.ogv *.mxf *.mp3 *.wav *.flac *.m4a *.aac *.ogg *.opus *.wma *.aif *.aiff *.ac3 "
                       "*.jpg *.jpeg *.png *.bmp *.tif *.tiff *.webp *.gif);;Tous les fichiers (*.*)");
}

Medias::Medias(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    setAcceptDrops(true);
    m_liste = new QListWidget(this);
    m_liste->setViewMode(QListView::IconMode);
    m_liste->setIconSize(TAILLE_VIGNETTE);
    m_liste->setGridSize(TAILLE_VIGNETTE + QSize(24, 44));
    m_liste->setResizeMode(QListView::Adjust);
    m_liste->setMovement(QListView::Static);
    m_liste->setWordWrap(true);
    m_liste->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_liste->setContextMenuPolicy(Qt::CustomContextMenu);
    m_liste->setAcceptDrops(false);

    m_importer = new QPushButton(tr("Importer…"), this);
    m_importer->setToolTip(tr("Ajouter des vidéos, des sons ou des images (Ctrl+I) ; on peut aussi les glisser ici "
                              "depuis l'Explorateur"));
    m_ajouter = new QPushButton(tr("Sur la ligne de temps"), this);
    m_ajouter->setToolTip(tr("Poser les médias choisis à la fin de la ligne de temps (ou double-clic)"));
    m_ajouter->setEnabled(false);

    auto *boutons = new QHBoxLayout;
    boutons->addWidget(m_importer);
    boutons->addWidget(m_ajouter);
    boutons->addStretch();
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(8, 0, 8, 8);
    v->addLayout(boutons);
    v->addWidget(m_liste, 1);

    connect(m_importer, &QPushButton::clicked, this, &Medias::choisirFichiers);
    auto ajouterChoisis = [this] {
        for (auto *item : m_liste->selectedItems())
            emit ajouterDemande(item->data(Qt::UserRole).toString());
    };
    connect(m_ajouter, &QPushButton::clicked, this, ajouterChoisis);
    connect(m_liste, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) { emit ajouterDemande(item->data(Qt::UserRole).toString()); });
    connect(m_liste, &QListWidget::itemSelectionChanged, this, [this] {
        const auto choisis = m_liste->selectedItems();
        m_ajouter->setEnabled(!choisis.isEmpty());
        if (!choisis.isEmpty())
            emit selection(m_infos.value(choisis.first()->data(Qt::UserRole).toString()));
    });
    connect(m_liste, &QListWidget::customContextMenuRequested, this, [this, ajouterChoisis](const QPoint &pos) {
        if (!m_liste->itemAt(pos))
            return;
        QMenu menu(this);
        menu.addAction(icones::icone("ligne_temps"), tr("Poser sur la ligne de temps"), this, ajouterChoisis);
        menu.addSeparator();
        menu.addAction(icones::icone("supprimer"), tr("Retirer des médias"), this, [this] {
            for (auto *item : m_liste->selectedItems()) {
                m_infos.remove(item->data(Qt::UserRole).toString());
                delete item;
            }
        });
        menu.exec(m_liste->viewport()->mapToGlobal(pos));
    });
}

void Medias::choisirFichiers()
{
    QSettings reglages;
    const QString dossier = reglages.value(
        "dossiers/dernier_import", QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)).toString();
    const QStringList chemins = QFileDialog::getOpenFileNames(this, tr("Importer des médias"), dossier, filtreFichiers());
    if (chemins.isEmpty())
        return;
    reglages.setValue("dossiers/dernier_import", QFileInfo(chemins.first()).absolutePath());
    importer(chemins);
}

int Medias::importer(const QStringList &chemins)
{
    int refuses = 0, ajoutes = 0;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    for (const QString &chemin : chemins) {
        const QString propre = QFileInfo(chemin).absoluteFilePath();
        if (m_infos.contains(propre))
            continue; // déjà importé
        const InfosMedia infos = m_moteur->analyser(propre, TAILLE_VIGNETTE);
        if (!infos.valide) {
            ++refuses;
            continue;
        }
        m_infos.insert(propre, infos);
        auto *item = new QListWidgetItem(iconeDe(infos), infos.nom, m_liste);
        item->setData(Qt::UserRole, propre);
        item->setToolTip(QDir::toNativeSeparators(propre));
        ++ajoutes;
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    QApplication::restoreOverrideCursor();
    if (refuses)
        emit message(tr("%n fichier(s) impossible(s) à lire.", nullptr, refuses));
    else if (ajoutes)
        emit message(tr("%n média(s) importé(s).", nullptr, ajoutes));
    return refuses;
}

QIcon Medias::iconeDe(const InfosMedia &infos) const
{
    // la vignette (ou un symbole pour les sons) centrée dans un cadre 16:9 arrondi
    const auto &c = theme::courantes();
    QPixmap pm(TAILLE_VIGNETTE * 2);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF cadre(QPointF(0, 0), QSizeF(TAILLE_VIGNETTE));
    QPainterPath arrondi;
    arrondi.addRoundedRect(cadre, 6, 6);
    p.fillPath(arrondi, QColor(c.canevas));
    p.setClipPath(arrondi);
    if (!infos.vignette.isNull()) {
        QSizeF t = infos.vignette.size().scaled(TAILLE_VIGNETTE, Qt::KeepAspectRatio);
        p.drawImage(QRectF(QPointF((cadre.width() - t.width()) / 2, (cadre.height() - t.height()) / 2), t),
                    infos.vignette);
    } else {
        const QString nom = infos.genre == QLatin1String("son") ? "son" : "film";
        icones::icone(nom, c.discret, c.accent, 40).paint(&p, QRect(60, 25, 40, 40));
    }
    p.end();
    return QIcon(pm);
}

void Medias::majIcones()
{
    for (int i = 0; i < m_liste->count(); ++i) {
        auto *item = m_liste->item(i);
        item->setIcon(iconeDe(m_infos.value(item->data(Qt::UserRole).toString())));
    }
}

void Medias::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls())
        e->acceptProposedAction();
}

void Medias::dropEvent(QDropEvent *e)
{
    QStringList chemins;
    for (const QUrl &url : e->mimeData()->urls())
        if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile())
            chemins << url.toLocalFile();
    if (!chemins.isEmpty()) {
        e->acceptProposedAction();
        importer(chemins);
    }
}
