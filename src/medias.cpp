#include "medias.h"

#include "pixane_photo.h"

#include "dialogue_infos_fichier.h"
#include "icones.h"
#include "projets_motion.h"
#include "theme.h"

#include "temps.h"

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

int Medias::importer(const QStringList &cheminsDonnes)
{
    // projets Pixane Motion : calculés par Pixane Motion, puis importés comme une vidéo (avec transparence)
    QStringList chemins;
    for (const QString &c : cheminsDonnes) {
        if (!projets_motion::estProjet(c)) {
            chemins << c;
        } else if (const QString f = projets_motion::calculer(QFileInfo(c).absoluteFilePath(), window()); !f.isEmpty()) {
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
        item->setToolTip(QDir::toNativeSeparators(motion.isEmpty() ? propre : motion));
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

void Medias::majMotion(const QString &chemin, const QString &motion)
{
    // le projet a changé depuis le calcul : nouvelle empreinte, donc nouveau fichier calculé
    const QString nouveau = projets_motion::calculer(motion, window(), projets_motion::choixDe(chemin));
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

void Medias::reglerMotion(const QString &chemin, const QString &motion)
{
    // valeurs publiées par la composition (texte, couleurs, nombres) et durée voulue ; recalcul puis remplacement
    const projets_motion::Reglables rg = projets_motion::reglables(motion);
    const projets_motion::Choix avant = projets_motion::choixDe(chemin);
    QDialog d(window());
    d.setWindowTitle(tr("Réglages Pixane Motion"));
    auto *f = new QFormLayout(&d);
    if (rg.publiees.isEmpty()) {
        auto *l = new QLabel(tr("Ce projet ne publie aucune valeur. Dans Pixane Motion, bouton « Publier une valeur » "
                                "d'un calque pour rendre son texte, sa couleur ou une autre valeur réglable ici."));
        l->setWordWrap(true);
        f->addRow(l);
    }
    struct Champ {
        QString nom, chemin;
        QLineEdit *texte = nullptr;
        QPushButton *couleur = nullptr;
        QVector<QDoubleSpinBox *> nombres;
    };
    QVector<Champ> champs;
    for (const QJsonValue &pv : rg.publiees) {
        const QJsonObject po = pv.toObject();
        Champ c;
        c.nom = po["nom"].toString();
        c.chemin = po["chemin"].toString();
        const QJsonValue v = avant.reglages.contains(c.nom) ? avant.reglages[c.nom] : po["valeur"];
        if (c.chemin == QLatin1String("texte")) {
            c.texte = new QLineEdit(v.toString());
            f->addRow(c.nom, c.texte);
        } else if (c.chemin == QLatin1String("couleur")) {
            c.couleur = new QPushButton(v.toString());
            QPushButton *b = c.couleur;
            auto peindre = [b](const QColor &k) {
                b->setText(k.name());
                b->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; }")
                                     .arg(k.name(), k.lightness() > 140 ? QStringLiteral("#000000") : QStringLiteral("#ffffff")));
            };
            peindre(QColor(v.toString()));
            connect(b, &QPushButton::clicked, &d, [b, peindre, &d] {
                const QColor k = QColorDialog::getColor(QColor(b->text()), &d);
                if (k.isValid())
                    peindre(k);
            });
            f->addRow(c.nom, b);
        } else {
            auto *w = new QWidget;
            auto *h = new QHBoxLayout(w);
            h->setContentsMargins(0, 0, 0, 0);
            for (const QJsonValue &x : v.toArray()) {
                auto *s = new QDoubleSpinBox;
                s->setRange(-1e7, 1e7);
                s->setDecimals(2);
                s->setValue(x.toDouble());
                c.nombres.append(s);
                h->addWidget(s);
            }
            f->addRow(c.nom, w);
        }
        champs.append(c);
    }
    auto *duree = new QDoubleSpinBox;
    duree->setRange(0.1, 36000);
    duree->setDecimals(2);
    duree->setSuffix(tr(" s"));
    duree->setValue(avant.duree > 0 ? avant.duree : rg.duree);
    if (rg.protege_debut > 0 || rg.protege_fin > 0)
        duree->setToolTip(tr("Le début (%1 s) et la fin (%2 s) gardent leur vitesse : seul le milieu s'étire")
                              .arg(rg.protege_debut).arg(rg.protege_fin));
    else
        duree->setToolTip(tr("Plus longue : la composition reste sur sa dernière image ; plus courte : elle est coupée"));
    f->addRow(tr("Durée"), duree);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Reset);
    boutons->button(QDialogButtonBox::Reset)->setText(tr("Valeurs d'origine"));
    f->addRow(boutons);
    connect(boutons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    bool origine = false;
    connect(boutons->button(QDialogButtonBox::Reset), &QPushButton::clicked, &d, [&] {
        origine = true;
        d.accept();
    });
    if (d.exec() != QDialog::Accepted)
        return;
    projets_motion::Choix choix;
    if (!origine) {
        for (const QJsonValue &pv : rg.publiees) {          // seulement ce qui diffère de la valeur du projet
            const QJsonObject po = pv.toObject();
            for (const Champ &c : std::as_const(champs)) {
                if (c.nom != po["nom"].toString())
                    continue;
                QJsonValue v;
                if (c.texte)
                    v = c.texte->text();
                else if (c.couleur)
                    v = c.couleur->text();
                else {
                    QJsonArray a;
                    for (QDoubleSpinBox *s : c.nombres)
                        a.append(s->value());
                    v = a;
                }
                if (v != po["valeur"])
                    choix.reglages[c.nom] = v;
            }
        }
        if (std::abs(duree->value() - rg.duree) > 1e-6)
            choix.duree = duree->value();
    }
    const QString nouveau = projets_motion::calculer(motion, window(), choix);
    if (nouveau.isEmpty() || QFileInfo(nouveau) == QFileInfo(chemin))
        return;
    const int n = m_moteur->remplacerFichier(chemin, nouveau);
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
