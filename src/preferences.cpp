#include "preferences.h"

#include "icones.h"
#include "proxys.h"

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
QLabel *section(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("titre_section");
    return l;
}
} // namespace

DialoguePreferences::DialoguePreferences(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Préférences"));
    setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 75);

    auto *v = new QVBoxLayout(this);

    // --- dossiers
    v->addWidget(section(tr("DOSSIERS"), this));
    auto *f = new QFormLayout;
    f->addRow(tr("Projets"), ligneDossier(dossiers::Genre::Projets, tr("Dossier des projets")));
    f->addRow(tr("Exportations"), ligneDossier(dossiers::Genre::Exportations, tr("Dossier des exportations")));
    f->addRow(tr("Sauvegardes automatiques"),
              ligneDossier(dossiers::Genre::Sauvegardes, tr("Dossier des sauvegardes automatiques")));
    f->addRow(tr("Dossier de travail"), ligneDossier(dossiers::Genre::Travail, tr("Dossier de travail")));
    v->addLayout(f);

    // place prise par le dossier de travail, et bouton pour le vider
    m_place = new QLabel(this);
    m_place->setObjectName("discret");
    m_place->setWordWrap(true);
    auto *vider = new QPushButton(icones::icone("supprimer"), tr("Vider le dossier de travail"), this);
    vider->setToolTip(tr("Effacer les fichiers refaits automatiquement (images des titres, motifs des transitions, "
                         "montages déjà exportés, copies allégées)"));
    connect(vider, &QPushButton::clicked, this, [this] {
        const QString d = dossiers::travail();
        if (QMessageBox::question(this, tr("Préférences"),
                                  tr("Vider le dossier de travail ?\n%1\n\nCes fichiers seront refaits si besoin. Les "
                                     "projets, les médias et les exportations ne sont pas touchés.")
                                      .arg(QDir::toNativeSeparators(d)))
            != QMessageBox::Yes)
            return;
        emit avantVider();
        QApplication::setOverrideCursor(Qt::WaitCursor);
        dossiers::vider(d);
        QApplication::restoreOverrideCursor();
        m_vide = true;
        emit travailVide();
        majPlace();
    });
    auto *ligne = new QHBoxLayout;
    ligne->addWidget(m_place, 1);
    ligne->addWidget(vider);
    f->addRow(QString(), ligne);
    auto *note = new QLabel(tr("Dossier de travail : images des titres, motifs des transitions, montages envoyés à "
                               "l'exportation (et plus tard les copies allégées pour un aperçu fluide). En changeant "
                               "de dossier, les anciens fichiers restent dans l'ancien."),
                            this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    f->addRow(QString(), note);

    // --- aperçu
    v->addSpacing(fontMetrics().lineSpacing() / 2);
    v->addWidget(section(tr("APERÇU"), this));
    m_proxys = new QComboBox(this);
    m_proxys->addItem(tr("Pour les vidéos plus grandes que 1080p (4K…)"), "grandes");
    m_proxys->addItem(tr("Pour toutes les vidéos plus grandes que 540p"), "toutes");
    m_proxys->addItem(tr("Jamais"), "jamais");
    m_proxys->setCurrentIndex(std::max(0, m_proxys->findData(proxys::mode())));
    auto *f3 = new QFormLayout;
    f3->addRow(tr("Copies allégées"), m_proxys);
    auto *note3 = new QLabel(tr("Petites copies (540 lignes) faites en arrière-plan dans le dossier de travail, pour que "
                                "l'aperçu reste fluide. L'exportation utilise toujours les originaux."),
                             this);
    note3->setObjectName("discret");
    note3->setWordWrap(true);
    f3->addRow(QString(), note3);
    v->addLayout(f3);

    // --- sauvegarde automatique
    v->addSpacing(fontMetrics().lineSpacing() / 2);
    v->addWidget(section(tr("SAUVEGARDE AUTOMATIQUE"), this));
    m_minutes = new QComboBox(this);
    m_minutes->addItem(tr("Toutes les minutes"), 1);
    for (int n : {2, 5, 10})
        m_minutes->addItem(tr("Toutes les %1 minutes").arg(n), n);
    m_minutes->addItem(tr("Jamais"), 0);
    m_minutes->setCurrentIndex(
        std::max(0, m_minutes->findData(QSettings().value("projets/sauvegarde_minutes", 1).toInt())));
    auto *f2 = new QFormLayout;
    f2->addRow(tr("Fréquence"), m_minutes);
    auto *note2 = new QLabel(tr("Seulement si le montage a changé. Après un arrêt anormal, Pixane Video propose de "
                                "récupérer le montage au démarrage."),
                             this);
    note2->setObjectName("discret");
    note2->setWordWrap(true);
    f2->addRow(QString(), note2);
    v->addLayout(f2);
    v->addStretch();

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(boutons);
    majPlace();
}

QWidget *DialoguePreferences::ligneDossier(dossiers::Genre g, const QString &titreChoix)
{
    auto *w = new QWidget(this);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto *champ = new QLineEdit(QDir::toNativeSeparators(dossiers::dossier(g)), w);
    champ->setToolTip(tr("Dossier de base : %1").arg(QDir::toNativeSeparators(dossiers::defaut(g))));
    champ->setCursorPosition(0); // montrer le début du chemin
    m_champs.insert(int(g), champ);
    auto *parcourir = new QPushButton(tr("Parcourir…"), w);
    connect(parcourir, &QPushButton::clicked, this, [this, champ, titreChoix] {
        const QString d = QFileDialog::getExistingDirectory(this, titreChoix, champ->text());
        if (!d.isEmpty())
            champ->setText(QDir::toNativeSeparators(d)), champ->setCursorPosition(0);
    });
    auto *base = new QToolButton(w);
    base->setIcon(icones::icone("annuler"));
    base->setAutoRaise(true);
    base->setToolTip(tr("Revenir au dossier de base"));
    connect(base, &QToolButton::clicked, this,
            [champ, g] { champ->setText(QDir::toNativeSeparators(dossiers::defaut(g))); });
    h->addWidget(champ, 1);
    h->addWidget(parcourir);
    h->addWidget(base);
    return w;
}

void DialoguePreferences::majPlace()
{
    const qint64 octets = dossiers::taille(dossiers::dossier(dossiers::Genre::Travail));
    m_place->setText(tr("Place prise : %1").arg(QLocale().formattedDataSize(octets)));
}

bool DialoguePreferences::travailChange() const
{
    return m_vide
           || QDir::cleanPath(QDir::fromNativeSeparators(m_champs.value(int(dossiers::Genre::Travail))->text()))
                  != QDir::cleanPath(dossiers::dossier(dossiers::Genre::Travail));
}

void DialoguePreferences::appliquer()
{
    for (auto it = m_champs.cbegin(); it != m_champs.cend(); ++it) {
        const auto g = dossiers::Genre(it.key());
        const QString d = QDir::fromNativeSeparators(it.value()->text().trimmed());
        if (!d.isEmpty() && !QDir().mkpath(d)) {
            QMessageBox::warning(this, tr("Préférences"),
                                 tr("Impossible de créer le dossier :\n%1").arg(QDir::toNativeSeparators(d)));
            continue;
        }
        dossiers::regler(g, d);
    }
    QSettings().setValue("projets/sauvegarde_minutes", m_minutes->currentData().toInt());
    proxys::setMode(m_proxys->currentData().toString());
}
