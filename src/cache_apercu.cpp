#include "cache_apercu.h"
#include "exportation.h"

#include "dossiers.h"
#include "moteur.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QTimer>

#include <windows.h>

CacheApercu::CacheApercu(Moteur *moteur, QObject *parent)
    : QObject(parent)
    , m_moteur(moteur)
{
    m_attente = new QTimer(this);
    m_attente->setSingleShot(true);
    m_attente->setInterval(2500); // après une modification : attendre un peu (d'autres retouches suivent souvent)
    connect(m_attente, &QTimer::timeout, this, &CacheApercu::suivant);
    connect(m_moteur, &Moteur::montageChange, this, [this] {
        if (m_actif && !m_processus)
            m_attente->start();
    });
    connect(m_moteur, &Moteur::qualiteChangee, this, [this] {
        if (m_actif && !m_processus)
            m_attente->start();
    });
    connect(m_moteur, &Moteur::lectureChangee, this, [this](bool lecture) {
        if (m_actif && !lecture && !m_processus)
            m_attente->start();
    });
}

CacheApercu::~CacheApercu()
{
    m_actif = false;
    if (m_processus) {
        // un calcul fini juste maintenant préviendrait le moteur, déjà détruit (plantage à la fermeture)
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
    }
    QFile::remove(m_montage);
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
    if (!m_processus)
        suivant();
}

void CacheApercu::setEnAttente(bool oui)
{
    if (oui == m_enAttente)
        return;
    m_enAttente = oui;
    if (oui && m_processus) // un morceau en cours : arrêté (il sera refait plus tard)
        m_processus->kill();
    if (!oui && m_actif && !m_processus)
        m_attente->start();
}

void CacheApercu::arreter()
{
    m_actif = false;
    m_attente->stop();
    if (m_processus)
        m_processus->kill();
    emit avance(QString());
}

void CacheApercu::effacer()
{
    const bool etait = m_actif;
    arreter();
    if (m_processus)
        m_processus->waitForFinished(3000);
    m_moteur->lacherApercu(); // fichiers ouverts par la lecture : les relâcher d'abord
    QDir(dossiers::travail(QStringLiteral("apercu"))).removeRecursively();
    m_moteur->rafraichirApercu();
    m_actif = etait;
}

void CacheApercu::suivant()
{
    if (!m_actif || m_processus)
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
            if (fichier.isEmpty() || QFile::exists(fichier))
                continue;
            choisi = k;
            break;
        }
    if (choisi < 0) {
        emit avance(m_faits > 0 ? tr("Aperçu calculé : tous les passages chargés sont prêts.") : QString());
        return;
    }
    // le montage tel qu'il est maintenant (l'empreinte vient d'être calculée sur ce même état)
    m_montage = QDir(dossiers::travail(QStringLiteral("apercu"))).filePath(QStringLiteral("montage-en-cours.mlt"));
    // avec les copies allégées quand elles existent et que la qualité choisie le permet : l'aperçu calculé est petit (décoder la 4K prenait
    // presque tout le temps : 6,4 s → 0,85 s pour 4 s de montage, même image à l'écran)
    if (!m_moteur->enregistrerMontage(m_montage, false)) {
        emit avance(QString());
        return;
    }
    m_fichier = fichier;
    const int lm = m_moteur->longueurMorceau();
    const int debut = choisi * lm, fin = std::min(debut + lm, m_moteur->duree()) - 1;
    const QSize t = m_moteur->tailleApercuCalcule();
    m_processus = new QProcess(this);
    m_processus->setProgram(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"));
    // images JPEG (chacune se lit seule : sauts instantanés), son PCM
    m_processus->setArguments({m_montage, m_fichier + QStringLiteral(".part.mkv"),
                               QStringLiteral("morceau_debut=%1").arg(debut), QStringLiteral("morceau_fin=%1").arg(fin),
                               QStringLiteral("f=matroska"), QStringLiteral("vcodec=mjpeg"), m_moteur->qualiteAutomatique() ? QStringLiteral("qscale=3") : QStringLiteral("qscale=2"),
                               QStringLiteral("pix_fmt=yuvj420p"), QStringLiteral("color_range=pc"), // sans lui : noir à 16, un voile en lecture
                               QStringLiteral("acodec=pcm_s16le"),
                               QStringLiteral("width=%1").arg(t.width()), QStringLiteral("height=%1").arg(t.height())});
    // priorité basse : le montage reste fluide pendant le calcul
    m_processus->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= BELOW_NORMAL_PRIORITY_CLASS;
    });
    connect(m_processus, &QProcess::finished, this, &CacheApercu::termine);
    emit avance(tr("Calcul de l'aperçu : %n passage(s) chargé(s) restant(s)…", nullptr, restants()));
    m_processus->start();
    exportation::attacherAuLogiciel(m_processus->processId());
}

void CacheApercu::termine(int code)
{
    QProcess *p = m_processus;
    m_processus = nullptr;
    p->deleteLater();
    const QString part = m_fichier + QStringLiteral(".part.mkv");
    if (code == 0 && QFile(part).size() > 0) {
        QFile::remove(m_fichier);
        QFile::rename(part, m_fichier);
        ++m_faits;
        m_moteur->rafraichirApercu();
    } else {
        QFile::remove(part);
        if (m_actif && code != 0 && !m_enAttente) { // un morceau qui ne se calcule pas : ne pas boucler dessus
            m_actif = false;
            emit avance(tr("Le calcul de l'aperçu s'est arrêté (erreur %1).").arg(code));
            return;
        }
    }
    if (m_actif)
        QTimer::singleShot(50, this, &CacheApercu::suivant);
}
