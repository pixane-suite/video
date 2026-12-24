#include "dialogue_hdr.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

DialogueHdr::DialogueHdr(int actuel, int choisis, int tous, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Convertir en HDR"));
    auto *v = new QVBoxLayout(this);
    auto texte = [&](const QString &t) {
        auto *l = new QLabel(t, this);
        l->setWordWrap(true);
        l->setMinimumWidth(fontMetrics().averageCharWidth() * 70);
        v->addWidget(l);
    };
    texte(tr("Les reflets, les lampes et le ciel deviennent plus lumineux sur un écran ou une télé HDR. Les ombres, les tons "
             "moyens et les couleurs ne changent pas."));
    auto *f = new QFormLayout;
    m_intensite = new QComboBox(this);
    m_intensite->addItem(tr("Douce (jusqu'à 400 nits)"), 400);
    m_intensite->addItem(tr("Normale (jusqu'à 600 nits)"), 600);
    m_intensite->addItem(tr("Forte (jusqu'à 1000 nits)"), 1000);
    m_intensite->setToolTip(tr("Lumière des petits points les plus clairs ; un blanc normal vaut 203 nits.\n"
                               "Une grande surface claire est moins poussée, pour ne pas éblouir."));
    m_intensite->setCurrentIndex(std::max(0, m_intensite->findData(actuel > 0 ? actuel : 600)));
    f->addRow(tr("Intensité"), m_intensite);
    v->addLayout(f);
    m_tous = new QCheckBox(tr("Toutes les vidéos et photos normales du montage (%1)").arg(tous), this);
    m_tous->setVisible(tous > choisis);
    v->addWidget(m_tous);
    texte(tr("Ce n'est pas du vrai HDR filmé : les détails perdus dans un blanc brûlé ne reviennent pas. L'aperçu ne change "
             "pas ; le résultat se voit dans le fichier exporté en HDR10, sur un écran HDR."));
    auto *b = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    auto *oui = b->addButton(tr("Convertir"), QDialogButtonBox::AcceptRole);
    oui->setDefault(true);
    connect(oui, &QPushButton::clicked, this, [this] {
        m_nits = m_intensite->currentData().toInt();
        accept();
    });
    if (actuel > 0)
        connect(b->addButton(tr("Remettre en normal"), QDialogButtonBox::ResetRole), &QPushButton::clicked, this, [this] {
            m_nits = 0;
            accept();
        });
    connect(b, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(b);
}

bool DialogueHdr::tous() const { return m_tous->isChecked(); }
