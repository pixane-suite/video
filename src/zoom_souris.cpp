#include "zoom_souris.h"

#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include <algorithm>
#include <cmath>

namespace zoomsouris {

namespace {

struct Point {
    qint64 ms;
    double x, y; // fractions de l'image (0 à 1)
    int boutons;
};

QVector<Point> lire(const QString &video)
{
    QVector<Point> l;
    QFile f(fichier(video));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return l;
    QTextStream t(&f);
    double w = 0, h = 0;
    while (!t.atEnd()) {
        const QStringList m = t.readLine().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (m.size() == 3 && m[0] == QLatin1String("taille")) {
            w = m[1].toDouble();
            h = m[2].toDouble();
        } else if (m.size() == 4 && w > 0 && h > 0) {
            l << Point{m[0].toLongLong(), std::clamp(m[1].toDouble() / w, 0.0, 1.0), std::clamp(m[2].toDouble() / h, 0.0, 1.0),
                       m[3].toInt()};
        }
    }
    return l;
}

QVector<qint64> instantsDesClics(const QVector<Point> &l)
{
    QVector<qint64> c;
    int avant = 0;
    for (const Point &p : l) {
        if (p.boutons && !avant)
            c << p.ms;
        avant = p.boutons;
    }
    return c;
}

// position moyenne de la souris autour d'un instant (± « demi » ms) : un suivi calme, sans tremblement
QPointF moyenne(const QVector<Point> &l, qint64 ms, qint64 demi)
{
    double sx = 0, sy = 0;
    int n = 0;
    for (const Point &p : l)
        if (std::llabs(p.ms - ms) <= demi) {
            sx += p.x;
            sy += p.y;
            ++n;
        }
    if (n)
        return {sx / n, sy / n};
    const Point *proche = nullptr;
    for (const Point &p : l)
        if (!proche || std::llabs(p.ms - ms) < std::llabs(proche->ms - ms))
            proche = &p;
    return proche ? QPointF(proche->x, proche->y) : QPointF(0.5, 0.5);
}

} // namespace

QString fichier(const QString &video) { return video + QStringLiteral(".souris"); }

int clics(const QString &video) { return int(instantsDesClics(lire(video)).size()); }

bool disponible(const QString &video) { return QFileInfo::exists(fichier(video)) && clics(video) > 0; }

QMap<QString, Cles> cles(const QString &video, double ips, int imagesFichier, double agrandissement)
{
    QMap<QString, Cles> r;
    const QVector<Point> l = lire(video);
    const QVector<qint64> c = instantsDesClics(l);
    if (c.isEmpty() || ips <= 0)
        return r;
    const double z = std::clamp(agrandissement, 110.0, 400.0);
    const qint64 approche = 900, avant = 250, apres = 1600, retour = 900, groupe = 4000;
    // groupes de clics proches : un seul zoom pour eux
    struct Groupe {
        qint64 debut, fin;
    };
    QVector<Groupe> g;
    for (qint64 t : c) {
        if (!g.isEmpty() && t - g.last().fin <= groupe)
            g.last().fin = t;
        else
            g << Groupe{t, t};
    }
    // deux zooms trop proches (le retour toucherait l'approche suivante) : réunis
    for (int i = int(g.size()) - 1; i > 0; --i)
        if (g[i].debut - approche - avant - (g[i - 1].fin + apres + retour) < 600) {
            g[i - 1].fin = g[i].fin;
            g.remove(i);
        }
    const qint64 finFichier = qint64(std::floor((imagesFichier - 1) * 1000.0 / ips));
    auto image = [ips](qint64 ms) { return int(std::lround(ms * ips / 1000.0)); };
    auto poser = [&](qint64 ms, double zoom, QPointF centre) {
        ms = std::clamp<qint64>(ms, 0, std::max<qint64>(0, finFichier));
        // centre voulu au milieu de l'image, sans jamais montrer de bord
        const double bord = (zoom - 100) / 2;
        const double x = std::clamp(zoom * (0.5 - centre.x()), -bord, bord);
        const double y = std::clamp(zoom * (0.5 - centre.y()), -bord, bord);
        const int i = image(ms);
        r["zoom"].insert(i, Cle{zoom, 1});
        r["x"].insert(i, Cle{x, 1});
        r["y"].insert(i, Cle{y, 1});
    };
    for (const Groupe &gr : g) {
        const qint64 t0 = gr.debut - avant - approche, t1 = gr.debut - avant, t2 = gr.fin + apres, t3 = t2 + retour;
        poser(t0, 100, {0.5, 0.5});
        QPointF dernier = moyenne(l, gr.debut, 200);
        poser(t1, z, dernier);
        // suivre la souris toutes les 0,5 s, seulement quand elle a vraiment bougé
        for (qint64 t = t1 + 500; t < t2; t += 500) {
            const QPointF p = moyenne(l, t, 250);
            if (std::hypot(p.x() - dernier.x(), p.y() - dernier.y()) > 0.03) {
                poser(t, z, p);
                dernier = p;
            }
        }
        poser(t2, z, dernier);
        poser(t3, 100, {0.5, 0.5});
    }
    return r;
}

Effets appliquer(const Effets &e, const QMap<QString, Cles> &c)
{
    Effets r = retirer(e);
    for (auto it = c.begin(); it != c.end(); ++it)
        r.cles.insert(it.key(), it.value());
    return r;
}

Effets retirer(const Effets &e)
{
    Effets r = e;
    for (const char *n : {"zoom", "x", "y"})
        r.cles.remove(QString::fromLatin1(n));
    r.zoom = 100;
    r.x = r.y = 0;
    r.anime = false;
    return r;
}

bool applique(const Effets &e) { return e.aDesCles(QStringLiteral("zoom")); }

} // namespace zoomsouris
