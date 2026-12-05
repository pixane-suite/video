#include "dialogue_sous_titres.h"

#include "bouton_couleur.h"
#include "moteur.h"
#include "titres.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace {
QLabel *section(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("titre_section");
    return l;
}
} // namespace

DialogueSousTitres::DialogueSousTitres(Moteur *moteur, QWidget *parent)
    : QDialog(parent)
    , m_moteur(moteur)
    , m_telechargement(new TelechargementModele(modelesia::whisper(), this))
    , m_transcription(new Transcription(this))
{
    setWindowTitle(tr("Sous-titres automatiques"));
    setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 52);
    auto *v = new QVBoxLayout(this);

    auto *intro = new QLabel(tr("La parole du montage (toutes les pistes audio non coupées) est écoutée et écrite en "
                                "sous-titres, sur une nouvelle piste vidéo au-dessus des autres. Chaque sous-titre se "
                                "corrige comme un titre (double-clic)."),
                             this);
    intro->setWordWrap(true);
    v->addWidget(intro);

    // --- modèle
    v->addSpacing(fontMetrics().lineSpacing() / 2);
    v->addWidget(section(tr("MODÈLE DE RECONNAISSANCE"), this));
    m_etatModele = new QLabel(this);
    m_etatModele->setWordWrap(true);
    m_etatModele->setTextFormat(Qt::PlainText);
    v->addWidget(m_etatModele);
    auto *h = new QHBoxLayout;
    m_telecharger = new QPushButton(this);
    h->addWidget(m_telecharger);
    h->addStretch();
    v->addLayout(h);

    // --- réglages
    v->addSpacing(fontMetrics().lineSpacing() / 2);
    v->addWidget(section(tr("RÉGLAGES"), this));
    auto *f = new QFormLayout;
    m_langue = new QComboBox(this);
    for (const auto &l : soustitres::langues())
        m_langue->addItem(l.nom, l.code);
    QSettings reglages;
    m_langue->setCurrentIndex(std::max(0, m_langue->findData(reglages.value("ia/langue_parlee", "auto"))));
    f->addRow(tr("Langue parlée"), m_langue);
    m_longueur = new QComboBox(this);
    m_longueur->addItem(tr("Deux lignes au plus (conseillé)"), 84);
    m_longueur->addItem(tr("Une ligne courte (réseaux sociaux)"), 32);
    m_longueur->addItem(tr("Phrases entières"), 0);
    m_longueur->setCurrentIndex(std::max(0, m_longueur->findData(reglages.value("ia/longueur_sous_titres", 84))));
    f->addRow(tr("Longueur"), m_longueur);
    m_karaoke = new QCheckBox(tr("Karaoké : colorer chaque mot au moment où il est dit (chanson)"), this);
    m_karaoke->setToolTip(tr("Les mots se colorent l'un après l'autre en suivant la voix ; à changer ensuite pour "
                             "chaque sous-titre dans PROPRIÉTÉS"));
    m_karaoke->setChecked(reglages.value("ia/karaoke", false).toBool());
    f->addRow(QString(), m_karaoke);
    const Titre base = titres::parDefaut(QStringLiteral("legende"));
    m_couleurTexte = new BoutonCouleur(reglages.value("ia/couleur_texte", base.couleur).value<QColor>(), this);
    m_couleurChantee = new BoutonCouleur(reglages.value("ia/couleur_chantee", base.couleurChantee).value<QColor>(), this);
    m_couleurChantee->setEnabled(m_karaoke->isChecked());
    connect(m_karaoke, &QCheckBox::toggled, m_couleurChantee, &QWidget::setEnabled);
    f->addRow(tr("Couleur du texte"), m_couleurTexte);
    f->addRow(tr("Couleur des mots dits (karaoké)"), m_couleurChantee);
    v->addLayout(f);

    // --- avancement
    m_etape = new QLabel(this);
    m_barre = new QProgressBar(this);
    m_barre->setRange(0, 100);
    m_materiel = new QLabel(this);
    m_materiel->setObjectName("discret");
    v->addSpacing(fontMetrics().lineSpacing() / 2);
    v->addWidget(m_etape);
    v->addWidget(m_barre);
    v->addWidget(m_materiel);
    m_etape->hide();
    m_barre->hide();
    m_materiel->hide();

    auto *boutons = new QDialogButtonBox(this);
    m_creer = boutons->addButton(tr("Créer les sous-titres"), QDialogButtonBox::AcceptRole);
    m_fermer = boutons->addButton(QDialogButtonBox::Close);
    m_creer->setDefault(true);
    v->addWidget(boutons);

    connect(m_creer, &QPushButton::clicked, this, &DialogueSousTitres::creer);
    connect(m_fermer, &QPushButton::clicked, this, &DialogueSousTitres::reject);
    connect(m_telecharger, &QPushButton::clicked, this, [this] {
        if (m_telechargement->enCours()) {
            m_telechargement->annuler();
            return;
        }
        m_telechargement->demarrer();
        majModele();
    });
    connect(m_telechargement, &TelechargementModele::progression, this, [this](qint64 recu, qint64 total) {
        const QLocale l;
        m_etatModele->setText(tr("Téléchargement : %1 sur %2")
                                  .arg(l.formattedDataSize(recu, 0), l.formattedDataSize(total, 0)));
    });
    connect(m_telechargement, &TelechargementModele::fini, this, [this](bool reussi, const QString &erreur) {
        majModele();
        if (!reussi && !erreur.isEmpty())
            QMessageBox::warning(this, windowTitle(), tr("Le téléchargement a échoué :") + QStringLiteral("\n") + erreur);
    });
    connect(m_transcription, &Transcription::etape, this, [this](const QString &t) { m_etape->setText(t); });
    connect(m_transcription, &Transcription::progression, m_barre, &QProgressBar::setValue);
    connect(m_transcription, &Transcription::materiel, this, [this](const QString &nom) {
        if (m_materiel->text().isEmpty()) { // la première carte trouvée est celle utilisée
            m_materiel->setText(tr("Calcul par : %1").arg(nom));
            m_materiel->show();
        }
    });
    connect(m_transcription, &Transcription::fini, this, &DialogueSousTitres::finir);
    connect(m_transcription, &Transcription::echec, this, [this](const QString &erreur) {
        occupe(false);
        QMessageBox::warning(this, windowTitle(), erreur);
    });
    majModele();
}

void DialogueSousTitres::majModele()
{
    const QLocale l;
    if (m_telechargement->enCours()) {
        m_telecharger->setText(tr("Arrêter le téléchargement"));
        m_telecharger->show();
    } else if (soustitres::modeleInstalle()) {
        m_etatModele->setText(tr("Whisper large-v3-turbo (OpenAI, licence MIT) est installé. Le calcul se fait sur "
                                 "cet ordinateur : rien n'est envoyé sur Internet."));
        m_telecharger->hide();
    } else {
        m_etatModele->setText(tr("Le modèle Whisper large-v3-turbo (%1, licence MIT) doit être téléchargé une seule "
                                 "fois, depuis Hugging Face. Ensuite, tout se fait sur cet ordinateur.")
                                  .arg(l.formattedDataSize(soustitres::tailleModele(), 0)));
        m_telecharger->setText(tr("Télécharger le modèle"));
        m_telecharger->show();
    }
    m_creer->setEnabled(soustitres::modeleInstalle() && !m_telechargement->enCours() && !m_transcription->enCours());
}

void DialogueSousTitres::occupe(bool oui)
{
    m_langue->setEnabled(!oui);
    m_longueur->setEnabled(!oui);
    m_etape->setVisible(oui);
    m_barre->setVisible(oui);
    if (!oui)
        m_materiel->hide();
    m_fermer->setText(oui ? tr("Arrêter") : tr("Fermer"));
    majModele();
    m_creer->setEnabled(!oui && soustitres::modeleInstalle());
}

void DialogueSousTitres::creer()
{
    if (m_moteur->duree() <= 0) {
        QMessageBox::information(this, windowTitle(), tr("Le montage est vide."));
        return;
    }
    QSettings reglages;
    reglages.setValue("ia/langue_parlee", m_langue->currentData());
    reglages.setValue("ia/longueur_sous_titres", m_longueur->currentData());
    reglages.setValue("ia/karaoke", m_karaoke->isChecked());
    reglages.setValue("ia/couleur_texte", m_couleurTexte->couleur());
    reglages.setValue("ia/couleur_chantee", m_couleurChantee->couleur());
    m_materiel->clear();
    m_barre->setValue(0);
    m_moteur->pause();
    if (m_transcription->demarrer(*m_moteur, m_langue->currentData().toString(), m_longueur->currentData().toInt()))
        occupe(true);
}

void DialogueSousTitres::finir(const QVector<SousTitre> &st, const QString &langue)
{
    occupe(false);
    if (st.isEmpty()) {
        QMessageBox::information(this, windowTitle(), tr("Aucune parole n'a été reconnue dans le montage."));
        return;
    }
    m_langueTrouvee = langue;
    Titre style = titres::parDefaut(QStringLiteral("legende"));
    style.karaoke = m_karaoke->isChecked();
    style.couleur = m_couleurTexte->couleur();
    style.couleurChantee = m_couleurChantee->couleur();
    m_moteur->ajouterSousTitres(st, style);
    m_poses = int(st.size());
    accept();
}

void DialogueSousTitres::reject()
{
    if (m_transcription->enCours()) {
        m_transcription->annuler();
        occupe(false);
        return;
    }
    m_telechargement->annuler();
    QDialog::reject();
}
