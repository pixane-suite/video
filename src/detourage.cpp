#include "detourage.h"

#include "dossiers.h"
#include "modeles_ia.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

namespace detourage {

QString cheminMasque(const QString &source)
{
    return dossiers::travail(QStringLiteral("detourage")) + QLatin1Char('/') + dossiers::empreinte(source)
           + QStringLiteral("-modnet.masque");
}

bool pret(const QString &source)
{
    return QFileInfo(cheminMasque(source)).size() > 40;
}

} // namespace detourage

FileDetourage::FileDetourage(QObject *parent)
    : QObject(parent)
{
}

FileDetourage::~FileDetourage()
{
    toutArreter();
}

bool FileDetourage::attendu(const QString &source) const
{
    return m_actuelle == source || m_file.contains(source);
}

int FileDetourage::restantes() const
{
    return int(m_file.size()) + (m_processus ? 1 : 0);
}

void FileDetourage::demander(const QString &source)
{
    if (source.isEmpty() || attendu(source))
        return;
    if (detourage::pret(source)) {
        emit pret(source);
        return;
    }
    m_file << source;
    emit avance();
    suivante();
}

void FileDetourage::suivante()
{
    if (m_processus || m_file.isEmpty())
        return;
    m_actuelle = m_file.takeFirst();
    m_pourcent = 0;
    m_journal.clear();
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_processus && m_processus->canReadLine()) {
            const QString ligne = QString::fromUtf8(m_processus->readLine()).trimmed();
            m_journal += ligne + QLatin1Char('\n');
            if (ligne.startsWith(QLatin1String("progression "))) {
                m_pourcent = ligne.mid(12).toInt();
                emit avance();
            }
        }
    });
    connect(m_processus, &QProcess::finished, this, [this](int code) { termine(code); });
    m_processus->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
                       {QStringLiteral("detourer"), m_actuelle, modelesia::chemin(modelesia::modnet()),
                        detourage::cheminMasque(m_actuelle)});
    emit avance();
}

void FileDetourage::termine(int code)
{
    const QString source = m_actuelle;
    if (m_processus) {
        m_processus->deleteLater();
        m_processus = nullptr;
    }
    m_actuelle.clear();
    m_pourcent = 0;
    if (code == 0 && detourage::pret(source))
        emit pret(source);
    else
        emit echec(source, m_journal.trimmed().section(QLatin1Char('\n'), -1));
    emit avance();
    suivante();
}

void FileDetourage::toutArreter()
{
    m_file.clear();
    if (m_processus) {
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        delete m_processus;
        m_processus = nullptr;
    }
    m_actuelle.clear();
    m_pourcent = 0;
    emit avance();
}
