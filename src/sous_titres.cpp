#include "sous_titres.h"

#include "dossiers.h"

#include "moteur.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>
#include <QStringDecoder>

#include <algorithm>
#include <cmath>

#ifndef PIXANE_VERSION
#define PIXANE_VERSION "essai"
#endif

namespace {
QString tr(const char *texte)
{
    return QCoreApplication::translate("soustitres", texte);
}
} // namespace

namespace soustitres {

QString dossierModeles()
{
    return modelesia::dossier();
}

QString cheminModele()
{
    return modelesia::chemin(modelesia::whisper());
}

qint64 tailleModele()
{
    return modelesia::whisper().taille;
}

bool modeleInstalle()
{
    return modelesia::installe(modelesia::whisper());
}

QVector<Langue> langues()
{
    // noms écrits dans leur propre langue (pas besoin de les traduire)
    return {{"auto", tr("Détecter automatiquement")},
            {"fr", QStringLiteral("Français")},
            {"en", QStringLiteral("English")},
            {"de", QStringLiteral("Deutsch")},
            {"es", QStringLiteral("Español")},
            {"it", QStringLiteral("Italiano")},
            {"pt", QStringLiteral("Português")},
            {"nl", QStringLiteral("Nederlands")},
            {"pl", QStringLiteral("Polski")},
            {"cs", QStringLiteral("Čeština")},
            {"ro", QStringLiteral("Română")},
            {"hu", QStringLiteral("Magyar")},
            {"el", QStringLiteral("Ελληνικά")},
            {"sv", QStringLiteral("Svenska")},
            {"da", QStringLiteral("Dansk")},
            {"no", QStringLiteral("Norsk")},
            {"fi", QStringLiteral("Suomi")},
            {"ca", QStringLiteral("Català")},
            {"tr", QStringLiteral("Türkçe")},
            {"ru", QStringLiteral("Русский")},
            {"uk", QStringLiteral("Українська")},
            {"ar", QStringLiteral("العربية")},
            {"hi", QStringLiteral("हिन्दी")},
            {"vi", QStringLiteral("Tiếng Việt")},
            {"id", QStringLiteral("Bahasa Indonesia")},
            {"zh", QStringLiteral("中文")},
            {"ja", QStringLiteral("日本語")},
            {"ko", QStringLiteral("한국어")}};
}

// --- .srt

static int versImage(qint64 ms, double ips)
{
    return int(std::lround(ms * ips / 1000.0));
}

static QString temps(int image, double ips)
{
    const qint64 ms = qint64(std::llround(image * 1000.0 / ips));
    return QStringLiteral("%1:%2:%3,%4")
        .arg(ms / 3600000, 2, 10, QLatin1Char('0'))
        .arg(ms / 60000 % 60, 2, 10, QLatin1Char('0'))
        .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'))
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}

QVector<SousTitre> lireSrt(const QString &fichier, double ips, QString *erreur)
{
    QVector<SousTitre> st;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly)) {
        if (erreur)
            *erreur = tr("Impossible d'ouvrir le fichier.");
        return st;
    }
    const QByteArray octets = f.readAll();
    // UTF-8 le plus souvent ; sinon Windows-1252 (anciens fichiers)
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString texte = utf8.decode(octets);
    if (utf8.hasError())
        texte = QStringDecoder(QStringDecoder::System).decode(octets);
    texte.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    if (texte.startsWith(QChar(0xFEFF)))
        texte.remove(0, 1);

    static const QRegularExpression ligneTemps(
        QStringLiteral(R"((\d+):(\d\d):(\d\d)[,.](\d{1,3})\s*-->\s*(\d+):(\d\d):(\d\d)[,.](\d{1,3}))"));
    static const QRegularExpression balises(QStringLiteral("<[^>]*>|\\{\\\\[^}]*\\}"));
    const QStringList blocs = texte.split(QRegularExpression(QStringLiteral("\n\\s*\n")), Qt::SkipEmptyParts);
    for (const QString &bloc : blocs) {
        const QStringList lignes = bloc.split(QLatin1Char('\n'));
        for (int i = 0; i < lignes.size(); ++i) {
            const auto m = ligneTemps.match(lignes[i]);
            if (!m.hasMatch())
                continue;
            auto ms = [&m](int k) {
                QString milli = m.captured(k + 3);
                while (milli.size() < 3)
                    milli += QLatin1Char('0');
                return m.captured(k).toLongLong() * 3600000 + m.captured(k + 1).toLongLong() * 60000
                       + m.captured(k + 2).toLongLong() * 1000 + milli.toLongLong();
            };
            QStringList contenu;
            for (int j = i + 1; j < lignes.size(); ++j)
                if (!lignes[j].trimmed().isEmpty())
                    contenu << QString(lignes[j]).remove(balises).trimmed();
            SousTitre s{versImage(ms(1), ips), versImage(ms(5), ips), contenu.join(QLatin1Char('\n'))};
            if (s.fin <= s.debut)
                s.fin = s.debut + 1;
            if (!s.texte.isEmpty())
                st << s;
            break;
        }
    }
    std::sort(st.begin(), st.end(), [](const SousTitre &a, const SousTitre &b) { return a.debut < b.debut; });
    if (st.isEmpty() && erreur)
        *erreur = tr("Aucun sous-titre trouvé : ce n'est pas un fichier .srt.");
    return st;
}

bool ecrireSrt(const QString &fichier, const QVector<SousTitre> &st, double ips)
{
    QString texte;
    int n = 0;
    for (const SousTitre &s : st) {
        if (s.texte.trimmed().isEmpty())
            continue;
        texte += QString::number(++n) + QLatin1Char('\n') + temps(s.debut, ips) + QStringLiteral(" --> ")
                 + temps(s.fin, ips) + QLatin1Char('\n') + s.texte.trimmed() + QStringLiteral("\n\n");
    }
    QFile f(fichier);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(texte.toUtf8()) >= 0;
}

QVector<SousTitre> lireResultat(const QString &fichierJson, double ips, QString *langue)
{
    QVector<SousTitre> st;
    QFile f(fichierJson);
    if (!f.open(QIODevice::ReadOnly))
        return st;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (langue)
        *langue = o.value("langue").toString();
    for (const QJsonValue &v : o.value("segments").toArray()) {
        const QJsonObject s = v.toObject();
        SousTitre x{versImage(qint64(s.value("debut").toDouble()), ips), versImage(qint64(s.value("fin").toDouble()), ips),
                    s.value("texte").toString().trimmed()};
        if (x.texte.isEmpty())
            continue;
        for (const QJsonValue &m : s.value("mots").toArray()) {
            const QJsonArray a = m.toArray();
            const int d = versImage(qint64(a.at(0).toDouble()), ips), f = versImage(qint64(a.at(1).toDouble()), ips);
            x.mots << QPoint(d, std::max(d + 1, f));
        }
        x.fin = std::max(x.fin, x.debut + 1);
        // les temps des mots sont moins précis que ceux des phrases : ramenés dans le sous-titre, dans l'ordre
        int avant = x.debut;
        for (QPoint &m : x.mots) {
            const int d = std::clamp(m.x(), avant, x.fin - 1);
            m = QPoint(d, std::clamp(m.y(), d + 1, x.fin));
            avant = d;
        }
        st << x;
    }
    std::sort(st.begin(), st.end(), [](const SousTitre &a, const SousTitre &b) { return a.debut < b.debut; });
    // pas de chevauchement (un seul sous-titre à la fois sur leur piste)
    for (int i = 0; i + 1 < st.size(); ++i)
        st[i].fin = std::max(st[i].debut + 1, std::min(st[i].fin, st[i + 1].debut));
    return st;
}

QString simplifier(const QString &texte)
{
    const QString d = texte.normalized(QString::NormalizationForm_D);
    QString r;
    r.reserve(d.size());
    bool espace = true;
    for (const QChar c : d) {
        if (c.category() == QChar::Mark_NonSpacing)
            continue; // accents
        if (c.isLetterOrNumber()) {
            r += c.toLower();
            espace = false;
        } else if (c == QLatin1Char('\'') || c == QChar(0x2019)) {
            continue; // « l'homme » = « lhomme » des deux côtés : apostrophes sans effet
        } else if (!espace) {
            r += QLatin1Char(' ');
            espace = true;
        }
    }
    return r.trimmed();
}

QVector<Trouvaille> chercher(const QVector<SousTitre> &st, const QString &texte)
{
    QVector<Trouvaille> r;
    const QString cherche = simplifier(texte);
    if (cherche.isEmpty())
        return r;
    for (int i = 0; i < st.size(); ++i) {
        const SousTitre &s = st[i];
        // mots du sous-titre simplifiés, avec leur place dans le texte simplifié
        const QStringList mots = simplifier(s.texte).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const QString phrase = mots.join(QLatin1Char(' '));
        qsizetype de = 0;
        while ((de = phrase.indexOf(cherche, de)) >= 0) {
            Trouvaille t{s.debut, i};
            if (mots.size() == s.mots.size()) {
                const int n = int(phrase.left(de).count(QLatin1Char(' '))); // mot où commence la trouvaille
                t.position = s.mots[std::clamp(n, 0, int(s.mots.size()) - 1)].x();
            }
            if (r.isEmpty() || r.last().position != t.position)
                r << t;
            de += cherche.size();
        }
    }
    return r;
}

bool enregistrerParole(const QString &fichier, const QVector<SousTitre> &st, const QString &langue)
{
    QJsonArray a;
    for (const SousTitre &s : st) {
        QJsonArray mots;
        for (const QPoint &m : s.mots)
            mots.append(QJsonArray{m.x(), m.y()});
        a.append(QJsonObject{{"debut", s.debut}, {"fin", s.fin}, {"texte", s.texte}, {"mots", mots}});
    }
    QFile f(fichier);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(QJsonDocument(QJsonObject{{"langue", langue}, {"passages", a}}).toJson(QJsonDocument::Compact));
    return true;
}

QVector<SousTitre> lireParole(const QString &fichier, QString *langue)
{
    QVector<SousTitre> st;
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly))
        return st;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (langue)
        *langue = o.value("langue").toString();
    for (const QJsonValue &v : o.value("passages").toArray()) {
        const QJsonObject p = v.toObject();
        SousTitre s{p.value("debut").toInt(), p.value("fin").toInt(), p.value("texte").toString()};
        for (const QJsonValue &m : p.value("mots").toArray())
            s.mots << QPoint(m.toArray().at(0).toInt(), m.toArray().at(1).toInt());
        st << s;
    }
    return st;
}

QString empreinteMontage(Moteur &moteur)
{
    if (moteur.duree() <= 0)
        return {};
    const QString fichier = dossiers::travail(QStringLiteral("recherche")) + QStringLiteral("/montage.mlt");
    if (!moteur.enregistrerMontage(fichier))
        return {};
    QFile f(fichier);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromLatin1(QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha1).toHex().left(20));
}

QString fichierParole(const QString &empreinte)
{
    return dossiers::travail(QStringLiteral("recherche")) + QLatin1Char('/') + empreinte + QStringLiteral(".json");
}

QString programme()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe");
}

} // namespace soustitres

// ---------------------------------------------------------------------------------------------------------------

Transcription::Transcription(QObject *parent)
    : QObject(parent)
{
}

Transcription::~Transcription()
{
    annuler();
}

bool Transcription::enCours() const
{
    return m_processus != nullptr;
}

bool Transcription::demarrer(Moteur &moteur, const QString &langue, int lettres)
{
    if (m_processus)
        return false;
    m_annule = false;
    m_langue = langue;
    m_lettres = lettres;
    m_ips = moteur.ips() > 0 ? moteur.ips() : 25;
    m_dossier = dossiers::travail(QStringLiteral("sous-titres"));
    const QString montage = m_dossier + QStringLiteral("/montage.mlt");
    m_son = m_dossier + QStringLiteral("/son.wav");
    m_resultat = m_dossier + QStringLiteral("/resultat.json");
    QFile::remove(m_son);
    QFile::remove(m_resultat);
    if (moteur.duree() <= 0 || !moteur.enregistrerMontage(montage)) {
        emit echec(tr("Le montage est vide."));
        return false;
    }
    m_etape = 1;
    m_journal.clear();
    emit etape(tr("Extraction du son du montage…"));
    emit progression(0);
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &Transcription::lireSortie);
    connect(m_processus, &QProcess::finished, this, [this](int code) { termine(code); });
    // son seul, 16 000 Hz mono : ce qu'attend la reconnaissance de la parole
    m_processus->start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                       {montage, m_son, QStringLiteral("f=wav"), QStringLiteral("acodec=pcm_s16le"),
                        QStringLiteral("ar=16000"), QStringLiteral("ac=1"), QStringLiteral("vn=1")});
    return true;
}

void Transcription::lancerReconnaissance()
{
    m_etape = 2;
    m_journal.clear();
    emit etape(tr("Reconnaissance de la parole…"));
    emit progression(10);
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, &Transcription::lireSortie);
    connect(m_processus, &QProcess::finished, this, [this](int code) { termine(code); });
    QStringList arguments{QStringLiteral("transcrire"), m_son, soustitres::cheminModele(), m_langue, m_resultat,
                          QStringLiteral("lettres=%1").arg(m_lettres)};
    m_processus->start(soustitres::programme(), arguments);
}

void Transcription::lireSortie()
{
    if (!m_processus)
        return;
    while (m_processus->canReadLine()) {
        const QString ligne = QString::fromUtf8(m_processus->readLine()).trimmed();
        m_journal += ligne + QLatin1Char('\n');
        const QStringList m = ligne.split(QLatin1Char(' '));
        if (m.size() >= 3 && m[0] == QLatin1String("progression") && m_etape == 1) {
            const double total = m[2].toDouble();
            if (total > 0)
                emit progression(int(10 * m[1].toDouble() / total));
        } else if (m.size() >= 2 && m[0] == QLatin1String("progression") && m_etape == 2) {
            emit progression(10 + int(0.9 * m[1].toInt()));
        } else if (m.size() >= 3 && m[0] == QLatin1String("materiel") && m[1] == QLatin1String("carte")) {
            emit materiel(ligne.section(QLatin1Char(' '), 2));
        }
    }
}

void Transcription::termine(int code)
{
    lireSortie();
    if (m_processus) {
        m_processus->deleteLater();
        m_processus = nullptr;
    }
    if (m_annule)
        return;
    if (code != 0) {
        QString raison = m_journal.trimmed().section(QLatin1Char('\n'), -1);
        if (m_etape == 1)
            emit echec(tr("Le son du montage n'a pas pu être extrait.")
                       + QStringLiteral("\n") + raison);
        else if (raison.contains(QLatin1String("modele")))
            emit echec(tr("Le modèle de reconnaissance est illisible : "
                                                                 "retéléchargez-le dans les Préférences."));
        else
            emit echec(tr("La reconnaissance de la parole a échoué.")
                       + QStringLiteral("\n") + raison);
        return;
    }
    if (m_etape == 1) {
        lancerReconnaissance();
        return;
    }
    QString langue;
    const QVector<SousTitre> st = soustitres::lireResultat(m_resultat, m_ips, &langue);
    QFile::remove(m_son);
    emit progression(100);
    emit fini(st, langue);
}

void Transcription::annuler()
{
    m_annule = true;
    if (m_processus) {
        m_processus->disconnect(this);
        m_processus->kill();
        m_processus->waitForFinished(3000);
        delete m_processus;
        m_processus = nullptr;
    }
}
