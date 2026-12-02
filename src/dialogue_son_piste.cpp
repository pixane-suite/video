#include "dialogue_son_piste.h"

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
    setWindowTitle(tr("Égaliseur et compresseur — piste %1").arg(moteur->piste(piste).nom));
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
    auto *note = new QLabel(tr("Les changements s'entendent tout de suite pendant la lecture ; ils s'appliquent à tous "
                               "les clips de la piste."),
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
    m_moteur->reglerSonPiste(m_piste, s);
}

void DialogueSonPiste::reject()
{
    m_moteur->reglerSonPiste(m_piste, m_avant);
    QDialog::reject();
}
