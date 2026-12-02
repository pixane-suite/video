#include "recherche_parole.h"

#include "dossiers.h"
#include "moteur.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>


namespace {

QString temps(int image, double ips)
{
    const int s = ips > 0 ? int(image / ips) : 0;
    return s >= 3600 ? QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'))
                     : QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

DialogueRecherche::DialogueRecherche(Moteur *moteur, QWidget *parent)
    : QDialog(parent)
    , m_moteur(moteur)
    , m_telechargement(new TelechargementModele(modelesia::whisper(), this))
    , m_transcription(new Transcription(this))
{
    setWindowTitle(tr("Rechercher dans ce qui est dit"));
    setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 46);
    resize(minimumWidth(), fontMetrics().lineSpacing() * 30);
    auto *v = new QVBoxLayout(this);
    m_texte = new QLineEdit(this);
    m_texte->setPlaceholderText(tr("Mot ou phrase à trouver…"));
    m_texte->setClearButtonEnabled(true);
    v->addWidget(m_texte);
    m_source = new QLabel(this);
    m_source->setWordWrap(true);
    m_source->setObjectName("discret");
    v->addWidget(m_source);
    auto *h = new QHBoxLayout;
    m_ecouter = new QPushButton(this);
    h->addWidget(m_ecouter);
    h->addStretch();
    v->addLayout(h);
    m_barre = new QProgressBar(this);
    m_barre->setRange(0, 100);
    m_barre->hide();
    v->addWidget(m_barre);
    m_resultats = new QListWidget(this);
    m_resultats->setWordWrap(true);
    m_resultats->setToolTip(tr("Clic : la tête de lecture va au mot trouvé"));
    v->addWidget(m_resultats, 1);
    m_compte = new QLabel(this);
    v->addWidget(m_compte);
    auto *boutons = new QDialogButtonBox(this);
    m_marquer = boutons->addButton(tr("Poser un marqueur sur chaque résultat"), QDialogButtonBox::ActionRole);
    QPushButton *fermer = boutons->addButton(QDialogButtonBox::Close);
    v->addWidget(boutons);
    for (QPushButton *b : {m_ecouter, m_marquer, fermer}) // Entrée dans le champ : résultat suivant, pas un bouton
        b->setAutoDefault(false);

    // recherche pendant la frappe (un court délai)
    auto *delai = new QTimer(this);
    delai->setSingleShot(true);
    delai->setInterval(200);
    connect(delai, &QTimer::timeout, this, &DialogueRecherche::chercher);
    connect(m_texte, &QLineEdit::textChanged, delai, qOverload<>(&QTimer::start));
    connect(m_texte, &QLineEdit::returnPressed, this, [this] {
        if (m_resultats->count()) // Entrée : résultat suivant
            m_resultats->setCurrentRow((m_resultats->currentRow() + 1) % m_resultats->count());
    });
    connect(m_resultats, &QListWidget::currentRowChanged, this, [this](int i) {
        if (i >= 0 && i < m_trouve.size())
            m_moteur->allerA(m_trouve[i].position);
    });
    connect(m_resultats, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        const int i = m_resultats->row(it);
        if (i >= 0 && i < m_trouve.size())
            m_moteur->allerA(m_trouve[i].position);
    });
    connect(m_marquer, &QPushButton::clicked, this, &DialogueRecherche::marquer);
    connect(fermer, &QPushButton::clicked, this, &DialogueRecherche::reject);
    connect(m_ecouter, &QPushButton::clicked, this, [this] {
        if (m_transcription->enCours()) {
            m_transcription->annuler();
            m_barre->hide();
            majEtat();
        } else if (m_telechargement->enCours()) {
            m_telechargement->annuler();
            majEtat();
        } else if (!soustitres::modeleInstalle()) {
            m_telechargement->demarrer();
            majEtat();
        } else {
            ecouter();
        }
    });
    connect(m_telechargement, &TelechargementModele::progression, this, [this](qint64 recu, qint64 total) {
        const QLocale l;
        m_source->setText(tr("Téléchargement : %1 sur %2").arg(l.formattedDataSize(recu, 0), l.formattedDataSize(total, 0)));
    });
    connect(m_telechargement, &TelechargementModele::fini, this, [this](bool reussi, const QString &erreur) {
        majEtat();
        if (!reussi && !erreur.isEmpty())
            QMessageBox::warning(this, windowTitle(), tr("Le téléchargement a échoué :") + QStringLiteral("\n") + erreur);
    });
    connect(m_transcription, &Transcription::etape, m_source, &QLabel::setText);
    connect(m_transcription, &Transcription::progression, m_barre, &QProgressBar::setValue);
    connect(m_transcription, &Transcription::fini, this, [this](const QVector<SousTitre> &st, const QString &langue) {
        m_barre->hide();
        soustitres::enregistrerParole(soustitres::fichierParole(m_empreinte), st, langue);
        m_passages = st;
        m_entendu = true;
        majEtat();
        chercher();
    });
    connect(m_transcription, &Transcription::echec, this, [this](const QString &erreur) {
        m_barre->hide();
        majEtat();
        QMessageBox::warning(this, windowTitle(), erreur);
    });
}

void DialogueRecherche::preparer()
{
    if (m_transcription->enCours())
        return;
    m_empreinte = soustitres::empreinteMontage(*m_moteur);
    m_entendu = false;
    m_passages.clear();
    if (!m_empreinte.isEmpty() && QFile::exists(soustitres::fichierParole(m_empreinte))) {
        m_passages = soustitres::lireParole(soustitres::fichierParole(m_empreinte));
        m_entendu = true;
    }
    if (!m_entendu)
        m_passages = m_moteur->sousTitres();
    majEtat();
    chercher();
    m_texte->setFocus();
    m_texte->selectAll();
}

void DialogueRecherche::majEtat()
{
    const bool calcul = m_transcription->enCours(), telechargement = m_telechargement->enCours();
    if (calcul)
        m_ecouter->setText(tr("Arrêter"));
    else if (telechargement)
        m_ecouter->setText(tr("Arrêter le téléchargement"));
    else if (!soustitres::modeleInstalle())
        m_ecouter->setText(tr("Télécharger le modèle"));
    else
        m_ecouter->setText(m_entendu ? tr("Écouter à nouveau") : tr("Écouter le montage"));
    m_ecouter->setEnabled(!m_empreinte.isEmpty() || calcul || telechargement);
    if (calcul || telechargement)
        return;
    if (m_empreinte.isEmpty())
        m_source->setText(tr("Le montage est vide."));
    else if (m_entendu)
        m_source->setText(tr("Recherche dans ce qui est dit dans le montage (%n passage(s) entendu(s)).", nullptr, int(m_passages.size())));
    else if (!m_passages.isEmpty())
        m_source->setText(tr("Recherche dans les sous-titres du montage. « Écouter le montage » pour chercher dans la "
                             "parole elle-même (calcul sur cet ordinateur, une seule fois tant que le montage ne change pas)."));
    else if (soustitres::modeleInstalle())
        m_source->setText(tr("Le montage n'a pas encore été écouté : « Écouter le montage » (calcul sur cet ordinateur, "
                             "une seule fois tant que le montage ne change pas)."));
    else
        m_source->setText(tr("Le modèle Whisper large-v3-turbo (%1, licence MIT) doit être téléchargé une seule "
                             "fois, depuis Hugging Face. Ensuite, tout se fait sur cet ordinateur.")
                              .arg(QLocale().formattedDataSize(soustitres::tailleModele(), 0)));
}

void DialogueRecherche::ecouter()
{
    m_empreinte = soustitres::empreinteMontage(*m_moteur);
    if (m_empreinte.isEmpty())
        return;
    const QString langue = QSettings().value("ia/langue_parlee", "auto").toString();
    if (!m_transcription->demarrer(*m_moteur, langue, 84))
        return;
    m_barre->setValue(0);
    m_barre->show();
    majEtat();
}

void DialogueRecherche::chercher()
{
    m_resultats->clear();
    m_trouve = soustitres::chercher(m_passages, m_texte->text());
    const double ips = m_moteur->ips();
    const QString cherche = soustitres::simplifier(m_texte->text());
    for (const soustitres::Trouvaille &t : m_trouve) {
        const SousTitre &s = m_passages[t.index];
        auto *it = new QListWidgetItem(m_resultats);
        it->setText(QStringLiteral("%1   %2").arg(temps(t.position, ips), s.texte.simplified()));
        it->setToolTip(s.texte);
    }
    if (cherche.isEmpty())
        m_compte->clear();
    else
        m_compte->setText(tr("%n résultat(s)", nullptr, int(m_trouve.size())));
    m_marquer->setEnabled(!m_trouve.isEmpty());
}

void DialogueRecherche::marquer()
{
    QVector<Marqueur> l;
    const QString nom = m_texte->text().trimmed();
    for (const soustitres::Trouvaille &t : m_trouve)
        l << Marqueur{t.position, nom, 2};
    const int n = m_moteur->ajouterMarqueurs(l, tr("Marquer les résultats"));
    m_compte->setText(tr("%n marqueur(s) posé(s)", nullptr, n));
}

void DialogueRecherche::reject()
{
    if (m_transcription->enCours())
        m_transcription->annuler();
    m_barre->hide();
    QDialog::reject();
}
