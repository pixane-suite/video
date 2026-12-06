#include "dialogue_moteur.h"

#include "moteur_ia.h"

#include <QCheckBox>

#include <algorithm>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStorageInfo>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace installmoteur;

namespace {
QString taille(qint64 octets)
{
    return octets ? QLocale().formattedDataSize(octets, 1) : QObject::tr("moins de 5 Mo");
}
} // namespace

DialogueMoteur::DialogueMoteur(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Installer le moteur IA"));
    auto *v = new QVBoxLayout(this);
    m_intro = new QLabel(this);
    m_intro->setWordWrap(true);
    v->addWidget(m_intro);

    m_liste = new QTreeWidget(this);
    m_liste->setHeaderLabels({tr("Élément"), tr("Taille"), tr("Licence"), tr("État")});
    m_liste->setRootIsDecorated(false);
    m_liste->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_liste->setMinimumWidth(fontMetrics().averageCharWidth() * 100);
    m_liste->hide();
    v->addWidget(m_liste);

    m_ligneDossier = new QWidget(this);
    auto *h = new QHBoxLayout(m_ligneDossier);
    h->setContentsMargins(0, 0, 0, 0);
    h->addWidget(new QLabel(tr("Dossier du moteur IA :"), m_ligneDossier));
    m_dossier = new QLineEdit(QDir::toNativeSeparators(dossierChoisi()), m_ligneDossier);
    h->addWidget(m_dossier, 1);
    auto *parcourir = new QPushButton(tr("Parcourir…"), m_ligneDossier);
    h->addWidget(parcourir);
    connect(parcourir, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Dossier du moteur IA"), m_dossier->text());
        if (!d.isEmpty())
            m_dossier->setText(QDir::toNativeSeparators(d));
    });
    connect(m_dossier, &QLineEdit::textChanged, this, &DialogueMoteur::actualiser);
    m_ligneDossier->hide();
    v->addWidget(m_ligneDossier);

    m_place = new QLabel(this);
    m_place->setWordWrap(true);
    v->addWidget(m_place);

    m_accepte = new QCheckBox(tr("J'accepte la licence FLUX.1 [dev] (usage non commercial)"), this);
    m_lien = new QLabel(tr("Flux Fill est sous licence FLUX.1 [dev] non commerciale : usage personnel permis, pas d'usage "
                           "commercial. <a href=\"%1\">Lire la licence</a>")
                            .arg(licenceFlux()),
                        this);
    m_lien->setWordWrap(true);
    m_lien->setOpenExternalLinks(true);
    m_accepte->hide();
    m_lien->hide();
    connect(m_accepte, &QCheckBox::toggled, this, &DialogueMoteur::actualiser);
    v->addWidget(m_lien);
    v->addWidget(m_accepte);
    m_video = new QCheckBox(tr("Avec l'IA vidéo pour finir l'effacement (Wan 2.1 VACE, environ 11 Go) : zone refaite sur "
                               "une suite d'images, sans rectangle ni tache"),
                            this);
    m_video->setChecked(true);
    m_video->hide();
    connect(m_video, &QCheckBox::toggled, this, [this] { montrer(m_tous, m_complet); });
    v->addWidget(m_video);

    m_barre = new QProgressBar(this);
    m_barre->setRange(0, 1000);
    m_barre->hide();
    v->addWidget(m_barre);
    m_vitesse = new QLabel(this);
    v->addWidget(m_vitesse);

    auto *boutons = new QDialogButtonBox(this);
    m_installer = boutons->addButton(tr("Installer"), QDialogButtonBox::AcceptRole);
    m_fermer = boutons->addButton(tr("Fermer"), QDialogButtonBox::RejectRole);
    m_installer->hide();
    connect(m_installer, &QPushButton::clicked, this, &DialogueMoteur::commencer);
    connect(m_fermer, &QPushButton::clicked, this, &DialogueMoteur::reject);
    v->addWidget(boutons);

    analyser();
}

void DialogueMoteur::analyser()
{
    const bool installe = !moteuria::dossierComfyUi().isEmpty();
    bool ouvert = false;
    for (int port : {8188, 8189, 8190})
        ouvert = ouvert || moteuria::Moteur::repond(port);
    if (!installe && !ouvert) {
        if (versionPilote() <= 0) {
            m_intro->setText(tr("Le moteur IA de la Suite Pixane demande une carte graphique NVIDIA (8 Go de mémoire "
                                "graphique conseillés), introuvable sur cet ordinateur. Sans lui, Pixane Video invente le "
                                "décor avec LaMa seul."));
            return;
        }
        m_intro->setText(tr("Le moteur IA de la Suite Pixane (ComfyUI) n'est pas sur cet ordinateur. Pixane Video peut "
                            "l'installer avec Flux Fill, qui redessine net le décor inventé quand on enlève un élément. "
                            "Tout vient des sites officiels (GitHub, Hugging Face). On peut arrêter : l'installation "
                            "reprendra plus tard où elle s'est arrêtée. Pixane Photo se servira du même moteur et n'y "
                            "ajoutera que ce qui lui manque."));
        montrer(catalogue(versionPilote() >= 580), true);
        return;
    }
    m_intro->setText(tr("Recherche de ce que le moteur IA a déjà… (jusqu'à 4 minutes s'il faut le démarrer)"));
    m_fermer->setEnabled(true);
    moteuria::Moteur::instance().joindre(this, [this](int port) {
        if (port < 0) {
            m_intro->setText(tr("Le moteur IA ne démarre pas. Détails : %1")
                                 .arg(QDir::toNativeSeparators(QString::fromLocal8Bit(qgetenv("LOCALAPPDATA"))
                                                               + QStringLiteral("/Pixane/moteur-video.log"))));
            return;
        }
        QStringList notes;
        const QByteArray infos = moteuria::Moteur::lire(port, QStringLiteral("/object_info"), 60000);
        const QByteArray dossiers = moteuria::Moteur::lire(port, QStringLiteral("/experiment/models"), 30000);
        const QVector<Element> l = manquants(infos, dossiers, moteuria::dossierComfyUi(), &notes);
        m_python = moteuria::pythonComfyUi();
        if (l.isEmpty()) {
            m_intro->setText((notes.isEmpty() ? tr("Le moteur IA a déjà tout ce qu'il faut à Pixane Video : Flux Fill et l'IA vidéo sont prêts.")
                                              : notes.join(QLatin1Char('\n'))));
            return;
        }
        m_intro->setText(tr("Le moteur IA de la Suite Pixane est déjà sur cet ordinateur. Il ne manque que ceci pour que "
                            "Pixane Video redessine net le décor inventé (Flux Fill) et finisse l'effacement (IA vidéo). "
                            "Rien n'est remplacé ni effacé.")
                         + (notes.isEmpty() ? QString() : QStringLiteral("\n") + notes.join(QLatin1Char('\n'))));
        montrer(l, false);
    });
}

void DialogueMoteur::montrer(const QVector<Element> &elements, bool complet)
{
    m_tous = elements;
    m_complet = complet;
    // IA vidéo : facultative (case cochée d'origine)
    const bool video = std::any_of(elements.cbegin(), elements.cend(), [](const Element &e) { return elementVideo(e); });
    m_video->setVisible(video);
    m_elements.clear();
    for (const Element &e : elements)
        if (!elementVideo(e) || m_video->isChecked())
            m_elements << e;
    m_liste->clear();
    bool flux = false;
    for (const Element &e : std::as_const(m_elements)) {
        auto *it = new QTreeWidgetItem(m_liste, {e.nom, taille(e.taille),
                                                 e.licence, QString()});
        it->setData(0, Qt::UserRole, e.cle);
        flux = flux || e.cle == QLatin1String("fill");
    }
    m_liste->resizeColumnToContents(1);
    m_liste->resizeColumnToContents(2);
    m_liste->show();
    m_ligneDossier->setVisible(complet);
    m_accepte->setVisible(flux);
    m_lien->setVisible(flux);
    m_installer->show();
    actualiser();
    adjustSize();
}

void DialogueMoteur::actualiser()
{
    const QString dossier = m_complet ? QDir::cleanPath(QDir::fromNativeSeparators(m_dossier->text())) : dossierComplement();
    qint64 besoin = 0;
    if (m_complet) {
        besoin = tailleRestante(dossier, m_elements);
    } else {
        for (const Element &e : m_elements)
            besoin += e.taille;
    }
    // place libre sur le disque du dossier (ou de son plus proche parent qui existe)
    QString d = m_complet ? dossier : m_elements.isEmpty() ? dossier : QFileInfo(m_elements.last().dest).path();
    while (!QFileInfo::exists(d) && QFileInfo(d).path() != d)
        d = QFileInfo(d).path();
    const qint64 libre = QStorageInfo(d).bytesAvailable();
    const bool assez = libre < 0 || libre > besoin;
    m_place->setText(tr("Place nécessaire : %1 ; libre : %2.").arg(taille(besoin), QLocale().formattedDataSize(libre, 1))
                     + (assez ? QString() : QStringLiteral(" ") + tr("Pas assez de place : choisissez un autre dossier.")));
    m_installer->setEnabled(assez && (!m_accepte->isVisible() || m_accepte->isChecked()) && !(m_travail && m_travail->enCours()));
}

void DialogueMoteur::commencer()
{
    const QString dossier = m_complet ? QDir::cleanPath(QDir::fromNativeSeparators(m_dossier->text())) : dossierComplement();
    if (m_complet && dossier.startsWith(QDir::fromNativeSeparators(qEnvironmentVariable("ProgramFiles")), Qt::CaseInsensitive)) {
        QMessageBox::warning(this, windowTitle(), tr("Le moteur IA ne peut pas aller dans un dossier protégé comme « Program "
                                                     "Files ». Choisissez un autre dossier."));
        return;
    }
    delete m_travail;
    m_travail = new Installation(dossier, m_elements, !m_complet, m_python, this);
    connect(m_travail, &Installation::etat, this, [this](const QString &cle, const QString &texte) {
        for (int i = 0; i < m_liste->topLevelItemCount(); ++i)
            if (m_liste->topLevelItem(i)->data(0, Qt::UserRole).toString() == cle)
                m_liste->topLevelItem(i)->setText(3, texte);
    });
    connect(m_travail, &Installation::progres, this, [this](double fait, double total, double vitesse) {
        m_barre->setValue(total > 0 ? int(fait * 1000 / total) : 0);
        m_vitesse->setText(vitesse > 0 ? tr("%1 sur %2, %3/s, encore environ %4 min")
                                             .arg(QLocale().formattedDataSize(qint64(fait), 1),
                                                  QLocale().formattedDataSize(qint64(total), 1),
                                                  QLocale().formattedDataSize(qint64(vitesse), 1))
                                             .arg(qMax(1, int((total - fait) / vitesse / 60)))
                                       : QString());
    });
    connect(m_travail, &Installation::fini, this, [this](bool reussi, const QString &message) {
        m_installer->setText(tr("Installer"));
        m_vitesse->clear();
        m_dossier->setEnabled(true);
        if (reussi) {
            moteuria::Moteur::instance().oublier();
            m_installer->hide();
            m_barre->setValue(1000);
            QString texte = message;
            if (!m_complet || std::any_of(m_elements.cbegin(), m_elements.cend(),
                                          [](const Element &e) { return e.genre == QLatin1String("zip"); }))
                for (int port : {8188, 8189})
                    if (moteuria::Moteur::repond(port)) {
                        texte += QStringLiteral("\n\n") + tr("Fermez le moteur IA ouvert (ComfyUI ou Pixane Photo) puis rouvrez-le "
                                                             "pour qu'il voie ce qui vient d'être ajouté.");
                        break;
                    }
            QMessageBox::information(this, windowTitle(), texte);
        } else {
            m_installer->setEnabled(true);
            QMessageBox::warning(this, windowTitle(), message);
        }
        actualiser();
    });
    m_installer->setText(tr("Installer"));
    m_installer->setEnabled(false);
    m_dossier->setEnabled(false);
    m_barre->show();
    m_travail->lancer();
    // « Arrêter » à la place de « Fermer » pendant le travail
    m_fermer->setText(tr("Arrêter"));
    connect(m_travail, &Installation::fini, m_fermer, [this] { m_fermer->setText(tr("Fermer")); });
}

void DialogueMoteur::reject()
{
    if (m_travail && m_travail->enCours()) {
        if (QMessageBox::question(this, windowTitle(), tr("Arrêter l'installation ? Elle reprendra plus tard où elle s'est arrêtée."))
            != QMessageBox::Yes)
            return;
        m_travail->arreter();
        return; // « fini » arrive tout de suite après
    }
    QDialog::reject();
}
