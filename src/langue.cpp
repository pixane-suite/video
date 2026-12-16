#include "langue.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTranslator>

#include <algorithm>

namespace langue {

namespace {

QString tr(const char *texte)
{
    return QCoreApplication::translate("langue", texte);
}

QString g_actuelle = QStringLiteral("fr");
// texte affiché (sans « & ») -> texte français d'origine : retenu à chaque traduction (langue::francais)
QHash<QString, QString> g_sources;

QString sansEsperluette(QString t)
{
    t.remove(QRegularExpression(QStringLiteral("&(?!&)")));
    return t.replace(QStringLiteral("&&"), QStringLiteral("&"));
}

QHash<QString, QString> lireJson(const QString &fichier)
{
    QHash<QString, QString> r;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64 * 1024 * 1024)
        return r;
    const QJsonObject objet = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = objet.begin(); it != objet.end(); ++it)
        if (it.value().isString())
            r.insert(it.key(), it.value().toString());
    return r;
}

// Traducteur qui lit nos textes (le contexte Qt est ignoré : la clé est le texte français).
// Vide = pas de traduction : Qt demande au traducteur suivant (l'anglais), puis garde le français.
class TraducteurJson : public QTranslator
{
public:
    explicit TraducteurJson(QHash<QString, QString> textes, QObject *parent)
        : QTranslator(parent), m_textes(std::move(textes))
    {
    }

    bool isEmpty() const override { return m_textes.isEmpty(); }

    QString translate(const char *, const char *source, const char *precision, int) const override
    {
        QString cle = QString::fromUtf8(source);
        if (precision && *precision)
            cle += QLatin1Char('|') + QString::fromUtf8(precision);
        const QString t = m_textes.value(cle);
        if (!t.isEmpty())
            g_sources.insert(sansEsperluette(t), sansEsperluette(QString::fromUtf8(source)));
        return t;
    }

private:
    QHash<QString, QString> m_textes;
};

QLocale localeDe(const QString &code)
{
    return QLocale(QString(code).replace(QLatin1Char('-'), QLatin1Char('_')));
}

// Codes des fichiers livrés (ressources :/langues) et des traductions en essai.
QStringList codesLivres()
{
    QStringList r;
    for (const QString &f : QDir(QStringLiteral(":/langues")).entryList({QStringLiteral("*.json")}, QDir::Files))
        r << f.chopped(5);
    return r;
}

QStringList codesEssais()
{
    QStringList r;
    for (const QString &f : QDir(dossierEssais()).entryList({QStringLiteral("*.json")}, QDir::Files)) {
        const QString code = f.chopped(5);
        if (codeValable(code) && code != QLatin1String("fr") && code != QLatin1String("en"))
            r << code;
    }
    return r;
}

QHash<QString, QString> chargerLivre(const QString &code)
{
    return nettoyer(lireJson(QStringLiteral(":/langues/%1.json").arg(code)));
}

QHash<QString, QString> chargerEssai(const QString &code)
{
    if (code == QLatin1String("fr") || code == QLatin1String("en") || !codeValable(code))
        return {};
    return nettoyer(lireJson(fichierEssai(code)));
}

QStringList reperes(const QString &texte)
{
    static const QRegularExpression re(QStringLiteral("%(?:L?(\\d{1,2})|n)"));
    QSet<QString> s;
    auto it = re.globalMatch(texte);
    while (it.hasNext()) {
        const auto m = it.next();
        s.insert(m.captured(1).isEmpty() ? QStringLiteral("n") : QString::number(m.captured(1).toInt()));
    }
    QStringList l(s.begin(), s.end());
    l.sort();
    return l;
}

} // namespace

bool codeValable(const QString &code)
{
    static const QRegularExpression forme(QStringLiteral("^[a-z]{2,3}(-[A-Z]{2})?$"));
    if (!forme.match(code).hasMatch())
        return false;
    const QLocale loc = localeDe(code);
    if (loc.language() == QLocale::C || loc.language() == QLocale::AnyLanguage)
        return false;
    if (QLocale::languageToCode(loc.language()) != code.section(QLatin1Char('-'), 0, 0)
        && QLocale::languageToCode(loc.language(), QLocale::ISO639Part2) != code.section(QLatin1Char('-'), 0, 0))
        return false;
    const QString region = code.section(QLatin1Char('-'), 1);
    return region.isEmpty() || QLocale::territoryToCode(loc.territory()) == region;
}

QString nom(const QString &code)
{
    if (code == QLatin1String("fr"))
        return QStringLiteral("Français");
    if (code == QLatin1String("en"))
        return QStringLiteral("English");
    const QLocale loc = localeDe(code);
    QString n = loc.nativeLanguageName();
    if (n.isEmpty())
        return code;
    n = n.left(1).toUpper() + n.mid(1);
    if (code.contains(QLatin1Char('-')) && !loc.nativeTerritoryName().isEmpty())
        n += QStringLiteral(" (%1)").arg(loc.nativeTerritoryName());
    return n;
}

QList<Info> disponibles()
{
    QList<Info> r{{QStringLiteral("fr"), nom(QStringLiteral("fr")), 100, false},
                  {QStringLiteral("en"), nom(QStringLiteral("en")), 100, false}};
    const QStringList essais = codesEssais();
    QStringList tous = codesLivres() + essais;
    tous.removeDuplicates();
    std::sort(tous.begin(), tous.end());
    for (const QString &code : tous) {
        if (code == QLatin1String("fr") || code == QLatin1String("en") || !codeValable(code))
            continue;
        const bool essai = essais.contains(code);
        const QHash<QString, QString> textes = essai ? chargerEssai(code) : chargerLivre(code);
        if (textes.isEmpty())
            continue;
        r.append({code, nom(code), pourcent(textes), essai});
    }
    return r;
}

QStringList codes()
{
    QStringList r;
    for (const Info &l : disponibles())
        r << l.code;
    return r;
}

QString libelle(const Info &l)
{
    QString t = l.nom;
    if (l.pourcent < 100)
        t += QStringLiteral(" — %1 %").arg(l.pourcent);
    if (l.essai)
        t += tr(" (traduction en essai)");
    return t;
}

QList<Info> languesATraduire()
{
    QSet<QString> vus;
    QList<Info> r;
    auto ajouter = [&](const QString &code) {
        if (code == QLatin1String("fr") || code == QLatin1String("en") || vus.contains(code) || !codeValable(code))
            return;
        const QString n = nom(code);
        if (n == code)
            return;
        vus.insert(code);
        r.append({code, n, 0, false});
    };
    for (int l = QLocale::Abkhazian; l <= QLocale::LastLanguage; ++l)
        ajouter(QLocale::languageToCode(static_cast<QLocale::Language>(l), QLocale::ISO639Part1));
    for (const char *c : {"pt-BR", "zh-CN", "zh-TW", "es-MX", "fr-CA"})
        ajouter(QString::fromLatin1(c));
    std::sort(r.begin(), r.end(), [](const Info &a, const Info &b) {
        return QString::localeAwareCompare(a.nom, b.nom) < 0;
    });
    return r;
}

QString langueSysteme()
{
    const QStringList dispo = codes();
    const QLocale sys = QLocale::system();
    const QString complet = sys.name().replace(QLatin1Char('_'), QLatin1Char('-'));
    if (dispo.contains(complet))
        return complet;
    const QString code = complet.section(QLatin1Char('-'), 0, 0).toLower();
    return dispo.contains(code) ? code : QStringLiteral("en");
}

QString installer(QCoreApplication &app, const QString &reglage)
{
    const QStringList dispo = codes();
    const QString code = (reglage.isEmpty() || reglage == AUTO || !dispo.contains(reglage)) ? langueSysteme() : reglage;
    g_actuelle = code;
    QLocale::setDefault(localeDe(code));
    if (code != QLatin1String("fr")) {
        // l'anglais d'abord : Qt demande au dernier installé, puis aux précédents (texte absent -> anglais)
        app.installTranslator(new TraducteurJson(anglais(), &app));
        if (code != QLatin1String("en"))
            app.installTranslator(new TraducteurJson(charger(code), &app));
    }
    // textes fournis par Qt (boutons Oui / Non / Annuler, menu clic droit des champs…)
    // (« qt_fr.qm » est installé à côté du programme par windeployqt ; « qtbase_fr.qm » dans Qt lui-même)
    auto *qt = new QTranslator(&app);
    const QString dossier = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    const QString qtCode = QString(code).replace(QLatin1Char('-'), QLatin1Char('_'));
    if (qt->load(QStringLiteral("qt_%1").arg(qtCode), dossier) || qt->load(QStringLiteral("qtbase_%1").arg(qtCode), dossier)
        || qt->load(QStringLiteral("qtbase_%1").arg(qtCode.section(QLatin1Char('_'), 0, 0)), dossier))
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

const QHash<QString, QString> &anglais()
{
    static const QHash<QString, QString> textes = lireJson(QStringLiteral(":/langues/en.json"));
    return textes;
}

QHash<QString, QString> charger(const QString &code)
{
    if (code == QLatin1String("en"))
        return anglais();
    QHash<QString, QString> t = chargerEssai(code);
    return t.isEmpty() ? chargerLivre(code) : t;
}

bool memesReperes(const QString &francais, const QString &traduit)
{
    return reperes(francais.section(QLatin1Char('|'), 0, 0)) == reperes(traduit);
}

QHash<QString, QString> nettoyer(const QHash<QString, QString> &textes)
{
    QHash<QString, QString> r;
    const QHash<QString, QString> &en = anglais();
    for (auto it = textes.begin(); it != textes.end(); ++it) {
        const QString &cle = it.key();
        if (!en.contains(cle) || it.value().trimmed().isEmpty() || !memesReperes(cle, it.value()))
            continue;
        const QString fr = cle.section(QLatin1Char('|'), 0, 0);
        qsizetype debut = 0;
        while (debut < fr.size() && fr.at(debut).isSpace())
            ++debut;
        qsizetype fin = fr.size();
        while (fin > debut && fr.at(fin - 1).isSpace())
            --fin;
        r.insert(cle, fr.left(debut) + it.value().trimmed() + fr.mid(fin));
    }
    return r;
}

int pourcent(const QHash<QString, QString> &textes)
{
    const QHash<QString, QString> &en = anglais();
    if (en.isEmpty())
        return 0;
    qsizetype n = 0;
    for (auto it = en.begin(); it != en.end(); ++it)
        if (textes.contains(it.key()))
            ++n;
    return static_cast<int>(100 * n / en.size());
}

QString dossierEssais()
{
    QString base = qEnvironmentVariable("LOCALAPPDATA");
    if (base.isEmpty())
        base = QDir::homePath();
    return QDir::cleanPath(base + QStringLiteral("/Pixane/traductions/") + QCoreApplication::applicationName());
}

QString fichierEssai(const QString &code)
{
    return dossierEssais() + QLatin1Char('/') + code + QStringLiteral(".json");
}

} // namespace langue
