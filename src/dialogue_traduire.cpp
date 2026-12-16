#include "dialogue_traduire.h"

#include "classeur_traduction.h"
#include "journal_bord.h"
#include "langue.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include <algorithm>

namespace traduire {

namespace {
QString tr(const char *texte)
{
    return QCoreApplication::translate("traduire", texte);
}

bool aDesEssais()
{
    for (const langue::Info &l : langue::disponibles())
        if (l.essai)
            return true;
    return false;
}
} // namespace

// Une traduction chargée reste sur ce PC (dossier « traductions ») ; elle n'est ajoutée au logiciel que par son auteur
// (la licence interdit de diffuser une version modifiée).
QWidget *panneau(QWidget *parent, const QString &logiciel, const std::function<void(const QString &)> &change)
{
    auto *w = new QWidget(parent);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    // %1 et %2 restent tels quels (exemples de repères) ; %3 : le nom du logiciel
    auto *aide = new QLabel(
        tr("1. Choisissez la langue et créez le fichier de traduction (un classeur Excel, qui s'ouvre aussi dans "
           "LibreOffice ou Google Sheets).\n"
           "2. Remplissez la colonne « Traduction » ; le français et l'anglais servent de modèle. Gardez tels quels les "
           "repères comme %1 ou %2, et le « & » qui souligne la lettre d'un menu.\n"
           "3. Chargez le fichier pour voir le résultat dans %3, sur ce PC seulement.\n"
           "4. Envoyez-le en pièce jointe d'une « Issue » sur la page GitHub de %3 : il sera ajouté dans une "
           "prochaine version, et vous figurerez d'office parmi les aidants (« À propos » et page GitHub).\n"
           "Un fichier à moitié rempli est utile aussi : les textes manquants s'affichent en anglais.")
            .arg(QStringLiteral("%1"), QStringLiteral("%2"), logiciel),
        w);
    aide->setObjectName(QStringLiteral("discret"));
    aide->setWordWrap(true);
    v->addWidget(aide);
    auto *choix = new QComboBox(w);
    choix->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    choix->setMinimumContentsLength(12);
    for (const langue::Info &l : langue::languesATraduire())
        choix->addItem(QStringLiteral("%1 (%2)").arg(l.nom, l.code), l.code);
    // proposée d'avance : la langue de Windows si le logiciel ne l'a pas encore, sinon le néerlandais
    const QString systeme = QLocale::system().name().replace(QLatin1Char('_'), QLatin1Char('-'));
    int i = choix->findData(systeme);
    if (i < 0)
        i = choix->findData(systeme.section(QLatin1Char('-'), 0, 0));
    if (i < 0)
        i = choix->findData(QStringLiteral("nl"));
    choix->setCurrentIndex(std::max(0, i));
    auto *creer = new QPushButton(tr("Créer le fichier de traduction…"), w);
    auto *charger = new QPushButton(tr("Charger une traduction pour l'essayer…"), w);
    auto *retirer = new QPushButton(tr("Retirer les traductions en essai"), w);
    retirer->setVisible(aDesEssais());
    // comme TwinPanel : la langue et « Créer… » sur une ligne, « Charger… » et « Retirer… » sur la suivante
    auto *l1 = new QHBoxLayout;
    l1->addWidget(choix, 1);
    l1->addWidget(creer);
    v->addLayout(l1);
    auto *l2 = new QHBoxLayout;
    l2->addWidget(charger);
    l2->addWidget(retirer);
    l2->addStretch();
    v->addLayout(l2);
    auto *message = new QLabel(w);
    message->setObjectName(QStringLiteral("message_accent"));
    message->setWordWrap(true);
    v->addWidget(message);

    QObject::connect(creer, &QPushButton::clicked, w, [w, choix, message, logiciel] {
        const QString langueChoisie = choix->currentData().toString();
        const QString chemin = QFileDialog::getSaveFileName(
            w, tr("Créer le fichier de traduction"),
            QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                .filePath(classeur::nomPropose(logiciel, langueChoisie)),
            tr("Classeur Excel (*.xlsx)"));
        if (chemin.isEmpty())
            return;
        // une traduction déjà commencée (livrée ou en essai) est reprise : on la complète au lieu de repartir de zéro
        const QString erreur =
            classeur::ecrire(chemin, langueChoisie, logiciel, langue::anglais(), langue::charger(langueChoisie));
        if (!erreur.isEmpty()) {
            QMessageBox::warning(w, tr("Traduction"), erreur);
            return;
        }
        message->setText(tr("Fichier créé : %1. Remplissez la colonne « Traduction », puis « Charger une traduction "
                            "pour l'essayer… ».")
                             .arg(QFileInfo(chemin).fileName()));
        jb::ecrire(jb::Partie::Programme, jb::Niveau::Info, "Fichier de traduction créé (%s)", qPrintable(langueChoisie));
    });
    QObject::connect(charger, &QPushButton::clicked, w, [w, change, message, retirer, logiciel] {
        const QString chemin = QFileDialog::getOpenFileName(
            w, tr("Charger une traduction (.xlsx ou .json)"),
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), tr("Traduction (*.xlsx *.json)"));
        if (chemin.isEmpty())
            return;
        const classeur::Lu lu = classeur::lire(chemin);
        if (!lu.erreur.isEmpty()) {
            QMessageBox::warning(w, tr("Traduction"), tr("Ce fichier n'a pas pu être lu : %1").arg(lu.erreur));
            return;
        }
        if (lu.code.isEmpty() || lu.code == QLatin1String("fr") || lu.code == QLatin1String("en")) {
            QMessageBox::warning(w, tr("Traduction"),
                                 tr("La langue de ce fichier est introuvable. Dans un classeur créé par %1, "
                                    "l'en-tête de la troisième colonne doit garder son code entre parenthèses, par "
                                    "exemple « (nl — Nederlands) ».")
                                     .arg(logiciel));
            return;
        }
        const QHash<QString, QString> textes = langue::nettoyer(lu.textes);
        int proposes = 0;
        for (auto it = lu.textes.begin(); it != lu.textes.end(); ++it)
            if (!it.value().trimmed().isEmpty() && langue::anglais().contains(it.key()))
                ++proposes;
        const int ecartes = proposes - int(textes.size());
        if (textes.isEmpty()) {
            QMessageBox::warning(w, tr("Traduction"),
                                 tr("Ce fichier ne contient encore aucune traduction utilisable : remplissez la "
                                    "colonne « Traduction »."));
            return;
        }
        QJsonObject o;
        for (auto it = textes.begin(); it != textes.end(); ++it)
            o.insert(it.key(), it.value());
        QDir().mkpath(langue::dossierEssais());
        QFile f(langue::fichierEssai(lu.code));
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)
            || f.write(QJsonDocument(o).toJson(QJsonDocument::Indented)) < 0) {
            QMessageBox::warning(w, tr("Traduction"), f.errorString());
            return;
        }
        f.close();
        retirer->setVisible(true);
        if (change)
            change(lu.code);
        const int pc = langue::pourcent(textes);
        message->setText(ecartes > 0
                             ? tr("Traduction « %1 » chargée : %2 % des textes. %3 texte(s) écarté(s), car leurs "
                                  "repères numérotés ne correspondent pas au français. Fermez cette fenêtre, cliquez "
                                  "sur OK, puis redémarrez %4 pour la voir.")
                                   .arg(langue::nom(lu.code), QString::number(pc), QString::number(ecartes), logiciel)
                             : tr("Traduction « %1 » chargée : %2 % des textes. Fermez cette fenêtre, cliquez sur OK, "
                                  "puis redémarrez %3 pour la voir.")
                                   .arg(langue::nom(lu.code), QString::number(pc), logiciel));
        jb::ecrire(jb::Partie::Programme, jb::Niveau::Info, "Traduction en essai chargée (%s, %d %%, %d écarté(s))",
                   qPrintable(lu.code), pc, ecartes);
    });
    QObject::connect(retirer, &QPushButton::clicked, w, [w, change, retirer, message, logiciel] {
        if (QMessageBox::question(w, tr("Traduction"),
                                  tr("Retirer de ce PC les traductions chargées pour essai ? Les langues livrées avec "
                                     "%1 restent.")
                                      .arg(logiciel))
            != QMessageBox::Yes)
            return;
        for (const langue::Info &l : langue::disponibles())
            if (l.essai)
                QFile::remove(langue::fichierEssai(l.code));
        retirer->setVisible(aDesEssais());
        if (change)
            change(QString());
        message->setText(tr("Traductions en essai retirées."));
    });
    return w;
}

bool ouvrir(QWidget *parent, const QString &logiciel, QString *code)
{
    QDialog d(parent);
    d.setWindowTitle(tr("Traduire dans une autre langue"));
    d.setMinimumWidth(d.fontMetrics().horizontalAdvance(QLatin1Char('M')) * 44);
    auto *v = new QVBoxLayout(&d);
    bool change = false;
    v->addWidget(panneau(&d, logiciel, [&change, code](const QString &c) {
        change = true;
        if (code && !c.isEmpty())
            *code = c;
    }));
    auto *fermer = new QDialogButtonBox(QDialogButtonBox::Close, &d);
    QObject::connect(fermer, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    v->addWidget(fermer);
    d.exec();
    return change;
}

} // namespace traduire
