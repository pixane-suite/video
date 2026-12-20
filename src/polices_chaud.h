// Polices installées pendant que Pixane Video tourne : les dossiers de polices de Windows (C:\Windows\Fonts et celui
// du compte, %LOCALAPPDATA%\Microsoft\Windows\Fonts) sont surveillés ; un fichier de police qui arrive est chargé tout
// de suite (QFontDatabase::addApplicationFont) et apparaît dans les listes « Police » sans redémarrer (même méthode
// que Pixane Photo).
#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>

class QFileSystemWatcher;

class SurveillancePolices : public QObject
{
    Q_OBJECT
public:
    explicit SurveillancePolices(QObject *parent = nullptr, const QStringList &dossiers = {});
    ~SurveillancePolices() override;
    QStringList verifier(); // charge les nouvelles polices ; renvoie leurs familles
    static SurveillancePolices *instance(); // celle de la fenêtre (nul dans les essais)

signals:
    void nouvelles(const QStringList &familles);

private:
    QSet<QString> fichiers() const;
    QStringList m_dossiers;
    QSet<QString> m_connus;
    QHash<QString, int> m_chargees; // fichier -> identifiant Qt (retiré si le fichier disparaît)
    QFileSystemWatcher *m_veille;
    QTimer m_attente;
};
