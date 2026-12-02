#include "dialogue_traduction.h"

#include "moteur.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

DialogueTraduction::DialogueTraduction(Moteur *moteur, QWidget *parent)
    : QDialog(parent)
    , m_moteur(moteur)
    , m_traduction(new Traduction(this))
    , m_originaux(moteur->sousTitres())
{
    setWindowTitle(tr("Traduire les sous-titres"));
    setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 46);
    auto *v = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("Les %n sous-titre(s) du montage sont traduits et posés sur une nouvelle piste, aux mêmes "
                                "temps et dans le même style. Chacun se corrige ensuite comme un titre (double-clic).",
                                nullptr, int(m_originaux.size())),
                             this);
    intro->setWordWrap(true);
    v->addWidget(intro);
    auto *f = new QFormLayout;
    m_source = new QComboBox(this);
    for (const soustitres::Langue &l : traduction::sources())
        m_source->addItem(l.nom, l.code);
    QSettings r;
    const QString parlee = r.value("ia/langue_parlee", "auto").toString();
    const int i = m_source->findData(parlee == QLatin1String("auto") ? QStringLiteral("fr") : parlee);
    m_source->setCurrentIndex(std::max(0, i));
    f->addRow(tr("Langue des sous-titres"), m_source);
    m_cible = new QComboBox(this);
    f->addRow(tr("Traduire en"), m_cible);
    m_cacher = new QCheckBox(tr("Cacher les sous-titres d'origine (leur piste reste dans le montage)"), this);
    m_cacher->setChecked(r.value("ia/traduction_cacher", true).toBool());
    f->addRow(QString(), m_cacher);
    v->addLayout(f);
    m_modele = new QLabel(this);
    m_modele->setWordWrap(true);
    m_modele->setObjectName("discret");
    v->addWidget(m_modele);
    m_barre = new QProgressBar(this);
    m_barre->setRange(0, 100);
    m_barre->hide();
    v->addWidget(m_barre);
    auto *boutons = new QDialogButtonBox(this);
    m_traduire = boutons->addButton(tr("Traduire"), QDialogButtonBox::AcceptRole);
    QPushButton *fermer = boutons->addButton(QDialogButtonBox::Close);
    m_traduire->setDefault(true);
    v->addWidget(boutons);

    connect(m_source, &QComboBox::currentIndexChanged, this, &DialogueTraduction::majCibles);
    connect(m_cible, &QComboBox::currentIndexChanged, this, &DialogueTraduction::majModele);
    connect(m_traduire, &QPushButton::clicked, this, &DialogueTraduction::traduire);
    connect(fermer, &QPushButton::clicked, this, &DialogueTraduction::reject);
    connect(m_traduction, &Traduction::progression, m_barre, &QProgressBar::setValue);
    connect(m_traduction, &Traduction::fini, this, &DialogueTraduction::finir);
    connect(m_traduction, &Traduction::echec, this, [this](const QString &e) {
        m_barre->hide();
        m_traduire->setEnabled(true);
        QMessageBox::warning(this, windowTitle(), e);
    });
    majCibles();
}

void DialogueTraduction::majCibles()
{
    const QString avant = m_cible->currentData().toString();
    const QString voulu = avant.isEmpty() ? QSettings().value("ia/langue_traduction", "en").toString() : avant;
    QSignalBlocker b(m_cible);
    m_cible->clear();
    for (const soustitres::Langue &l : traduction::cibles(m_source->currentData().toString()))
        m_cible->addItem(l.nom, l.code);
    m_cible->setCurrentIndex(std::max(0, m_cible->findData(voulu)));
    majModele();
}

void DialogueTraduction::majModele()
{
    const auto ch = traduction::chemin(m_source->currentData().toString(), m_cible->currentData().toString());
    const auto fichiers = traduction::modeles(ch);
    qint64 manque = 0;
    for (const auto &m : fichiers)
        if (!modelesia::installe(m))
            manque += m.taille;
    QString t = ch.size() > 1 ? tr("Traduction en deux temps, par l'anglais. ") : QString();
    if (manque > 0)
        t += tr("Modèle Opus-MT de l'université d'Helsinki (%1, licence %2) à télécharger une seule fois depuis Hugging "
                "Face. Ensuite, tout se fait sur cet ordinateur.")
                 .arg(QLocale().formattedDataSize(manque, 0), traduction::licences(ch));
    else
        t += tr("Modèle Opus-MT de l'université d'Helsinki (licence %1) installé : la traduction se fait sur cet "
                "ordinateur, rien n'est envoyé sur Internet.")
                 .arg(traduction::licences(ch));
    m_modele->setText(ch.isEmpty() ? tr("Pas de traduction possible entre ces deux langues.") : t);
    m_traduire->setEnabled(!ch.isEmpty() && !m_originaux.isEmpty() && !m_traduction->enCours());
}

void DialogueTraduction::traduire()
{
    const auto ch = traduction::chemin(m_source->currentData().toString(), m_cible->currentData().toString());
    if (ch.isEmpty() || m_originaux.isEmpty())
        return;
    QSettings r;
    r.setValue("ia/langue_traduction", m_cible->currentData());
    r.setValue("ia/traduction_cacher", m_cacher->isChecked());
    const auto fichiers = traduction::modeles(ch);
    if (!modelesia::installes(fichiers) && (!telecharger || !telecharger(fichiers))) {
        majModele();
        return;
    }
    majModele();
    QStringList textes;
    for (const SousTitre &s : m_originaux)
        textes << s.texte;
    if (!m_traduction->demarrer(textes, ch))
        return;
    m_traduire->setEnabled(false);
    m_barre->setValue(0);
    m_barre->show();
}

void DialogueTraduction::finir(const QStringList &traduits)
{
    m_barre->hide();
    QVector<SousTitre> st;
    for (int i = 0; i < m_originaux.size() && i < traduits.size(); ++i)
        if (!traduits[i].trimmed().isEmpty())
            st << SousTitre{m_originaux[i].debut, m_originaux[i].fin, traduction::commeOriginal(traduits[i], m_originaux[i].texte)};
    const QVector<int> anciennes = m_moteur->pistesSousTitres();
    const int piste = m_moteur->ajouterSousTitres(st, m_moteur->styleSousTitres());
    if (piste && m_cacher->isChecked())
        for (int p : anciennes)
            m_moteur->reglerPiste(p, true, m_moteur->piste(p).muette);
    m_poses = piste ? int(st.size()) : 0;
    accept();
}

void DialogueTraduction::reject()
{
    m_traduction->annuler();
    QDialog::reject();
}
