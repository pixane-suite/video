#include "dialogue_son_piste.h"

#include "dossiers.h"
#include "plugins_audio.h"

#include <QApplication>
#include <QCursor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QProgressDialog>
#include <QSaveFile>
#include <QTimer>
#include <QUuid>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <QLocale>

#include <cmath>

QVector<DialogueSonPiste::Prereglage> DialogueSonPiste::prereglages()
{
    return {
        {tr("Plat (aucun changement)"), {0, 0, 0, 0, 0}},
        {tr("Voix plus claire"), {-4, -2, 0, 3, 2}},
        {tr("Voix plus chaude"), {2, 2, 0, -1, -2}},
        {tr("Moins de grondement (vent, pas, ronflement)"), {-10, -3, 0, 0, 0}},
        {tr("Plus de graves"), {6, 2, 0, 0, 0}},
        {tr("Musique plus brillante"), {1, 0, -1, 2, 4}},
        {tr("Moins de sifflements (s, ch)"), {0, 0, 0, -4, -6}},
        {tr("Radio, téléphone"), {-12, -6, 5, 2, -12}},
    };
}

DialogueSonPiste::DialogueSonPiste(Moteur *moteur, int piste, QWidget *parent)
    : QDialog(parent)
    , m_moteur(moteur)
    , m_piste(piste)
    , m_avant(moteur->piste(piste).son)
{
    setWindowTitle(tr("Égaliseur, compresseur et plugins — piste %1").arg(moteur->piste(piste).nom));
    auto *v = new QVBoxLayout(this);
    auto *f = new QFormLayout;
    m_prereglage = new QComboBox(this);
    m_prereglage->addItem(tr("Personnalisé"));
    for (const Prereglage &p : prereglages())
        m_prereglage->addItem(p.nom);
    f->addRow(tr("Réglage tout fait"), m_prereglage);
    v->addLayout(f);

    auto *g = new QGridLayout;
    const QString noms[5] = {tr("Graves"), tr("Bas-médiums"), tr("Médiums"), tr("Présence"), tr("Aigus")};
    const QString hz[5] = {tr("80 Hz"), tr("250 Hz"), tr("1 kHz"), tr("4 kHz"), tr("12 kHz")};
    const int hauteur = fontMetrics().height() * 9;
    for (int b = 0; b < 5; ++b) {
        m_valeurs[b] = new QLabel(this);
        m_valeurs[b]->setAlignment(Qt::AlignCenter);
        m_valeurs[b]->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("+12,0 dB")));
        m_curseurs[b] = new QSlider(Qt::Vertical, this);
        m_curseurs[b]->setRange(-120, 120); // dixièmes de dB
        m_curseurs[b]->setPageStep(10);
        m_curseurs[b]->setTickPosition(QSlider::TicksBothSides);
        m_curseurs[b]->setTickInterval(60);
        m_curseurs[b]->setMinimumHeight(hauteur);
        auto *nom = new QPushButton(noms[b] + QLatin1Char('\n') + hz[b], this);
        nom->setFlat(true);
        nom->setToolTip(tr("Remettre à 0 dB"));
        connect(nom, &QPushButton::clicked, m_curseurs[b], [s = m_curseurs[b]] { s->setValue(0); });
        g->addWidget(m_valeurs[b], 0, b, Qt::AlignHCenter);
        g->addWidget(m_curseurs[b], 1, b, Qt::AlignHCenter);
        g->addWidget(nom, 2, b, Qt::AlignHCenter);
        connect(m_curseurs[b], &QSlider::valueChanged, this, [this, b](int val) {
            m_valeurs[b]->setText(QStringLiteral("%1%2 dB").arg(val > 0 ? QStringLiteral("+") : QString()).arg(QLocale().toString(val / 10.0, 'f', 1)));
            if (!m_maj) {
                const QSignalBlocker sb(m_prereglage);
                m_prereglage->setCurrentIndex(0);
                envoyer();
            }
        });
    }
    v->addLayout(g);

    auto *fc = new QFormLayout;
    m_compresseur = new QComboBox(this);
    m_compresseur->addItems({tr("Non"), tr("Léger"), tr("Moyen"), tr("Fort")});
    m_compresseur->setToolTip(tr("Rapproche les passages forts et faibles : une voix s'entend mieux et plus "
                                 "régulièrement, une musique paraît plus présente."));
    fc->addRow(tr("Compresseur"), m_compresseur);
    v->addLayout(fc);

    // plugins VST3 / CLAP, après l'égaliseur et le compresseur, dans l'ordre de la liste
    auto *titre = new QLabel(tr("Plugins (VST3, CLAP)"), this);
    QFont gras = titre->font();
    gras.setBold(true);
    titre->setFont(gras);
    v->addWidget(titre);
    auto *hp = new QHBoxLayout;
    m_liste = new QListWidget(this);
    m_liste->setToolTip(tr("Le son passe par les plugins de haut en bas ; la case coupe un plugin sans le retirer. "
                           "Double-clic : régler."));
    hp->addWidget(m_liste, 1);
    auto *bp = new QVBoxLayout;
    auto *ajouter = new QPushButton(tr("Ajouter…"), this);
    m_regler = new QPushButton(tr("Régler…"), this);
    m_retirer = new QPushButton(tr("Retirer"), this);
    m_monter = new QPushButton(tr("Monter"), this);
    m_descendre = new QPushButton(tr("Descendre"), this);
    for (QPushButton *b : {ajouter, m_regler, m_retirer, m_monter, m_descendre}) {
        b->setAutoDefault(false);
        bp->addWidget(b);
    }
    bp->addStretch(1);
    hp->addLayout(bp);
    v->addLayout(hp);
    m_plugins = m_avant.plugins;
    for (int i = 0; i < m_plugins.size(); ++i)
        m_cles << QUuid::createUuid().toString(QUuid::Id128);
    connect(ajouter, &QPushButton::clicked, this, &DialogueSonPiste::ajouterPlugin);
    connect(m_regler, &QPushButton::clicked, this, &DialogueSonPiste::reglerPlugin);
    connect(m_liste, &QListWidget::itemDoubleClicked, this, [this] { reglerPlugin(); });
    connect(m_liste, &QListWidget::currentRowChanged, this, [this] { montrerPlugins(m_liste->currentRow()); });
    connect(m_liste, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        const int i = m_liste->row(it);
        if (m_maj || i < 0 || i >= m_plugins.size())
            return;
        m_plugins[i].actif = it->checkState() == Qt::Checked;
        envoyer();
    });
    connect(m_retirer, &QPushButton::clicked, this, [this] {
        const int i = m_liste->currentRow();
        if (i < 0 || i >= m_plugins.size())
            return;
        if (QProcess *p = m_reglages.take(m_cles[i]))
            p->kill();
        m_plugins.removeAt(i);
        m_cles.removeAt(i);
        montrerPlugins(std::min(i, int(m_plugins.size()) - 1));
        envoyer();
    });
    for (QPushButton *b : {m_monter, m_descendre})
        connect(b, &QPushButton::clicked, this, [this, haut = b == m_monter] {
            const int i = m_liste->currentRow(), j = haut ? i - 1 : i + 1;
            if (i < 0 || j < 0 || j >= m_plugins.size())
                return;
            m_plugins.swapItemsAt(i, j);
            m_cles.swapItemsAt(i, j);
            montrerPlugins(j);
            envoyer();
        });
    auto *minuterie = new QTimer(this); // réglages changés dans les fenêtres des plugins
    connect(minuterie, &QTimer::timeout, this, [this] {
        if (lireEtats())
            envoyer();
    });
    minuterie->start(400);
    montrerPlugins(m_plugins.isEmpty() ? -1 : 0);
    auto *note = new QLabel(tr("Les changements s'entendent tout de suite pendant la lecture ; ils s'appliquent à tous "
                               "les clips de la piste. Un plugin qui plante peut fermer Pixane Video : enregistrez "
                               "votre projet avant d'essayer un nouveau plugin."),
                            this);
    note->setWordWrap(true);
    note->setObjectName("discret");
    v->addWidget(note);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *plat = boutons->addButton(tr("Tout remettre à plat"), QDialogButtonBox::ResetRole);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(plat, &QPushButton::clicked, this, [this] {
        montrer(SonPiste{});
        envoyer();
    });
    v->addWidget(boutons);

    connect(m_prereglage, &QComboBox::activated, this, [this](int i) {
        if (i <= 0)
            return;
        SonPiste s;
        const Prereglage p = prereglages().value(i - 1);
        std::copy(std::begin(p.bandes), std::end(p.bandes), std::begin(s.bandes));
        s.compresseur = m_compresseur->currentIndex();
        montrer(s);
        m_prereglage->setCurrentIndex(i);
        envoyer();
    });
    connect(m_compresseur, &QComboBox::activated, this, [this] { envoyer(); });
    montrer(m_avant);
    // le réglage tout fait qui correspond
    for (int i = 0; i < prereglages().size(); ++i) {
        bool pareil = true;
        for (int b = 0; b < 5; ++b)
            pareil = pareil && std::abs(prereglages()[i].bandes[b] - m_avant.bandes[b]) < 0.05;
        if (pareil)
            m_prereglage->setCurrentIndex(i + 1);
    }
}

void DialogueSonPiste::montrer(const SonPiste &s)
{
    m_maj = true;
    for (int b = 0; b < 5; ++b) {
        m_curseurs[b]->setValue(int(std::lround(s.bandes[b] * 10)));
        emit m_curseurs[b]->valueChanged(m_curseurs[b]->value()); // texte de la valeur
    }
    m_compresseur->setCurrentIndex(std::clamp(s.compresseur, 0, 3));
    m_maj = false;
}

void DialogueSonPiste::envoyer()
{
    SonPiste s;
    for (int b = 0; b < 5; ++b)
        s.bandes[b] = m_curseurs[b]->value() / 10.0;
    s.compresseur = m_compresseur->currentIndex();
    s.plugins = m_plugins;
    m_moteur->reglerSonPiste(m_piste, s);
}

DialogueSonPiste::~DialogueSonPiste()
{
    fermerReglages();
}

void DialogueSonPiste::reject()
{
    fermerReglages();
    m_moteur->reglerSonPiste(m_piste, m_avant);
    QDialog::reject();
}

void DialogueSonPiste::accept()
{
    if (lireEtats())
        envoyer();
    fermerReglages();
    QDialog::accept();
}

void DialogueSonPiste::fermerReglages()
{
    for (QProcess *p : std::as_const(m_reglages)) {
        p->disconnect();
        p->kill();
        p->waitForFinished(2000);
        delete p;
    }
    m_reglages.clear();
}

void DialogueSonPiste::montrerPlugins(int choisi)
{
    m_maj = true;
    if (m_liste->count() != m_plugins.size()) {
        m_liste->clear();
        for (int i = 0; i < m_plugins.size(); ++i)
            new QListWidgetItem(m_liste);
    }
    for (int i = 0; i < m_plugins.size(); ++i) {
        QListWidgetItem *it = m_liste->item(i);
        const PluginSon &p = m_plugins[i];
        it->setText(QStringLiteral("%1  (%2)").arg(p.nom, p.genre == QLatin1String("clap") ? QStringLiteral("CLAP")
                                                                                             : QStringLiteral("VST3")));
        it->setToolTip(QDir::toNativeSeparators(p.chemin));
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(p.actif ? Qt::Checked : Qt::Unchecked);
        if (!QFileInfo::exists(p.chemin))
            it->setText(it->text() + QLatin1Char(' ') + tr("— introuvable"));
    }
    if (choisi >= 0 && choisi < m_liste->count() && m_liste->currentRow() != choisi)
        m_liste->setCurrentRow(choisi);
    const int i = m_liste->currentRow();
    m_regler->setEnabled(i >= 0);
    m_retirer->setEnabled(i >= 0);
    m_monter->setEnabled(i > 0);
    m_descendre->setEnabled(i >= 0 && i + 1 < m_plugins.size());
    m_maj = false;
}

void DialogueSonPiste::ajouterPlugin()
{
    auto chercher = [this] {
        QProgressDialog attente(tr("Recherche des plugins installés…"), tr("Arrêter"), 0, 0, this);
        attente.setWindowTitle(windowTitle());
        attente.setMinimumDuration(300);
        attente.setWindowModality(Qt::WindowModal);
        pluginsaudio::chercher([&attente](int fait, int total, const QString &f) {
            attente.setMaximum(total);
            attente.setValue(fait);
            attente.setLabelText(tr("Recherche des plugins installés…") + QLatin1Char('\n') + QFileInfo(f).fileName());
            QApplication::processEvents();
            return !attente.wasCanceled();
        });
    };
    if (!pluginsaudio::chercheUneFois())
        chercher();
    QMenu menu(this);
    QVector<pluginsaudio::Plugin> l = pluginsaudio::connus();
    QMap<QString, QMenu *> editeurs; // beaucoup de plugins : un sous-menu par éditeur
    if (l.size() > 12)
        for (const pluginsaudio::Plugin &p : std::as_const(l))
            editeurs.insert(p.editeur.isEmpty() ? tr("Autres") : p.editeur, nullptr);
    for (auto it = editeurs.begin(); it != editeurs.end(); ++it)
        it.value() = menu.addMenu(it.key());
    for (int k = 0; k < l.size(); ++k) {
        const pluginsaudio::Plugin &p = l[k];
        QMenu *m = editeurs.isEmpty() ? &menu : editeurs.value(p.editeur.isEmpty() ? tr("Autres") : p.editeur);
        QAction *a = m->addAction(QStringLiteral("%1  (%2)").arg(p.nom, p.genre == QLatin1String("clap") ? QStringLiteral("CLAP")
                                                                                                         : QStringLiteral("VST3")));
        a->setData(k);
        a->setToolTip(QDir::toNativeSeparators(p.chemin));
    }
    if (l.isEmpty())
        menu.addAction(tr("Aucun plugin trouvé (dossiers VST3, CLAP, et Plugins audio des Préférences)"))->setEnabled(false);
    menu.addSeparator();
    QAction *encore = menu.addAction(tr("Chercher à nouveau les plugins installés"));
    menu.setToolTipsVisible(true);
    QAction *a = menu.exec(QCursor::pos());
    if (!a)
        return;
    if (a == encore) {
        chercher();
        ajouterPlugin();
        return;
    }
    const pluginsaudio::Plugin p = l.value(a->data().toInt());
    m_plugins << PluginSon{p.genre, p.chemin, p.id, p.nom, {}, true};
    m_cles << QUuid::createUuid().toString(QUuid::Id128);
    montrerPlugins(int(m_plugins.size()) - 1);
    envoyer();
}

void DialogueSonPiste::reglerPlugin()
{
    const int i = m_liste->currentRow();
    if (i < 0 || i >= m_plugins.size())
        return;
    const QString cle = m_cles[i];
    if (m_reglages.contains(cle)) // déjà ouverte
        return;
    const PluginSon &p = m_plugins[i];
    const QString fichier = QDir(dossiers::travail(QStringLiteral("plugins"))).filePath(cle + QStringLiteral(".etat"));
    QSaveFile s(fichier);
    if (s.open(QIODevice::WriteOnly)) {
        s.write(p.etat.toBase64());
        s.commit();
    }
    m_dates[cle] = QFileInfo(fichier).lastModified();
    auto *pr = new QProcess(this);
    connect(pr, &QProcess::finished, this, [this, cle, pr](int code) {
        if (lireEtats())
            envoyer();
        m_reglages.remove(cle);
        if (code == 2)
            QMessageBox::warning(this, windowTitle(), tr("Ce plugin ne s'ouvre pas : %1")
                                                          .arg(QString::fromUtf8(pr->readAllStandardOutput()).section(QLatin1Char('\t'), 1).trimmed()));
        pr->deleteLater();
    });
    m_reglages.insert(cle, pr);
    pr->start(pluginsaudio::programme(), {p.genre, QDir::toNativeSeparators(p.chemin), p.id, fichier,
                                          tr("%1 — piste %2").arg(p.nom, m_moteur->piste(m_piste).nom),
                                          tr("Ce plugin n'a pas de réglage.")});
}

bool DialogueSonPiste::lireEtats()
{
    bool change = false;
    for (int i = 0; i < m_plugins.size(); ++i) {
        const QString cle = m_cles[i];
        if (!m_dates.contains(cle))
            continue;
        const QString fichier = QDir(dossiers::travail(QStringLiteral("plugins"))).filePath(cle + QStringLiteral(".etat"));
        const QDateTime d = QFileInfo(fichier).lastModified();
        if (d == m_dates.value(cle))
            continue;
        m_dates[cle] = d;
        QFile f(fichier);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QByteArray etat = QByteArray::fromBase64(f.readAll());
        if (!etat.isEmpty() && etat != m_plugins[i].etat) {
            m_plugins[i].etat = etat;
            change = true;
        }
    }
    return change;
}
