#include "dialogue_montage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <numeric>

namespace {

struct Cadence {
    int num, den;
    const char *nom;
};

const Cadence CADENCES[] = {{24000, 1001, "23,976"}, {24, 1, "24"},          {25, 1, "25"},   {30000, 1001, "29,97"},
                            {30, 1, "30"},           {48, 1, "48"},          {50, 1, "50"},   {60000, 1001, "59,94"},
                            {60, 1, "60"},           {120, 1, "120"}};

QString nomCadence(int num, int den)
{
    for (const Cadence &c : CADENCES)
        if (int64_t(c.num) * den == int64_t(num) * c.den)
            return QString::fromLatin1(c.nom);
    return QString::number(double(num) / std::max(1, den), 'g', 5);
}

} // namespace

DialogueMontage::DialogueMontage(QSize taille, int ipsNum, int ipsDen, bool automatique, bool vide, QWidget *parent)
    : QDialog(parent), m_vide(vide)
{
    setWindowTitle(tr("Réglages du montage"));
    const QFontMetrics fm(font());

    // --- à gauche : les préréglages, par famille
    m_arbre = new QTreeWidget(this);
    m_arbre->setHeaderHidden(true);
    m_arbre->setMinimumWidth(fm.horizontalAdvance(QLatin1Char('m')) * 30);
    struct Famille {
        QString nom;
        int l, h;
        QVector<int> cadences; // indices dans CADENCES
    };
    const QVector<Famille> familles = {
        {tr("HD 1080p (1920 × 1080)"), 1920, 1080, {0, 1, 2, 3, 4, 6, 7, 8}},
        {tr("UHD 4K (3840 × 2160)"), 3840, 2160, {0, 1, 2, 3, 4, 6, 7, 8}},
        {tr("4K cinéma DCI (4096 × 2160)"), 4096, 2160, {0, 1, 2, 3, 4}},
        {tr("2K QHD (2560 × 1440)"), 2560, 1440, {2, 3, 4, 6, 7, 8}},
        {tr("HD 720p (1280 × 720)"), 1280, 720, {2, 3, 4, 6, 7, 8}},
        {tr("Vertical 9:16 (1080 × 1920) : TikTok, Reels, Shorts"), 1080, 1920, {2, 3, 4, 6, 8}},
        {tr("Carré 1:1 (1080 × 1080)"), 1080, 1080, {2, 3, 4, 8}},
        {tr("Portrait 4:5 (1080 × 1350) : Instagram, Facebook"), 1080, 1350, {2, 3, 4, 8}},
        {tr("Vertical 4K (2160 × 3840)"), 2160, 3840, {2, 3, 4, 6, 8}},
    };
    auto *autoItem = new QTreeWidgetItem(m_arbre, {tr("Automatique : comme le premier clip")});
    autoItem->setData(0, Qt::UserRole, QStringLiteral("auto"));
    for (const Famille &f : familles) {
        auto *groupe = new QTreeWidgetItem(m_arbre, {f.nom});
        groupe->setFlags(Qt::ItemIsEnabled);
        for (int i : f.cadences) {
            const Cadence &c = CADENCES[i];
            auto *it = new QTreeWidgetItem(groupe, {tr("%1 × %2, %3 i/s").arg(f.l).arg(f.h).arg(QString::fromLatin1(c.nom))});
            it->setData(0, Qt::UserRole, QVariantList{f.l, f.h, c.num, c.den});
        }
    }

    // --- à droite : description et réglages
    m_description = new QLabel(this);
    m_description->setWordWrap(true);
    m_description->setTextFormat(Qt::PlainText);
    m_description->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_description->setMinimumHeight(fm.height() * 5);
    m_auto = new QCheckBox(tr("Automatique : le premier clip vidéo posé décide de la taille et de la cadence"), this);
    m_largeur = new QSpinBox(this);
    m_hauteur = new QSpinBox(this);
    for (QSpinBox *s : {m_largeur, m_hauteur}) {
        s->setRange(16, 16384);
        s->setSingleStep(2);
        s->setSuffix(tr(" px"));
    }
    m_ips = new QComboBox(this);
    for (const Cadence &c : CADENCES)
        m_ips->addItem(tr("%1 images par seconde").arg(QString::fromLatin1(c.nom)), QVariantList{c.num, c.den});
    if (m_ips->findText(nomCadence(ipsNum, ipsDen), Qt::MatchStartsWith) < 0) // cadence d'un clip, hors liste
        m_ips->addItem(tr("%1 images par seconde").arg(nomCadence(ipsNum, ipsDen)), QVariantList{ipsNum, ipsDen});
    auto *taille2 = new QHBoxLayout;
    taille2->addWidget(m_largeur, 1);
    taille2->addWidget(new QLabel(QStringLiteral("×"), this));
    taille2->addWidget(m_hauteur, 1);
    auto *forme = new QFormLayout;
    forme->addRow(tr("Taille de l'image"), taille2);
    forme->addRow(tr("Cadence"), m_ips);
    auto *note = new QLabel(vide ? tr("Le son du montage est en 48 kHz stéréo ; l'exportation peut en choisir un autre.")
                                 : tr("La cadence ne peut changer que sur un montage vide (les positions et les durées "
                                      "sont comptées en images). La taille peut changer : chaque clip s'adapte à la "
                                      "nouvelle image."),
                            this);
    note->setWordWrap(true);
    note->setObjectName("discret");

    auto *droite = new QVBoxLayout;
    droite->addWidget(m_description);
    droite->addWidget(m_auto);
    droite->addLayout(forme);
    droite->addWidget(note);
    droite->addStretch(1);
    auto *haut = new QHBoxLayout;
    haut->addWidget(m_arbre, 1);
    haut->addSpacing(12);
    haut->addLayout(droite, 1);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto *v = new QVBoxLayout(this);
    v->addLayout(haut, 1);
    v->addWidget(boutons);
    resize(fm.horizontalAdvance(QLatin1Char('m')) * 78, fm.height() * 26);

    // valeurs actuelles
    m_largeur->setValue(taille.width());
    m_hauteur->setValue(taille.height());
    for (int i = 0; i < m_ips->count(); ++i) {
        const QVariantList c = m_ips->itemData(i).toList();
        if (int64_t(c[0].toInt()) * ipsDen == int64_t(ipsNum) * c[1].toInt())
            m_ips->setCurrentIndex(i);
    }
    m_auto->setChecked(automatique && vide);
    m_auto->setEnabled(vide);
    m_ips->setEnabled(vide);
    // le préréglage qui correspond, s'il y en a un
    for (QTreeWidgetItemIterator it(m_arbre); *it; ++it) {
        const QVariant d = (*it)->data(0, Qt::UserRole);
        const QVariantList l = d.toList();
        if ((d.toString() == QLatin1String("auto") && m_auto->isChecked())
            || (!m_auto->isChecked() && l.size() == 4 && l[0].toInt() == taille.width() && l[1].toInt() == taille.height()
                && int64_t(l[2].toInt()) * ipsDen == int64_t(ipsNum) * l[3].toInt())) {
            m_arbre->setCurrentItem(*it);
            (*it)->setSelected(true);
            if ((*it)->parent())
                (*it)->parent()->setExpanded(true);
        }
    }

    connect(m_arbre, &QTreeWidget::itemSelectionChanged, this, &DialogueMontage::choisi);
    connect(m_auto, &QCheckBox::toggled, this, [this] {
        majEtat();
        majTexte();
    });
    auto touche = [this] { // réglé à la main : plus de préréglage choisi
        if (m_remplir)
            return;
        const QSignalBlocker b(m_arbre);
        m_arbre->clearSelection();
        majTexte();
    };
    connect(m_largeur, &QSpinBox::valueChanged, this, touche);
    connect(m_hauteur, &QSpinBox::valueChanged, this, touche);
    connect(m_ips, &QComboBox::currentIndexChanged, this, touche);
    majEtat();
    majTexte();
}

void DialogueMontage::choisi()
{
    const QList<QTreeWidgetItem *> choix = m_arbre->selectedItems();
    if (choix.isEmpty())
        return;
    const QTreeWidgetItem *it = choix.first();
    const QVariant d = it->data(0, Qt::UserRole);
    if (d.toString() == QLatin1String("auto")) {
        if (m_vide)
            m_auto->setChecked(true);
        return;
    }
    const QVariantList l = d.toList();
    if (l.size() != 4)
        return;
    m_remplir = true;
    m_auto->setChecked(false);
    m_largeur->setValue(l[0].toInt());
    m_hauteur->setValue(l[1].toInt());
    if (m_vide)
        for (int i = 0; i < m_ips->count(); ++i) {
            const QVariantList c = m_ips->itemData(i).toList();
            if (c[0].toInt() == l[2].toInt() && c[1].toInt() == l[3].toInt())
                m_ips->setCurrentIndex(i);
        }
    m_remplir = false;
    majTexte();
}

void DialogueMontage::majEtat()
{
    const bool a = m_auto->isChecked();
    m_largeur->setEnabled(!a);
    m_hauteur->setEnabled(!a);
    m_ips->setEnabled(!a && m_vide);
}

void DialogueMontage::majTexte()
{
    if (m_auto->isChecked()) {
        m_description->setText(tr("Automatique : le premier clip vidéo posé sur la ligne de temps décide de la taille de "
                                  "l'image et de la cadence du montage. Pratique pour garder exactement le format de "
                                  "vos vidéos."));
        return;
    }
    const int l = m_largeur->value(), h = m_hauteur->value();
    const int d = std::gcd(l, h);
    const QVariantList c = m_ips->currentData().toList();
    QString genre = l > h ? tr("paysage") : l < h ? tr("vertical") : tr("carré");
    m_description->setText(tr("Image : %1 × %2 pixels (%3, proportions %4:%5)\nCadence : %6 images par seconde\n"
                              "Pixels carrés, balayage progressif\nSon : 48 kHz stéréo")
                               .arg(l)
                               .arg(h)
                               .arg(genre)
                               .arg(l / d)
                               .arg(h / d)
                               .arg(c.size() == 2 ? nomCadence(c[0].toInt(), c[1].toInt()) : QString()));
}

QSize DialogueMontage::taille() const { return QSize(m_largeur->value() / 2 * 2, m_hauteur->value() / 2 * 2); }
int DialogueMontage::ipsNum() const { return m_ips->currentData().toList().value(0).toInt(); }
int DialogueMontage::ipsDen() const { return std::max(1, m_ips->currentData().toList().value(1).toInt()); }
bool DialogueMontage::automatique() const { return m_auto->isChecked(); }
