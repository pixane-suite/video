#include "polices_chaud.h"

#include <QDir>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QStandardPaths>

SurveillancePolices::SurveillancePolices(QObject *parent, const QStringList &dossiers)
    : QObject(parent)
{
    QStringList l = dossiers;
    if (l.isEmpty())
        l << QDir(qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows"))).filePath(QStringLiteral("Fonts"))
          << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Microsoft/Windows/Fonts");
    for (const QString &d : std::as_const(l))
        if (QDir(d).exists())
            m_dossiers << QDir::cleanPath(d);
    m_connus = fichiers();
    m_veille = new QFileSystemWatcher(m_dossiers, this);
    m_attente.setSingleShot(true);
    m_attente.setInterval(1500); // l'installation copie puis inscrit : on attend qu'elle finisse
    connect(&m_attente, &QTimer::timeout, this, [this] { verifier(); });
    connect(m_veille, &QFileSystemWatcher::directoryChanged, this, [this] { m_attente.start(); });
}

QSet<QString> SurveillancePolices::fichiers() const
{
    QSet<QString> l;
    for (const QString &d : m_dossiers)
        for (const QFileInfo &f : QDir(d).entryInfoList({"*.ttf", "*.otf", "*.ttc", "*.otc"}, QDir::Files))
            l.insert(f.absoluteFilePath().toLower());
    return l;
}

QStringList SurveillancePolices::verifier()
{
    const QSet<QString> maintenant = fichiers();
    QStringList familles;
    for (const QString &f : maintenant - m_connus) {
        const int id = QFontDatabase::addApplicationFont(f);
        if (id >= 0) {
            m_chargees.insert(f, id);
            familles << QFontDatabase::applicationFontFamilies(id);
        }
    }
    for (const QString &f : m_connus - maintenant) // police retirée : retirée aussi d'ici (si chargée ici)
        if (m_chargees.contains(f))
            QFontDatabase::removeApplicationFont(m_chargees.take(f));
    m_connus = maintenant;
    familles.removeDuplicates();
    familles.sort(Qt::CaseInsensitive);
    if (!familles.isEmpty())
        emit nouvelles(familles);
    return familles;
}
