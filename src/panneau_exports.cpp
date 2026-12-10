#include "panneau_exports.h"

#include "theme.h"

#include "exportation.h"
#include "icones.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QProcess>
#include <QProgressBar>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace {

QString duree(qint64 ms)
{
    const qint64 s = (ms + 500) / 1000;
    if (s >= 3600)
        return QStringLiteral("%1 h %2 min").arg(s / 3600).arg((s % 3600) / 60, 2, 10, QLatin1Char('0'));
    if (s >= 60)
        return QStringLiteral("%1 min %2 s").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
    return QStringLiteral("%1 s").arg(s);
}

} // namespace

void PanneauExports::montrerDansExplorateur(const QString &fichier)
{
    QProcess p;
    p.setProgram(QStringLiteral("explorer.exe"));
    if (QFileInfo::exists(fichier))
        p.setNativeArguments(QStringLiteral("/select,\"%1\"").arg(QDir::toNativeSeparators(fichier)));
    else
        p.setNativeArguments(QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(QFileInfo(fichier).absolutePath())));
    p.startDetached();
}

PanneauExports::PanneauExports(FileExport *file, QWidget *parent)
    : QWidget(parent)
    , m_file(file)
{
    auto *horloge = new QTimer(this); // le temps écoulé avance même quand le pourcentage ne bouge pas
    horloge->start(1000);
    connect(horloge, &QTimer::timeout, this, [this] {
        for (auto it = m_lignes.cbegin(); it != m_lignes.cend(); ++it)
            if (const auto *t = m_file->tache(it.key()); t && t->etat == FileExport::Etat::EnCours)
                maj(it.key());
    });
    auto *zone = new QScrollArea(this);
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    auto *contenu = new QWidget(zone);
    m_liste = new QVBoxLayout(contenu);
    m_liste->setContentsMargins(6, 4, 6, 6);
    m_liste->setSpacing(6);
    m_vide = new QLabel(tr("Aucune exportation. Pour exporter le montage : Fichier → Exporter… (Ctrl+M)."), contenu);
    m_vide->setObjectName("discret");
    m_vide->setWordWrap(true);
    m_vide->setMargin(6);
    m_liste->addWidget(m_vide);
    m_liste->addStretch();
    zone->setWidget(contenu);
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    // barre du haut : toute la file en pause / reprise ; file enregistrée pour la finir plus tard, ou rouverte
    {
        auto *haut = new QHBoxLayout;
        haut->setContentsMargins(8, 6, 8, 0);
        auto bouton = [this](const QString &texte, const QString &astuce) {
            auto *b = new QToolButton(this);
            b->setText(texte);
            b->setToolTip(astuce);
            b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            return b;
        };
        m_toutPause = bouton(tr("Tout en pause"), tr("Met toute la file en pause (le calcul s'arrête là où il en est) ; "
                                                     "cliquer à nouveau pour reprendre"));
        m_enregistrer = bouton(tr("Enregistrer la file…"), tr("Garde les exportations pas finies dans un fichier, pour les "
                                                             "finir plus tard (même après avoir fermé Pixane Video)"));
        m_ouvrirFile = bouton(tr("Ouvrir une file…"), tr("Remet dans la file les exportations d'une file enregistrée"));
        haut->addWidget(m_toutPause);
        haut->addStretch();
        haut->addWidget(m_enregistrer);
        haut->addWidget(m_ouvrirFile);
        v->addLayout(haut);
        connect(m_toutPause, &QToolButton::clicked, this, [this] { m_file->toutPauser(!m_file->enPause()); majBarre(); });
        connect(m_enregistrer, &QToolButton::clicked, this, [this] {
            QSettings r;
            const QString dossier = r.value("export/dossier_files",
                                            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
            const QString f = QFileDialog::getSaveFileName(this, tr("Enregistrer la file d'exportation"),
                                                           dossier + QStringLiteral("/") + tr("Exportations à finir") +
                                                               QStringLiteral(".pixfile"),
                                                           tr("File d'exportation Pixane (*.pixfile)"));
            if (f.isEmpty())
                return;
            r.setValue("export/dossier_files", QFileInfo(f).absolutePath());
            QString err;
            if (!m_file->enregistrerFile(f, &err))
                QMessageBox::warning(this, tr("Enregistrer la file d'exportation"), err);
            else
                QMessageBox::information(this, tr("Enregistrer la file d'exportation"),
                                         tr("File enregistrée. Pour la finir plus tard : EXPORTATIONS > Ouvrir une file…, "
                                            "puis ce fichier (les montages sont gardés à côté, dans le dossier "
                                            "« %1 »).").arg(QFileInfo(f).completeBaseName() + QStringLiteral("-montages")));
        });
        connect(m_ouvrirFile, &QToolButton::clicked, this, [this] {
            QSettings r;
            const QString dossier = r.value("export/dossier_files",
                                            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).toString();
            const QString f = QFileDialog::getOpenFileName(this, tr("Ouvrir une file d'exportation"), dossier,
                                                           tr("File d'exportation Pixane (*.pixfile)"));
            if (f.isEmpty())
                return;
            QString err;
            if (m_file->ouvrirFile(f, &err) == 0)
                QMessageBox::warning(this, tr("Ouvrir une file d'exportation"), err);
            majBarre();
        });
    }
    v->addWidget(zone);
    // pas retenu d'une fois à l'autre : à cocher exprès (Christophe, 05/12/2026 : sous la liste, pas dans les Préférences)
    m_eteindre = new QCheckBox(tr("Éteindre l'ordinateur quand toutes les exportations sont finies"), this);
    m_eteindre->setToolTip(tr("Une minute avant, une fenêtre permet encore d'annuler. Le montage non enregistré est "
                              "gardé par la sauvegarde automatique."));
    m_eteindre->setChecked(qEnvironmentVariableIsSet("PIXANE_ESSAI_EXTINCTION")); // essais (rien n'est éteint)
    auto *bas = new QHBoxLayout;
    bas->setContentsMargins(8, 2, 8, 6);
    bas->addWidget(m_eteindre);
    v->addLayout(bas);

    connect(m_file, &FileExport::tacheAjoutee, this, &PanneauExports::ajouter);
    connect(m_file, &FileExport::tacheChangee, this, &PanneauExports::maj);
    connect(m_file, &FileExport::tacheRetiree, this, &PanneauExports::retirer);
}

void PanneauExports::ajouter(int id)
{
    const auto *t = m_file->tache(id);
    if (!t)
        return;
    Ligne l;
    l.cadre = new QFrame(this);
    l.cadre->setObjectName("panneau");
    auto *g = new QGridLayout(l.cadre);
    g->setContentsMargins(10, 8, 6, 8);
    g->setHorizontalSpacing(8);
    g->setVerticalSpacing(4);
    l.nom = new QLabel(QStringLiteral("<b>%1</b>").arg(QFileInfo(t->fichier).fileName().toHtmlEscaped()), l.cadre);
    l.nom->setToolTip(QDir::toNativeSeparators(t->fichier));
    l.etat = new QLabel(l.cadre);
    l.etat->setObjectName("discret");
    l.etat->setWordWrap(true);
    l.etat->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l.barre = new QProgressBar(l.cadre);
    l.barre->setRange(0, 1000);
    l.barre->setTextVisible(false);
    l.barre->setFixedHeight(8);
    l.ouvrir = new QToolButton(l.cadre);
    l.ouvrir->setToolTip(tr("Montrer le fichier dans l'Explorateur"));
    l.ouvrir->setIcon(icones::icone("dossier"));
    connect(l.ouvrir, &QToolButton::clicked, this, [this, id] {
        if (const auto *t = m_file->tache(id))
            montrerDansExplorateur(t->fichier);
    });
    l.pause = new QToolButton(l.cadre);
    connect(l.pause, &QToolButton::clicked, this, [this, id] {
        if (const auto *t = m_file->tache(id))
            m_file->pauser(id, t->etat != FileExport::Etat::EnPause);
        majBarre();
    });
    l.modifier = new QToolButton(l.cadre);
    l.modifier->setIcon(icones::icone("reglages"));
    l.modifier->setToolTip(tr("Modifier : nom, dossier, format, qualité… (une exportation finie est refaite, celle en "
                              "cours repart de zéro)"));
    connect(l.modifier, &QToolButton::clicked, this, [this, id] { emit modifierDemande(id); });
    l.fermer = new QToolButton(l.cadre);
    l.fermer->setIcon(icones::icone("fermer"));
    connect(l.fermer, &QToolButton::clicked, this, [this, id] {
        const auto *t = m_file->tache(id);
        if (!t)
            return;
        if (t->etat == FileExport::Etat::EnCours || t->etat == FileExport::Etat::Attente || t->etat == FileExport::Etat::EnPause)
            m_file->annuler(id);
        else
            m_file->retirer(id);
    });
    g->addWidget(l.nom, 0, 0);
    g->addWidget(l.pause, 0, 1, 2, 1, Qt::AlignVCenter);
    g->addWidget(l.modifier, 0, 2, 2, 1, Qt::AlignVCenter);
    g->addWidget(l.ouvrir, 0, 3, 2, 1, Qt::AlignVCenter);
    g->addWidget(l.fermer, 0, 4, 2, 1, Qt::AlignVCenter);
    g->addWidget(l.etat, 1, 0);
    g->addWidget(l.barre, 2, 0, 1, 5);
    g->setColumnStretch(0, 1);
    m_liste->insertWidget(m_liste->count() - 1, l.cadre); // avant le ressort
    m_lignes.insert(id, l);
    maj(id);
    majVide();
}

void PanneauExports::maj(int id)
{
    const auto *t = m_file->tache(id);
    if (!t || !m_lignes.contains(id))
        return;
    Ligne &l = m_lignes[id];
    const int pour1000 = t->total > 0 ? int(1000LL * t->image / t->total) : 0;
    QString etat;
    switch (t->etat) {
    case FileExport::Etat::Attente:
        etat = tr("%1 · en attente").arg(t->prereglage);
        break;
    case FileExport::Etat::EnCours: {
        etat = tr("%1 · %2 %").arg(t->prereglage, QLocale().toString(pour1000 / 10.0, 'f', 1));
        etat += QStringLiteral(" · ") + tr("écoulé %1").arg(duree(m_file->ecouleMs(*t)));
        const QString reste = m_file->tempsRestant(*t);
        if (!reste.isEmpty())
            etat += QStringLiteral(" · ") + tr("reste %1").arg(reste);
        break;
    }
    case FileExport::Etat::Fini:
        etat = tr("%1 · terminé en %2").arg(t->prereglage, duree(t->dureeMs));
        break;
    case FileExport::Etat::Annule:
        etat = tr("%1 · annulé").arg(t->prereglage);
        break;
    case FileExport::Etat::EnPause:
        etat = t->commencee ? tr("%1 · en pause à %2 %").arg(t->prereglage, QLocale().toString(pour1000 / 10.0, 'f', 1))
                            : tr("%1 · en pause").arg(t->prereglage);
        break;
    case FileExport::Etat::Erreur:
        etat = tr("%1 · échec de l'exportation").arg(t->prereglage);
        if (!t->erreur.isEmpty())
            etat += QLatin1Char('\n') + t->erreur;
        break;
    }
    l.etat->setText(etat);
    // couleur selon l'état (Christophe, 06/12/2026) : en cours = accent, finie = vert, échec = rouge, sinon discret
    const theme::Couleurs &c = theme::courantes();
    QString couleur;
    switch (t->etat) {
    case FileExport::Etat::EnCours:
        couleur = c.accent;
        break;
    case FileExport::Etat::Fini:
        couleur = c.vert;
        break;
    case FileExport::Etat::Erreur:
        couleur = c.rouge;
        break;
    default:
        couleur = c.discret;
        break;
    }
    if (l.couleur != couleur) {
        l.couleur = couleur;
        l.cadre->setStyleSheet(QStringLiteral("QFrame#panneau { border-left: 4px solid %1; }").arg(couleur));
        l.etat->setStyleSheet(t->etat == FileExport::Etat::Attente || t->etat == FileExport::Etat::Annule
                                  ? QString()
                                  : QStringLiteral("color: %1;").arg(couleur));
    }
    l.barre->setValue(t->etat == FileExport::Etat::Fini ? 1000 : pour1000);
    l.barre->setVisible(t->etat == FileExport::Etat::EnCours || t->etat == FileExport::Etat::Attente
                        || t->etat == FileExport::Etat::EnPause);
    l.ouvrir->setVisible(t->etat == FileExport::Etat::Fini);
    const bool enPause = t->etat == FileExport::Etat::EnPause;
    l.pause->setVisible(t->etat == FileExport::Etat::EnCours || t->etat == FileExport::Etat::Attente || enPause);
    l.pause->setIcon(icones::icone(enPause ? "lecture" : "pause"));
    l.pause->setToolTip(enPause ? tr("Reprendre cette exportation") : tr("Mettre cette exportation en pause"));
    l.modifier->setVisible(m_file->modifiable(id));
    l.nom->setText(QStringLiteral("<b>%1</b>").arg(QFileInfo(t->fichier).fileName().toHtmlEscaped()));
    l.nom->setToolTip(QDir::toNativeSeparators(t->fichier));
    majBarre();
    const bool actif = t->etat == FileExport::Etat::EnCours || t->etat == FileExport::Etat::Attente || enPause;
    l.fermer->setToolTip(actif ? tr("Annuler cette exportation") : tr("Retirer de la liste"));

    // vient de finir (ou d'échouer) : notification ; dernière de la file : extinction si demandée
    const int avant = m_etats.value(id, -1);
    m_etats.insert(id, int(t->etat));
    if (avant == int(FileExport::Etat::EnCours) && (t->etat == FileExport::Etat::Fini || t->etat == FileExport::Etat::Erreur)) {
        const bool reussi = t->etat == FileExport::Etat::Fini;
        ++(reussi ? m_lotReussis : m_lotEchecs);
        if (m_file->occupe()) {
            emit exportTermine(t->fichier, reussi);
        } else { // la dernière : une seule notification pour toute la liste (Christophe, 06/12/2026)
            emit fileFinie(t->fichier, reussi, m_lotReussis, m_lotEchecs);
            m_lotReussis = m_lotEchecs = 0;
        }
        if (m_eteindre->isChecked() && !m_file->occupe()) {
            m_eteindre->setChecked(false); // une seule fois
            emit eteindreDemande();
        }
    }
}

void PanneauExports::retirer(int id)
{
    if (!m_lignes.contains(id))
        return;
    m_lignes.take(id).cadre->deleteLater();
    m_etats.remove(id);
    majVide();
}

void PanneauExports::majVide()
{
    m_vide->setVisible(m_lignes.isEmpty());
    majBarre();
}

void PanneauExports::majBarre()
{
    const bool pause = m_file->enPause();
    m_toutPause->setText(pause ? tr("Tout reprendre") : tr("Tout en pause"));
    m_toutPause->setIcon(icones::icone(pause ? "lecture" : "pause"));
    m_toutPause->setEnabled(m_file->occupe());
    bool aFinir = false;
    for (const auto &t : m_file->taches())
        aFinir = aFinir || (t.etat != FileExport::Etat::Fini && t.etat != FileExport::Etat::Annule);
    m_enregistrer->setEnabled(aFinir);
}

void PanneauExports::majIcones()
{
    for (auto it = m_lignes.begin(); it != m_lignes.end(); ++it) {
        it->ouvrir->setIcon(icones::icone("dossier"));
        it->fermer->setIcon(icones::icone("fermer"));
        it->modifier->setIcon(icones::icone("reglages"));
        maj(it.key());
    }
    m_enregistrer->setIcon(icones::icone("enregistrer"));
    m_ouvrirFile->setIcon(icones::icone("ouvrir"));
    majBarre();
}
