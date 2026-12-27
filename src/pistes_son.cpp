#include "pistes_son.h"

#include "dossiers.h"

#include <mlt++/Mlt.h>

#include <QCoreApplication>
#include <QHash>
#include <QJsonArray>
#include <QLocale>
#include <QMutex>

#include <algorithm>
#include <cmath>

namespace pistesson {
namespace {
constexpr QChar SEPARATEUR(0x1f);
QMutex verrou;
QHash<QString, QVector<Piste>> connues;

QString tr(const char *t)
{
    return QCoreApplication::translate("pistesson", t);
}

QString langue(const QString &code)
{
    static const QHash<QString, QString> longs{{"fre", "fr"}, {"fra", "fr"}, {"ger", "de"}, {"deu", "de"}, {"dut", "nl"}, {"nld", "nl"}, {"chi", "zh"},
                                               {"zho", "zh"}, {"cze", "cs"}, {"gre", "el"}, {"rum", "ro"}, {"per", "fa"}};
    const QString c = code.trimmed().toLower();
    if (c.isEmpty() || c == QLatin1String("und"))
        return {};
    const QLocale l(longs.value(c, c));
    return l.language() == QLocale::C ? c : l.nativeLanguageName();
}
} // namespace

QVector<Piste> lire(Mlt::Properties &p)
{
    QVector<Piste> l;
    const int n = p.get_int("meta.media.nb_streams");
    for (int i = 0; i < n; ++i) {
        const QByteArray m = "meta.media." + QByteArray::number(i), a = "meta.attr." + QByteArray::number(i) + ".stream.";
        if (qstrcmp(p.get((m + ".stream.type").constData()), "audio") != 0)
            continue;
        Piste x;
        x.canaux = p.get_int((m + ".codec.channels").constData());
        x.codec = QString::fromUtf8(p.get((m + ".codec.name").constData()));
        x.langue = QString::fromUtf8(p.get((a + "language.markup").constData()));
        x.titre = QString::fromUtf8(p.get((a + "title.markup").constData()));
        l << x;
    }
    return l;
}

void noter(const QString &chemin, const QVector<Piste> &l)
{
    QMutexLocker garde(&verrou);
    connues.insert(chemin, l);
}

QVector<Piste> de(const QString &chemin)
{
    if (chemin.isEmpty())
        return {};
    {
        QMutexLocker garde(&verrou);
        if (const auto it = connues.constFind(chemin); it != connues.cend())
            return *it;
    }
    Mlt::Profile profil;
    Mlt::Producer p(profil, "avformat", chemin.toUtf8().constData());
    const QVector<Piste> l = p.is_valid() ? lire(p) : QVector<Piste>();
    noter(chemin, l);
    return l;
}

int canaux(const QString &chemin, int piste)
{
    const auto l = de(chemin);
    return piste >= 0 && piste < l.size() ? l[piste].canaux : 0;
}

QString format(int canaux)
{
    switch (canaux) {
    case 1: return tr("mono");
    case 2: return tr("stéréo");
    case 6: return QStringLiteral("5.1");
    case 8: return QStringLiteral("7.1");
    default: return tr("%1 canaux").arg(canaux);
    }
}

QString nom(const Piste &p)
{
    QStringList l{format(p.canaux), p.codec.toUpper()};
    l << langue(p.langue);
    if (p.titre.compare(format(p.canaux), Qt::CaseInsensitive) != 0 && p.titre.compare(QLatin1String("stereo"), Qt::CaseInsensitive) != 0)
        l << p.titre;
    l.removeAll(QString());
    return l.join(QStringLiteral(" · "));
}

QString resume(const QVector<Piste> &l)
{
    if (l.isEmpty() || (l.size() == 1 && l.first().canaux <= 2))
        return {};
    QStringList f;
    for (const Piste &p : l)
        f << format(p.canaux);
    const bool pareilles = std::all_of(f.cbegin(), f.cend(), [&](const QString &x) { return x == f.first(); });
    if (l.size() > 3 || (l.size() > 1 && pareilles))
        return tr("%1 sons").arg(l.size());
    return f.join(QStringLiteral(" + "));
}

QStringList nomsCanaux(int n, bool courts)
{
    // ordre des canaux de FFmpeg
    if (n == 6 || n == 8) {
        QStringList l = courts ? QStringList{tr("Av. G"), tr("Av. D"), tr("Centre"), tr("Caisson"), tr("Arr. G"), tr("Arr. D")}
                               : QStringList{tr("Avant gauche"), tr("Avant droite"), tr("Centre"), tr("Caisson"), tr("Arrière gauche"), tr("Arrière droite")};
        if (n == 8)
            l += courts ? QStringList{tr("Côté G"), tr("Côté D")} : QStringList{tr("Côté gauche"), tr("Côté droit")};
        return l;
    }
    QStringList l;
    for (int k = 0; k < n; ++k)
        l << tr("Canal %1").arg(k + 1);
    return l;
}

QString reference(const QString &chemin, int piste)
{
    return piste > 0 && !chemin.isEmpty() ? chemin + SEPARATEUR + QString::number(piste) : chemin;
}

QString fichier(const QString &reference)
{
    return reference.section(SEPARATEUR, 0, 0);
}

int piste(const QString &reference)
{
    return reference.section(SEPARATEUR, 1, 1).toInt();
}

QString empreinte(const QString &reference)
{
    const int n = piste(reference);
    return dossiers::empreinte(fichier(reference)) + (n > 0 ? QStringLiteral("-piste%1").arg(n + 1) : QString());
}

void choisir(Mlt::Producer &p, int piste)
{
    if (piste > 0 && p.is_valid())
        p.set("astream", piste);
}

} // namespace pistesson

double ReglageCanaux::gain(int canal) const
{
    const double v = volume(canal);
    return !entendu(canal) || v <= -59.99 ? 0.0 : std::min(4.0, std::pow(10.0, v / 20.0));
}

bool ReglageCanaux::neutre() const
{
    return !muets && !seuls && std::all_of(db.cbegin(), db.cend(), [](double x) { return std::abs(x) < 0.01; });
}

bool ReglageCanaux::operator==(const ReglageCanaux &o) const
{
    if (muets != o.muets || seuls != o.seuls)
        return false;
    for (int k = 0; k < std::max(db.size(), o.db.size()); ++k)
        if (std::abs(volume(k) - o.volume(k)) > 0.001)
            return false;
    return true;
}

QJsonObject ReglageCanaux::versJson() const
{
    QJsonArray v;
    for (double x : db)
        v.append(x);
    return QJsonObject{{"db", v}, {"muets", int(muets)}, {"seuls", int(seuls)}};
}

ReglageCanaux ReglageCanaux::depuisJson(const QJsonObject &o)
{
    ReglageCanaux r;
    for (const QJsonValue &v : o.value("db").toArray())
        if (r.db.size() < 8)
            r.db << std::clamp(v.toDouble(), -60.0, 12.0);
    r.muets = quint32(o.value("muets").toInt()) & 0xff;
    r.seuls = quint32(o.value("seuls").toInt()) & 0xff;
    return r;
}
