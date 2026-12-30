#include "medias.h"

#include "autres_logiciels.h"

#include "cadrage.h"
#include "pixane_photo.h"

#include "dialogue_infos_fichier.h"
#include "icones.h"
#include "dialogue_titre_motion.h"
#include "projets_motion.h"
#include "theme.h"

#include "temps.h"

#include <algorithm>
#include <cmath>
#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QLineEdit>
#include <QLabel>
#include <QJsonArray>
#include <QFormLayout>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QDialog>
#include <QColorDialog>
#include <QDragEnterEvent>
#include <QPainterPath>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QSet>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
const QSize TAILLE_VIGNETTE(240, 135); // vignette fabriquée (réduite à l'affichage)
constexpr int ROLE_GLISSER = Qt::UserRole + 1; // ce que la ligne de temps reçoit quand on glisse le média

// Liste qui se glisse vers la ligne de temps (type « application/x-pixane-media »).
class ListeMedias : public QListWidget
{
public:
    using QListWidget::QListWidget;

protected:
    QStringList mimeTypes() const override { return {QStringLiteral("application/x-pixane-media")}; }
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override
    {
        if (items.isEmpty())
            return nullptr;
        auto *m = new QMimeData;
        m->setData(QStringLiteral("application/x-pixane-media"), items.first()->data(ROLE_GLISSER).toByteArray());
        return m;
    }
};
} // namespace

QString Medias::filtreFichiers()
{
    return QObject::tr("Médias (*.mp4 *.mkv *.mov *.json *.avi *.webm *.m4v *.mts *.m2ts *.ts *.mpg *.mpeg *.wmv *.flv "
                       "*.3gp *.ogv *.mxf *.mp3 *.wav *.flac *.m4a *.aac *.ogg *.opus *.wma *.aif *.aiff *.ac3 *.eac3 *.dts "
                       "*.jpg *.jpeg *.png *.bmp *.tif *.tiff *.webp *.gif *.pixmot);;Tous les fichiers (*.*)");
}

Medias::Medias(Moteur *moteur, QWidget *parent)
    : QWidget(parent)
    , m_moteur(moteur)
{
    setAcceptDrops(true);
    m_liste = new ListeMedias(this);
    m_liste->setResizeMode(QListView::Adjust);
    m_liste->setMovement(QListView::Static);
    m_liste->setWordWrap(true);
    m_liste->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_liste->setContextMenuPolicy(Qt::CustomContextMenu);
    m_liste->setAcceptDrops(false);
    m_liste->setDragEnabled(true); // glisser un média sur la ligne de temps
    m_liste->setDragDropMode(QAbstractItemView::DragOnly);

    m_importer = new QPushButton(tr("Importer…"), this);
    m_importer->setToolTip(tr("Ajouter des vidéos, des sons ou des images (Ctrl+I) ; on peut aussi les glisser ici "
                              "depuis l'Explorateur"));
    m_ajouter = new QPushButton(tr("Sur la ligne de temps"), this);
    m_ajouter->setToolTip(tr("Poser les médias choisis à la fin de la ligne de temps (ou double-clic)"));
    m_ajouter->setEnabled(false);
    // affichage : vignettes (3 tailles) ou liste en texte
    m_affichage = new QToolButton(this);
    m_affichage->setObjectName("affichage_medias");
    m_affichage->setAutoRaise(true);
    m_affichage->setPopupMode(QToolButton::InstantPopup);
    m_affichage->setToolTip(tr("Affichage des médias : vignettes ou liste"));
    auto *menuAffichage = new QMenu(m_affichage);
    auto *groupe = new QActionGroup(menuAffichage);
    for (const auto &[cle, nom] : {std::pair{"petit", tr("Petites vignettes")}, std::pair{"moyen", tr("Vignettes moyennes")},
                                   std::pair{"grand", tr("Grandes vignettes")}, std::pair{"liste", tr("Liste (texte)")}}) {
        auto *a = menuAffichage->addAction(nom);
        a->setCheckable(true);
        a->setData(QString::fromLatin1(cle));
        groupe->addAction(a);
        connect(a, &QAction::triggered, this, [this, c = QString::fromLatin1(cle)] { setAffichage(c); });
    }
    connect(menuAffichage, &QMenu::aboutToShow, this, [this, groupe] {
        for (auto *a : groupe->actions())
            a->setChecked(a->data().toString() == m_mode);
    });
    m_affichage->setMenu(menuAffichage);

    auto *boutons = new QHBoxLayout;
    boutons->addWidget(m_importer);
    boutons->addWidget(m_ajouter);
    boutons->addStretch();
    boutons->addWidget(m_affichage);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(8, 0, 8, 8);
    v->addLayout(boutons);
    v->addWidget(m_liste, 1);
    setAffichage(QSettings().value("medias/affichage", "moyen").toString());

    connect(m_importer, &QPushButton::clicked, this, &Medias::choisirFichiers);
    auto ajouterChoisis = [this] {
        QStringList l;
        for (auto *item : m_liste->selectedItems())
            l << item->data(Qt::UserRole).toString();
        if (!l.isEmpty())
            emit ajouterDemande(l);
    };
    connect(m_ajouter, &QPushButton::clicked, this, ajouterChoisis);
    connect(m_liste, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem *item) { emit ajouterDemande({item->data(Qt::UserRole).toString()}); });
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
        const QString chemin = m_liste->itemAt(pos)->data(Qt::UserRole).toString();
        menu.addAction(icones::icone("info"), tr("Informations sur le fichier…"), this, [this, chemin] {
            DialogueInfosFichier(chemin, this).exec();
        })->setEnabled(QFileInfo::exists(chemin));
        if (pixane_photo::imageOuvrable(chemin)) {
            menu.addAction(tr("Ouvrir dans Pixane Photo"), this, [this, chemin] {
                if (!pixane_photo::ouvrir(chemin))
                    emit message(tr("Pixane Photo n'est pas installé : il se télécharge sur %1").arg(pixane_photo::pageTelechargement()));
            })->setEnabled(QFileInfo::exists(chemin));
        }
        if (const QString motion = projets_motion::source(chemin); !motion.isEmpty()) {
            menu.addSeparator();
            menu.addAction(tr("Ouvrir dans Pixane Motion"), this, [this, motion] {
                if (!projets_motion::ouvrirDansMotion(motion))
                    emit message(tr("Pixane Motion est introuvable."));
            })->setEnabled(QFileInfo::exists(motion));
            menu.addAction(tr("Mettre à jour depuis Pixane Motion"), this, [this, chemin, motion] { majMotion(chemin, motion); })
                ->setEnabled(QFileInfo::exists(motion));
            menu.addAction(tr("Réglages Pixane Motion (texte, couleurs, durée)…"), this,
                           [this, chemin, motion] { reglerMotion(chemin, motion); })
                ->setEnabled(QFileInfo::exists(motion));
        }
        menu.addSeparator();
        menu.addAction(icones::icone("supprimer"), tr("Retirer des médias"), this, [this] {
            QStringList l;
            for (auto *item : m_liste->selectedItems())
                l << item->data(Qt::UserRole).toString();
            retirer(l);
        });
        menu.addAction(tr("Retirer les médias non utilisés"), this, &Medias::retirerInutilises)->setEnabled(!inutilises().isEmpty());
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
    importer(autres_logiciels::trier(window(), chemins));
}

int Medias::importer(const QStringList &cheminsDonnes)
{
    // projets Pixane Motion : calculés par Pixane Motion, puis importés comme une vidéo (avec transparence)
    QStringList chemins;
    for (const QString &c : cheminsDonnes) {
        if (!projets_motion::estProjet(c)) {
            chemins << c;
        } else if (const QString f = projets_motion::calculer(QFileInfo(c).absoluteFilePath(), window(), aLaTaille(c, {})); !f.isEmpty()) {
            chemins << f;
        }
    }
    int refuses = 0, ajoutes = 0;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    for (const QString &chemin : std::as_const(chemins)) {
        const QString propre = QFileInfo(chemin).absoluteFilePath();
        if (m_infos.contains(propre))
            continue; // déjà importé
        const InfosMedia infos = m_moteur->analyser(propre, TAILLE_VIGNETTE);
        if (!infos.valide) {
            ++refuses;
            continue;
        }
        m_infos.insert(propre, infos);
        auto *item = new QListWidgetItem(iconeDe(infos), texteDe(infos), m_liste);
        item->setData(Qt::UserRole, propre);
        item->setData(ROLE_GLISSER, donneesGlisser(infos, propre));
        const QString motion = projets_motion::source(propre);
        QString bulle = QDir::toNativeSeparators(motion.isEmpty() ? propre : motion);
        if (!infos.lumiere.isEmpty())
            bulle += QLatin1Char('\n') + tr("%1 : vraie vidéo HDR, lumières et couleurs étendues.").arg(hdr::nom(infos.lumiere));
        else if (!marqueLumiere(infos).isEmpty())
            bulle += QLatin1Char('\n') + tr("Vidéo normale (SDR) en %1 bits : dégradés plus fins.").arg(infos.bits);
        item->setToolTip(bulle);
        ++ajoutes;
        emit importe(infos);
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    QApplication::restoreOverrideCursor();
    if (refuses)
        emit message(tr("%n fichier(s) impossible(s) à lire.", nullptr, refuses));
    else if (ajoutes)
        emit message(tr("%n média(s) importé(s).", nullptr, ajoutes));
    if (ajoutes)
        emit change();
    return refuses;
}

projets_motion::Choix Medias::aLaTaille(const QString &motion, projets_motion::Choix choix, const QString &chemin) const
{
    QString place = cadrage::reglage() == QLatin1String("remplir") ? QStringLiteral("remplir") : QString();
    if (!chemin.isEmpty())
        for (const ClipPose &c : m_moteur->clipsDeplies())
            if (!c.estTitre && QFileInfo(c.chemin) == QFileInfo(chemin)) {
                if (!c.motion.vide()) { // clip modifié dans Pixane Motion : toujours à la taille de la vidéo d'origine
                    choix.echelle = 1;
                    return choix;
                }
                place = c.effets.cadrage;
                break;
            }
    // montage vide et automatique : sa taille n'est pas encore connue
    choix.echelle = m_moteur->profilFixe() ? projets_motion::echelle(motion, m_moteur->tailleImage(), place) : 1;
    return choix;
}

void Medias::tailleMotion()
{
    QStringList faits;
    const auto clips = m_moteur->clipsDeplies();
    for (const ClipPose &c : clips) {
        if (c.estTitre || c.estSon || faits.contains(c.chemin))
            continue;
        faits << c.chemin;
        const QString motion = projets_motion::source(c.chemin);
        if (motion.isEmpty() || !QFileInfo::exists(motion) || projets_motion::dossierMotion().isEmpty())
            continue;
        const projets_motion::Choix avant = projets_motion::choixDe(c.chemin), choix = aLaTaille(motion, avant, c.chemin);
        if (std::abs(choix.echelle - avant.echelle) < 1e-4)
            continue;
        const QString nouveau = projets_motion::calculer(motion, window(), choix);
        if (nouveau.isEmpty() || QFileInfo(nouveau) == QFileInfo(c.chemin))
            continue;
        m_moteur->remplacerFichier(c.chemin, nouveau);
        retirer({c.chemin});
        importer({nouveau});
    }
}

void Medias::majMotion(const QString &chemin, const QString &motion)
{
    // le projet a changé depuis le calcul : nouvelle empreinte, donc nouveau fichier calculé
    const QString nouveau = projets_motion::calculer(motion, window(), aLaTaille(motion, projets_motion::choixDe(chemin), chemin));
    if (nouveau.isEmpty())
        return;
    if (QFileInfo(nouveau) == QFileInfo(chemin)) {
        emit message(tr("Le projet Pixane Motion n'a pas changé : rien à mettre à jour."));
        return;
    }
    const int n = m_moteur->remplacerFichier(chemin, nouveau);
    retirer({chemin});
    importer({nouveau});
    montrer(nouveau);
    emit message(tr("Projet Pixane Motion mis à jour (%n clip(s) du montage).", nullptr, n));
}

void Medias::reglerMotion(const QString &chemin, const QString &motion, int clip)
{
    // valeurs publiées par la composition (textes, logo, couleurs, nombres) et durée ; recalcul puis remplacement
    DialogueTitreMotion d(motion, projets_motion::choixDe(chemin), false, window());
    if (d.exec() != QDialog::Accepted)
        return;
    const QString nouveau = projets_motion::calculer(motion, window(), aLaTaille(motion, d.choix(), chemin));
    if (nouveau.isEmpty() || QFileInfo(nouveau) == QFileInfo(chemin))
        return;
    const int n = m_moteur->remplacerFichier(chemin, nouveau, clip);
    const auto clips = m_moteur->clipsDeplies(); // l'ancien reste dans la liste tant qu'un autre clip s'en sert
    if (std::none_of(clips.begin(), clips.end(), [&](const ClipPose &c) { return QFileInfo(c.chemin) == QFileInfo(chemin); }))
        retirer({chemin});
    importer({nouveau});
    montrer(nouveau);
    emit message(tr("Projet Pixane Motion recalculé avec ces réglages (%n clip(s) du montage).", nullptr, n));
}

QByteArray Medias::donneesGlisser(const InfosMedia &infos, const QString &chemin)
{
    // chemin, durée (images), images par seconde, genre, son (lignes)
    return QStringLiteral("%1\n%2\n%3\n%4\n%5")
        .arg(chemin)
        .arg(infos.duree)
        .arg(infos.ips, 0, 'g', 10)
        .arg(infos.genre)
        .arg(infos.codecAudio.isEmpty() ? 0 : 1)
        .toUtf8();
}

InfosMedia Medias::infos(const QString &chemin) const
{
    return m_infos.value(chemin);
}

void Medias::retirer(const QStringList &chemins)
{
    for (int i = m_liste->count() - 1; i >= 0; --i) {
        const QString c = m_liste->item(i)->data(Qt::UserRole).toString();
        if (!chemins.contains(c))
            continue;
        m_infos.remove(c);
        delete m_liste->takeItem(i);
    }
    emit change();
}

QStringList Medias::inutilises() const
{
    QSet<QString> montage;
    for (const QString &f : m_moteur->fichiersDuMontage())
        montage.insert(QFileInfo(f).absoluteFilePath());
    for (const ClipPose &c : m_moteur->clipsDeplies())
        if (!c.motion.vide()) // « Revenir au clip d'origine » en a besoin
            montage.insert(QFileInfo(c.motion.origine).absoluteFilePath());
    QStringList l = chemins();
    l.removeIf([&](const QString &c) { return montage.contains(QFileInfo(c).absoluteFilePath()); });
    return l;
}

void Medias::retirerInutilises()
{
    const QStringList l = inutilises();
    retirer(l);
    emit message(tr("%n média(s) retiré(s) de la liste. Les fichiers restent sur le disque.", nullptr, int(l.size())));
}

bool Medias::montrer(const QString &chemin)
{
    const QString propre = QFileInfo(chemin).absoluteFilePath();
    for (int i = 0; i < m_liste->count(); ++i)
        if (QFileInfo(m_liste->item(i)->data(Qt::UserRole).toString()).absoluteFilePath() == propre) {
            m_liste->clearSelection();
            m_liste->setCurrentItem(m_liste->item(i));
            m_liste->item(i)->setSelected(true);
            m_liste->scrollToItem(m_liste->item(i));
            return true;
        }
    return false;
}

// « HDR10 », « HLG », « 10 bits » (vidéo normale aux dégradés fins) ; vide pour les autres
QString Medias::marqueLumiere(const InfosMedia &infos)
{
    if (infos.genre != QLatin1String("video"))
        return {};
    if (!infos.lumiere.isEmpty())
        return hdr::nom(infos.lumiere);
    return infos.bits >= 10 ? tr("10 bits") : QString();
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
        const int cote = TAILLE_VIGNETTE.height() * 4 / 9;
        icones::icone(nom, c.discret, c.accent, cote)
            .paint(&p, QRect((TAILLE_VIGNETTE.width() - cote) / 2, (TAILLE_VIGNETTE.height() - cote) / 2, cote, cote));
    }
    // pastilles : lumière (HDR, 10 bits) en haut à droite, pistes de son en bas à droite (« 5.1 + stéréo », « 2 sons »)
    const QString sons = pistesson::resume(infos.sons);
    for (const auto &[marque, enHaut] : {std::pair{marqueLumiere(infos), true}, std::pair{sons, false}}) {
        if (marque.isEmpty())
            continue;
        const bool accent = enHaut && !infos.lumiere.isEmpty();
        QFont f = p.font();
        f.setPixelSize(TAILLE_VIGNETTE.height() / 7);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        const QFontMetricsF fm(f);
        const QSizeF t(fm.horizontalAdvance(marque) + 10, fm.height() + 4);
        const QRectF r(cadre.right() - t.width() - 5, enHaut ? 5 : cadre.bottom() - t.height() - 5, t.width(), t.height());
        QPainterPath fond;
        fond.addRoundedRect(r, t.height() / 2, t.height() / 2);
        p.fillPath(fond, accent ? QColor(c.accent) : QColor(0, 0, 0, 170));
        p.setPen(!accent || QColor(c.accent).lightnessF() < 0.6 ? Qt::white : Qt::black);
        p.drawText(r, Qt::AlignCenter, marque);
    }
    p.end();
    return QIcon(pm);
}

QStringList Medias::chemins() const
{
    QStringList l;
    for (int i = 0; i < m_liste->count(); ++i)
        l << m_liste->item(i)->data(Qt::UserRole).toString();
    return l;
}

void Medias::reemettre()
{
    for (int i = 0; i < m_liste->count(); ++i)
        emit importe(m_infos.value(m_liste->item(i)->data(Qt::UserRole).toString()));
}

void Medias::vider()
{
    m_liste->clear();
    m_infos.clear();
    m_ajouter->setEnabled(false);
    emit change();
}

QString Medias::texteDe(const InfosMedia &infos) const
{
    if (m_mode != QLatin1String("liste"))
        return infos.nom;
    QString genre = infos.genre == QLatin1String("son")     ? tr("Son")
                    : infos.genre == QLatin1String("image") ? tr("Image")
                                                            : tr("Vidéo");
    QStringList details{genre};
    if (infos.genre != QLatin1String("image"))
        details << temps::code(infos.duree, infos.ips);
    if (infos.largeur > 0 && infos.hauteur > 0)
        details << QStringLiteral("%1 × %2").arg(infos.largeur).arg(infos.hauteur);
    if (const QString marque = marqueLumiere(infos); !marque.isEmpty())
        details << marque;
    if (const QString sons = pistesson::resume(infos.sons); !sons.isEmpty())
        details << sons;
    return infos.nom + QLatin1Char('\n') + details.join(QStringLiteral(" · "));
}

void Medias::setAffichage(const QString &mode)
{
    m_mode = QStringList{"petit", "moyen", "grand", "liste"}.contains(mode) ? mode : QStringLiteral("moyen");
    QSettings().setValue("medias/affichage", m_mode);
    const int ligne = fontMetrics().lineSpacing();
    if (m_mode == QLatin1String("liste")) {
        m_liste->setViewMode(QListView::ListMode);
        m_liste->setIconSize(QSize(ligne * 2 * 16 / 9, ligne * 2));
        m_liste->setGridSize(QSize());
        m_liste->setSpacing(2);
        m_liste->setWordWrap(false);
    } else {
        const int h = m_mode == QLatin1String("petit") ? 54 : m_mode == QLatin1String("grand") ? 135 : 90;
        const QSize taille(h * 16 / 9, h);
        m_liste->setViewMode(QListView::IconMode);
        m_liste->setIconSize(taille);
        m_liste->setGridSize(taille + QSize(24, ligne * 2 + 14));
        m_liste->setSpacing(0);
        m_liste->setWordWrap(true);
    }
    m_liste->setMovement(QListView::Static);
    m_liste->setDragEnabled(true);
    m_liste->setDragDropMode(QAbstractItemView::DragOnly);
    for (int i = 0; i < m_liste->count(); ++i) {
        auto *item = m_liste->item(i);
        item->setText(texteDe(m_infos.value(item->data(Qt::UserRole).toString())));
    }
    majIcones();
}

void Medias::majIcones()
{
    m_affichage->setIcon(icones::icone(m_mode == QLatin1String("liste") ? "liste" : "vignettes"));
    for (int i = 0; i < m_liste->count(); ++i) {
        auto *item = m_liste->item(i);
        item->setIcon(iconeDe(m_infos.value(item->data(Qt::UserRole).toString())));
    }
}

void Medias::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls()) { // une copie, jamais un déplacement : l'Explorateur effacerait l'original
        e->setDropAction(Qt::CopyAction);
        e->accept();
    }
}

void Medias::dropEvent(QDropEvent *e)
{
    QStringList chemins;
    for (const QUrl &url : e->mimeData()->urls())
        if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile())
            chemins << url.toLocalFile();
    if (!chemins.isEmpty()) {
        e->setDropAction(Qt::CopyAction);
        e->accept();
        importer(autres_logiciels::trier(window(), chemins));
    }
}
