#include "dialogue_export.h"
#include "dossiers.h"

#include "exportation.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

DialogueExport::DialogueExport(QSize tailleMontage, double rapport, QWidget *parent)
    : QDialog(parent)
    , m_tailleMontage(tailleMontage)
    , m_rapport(rapport)
{
    setWindowTitle(tr("Exporter le montage"));
    setMinimumWidth(560);
    QSettings reglages;

    m_prereglage = new QComboBox(this);
    for (const auto &p : exportation::prereglages())
        m_prereglage->addItem(p.nom, p.cle);
    const int i = m_prereglage->findData(reglages.value("export/prereglage", "youtube"));
    m_prereglage->setCurrentIndex(std::max(0, i));

    m_description = new QLabel(this);
    m_description->setObjectName("discret");
    m_description->setWordWrap(true);

    m_taille = new QComboBox(this);

    m_nom = new QLineEdit(this);
    m_nom->setText(tr("Montage"));
    m_dossier = new QLineEdit(this);
    QString dossier = dossiers::exportations(); // Préférences, ou le dernier dossier choisi
    if (!QDir(dossier).exists())
        dossier = dossiers::defaut(dossiers::Genre::Exportations);
    m_dossier->setText(QDir::toNativeSeparators(dossier));
    auto *parcourir = new QPushButton(tr("Parcourir…"), this);
    connect(parcourir, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Dossier des exportations"), m_dossier->text());
        if (!d.isEmpty())
            m_dossier->setText(QDir::toNativeSeparators(d));
    });
    auto *ligneDossier = new QHBoxLayout;
    ligneDossier->addWidget(m_dossier, 1);
    ligneDossier->addWidget(parcourir);

    m_resume = new QLabel(this);
    m_resume->setObjectName("discret");
    m_resume->setWordWrap(true);
    m_resume->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *formulaire = new QFormLayout;
    formulaire->setVerticalSpacing(10);
    formulaire->setHorizontalSpacing(14);
    formulaire->addRow(tr("Préréglage"), m_prereglage);
    formulaire->addRow(QString(), m_description);
    formulaire->addRow(tr("Taille de l'image"), m_taille);
    formulaire->addRow(tr("Nom du fichier"), m_nom);
    formulaire->addRow(tr("Dossier"), ligneDossier);

    auto *boutons = new QDialogButtonBox(this);
    auto *ok = boutons->addButton(tr("Ajouter à la file d'exportation"), QDialogButtonBox::AcceptRole);
    ok->setDefault(true);
    // le bouton principal est en gras (feuille de style) : lui laisser la place de son texte
    QFont gras = ok->font();
    gras.setWeight(QFont::DemiBold);
    ok->setMinimumWidth(QFontMetrics(gras).horizontalAdvance(ok->text()) + 40);
    boutons->addButton(QDialogButtonBox::Cancel);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(18, 18, 18, 14);
    v->setSpacing(12);
    v->addLayout(formulaire);
    v->addWidget(m_resume);
    v->addStretch();
    v->addWidget(boutons);

    connect(m_prereglage, &QComboBox::currentIndexChanged, this, &DialogueExport::majPrereglage);
    connect(m_taille, &QComboBox::currentIndexChanged, this, &DialogueExport::majResume);
    connect(m_nom, &QLineEdit::textChanged, this, &DialogueExport::majResume);
    connect(m_dossier, &QLineEdit::textChanged, this, &DialogueExport::majResume);
    majPrereglage();
    const int t = m_taille->findData(reglages.value("export/taille", 0));
    if (t >= 0)
        m_taille->setCurrentIndex(t);
}

QString DialogueExport::cle() const
{
    return m_prereglage->currentData().toString();
}

bool DialogueExport::tailleDuMontage() const
{
    return !exportation::prereglage(cle()).vertical && m_taille->currentData().toInt() == 0;
}

QSize DialogueExport::taille() const
{
    return exportation::tailleExport(m_tailleMontage, m_rapport, m_taille->currentData().toInt(),
                                     exportation::prereglage(cle()).vertical);
}

QString DialogueExport::fichier() const
{
    QString nom = m_nom->text().trimmed();
    static const QString interdits = QStringLiteral("<>:\"/\\|?*");
    for (QChar &c : nom)
        if (interdits.contains(c))
            c = QLatin1Char('-');
    const QString ext = QLatin1Char('.') + exportation::prereglage(cle()).extension;
    if (nom.endsWith(ext, Qt::CaseInsensitive))
        nom.chop(ext.size());
    return QDir(QDir::fromNativeSeparators(m_dossier->text().trimmed())).filePath(nom + ext);
}

void DialogueExport::majPrereglage()
{
    const auto p = exportation::prereglage(cle());
    m_description->setText(p.description);
    // tailles : celle du montage (sauf en vertical), puis 4K, 1440p, 1080p, 720p
    const int avant = m_taille->currentData().toInt();
    m_taille->blockSignals(true);
    m_taille->clear();
    for (int cote : exportation::tailles()) {
        if (cote == 0 && p.vertical)
            continue;
        const QSize s = exportation::tailleExport(m_tailleMontage, m_rapport, cote, p.vertical);
        const QString nom = cote == 0      ? tr("Comme le montage")
                            : cote == 2160 ? QStringLiteral("4K")
                                           : QStringLiteral("%1p").arg(cote);
        m_taille->addItem(QStringLiteral("%1 · %2 × %3").arg(nom).arg(s.width()).arg(s.height()), cote);
    }
    int i = m_taille->findData(avant);
    if (i < 0)
        i = m_taille->findData(1080);
    m_taille->setCurrentIndex(std::max(0, i));
    m_taille->blockSignals(false);
    majResume();
}

void DialogueExport::majResume()
{
    const bool nvidia = exportation::nvencDisponible();
    const auto p = exportation::prereglage(cle());
    const bool parCarte = nvidia && p.nvidia.join(' ').contains(QLatin1String("_nvenc"));
    const QString calcul = parCarte ? tr("par la carte graphique NVIDIA (rapide)") : tr("par le processeur");
    m_resume->setText(tr("Fichier : %1\nCalcul : %2.")
                          .arg(QDir::toNativeSeparators(fichier()), calcul));
}

void DialogueExport::accept()
{
    if (m_nom->text().trimmed().isEmpty()) {
        m_nom->setFocus();
        return;
    }
    const QString dossier = QFileInfo(fichier()).absolutePath();
    if (!QDir().mkpath(dossier)) {
        QMessageBox::warning(this, windowTitle(), tr("Impossible de créer le dossier :\n%1")
                                                      .arg(QDir::toNativeSeparators(dossier)));
        return;
    }
    if (QFileInfo::exists(fichier())
        && QMessageBox::question(this, windowTitle(),
                                 tr("Le fichier existe déjà :\n%1\n\nLe remplacer ?")
                                     .arg(QDir::toNativeSeparators(fichier())))
               != QMessageBox::Yes)
        return;
    QSettings reglages;
    reglages.setValue("export/prereglage", cle());
    reglages.setValue("export/taille", m_taille->currentData());
    dossiers::regler(dossiers::Genre::Exportations, dossier);
    QDialog::accept();
}
