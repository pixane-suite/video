#include "logo3d.h"

#include <QCryptographicHash>
#include <QHash>
#include <QMutex>
#include <QPainterPath>
#include <QPolygonF>
#include <QRandomGenerator>
#include <QRegion>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

namespace logo3d {

namespace {

constexpr double PI = 3.14159265358979;
constexpr double FOCALE = 1920, UNITE = 2.414; // unités du décor pour une unité de la zone
constexpr double EPAISSEUR = 39;               // hauteur de la tranche
constexpr double FIN = 38.4;                   // fin du mouvement de caméra

double doux(double a)
{
    a = std::clamp(a, 0.0, 1.0);
    return a * a * (3 - 2 * a);
}

// Courbe qui passe par des points régulièrement espacés (Catmull-Rom).
double courbe(const double *v, int n, double x)
{
    x = std::clamp(x, 0.0, 1.0) * (n - 1);
    const int i = std::min(int(x), n - 2);
    const double t = x - i, a = v[std::max(0, i - 1)], b = v[i], c = v[i + 1], d = v[std::min(n - 1, i + 2)];
    return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

// La scène : un sol vu par une caméra qui tourne autour du logo. (x, y) : place sur le sol, vue de face (y vers le bas).
struct Scene {
    double el = 0, r = 0, lacet = 0, e = 1; // hauteur de la caméra (radians), distance, rotation, échelle finale

    QPointF point(double x, double y, double h) const
    {
        const double c = std::cos(lacet), s = std::sin(lacet);
        const double gx = x * c - y * s, gz = -(x * s + y * c);
        const double prof = std::max(1.0, r - h * std::sin(el) + gz * std::cos(el));
        return {e * FOCALE * gx / prof, -e * FOCALE * (gz * std::sin(el) + h * std::cos(el)) / prof};
    }
};

// Images préparées : le logo, sa silhouette un peu élargie, et le tour (loin autour) en un seul trait.
struct Prepare {
    QImage face, forme, pure; // mêmes dimensions, marge comprise ; forme : liseré compris, pure : le logo seul
    QSizeF taille;            // en unités de la zone, marge comprise
    QVector<QPolygonF> tours; // en unités de la zone, depuis le centre
};

QImage silhouette(const QImage &image)
{
    QImage s = image;
    QPainter p(&s);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(s.rect(), Qt::white);
    p.end();
    return s;
}

QImage elargie(const QImage &forme, double rayon)
{
    QImage res(forme.size(), QImage::Format_ARGB32_Premultiplied);
    res.fill(Qt::transparent);
    QPainter p(&res);
    const int n = 32;
    for (double q : {1.0, 0.5})
        for (int i = 0; i < n; ++i)
            p.drawImage(QPointF(q * rayon * std::cos(2 * PI * i / n), q * rayon * std::sin(2 * PI * i / n)), forme);
    p.drawImage(0, 0, forme);
    p.end();
    return res;
}

std::shared_ptr<const Prepare> preparer(const Reglages &r)
{
    static QMutex verrou;
    static QHash<QByteArray, std::shared_ptr<const Prepare>> gardes;
    const QByteArray cle = QCryptographicHash::hash(r.logo, QCryptographicHash::Sha1)
                           + QByteArray::number(r.zone.width()) + '|' + QByteArray::number(r.zone.height()) + '|'
                           + QByteArray::number(r.k, 'f', 4);
    QMutexLocker l(&verrou);
    if (auto i = gardes.constFind(cle); i != gardes.constEnd())
        return *i;
    auto x = std::make_shared<Prepare>();
    QImage logo;
    logo.loadFromData(r.logo);
    if (!logo.isNull()) {
        const double z = std::clamp(r.k, 0.5, 6.0) * 1.6; // un peu plus fin que l'image finale
        const QSizeF t = QSizeF(logo.size()).scaled(r.zone, Qt::KeepAspectRatio);
        const double marge = 4;
        x->taille = QSizeF(t.width() + 2 * marge, t.height() + 2 * marge);
        const QSize s = (x->taille * z).toSize().expandedTo(QSize(4, 4));
        x->face = QImage(s, QImage::Format_ARGB32_Premultiplied);
        x->face.fill(Qt::transparent);
        {
            QPainter p(&x->face);
            const QSize f = (t * z).toSize().expandedTo(QSize(1, 1));
            p.drawImage((s.width() - f.width()) / 2, (s.height() - f.height()) / 2,
                        logo.convertToFormat(QImage::Format_ARGB32_Premultiplied)
                            .scaled(f, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        }
        const QImage pure = silhouette(x->face);
        x->pure = pure;
        x->forme = elargie(pure, 2.0 * z);

        // le trait qui fait le tour, à distance du logo
        const double loin = 13, m2 = loin + 5;
        const QSizeF tt(t.width() + 2 * m2, t.height() + 2 * m2);
        QImage grande((tt * 2).toSize(), QImage::Format_ARGB32_Premultiplied);
        grande.fill(Qt::transparent);
        {
            QPainter p(&grande);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRectF((grande.width() - x->taille.width() * 2) / 2, (grande.height() - x->taille.height() * 2) / 2,
                               x->taille.width() * 2, x->taille.height() * 2), pure);
        }
        grande = elargie(grande, loin * 2);
        QImage masque(grande.size(), QImage::Format_Mono);
        masque.fill(0);
        for (int yy = 0; yy < grande.height(); ++yy)
            for (int xx = 0; xx < grande.width(); ++xx)
                if (qAlpha(grande.pixel(xx, yy)) > 127)
                    masque.setPixel(xx, yy, 1);
        QRegion region;
        for (int yy = 0; yy < masque.height(); ++yy)
            for (int xx = 0; xx < masque.width();) {
                if (!masque.pixelIndex(xx, yy)) {
                    ++xx;
                    continue;
                }
                int fin = xx;
                while (fin < masque.width() && masque.pixelIndex(fin, yy))
                    ++fin;
                region += QRect(xx, yy, fin - xx, 1);
                xx = fin;
            }
        QPainterPath chemin;
        chemin.addRegion(region);
        for (const QPolygonF &poly : chemin.simplified().toSubpathPolygons()) {
            // points réguliers, puis lissés (les marches des pixels disparaissent)
            QPolygonF pts;
            for (int i = 0; i + 1 < poly.size(); ++i) {
                const QLineF a(poly[i], poly[i + 1]);
                const int n = std::max(1, int(a.length()));
                for (int j = 0; j < n; ++j)
                    pts << a.pointAt(double(j) / n);
            }
            if (pts.size() < 60)
                continue;
            QPolygonF lisse;
            const int n = int(pts.size()), w = 7;
            for (int i = 0; i < n; i += 2) {
                QPointF somme;
                for (int j = -w; j <= w; ++j)
                    somme += pts[(i + j + n) % n];
                lisse << (somme / (2 * w + 1) - QPointF(grande.width(), grande.height()) / 2) / 2;
            }
            lisse << lisse.first();
            x->tours << lisse;
        }
    }
    if (gardes.size() > 12)
        gardes.clear();
    gardes.insert(cle, x);
    return x;
}

QColor melange(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t), float(a.alphaF()));
}

QImage peinte(const QImage &forme, const QColor &c)
{
    QImage i = forme;
    QPainter p(&i);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(i.rect(), c);
    return i;
}

// Liseré transparent : la tranche ne va plus sous lui (on voit la vidéo, pas l'épaisseur du logo).
const QImage &formeTranche(const Prepare &x, const Reglages &r)
{
    return r.opaciteLisere < 1 ? x.pure : x.forme;
}

QImage lisere(const Prepare &x, const Reglages &r)
{
    QColor c = r.lisere;
    c.setAlphaF(float(r.opaciteLisere));
    return peinte(x.forme, c);
}

using Plan = std::function<QPointF(double, double)>; // place d'un point du décor (UNITE) dans la zone du logo

// Traits, croix et ronds qui jaillissent du logo à son arrivée.
void particules(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    if (f < 9 || f > 26)
        return;
    const double pas = r.k;
    QRandomGenerator g(20261201);
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    auto tracer = [&](const QPolygonF &poly, const QColor &c, double epaisseur) {
        p.setPen(QPen(c, std::max(0.6 / pas, epaisseur), Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(poly);
    };
    for (int i = 0; i < 8; ++i) { // traits : partent du bord et s'éloignent
        const double angle = 2 * PI * (i + hasard(0.1, 0.9)) / 8, debut = 9.2 + hasard(0, 2.4), a = (f - debut) / 4.5;
        const double pres = hasard(190, 220), loin = pres + hasard(110, 190);
        if (a <= 0 || a >= 1.35)
            continue;
        const double d0 = pres + (loin - pres) * doux(a - 0.35), d1 = pres + (loin - pres) * doux(a);
        tracer({{s(d0 * std::cos(angle), d0 * std::sin(angle)), s(d1 * std::cos(angle), d1 * std::sin(angle))}},
               r.lisere, 0.6);
    }
    for (int i = 0; i < 16; ++i) { // croix et ronds
        const bool croix = i % 2 == 0;
        const double angle = 2 * PI * (i + hasard(0.1, 0.9)) / 16, debut = 10 + hasard(0, 3), a = (f - debut) / hasard(8, 10);
        const double pres = hasard(110, 150), loin = pres + hasard(150, 260), grand = hasard(10, 15);
        if (a <= 0 || a >= 1)
            continue;
        const double d = pres + (loin - pres) * doux(a), x = d * std::cos(angle), y = d * std::sin(angle);
        const double t = grand * std::sin(PI * std::pow(a, 0.8));
        if (croix) {
            const double tourne = 2.36 * a;
            for (int j = 0; j < 2; ++j) {
                const double b = tourne + j * PI / 2, cx = t * std::cos(b), cy = t * std::sin(b);
                tracer({{s(x - cx, y - cy), s(x + cx, y + cy)}}, r.lisere, 2.0 * t / grand);
            }
        } else {
            QPolygonF rond;
            for (int j = 0; j <= 28; ++j)
                rond << s(x + t * 0.8 * std::cos(2 * PI * j / 28), y + t * 0.8 * std::sin(2 * PI * j / 28));
            tracer(rond, r.particules, 2.0 * (1 - a * 0.6));
        }
    }
}

// Autres effets : « f » compté comme pour les particules (tout commence à 9).
void ondes(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    for (int i = 0; i < 3; ++i) {
        const double a = (f - 9.5 - 3.5 * i) / 15;
        if (a <= 0 || a >= 1)
            continue;
        const double rayon = 90 + (300 + 40 * i) * (1 - std::pow(1 - a, 3));
        QPolygonF rond;
        for (int j = 0; j <= 90; ++j)
            rond << s(rayon * std::cos(2 * PI * j / 90), rayon * std::sin(2 * PI * j / 90));
        QColor c = i == 1 ? r.lisere : r.particules;
        c.setAlphaF(float(c.alphaF() * (1 - a)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(c, std::max(0.6 / r.k, 5.0 * (1 - a) / (1 + i * 0.5))));
        p.drawPolyline(rond);
    }
}

void etincelles(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    QRandomGenerator g(4242);
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    for (int i = 0; i < 46; ++i) {
        const double angle = hasard(0, 2 * PI), vitesse = hasard(220, 620), vie = hasard(9, 19), a = (f - 9 - hasard(0, 3)) / vie;
        const double grosseur = hasard(0.8, 1.9);
        if (a <= 0 || a >= 1)
            continue;
        auto place = [&](double q) {
            q = std::max(0.0, q);
            const double d = 70 + vitesse * (1 - std::pow(1 - q, 2.2)) * 0.75;
            return s(d * std::cos(angle), d * std::sin(angle) + 260 * q * q);
        };
        const QPointF p1 = place(a), p0 = place(a - 0.09);
        QColor c = melange(QColor(Qt::white), r.particules, std::min(1.0, a * 1.6));
        for (int j = 0; j < 2; ++j) { // lueur, puis trait vif
            c.setAlphaF(float((1 - a) * (j ? 1.0 : 0.25)));
            p.setPen(QPen(c, std::max(0.5 / r.k, grosseur * (j ? 1 : 3.2)), Qt::SolidLine, Qt::RoundCap));
            p.drawLine(p0, p1);
        }
    }
}

void confettis(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    QRandomGenerator g(777);
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    for (int i = 0; i < 44; ++i) {
        const double angle = hasard(0, 2 * PI), vitesse = hasard(180, 480), vie = hasard(16, 26), a = (f - 9 - hasard(0, 2.5)) / vie;
        const double l = hasard(9, 17), tour = hasard(-900, 900), tangage = hasard(2, 6), phase = hasard(0, 6);
        const int teinte = int(hasard(0, 4));
        if (a <= 0 || a >= 1)
            continue;
        const double d = 60 + vitesse * (1 - std::pow(1 - a, 3));
        const QPointF c = s(d * std::cos(angle), d * std::sin(angle) + 330 * a * a);
        QColor q = teinte == 0 ? r.particules : teinte == 1 ? r.lisere : QColor();
        if (!q.isValid()) { // deux teintes voisines de la couleur choisie
            int h, sat, v;
            r.particules.getHsv(&h, &sat, &v);
            q = QColor::fromHsv((std::max(0, h) + (teinte == 2 ? 40 : 320)) % 360, std::max(sat, 120), std::max(v, 190));
        }
        q.setAlphaF(float(std::min(1.0, (1 - a) * 3)));
        p.save();
        p.translate(c);
        p.rotate(tour * a);
        p.scale(1, std::max(0.12, std::abs(std::cos(tangage * a * 3 + phase)))); // le papier tourne sur lui-même
        p.fillRect(QRectF(-l / UNITE / 2, -l / UNITE / 3, l / UNITE, l / UNITE / 1.5), q);
        p.restore();
    }
}

void rayons(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    const double a = (f - 9) / 34;
    if (a <= 0 || a >= 1)
        return;
    const double force = std::sin(PI * std::pow(a, 0.6)) * 0.55, loin = 430;
    QRandomGenerator g(99);
    for (int i = 0; i < 14; ++i) {
        const double angle = 2 * PI * i / 14 + a * 0.9 * (i % 2 ? 1 : -0.6), large = 0.05 + 0.09 * g.generateDouble();
        const QPointF c = s(0, 0), b1 = s(loin * std::cos(angle - large), loin * std::sin(angle - large)),
                      b2 = s(loin * std::cos(angle + large), loin * std::sin(angle + large));
        QRadialGradient d(c, QLineF(c, (b1 + b2) / 2).length());
        QColor q = i % 3 ? r.particules : r.lisere;
        q.setAlphaF(float(force));
        d.setColorAt(0, q);
        q.setAlphaF(0);
        d.setColorAt(1, q);
        p.setPen(Qt::NoPen);
        p.setBrush(d);
        p.drawPolygon(QPolygonF({c, b1, b2}));
    }
}

void poussiere(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    QRandomGenerator g(31);
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 64; ++i) {
        const double angle = 2 * PI * (i + hasard(0, 1)) / 64, a = (f - 9 - hasard(0, 2)) / hasard(15, 24);
        const double loin = hasard(40, 300), gros = hasard(75, 150);
        if (a <= 0 || a >= 1)
            continue;
        const double d = 90 + loin * (1 - std::pow(1 - a, 3));
        const QPointF c = s(d * std::cos(angle), d * std::sin(angle) * 0.8);
        const double rayon = gros * (0.5 + 0.8 * a) / UNITE;
        QRadialGradient q(c, rayon);
        QColor v = melange(r.lisere, r.particules, i % 3 == 0 ? 0.6 : 0.1);
        v.setAlphaF(float(0.20 * (1 - a) * std::min(1.0, a * 5)));
        q.setColorAt(0, v);
        v.setAlphaF(0);
        q.setColorAt(1, v);
        p.setBrush(q);
        p.drawEllipse(c, rayon, rayon);
    }
}

void effet(QPainter &p, const Plan &s, const Reglages &r, double f)
{
    if (r.effet.isEmpty() || r.effet == QLatin1String("particules"))
        particules(p, s, r, f);
    else if (r.effet == QLatin1String("onde"))
        ondes(p, s, r, f);
    else if (r.effet == QLatin1String("etincelles"))
        etincelles(p, s, r, f);
    else if (r.effet == QLatin1String("confettis"))
        confettis(p, s, r, f);
    else if (r.effet == QLatin1String("rayons"))
        rayons(p, s, r, f);
    else if (r.effet == QLatin1String("poussiere"))
        poussiere(p, s, r, f);
}

// Lumière qui traverse le logo en biais.
QImage avecReflet(const QImage &face, const Reglages &r, double f)
{
    const double a = (f - 33) / 14;
    if (r.effet != QLatin1String("reflet") || a <= 0 || a >= 1)
        return face;
    QImage lumiere = silhouette(face);
    QPainter p(&lumiere);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    const double w = face.width(), h = face.height(), x = -0.5 * w + 2 * w * doux(a);
    QLinearGradient g(QPointF(x - 0.22 * w, 0), QPointF(x + 0.22 * w, 0.18 * h));
    g.setColorAt(0, QColor(255, 255, 255, 0));
    g.setColorAt(0.5, QColor(255, 255, 255, 215));
    g.setColorAt(1, QColor(255, 255, 255, 0));
    p.fillRect(lumiere.rect(), g);
    p.end();
    QImage res = face;
    QPainter q(&res);
    q.drawImage(0, 0, lumiere);
    return res;
}

// Logo tourné dans l'espace, vu de face (arrivées autres que « relief »). Angles en degrés, places dans la zone.
struct Pose {
    double rx = 0, ry = 0, rz = 0, echelle = 1, opacite = 1;
    QPointF place;
    double charniere = 0; // axe de rx : décalage vers le haut
};

struct Vue {
    Pose o;
    double cx, sx, cy, sy, cz, sz;
    static constexpr double D = 520, E = EPAISSEUR / UNITE;

    explicit Vue(const Pose &q)
        : o(q), cx(std::cos(q.rx * PI / 180)), sx(std::sin(q.rx * PI / 180)), cy(std::cos(q.ry * PI / 180)),
          sy(std::sin(q.ry * PI / 180)), cz(std::cos(q.rz * PI / 180)), sz(std::sin(q.rz * PI / 180))
    {
    }
    // z : 0 = face avant, -E = arrière
    QPointF point(double x, double y, double z) const
    {
        z += E / 2;
        double X = x * cz - y * sz, Y = x * sz + y * cz, Z = z;
        const double X1 = X * cy + Z * sy, Z1 = -X * sy + Z * cy;
        Y += o.charniere;
        const double Y2 = Y * cx - Z1 * sx, Z2 = Y * sx + Z1 * cx;
        const double v = std::max(40.0, D - Z2), q = (D - E / 2) / v * o.echelle;
        return QPointF(X1 * q, Y2 * q - o.charniere * o.echelle) + o.place;
    }
    bool deFace() const { return cx * cy > 0; }
};

void poser(QPainter &p, const QImage &im, const QPolygonF &coins)
{
    const QRectF b(0, 0, im.width(), im.height());
    QTransform tr;
    if (QTransform::quadToQuad(QPolygonF({b.topLeft(), b.topRight(), b.bottomRight(), b.bottomLeft()}), coins, tr)) {
        p.save();
        p.setTransform(tr, true);
        p.drawImage(QPointF(0, 0), im);
        p.restore();
    }
}

void logoEnVue(QPainter &p, const Prepare &x, const Reglages &r, const Pose &pose, const QImage &face)
{
    if (pose.echelle <= 0.01 || pose.opacite <= 0.001)
        return;
    const Vue v(pose);
    const double w = x.taille.width() / 2, h = x.taille.height() / 2;
    auto coins = [&](double z) { return QPolygonF({v.point(-w, -h, z), v.point(w, -h, z), v.point(w, h, z), v.point(-w, h, z)}); };
    p.setOpacity(pose.opacite);
    double visible = 0;
    for (double sx : {-1.0, 1.0})
        for (double sy : {-1.0, 1.0})
            visible = std::max(visible, QLineF(v.point(sx * w, sy * h, 0), v.point(sx * w, sy * h, -Vue::E)).length() * r.k);
    const bool face0 = v.deFace();
    const bool tourne = std::abs(pose.rx) + std::abs(pose.ry) > 0.05;
    if (tourne && visible > 0.3) {
        const int n = std::clamp(int(std::ceil(visible / 0.5)), 2, 120), tons = 8;
        QImage teintes[tons];
        for (int i = 0; i < tons; ++i)
            teintes[i] = peinte(formeTranche(x, r), melange(r.tranche.darker(106), r.tranche.lighter(103), double(i) / (tons - 1)));
        for (int i = 0; i < n; ++i) {
            const double q = double(i) / n;
            poser(p, teintes[std::min(tons - 1, i * tons / n)], coins(face0 ? -Vue::E * (1 - q) : -Vue::E * q));
        }
    }
    const double z = face0 ? 0 : -Vue::E; // de dos : le logo à l'envers
    poser(p, lisere(x, r), coins(z));
    poser(p, face, coins(z));
}

double retour(double a) // dépasse un peu, puis revient
{
    a = std::clamp(a, 0.0, 1.0);
    const double c = 1.70158, u = a - 1;
    return 1 + (c + 1) * u * u * u + c * u * u;
}

double ralenti(double a)
{
    return 1 - std::pow(1 - std::clamp(a, 0.0, 1.0), 3);
}

double rebonds(double a) // 0 = en haut, 1 = posé
{
    a = std::clamp(a, 0.0, 1.0);
    const double n = 7.5625, d = 2.75;
    if (a < 1 / d)
        return n * a * a;
    if (a < 2 / d)
        return n * (a - 1.5 / d) * (a - 1.5 / d) + 0.75;
    if (a < 2.5 / d)
        return n * (a - 2.25 / d) * (a - 2.25 / d) + 0.9375;
    return n * (a - 2.625 / d) * (a - 2.625 / d) + 0.984375;
}

void autresArrivees(QPainter &p, const Prepare &x, const Reglages &r, double f)
{
    const Plan face = [](double a, double b) { return QPointF(a, b) / UNITE; };
    const double a = std::clamp((f - 8.2) / 36, 0.0, 1.0);
    const QImage im = avecReflet(x.face, r, f);
    Pose o;
    o.opacite = std::clamp((f - 8.2) / 2, 0.0, 1.0);
    double choc = 9; // l'effet part à cet instant
    if (r.arrivee == QLatin1String("pirouette")) {
        o.ry = -720 * (1 - ralenti(a));
        o.rx = 18 * (1 - ralenti(a));
        o.echelle = 0.15 + 0.85 * retour(a * 1.5);
        choc = 14;
    } else if (r.arrivee == QLatin1String("bascule")) {
        // suspendu par le haut : il tombe et se balance
        o.rx = 105 * std::exp(-1.9 * a) * std::cos(2.7 * PI * a) * (1 - a);
        o.charniere = x.taille.height() / 2;
        choc = 14;
    } else if (r.arrivee == QLatin1String("rebond")) {
        const double b = rebonds(a);
        o.place = QPointF(0, -x.taille.height() * 1.5 * (1 - b));
        o.rx = -30 * (1 - ralenti(a * 1.1));
        o.ry = 40 * (1 - ralenti(a * 1.1));
        choc = 8.2 + 36 / 2.75;
    } else if (r.arrivee == QLatin1String("roulade")) {
        const double b = ralenti(a);
        o.rz = -360 * (1 - b);
        o.ry = -35 * (1 - b);
        o.place = QPointF(-x.taille.width() * 1.8 * (1 - b), 0);
        choc = 22;
    }
    if (r.arrivee == QLatin1String("morceaux")) {
        effet(p, face, r, f - 9);
        if (a >= 1) {
            logoEnVue(p, x, r, Pose{}, im);
            return;
        }
        constexpr int N = 6;
        QRandomGenerator g(2026);
        auto hasard = [&g](double q, double w) { return q + (w - q) * g.generateDouble(); };
        const QImage dessous = lisere(x, r);
        const double entier = std::clamp((a - 0.86) / 0.14, 0.0, 1.0); // le logo entier : plus de raccords à la fin
        const double L = x.taille.width(), H = x.taille.height();
        for (int j = 0; j < N; ++j)
            for (int i = 0; i < N; ++i) {
                const double angle = hasard(0, 2 * PI), loin = hasard(0.7, 1.7) * L, retard = hasard(0, 0.42);
                const double tx = hasard(-400, 400), ty = hasard(-400, 400), q = std::clamp((a - retard) / 0.56, 0.0, 1.0);
                const double b = ralenti(q);
                if (q <= 0)
                    continue;
                const QRect px(QPoint(im.width() * i / N, im.height() * j / N),
                               QPoint(im.width() * (i + 1) / N - 1, im.height() * (j + 1) / N - 1));
                const double w = L * px.width() / im.width() / 2, h = H * px.height() / im.height() / 2;
                const QPointF c(L * (px.x() + px.width() / 2.0) / im.width() - L / 2, H * (px.y() + px.height() / 2.0) / im.height() - H / 2);
                Pose m;
                m.rx = tx * (1 - b);
                m.ry = ty * (1 - b);
                m.echelle = 1 + 0.8 * (1 - b);
                m.place = c + QPointF(std::cos(angle), std::sin(angle)) * loin * (1 - b);
                Vue v(m);
                const double z = -Vue::E / 2 * (1 - b);
                const QPolygonF coins({v.point(-w, -h, z), v.point(w, -h, z), v.point(w, h, z), v.point(-w, h, z)});
                p.setOpacity(std::min(1.0, q * 4));
                if (r.opaciteLisere < 1) // le liseré du logo entier prend la place de celui des morceaux
                    p.setOpacity(p.opacity() * (1 - entier));
                poser(p, dessous.copy(px), coins);
                p.setOpacity(std::min(1.0, q * 4));
                poser(p, im.copy(px), coins);
            }
        o.opacite = entier;
        logoEnVue(p, x, r, o, im);
        return;
    }
    if (r.arrivee == QLatin1String("trace")) {
        // le contour se dessine, puis le logo s'allume à l'intérieur
        const double bout = doux(a / 0.55), efface = std::clamp((a - 0.62) / 0.3, 0.0, 1.0);
        effet(p, face, r, f - 15);
        p.setBrush(Qt::NoBrush);
        for (const QPolygonF &tour : x.tours) {
            const int n = int(tour.size()), n1 = int(bout * (n - 1));
            QPolygonF l;
            for (int i = 0; i <= n1; ++i)
                l << tour[i];
            if (l.size() < 2 || efface >= 1)
                continue;
            for (int j = 0; j < 2; ++j) {
                QColor c = j ? r.lisere : r.particules;
                p.setOpacity((1 - efface) * (j ? 1 : 0.35));
                p.setPen(QPen(c, std::max(0.8 / r.k, j ? 1.6 : 5.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPolyline(l);
            }
        }
        const double b = std::clamp((a - 0.45) / 0.5, 0.0, 1.0);
        o.opacite = std::min(1.0, b * 2);
        o.echelle = 0.82 + 0.18 * retour(b);
        logoEnVue(p, x, r, o, im);
        return;
    }
    effet(p, face, r, f - choc + 9);
    logoEnVue(p, x, r, o, im);
}

} // namespace

void dessiner(QPainter &p, const Reglages &demande, double f)
{
    if (f <= 8.2)
        return;
    // l'épaisseur et les effets suivent la taille du logo
    Reglages r = demande;
    r.opaciteLisere = r.lisere.alphaF();
    r.lisere.setAlpha(255);
    const double g = std::min(r.zone.width() / 142, r.zone.height() / 117);
    if (g <= 0)
        return;
    r.zone = demande.zone / g;
    r.k = demande.k * g;
    const auto x = preparer(r);
    if (x->face.isNull())
        return;
    if (!r.arrivee.isEmpty() && r.arrivee != QLatin1String("relief")) {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.translate(r.centre);
        p.scale(g, g);
        autresArrivees(p, *x, r, f);
        p.restore();
        return;
    }

    // la caméra part presque au ras du sol et finit juste au-dessus
    static const double distance[] = {1247, 1234, 1201, 1166, 1160, 1218, 1339, 1500, 1700, 1776};
    static const double hauteur[] = {17.1, 18.6, 23.3, 31.8, 43.9, 57.4, 69.4, 80.0, 87.0, 90.0};
    static const double rotation[] = {55.5, 53.5, 47.0, 36.9, 26.4, 17.9, 11.9, 7.5, 3.5, 0};
    const double t = std::min(f, FIN) / FIN, seconde = f * 0.15; // le mouvement est joué 3,75 fois plus vite
    Scene s;
    s.el = courbe(hauteur, 10, t) * PI / 180;
    s.r = courbe(distance, 10, t);
    s.lacet = -courbe(rotation, 10, t) * PI / 180;
    const double grand = 0.3935 + 0.6065 * std::clamp((f - 8.3) / 37, 0.0, 1.0);
    s.e = (1.09 - 0.09 * doux(t)) * grand * (1776 - 120 - EPAISSEUR) / (FOCALE * UNITE);
    const double sol = 60 + 60 * doux((seconde - 1.64) / 0.6) + 392 * std::pow(1 - std::clamp((seconde - 1.24) / 0.4, 0.0, 1.0), 3);

    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(r.centre);
    p.scale(g, g);
    p.setOpacity(std::clamp((f - 8.2) / 0.6, 0.0, 1.0));
    effet(p, [&s](double a, double b) { return s.point(a, b, 50); }, r, f);

    // les couches, de bas en haut : la tranche, puis le liseré, puis le logo
    const double w = x->taille.width() * UNITE / 2, h = x->taille.height() * UNITE / 2;
    auto couche = [&](const QImage &im, double z) {
        const QPolygonF coins{s.point(-w, -h, z), s.point(w, -h, z), s.point(w, h, z), s.point(-w, h, z)};
        const QRectF b(0, 0, im.width(), im.height());
        QTransform tr;
        if (QTransform::quadToQuad(QPolygonF({b.topLeft(), b.topRight(), b.bottomRight(), b.bottomLeft()}), coins, tr)) {
            p.save();
            p.setTransform(tr, true);
            p.drawImage(QPointF(0, 0), im);
            p.restore();
        }
    };
    const double visible = QLineF(s.point(0, 0, sol), s.point(0, 0, sol + EPAISSEUR)).length() * r.k;
    const double cote = visible > 0.3 ? 1 : 0;
    if (cote > 0) {
        const int n = std::clamp(int(std::ceil(visible / 0.5)), 2, 160), tons = 8;
        QImage teintes[tons];
        for (int i = 0; i < tons; ++i)
            teintes[i] = peinte(formeTranche(*x, r), melange(r.tranche.darker(106), r.tranche.lighter(103), double(i) / (tons - 1)));
        for (int i = 0; i < n; ++i)
            couche(teintes[std::min(tons - 1, i * tons / n)], sol + EPAISSEUR * i / n);
    }
    couche(lisere(*x, r), sol + EPAISSEUR);
    couche(avecReflet(x->face, r, f), sol + EPAISSEUR);

    // le trait fin qui fait le tour du logo
    const double q = seconde - 3.88;
    if (q > 0 && q < 3.2) {
        const double a1 = doux((q - 0.35) / 2.85), a2 = doux(q / 2.85);
        p.setBrush(Qt::NoBrush);
        for (const QPolygonF &tour : x->tours) {
            const int n = int(tour.size()), i1 = int(a1 * (n - 1)), i2 = int(a2 * (n - 1));
            QPolygonF bout;
            for (int i = i1; i <= i2; ++i)
                bout << s.point(tour[i].x() * UNITE, tour[i].y() * UNITE, sol);
            if (bout.size() < 2)
                continue;
            QColor c = r.lisere;
            c.setAlphaF(c.alphaF() * 0.7f);
            p.setPen(QPen(c, std::max(0.7 / r.k, 0.8), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(bout);
        }
    }
    p.restore();
}

} // namespace logo3d
