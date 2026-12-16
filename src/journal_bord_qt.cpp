#include "journal_bord_qt.h"

#include "journal_bord.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSettings>
#include <QShortcut>
#include <QShortcutEvent>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>

#pragma comment(lib, "psapi.lib")

namespace jb {

namespace {

QString tr(const char *texte)
{
    return QCoreApplication::translate("Journal", texte);
}

void ecrireQ(Partie p, Niveau n, const QString &texte)
{
    ecrire(p, n, "%s", texte.toUtf8().constData());
}

void surMessageQt(QtMsgType type, const QMessageLogContext &, const QString &texte)
{
    // Qt parle beaucoup : ses messages ordinaires seulement en mode dépannage
    Niveau n = Niveau::Detail;
    switch (type) {
    case QtDebugMsg:
    case QtInfoMsg:
        if (!detail())
            return;
        n = Niveau::Detail;
        break;
    case QtWarningMsg: n = Niveau::Attention; break;
    case QtCriticalMsg: n = Niveau::Erreur; break;
    case QtFatalMsg: n = Niveau::Plantage; break;
    }
    ecrire(Partie::Programme, n, "Qt : %s", texte.toUtf8().constData());
}

std::atomic<unsigned long long> g_battement{0};

QString taille(qint64 octets)
{
    if (octets >= 1024LL * 1024 * 1024)
        return QStringLiteral("%1 Go").arg(octets / 1073741824.0, 0, 'f', 1);
    return QStringLiteral("%1 Mo").arg(octets / 1048576.0, 0, 'f', 0);
}

int nombreDeFils()
{
    int n = 0;
    HANDLE instantane = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te = {sizeof te};
    for (BOOL ok = Thread32First(instantane, &te); ok; ok = Thread32Next(instantane, &te))
        if (te.th32OwnerProcessID == GetCurrentProcessId())
            ++n;
    CloseHandle(instantane);
    return n;
}

QString memoireUtilisee()
{
    PROCESS_MEMORY_COUNTERS_EX m = {};
    m.cb = sizeof m;
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&m), sizeof m);
    return taille(qint64(m.WorkingSetSize));
}

// ---------------------------------------------------------------- fil des actions
QString g_source;
qint64 g_sourceT = 0;

QString sansEsperluette(QString t)
{
    t.remove(QRegularExpression(QStringLiteral("&(?!&)")));
    return t;
}

class Espion : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Shortcut:
            g_source = tr("touche %1").arg(static_cast<QShortcutEvent *>(e)->key().toString(QKeySequence::NativeText));
            g_sourceT = QDateTime::currentMSecsSinceEpoch();
            break;
        case QEvent::MouseButtonRelease:
            if (auto *m = qobject_cast<QMenu *>(o)) {
                g_source = tr("menu %1").arg(sansEsperluette(m->title()));
                g_sourceT = QDateTime::currentMSecsSinceEpoch();
            } else if (qobject_cast<QAbstractButton *>(o)) {
                g_source = tr("bouton");
                g_sourceT = QDateTime::currentMSecsSinceEpoch();
            }
            break;
        case QEvent::Show:
            if (auto *b = qobject_cast<QMessageBox *>(o)) {
                // chaque message d'erreur affiché à l'utilisateur est toujours noté
                if (b->icon() == QMessageBox::Critical || b->icon() == QMessageBox::Warning)
                    ecrireQ(Partie::Programme, Niveau::Erreur,
                            QStringLiteral("Message affiché [%1] : %2").arg(b->windowTitle(), b->text()));
            }
            break;
        case QEvent::Hide:
            if (auto *b = qobject_cast<QMessageBox *>(o); b && detail() && b->buttons().size() > 1) {
                const QAbstractButton *c = b->clickedButton();
                ecrireQ(Partie::Programme, Niveau::Detail,
                        QStringLiteral("Question [%1] : %2").arg(b->windowTitle(), c ? sansEsperluette(c->text()) : tr("fermée")));
            }
            break;
        default:
            break;
        }
        return false;
    }
};

// ---------------------------------------------------------------- lignes du journal
struct Ligne {
    QDateTime t;
    int partie = 0;
    int niveau = 0;    // 0 info, 1 erreur, 2 détail
    QString texte;
};

const char *const PARTIES[] = {"Program", "Project", "Export", "AI", "Assistant", "Update", "Media"};
constexpr int NB_PARTIES = 7;

QString nomDePartie(int p)
{
    switch (p) {
    case 0: return tr("Programme");
    case 1: return tr("Projets");
    case 2: return tr("Exportation");
    case 3: return tr("IA");
    case 4: return tr("Assistant IA");
    case 5: return tr("Mises à jour");
    default: return tr("Lecture et médias");
    }
}

bool lire(const QString &ligne, Ligne &l)
{
    const QStringList p = ligne.split(QLatin1Char('\t'));
    if (p.size() < 4)
        return false;
    l.t = QDateTime::fromString(p[0], QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    if (!l.t.isValid())
        return false;
    l.partie = -1;
    for (int i = 0; i < NB_PARTIES; ++i)
        if (p[1] == QLatin1String(PARTIES[i]))
            l.partie = i;
    l.niveau = p[2] == QLatin1String("Info") ? 0 : p[2] == QLatin1String("Error") ? 1 : p[2] == QLatin1String("Detail") ? 2 : -1;
    if (l.partie < 0 || l.niveau < 0)
        return false;
    l.texte = p.mid(3).join(QLatin1Char(' ')).trimmed();
    return true;
}

QString format(const Ligne &l)
{
    static const char *const NIVEAUX[] = {"Info", "Error", "Detail"};
    return l.t.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")) + QLatin1Char('\t') + QLatin1String(PARTIES[l.partie]) +
           QLatin1Char('\t') + QLatin1String(NIVEAUX[l.niveau]) + QLatin1Char('\t') + l.texte;
}

bool fichierDuLogiciel(const QString &nom, const QStringList &debuts)
{
    static const QRegularExpression jour(QStringLiteral("^(.+)-\\d{4}-\\d{2}-\\d{2}\\.log$"));
    const auto m = jour.match(nom);
    return m.hasMatch() && debuts.contains(m.captured(1), Qt::CaseInsensitive);
}

// ---------------------------------------------------------------- fiche de bug
constexpr int MAX_LIGNES = 300;
constexpr int MAX_ADRESSE = 6000;

QString cellule(QString t)
{
    return t.replace(QLatin1Char('|'), QLatin1Char('/')).replace(QLatin1Char('\r'), QLatin1Char(' ')).replace(QLatin1Char('\n'), QLatin1Char(' '));
}

QList<QPair<QString, QString>> environnementComplet(const Logiciel &lg)
{
    QList<QPair<QString, QString>> e;
    const QString exe = QCoreApplication::applicationDirPath();
    e.append({tr("Installation"), QFileInfo::exists(exe + QStringLiteral("/unins000.exe")) ? tr("installé (installateur Windows)")
                                                                                         : tr("autre (compilé ou copié)")});
    e.append({tr("Interface"), QStringLiteral("Qt %1").arg(QString::fromLatin1(qVersion()))});
    if (lg.environnement)
        e.append(lg.environnement());
    if (const QScreen *ecran = QGuiApplication::primaryScreen())
        e.append({tr("Mise à l'échelle"), tr("écran %1 %").arg(qRound(ecran->devicePixelRatio() * 100))});
    e.append({tr("Carte graphique"), QString::fromStdString(cartesGraphiques())});
    e.append({tr("Mémoire du PC"), QStringLiteral("%1 Go").arg(memoireGo(), 0, 'f', 1)});
    e.append({tr("Mémoire utilisée"), memoireUtilisee()});
    e.append({tr("Mode dépannage"), detail() ? tr("activé") : tr("arrêté")});
    return e;
}

QString corps(const Logiciel &lg, const QList<QPair<QString, QString>> &env, const QStringList &reglages,
              const QList<Ligne> &lignes, int total, const QString &note)
{
    QString b;
    auto section = [&b](const QString &titre, const QString &aide = QString()) {
        b += QStringLiteral("### ") + titre + QLatin1Char('\n');
        if (!aide.isEmpty())
            b += QStringLiteral("<!-- ") + aide + QStringLiteral(" -->\n");
    };
    section(tr("Résumé"), tr("En une ou deux phrases : quel est le problème ?"));
    b += QStringLiteral("\n\n");
    section(tr("Étapes pour reproduire"), tr("Ce que vous avez fait, dans l'ordre, pour que le problème arrive."));
    b += QStringLiteral("1. \n2. \n3. \n\n");
    section(tr("Résultat obtenu"), tr("Ce qui s'est passé (message affiché, fenêtre figée, fichier manquant…)."));
    b += QStringLiteral("\n\n");
    section(tr("Résultat attendu"), tr("Ce qui aurait dû se passer."));
    b += QStringLiteral("\n\n");
    section(tr("Fréquence"), tr("Cochez une case en mettant un x entre les crochets : [x]"));
    b += QStringLiteral("- [ ] ") + tr("À chaque fois") + QLatin1Char('\n');
    b += QStringLiteral("- [ ] ") + tr("Parfois") + QLatin1Char('\n');
    b += QStringLiteral("- [ ] ") + tr("Une seule fois pour l'instant") + QStringLiteral("\n\n");

    section(tr("Environnement"));
    b += QStringLiteral("| ") + tr("Élément") + QStringLiteral(" | ") + tr("Valeur") + QStringLiteral(" |\n|---|---|\n");
    b += QStringLiteral("| ") + tr("Version") + QStringLiteral(" | ") + cellule(lg.nom + QLatin1Char(' ') + lg.version) + QStringLiteral(" |\n");
    b += QStringLiteral("| ") + tr("Système") + QStringLiteral(" | ") + cellule(QString::fromStdString(texteSysteme())) + QStringLiteral(" |\n");
    for (const auto &[nom, valeur] : env)
        b += QStringLiteral("| ") + cellule(nom) + QStringLiteral(" | ") + cellule(valeur) + QStringLiteral(" |\n");
    b += QLatin1Char('\n');

    section(tr("Réglages modifiés"));
    if (reglages.isEmpty()) {
        b += tr("Aucun : réglages d'origine.") + QLatin1Char('\n');
    } else {
        b += QStringLiteral("<details><summary>") + tr("%1 réglage(s) enregistré(s)").arg(reglages.size()) +
             QStringLiteral("</summary>\n\n```\n") + reglages.join(QLatin1Char('\n')) + QStringLiteral("\n```\n</details>\n");
    }
    b += QLatin1Char('\n');

    section(tr("Journal de fonctionnement"));
    if (!note.isEmpty())
        b += QStringLiteral("> ") + note + QStringLiteral("\n\n");
    if (lignes.isEmpty()) {
        b += tr("Aucune ligne.") + QLatin1Char('\n');
    } else {
        int erreurs = 0;
        for (const Ligne &l : lignes)
            erreurs += l.niveau == 1;
        b += QStringLiteral("<details><summary>") + tr("%1 ligne(s), dont %2 erreur(s)").arg(lignes.size()).arg(erreurs);
        if (total > lignes.size())
            b += tr(" (les %1 plus récentes sur %2)").arg(lignes.size()).arg(total);
        b += QStringLiteral("</summary>\n\n```\n");
        for (const Ligne &l : lignes)
            b += format(l) + QLatin1Char('\n');
        b += QStringLiteral("```\n</details>\n");
    }
    b += QLatin1Char('\n');

    section(tr("Vérification"));
    b += QStringLiteral("- [ ] ") +
         tr("J'ai relu cette fiche : elle ne contient rien que je ne veux pas rendre public (une Issue est visible par tous).") +
         QStringLiteral("\n\n<sub>") +
         tr("Fiche préparée par %1 (Aide > Journal de fonctionnement). Aucun chemin, nom de fichier, adresse ni nom de PC n'est écrit dans le journal.")
             .arg(lg.nom) +
         QStringLiteral("</sub>\n");
    return b;
}

QString titre(const Logiciel &lg)
{
    return tr("[Bug] %1 %2 : ").arg(lg.nom, lg.version);
}

QByteArray adresse(const Logiciel &lg, const QString &corps)
{
    return "https://github.com/" + lg.depot.toUtf8() + "/issues/new?title=" + QUrl::toPercentEncoding(titre(lg)) +
           "&body=" + QUrl::toPercentEncoding(corps);
}

// ---------------------------------------------------------------- fenêtre
class FenetreJournal : public QDialog
{
public:
    FenetreJournal(QWidget *parent, const Logiciel &lg) : QDialog(parent), m_lg(lg)
    {
        setWindowTitle(tr("Journal de fonctionnement"));
        setAttribute(Qt::WA_DeleteOnClose);
        const int em = fontMetrics().horizontalAdvance(QLatin1Char('M'));
        resize(em * 80, fontMetrics().height() * 42);

        m_recherche = new QLineEdit;
        m_recherche->setPlaceholderText(tr("Rechercher dans le journal…"));
        m_recherche->setClearButtonEnabled(true);
        m_recherche->setMinimumWidth(em * 20);
        m_periode = new QComboBox;
        m_periode->addItem(tr("Aujourd'hui"), 0);
        m_periode->addItem(tr("7 derniers jours"), 7);
        m_periode->addItem(tr("30 derniers jours"), 30);
        m_periode->addItem(tr("60 derniers jours (tout)"), 60);
        m_periode->setCurrentIndex(1);
        m_compte = new QLabel;
        auto *haut = new QHBoxLayout;
        haut->addWidget(m_recherche);
        haut->addWidget(m_periode);
        haut->addWidget(m_compte, 1);

        auto *filtres = new QGridLayout;
        filtres->addWidget(new QLabel(tr("Afficher :")), 0, 0);
        for (int i = 0; i < NB_PARTIES; ++i) {
            m_parties[i] = new QCheckBox(nomDePartie(i));
            m_parties[i]->setChecked(true);
            filtres->addWidget(m_parties[i], i / 4, 1 + i % 4);
            connect(m_parties[i], &QCheckBox::toggled, this, [this] { remplir(); });
        }
        m_detail = new QCheckBox(tr("Détail technique"));
        m_erreurs = new QCheckBox(tr("Erreurs seulement"));
        filtres->addWidget(m_detail, 0, 5);
        filtres->addWidget(m_erreurs, 1, 5);
        filtres->setColumnStretch(6, 1);

        m_liste = new QTreeWidget;
        m_liste->setHeaderLabels({tr("Date"), tr("Partie"), tr("Ce qui s'est passé")});
        m_liste->setRootIsDecorated(false);
        m_liste->setUniformRowHeights(true);
        m_liste->setAlternatingRowColors(true);
        m_liste->header()->setStretchLastSection(true);
        m_liste->setColumnWidth(0, em * 11);
        m_liste->setColumnWidth(1, em * 10);
        m_details = new QPlainTextEdit;
        m_details->setReadOnly(true);
        m_details->setFixedHeight(fontMetrics().height() * 6);

        m_depannage = new QCheckBox(tr("Mode dépannage : noter aussi le détail technique (jusqu'à la fermeture de %1)").arg(lg.nom));
        m_depannage->setChecked(detail());
        auto *note = new QLabel(tr("Gardé %1 jours, %2 Mo au plus. Aucun chemin, nom de fichier, adresse, nom d'utilisateur ni nom de PC "
                                   "n'y est écrit : un rapport peut être envoyé tel quel.")
                                    .arg(JOURS_GARDES)
                                    .arg(TAILLE_MAX / (1024 * 1024)));
        note->setWordWrap(true);
        note->setEnabled(false);

        auto *signaler = new QPushButton(tr("Signaler un bug…"));
        signaler->setDefault(true);
        auto *copier = new QPushButton(tr("Copier les lignes affichées"));
        auto *dossierB = new QPushButton(tr("Ouvrir le dossier"));
        auto *fermer = new QPushButton(tr("Fermer"));
        auto *boutons = new QHBoxLayout;
        boutons->addWidget(signaler);
        boutons->addWidget(copier);
        boutons->addWidget(dossierB);
        boutons->addStretch();
        boutons->addWidget(fermer);

        auto *v = new QVBoxLayout(this);
        v->addLayout(haut);
        v->addLayout(filtres);
        v->addWidget(m_liste, 1);
        v->addWidget(m_details);
        v->addWidget(m_depannage);
        v->addWidget(note);
        v->addLayout(boutons);

        connect(m_recherche, &QLineEdit::textChanged, this, [this] { remplir(); });
        connect(m_periode, &QComboBox::currentIndexChanged, this, [this] { remplir(); });
        connect(m_detail, &QCheckBox::toggled, this, [this] { remplir(); });
        connect(m_erreurs, &QCheckBox::toggled, this, [this] { remplir(); });
        connect(m_liste, &QTreeWidget::currentItemChanged, this, [this] { montrer(); });
        connect(m_depannage, &QCheckBox::toggled, this, [this](bool oui) {
            if (oui == detail())
                return;
            detail(oui);
            ecrire(Partie::Programme, Niveau::Info, oui ? "Mode dépannage activé" : "Mode dépannage arrêté");
            if (oui) {
                noterEnvironnement();
                m_detail->setChecked(true);
            }
        });
        connect(signaler, &QPushButton::clicked, this, [this] { signalerBug(); });
        connect(copier, &QPushButton::clicked, this, [this] {
            QStringList t;
            for (const Ligne &l : visibles())
                t << format(l);
            QApplication::clipboard()->setText(t.join(QStringLiteral("\r\n")));
        });
        connect(dossierB, &QPushButton::clicked, this, [] { ouvrirDossier(); });
        connect(fermer, &QPushButton::clicked, this, &QDialog::close);
        auto *chercher = new QShortcut(QKeySequence::Find, this);
        connect(chercher, &QShortcut::activated, m_recherche, [this] { m_recherche->setFocus(); m_recherche->selectAll(); });

        m_suivi = new QTimer(this);
        connect(m_suivi, &QTimer::timeout, this, [this] { suivre(); });
        montrer();
        // lecture de tous les jours gardés hors de la fenêtre (elle ne se fige pas)
        m_compte->setText(tr("Lecture du journal…"));
        QPointer<FenetreJournal> moi(this);
        const QString dossierJ = QString::fromStdWString(dossier());
        const QStringList debuts = lg.fichiers;
        QThread *fil = QThread::create([moi, dossierJ, debuts] {
            auto lu = std::make_shared<QList<Ligne>>();
            auto positions = std::make_shared<QMap<QString, qint64>>();
            for (const QFileInfo &f : QDir(dossierJ).entryInfoList({QStringLiteral("*.log")}, QDir::Files, QDir::Name)) {
                if (!fichierDuLogiciel(f.fileName(), debuts))
                    continue;
                QFile fichier(f.absoluteFilePath());
                if (!fichier.open(QIODevice::ReadOnly))
                    continue;
                const QByteArray tout = fichier.readAll();
                const qint64 fin = tout.lastIndexOf('\n') + 1;
                (*positions)[f.absoluteFilePath()] = fin;
                for (const QByteArray &b : tout.left(fin).split('\n')) {
                    Ligne l;
                    if (lire(QString::fromUtf8(b).trimmed(), l))
                        lu->append(l);
                }
            }
            std::stable_sort(lu->begin(), lu->end(), [](const Ligne &a, const Ligne &b) { return a.t < b.t; });
            QMetaObject::invokeMethod(qApp, [moi, lu, positions] {
                if (!moi)
                    return;
                moi->m_toutes = *lu;
                moi->m_positions = *positions;
                moi->remplir();
                moi->m_suivi->start(500);
            });
        });
        connect(fil, &QThread::finished, fil, &QObject::deleteLater);
        fil->start();
    }

private:
    QList<Ligne> visibles() const
    {
        const int jours = m_periode->currentData().toInt();
        const QDateTime depuis = jours == 0 ? QDateTime(QDate::currentDate(), QTime(0, 0)) : QDateTime::currentDateTime().addDays(-jours);
        const QString cherche = m_recherche->text().trimmed();
        QList<Ligne> r;
        for (const Ligne &l : m_toutes) {
            if (l.t < depuis || !m_parties[l.partie]->isChecked() || (l.niveau == 2 && !m_detail->isChecked()) ||
                (m_erreurs->isChecked() && l.niveau != 1))
                continue;
            if (!cherche.isEmpty() && !l.texte.contains(cherche, Qt::CaseInsensitive) &&
                !nomDePartie(l.partie).contains(cherche, Qt::CaseInsensitive))
                continue;
            r.append(l);
        }
        return r;
    }

    void remplir()
    {
        const QList<Ligne> v = visibles();
        const QDateTime choisie = m_liste->currentItem() ? m_liste->currentItem()->data(0, Qt::UserRole).toDateTime() : QDateTime();
        const QString texteChoisi = m_liste->currentItem() ? m_liste->currentItem()->text(2) : QString();
        m_liste->setUpdatesEnabled(false);
        m_liste->clear();
        QList<QTreeWidgetItem *> elements;
        int erreurs = 0;
        const QColor rouge(205, 92, 92);
        const QColor gris = palette().color(QPalette::PlaceholderText);
        QTreeWidgetItem *retrouve = nullptr;
        for (int i = int(v.size()) - 1; i >= 0 && elements.size() < 5000; --i) {
            const Ligne &l = v[i];
            auto *e = new QTreeWidgetItem({QLocale().toString(l.t, QLocale::ShortFormat) + l.t.toString(QStringLiteral(":ss")),
                                           nomDePartie(l.partie), l.texte});
            e->setData(0, Qt::UserRole, l.t);
            e->setData(1, Qt::UserRole, l.niveau);
            if (l.niveau == 1) {
                ++erreurs;
                for (int c = 0; c < 3; ++c) {
                    e->setForeground(c, rouge);
                    QFont f = e->font(c);
                    f.setBold(true);
                    e->setFont(c, f);
                }
            } else if (l.niveau == 2) {
                e->setForeground(2, gris);
            }
            if (!retrouve && l.t == choisie && l.texte == texteChoisi)
                retrouve = e;
            elements.append(e);
        }
        m_liste->addTopLevelItems(elements);
        if (retrouve)
            m_liste->setCurrentItem(retrouve);
        m_liste->setUpdatesEnabled(true);
        m_compte->setText(tr("%1 ligne(s), dont %2 erreur(s)").arg(elements.size()).arg(erreurs));
        montrer();
    }

    void montrer()
    {
        const QTreeWidgetItem *e = m_liste->currentItem();
        if (!e) {
            m_details->setPlainText(tr("Choisissez une ligne pour la voir en entier."));
            return;
        }
        const QDateTime t = e->data(0, Qt::UserRole).toDateTime();
        QString texte = e->text(2);
        texte.replace(QStringLiteral(" ⏎ "), QStringLiteral("\n"));
        m_details->setPlainText(QLocale().toString(t, QLocale::LongFormat) + QStringLiteral(" — ") + e->text(1) +
                                (e->data(1, Qt::UserRole).toInt() == 1 ? QStringLiteral(" — ") + tr("erreur") : QString()) +
                                QLatin1Char('\n') + texte);
    }

    // nouvelles lignes écrites par le logiciel et ses programmes à part (exportation, IA), par paquets
    void suivre()
    {
        QList<Ligne> nouvelles;
        for (const QFileInfo &f : QDir(QString::fromStdWString(dossier())).entryInfoList({QStringLiteral("*.log")}, QDir::Files)) {
            if (!fichierDuLogiciel(f.fileName(), m_lg.fichiers))
                continue;
            const QString chemin = f.absoluteFilePath();
            const qint64 deja = m_positions.value(chemin, 0);
            // taille lue sur le fichier ouvert : celle du dossier n'est pas à jour tant que le logiciel y écrit
            QFile fichier(chemin);
            if (!fichier.open(QIODevice::ReadOnly) || fichier.size() <= deja || !fichier.seek(deja))
                continue;
            const QByteArray suite = fichier.readAll();
            const qint64 fin = suite.lastIndexOf('\n') + 1;
            m_positions[chemin] = deja + fin;
            for (const QByteArray &b : suite.left(fin).split('\n')) {
                Ligne l;
                if (lire(QString::fromUtf8(b).trimmed(), l))
                    nouvelles.append(l);
            }
        }
        if (nouvelles.isEmpty())
            return;
        std::stable_sort(nouvelles.begin(), nouvelles.end(), [](const Ligne &a, const Ligne &b) { return a.t < b.t; });
        m_toutes.append(nouvelles);
        remplir();
    }

    void noterEnvironnement()
    {
        ecrire(Partie::Programme, Niveau::Detail, "Système : %s", texteSysteme().c_str());
        for (const auto &[nom, valeur] : environnementComplet(m_lg))
            ecrireQ(Partie::Programme, Niveau::Detail, nom + QStringLiteral(" : ") + valeur);
        const QStringList r = m_lg.reglages ? m_lg.reglages() : QStringList();
        ecrireQ(Partie::Programme, Niveau::Detail,
                r.isEmpty() ? QStringLiteral("Réglages : ceux d'origine") : QStringLiteral("Réglages enregistrés : ") + r.join(QStringLiteral(" ; ")));
    }

    // Copie la fiche (lignes affichées, sinon les 30 dernières minutes) et ouvre la page « New issue » de GitHub.
    // Rien n'est envoyé par le logiciel.
    void signalerBug()
    {
        QList<Ligne> lignes = visibles();
        if (lignes.isEmpty()) {
            const QDateTime depuis = QDateTime::currentDateTime().addSecs(-30 * 60);
            for (const Ligne &l : m_toutes)
                if (l.t >= depuis)
                    lignes.append(l);
        }
        const int total = int(lignes.size());
        if (lignes.size() > MAX_LIGNES)
            lignes = lignes.mid(lignes.size() - MAX_LIGNES);
        const auto env = environnementComplet(m_lg);
        const QStringList reglages = m_lg.reglages ? m_lg.reglages() : QStringList();
        const QString complete = corps(m_lg, env, reglages, lignes, total, QString());
        QByteArray url = adresse(m_lg, complete);
        bool entiere = url.size() <= MAX_ADRESSE;
        if (!entiere) {
            const QString note = tr("Journal raccourci : seules les dernières lignes sont ici. La fiche complète est dans le presse-papiers : "
                                    "remplacez toute cette fiche en la collant avec Ctrl+V, avant de la remplir.");
            int bas = 0, haut = int(lignes.size());
            while (bas < haut) {
                const int milieu = (bas + haut + 1) / 2;
                if (adresse(m_lg, corps(m_lg, env, reglages, lignes.mid(lignes.size() - milieu), total, note)).size() <= MAX_ADRESSE)
                    bas = milieu;
                else
                    haut = milieu - 1;
            }
            url = adresse(m_lg, corps(m_lg, env, reglages, lignes.mid(lignes.size() - bas), total, note));
        }
        // essais : PIXANE_ESSAI_FICHE=<fichier> (avec PIXANE_REGLAGES) écrit la fiche et l'adresse, sans rien ouvrir
        if (const QString essai = qEnvironmentVariable("PIXANE_ESSAI_FICHE"); !essai.isEmpty() && qEnvironmentVariableIsSet("PIXANE_REGLAGES")) {
            QFile f(essai), u(essai + QStringLiteral(".url"));
            if (f.open(QIODevice::WriteOnly))
                f.write(complete.toUtf8());
            if (u.open(QIODevice::WriteOnly))
                u.write(url + (entiere ? "\nentiere\n" : "\nraccourcie\n"));
            return;
        }
        QString texte = tr("%1 va ouvrir la page « New issue » de GitHub avec une fiche de bug déjà préparée : l'environnement (version, "
                           "système, installation…), les réglages enregistrés et %2 ligne(s) du journal. Elle est aussi copiée dans le "
                           "presse-papiers.\n\nSur cette page : complétez le résumé, les étapes pour reproduire, le résultat obtenu et le "
                           "résultat attendu, cochez la fréquence, relisez la fiche, puis cliquez sur « Create ». Il faut un compte GitHub "
                           "(gratuit), et une Issue est visible par tous.\n\nRien n'est envoyé sans vous : vous voyez tout ce que vous envoyez.")
                            .arg(m_lg.nom)
                            .arg(lignes.size());
        if (!entiere)
            texte += QStringLiteral("\n\n") +
                     tr("La fiche est trop longue pour l'adresse de GitHub : seules les dernières lignes du journal seront dans la page. Pour "
                        "envoyer la fiche complète, remplacez tout le texte de la page en collant avec Ctrl+V, avant de la remplir.");
        if (QMessageBox::question(this, tr("Signaler un bug"), texte, QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok) != QMessageBox::Ok)
            return;
        QApplication::clipboard()->setText(complete);
        ecrire(Partie::Programme, Niveau::Info, "Rapport de bug copié, page GitHub ouverte");
        if (!QDesktopServices::openUrl(QUrl::fromEncoded(url)))
            QMessageBox::information(this, tr("Signaler un bug"),
                                     tr("Le navigateur ne s'est pas ouvert. La fiche est copiée : allez sur %1")
                                         .arg(QStringLiteral("https://github.com/") + m_lg.depot + QStringLiteral("/issues")));
    }

    Logiciel m_lg;
    QLineEdit *m_recherche;
    QComboBox *m_periode;
    QLabel *m_compte;
    QCheckBox *m_parties[NB_PARTIES];
    QCheckBox *m_detail, *m_erreurs, *m_depannage;
    QTreeWidget *m_liste;
    QPlainTextEdit *m_details;
    QTimer *m_suivi;
    QList<Ligne> m_toutes;
    QMap<QString, qint64> m_positions;
};

QPointer<FenetreJournal> g_fenetre;

} // namespace

void installerQt()
{
    qInstallMessageHandler(surMessageQt);
}

void chienDeGarde(int secondes)
{
    static bool lance = false;
    if (lance)
        return;
    lance = true;
    g_battement = GetTickCount64();
    auto *pouls = new QTimer(QCoreApplication::instance());
    QObject::connect(pouls, &QTimer::timeout, [] { g_battement = GetTickCount64(); });
    pouls->start(250);
    std::thread([secondes] {
        SetThreadDescription(GetCurrentThread(), L"chien de garde");
        bool fige = false;
        unsigned long long debutFige = 0, dernierTour = GetTickCount64(), tours = 0;
        double pause = 0;
        for (;;) {
            Sleep(1000);
            ++tours;
            const unsigned long long maintenant = GetTickCount64();
            if (maintenant - dernierTour > 5000)     // le PC sortait de veille : rien à reprocher à la fenêtre
                g_battement = maintenant;
            dernierTour = maintenant;
            const unsigned long long ecart = maintenant - g_battement;
            // mode dépannage : les petits blocages de la fenêtre (plus d'une seconde et demie), avec leur durée
            if (ecart > 1500) {
                pause = std::max(pause, ecart / 1000.0);
            } else if (pause > 0) {
                ecrire(Partie::Programme, Niveau::Detail, "Fenêtre figée pendant environ %.1f s", pause);
                pause = 0;
            }
            if (tours % 300 == 0 && detail())
                ecrire(Partie::Programme, Niveau::Detail, "Mémoire : %s utilisée, %d fils d'exécution",
                       memoireUtilisee().toUtf8().constData(), nombreDeFils());
            if (!fige && ecart > unsigned(secondes) * 1000) {
                fige = true;
                debutFige = g_battement;
                ecrire(Partie::Programme, Niveau::Erreur, "la fenêtre ne répond plus depuis %llu s", ecart / 1000);
                ecrirePiles("fenêtre figée");
            } else if (fige && ecart < 2000) {
                fige = false;
                ecrire(Partie::Programme, Niveau::Attention, "la fenêtre répond de nouveau, après %.1f s sans réponse",
                       (g_battement - debutFige) / 1000.0);
            }
        }
    }).detach();
}

void suivreActions(QWidget *fenetre)
{
    static Espion *espion = nullptr;
    if (!espion) {
        espion = new Espion(qApp);
        qApp->installEventFilter(espion);
    }
    for (QAction *a : fenetre->findChildren<QAction *>()) {
        if (a->property("jb_suivie").toBool() || a->isSeparator())
            continue;
        a->setProperty("jb_suivie", true);
        QObject::connect(a, &QAction::triggered, a, [a](bool coche) {
            if (!detail())
                return;
            QString t = sansEsperluette(a->text());
            if (t.isEmpty())
                t = a->objectName();
            if (a->isCheckable())
                t += coche ? QStringLiteral(" (oui)") : QStringLiteral(" (non)");
            const bool recent = QDateTime::currentMSecsSinceEpoch() - g_sourceT < 400;
            ecrireQ(Partie::Programme, Niveau::Detail,
                    QStringLiteral("Commande : %1 (%2)").arg(t, recent ? g_source : tr("autre")));
        });
    }
}

void ouvrirDossier()
{
    QDir().mkpath(QString::fromStdWString(dossier()));
    QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdWString(dossier())));
}

void ouvrirFenetre(QWidget *parent, const Logiciel &logiciel)
{
    if (!g_fenetre) {
        g_fenetre = new FenetreJournal(parent, logiciel);
        g_fenetre->show();
    }
    g_fenetre->raise();
    g_fenetre->activateWindow();
}

QStringList reglagesSimples()
{
    static const QRegularExpression interdit(
        QStringLiteral("geometr|etat|state|fenetre|position|dossier|chemin|recent|fichier|projet|dernier|splitter|colonne|"
                       "cle|jeton|token|mot|api|url|adresse|nom|texte|police|chaine|modele|piste|liste|favori|dock"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression choix(QStringLiteral("^[A-Za-z0-9_.\\-]{1,24}$"));
    QSettings s;
    QStringList r;
    for (const QString &cle : s.allKeys()) {
        if (cle.contains(interdit))
            continue;
        const QVariant v = s.value(cle);
        if (v.typeId() == QMetaType::QStringList) {
            r << QStringLiteral("%1 : %2 élément(s)").arg(cle).arg(v.toStringList().size());
            continue;
        }
        if (v.typeId() == QMetaType::QByteArray)
            continue;
        const QString t = v.toString();
        if (t.isEmpty() || !t.contains(choix))
            continue;
        r << cle + QStringLiteral(" = ") + t;
    }
    return r;
}

} // namespace jb
