#include "langue.h"

#include <QApplication>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QTranslator>

namespace langue {

namespace {

QString g_actuelle = QStringLiteral("fr");
// texte affiché (sans « & ») -> texte français d'origine : retenu à chaque traduction (langue::francais)
QHash<QString, QString> g_sources;

QString sansEsperluette(QString t)
{
    t.remove(QRegularExpression(QStringLiteral("&(?!&)")));
    return t.replace(QStringLiteral("&&"), QStringLiteral("&"));
}

// Traducteur qui lit notre fichier json (le contexte Qt est ignoré : la clé est le texte français).
class TraducteurJson : public QTranslator
{
public:
    bool charger(const QString &fichier)
    {
        QFile f(fichier);
        if (!f.open(QIODevice::ReadOnly))
            return false;
        const QJsonObject objet = QJsonDocument::fromJson(f.readAll()).object();
        for (auto it = objet.begin(); it != objet.end(); ++it)
            m_textes.insert(it.key(), it.value().toString());
        return !m_textes.isEmpty();
    }

    bool isEmpty() const override { return m_textes.isEmpty(); }

    QString translate(const char *, const char *source, const char *precision, int) const override
    {
        QString cle = QString::fromUtf8(source);
        if (precision && *precision)
            cle += QLatin1Char('|') + QString::fromUtf8(precision);
        const QString t = m_textes.value(cle); // vide = pas de traduction : Qt garde le français
        if (!t.isEmpty())
            g_sources.insert(sansEsperluette(t), sansEsperluette(QString::fromUtf8(source)));
        return t;
    }

private:
    QHash<QString, QString> m_textes;
};

} // namespace

QStringList codes()
{
    return {QStringLiteral("fr"), QStringLiteral("en")};
}

QString nom(const QString &code)
{
    if (code == QLatin1String("fr"))
        return QStringLiteral("Français");
    if (code == QLatin1String("en"))
        return QStringLiteral("English");
    return code;
}

QString langueSysteme()
{
    const QString code = QLocale::system().name().section(QLatin1Char('_'), 0, 0).toLower();
    return codes().contains(code) ? code : QStringLiteral("en");
}

QString installer(QApplication &app, const QString &reglage)
{
    const QString code = (reglage.isEmpty() || reglage == AUTO || !codes().contains(reglage)) ? langueSysteme()
                                                                                              : reglage;
    g_actuelle = code;
    QLocale::setDefault(QLocale(code));
    if (code != QLatin1String("fr")) {
        auto *nos = new TraducteurJson;
        nos->setParent(&app);
        if (nos->charger(QStringLiteral(":/langues/%1.json").arg(code)))
            app.installTranslator(nos);
    }
    // textes fournis par Qt (boutons Oui / Non / Annuler, menu clic droit des champs…)
    // (« qt_fr.qm » est installé à côté du programme par windeployqt ; « qtbase_fr.qm » dans Qt lui-même)
    auto *qt = new QTranslator(&app);
    const QString dossier = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (qt->load(QStringLiteral("qt_%1").arg(code), dossier) || qt->load(QStringLiteral("qtbase_%1").arg(code), dossier))
        app.installTranslator(qt);
    return code;
}

QString actuelle()
{
    return g_actuelle;
}

QString francais(const QString &affiche)
{
    if (g_actuelle == QLatin1String("fr"))
        return affiche;
    return g_sources.value(affiche, affiche);
}

} // namespace langue
