#include "dialogue_infos_fichier.h"

#include "etiquettes.h"
#include "infos_fichier.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

DialogueInfosFichier::DialogueInfosFichier(const QString &chemin, QWidget *parent)
    : QDialog(parent)
    , m_chemin(chemin)
{
    setWindowTitle(tr("Informations sur le fichier — %1").arg(QFileInfo(chemin).fileName()));
    auto *v = new QVBoxLayout(this);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString erreur;
    const auto parties = infosfichier::lire(chemin, &erreur);
    QApplication::restoreOverrideCursor();
    m_texte = infosfichier::enTexte(parties);
    if (!erreur.isEmpty()) {
        auto *e = new QLabel(erreur, this);
        e->setWordWrap(true);
        v->addWidget(e);
    }
    m_arbre = new QTreeWidget(this);
    m_arbre->setColumnCount(2);
    m_arbre->setHeaderHidden(true);
    m_arbre->setRootIsDecorated(true);
    m_arbre->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_arbre->setUniformRowHeights(true);
    for (const auto &p : parties) {
        auto *t = new QTreeWidgetItem(m_arbre, {p.titre});
        QFont gras = t->font(0);
        gras.setBold(true);
        t->setFont(0, gras);
        t->setFirstColumnSpanned(true);
        for (const auto &x : p.lignes) {
            auto *it = new QTreeWidgetItem(t, {x.first, x.second});
            it->setToolTip(1, x.second);
        }
        t->setExpanded(true);
    }
    m_arbre->resizeColumnToContents(0);
    m_arbre->setColumnWidth(0, m_arbre->columnWidth(0) + fontMetrics().horizontalAdvance(QStringLiteral("MM")));
    m_arbre->header()->setStretchLastSection(true);
    v->addWidget(m_arbre, 1);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto *copier = boutons->addButton(tr("Copier"), QDialogButtonBox::ActionRole);
    auto *enregistrer = boutons->addButton(tr("Enregistrer…"), QDialogButtonBox::ActionRole);
    if (erreur.isEmpty() && etiquettes::possible(chemin)) {
        auto *infos = boutons->addButton(tr("Artiste, titre, année…"), QDialogButtonBox::ActionRole);
        infos->setToolTip(tr("Écrire l'artiste, le titre et l'année dans une copie du fichier"));
        connect(infos, &QPushButton::clicked, this, [this] { DialogueEtiquettes(m_chemin, this).exec(); });
    }
    copier->setToolTip(tr("Copier toutes les informations (ou seulement les lignes choisies) dans le presse-papiers"));
    connect(copier, &QPushButton::clicked, this, [this, copier] {
        QString t;
        const auto choisis = m_arbre->selectedItems();
        if (choisis.size() > 1 || (choisis.size() == 1 && choisis.first()->parent()))
            for (QTreeWidgetItem *it : choisis)
                t += it->parent() ? it->text(0) + QStringLiteral(" : ") + it->text(1) + QLatin1Char('\n') : it->text(0) + QLatin1Char('\n');
        QApplication::clipboard()->setText(t.isEmpty() ? m_texte : t);
        copier->setText(tr("Copié"));
        QTimer::singleShot(1500, copier, [copier] { copier->setText(tr("Copier")); });
    });
    connect(enregistrer, &QPushButton::clicked, this, [this] {
        QSettings r;
        const QString dossier = r.value("infos_fichier/dossier", QFileInfo(m_chemin).absolutePath()).toString();
        const QString f = QFileDialog::getSaveFileName(this, tr("Enregistrer les informations"),
                                                       QDir(dossier).filePath(QFileInfo(m_chemin).completeBaseName() + QStringLiteral(" - infos.txt")),
                                                       tr("Texte (*.txt)"));
        if (f.isEmpty())
            return;
        r.setValue("infos_fichier/dossier", QFileInfo(f).absolutePath());
        QSaveFile s(f);
        if (!s.open(QIODevice::WriteOnly) || s.write("\xEF\xBB\xBF" + m_texte.toUtf8().replace("\n", "\r\n")) < 0 || !s.commit())
            QMessageBox::warning(this, windowTitle(), tr("Impossible d'enregistrer : %1").arg(QDir::toNativeSeparators(f)));
    });
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(boutons);
    const int m = fontMetrics().horizontalAdvance(QLatin1Char('M'));
    resize(m * 60, std::min(m * 48, fontMetrics().height() * (8 + int(m_texte.count(QLatin1Char('\n'))) * 13 / 10)));
}
