#include "bandeaux_clip.h"

#include "texte_anime.h"
#include "titres.h"

#include <QConicalGradient>
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QTextBoundaryFinder>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace bandeaux {

namespace {

constexpr double PI = 3.14159265358979323846;

double borne(double x) { return std::clamp(x, 0.0, 1.0); }
double va(double t, double a, double b) { return borne((t - a) / (b - a)); } // 0 avant a, 1 après b
double doux(double x) { return 1 - std::pow(1 - x, 4); }
double accel(double x) { return x * x * x; }
double milieu(double x) { return x * x * (3 - 2 * x); }
double rebond(double x) { return x < 1 ? 1 + 2.2 * std::pow(x - 1, 3) + 1.2 * (x - 1) * (x - 1) : 1; }

QColor fondu(QColor c, double a)
{
    c.setAlphaF(float(borne(a) * c.alphaF()));
    return c;
}
double clarte(const QColor &c) { return 0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue(); }

QLinearGradient degrade(const Titre &t, double x0, double x1)
{
    QLinearGradient g(x0, 0, x1, 0);
    g.setColorAt(0, t.couleurClip2);
    g.setColorAt(1, t.couleurBarre);
    return g;
}
// texte posé sur nos couleurs (année) : blanc, ou presque noir si elles sont claires
QColor surCouleur(const Titre &t)
{
    return clarte(t.couleurBarre) + clarte(t.couleurClip2) > 350 ? QColor(20, 22, 30) : QColor(Qt::white);
}

// ---- textes ---------------------------------------------------------------------------------------------------
struct Texte {
    QString s;
    QFont police;
    double z = 1;       // réduit quand le texte est trop long
    double largeur = 0; // réduction comprise
};

Texte texte(const Titre &t, const QString &s, int pixels, bool artiste, double place)
{
    Texte x;
    x.s = artiste ? s.simplified().toUpper() : s.simplified();
    x.police = QFont(t.police);
    x.police.setPixelSize(pixels);
    x.police.setWeight(!t.gras ? QFont::Normal : artiste ? QFont::DemiBold : QFont::Bold);
    x.police.setItalic(t.italique);
    x.police.setHintingPreference(QFont::PreferNoHinting);
    if (artiste && texteanime::separable(x.s))
        x.police.setLetterSpacing(QFont::AbsoluteSpacing, 6);
    x.largeur = QFontMetricsF(x.police).horizontalAdvance(x.s);
    if (x.largeur > place && place > 0) {
        x.z = place / x.largeur;
        x.largeur = place;
    }
    return x;
}

struct Morceau {
    QString s;
    double x = 0; // depuis le début du texte, réduction comprise
};
// Lettres (signes entiers), ou le texte d'un seul tenant pour les écritures dont les lettres se lient.
std::vector<Morceau> lettres(const Texte &t)
{
    std::vector<Morceau> l;
    if (!texteanime::separable(t.s)) {
        l.push_back({t.s, 0});
        return l;
    }
    const QFontMetricsF fm(t.police);
    QTextBoundaryFinder b(QTextBoundaryFinder::Grapheme, t.s);
    for (int de = 0, a = int(b.toNextBoundary()); a > 0; de = a, a = int(b.toNextBoundary()))
        l.push_back({t.s.mid(de, a - de), fm.horizontalAdvance(t.s.left(de)) * t.z});
    return l;
}

void ecrire(QPainter &p, const Texte &t, const QString &s, QPointF place, const QColor &c, double a, bool ombre)
{
    if (a <= 0.004 || s.trimmed().isEmpty())
        return;
    QPainterPath ch;
    ch.addText(0, 0, t.police, s);
    ch = QTransform::fromTranslate(place.x(), place.y()).scale(t.z, t.z).map(ch);
    if (ombre) // ombre douce : lisible sur une image claire
        for (const auto &[l, o] : {std::pair(18.0, 0.06), std::pair(12.0, 0.1), std::pair(7.0, 0.17), std::pair(3.4, 0.3), std::pair(2.0, 0.5)})
            p.strokePath(ch.translated(0, 2), QPen(QColor(0, 0, 0, int(255 * o * a)), l, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.fillPath(ch, fondu(c, a));
}

// (elle suit la taille du titre : « f » = 1 pour celle du style ; « base » : ligne de base du texte à côté)
double largeurPastille(const Texte &t, double f) { return t.s.isEmpty() ? 0 : (t.largeur + 34) * f; }
void pastille(QPainter &p, const Titre &t, const Texte &annee, double x0, double base, double f, double a)
{
    constexpr double x = 0, y = -32;
    const double l = largeurPastille(annee, 1);
    if (l <= 0 || a <= 0)
        return;
    p.save();
    p.setOpacity(p.opacity() * a);
    p.translate(x0, base);
    p.scale(f, f);
    p.setClipRect(QRectF(x, y, l * a, 42));
    p.setPen(Qt::NoPen);
    p.setBrush(degrade(t, x, x + l));
    p.drawRoundedRect(QRectF(x, y, l, 42), 21, 21);
    ecrire(p, annee, annee.s, {x + 17, y + 30.5}, surCouleur(t), 1, false);
    p.restore();
}

// ---- logo -----------------------------------------------------------------------------------------------------
struct Logo {
    QImage image;
    bool sombre = false; // logo foncé : il lui faut un fond clair
};
// Logo réduit à « pixels » de côté (gardé d'une image à l'autre).
const Logo &logo(const Titre &t, int pixels)
{
    static thread_local Logo garde;
    static thread_local QByteArray source;
    static thread_local int cote = 0;
    if (cote != pixels || source != t.logo) {
        source = t.logo;
        cote = pixels;
        garde = {};
        QImage im;
        if (!t.logo.isEmpty() && im.loadFromData(t.logo)) {
            im = im.convertToFormat(QImage::Format_ARGB32);
            const QImage petit = im.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            double clairs = 0, poids = 0;
            for (int y = 0; y < petit.height(); ++y)
                for (int x = 0; x < petit.width(); ++x) {
                    const QColor c = petit.pixelColor(x, y);
                    clairs += clarte(c) > 100 ? c.alphaF() : 0;
                    poids += c.alphaF();
                }
            // (un logo qui a son propre fond foncé et un dessin clair se lit très bien partout)
            garde.sombre = poids > 0 && clairs / poids < 0.06 && petit.pixelColor(0, 0).alpha() < 128;
            garde.image = im.scaled(std::max(1, pixels), std::max(1, pixels), Qt::KeepAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        }
    }
    return garde;
}
void poserLogo(QPainter &p, const Logo &l, const QRectF &zone, bool fondClair)
{
    if (l.image.isNull())
        return;
    QRectF z = zone;
    if (l.sombre && fondClair) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(246, 247, 252));
        p.drawRoundedRect(zone, zone.width() * 0.16, zone.width() * 0.16);
        z = zone.marginsRemoved(QMarginsF(zone.width(), zone.width(), zone.width(), zone.width()) * 0.12);
    }
    const QSizeF q = QSizeF(l.image.size()).scaled(z.size(), Qt::KeepAspectRatio);
    p.drawImage(QRectF(z.center() - QPointF(q.width(), q.height()) / 2, q), l.image);
}
// Pas de logo : une note de musique sur la pochette.
void note(QPainter &p, const Titre &t, double c)
{
    QPainterPath n;
    n.setFillRule(Qt::WindingFill);
    const double u = c / 100;
    n.addEllipse(QPointF(-15 * u, 20 * u), 11 * u, 8.5 * u);
    n.addEllipse(QPointF(19 * u, 13 * u), 11 * u, 8.5 * u);
    n.addRect(QRectF(-8.5 * u, -24 * u, 4.5 * u, 44 * u));
    n.addRect(QRectF(25.5 * u, -31 * u, 4.5 * u, 44 * u));
    n.addPolygon(QPolygonF({{-8.5 * u, -24 * u}, {30 * u, -31 * u}, {30 * u, -19 * u}, {-8.5 * u, -12 * u}, {-8.5 * u, -24 * u}}));
    p.fillPath(n, degrade(t, -26 * u, 30 * u));
}

void ombreBoite(QPainter &p, const QRectF &r, double rayon, int force)
{
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, force));
    for (double d : {12.0, 7.0, 3.0})
        p.drawRoundedRect(r.adjusted(-d, -d + 5, d, d + 5), rayon + d, rayon + d);
}

// Repère commun : bas à gauche de l'image, sur 1080 lignes (images verticales : un peu plus petit).
double echelle(const Titre &t, QSize taille)
{
    return std::min(taille.height() / 1080.0, taille.width() / 1400.0) * std::clamp(t.taille, 10, 400) / 44.0;
}
void repere(QPainter &p, QSize taille, double k)
{
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.translate(0, taille.height());
    p.scale(k, k);
    p.translate(0, -1080);
}

// ---- 1. vinyle ------------------------------------------------------------------------------------------------
void vinyle(QPainter &p, const Titre &t, double k, double largeur, double f, double s, double phase)
{
    constexpr double c = 216, x = 110, y = 766, r = c * 0.475;
    const double e = rebond(va(f, 2, 20)), part = accel(va(s, 23, 38));
    const double sort = milieu(va(f, 14, 34)) * (1 - milieu(va(s, 10, 24)));
    const double cy = y + c / 2 + 260 * part, a = va(f, 2, 8) * (1 - part);

    // le disque
    p.save();
    p.setOpacity(a);
    p.translate(x + c / 2 + sort * c * 0.56, cy);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 26));
    for (double d : {14.0, 9.0, 5.0})
        p.drawEllipse(QPointF(0, 6), r + d, r + d);
    p.setBrush(QColor(17, 17, 20));
    p.drawEllipse(QPointF(0, 0), r, r);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 9; ++i) {
        p.setPen(QPen(QColor(255, 255, 255, i % 3 ? 15 : 34), 1.2));
        p.drawEllipse(QPointF(0, 0), r * (0.46 + 0.058 * i), r * (0.46 + 0.058 * i));
    }
    QConicalGradient reflet(0, 0, 35); // il ne tourne pas : la lumière vient toujours du même côté
    for (const auto &[q, o] : {std::pair(0.0, 0), std::pair(0.06, 62), std::pair(0.13, 0), std::pair(0.5, 0), std::pair(0.56, 62),
                               std::pair(0.63, 0), std::pair(1.0, 0)})
        reflet.setColorAt(q, QColor(255, 255, 255, o));
    p.setPen(Qt::NoPen);
    p.setBrush(reflet);
    p.drawEllipse(QPointF(0, 0), r, r);
    p.rotate(360 * phase);
    p.setBrush(degrade(t, -r * 0.4, r * 0.4));
    p.drawEllipse(QPointF(0, 0), r * 0.4, r * 0.4);
    const Texte an = texte(t, t.annee, std::max(1, 19 * t.partTitre / 100), false, r * 0.66);
    ecrire(p, an, an.s, {-an.largeur / 2, -r * 0.17}, surCouleur(t), 1, false);
    p.setPen(Qt::NoPen);
    p.setBrush(fondu(surCouleur(t), 0.6));
    p.drawRect(QRectF(-15, r * 0.2, 30, 3));
    p.setBrush(QColor(17, 17, 20));
    p.drawEllipse(QPointF(0, 0), 7, 7);
    p.restore();

    // la pochette
    p.save();
    p.setOpacity(a);
    p.translate(x + c / 2, cy);
    p.scale(0.6 + 0.4 * e, 0.6 + 0.4 * e);
    p.rotate(-9 * (1 - e));
    const QRectF boite(-c / 2, -c / 2, c, c);
    ombreBoite(p, boite, 14, 30);
    const Logo &l = logo(t, int(std::ceil(c * 0.66 * k)));
    QLinearGradient g(-c / 2, -c / 2, c / 2, c / 2);
    g.setColorAt(0, l.sombre ? QColor(250, 251, 255) : QColor(42, 46, 66));
    g.setColorAt(1, l.sombre ? QColor(214, 219, 234) : QColor(14, 17, 26));
    p.setBrush(g);
    p.drawRoundedRect(boite, 14, 14);
    if (l.image.isNull())
        note(p, t, c);
    else
        poserLogo(p, l, boite.adjusted(c * 0.17, c * 0.17, -c * 0.17, -c * 0.17), false);
    if (const double br = va(f, 40, 62); br > 0 && br < 1) { // un reflet passe une fois
        QPainterPath q;
        q.addRoundedRect(boite, 14, 14);
        p.setClipPath(q);
        p.rotate(20);
        const double u = -c + br * 2 * c;
        QLinearGradient b(u - 46, 0, u + 46, 0);
        b.setColorAt(0, QColor(255, 255, 255, 0));
        b.setColorAt(0.5, QColor(255, 255, 255, 70));
        b.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(QRectF(u - 46, -c, 92, 2 * c), b);
    }
    p.restore();

    // les textes montent lettre par lettre
    const double tx = x + c * 1.62, place = largeur - tx - 60;
    auto monter = [&](const Texte &m, double bx, double by, const QColor &col, double debut, double fin, double pas, double haut) {
        const auto ls = lettres(m);
        const double n = double(std::max<size_t>(1, ls.size())), p1 = std::min(pas, 22.0 / n), p2 = std::min(0.5, 8.0 / n);
        for (size_t i = 0; i < ls.size(); ++i) {
            const double en = doux(va(f, debut + double(i) * p1, debut + double(i) * p1 + 13));
            const double so = accel(va(s, fin + double(i) * p2, fin + double(i) * p2 + 9));
            ecrire(p, m, ls[i].s, {bx + ls[i].x, by + haut * (1 - en) + haut * so}, col, en * (1 - so), t.ombre);
        }
    };
    // mêmes proportions que les barres : l'artiste (44) plus grand que le titre (34)
    const double ft = t.partTitre / 100.0, fa = t.partArtiste / 100.0, base = 871.7 + (34.56 * ft + 66 * fa) / 2; // en face de la pochette
    monter(texte(t, t.texte, int(std::lround(48 * ft)), false, place), tx, base - 66 * fa, t.couleur, 26, 3, 1.1, 34);
    monter(texte(t, t.sousTexte, int(std::lround(62 * fa)), false, place), tx, base, t.couleurArtiste, 26, 0, 0.8, 28);
}

// ---- 2. onde sonore -------------------------------------------------------------------------------------------
void onde(QPainter &p, const Titre &t, double k, double largeur, double f, double s, double phase)
{
    constexpr double x = 120, y = 946;
    const Logo &lg = logo(t, int(std::ceil(124 * k)));
    const double place = largeur - x - 60 - (lg.image.isNull() ? 0 : 210);
    const double ft = t.partTitre / 100.0, fa = t.partArtiste / 100.0, haut = 808 - 59 * (ft - 1); // l'artiste, au-dessus du titre
    const Texte annee = texte(t, t.annee, 27, false, 400), titre = texte(t, t.texte, int(std::lround(78 * ft)), false, place);
    const double lp = largeurPastille(annee, ft);
    const Texte artiste = texte(t, t.sousTexte, int(std::lround(35 * fa)), true, place - (lp > 0 ? lp + 22 : 0));
    const double l = std::min(place, std::max({titre.largeur, artiste.largeur + (lp > 0 ? lp + 22 : 0), 560.0}) + 40);
    const double tete = milieu(va(f, 4, 34)), fin = milieu(va(s, 8, 30));

    const int n = std::max(8, int(l / 13));
    QRandomGenerator g(4);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < n; ++i) {
        const double u = double(i) / (n - 1), ph = g.generateDouble() * 2 * PI, force = 0.5 + 0.5 * g.generateDouble();
        const int tours = 3 + int(g.bounded(3)); // battements pendant une période
        if (tete <= 0 || fin >= 1 || u > tete || u < fin)
            continue;
        const double age = tete < 1 ? va(tete * 30, u * 30, u * 30 + 7) : 1;
        const double frappe = tete < 1 ? std::exp(-std::pow((tete - u) * 9, 2)) : fin > 0 ? std::exp(-std::pow((u - fin) * 9, 2)) : 0;
        const double h = 5 + 24 * force * age * (0.5 + 0.5 * std::sin(ph + 2 * PI * tours * phase)) * (0.35 + 0.65 * std::sin(PI * u))
                         + 46 * frappe * force;
        auto mele = [u](int a, int b) { return int(std::lround(a * (1 - u) + b * u)); };
        const QColor &c1 = t.couleurClip2, &c2 = t.couleurBarre;
        p.setBrush(QColor(0, 0, 0, 60));
        p.drawRoundedRect(QRectF(x + u * l - 4, y - h / 2 - 1, 9, h + 4), 4, 4);
        p.setBrush(QColor(mele(c1.red(), c2.red()), mele(c1.green(), c2.green()), mele(c1.blue(), c2.blue())));
        p.drawRoundedRect(QRectF(x + u * l - 3, y - h / 2, 6, h), 3, 3);
    }
    for (double u : {tete, fin}) // point de lumière qui trace l'onde, puis l'efface
        if (u > 0 && u < 1) {
            QRadialGradient lum(x + u * l, y, 70);
            lum.setColorAt(0, QColor(255, 255, 255, 235));
            lum.setColorAt(0.14, fondu(t.couleurClip2.lighter(110), 0.6));
            lum.setColorAt(1, fondu(t.couleurBarre, 0));
            p.setBrush(lum);
            p.drawEllipse(QPointF(x + u * l, y), 70, 70);
        }

    // textes découverts au passage de la lumière : flous, puis nets
    // (le point de lumière accélère puis ralentit : instant où il passe à la place « u »)
    auto passage = [](double u) { return 0.5 - std::sin(std::asin(1 - 2 * u) / 3); };
    auto passer = [&](const Texte &m, double by, const QColor &col, double retard) {
        for (const Morceau &q : lettres(m)) {
            const double u = borne(q.x / l), d0 = 4 + 30 * passage(u) + retard, s0 = 7 + 22 * passage(u);
            const double en = doux(va(f, d0, d0 + 15)), so = accel(va(s, s0, s0 + 7)), a = en * (1 - so);
            const double flou = (1 - en) * 9 + so * 8;
            if (a < 0.01)
                continue;
            if (flou > 0.6) {
                for (int j = 0; j < 9; ++j)
                    ecrire(p, m, q.s, {x + q.x + flou * std::cos(j * 0.7), by + flou * std::sin(j * 0.7)}, col, a / 7, false);
            } else {
                ecrire(p, m, q.s, {x + q.x, by}, col, a, t.ombre);
            }
        }
    };
    passer(titre, 894, t.couleur, 2);
    passer(artiste, haut, t.couleurArtiste, 5);
    pastille(p, t, annee, x + artiste.largeur + (artiste.s.isEmpty() ? 0 : 22), haut, ft, doux(va(f, 38, 54)) * (1 - accel(va(s, 0, 10))));

    // le logo, au bout de l'onde, bat avec elle
    const double a = va(f, 32, 40) * (1 - accel(va(s, 10, 26)));
    if (lg.image.isNull() || a <= 0)
        return;
    const double e = rebond(va(f, 32, 50)), cote = 120 * (0.5 + 0.5 * e) * (1 + 0.03 * std::sin(2 * PI * 4 * phase));
    const QPointF c(x + l + 96, y - 62);
    p.save();
    p.setOpacity(a);
    p.setBrush(Qt::NoBrush);
    for (int j = 0; j < 2; ++j) {
        const double z = std::fmod(phase * 2 + j * 0.5, 1.0);
        p.setPen(QPen(fondu(t.couleurBarre, 0.55 * (1 - z) * va(f, 48, 54) * (1 - va(s, 0, 8))), 3));
        p.drawEllipse(c, 66 + 46 * z, 66 + 46 * z);
    }
    poserLogo(p, lg, QRectF(c.x() - cote / 2, c.y() - cote / 2, cote, cote), true);
    p.restore();
}

// ---- 3. pixels ------------------------------------------------------------------------------------------------
void pixels(QPainter &p, const Titre &t, QSize taille, double k, double largeur, double f, double s)
{
    constexpr double x = 110;
    const Logo &lg = logo(t, int(std::ceil(128 * k)));
    const double gauche = lg.image.isNull() ? 36 : 176, place = largeur - x - gauche - 50 - 60;
    // hauteur du bandeau selon les deux tailles (162 pour celles du style) ; il grandit vers le haut
    const double ft = t.partTitre / 100.0, fa = t.partArtiste / 100.0;
    const double ligne1 = 22 + 56 * ft, ligne2 = ligne1 + std::max(26 * fa + 17 * ft + 10, t.annee.simplified().isEmpty() ? 0 : 4 + 49 * ft);
    const double contenu = ligne2 + 21 + 10 * std::max(ft, fa), h = std::max(lg.image.isNull() ? 0.0 : 162.0, contenu), y = 948 - h;
    const double descend = y + (h - contenu) / 2;
    const Texte annee = texte(t, t.annee, 27, false, 400), titre = texte(t, t.texte, int(std::lround(76 * ft)), false, place);
    const double lp = largeurPastille(annee, ft);
    const Texte artiste = texte(t, t.sousTexte, int(std::lround(35 * fa)), true, place - (lp > 0 ? lp + 18 : 0));
    const double l = gauche + std::max({titre.largeur, artiste.largeur + (lp > 0 ? lp + 18 : 0), 150.0}) + 46;

    // Le bandeau terminé, dessiné une fois (en vrais points de l'image : les pixels s'y emboîtent sans couture).
    const int c = std::max(2, int(std::lround(18 * k)));
    const QPoint coin(int(std::floor(x * k)) - 2 * c, int(std::floor(taille.height() + (y - 1080) * k)) - 2 * c);
    const int nx = int(std::ceil(l * k / c)) + 4, ny = int(std::ceil(h * k / c)) + 4;
    static thread_local QImage fini;
    static thread_local QByteArray cle;
    const QByteArray cleIci = QByteArray::number(taille.width()) + 'x' + QByteArray::number(taille.height())
                              + QJsonDocument(t.versJson()).toJson(QJsonDocument::Compact);
    if (cle != cleIci) {
        cle = cleIci;
        fini = QImage(nx * c, ny * c, QImage::Format_ARGB32_Premultiplied);
        fini.fill(Qt::transparent);
        QPainter q(&fini);
        q.translate(-coin);
        repere(q, taille, k);
        const QRectF boite(x, y, l, h);
        const bool clair = clarte(t.couleur) < 90; // titre foncé : bandeau clair
        ombreBoite(q, boite, 18, 24);
        q.setBrush(clair ? QColor(248, 249, 253, 235) : QColor(14, 17, 26, 225));
        q.drawRoundedRect(boite, 18, 18);
        poserLogo(q, lg, QRectF(x + 20, y + (h - 128) / 2, 128, 128), !clair);
        ecrire(q, titre, titre.s, {x + gauche, descend + ligne1}, t.couleur, 1, t.ombre && !clair);
        ecrire(q, artiste, artiste.s, {x + gauche + 3, descend + ligne2}, t.couleurArtiste, 1, t.ombre && !clair);
        pastille(q, t, annee, x + gauche + 3 + artiste.largeur + (artiste.s.isEmpty() ? 0 : 18), descend + ligne2, ft, 1);
    }

    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const bool pose = f >= 46 && s < 0;
    if (pose)
        p.drawImage(coin, fini);
    const double z = va(f, 48, 72); // un frisson de pixels traverse une fois le bandeau
    if (pose && z >= 1)
        return;
    QPainterPath dedans;
    if (pose) {
        dedans.addRoundedRect(QRectF(x * k, taille.height() + (y - 1080) * k, l * k, h * k), 18 * k, 18 * k);
        p.setClipPath(dedans);
    }
    const std::array<QColor, 5> teintes = {t.couleurClip2, t.couleurBarre, t.couleurBarre, t.couleurBarre.lighter(130), QColor(Qt::white)};
    QRandomGenerator g(9);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const double u = double(i) / nx, d = std::min(33.0, 2 + u * 22 + g.generateDouble() * 9), fin = u * 14 + g.generateDouble() * 8;
            const double a = g.generateDouble() * 2 - 1, b = 0.3 + 0.7 * g.generateDouble();
            const QColor &col = teintes[g.bounded(5)];
            const QRect ici(i * c, j * c, c, c);
            const bool bord = i < 1 || j < 1 || i >= nx - 1 || j >= ny - 1; // hors du bandeau : seulement son ombre
            if (pose) {
                const double o = std::exp(-std::pow((u - z * 1.2 + 0.1) * 14 + a, 2)) * b;
                if (o > 0.05)
                    p.fillRect(ici.translated(coin).adjusted(1, 1, -1, -1), fondu(col, o * 0.42));
                continue;
            }
            const double en = doux(va(f, d, d + 13)), so = accel(va(s, fin, fin + 13)), v = en * (1 - so);
            if (v <= 0.01)
                continue;
            if (v >= 1) {
                p.drawImage(ici.topLeft() + coin, fini, ici);
                continue;
            }
            const QPointF place(coin.x() + ici.x() + k * (-190 * (1 - en) * b + 220 * so * b),
                                coin.y() + ici.y() + k * (a * 120 * (1 - en) - 90 * so * b + a * 50 * so));
            const double vrai = va(v, 0.93, 1);
            if (vrai > 0) {
                p.setOpacity(vrai);
                p.drawImage(QRectF(place, QSizeF(c, c)), fini, QRectF(ici));
                p.setOpacity(1);
            }
            if (!bord) {
                const double cote = c * (0.35 + 0.65 * v), m = (c - cote) / 2;
                p.fillRect(QRectF(place.x() + m, place.y() + m, cote, cote), fondu(col, std::min(1.0, v * 1.6) * (1 - vrai) * 0.92));
            }
        }
}

} // namespace

bool connu(const QString &style)
{
    return style == QLatin1String("vinyle") || style == QLatin1String("onde") || style == QLatin1String("pixels");
}
double dureeEntree(const QString &style)
{
    return style == QLatin1String("vinyle") ? 62 : style == QLatin1String("onde") ? 54 : 72;
}
double dureeSortie(const QString &style)
{
    return style == QLatin1String("vinyle") ? 39 : 37;
}
double periode(const QString &style)
{
    return style == QLatin1String("vinyle") ? 3.2 : style == QLatin1String("onde") ? 4 : 0;
}

QImage dessiner(const Titre &t, QSize taille, double f, double s, double phase)
{
    QImage image(taille, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const double k = echelle(t, taille), largeur = taille.width() / k;
    QPainter p(&image);
    if (t.styleClip == QLatin1String("pixels")) {
        pixels(p, t, taille, k, largeur, f, s);
        return image;
    }
    repere(p, taille, k);
    if (t.styleClip == QLatin1String("vinyle"))
        vinyle(p, t, k, largeur, f, s, phase);
    else
        onde(p, t, k, largeur, f, s, phase);
    return image;
}

} // namespace bandeaux
