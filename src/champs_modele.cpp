#include "champs_modele.h"

#include "dialogue_bandeau.h"
#include "editeur_titre.h"
#include "modeles_titres.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>

using modeles::Champ;

ChampsModele::ChampsModele(QWidget *parent)
    : QWidget(parent)
{
    m_formulaire = new QFormLayout(this);
    m_formulaire->setContentsMargins(0, 0, 0, 0);
    m_formulaire->setVerticalSpacing(8);
    m_formulaire->setRowWrapPolicy(QFormLayout::WrapLongRows);
}

void ChampsModele::montrer(const Titre &titre)
{
    m_titre = titre;
    QString forme;
    for (const Champ &c : modeles::champs(titre))
        forme += c.cle + QLatin1Char('|') + c.nom + QLatin1Char('|') + QString::number(c.genre) + QLatin1Char('\n');
    if (forme != m_forme) {
        m_forme = forme;
        construire();
    }
    for (auto it = m_textes.cbegin(); it != m_textes.cend(); ++it)
        if (const QString s = modeles::texte(m_titre, it.key()); it.value()->text() != s) {
            QSignalBlocker b(it.value());
            it.value()->setText(s);
        }
    for (auto it = m_choix.cbegin(); it != m_choix.cend(); ++it)
        it.value()->setCurrentIndex(std::max(0, it.value()->findData(modeles::texte(m_titre, it.key()))));
    for (auto it = m_parts.cbegin(); it != m_parts.cend(); ++it) {
        QSignalBlocker b(it.value());
        it.value()->setValue(modeles::texte(m_titre, it.key()).toInt());
    }
    for (auto it = m_couleurs.cbegin(); it != m_couleurs.cend(); ++it)
        EditeurTitre::peindreBouton(it.value(), modeles::couleur(m_titre, it.key()));
    for (auto it = m_enlever.cbegin(); it != m_enlever.cend(); ++it)
        it.value()->setEnabled(!modeles::logo(m_titre, it.key()).isEmpty());
}

void ChampsModele::construire()
{
    m_textes.clear();
    m_choix.clear();
    m_parts.clear();
    m_couleurs.clear();
    m_enlever.clear();
    while (m_formulaire->rowCount() > 0)
        m_formulaire->removeRow(0);
    const int ligne = fontMetrics().lineSpacing();
    QWidget *couleurs = nullptr;
    QGridLayout *grille = nullptr;
    int n = 0;
    for (const Champ &c : modeles::champs(m_titre)) {
        const QString cle = c.cle;
        if (c.genre == Champ::Texte) {
            auto *e = m_textes[cle] = new QLineEdit(this);
            m_formulaire->addRow(c.nom, e);
            connect(e, &QLineEdit::textChanged, this, [this, cle](const QString &s) {
                modeles::reglerTexte(m_titre, cle, s);
                emit modifie();
            });
        } else if (c.genre == Champ::Choix) {
            auto *q = m_choix[cle] = new QComboBox(this);
            q->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            q->setMinimumContentsLength(8);
            for (const auto &o : c.choix)
                q->addItem(o.nom, o.cle);
            m_formulaire->addRow(c.nom, q);
            connect(q, &QComboBox::activated, this, [this, cle, q] {
                const QString s = q->currentData().toString();
                if (cle == QLatin1String("style_clip")) { // d'autres champs : cette liste va être refaite, donc après le clic
                    QTimer::singleShot(0, this, [this, cle, s] {
                        modeles::reglerTexte(m_titre, cle, s);
                        montrer(m_titre);
                        emit modifie();
                    });
                    return;
                }
                modeles::reglerTexte(m_titre, cle, s);
                emit modifie();
            });
        } else if (c.genre == Champ::Part) {
            auto *q = m_parts[cle] = EditeurTitre::casePart(this);
            m_formulaire->addRow(c.nom, q);
            connect(q, &QSpinBox::valueChanged, this, [this, cle](int v) {
                modeles::reglerTexte(m_titre, cle, QString::number(v));
                emit modifie();
            });
        } else if (c.genre == Champ::Logo) {
            auto *rangee = new QWidget(this);
            auto *l = new QHBoxLayout(rangee);
            l->setContentsMargins(0, 0, 0, 0);
            l->setSpacing(8);
            auto *choisir = new QPushButton(tr("Choisir…"), rangee);
            choisir->setToolTip(tr("PNG, SVG, JPEG, WebP, AI ou PDF. Quelle que soit sa taille, le logo est ramené dans sa "
                                   "zone, sans être déformé."));
            auto *enlever = m_enlever[cle] = new QPushButton(tr("Enlever"), rangee);
            l->addWidget(choisir);
            l->addWidget(enlever);
            l->addStretch();
            m_formulaire->addRow(c.nom, rangee);
            auto mettre = [this, cle](const QByteArray &o) {
                modeles::reglerLogo(m_titre, cle, o);
                montrer(m_titre);
                emit modifie();
            };
            connect(choisir, &QPushButton::clicked, this, [this, mettre] {
                if (const QByteArray o = logo::choisir(this); !o.isEmpty())
                    mettre(o);
            });
            connect(enlever, &QPushButton::clicked, this, [mettre] { mettre({}); });
        } else {
            if (!couleurs) { // les couleurs ensemble, sur deux colonnes
                couleurs = new QWidget(this);
                grille = new QGridLayout(couleurs);
                grille->setContentsMargins(0, 0, 0, 0);
                grille->setHorizontalSpacing(8);
                grille->setVerticalSpacing(6);
                grille->setColumnStretch(1, 1);
                grille->setColumnStretch(3, 1);
                m_formulaire->addRow(tr("Couleurs"), couleurs);
            }
            auto *b = m_couleurs[cle] = new QPushButton(couleurs);
            b->setFixedSize(ligne * 2 + 12, ligne + 12);
            b->setToolTip(tr("Choisir la couleur"));
            auto *nom = new QLabel(c.nom, couleurs);
            nom->setWordWrap(true);
            grille->addWidget(b, n / 2, (n % 2) * 2);
            grille->addWidget(nom, n / 2, (n % 2) * 2 + 1);
            ++n;
            connect(b, &QPushButton::clicked, this, [this, cle] {
                const QColor q = QColorDialog::getColor(modeles::couleur(m_titre, cle), this, tr("Choisir la couleur"),
                                                        QColorDialog::ShowAlphaChannel);
                if (!q.isValid())
                    return;
                modeles::reglerCouleur(m_titre, cle, q);
                montrer(m_titre);
                emit modifie();
            });
        }
    }
}
