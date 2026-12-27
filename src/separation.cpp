#include "separation.h"

#include "dossiers.h"
#include "pistes_son.h"
#include "modeles_ia.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>

namespace {
QString base(const QString &source)
{
    return dossiers::travail(QStringLiteral("voix")) + QLatin1Char('/') + pistesson::empreinte(source);
}
} // namespace

Separations &Separations::instance()
{
    static Separations *s = new Separations; // arrêté par arreter() à la fin du logiciel
    return *s;
}

QString Separations::fichier(const QString &source, const QString &mode)
{
    if (mode != QLatin1String("voix") && mode != QLatin1String("sans_voix"))
        return {};
    const QString f = base(source) + (mode == QLatin1String("voix") ? QStringLiteral("-voix.wav")
                                                                      : QStringLiteral("-musique.wav"));
    return QFileInfo(f).size() > 44 ? f : QString();
}

bool Separations::prete(const QString &source)
{
    return !fichier(source, QStringLiteral("voix")).isEmpty() && !fichier(source, QStringLiteral("sans_voix")).isEmpty();
}

void Separations::demander(const QString &source)
{
    if (source.isEmpty() || prete(source) || m_file.contains(source))
        return;
    m_file << source;
    if (!m_processus)
        suivant();
}

void Separations::arreter()
{
    m_file.clear();
    if (m_processus) {
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        delete m_processus;
        m_processus = nullptr;
    }
}

void Separations::suivant()
{
    if (m_file.isEmpty())
        return;
    const QString source = m_file.first();
    const QString b = base(source);
    // 1) le son seul du fichier, tel que MLT le joue (même début que dans le montage), en 44 100 Hz stéréo
    const QString montage = b + QStringLiteral("-son.mlt");
    m_entree = b + QStringLiteral("-son.wav");
    QFile f(montage);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString s = m_file.takeFirst();
        emit echec(s, tr("Le dossier de travail n'est pas accessible en écriture."));
        suivant();
        return;
    }
    f.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<mlt LC_NUMERIC=\"C\">\n"
                           "  <profile width=\"64\" height=\"36\" progressive=\"1\" sample_aspect_num=\"1\" "
                           "sample_aspect_den=\"1\" display_aspect_num=\"16\" display_aspect_den=\"9\" "
                           "frame_rate_num=\"25\" frame_rate_den=\"1\" colorspace=\"709\"/>\n"
                           "  <producer id=\"son\">\n"
                           "    <property name=\"resource\">%1</property>\n"
                           "    <property name=\"mlt_service\">avformat</property>\n"
                           "    <property name=\"video_index\">-1</property>\n%2"
                           "  </producer>\n</mlt>\n")
                .arg(QDir::toNativeSeparators(pistesson::fichier(source)).toHtmlEscaped(),
                     pistesson::piste(source) > 0 ? QStringLiteral("    <property name=\"astream\">%1</property>\n").arg(pistesson::piste(source))
                                                  : QString())
                .toUtf8());
    f.close();
    m_etape = 1;
    m_journal.clear();
    emit avancement(source, 0);
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &Separations::lireSortie);
    connect(m_processus, &QProcess::finished, this, [this](int code) { termine(code); });
    m_processus->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                       {montage, m_entree, QStringLiteral("f=wav"), QStringLiteral("acodec=pcm_s16le"),
                        QStringLiteral("ar=44100"), QStringLiteral("ac=2"), QStringLiteral("vn=1")});
}

void Separations::lireSortie()
{
    if (!m_processus || m_file.isEmpty())
        return;
    static const QRegularExpression export_(QStringLiteral("^progression (\\d+) (\\d+)"));
    static const QRegularExpression ia(QStringLiteral("^progression (\\d+)$"));
    while (m_processus->canReadLine()) {
        const QString ligne = QString::fromUtf8(m_processus->readLine()).trimmed();
        m_journal += ligne + QLatin1Char('\n');
        if (m_etape == 1) {
            const auto m = export_.match(ligne);
            if (m.hasMatch() && m.captured(2).toInt() > 0)
                emit avancement(m_file.first(), 5 * m.captured(1).toInt() / m.captured(2).toInt()); // 0 à 5 %
        } else {
            const auto m = ia.match(ligne);
            if (m.hasMatch())
                emit avancement(m_file.first(), 5 + m.captured(1).toInt() * 95 / 100);
        }
    }
}

void Separations::termine(int code)
{
    lireSortie();
    m_processus->deleteLater();
    m_processus = nullptr;
    if (m_file.isEmpty())
        return;
    const QString source = m_file.first();
    const QString b = base(source);
    if (m_etape == 1) {
        QFile::remove(b + QStringLiteral("-son.mlt"));
        if (code != 0 || QFileInfo(m_entree).size() <= 44) {
            QFile::remove(m_entree);
            m_file.removeFirst();
            emit echec(source, tr("Le son du fichier n'a pas pu être lu."));
            suivant();
            return;
        }
        // 2) la séparation
        m_etape = 2;
        m_processus = new QProcess(this);
        m_processus->setProcessChannelMode(QProcess::MergedChannels);
        connect(m_processus, &QProcess::readyReadStandardOutput, this, &Separations::lireSortie);
        connect(m_processus, &QProcess::finished, this, [this](int c) { termine(c); });
        m_processus->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"),
                           {QStringLiteral("separer"), m_entree, modelesia::chemin(modelesia::demucs()),
                            b + QStringLiteral("-voix.wav"), b + QStringLiteral("-musique.wav")});
        return;
    }
    QFile::remove(m_entree);
    m_file.removeFirst();
    if (code == 0 && prete(source)) {
        emit avancement(source, 100);
        emit pret(source);
    } else {
        QString detail = m_journal.trimmed().section(QLatin1Char('\n'), -1);
        if (detail.startsWith(QLatin1String("erreur modele")))
            detail = tr("Le modèle de séparation est illisible : retéléchargez-le dans Édition > Préférences > "
                        "Intelligence artificielle.");
        else if (detail.isEmpty() || detail.startsWith(QLatin1String("progression")))
            detail = tr("Le calcul s'est arrêté (mémoire insuffisante ?).");
        emit echec(source, detail);
    }
    suivant();
}
