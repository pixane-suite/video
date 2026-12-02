#include "traduction.h"

#include "dossiers.h"

#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QSet>

#include <cmath>

namespace traduction {

namespace {

struct Fichier {
    const char *nom;
    qint64 taille;
    const char *empreinte;
};
struct Entree {
    const char *source, *cible, *depot, *commit, *licence;
    Fichier fichiers[6];
};

const Entree TABLE[] = {
#include "traduction_modeles.inc"
};

QString nomLangue(const QString &code)
{
    for (const soustitres::Langue &l : soustitres::langues())
        if (l.code == code)
            return l.nom;
    if (code == QLatin1String("th"))
        return QStringLiteral("ไทย");
    if (code == QLatin1String("et"))
        return QStringLiteral("Eesti");
    return code;
}

const Entree *trouver(const QString &s, const QString &c)
{
    for (const Entree &e : TABLE)
        if (s == QLatin1String(e.source) && c == QLatin1String(e.cible))
            return &e;
    return nullptr;
}

Paire paire(const Entree &e)
{
    return {QString::fromLatin1(e.source), QString::fromLatin1(e.cible), QString::fromLatin1(e.depot),
            QString::fromLatin1(e.commit), QString::fromLatin1(e.licence)};
}

// ordre d'affichage : celui des langues de la reconnaissance de la parole, puis les autres
QVector<soustitres::Langue> enOrdre(const QSet<QString> &codes)
{
    QVector<soustitres::Langue> r;
    QSet<QString> vus;
    for (const soustitres::Langue &l : soustitres::langues())
        if (codes.contains(l.code)) {
            r << l;
            vus << l.code;
        }
    QStringList reste;
    for (const QString &c : codes)
        if (!vus.contains(c))
            reste << c;
    reste.sort();
    for (const QString &c : reste)
        r << soustitres::Langue{c, nomLangue(c)};
    return r;
}

} // namespace

QVector<soustitres::Langue> sources()
{
    QSet<QString> codes;
    for (const Entree &e : TABLE)
        codes << QString::fromLatin1(e.source);
    return enOrdre(codes);
}

QVector<soustitres::Langue> cibles(const QString &source)
{
    QSet<QString> codes;
    for (const Entree &e : TABLE) {
        const QString c = QString::fromLatin1(e.cible);
        if (c != source && !chemin(source, c).isEmpty())
            codes << c;
    }
    return enOrdre(codes);
}

QVector<Paire> chemin(const QString &source, const QString &cible)
{
    if (source == cible)
        return {};
    if (const Entree *e = trouver(source, cible))
        return {paire(*e)};
    const Entree *a = trouver(source, QStringLiteral("en")), *b = trouver(QStringLiteral("en"), cible);
    if (a && b)
        return {paire(*a), paire(*b)};
    return {};
}

QString dossier(const Paire &p)
{
    return modelesia::dossier() + QStringLiteral("/traduction/") + p.source + QLatin1Char('-') + p.cible;
}

QVector<modelesia::Modele> modeles(const QVector<Paire> &ch)
{
    QVector<modelesia::Modele> r;
    for (const Paire &p : ch) {
        const Entree *e = trouver(p.source, p.cible);
        if (!e)
            continue;
        for (const Fichier &f : e->fichiers) {
            const QString nom = QString::fromLatin1(f.nom);
            modelesia::Modele m;
            m.fichier = QStringLiteral("traduction/") + p.source + QLatin1Char('-') + p.cible + QLatin1Char('/')
                        + nom.section(QLatin1Char('/'), -1);
            m.url = QStringLiteral("https://huggingface.co/%1/resolve/%2/%3").arg(p.depot, p.commit, nom);
            m.taille = f.taille;
            m.empreinte = QString::fromLatin1(f.empreinte); // vide : petit fichier (version fixée, taille vérifiée)
            r << m;
        }
    }
    return r;
}

QString licences(const QVector<Paire> &ch)
{
    QStringList l;
    for (const Paire &p : ch) {
        const QString x = p.licence.startsWith(QLatin1String("apache"), Qt::CaseInsensitive)
                              ? QStringLiteral("Apache-2.0") : p.licence.toUpper();
        if (!l.contains(x))
            l << x;
    }
    return l.join(QStringLiteral(", "));
}

QString surUneLigne(const QString &texte)
{
    return QString(texte).replace(QLatin1Char('\n'), QLatin1Char(' ')).simplified();
}

QString commeOriginal(const QString &traduit, const QString &original)
{
    const QString t = traduit.simplified();
    if (!original.contains(QLatin1Char('\n')) || t.size() < 16)
        return t;
    const int milieu = int(t.size()) / 2;
    int meilleur = -1;
    for (int i = 0; i < t.size(); ++i)
        if (t[i] == QLatin1Char(' ') && (meilleur < 0 || std::abs(i - milieu) < std::abs(meilleur - milieu)))
            meilleur = i;
    if (meilleur < 0)
        return t;
    return t.left(meilleur) + QLatin1Char('\n') + t.mid(meilleur + 1);
}

} // namespace traduction

// ---------------------------------------------------------------------------------------------------------------

Traduction::Traduction(QObject *parent)
    : QObject(parent)
{
}

Traduction::~Traduction()
{
    annuler();
}

bool Traduction::demarrer(const QStringList &textes, const QVector<traduction::Paire> &chemin)
{
    if (m_processus || chemin.isEmpty())
        return false;
    const QString d = dossiers::travail(QStringLiteral("traduction"));
    const QString entree = d + QStringLiteral("/textes.txt");
    m_sortie = d + QStringLiteral("/traduits.txt");
    QFile::remove(m_sortie);
    QFile f(entree);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit echec(tr("Impossible d'écrire dans %1.").arg(d));
        return false;
    }
    for (const QString &t : textes)
        f.write(traduction::surUneLigne(t).toUtf8() + '\n');
    f.close();
    m_nombre = int(textes.size());
    m_journal.clear();
    QStringList arguments{QStringLiteral("traduire"), entree, m_sortie};
    for (const traduction::Paire &p : chemin)
        arguments << traduction::dossier(p);
    m_processus = new QProcess(this);
    m_processus->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_processus, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_processus && m_processus->canReadLine()) {
            const QString l = QString::fromUtf8(m_processus->readLine()).trimmed();
            m_journal += l + QLatin1Char('\n');
            const QStringList m = l.split(QLatin1Char(' '));
            if (m.size() >= 3 && m[0] == QLatin1String("progression") && m[2].toInt() > 0)
                emit progression(m[1].toInt() * 100 / m[2].toInt());
        }
    });
    connect(m_processus, &QProcess::finished, this, [this](int code) {
        m_journal += QString::fromUtf8(m_processus->readAll());
        m_processus->deleteLater();
        m_processus = nullptr;
        QStringList r;
        QFile s(m_sortie);
        if (code == 0 && s.open(QIODevice::ReadOnly)) {
            r = QString::fromUtf8(s.readAll()).split(QLatin1Char('\n'));
            while (r.size() > m_nombre)
                r.removeLast();
        }
        if (code != 0 || r.size() != m_nombre) {
            emit echec(tr("La traduction a échoué.") + QStringLiteral("\n") + m_journal.trimmed().right(400));
            return;
        }
        emit fini(r);
    });
    m_processus->start(soustitres::programme(), arguments);
    return true;
}

void Traduction::annuler()
{
    if (!m_processus)
        return;
    m_processus->disconnect(this);
    m_processus->kill();
    m_processus->waitForFinished(2000);
    delete m_processus;
    m_processus = nullptr;
}
