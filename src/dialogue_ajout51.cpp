#include "dialogue_ajout51.h"

#include "exportation.h"
#include "modeles_ia.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSlider>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {
const QStringList EXTENSIONS{QStringLiteral("mkv"), QStringLiteral("mp4"), QStringLiteral("m4v"), QStringLiteral("mov"), QStringLiteral("webm")};
}

DialogueAjout51::DialogueAjout51(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Ajouter un 5.1 à des vidéos finies"));
    setAcceptDrops(true);
    auto *v = new QVBoxLayout(this);
    v->setSpacing(10);
    auto *intro = new QLabel(tr("Chaque vidéo est recopiée avec une piste 5.1 en plus, créée à partir de sa stéréo. L'image et le son d'origine ne sont pas "
                                "réencodés : aucune perte. Les originaux ne sont pas modifiés."), this);
    intro->setWordWrap(true);
    v->addWidget(intro);

    m_liste = new QTreeWidget(this);
    m_liste->setRootIsDecorated(false);
    m_liste->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_liste->setHeaderLabels({tr("Vidéo"), tr("État")});
    m_liste->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_liste->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_liste->header()->setStretchLastSection(false);
    m_liste->setMinimumHeight(fontMetrics().height() * 10);
    v->addWidget(m_liste, 1);

    auto *b = new QHBoxLayout;
    m_ajouter = new QPushButton(tr("Ajouter des vidéos…"), this);
    m_ajouterDossier = new QPushButton(tr("Ajouter un dossier…"), this);
    m_ajouterDossier->setToolTip(tr("Toutes les vidéos du dossier et de ses sous-dossiers"));
    m_retirer = new QPushButton(tr("Retirer"), this);
    b->addWidget(m_ajouter);
    b->addWidget(m_ajouterDossier);
    b->addWidget(m_retirer);
    b->addStretch();
    v->addLayout(b);

    auto *f = new QFormLayout;
    m_methode = new QComboBox(this);
    m_methode->addItem(tr("Calcul simple (rapide)"), QStringLiteral("simple"));
    m_methode->addItem(tr("Voix séparée par l'IA (plus long)"), QStringLiteral("ia"));
    f->addRow(tr("Méthode"), m_methode);
    auto *la = new QHBoxLayout;
    m_arriere = new QSlider(Qt::Horizontal, this);
    m_arriere->setRange(0, 100);
    auto *valeur = new QLabel(this);
    valeur->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("100 %")));
    connect(m_arriere, &QSlider::valueChanged, valeur, [valeur](int x) { valeur->setText(tr("%1 %").arg(x)); });
    la->addWidget(m_arriere, 1);
    la->addWidget(valeur);
    f->addRow(tr("Son à l'arrière"), la);
    m_piste = new QComboBox(this);
    m_piste->addItem(tr("5.1 par défaut, stéréo en 2e piste (conseillé)"), QStringLiteral("51"));
    m_piste->addItem(tr("Stéréo par défaut, 5.1 en 2e piste"), QStringLiteral("20"));
    f->addRow(tr("Pistes de son"), m_piste);
    m_note = new QLabel(this);
    m_note->setObjectName("discret");
    m_note->setWordWrap(true);
    f->addRow(QString(), m_note);
    auto *ld = new QHBoxLayout;
    m_dossier = new QLineEdit(this);
    m_dossier->setPlaceholderText(tr("Un dossier « 5.1 » à côté de chaque vidéo"));
    m_dossier->setClearButtonEnabled(true);
    m_parcourir = new QPushButton(tr("Parcourir…"), this);
    ld->addWidget(m_dossier, 1);
    ld->addWidget(m_parcourir);
    f->addRow(tr("Dossier d'arrivée"), ld);
    v->addLayout(f);

    m_etat = new QLabel(this);
    m_etat->setWordWrap(true);
    v->addWidget(m_etat);
    m_barre = new QProgressBar(this);
    m_barre->setRange(0, 1000);
    m_barre->hide();
    v->addWidget(m_barre);
    auto *bas = new QHBoxLayout;
    m_ouvrir = new QPushButton(tr("Ouvrir le dossier"), this);
    bas->addWidget(m_ouvrir);
    bas->addStretch();
    m_demarrer = new QPushButton(this);
    m_demarrer->setObjectName("principal");
    auto *fermer = new QPushButton(tr("Fermer"), this);
    bas->addWidget(m_demarrer);
    bas->addWidget(fermer);
    v->addLayout(bas);
    for (QPushButton *x : {m_ajouter, m_ajouterDossier, m_retirer, m_parcourir, m_ouvrir, fermer})
        x->setAutoDefault(false);

    QSettings s;
    m_methode->setCurrentIndex(std::max(0, m_methode->findData(s.value("ajout51/methode").toString())));
    m_piste->setCurrentIndex(std::max(0, m_piste->findData(s.value("ajout51/piste").toString())));
    m_arriere->setValue(s.value("ajout51/arriere", 60).toInt());
    valeur->setText(tr("%1 %").arg(m_arriere->value()));
    m_dossier->setText(s.value("ajout51/dossier").toString());

    const QString filtre = tr("Vidéos") + QStringLiteral(" (*.") + EXTENSIONS.join(QStringLiteral(" *.")) + QLatin1Char(')');
    connect(m_ajouter, &QPushButton::clicked, this, [this, filtre] {
        QSettings r;
        const QStringList l = QFileDialog::getOpenFileNames(this, tr("Ajouter des vidéos"), r.value("ajout51/origine").toString(), filtre);
        if (!l.isEmpty())
            r.setValue("ajout51/origine", QFileInfo(l.first()).absolutePath());
        ajouter(l);
    });
    connect(m_ajouterDossier, &QPushButton::clicked, this, [this] {
        QSettings r;
        const QString d = QFileDialog::getExistingDirectory(this, tr("Ajouter un dossier"), r.value("ajout51/origine").toString());
        if (d.isEmpty())
            return;
        r.setValue("ajout51/origine", d);
        if (ajouter({d}) == 0)
            m_etat->setText(tr("Pas de nouvelle vidéo dans ce dossier."));
    });
    connect(m_retirer, &QPushButton::clicked, this, [this] {
        const auto choisis = m_liste->selectedItems();
        for (QTreeWidgetItem *it : choisis) {
            const int i = m_liste->indexOfTopLevelItem(it);
            if (i < 0 || i == m_courante)
                continue;
            m_lignes.remove(i);
            delete m_liste->takeTopLevelItem(i);
            if (i < m_courante)
                --m_courante;
        }
        majBoutons();
    });
    connect(m_parcourir, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Dossier d'arrivée"), m_dossier->text());
        if (!d.isEmpty())
            m_dossier->setText(QDir::toNativeSeparators(d));
    });
    connect(m_ouvrir, &QPushButton::clicked, this, [this] {
        for (int i = int(m_lignes.size()) - 1; i >= 0; --i)
            if (m_lignes[i].etat == Etat::Fini) {
                QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(m_lignes[i].cible).absolutePath()));
                return;
            }
    });
    connect(m_demarrer, &QPushButton::clicked, this, [this] { m_processus ? arreter() : demarrer(); });
    connect(fermer, &QPushButton::clicked, this, &DialogueAjout51::close);
    connect(m_liste, &QTreeWidget::itemSelectionChanged, this, &DialogueAjout51::majBoutons);
    connect(m_methode, &QComboBox::currentIndexChanged, this, &DialogueAjout51::majNote);
    connect(m_piste, &QComboBox::currentIndexChanged, this, &DialogueAjout51::majNote);
    majNote();
    majBoutons();
    resize(fontMetrics().averageCharWidth() * 120, sizeHint().height());
}

DialogueAjout51::~DialogueAjout51()
{
    if (m_processus) { // fin du logiciel
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        exportation::effacerPassages(m_lignes[m_courante].cible);
    }
}

void DialogueAjout51::majNote()
{
    QString t = m_piste->currentData().toString() == QLatin1String("51")
                    ? tr("La plupart des lecteurs (Emby…) prennent la piste par défaut : un ensemble 5.1 joue les six canaux, et un appareil stéréo les "
                         "mélange lui-même, ce qui redonne le son d'origine.")
                    : tr("La stéréo est lue d'office partout, même sur un ensemble 5.1 : là, il faudra choisir la piste 5.1 dans le lecteur.");
    if (m_methode->currentData().toString() == QLatin1String("ia"))
        t += QLatin1Char(' ') + tr("Avec l'IA : deux à trois minutes de calcul par chanson, 45 minutes de vidéo au plus.");
    m_note->setText(t);
}

int DialogueAjout51::ajouter(const QStringList &chemins)
{
    QStringList l;
    for (const QString &c : chemins) {
        if (QFileInfo(c).isDir()) {
            QStringList trouves;
            QDirIterator it(c, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext())
                if (const QString f = it.next(); QFileInfo(f).absoluteDir().dirName() != QLatin1String("5.1")) // nos copies
                    trouves << f;
            trouves.sort(Qt::CaseInsensitive);
            l += trouves;
        } else {
            l << c;
        }
    }
    int n = 0;
    for (const QString &c : std::as_const(l)) {
        const QString p = QDir::cleanPath(c);
        if (!EXTENSIONS.contains(QFileInfo(p).suffix().toLower()))
            continue;
        const bool deja = std::any_of(m_lignes.cbegin(), m_lignes.cend(), [&](const Ligne &x) { return x.source.compare(p, Qt::CaseInsensitive) == 0; });
        if (deja)
            continue;
        m_lignes.append({p, {}, Etat::Attente, {}});
        auto *it = new QTreeWidgetItem(m_liste, {QFileInfo(p).fileName(), QString()});
        it->setToolTip(0, QDir::toNativeSeparators(p));
        montrer(int(m_lignes.size()) - 1);
        ++n;
    }
    majBoutons();
    return n;
}

QString DialogueAjout51::cible(const QString &source) const
{
    const QFileInfo i(source);
    const QString d = m_dossier->text().trimmed();
    return QDir::cleanPath((d.isEmpty() ? i.absolutePath() + QStringLiteral("/5.1") : d) + QLatin1Char('/') + i.fileName());
}

void DialogueAjout51::montrer(int i)
{
    const Ligne &l = m_lignes[i];
    QString t;
    switch (l.etat) {
    case Etat::Attente: t = tr("En attente"); break;
    case Etat::EnCours: t = tr("Calcul…"); break;
    case Etat::Fini: t = tr("Fini, copie vérifiée"); break;
    case Etat::Saute: t = l.detail; break;
    case Etat::Echec: t = tr("Échec"); break;
    }
    if (auto *it = m_liste->topLevelItem(i)) {
        it->setText(1, t);
        it->setToolTip(1, l.detail);
    }
}

void DialogueAjout51::majBoutons()
{
    const bool c = m_processus;
    int reste = 0, finis = 0;
    for (const Ligne &l : std::as_const(m_lignes)) {
        reste += l.etat == Etat::Attente || l.etat == Etat::Echec;
        finis += l.etat == Etat::Fini;
    }
    m_demarrer->setText(c ? tr("Arrêter") : tr("Démarrer"));
    m_demarrer->setEnabled(c || reste > 0);
    m_ouvrir->setEnabled(finis > 0);
    m_retirer->setEnabled(!m_liste->selectedItems().isEmpty());
    for (QWidget *w : std::initializer_list<QWidget *>{m_methode, m_piste, m_arriere, m_dossier, m_parcourir})
        w->setEnabled(!c); // mêmes réglages pour toute la série
    m_barre->setVisible(c);
}

void DialogueAjout51::reglerPour(const QString &methode, const QString &dossier)
{
    m_methode->setCurrentIndex(std::max(0, m_methode->findData(methode)));
    m_dossier->setText(dossier);
}

QStringList DialogueAjout51::etats() const
{
    QStringList l;
    for (int i = 0; i < m_liste->topLevelItemCount(); ++i)
        l << m_liste->topLevelItem(i)->text(1);
    return l;
}

void DialogueAjout51::demarrer()
{
    if (m_processus)
        return;
    if (m_methode->currentData().toString() == QLatin1String("ia") && modeleVoix && !modeleVoix())
        return;
    QSettings s;
    s.setValue("ajout51/methode", m_methode->currentData());
    s.setValue("ajout51/piste", m_piste->currentData());
    s.setValue("ajout51/arriere", m_arriere->value());
    s.setValue("ajout51/dossier", m_dossier->text().trimmed());
    m_arret = false;
    for (int i = 0; i < m_lignes.size(); ++i)
        if (m_lignes[i].etat == Etat::Echec) { // un nouvel essai
            m_lignes[i].etat = Etat::Attente;
            m_lignes[i].detail.clear();
            montrer(i);
        }
    suivante();
}

void DialogueAjout51::suivante()
{
    m_courante = -1;
    for (int i = 0; i < m_lignes.size() && !m_arret && m_courante < 0; ++i) {
        Ligne &l = m_lignes[i];
        if (l.etat != Etat::Attente)
            continue;
        l.cible = cible(l.source);
        const QString dossier = QFileInfo(l.cible).absolutePath();
        if (!QFileInfo::exists(l.source)) {
            l.etat = Etat::Echec;
            l.detail = tr("Le fichier n'est plus là.");
        } else if (QFileInfo::exists(l.cible)) { // l'original lui-même, ou une copie déjà faite : jamais remplacé
            l.etat = Etat::Saute;
            l.detail = tr("Sauté : déjà un fichier de ce nom dans le dossier d'arrivée");
        } else if (!QDir().mkpath(dossier)) {
            l.etat = Etat::Echec;
            l.detail = tr("Impossible de créer le dossier :\n%1").arg(QDir::toNativeSeparators(dossier));
        } else {
            m_courante = i;
        }
        montrer(i);
    }
    if (m_courante < 0) {
        int finis = 0, sautes = 0, echecs = 0;
        for (const Ligne &l : std::as_const(m_lignes)) {
            finis += l.etat == Etat::Fini;
            sautes += l.etat == Etat::Saute;
            echecs += l.etat == Etat::Echec;
        }
        m_etat->setText(tr("Finies : %1 · sautées : %2 · en échec : %3").arg(finis).arg(sautes).arg(echecs)
                        + (echecs ? QLatin1Char('\n') + tr("Laissez la souris sur « Échec » pour en voir la raison.") : QString()));
        majBoutons();
        return;
    }
    Ligne &l = m_lignes[m_courante];
    l.etat = Etat::EnCours;
    montrer(m_courante);
    m_liste->scrollToItem(m_liste->topLevelItem(m_courante));
    m_etat->setText(QFileInfo(l.source).fileName());
    m_barre->setValue(0);
    m_journal.clear();
    const QString ext = QFileInfo(l.source).suffix().toLower(), methode = m_methode->currentData().toString();
    QStringList a{QDir::toNativeSeparators(l.source), QDir::toNativeSeparators(l.cible), QStringLiteral("ajouter_51=") + methode,
                  QStringLiteral("surround_arriere=%1").arg(m_arriere->value()), QStringLiteral("surround_piste=") + m_piste->currentData().toString(),
                  // WebM n'accepte que l'Opus
                  ext == QLatin1String("webm") ? QStringLiteral("acodec=libopus") : QStringLiteral("acodec=ac3"),
                  ext == QLatin1String("webm") ? QStringLiteral("ab=448") : QStringLiteral("ab=640"),
                  QStringLiteral("f=") + (ext == QLatin1String("mkv") ? QStringLiteral("matroska") : ext == QLatin1String("m4v") ? QStringLiteral("mp4") : ext)};
    if (ext != QLatin1String("mkv") && ext != QLatin1String("webm"))
        a << QStringLiteral("movflags=+faststart");
    if (methode == QLatin1String("ia"))
        a << QStringLiteral("surround_modele=") + modelesia::chemin(modelesia::demucs());
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &DialogueAjout51::lire);
    connect(m_processus, &QProcess::finished, this, [this](int code, QProcess::ExitStatus s) { termine(s == QProcess::NormalExit ? code : -1); });
    connect(m_processus, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            termine(-1);
    });
    m_processus->start(exportation::programme(), a);
    if (m_processus)
        exportation::attacherAuLogiciel(m_processus->processId());
    majBoutons();
}

void DialogueAjout51::lire()
{
    static const QRegularExpression avance(QStringLiteral("^progression (\\d+) (\\d+)"));
    while (m_processus && m_processus->canReadLine()) {
        const QString t = QString::fromUtf8(m_processus->readLine()).trimmed();
        if (const auto m = avance.match(t); m.hasMatch())
            m_barre->setValue(m.captured(1).toInt());
        else if (!t.isEmpty())
            m_journal += t + QLatin1Char('\n');
    }
}

void DialogueAjout51::termine(int code)
{
    if (!m_processus)
        return;
    lire();
    m_processus->deleteLater();
    m_processus = nullptr;
    Ligne &l = m_lignes[m_courante];
    if (code == 0) {
        l.etat = Etat::Fini;
        l.detail = QDir::toNativeSeparators(l.cible);
    } else {
        nettoyer(l.cible);
        if (m_arret) {
            l.etat = Etat::Attente;
        } else if (code == 6 || code == 7) {
            l.etat = Etat::Saute;
            l.detail = code == 6 ? tr("Sautée : déjà un son 5.1") : tr("Sautée : pas de son");
        } else {
            l.etat = Etat::Echec;
            l.detail = (code == 2   ? tr("Cette vidéo n'a pas pu être lue.")
                        : code == 5 ? tr("Le 5.1 n'a pas pu être créé. Vérifiez la place sur le disque, ou choisissez « Calcul simple » à la place de l'IA.")
                                    : tr("La copie n'a pas pu être écrite ou vérifiée : elle a été effacée. L'original n'a pas changé."))
                       + QLatin1Char('\n') + m_journal.trimmed().section(QLatin1Char('\n'), -4);
        }
    }
    montrer(m_courante);
    suivante();
}

// Fichiers de passage, et le dossier s'il vient d'être créé pour rien (rmdir : seulement vide). pixane-ia met un instant à
// s'arrêter : second passage un peu après.
void DialogueAjout51::nettoyer(const QString &cible)
{
    exportation::effacerPassages(cible);
    QDir().rmdir(QFileInfo(cible).absolutePath());
    QTimer::singleShot(1500, this, [this, cible] {
        if (m_processus && m_courante >= 0 && m_lignes[m_courante].cible == cible)
            return; // relancé entre-temps
        exportation::effacerPassages(cible);
        if (!m_processus)
            QDir().rmdir(QFileInfo(cible).absolutePath());
    });
}

void DialogueAjout51::arreter()
{
    if (!m_processus)
        return;
    m_arret = true;
    m_processus->kill(); // la suite dans termine()
}

bool DialogueAjout51::quitterPossible()
{
    if (!m_processus)
        return true;
    if (QMessageBox::question(this, windowTitle(), tr("Un calcul est en cours. L'arrêter ? Les vidéos déjà finies sont gardées.")) != QMessageBox::Yes)
        return false;
    arreter();
    return true;
}

void DialogueAjout51::closeEvent(QCloseEvent *e)
{
    quitterPossible() ? e->accept() : e->ignore();
}

void DialogueAjout51::reject() // Échap
{
    if (quitterPossible())
        QDialog::reject();
}

void DialogueAjout51::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls())
        e->acceptProposedAction();
}

void DialogueAjout51::dropEvent(QDropEvent *e)
{
    QStringList l;
    for (const QUrl &u : e->mimeData()->urls())
        if (u.isLocalFile())
            l << u.toLocalFile();
    ajouter(l);
    e->acceptProposedAction();
}
