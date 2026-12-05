#include "cadrage.h"

#include "moteur.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>

#include <cmath>

namespace cadrage {

QVector<Choix> choix()
{
    return {{QString(), QObject::tr("Ajuster à l'image"),
             QObject::tr("Toute l'image est visible ; bandes vides si les proportions sont différentes.")},
            {QStringLiteral("remplir"), QObject::tr("Remplir l'image"),
             QObject::tr("Pas de bandes, mais les bords qui dépassent sont coupés.")},
            {QStringLiteral("origine"), QObject::tr("Taille d'origine"),
             QObject::tr("Un pixel du fichier = un pixel du montage : ni agrandie, ni rétrécie.")}};
}

QString reglage()
{
    const QString r = QSettings().value("montage/cadrage", "demander").toString();
    return QStringList{"demander", "ajuster", "remplir", "origine"}.contains(r) ? r : QStringLiteral("demander");
}

void setReglage(const QString &r)
{
    QSettings().setValue("montage/cadrage", r);
}

bool pour(Moteur &m, const QString &chemin, QWidget *parent, QString &cle, QString *deja)
{
    cle.clear();
    if (!m.tailleDifferente(chemin))
        return true;
    if (deja && !deja->isNull()) {
        cle = *deja;
        return true;
    }
    const QString r = reglage();
    if (r != QLatin1String("demander")) {
        cle = r == QLatin1String("ajuster") ? QString() : r;
        return true;
    }
    m.pause();
    DialogueCadrage d(m, chemin, parent);
    if (d.exec() != QDialog::Accepted)
        return false;
    cle = d.cle();
    if (d.nePlusDemander())
        setReglage(cle.isEmpty() ? QStringLiteral("ajuster") : cle);
    if (deja)
        *deja = cle.isEmpty() ? QStringLiteral("") : cle; // vide mais pas nul : déjà répondu
    return true;
}

} // namespace cadrage

DialogueCadrage::DialogueCadrage(Moteur &m, const QString &chemin, QWidget *parent, int nombre)
    : QDialog(parent)
{
    setWindowTitle(tr("Taille différente du montage"));
    const QSizeF media = m.tailleAffichee(chemin);
    const QSizeF cadre(m.tailleImage().height() * m.rapportAffichage(), m.tailleImage().height());
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(18, 18, 18, 14);
    v->setSpacing(8);
    auto *titre = new QLabel(tr("Fichier : %1 × %2 · montage : %3 × %4")
                                 .arg(std::lround(media.width()))
                                 .arg(std::lround(media.height()))
                                 .arg(std::lround(cadre.width()))
                                 .arg(std::lround(cadre.height())),
                             this);
    auto *nom = new QLabel(nombre > 0 ? QStringLiteral("<b>%1</b>")
                                            .arg(tr("Nouvelle taille du montage : %n clip(s) n'ont plus la même taille. "
                                                    "Comment les placer ?", nullptr, nombre)
                                                     .toHtmlEscaped())
                                      : QStringLiteral("<b>%1</b>").arg(QFileInfo(chemin).fileName().toHtmlEscaped()),
                           this);
    nom->setWordWrap(true);
    v->addWidget(nom);
    v->addWidget(titre);
    v->addSpacing(6);

    // agrandissement réel (pixels du fichier -> pixels du montage) de chaque choix
    const double ajuste =
        media.isEmpty() ? 1 : std::min(cadre.width() / media.width(), cadre.height() / media.height());
    const bool memesProportions = std::abs(m.facteurCadrage(QStringLiteral("remplir"), chemin) - 1) < 0.01;
    m_groupe = new QButtonGroup(this);
    for (const auto &c : cadrage::choix()) {
        if (c.cle == QLatin1String("remplir") && memesProportions)
            continue; // même résultat qu'ajuster
        const double echelle = ajuste * m.facteurCadrage(c.cle, chemin);
        auto *b = new QRadioButton(c.nom, this);
        b->setChecked(m_cles.isEmpty());
        m_groupe->addButton(b, int(m_cles.size()));
        m_cles << c.cle;
        v->addWidget(b);
        QString texte = c.explication;
        if (c.cle.isEmpty() && memesProportions)
            texte = tr("L'image remplit exactement le montage.");
        const QString pc = QLocale().toString(echelle * 100, 'f', 0);
        if (c.cle == QLatin1String("origine"))
            texte += QLatin1Char(' ') + (ajuste < 1 ? tr("Les bords dépassent et ne se voient pas.")
                                                    : tr("Elle ne remplit pas le montage."));
        else if (echelle > 1.01)
            texte += QLatin1Char(' ') + tr("Agrandie à %1 % : un peu moins nette.").arg(pc);
        else if (echelle < 0.99)
            texte += QLatin1Char(' ') + tr("Rétrécie à %1 %.").arg(pc);
        auto *n = new QLabel(texte, this);
        n->setObjectName("discret");
        n->setWordWrap(true);
        n->setIndent(26);
        v->addWidget(n);
    }
    auto *note = new QLabel(tr("Le fichier n'est jamais modifié et le zoom repart toujours de l'image d'origine. Ce choix "
                               "se change à tout moment : clic droit sur le clip > Taille dans le montage."),
                            this);
    note->setObjectName("discret");
    note->setWordWrap(true);
    v->addSpacing(6);
    v->addWidget(note);
    m_plus = new QCheckBox(tr("Ne plus demander (réglable dans les Préférences, onglet Montage)"), this);
    v->addWidget(m_plus);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *ok = boutons->button(QDialogButtonBox::Ok);
    ok->setText(nombre > 0 ? tr("Appliquer") : tr("Poser le clip"));
    if (nombre > 0)
        m_plus->hide(); // ce n'est pas la question posée à chaque clip
    QFont gras = ok->font(); // le bouton principal est en gras (feuille de style) : lui laisser la place
    gras.setWeight(QFont::DemiBold);
    ok->setMinimumWidth(QFontMetrics(gras).horizontalAdvance(ok->text()) + 40);
    boutons->button(QDialogButtonBox::Cancel)->setText(nombre > 0 ? tr("Ne rien changer") : tr("Annuler"));
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(boutons);
    setMinimumWidth(fontMetrics().horizontalAdvance(QLatin1Char('M')) * 45);
}

QString DialogueCadrage::cle() const
{
    return m_cles.value(m_groupe->checkedId());
}

bool DialogueCadrage::nePlusDemander() const
{
    return m_plus->isChecked();
}
