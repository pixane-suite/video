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
    QImage face, forme;       // mêmes dimensions, marge comprise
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

// Traits, croix et ronds qui jaillissent du logo à son arrivée.
void particules(QPainter &p, const Scene &s, const Reglages &r, double f)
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
    const double H = 50;
    for (int i = 0; i < 8; ++i) { // traits : partent du bord et s'éloignent
        const double angle = 2 * PI * (i + hasard(0.1, 0.9)) / 8, debut = 9.2 + hasard(0, 2.4), a = (f - debut) / 4.5;
        const double pres = hasard(190, 220), loin = pres + hasard(110, 190);
        if (a <= 0 || a >= 1.35)
            continue;
        const double d0 = pres + (loin - pres) * doux(a - 0.35), d1 = pres + (loin - pres) * doux(a);
        tracer({{s.point(d0 * std::cos(angle), d0 * std::sin(angle), H), s.point(d1 * std::cos(angle), d1 * std::sin(angle), H)}},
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
                tracer({{s.point(x - cx, y - cy, H), s.point(x + cx, y + cy, H)}}, r.lisere, 2.0 * t / grand);
            }
        } else {
            QPolygonF rond;
            for (int j = 0; j <= 28; ++j)
                rond << s.point(x + t * 0.8 * std::cos(2 * PI * j / 28), y + t * 0.8 * std::sin(2 * PI * j / 28), H);
            tracer(rond, r.particules, 2.0 * (1 - a * 0.6));
        }
    }
}

} // namespace

void dessiner(QPainter &p, const Reglages &r, double f)
{
    if (f <= 8.2)
        return;
    const auto x = preparer(r);
    if (x->face.isNull())
        return;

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
    p.setOpacity(std::clamp((f - 8.2) / 0.6, 0.0, 1.0));
    particules(p, s, r, f);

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
            teintes[i] = peinte(x->forme, melange(r.tranche.darker(106), r.tranche.lighter(103), double(i) / (tons - 1)));
        for (int i = 0; i < n; ++i)
            couche(teintes[std::min(tons - 1, i * tons / n)], sol + EPAISSEUR * i / n);
    }
    couche(peinte(x->forme, r.lisere), sol + EPAISSEUR);
    couche(x->face, sol + EPAISSEUR);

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
