#include "proxys.h"

#include "dossiers.h"
#include "exportation.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QSettings>

#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace proxys {

QString mode()
{
    const QString m = QSettings().value("proxys/mode", "grandes").toString();
    return (m == QLatin1String("toutes") || m == QLatin1String("jamais")) ? m : QStringLiteral("grandes");
}

void setMode(const QString &m)
{
    QSettings().setValue("proxys/mode", m);
}

bool utile(const InfosMedia &infos)
{
    if (!infos.valide || infos.genre != QLatin1String("video") || infos.hauteur <= 0)
        return false;
    const QString m = mode();
    if (m == QLatin1String("jamais"))
        return false;
    return infos.hauteur > (m == QLatin1String("toutes") ? HAUTEUR : 1080);
}

QString fichier(const QString &source)
{
    // nom tiré du chemin, de la taille et de la date du fichier : une vidéo remplacée a une nouvelle copie
    const QFileInfo f(source);
    const QByteArray cle = (f.absoluteFilePath().toLower() + QLatin1Char('|') + QString::number(f.size())
                            + QLatin1Char('|') + QString::number(f.lastModified().toMSecsSinceEpoch()))
                               .toUtf8();
    const QString nom = QString::fromLatin1(QCryptographicHash::hash(cle, QCryptographicHash::Sha1).toHex().left(20));
    return dossiers::travail(QStringLiteral("proxys")) + QLatin1Char('/') + nom + QStringLiteral(".mkv");
}

bool prete(const QString &source)
{
    return QFileInfo(fichier(source)).size() > 0;
}

} // namespace proxys

FileProxys::FileProxys(QObject *parent)
    : QObject(parent)
{
}

FileProxys::~FileProxys()
{
    toutArreter();
}

void FileProxys::demander(const InfosMedia &infos)
{
    if (!proxys::utile(infos))
        return;
    if (proxys::prete(infos.chemin)) {
        emit prete(infos.chemin, proxys::fichier(infos.chemin));
        return;
    }
    if (m_actuelle.source == infos.chemin)
        return;
    for (const auto &d : std::as_const(m_file))
        if (d.source == infos.chemin)
            return;
    m_file << Demande{infos.chemin, infos.largeur, infos.hauteur, infos.ips > 0 ? infos.ips : 25};
    emit avance();
    if (!m_processus)
        suivante();
}

int FileProxys::restantes() const
{
    return m_file.size() + (m_processus ? 1 : 0);
}

void FileProxys::toutArreter()
{
    m_file.clear();
    if (m_processus) {
        QProcess *p = m_processus;
        m_processus = nullptr;
        p->disconnect(this);
        p->kill();
        p->waitForFinished(3000);
        p->deleteLater();
        QFile::remove(m_partiel);
        QFile::remove(m_montage);
    }
    m_actuelle = {};
    m_pourcent = 0;
    emit avance();
}

void FileProxys::suivante()
{
    if (m_file.isEmpty()) {
        m_actuelle = {};
        emit avance();
        return;
    }
    m_actuelle = m_file.takeFirst();
    m_pourcent = 0;
    const QString copie = proxys::fichier(m_actuelle.source);
    m_partiel = copie.left(copie.size() - 4) + QStringLiteral(".partiel.mkv");
    m_montage = copie.left(copie.size() - 4) + QStringLiteral(".mlt");

    // petit montage MLT : le fichier seul, à 540 lignes, à la cadence du fichier
    const int h = proxys::HAUTEUR;
    int l = int(std::lround(h * double(m_actuelle.largeur) / std::max(1, m_actuelle.hauteur)));
    l -= l % 2;
    int num = int(std::lround(m_actuelle.ips)), den = 1;
    if (std::abs(m_actuelle.ips - num) > 0.001) { // 23,976, 29,97…
        num = int(std::lround(m_actuelle.ips * 1001));
        den = 1001;
    }
    QFile f(m_montage);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        termine(false);
        return;
    }
    f.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<mlt LC_NUMERIC=\"C\">\n"
                           "  <profile width=\"%1\" height=\"%2\" progressive=\"1\" sample_aspect_num=\"1\" "
                           "sample_aspect_den=\"1\" display_aspect_num=\"%1\" display_aspect_den=\"%2\" "
                           "frame_rate_num=\"%3\" frame_rate_den=\"%4\" colorspace=\"709\"/>\n"
                           "  <producer id=\"source\">\n    <property name=\"resource\">%5</property>\n"
                           "    <property name=\"audio_index\">-1</property>\n  </producer>\n</mlt>\n")
                .arg(l)
                .arg(h)
                .arg(num)
                .arg(den)
                .arg(m_actuelle.source.toHtmlEscaped())
                .toUtf8());
    f.close();

    // sans le son (l'aperçu lit le son dans l'original) ; images clés rapprochées pour se déplacer vite
    QStringList proprietes = {"f=matroska", "an=1"};
    if (exportation::nvencDisponible())
        proprietes << "vcodec=h264_nvenc" << "preset=p1" << "rc=vbr" << "cq=30" << "vb=0" << "g=12" << "bf=0";
    else
        proprietes << "vcodec=mjpeg" << "qscale=6" << "pix_fmt=yuvj422p";

    m_processus = new QProcess(this);
#ifdef Q_OS_WIN
    m_processus->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= IDLE_PRIORITY_CLASS | CREATE_NO_WINDOW; // le montage reste prioritaire
    });
#endif
    connect(m_processus, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_processus && m_processus->canReadLine()) {
            const QStringList mots = QString::fromUtf8(m_processus->readLine()).trimmed().split(QLatin1Char(' '));
            if (mots.size() == 3 && mots[0] == QLatin1String("progression") && mots[2].toInt() > 0) {
                m_pourcent = std::clamp(mots[1].toInt() * 100 / mots[2].toInt(), 0, 100);
                emit avance();
            }
        }
    });
    connect(m_processus, &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus statut) { termine(statut == QProcess::NormalExit && code == 0); });
    connect(m_processus, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            termine(false);
    });
    QFile::remove(m_partiel);
    m_processus->start(exportation::programme(), QStringList{m_montage, m_partiel} + proprietes);
    emit avance();
}

void FileProxys::termine(bool ok)
{
    if (m_processus) {
        m_processus->deleteLater();
        m_processus = nullptr;
    }
    const QString copie = proxys::fichier(m_actuelle.source);
    QFile::remove(m_montage);
    if (ok && QFileInfo(m_partiel).size() > 0) {
        QFile::remove(copie);
        if (QFile::rename(m_partiel, copie))
            emit prete(m_actuelle.source, copie);
    } else {
        QFile::remove(m_partiel); // copie ratée : l'aperçu continue avec l'original
    }
    suivante();
}
