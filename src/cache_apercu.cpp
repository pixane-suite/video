#include "cache_apercu.h"
#include "exportation.h"

#include "dossiers.h"
#include "moteur.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QThread>
#include <QTimer>

#include <algorithm>

#include <windows.h>

CacheApercu::CacheApercu(Moteur *moteur, QObject *parent)
    : QObject(parent)
    , m_moteur(moteur)
{
    m_attente = new QTimer(this);
    m_attente->setSingleShot(true);
    m_attente->setInterval(800); // après une modification : attendre un peu (d'autres retouches suivent souvent)
    connect(m_attente, &QTimer::timeout, this, [this] {
        oublierPerimes(); // le montage a changé pendant un calcul : ne pas finir un passage qui ne servira plus
        suivant();
    });
    connect(m_moteur, &Moteur::montageChange, this, [this] {
        if (m_actif)
            m_attente->start();
    });
    connect(m_moteur, &Moteur::qualiteChangee, this, [this] {
        if (m_actif)
            m_attente->start();
    });
    connect(m_moteur, &Moteur::lectureChangee, this, [this](bool lecture) {
        if (m_actif && !lecture)
            m_attente->start();
    });
}

CacheApercu::~CacheApercu()
{
    m_actif = false;
    for (const Calcul &c : std::as_const(m_calculs)) {
        // un calcul fini juste maintenant préviendrait le moteur, déjà détruit (plantage à la fermeture)
        c.processus->disconnect(this);
        c.processus->kill();
        c.processus->waitForFinished(3000);
        QFile::remove(c.montage);
    }
}

// Passages calculés en même temps : deux si le processeur et la mémoire libre suffisent (chacun calcule déjà plusieurs
// images à la fois), sinon un seul.
int CacheApercu::ensemble() const
{
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof m;
    const double libre = GlobalMemoryStatusEx(&m) ? double(m.ullAvailPhys) / (1 << 30) : 0;
    const QSize t = m_moteur->tailleImage();
    const bool originaux4K = !m_moteur->copiesPourApercu() && t.height() > 1080; // images quatre fois plus lourdes
    return QThread::idealThreadCount() >= 8 && libre >= (originaux4K ? 8 : 4) ? 2 : 1;
}

void CacheApercu::annuler()
{
    for (const Calcul &c : std::as_const(m_calculs)) {
        c.processus->setProperty("annule", true);
        c.processus->kill();
    }
}

void CacheApercu::oublierPerimes()
{
    for (const Calcul &c : std::as_const(m_calculs))
        if (c.morceau >= m_moteur->nombreMorceaux() || m_moteur->fichierMorceau(c.morceau) != c.fichier) {
            c.processus->setProperty("annule", true);
            c.processus->kill();
        }
}

int CacheApercu::restants() const
{
    int n = 0;
    const QVector<bool> prets = m_moteur->morceauxPrets();
    for (int k = 0; k < m_moteur->nombreMorceaux(); ++k)
        if (m_moteur->morceauCharge(k) && !prets.value(k))
            ++n;
    return n;
}

qint64 CacheApercu::tailleDossier()
{
    qint64 t = 0;
    for (QDirIterator it(dossiers::travail(QStringLiteral("apercu")), QDir::Files); it.hasNext();) {
        it.next();
        t += it.fileInfo().size();
    }
    return t;
}

void CacheApercu::demarrer()
{
    m_actif = true;
    m_faits = 0;
    suivant();
}

void CacheApercu::setEnAttente(bool oui)
{
    if (oui == m_enAttente)
        return;
    m_enAttente = oui;
    if (oui) // les morceaux en cours : arrêtés (ils seront refaits plus tard)
        annuler();
    else if (m_actif)
        QTimer::singleShot(100, this, &CacheApercu::suivant); // les copies sont prêtes : tout de suite
}

void CacheApercu::arreter()
{
    m_actif = false;
    m_attente->stop();
    annuler();
    emit avance(QString());
}

void CacheApercu::effacer()
{
    const bool etait = m_actif;
    arreter();
    const QVector<Calcul> calculs = m_calculs; // « termine » retire de la liste
    for (const Calcul &c : calculs)
        c.processus->waitForFinished(3000);
    m_moteur->lacherApercu(); // fichiers ouverts par la lecture : les relâcher d'abord
    QDir(dossiers::travail(QStringLiteral("apercu"))).removeRecursively();
    m_moteur->rafraichirApercu();
    m_actif = etait;
}

void CacheApercu::suivant()
{
    if (!m_actif || m_calculs.size() >= ensemble())
        return;
    if (m_enAttente) { // copies allégées pas encore prêtes : on reprendra après (setEnAttente)
        emit avance(QString());
        return;
    }
    if (m_moteur->enLecture()) { // la lecture d'abord : on reprendra à l'arrêt
        emit avance(QString());
        return;
    }
    const QVector<bool> prets = m_moteur->morceauxPrets();
    // d'abord les morceaux près de la tête de lecture
    const int ici = m_moteur->position() / std::max(1, m_moteur->longueurMorceau());
    int choisi = -1;
    QString fichier;
    const int n = m_moteur->nombreMorceaux();
    for (int d = 0; d < n && choisi < 0; ++d)
        for (int k : {ici + d, ici - d - 1}) {
            if (k < 0 || k >= n || prets.value(k) || !m_moteur->morceauCharge(k))
                continue;
            fichier = m_moteur->fichierMorceau(k);
            if (fichier.isEmpty() || QFile::exists(fichier) || enCours(fichier))
                continue;
            choisi = k;
            break;
        }
    if (choisi < 0) {
        if (!m_calculs.isEmpty())
            return; // le dernier passage se termine
        emit avance(m_faits > 0 ? tr("Aperçu calculé : tous les passages chargés sont prêts.") : QString());
        return;
    }
    // le montage tel qu'il est maintenant (l'empreinte vient d'être calculée sur ce même état)
    Calcul c;
    c.morceau = choisi;
    c.fichier = fichier;
    c.montage = QDir(dossiers::travail(QStringLiteral("apercu"))).filePath(QStringLiteral("montage-en-cours-%1.mlt").arg(++m_numero));
    // avec les copies allégées quand elles existent et que la qualité choisie le permet : l'aperçu calculé est petit (décoder la 4K prenait
    // presque tout le temps : 6,4 s → 0,85 s pour 4 s de montage, même image à l'écran)
    if (!m_moteur->enregistrerMontage(c.montage, false)) {
        emit avance(QString());
        return;
    }
    const int lm = m_moteur->longueurMorceau();
    const int debut = choisi * lm, fin = std::min(debut + lm, m_moteur->duree()) - 1;
    const QSize t = m_moteur->tailleApercuCalcule();
    c.processus = new QProcess(this);
    QProcess *p = c.processus;
    p->setProgram(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"));
    // images JPEG (chacune se lit seule : sauts instantanés), son PCM
    p->setArguments({c.montage, c.fichier + QStringLiteral(".part.mkv"),
                               QStringLiteral("morceau_debut=%1").arg(debut), QStringLiteral("morceau_fin=%1").arg(fin),
                               QStringLiteral("f=matroska"), QStringLiteral("vcodec=mjpeg"), m_moteur->qualiteAutomatique() ? QStringLiteral("qscale=3") : QStringLiteral("qscale=2"),
                               QStringLiteral("pix_fmt=yuvj420p"), QStringLiteral("color_range=pc"), // sans lui : noir à 16, un voile en lecture
                               QStringLiteral("acodec=pcm_s16le"),
                               QStringLiteral("width=%1").arg(t.width()), QStringLiteral("height=%1").arg(t.height())});
    // priorité basse : le montage reste fluide pendant le calcul
    p->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= BELOW_NORMAL_PRIORITY_CLASS;
    });
    connect(p, &QProcess::finished, this, [this, p](int code) { termine(p, code); });
    m_calculs << c;
    emit avance(tr("Calcul de l'aperçu : %n passage(s) chargé(s) restant(s)…", nullptr, restants()));
    p->start();
    exportation::attacherAuLogiciel(p->processId());
    if (m_calculs.size() < ensemble())
        QTimer::singleShot(0, this, &CacheApercu::suivant);
}

bool CacheApercu::enCours(const QString &fichier) const
{
    return std::any_of(m_calculs.cbegin(), m_calculs.cend(), [&](const Calcul &c) { return c.fichier == fichier; });
}

void CacheApercu::termine(QProcess *p, int code)
{
    const auto ici = std::find_if(m_calculs.cbegin(), m_calculs.cend(), [p](const Calcul &c) { return c.processus == p; });
    if (ici == m_calculs.cend())
        return;
    const QString fichier = ici->fichier;
    QFile::remove(ici->montage);
    m_calculs.erase(ici);
    const bool annule = p->property("annule").toBool();
    p->deleteLater();
    const QString part = fichier + QStringLiteral(".part.mkv");
    if (!annule && code == 0 && QFile(part).size() > 0) {
        QFile::remove(fichier);
        QFile::rename(part, fichier);
        ++m_faits;
        m_moteur->rafraichirApercu();
    } else {
        QFile::remove(part);
        if (m_actif && code != 0 && !m_enAttente && !annule) { // un morceau qui ne se calcule pas : ne pas boucler dessus
            m_actif = false;
            annuler();
            emit avance(tr("Le calcul de l'aperçu s'est arrêté (erreur %1).").arg(code));
            return;
        }
    }
    if (m_actif)
        QTimer::singleShot(50, this, &CacheApercu::suivant);
}
