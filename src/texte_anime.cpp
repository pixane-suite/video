#include "texte_anime.h"

#include <QFontMetricsF>
#include <QImage>
#include <QLinearGradient>
#include <QPainterPath>
#include <QPolygonF>
#include <QRandomGenerator>
#include <QTextBoundaryFinder>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace texteanime {

namespace {

constexpr double PI = 3.14159265358979;

double ralenti(double a)
{
    return 1 - std::pow(1 - std::clamp(a, 0.0, 1.0), 3);
}

double retour(double a) // dépasse un peu, puis revient
{
    a = std::clamp(a, 0.0, 1.0);
    const double c = 1.70158, u = a - 1;
    return 1 + (c + 1) * u * u * u + c * u * u;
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

// Une lettre (ou un mot, ou une ligne entière) à sa place.
struct Lettre {
    QString texte;
    QPainterPath chemin;
    QRectF case_;        // place dans la ligne
    const Ligne *ligne = nullptr;
    double hauteur = 0;
    // à cet instant
    QTransform t;
    double opacite = 1;
};

// Les écritures dont les lettres changent de forme selon leurs voisines ne sont pas découpées.
bool decoupable(const QString &s)
{
    for (const QChar c : s)
        switch (c.script()) {
        case QChar::Script_Latin:
        case QChar::Script_Greek:
        case QChar::Script_Cyrillic:
        case QChar::Script_Common:
        case QChar::Script_Inherited:
        case QChar::Script_Han:
        case QChar::Script_Hiragana:
        case QChar::Script_Katakana:
        case QChar::Script_Hangul:
        case QChar::Script_Unknown:
            break;
        default:
            return false;
        }
    return true;
}

QPainterPath chemin(const Ligne &l, const QString &s, double x)
{
    QPainterPath c;
    c.addText(0, 0, l.police, s);
    return QTransform::fromTranslate(l.place.x() + x * l.echelle, l.place.y()).scale(l.echelle, l.echelle).map(c);
}

QVector<Lettre> decouper(const QVector<Ligne> &lignes, bool parMots)
{
    QVector<Lettre> o;
    for (const Ligne &l : lignes) {
        const QFontMetricsF fm(l.police);
        const double h = fm.ascent() * l.echelle;
        auto ajouter = [&](qsizetype i, qsizetype j) {
            const QString s = l.texte.mid(i, j - i);
            if (s.trimmed().isEmpty())
                return;
            const double x = fm.horizontalAdvance(l.texte.left(i)), x2 = fm.horizontalAdvance(l.texte.left(j));
            Lettre q;
            q.texte = s;
            q.ligne = &l;
            q.hauteur = h;
            q.chemin = chemin(l, s, x);
            q.case_ = QRectF(l.place.x() + x * l.echelle, l.place.y() - h * 0.72, (x2 - x) * l.echelle, h * 0.72);
            o << q;
        };
        if (!decoupable(l.texte)) {
            ajouter(0, l.texte.size());
            continue;
        }
        QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, l.texte);
        qsizetype debut = 0;
        for (qsizetype p; (p = f.toNextBoundary()) >= 0;) {
            if (parMots && p < l.texte.size() && !l.texte[p].isSpace() && !l.texte[p - 1].isSpace())
                continue;
            ajouter(debut, p);
            debut = p;
        }
    }
    return o;
}

// Place d'une lettre pendant l'arrivée (les arrivées qui ne bougent pas les lettres sont traitées dans dessiner).
void bouger(Lettre &l, const QString &genre, double q, QRandomGenerator &g)
{
    auto hasard = [&g](double a, double b) { return a + (b - a) * g.generateDouble(); };
    const double h = l.hauteur, b = ralenti(q);
    const QPointF c = l.case_.center();
    QTransform t;
    auto autour = [&](const QTransform &m) { t = QTransform::fromTranslate(-c.x(), -c.y()) * m * QTransform::fromTranslate(c.x(), c.y()); };
    double dx = 0, dy = 0;
    if (genre == QLatin1String("monte")) {
        dy = 0.9 * h * (1 - b);
        l.opacite = q * 2;
    } else if (genre == QLatin1String("tombe")) {
        dy = -1.7 * h * (1 - rebonds(q));
        l.opacite = q * 5;
    } else if (genre == QLatin1String("pivote")) {
        // tourne autour de son axe vertical (perspective réglée sur la taille des lettres)
        const double angle = -110 * (1 - retour(q)) * PI / 180, loin = 2.2 * h;
        autour(QTransform(std::cos(angle), 0, std::sin(angle) / loin, 0, 1, 0, 0, 0, 1));
        l.opacite = q * 3;
    } else if (genre == QLatin1String("lettres")) {
        const double z = std::max(0.001, retour(q));
        autour(QTransform::fromScale(z, z));
        l.opacite = q * 4;
    } else if (genre == QLatin1String("vague")) {
        dy = std::sin((1 - q) * 2.6 * PI) * 0.55 * h * (1 - q);
        dx = -0.4 * h * (1 - b);
        l.opacite = q * 2.5;
    } else if (genre == QLatin1String("eparpille")) {
        const double angle = hasard(0, 2 * PI), loin = hasard(1.5, 5) * h, tour = hasard(-220, 220), z = hasard(0.4, 2.0);
        QTransform m;
        m.rotate(tour * (1 - b));
        m.scale(1 + (z - 1) * (1 - b), 1 + (z - 1) * (1 - b));
        autour(m);
        dx = std::cos(angle) * loin * (1 - b);
        dy = std::sin(angle) * loin * (1 - b);
        l.opacite = q * 2;
    } else if (genre == QLatin1String("mots")) {
        const double z = 1.35 - 0.35 * b;
        autour(QTransform::fromScale(z, z));
        dy = 0.25 * h * (1 - b);
        l.opacite = q * 2;
    }
    l.opacite = std::clamp(l.opacite, 0.0, 1.0);
    l.t = t * QTransform::fromTranslate(dx, dy);
}

// Une partie (0 à 1) du tour des lettres.
void tracer(QPainter &p, const QPainterPath &c, double part, const QPen &stylo)
{
    p.setPen(stylo);
    p.setBrush(Qt::NoBrush);
    for (const QPolygonF &poly : c.toSubpathPolygons()) {
        double total = 0;
        for (int i = 1; i < poly.size(); ++i)
            total += QLineF(poly[i - 1], poly[i]).length();
        double reste = total * part;
        QPolygonF bout;
        for (int i = 0; i < poly.size() && reste > 0; ++i) {
            if (i > 0) {
                const QLineF s(poly[i - 1], poly[i]);
                if (s.length() > reste) {
                    bout << s.pointAt(reste / s.length());
                    break;
                }
                reste -= s.length();
            }
            bout << poly[i];
        }
        if (bout.size() > 1)
            p.drawPolyline(bout);
    }
}

// Flou : trois moyennes glissantes de suite dans chaque sens (presque une gaussienne).
void flouter(std::vector<float> &v, int l, int h, double sigma)
{
    const int r = std::max(1, int(std::lround((std::sqrt(4 * sigma * sigma + 1) - 1) / 2)));
    const float part = 1.f / float(2 * r + 1);
    std::vector<float> ligne(size_t(std::max(l, h)));
    for (int passe = 0; passe < 3; ++passe) {
        for (int y = 0; y < h; ++y) {
            float *q = v.data() + size_t(y) * size_t(l);
            float somme = 0;
            for (int x = 0; x <= std::min(r, l - 1); ++x)
                somme += q[x];
            for (int x = 0; x < l; ++x) {
                ligne[size_t(x)] = somme * part;
                if (x + r + 1 < l)
                    somme += q[x + r + 1];
                if (x - r >= 0)
                    somme -= q[x - r];
            }
            std::copy_n(ligne.begin(), l, q);
        }
        // sens vertical : toute une ligne à la fois
        std::vector<float> somme(size_t(l), 0.f), sortie(v.size());
        auto rang = [&](std::vector<float> &w, int y) { return w.data() + size_t(y) * size_t(l); };
        auto ajouter = [&](int y, float signe) {
            const float *q = rang(v, y);
            for (int x = 0; x < l; ++x)
                somme[size_t(x)] += signe * q[x];
        };
        for (int y = 0; y <= std::min(r, h - 1); ++y)
            ajouter(y, 1);
        for (int y = 0; y < h; ++y) {
            float *q = rang(sortie, y);
            for (int x = 0; x < l; ++x)
                q[x] = somme[size_t(x)] * part;
            if (y + r + 1 < h)
                ajouter(y + r + 1, 1);
            if (y - r >= 0)
                ajouter(y - r, -1);
        }
        v.swap(sortie);
    }
}

// Néon : la lumière des lettres, forte tout près et de plus en plus faible en s'éloignant, sans palier visible.
// « tube » : épaisseur du trait qui éclaire (néon en tubes), 0 = les lettres pleines.
void lueur(QPainter &p, const QVector<Lettre> &lettres, const QColor &couleur, double force, double h, double tube = 0)
{
    const QTransform vue = p.combinedTransform();
    const double k = std::max(0.01, std::hypot(vue.m11(), vue.m12())), grand = h * k * 0.30;
    QRectF zone;
    for (const Lettre &l : lettres)
        if (l.opacite > 0.001)
            zone |= (l.t * vue).mapRect(l.chemin.boundingRect());
    const double marge = grand * 3.2;
    const QRect ecran(0, 0, p.device()->width(), p.device()->height());
    const QRect place = zone.adjusted(-marge, -marge, marge, marge).toAlignedRect()
                            .intersected(ecran.adjusted(-int(marge), -int(marge), int(marge), int(marge)));
    if (zone.isEmpty() || place.isEmpty())
        return;
    const int l = place.width(), hh = place.height();
    QImage masque(place.size(), QImage::Format_ARGB32_Premultiplied);
    masque.fill(Qt::transparent);
    {
        QPainter q(&masque);
        q.setRenderHint(QPainter::Antialiasing);
        for (const Lettre &x : lettres) {
            if (x.opacite <= 0.001)
                continue;
            q.setOpacity(x.opacite);
            q.setTransform(x.t * vue * QTransform::fromTranslate(-place.left(), -place.top()));
            if (tube > 0)
                q.strokePath(x.chemin, QPen(Qt::white, tube, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            else
                q.fillPath(x.chemin, Qt::white);
        }
    }
    std::vector<float> base(size_t(l) * size_t(hh));
    for (int y = 0; y < hh; ++y) {
        const QRgb *q = reinterpret_cast<const QRgb *>(masque.constScanLine(y));
        for (int x = 0; x < l; ++x)
            base[size_t(y) * size_t(l) + size_t(x)] = float(qAlpha(q[x])) / 255.f;
    }
    std::vector<float> lumiere(base.size(), 0.f);
    for (const auto &[taille, poids] : {std::pair{0.035, 0.55f}, {0.10, 0.75f}, {0.30, 0.85f}}) {
        std::vector<float> v = base;
        flouter(v, l, hh, std::max(0.8, h * k * taille));
        for (size_t i = 0; i < v.size(); ++i)
            lumiere[i] += poids * v[i];
    }
    const double opacite = p.opacity() * couleur.alphaF();
    const float r = float(couleur.redF()), g = float(couleur.greenF()), b = float(couleur.blueF());
    QImage halo(place.size(), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < hh; ++y) {
        QRgb *q = reinterpret_cast<QRgb *>(halo.scanLine(y));
        for (int x = 0; x < l; ++x) {
            const float i = lumiere[size_t(y) * size_t(l) + size_t(x)];
            const float a = float(opacite * (1 - std::exp(-1.9 * force * std::max(0.f, i)))) * 255.f;
            // arrondi au hasard (toujours le même à cet endroit) : pas de bandes dans les dégradés très doux
            quint32 n = quint32(x + place.left() + 4096) * 374761393u + quint32(y + place.top() + 4096) * 668265263u;
            n = (n ^ (n >> 13)) * 1274126177u;
            const float d = float((n ^ (n >> 16)) & 0xFFFF) / 65536.f;
            const int alpha = std::min(255, int(a + d));
            q[x] = qRgba(std::min(alpha, int(a * r + d)), std::min(alpha, int(a * g + d)), std::min(alpha, int(a * b + d)), alpha);
        }
    }
    p.save();
    p.setWorldTransform(QTransform());
    p.setViewTransformEnabled(false);
    p.setOpacity(1);
    p.drawImage(place.topLeft(), halo);
    p.restore();
}

// Néon en tubes : le contour des lettres devient un tube lumineux. Allumage lettre par lettre en grésillant, puis une
// lettre « fatiguée » clignote de temps en temps. « t » : secondes depuis le début (phase de l'effet).
constexpr double NEON_ALLUME = 2.0, NEON_CYCLE = 6.0, NEON_STABLE = 1000.0;

double eclatNeon(int k, int n, double t, bool cadre)
{
    QRandomGenerator g(quint32(77 + k * 131));
    const double debut = cadre ? 0.0 : 0.25 + (n > 1 ? double(k) / (n - 1) : 0) * 0.85 + g.generateDouble() * 0.15;
    if (t < debut)
        return 0;
    const double d = t - debut;
    if (d < 0.5) { // grésille : des éclats de plus en plus longs
        QRandomGenerator h(quint32(k * 7 + int(d * 25) * 1009 + 3));
        return h.generateDouble() < 0.3 + d * 1.2 ? 1 : 0.12;
    }
    if (t >= NEON_ALLUME && n > 3 && !cadre) {
        const double c = std::fmod(t - NEON_ALLUME, NEON_CYCLE);
        if (k == int(QRandomGenerator(4242 + n).bounded(n)) && c < 0.6) {
            const int tranche = int(c * 25);
            return tranche == 1 || tranche == 2 || tranche == 6 || tranche == 11 ? 0.15 : 1;
        }
    }
    return 1;
}

void peindreNeon(QPainter &p, const QVector<Lettre> &lettres, const Style &st, const Anim &an, double h)
{
    const int n = int(lettres.size());
    const double e = h * 0.055, t = an.phase;
    const bool deux = an.effet == QLatin1String("neon_deux"), cadre = an.effet == QLatin1String("neon_cadre");
    struct Tube {
        Lettre l;
        QColor c;
        double b;
    };
    QVector<Tube> tubes;
    int mot = 0;
    QRectF tout;
    for (int i = 0; i < n; ++i) {
        const Lettre &l = lettres[i];
        if (i > 0 && (l.ligne != lettres[i - 1].ligne || l.case_.left() - lettres[i - 1].case_.right() > h * 0.12))
            ++mot;
        tubes << Tube{l, deux && mot % 2 ? st.couleur : st.couleurEffet, eclatNeon(i, n, t, false)};
        tout |= l.t.mapRect(l.case_);
    }
    if (cadre && !tout.isEmpty()) {
        Lettre c = lettres.first();
        c.t = QTransform();
        c.opacite = 1;
        c.chemin = QPainterPath();
        c.chemin.addRoundedRect(tout.adjusted(-h * 0.45, -h * 0.5, h * 0.45, h * 0.45), h * 0.25, h * 0.25);
        tubes.prepend(Tube{c, st.couleurEffet, eclatNeon(n, n, t, true)});
    }
    const double opacite = p.opacity();
    auto avec = [](QColor c, double a) {
        c.setAlphaF(float(std::clamp(c.alphaF() * a, 0.0, 1.0)));
        return c;
    };
    auto melange = [](const QColor &a, const QColor &b, double q) {
        return QColor::fromRgbF(float(a.redF() * (1 - q) + b.redF() * q), float(a.greenF() * (1 - q) + b.greenF() * q),
                                float(a.blueF() * (1 - q) + b.blueF() * q), a.alphaF());
    };
    // tubes éteints (verre sombre), puis la lumière de chaque couleur, puis les tubes allumés et leur cœur presque blanc
    for (const Tube &x : tubes) {
        p.save();
        p.setOpacity(opacite * x.l.opacite);
        p.setTransform(x.l.t, true);
        p.strokePath(x.l.chemin, QPen(avec(x.c.darker(260), 0.55), e * 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.restore();
    }
    QVector<QColor> couleurs;
    for (const Tube &x : tubes)
        if (!couleurs.contains(x.c))
            couleurs << x.c;
    for (const QColor &c : couleurs) {
        QVector<Lettre> l;
        for (const Tube &x : tubes)
            if (x.c == c && x.b > 0) {
                Lettre q = x.l;
                q.opacite *= x.b * an.force;
                l << q;
            }
        if (!l.isEmpty())
            lueur(p, l, c, 1.25, h, e * 1.6);
    }
    for (const Tube &x : tubes) {
        if (x.b <= 0)
            continue;
        p.save();
        p.setOpacity(opacite * x.l.opacite * std::clamp(x.b * (0.35 + 0.65 * an.force), 0.0, 1.0));
        p.setTransform(x.l.t, true);
        p.strokePath(x.l.chemin, QPen(x.c, e * 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.strokePath(x.l.chemin, QPen(melange(x.c, Qt::white, 0.78), e * 0.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.restore();
    }
}

// ---------- effets du texte (deuxième série) ----------------------------------------------------------------------

// Chaque lettre, avec sa place et son opacité à cet instant.
template <class F> void pourChaque(QPainter &p, const QVector<Lettre> &lettres, F &&f)
{
    const double opacite = p.opacity();
    for (int i = 0; i < lettres.size(); ++i) {
        const Lettre &l = lettres[i];
        if (l.opacite <= 0.001)
            continue;
        p.save();
        p.setOpacity(opacite * l.opacite);
        p.setTransform(l.t, true);
        f(l, i);
        p.restore();
    }
}

// Dessine « f » dans une image à part (le texte et une marge), puis la pose : on peut y effacer des morceaux sans toucher
// à ce qui est dessous.
template <class F> void aPart(QPainter &p, const QVector<Lettre> &lettres, double marge, F &&f)
{
    const QTransform vue = p.combinedTransform();
    const double k = std::max(0.01, std::hypot(vue.m11(), vue.m12()));
    QRectF zone;
    for (const Lettre &l : lettres)
        if (l.opacite > 0.001)
            zone |= (l.t * vue).mapRect(l.chemin.boundingRect());
    const QRect place = zone.adjusted(-marge * k, -marge * k, marge * k, marge * k).toAlignedRect()
                            .intersected(QRect(0, 0, p.device()->width(), p.device()->height()));
    if (zone.isEmpty() || place.isEmpty())
        return;
    QImage im(place.size(), QImage::Format_ARGB32_Premultiplied);
    im.fill(Qt::transparent);
    {
        QPainter q(&im);
        q.setRenderHint(QPainter::Antialiasing);
        q.setTransform(vue * QTransform::fromTranslate(-place.left(), -place.top()));
        f(q);
    }
    p.save();
    p.setWorldTransform(QTransform());
    p.setViewTransformEnabled(false);
    p.drawImage(place.topLeft(), im);
    p.restore();
}

QRectF boite(const QVector<Lettre> &lettres)
{
    QRectF r;
    for (const Lettre &l : lettres)
        r |= l.t.mapRect(l.chemin.boundingRect());
    return r;
}

QColor teinte(QColor c, double alpha)
{
    c.setAlphaF(float(std::clamp(c.alphaF() * alpha, 0.0, 1.0)));
    return c;
}

// Effets qui dessinent tout le texte eux-mêmes ; renvoie faux si l'effet n'en fait pas partie.
bool effetEntier(QPainter &p, const QVector<Lettre> &lettres, const Style &st, const Anim &an, double h)
{
    const QString &e = an.effet;
    const QRectF tout = boite(lettres);
    auto remplir = [&](QPainter &q, const QBrush &b) { pourChaque(q, lettres, [&](const Lettre &l, int) { q.fillPath(l.chemin, b); }); };
    auto degradeVertical = [&](std::initializer_list<std::pair<double, QColor>> arrets) {
        QLinearGradient g(0, tout.top(), 0, tout.bottom());
        for (const auto &[a, c] : arrets)
            g.setColorAt(a, c);
        return QBrush(g);
    };
    if (e == QLatin1String("glitch")) { // l'image « saute » par moments : bandes décalées et couleurs séparées
        const bool saute = an.phase > 0 && an.force > 0;
        if (!saute) {
            remplir(p, st.couleur);
            return true;
        }
        QRandomGenerator g(quint32(an.phase * 1000) + 17);
        const double d = h * 0.06 * an.force;
        remplir(p, QColor(255, 0, 60, 170)); // (dessous, décalés)
        p.save();
        p.translate(-d, 0);
        remplir(p, QColor(0, 230, 255, 170));
        p.restore();
        for (int b = 0; b < 6; ++b) {
            const double y = tout.top() + tout.height() * b / 6.0, hb = tout.height() / 6.0;
            p.save();
            p.setClipRect(QRectF(tout.left() - h * 2, y, tout.width() + h * 4, hb), Qt::IntersectClip);
            p.translate((g.generateDouble() - 0.5) * h * 0.5 * an.force, 0);
            remplir(p, st.couleur);
            p.restore();
        }
        return true;
    }
    if (e == QLatin1String("chrome") || e == QLatin1String("dore") || e == QLatin1String("retro80")) {
        QBrush b;
        QColor bord;
        if (e == QLatin1String("chrome")) {
            b = degradeVertical({{0, QColor(250, 252, 255)}, {0.45, QColor(170, 180, 195)}, {0.5, QColor(70, 78, 92)}, {0.62, QColor(200, 208, 220)},
                                 {1, QColor(120, 128, 140)}});
            bord = QColor(40, 44, 52, 220);
        } else if (e == QLatin1String("dore")) {
            b = degradeVertical({{0, QColor(255, 244, 190)}, {0.4, QColor(232, 186, 82)}, {0.55, QColor(160, 110, 30)}, {0.7, QColor(240, 200, 100)},
                                 {1, QColor(150, 100, 25)}});
            bord = QColor(90, 55, 10, 220);
        } else {
            b = degradeVertical({{0, QColor(30, 40, 120)}, {0.45, QColor(120, 200, 255)}, {0.52, QColor(255, 255, 255)}, {0.53, QColor(60, 20, 70)},
                                 {0.75, QColor(255, 60, 170)}, {1, QColor(255, 200, 120)}});
            bord = QColor(255, 255, 255, 230);
            pourChaque(p, lettres, [&](const Lettre &l, int) { p.fillPath(l.chemin.translated(h * 0.05, h * 0.06), QColor(110, 30, 160, 200)); });
        }
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            p.strokePath(l.chemin, QPen(bord, h * 0.035, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.fillPath(l.chemin, b);
        });
        if (an.phase > 0 && an.phase < 1) { // éclat qui passe (or et chrome)
            const double large = std::max(tout.width() * 0.12, h * 0.6), x = tout.left() - large + (tout.width() + 2 * large) * an.phase;
            QLinearGradient d(QPointF(x - large / 2, tout.top()), QPointF(x + large / 2, tout.top() + large * 0.4));
            d.setColorAt(0, QColor(255, 255, 255, 0));
            d.setColorAt(0.5, QColor(255, 255, 255, int(230 * an.force)));
            d.setColorAt(1, QColor(255, 255, 255, 0));
            remplir(p, d);
        }
        return true;
    }
    if (e == QLatin1String("double")) { // deux contours, avec du vide entre eux
        aPart(p, lettres, h * 0.3, [&](QPainter &q) {
            pourChaque(q, lettres, [&](const Lettre &l, int) {
                q.strokePath(l.chemin, QPen(st.couleurEffet, h * 0.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                q.setCompositionMode(QPainter::CompositionMode_Clear);
                q.strokePath(l.chemin, QPen(Qt::black, h * 0.11, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                q.setCompositionMode(QPainter::CompositionMode_SourceOver);
            });
            remplir(q, st.couleur);
        });
        return true;
    }
    if (e == QLatin1String("coupe") || e == QLatin1String("tranches")) { // morceaux qui glissent et se rejoignent
        const int n = e == QLatin1String("coupe") ? 2 : 5;
        const double a = ralenti(std::clamp(an.phase, 0.0, 1.0));
        for (int b = 0; b < n; ++b) {
            const double y = tout.top() - h * 0.1 + (tout.height() + h * 0.2) * b / n, hb = (tout.height() + h * 0.2) / n;
            p.save();
            p.setClipRect(QRectF(tout.left() - tout.width() * 2, y, tout.width() * 5, hb + 0.5), Qt::IntersectClip);
            p.translate((b % 2 ? 1 : -1) * (1 - a) * (tout.width() * 0.5 + h), 0);
            p.setOpacity(p.opacity() * std::min(1.0, a * 2.5));
            remplir(p, st.couleur);
            p.restore();
        }
        if (e == QLatin1String("coupe") && a < 1 && a > 0) { // le trait de la coupe
            p.fillRect(QRectF(tout.left(), tout.center().y() - h * 0.01, tout.width(), h * 0.02), teinte(st.couleurEffet, 1 - a));
        }
        return true;
    }
    if (e == QLatin1String("craie") || e == QLatin1String("pochoir") || e == QLatin1String("tampon")) {
        const bool tampon = e == QLatin1String("tampon");
        p.save();
        if (tampon) { // posé d'un coup, de travers
            const double a = std::clamp(an.phase, 0.0, 1.0), z = 1 + 0.8 * std::pow(1 - a, 2);
            p.translate(tout.center());
            p.rotate(-7);
            p.scale(z, z);
            p.translate(-tout.center());
            p.setOpacity(p.opacity() * std::min(1.0, a * 3));
        }
        const QColor c = tampon ? st.couleurEffet : st.couleur;
        aPart(p, lettres, h * (tampon ? 0.9 : 0.2), [&](QPainter &q) {
            remplir(q, c);
            if (tampon) {
                const QRectF r = tout.adjusted(-h * 0.3, -h * 0.25, h * 0.3, h * 0.25);
                q.setPen(QPen(c, h * 0.06));
                q.setBrush(Qt::NoBrush);
                q.drawRoundedRect(r, h * 0.08, h * 0.08);
                q.setPen(QPen(c, h * 0.025));
                q.drawRoundedRect(r.adjusted(h * 0.1, h * 0.1, -h * 0.1, -h * 0.1), h * 0.05, h * 0.05);
            }
            q.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            if (e == QLatin1String("pochoir")) { // les ponts du pochoir
                q.fillRect(QRectF(tout.left() - h, tout.top() + tout.height() * 0.47, tout.width() + 2 * h, h * 0.06), Qt::black);
                pourChaque(q, lettres, [&](const Lettre &l, int) {
                    q.fillRect(QRectF(l.case_.center().x() - h * 0.025, tout.top() - h, h * 0.05, tout.height() + 2 * h), Qt::black);
                });
            } else { // grain : des points effacés (toujours les mêmes)
                QRandomGenerator g(99);
                const QRectF r = tampon ? tout.adjusted(-h * 0.4, -h * 0.35, h * 0.4, h * 0.35) : tout;
                const int n = int(std::clamp(r.width() * r.height() / (h * h) * (tampon ? 220 : 160), 50.0, 30000.0));
                q.setPen(Qt::NoPen);
                for (int i = 0; i < n; ++i) {
                    const double t = h * (0.006 + (tampon ? 0.03 : 0.018) * g.generateDouble() * g.generateDouble());
                    q.setBrush(QColor(0, 0, 0, 120 + g.bounded(136)));
                    q.drawEllipse(QPointF(r.left() + r.width() * g.generateDouble(), r.top() + r.height() * g.generateDouble()), t, t * (0.5 + g.generateDouble()));
                }
            }
        });
        p.restore();
        return true;
    }
    if (e == QLatin1String("led")) { // lettres faites de points lumineux
        const double pas = h * 0.085;
        QPainterPath points;
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            const QRectF r = l.chemin.boundingRect();
            QPainterPath pts;
            for (double y = std::floor(r.top() / pas) * pas; y <= r.bottom(); y += pas)
                for (double x = std::floor(r.left() / pas) * pas; x <= r.right(); x += pas)
                    if (l.chemin.contains(QPointF(x, y)))
                        pts.addEllipse(QPointF(x, y), pas * 0.36, pas * 0.36);
            p.fillPath(pts, teinte(st.couleur, 0.25));
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            p.fillPath(pts, st.couleurEffet);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            points.addPath(l.t.map(pts));
        });
        lumiere(p, points, st.couleurEffet, 0.9 * an.force, h * 0.5);
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            const QRectF r = l.chemin.boundingRect();
            QPainterPath pts;
            for (double y = std::floor(r.top() / pas) * pas; y <= r.bottom(); y += pas)
                for (double x = std::floor(r.left() / pas) * pas; x <= r.right(); x += pas)
                    if (l.chemin.contains(QPointF(x, y)))
                        pts.addEllipse(QPointF(x, y), pas * 0.18, pas * 0.18);
            p.fillPath(pts, QColor(255, 255, 255, 200));
        });
        return true;
    }
    if (e == QLatin1String("grossit") || e == QLatin1String("ondule")) {
        // mots : chaque mot grossit à son tour ; ondule : les lettres flottent sur une vague
        QVector<int> mot(lettres.size());
        int m = 0;
        for (int i = 0; i < lettres.size(); ++i) {
            if (i > 0 && (lettres[i].ligne != lettres[i - 1].ligne || lettres[i].case_.left() - lettres[i - 1].case_.right() > h * 0.12))
                ++m;
            mot[i] = m;
        }
        const int nm = m + 1;
        pourChaque(p, lettres, [&](const Lettre &l, int i) {
            QTransform t;
            QBrush b(st.couleur);
            if (e == QLatin1String("grossit")) {
                const double q = an.phase * nm - mot[i]; // 0 à 1 : son tour
                const double z = q > 0 && q < 1 ? std::sin(q * PI) : 0;
                QRectF r;
                for (int j = 0; j < lettres.size(); ++j)
                    if (mot[j] == mot[i])
                        r |= lettres[j].case_;
                const QPointF c(r.center().x(), r.bottom());
                t.translate(c.x(), c.y());
                t.scale(1 + 0.22 * z * an.force, 1 + 0.22 * z * an.force);
                t.translate(-c.x(), -c.y());
                if (z > 0.3)
                    b = QBrush(st.couleurEffet);
            } else {
                t.translate(0, std::sin(2 * PI * an.phase + l.case_.center().x() / (h * 2.2)) * h * 0.09 * an.force);
            }
            p.fillPath(t.map(l.chemin), b);
        });
        return true;
    }
    if (e == QLatin1String("verre")) {
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            QLinearGradient g(0, tout.top(), 0, tout.bottom());
            g.setColorAt(0, QColor(255, 255, 255, 150));
            g.setColorAt(0.48, QColor(255, 255, 255, 60));
            g.setColorAt(0.5, QColor(255, 255, 255, 25));
            g.setColorAt(1, teinte(st.couleurEffet, 0.35));
            p.fillPath(l.chemin, g);
            p.strokePath(l.chemin, QPen(QColor(255, 255, 255, 220), h * 0.02, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        });
        return true;
    }
    if (e == QLatin1String("feu")) {
        // la lumière vacille ; les lettres passent du jaune au rouge
        QRandomGenerator g(quint32(an.phase * 997) + 5);
        const double force = (0.75 + 0.35 * g.generateDouble()) * an.force;
        QPainterPath tout_;
        for (const Lettre &l : lettres)
            tout_.addPath(l.t.map(l.chemin));
        lumiere(p, tout_, QColor(255, 110, 20), force, h);
        const QBrush b = degradeVertical({{0, QColor(255, 250, 200)}, {0.35, QColor(255, 210, 60)}, {0.75, QColor(255, 120, 20)}, {1, QColor(210, 40, 10)}});
        pourChaque(p, lettres, [&](const Lettre &l, int i) {
            const double dy = std::sin(an.phase * 2 * PI * 2 + i) * h * 0.012;
            p.fillPath(l.chemin.translated(0, dy), b);
        });
        return true;
    }
    if (e == QLatin1String("fourmis")) { // contour en pointillés qui tourne
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            p.fillPath(l.chemin, st.couleur);
            QPen s(st.couleurEffet, h * 0.035, Qt::CustomDashLine, Qt::FlatCap, Qt::RoundJoin);
            s.setDashPattern({3, 2});
            s.setDashOffset(-an.phase * 5);
            p.strokePath(l.chemin, s);
        });
        return true;
    }
    return false;
}

// Effets dessinés sous le texte (avant lui) ou par-dessus (après).
void effetDessous(QPainter &p, const QVector<Lettre> &lettres, const Style &st, const Anim &an, double h)
{
    const QString &e = an.effet;
    if (e == QLatin1String("ombre_longue")) {
        const int n = std::clamp(int(h * 0.7 * std::max(0.01, std::hypot(p.combinedTransform().m11(), p.combinedTransform().m12()))), 6, 120);
        const double long_ = h * 0.7 * an.force;
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            QPainterPath ombre;
            ombre.setFillRule(Qt::WindingFill);
            for (int i = n; i >= 1; --i)
                ombre.addPath(l.chemin.translated(long_ * i / n, long_ * i / n));
            p.fillPath(ombre, teinte(st.couleurEffet.darker(160), 0.85));
        });
    } else if (e == QLatin1String("surligneur") && an.phase > 0) {
        QRectF r;
        for (const Lettre &l : lettres)
            if (l.ligne == lettres.first().ligne)
                r |= l.case_;
        r.adjust(-h * 0.12, -h * 0.05, h * 0.12, h * 0.22);
        QPainterPath m;
        const double long_ = r.width() * ralenti(an.phase) * an.force;
        m.addPolygon(QPolygonF({QPointF(r.left(), r.top() + h * 0.06), QPointF(r.left() + long_, r.top()), QPointF(r.left() + long_, r.bottom()),
                                QPointF(r.left(), r.bottom() - h * 0.03)}));
        p.fillPath(m, teinte(st.couleurEffet, 0.8));
    } else if (e == QLatin1String("aberration")) {
        const double d = h * (0.055 + 0.03 * std::sin(2 * PI * an.phase)) * an.force;
        pourChaque(p, lettres, [&](const Lettre &l, int) {
            p.fillPath(l.chemin.translated(-d, 0), QColor(255, 30, 80, 190));
            p.fillPath(l.chemin.translated(d, 0), QColor(30, 220, 255, 190));
        });
    }
}

void effetDessus(QPainter &p, const QVector<Lettre> &lettres, const Style &st, const Anim &an, double h)
{
    if (an.effet != QLatin1String("paillettes") || an.force <= 0)
        return;
    // petites étoiles qui scintillent sur les lettres (toujours aux mêmes places)
    QRandomGenerator g(7);
    const QRectF tout = boite(lettres);
    QVector<QPointF> places;
    for (int essai = 0; essai < 4000 && places.size() < std::max(8, int(tout.width() / h * 6)); ++essai) {
        const QPointF q(tout.left() + tout.width() * g.generateDouble(), tout.top() + tout.height() * g.generateDouble());
        for (const Lettre &l : lettres)
            if (l.t.map(l.chemin).contains(q)) {
                places << q;
                break;
            }
    }
    p.save();
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    for (int i = 0; i < places.size(); ++i) {
        const double v = std::sin(2 * PI * (an.phase + i * 0.137)) * 0.5 + 0.5, z = h * (0.05 + 0.09 * v * v) * an.force;
        if (z < h * 0.03)
            continue;
        QPainterPath etoile;
        etoile.moveTo(places[i] + QPointF(0, -z));
        etoile.quadTo(places[i], places[i] + QPointF(z, 0));
        etoile.quadTo(places[i], places[i] + QPointF(0, z));
        etoile.quadTo(places[i], places[i] + QPointF(-z, 0));
        etoile.quadTo(places[i], places[i] + QPointF(0, -z));
        p.fillPath(etoile, i % 3 ? QColor(Qt::white) : st.couleurEffet.lighter(130));
    }
    p.restore();
}

void peindre(QPainter &p, const QVector<Lettre> &lettres, const Style &st, const Anim &an, double h)
{
    if (an.effet.startsWith(QLatin1String("neon"))) {
        peindreNeon(p, lettres, st, an, h);
        return;
    }
    if (effetEntier(p, lettres, st, an, h))
        return;
    effetDessous(p, lettres, st, an, h);
    const double opacite = p.opacity();
    auto chaque = [&](auto &&f) {
        for (const Lettre &l : lettres) {
            if (l.opacite <= 0.001)
                continue;
            p.save();
            p.setOpacity(opacite * l.opacite);
            p.setTransform(l.t, true);
            f(l);
            p.restore();
        }
    };
    auto avec = [](QColor c, double alpha) {
        c.setAlphaF(float(std::clamp(c.alphaF() * alpha, 0.0, 1.0)));
        return c;
    };
    if (st.ombreDouce > 0 && an.effet != QLatin1String("lueur")) // (une ombre ternirait la lumière)
        for (int i = 3; i >= 1; --i)
            chaque([&](const Lettre &l) {
                p.fillPath(l.chemin.translated(st.ombreDouce * i / 2.0, st.ombreDouce * i / 2.0), QColor(0, 0, 0, 55));
            });
    if (st.bordSombre > 0)
        chaque([&](const Lettre &l) {
            p.strokePath(l.chemin, QPen(st.couleurBord, st.bordSombre, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        });
    if (an.effet == QLatin1String("lueur") && an.force > 0)
        lueur(p, lettres, st.couleurEffet, an.force * (0.75 + 0.25 * std::sin(2 * PI * an.phase)), h);
    if (an.effet == QLatin1String("relief")) {
        const double prof = h * 0.11;
        const int n = std::clamp(int(std::ceil(prof * p.worldTransform().m11() * 1.6)), 3, 60);
        for (int i = n; i >= 1; --i) {
            const double d = prof * i / n;
            const QColor c = i == n ? st.couleurEffet.darker(150) : st.couleurEffet.darker(100 + 45 * i / n);
            chaque([&](const Lettre &l) { p.fillPath(l.chemin.translated(d * 0.9, d), c); });
        }
    }
    if (st.contour > 0 && st.couleurContour.alpha() == 255) {
        chaque([&](const Lettre &l) {
            p.strokePath(l.chemin, QPen(st.couleurContour, st.contour, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        });
    } else if (st.contour > 0 && st.couleurContour.alpha() > 0) {
        // contour transparent : dessiné plein à part, sinon les bords des lettres voisines s'additionnent
        const QTransform vue = p.combinedTransform();
        const double e = st.contour * std::max(0.01, std::hypot(vue.m11(), vue.m12())) + 2;
        QRectF zone;
        for (const Lettre &l : lettres)
            if (l.opacite > 0.001)
                zone |= (l.t * vue).mapRect(l.chemin.boundingRect());
        const QRect place = zone.adjusted(-e, -e, e, e).toAlignedRect().intersected(QRect(0, 0, p.device()->width(), p.device()->height()));
        if (!place.isEmpty()) {
            QImage im(place.size(), QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            QColor plein = st.couleurContour;
            plein.setAlpha(255);
            {
                QPainter q(&im);
                q.setRenderHint(QPainter::Antialiasing);
                for (const Lettre &l : lettres) {
                    if (l.opacite <= 0.001)
                        continue;
                    q.setOpacity(l.opacite);
                    q.setTransform(l.t * vue * QTransform::fromTranslate(-place.left(), -place.top()));
                    q.strokePath(l.chemin, QPen(plein, st.contour, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                }
            }
            p.save();
            p.setWorldTransform(QTransform());
            p.setViewTransformEnabled(false);
            p.setOpacity(opacite * st.couleurContour.alphaF());
            p.drawImage(place.topLeft(), im);
            p.restore();
        }
    }
    QRectF tout;
    for (const Lettre &l : lettres)
        tout |= l.case_;
    QBrush fond(st.couleur);
    if (an.effet == QLatin1String("degrade")) {
        const double large = std::max(tout.width(), h * 4), x = tout.left() - large * an.phase;
        QLinearGradient d(x, 0, x + large, h * 0.3);
        d.setSpread(QGradient::RepeatSpread);
        d.setColorAt(0, st.couleur);
        d.setColorAt(0.5, st.couleurEffet);
        d.setColorAt(1, st.couleur);
        fond = QBrush(d);
    }
    chaque([&](const Lettre &l) { p.fillPath(l.chemin, fond); });
    effetDessus(p, lettres, st, an, h);
    if (an.effet == QLatin1String("reflet") && an.phase > 0 && an.phase < 1) {
        const double large = std::max(tout.width() * 0.16, h * 0.8), x = tout.left() - large + (tout.width() + 2 * large) * an.phase;
        QLinearGradient d(QPointF(x - large / 2, tout.top()), QPointF(x + large / 2, tout.top() + large * 0.3));
        // sur un texte clair, le reflet prend la couleur de l'effet pour se voir
        const QColor c = st.couleur.lightnessF() > 0.8 ? st.couleurEffet : QColor(Qt::white);
        d.setColorAt(0, avec(c, 0));
        d.setColorAt(0.5, avec(c, 0.95 * an.force));
        d.setColorAt(1, avec(c, 0));
        chaque([&](const Lettre &l) { p.fillPath(l.chemin, d); });
    }
}

} // namespace

bool separable(const QString &texte)
{
    return decoupable(texte);
}

bool estArrivee(const QString &g)
{
    static const QStringList l{"monte", "tombe", "pivote", "lettres", "vague", "machine", "flou", "eparpille", "decode", "mots", "contour"};
    return l.contains(g);
}

double phase(const QString &effet, int i, int i0, double ips)
{
    auto boucle = [&](double secondes) {
        const int n = std::max(2, int(std::lround(secondes * ips)));
        return double(i % n) / n;
    };
    if (effet == QLatin1String("lueur"))
        return boucle(2);
    if (effet.startsWith(QLatin1String("neon"))) { // secondes depuis le début ; ensuite, seulement quand une lettre clignote
        const double t = i / std::max(1.0, ips);
        if (t < NEON_ALLUME)
            return t;
        const double c = std::fmod(t - NEON_ALLUME, NEON_CYCLE);
        return c < 0.6 ? NEON_ALLUME + c : NEON_STABLE;
    }
    if (effet == QLatin1String("degrade"))
        return boucle(4);
    if (effet == QLatin1String("reflet")) { // une fois à l'arrivée, puis toutes les 5 secondes
        if (i < i0)
            return 0;
        const int n = std::max(2, int(std::lround(5 * ips))), m = std::max(2, int(std::lround(1.2 * ips)));
        const int q = (i - i0) % n;
        return q < m ? double(q) / m : 0;
    }
    if (effet == QLatin1String("souligne"))
        return std::clamp((i - i0 + 1) / std::max(1.0, 0.6 * ips), 0.0, 1.0);
    if (effet == QLatin1String("surligneur") || effet == QLatin1String("coupe") || effet == QLatin1String("tranches")
        || effet == QLatin1String("tampon")) // une fois, quand le texte est là
        return std::clamp((i - i0 + 1) / std::max(1.0, (effet == QLatin1String("tampon") ? 0.35 : 0.7) * ips), 0.0, 1.0);
    if (effet == QLatin1String("glitch")) { // de courts sauts toutes les 3 secondes
        const int n = std::max(2, int(std::lround(3 * ips))), q = i % n;
        return q < std::max(2, int(0.3 * ips)) ? 0.01 + q : 0;
    }
    if (effet == QLatin1String("chrome") || effet == QLatin1String("dore")) { // un éclat toutes les 4 secondes
        const int n = std::max(2, int(std::lround(4 * ips))), m = std::max(2, int(std::lround(1.0 * ips))), q = std::max(0, i - i0) % n;
        return i >= i0 && q < m ? double(q) / m : 0;
    }
    if (effet == QLatin1String("aberration") || effet == QLatin1String("paillettes") || effet == QLatin1String("ondule"))
        return boucle(2);
    if (effet == QLatin1String("grossit"))
        return boucle(3);
    if (effet == QLatin1String("feu")) {
        const int n = std::max(2, int(std::lround(1.2 * ips)));
        return double(i % n) / n;
    }
    if (effet == QLatin1String("fourmis"))
        return boucle(1);
    return 0;
}

void dessiner(QPainter &p, const QVector<Ligne> &lignes, const Style &st, const Anim &demande)
{
    Anim an = demande;
    an.a = std::clamp(an.a, 0.0, 1.0);
    const bool arrive = an.a < 1 && estArrivee(an.arrivee);
    if (arrive && an.a <= 0)
        return;
    const QString genre = arrive ? an.arrivee : QString();
    QVector<Lettre> lettres = decouper(lignes, genre == QLatin1String("mots"));
    if (lettres.isEmpty())
        return;
    double h = 0;
    for (const Lettre &l : lettres)
        h = std::max(h, l.hauteur);
    const int n = int(lettres.size());
    // avancement de chaque lettre : elles partent l'une après l'autre
    auto part = [&](int i) { return std::clamp((an.a - (n > 1 ? double(i) / (n - 1) : 0) * 0.55) / 0.45, 0.0, 1.0); };
    const double opacite = p.opacity();

    if (genre == QLatin1String("flou")) {
        // le texte est dessiné à part, réduit puis agrandi
        QRectF zone;
        for (const Lettre &l : lettres)
            zone |= l.chemin.boundingRect();
        zone.adjust(-h, -h, h, h);
        const double k = std::max(0.01, std::hypot(p.worldTransform().m11(), p.worldTransform().m12()));
        const QSize s = (zone.size() * k).toSize().expandedTo(QSize(2, 2)).boundedTo(QSize(8000, 4000));
        QImage im(s, QImage::Format_ARGB32_Premultiplied);
        im.fill(Qt::transparent);
        {
            QPainter q(&im);
            q.setRenderHint(QPainter::Antialiasing);
            q.scale(s.width() / zone.width(), s.height() / zone.height());
            q.translate(-zone.topLeft());
            peindre(q, lettres, st, an, h);
        }
        const double flou = std::pow(1 - an.a, 1.6) * h * k * 0.22; // en pixels de l'image
        if (flou > 0.6) {
            const QSize petit = (QSizeF(s) / (1 + flou)).toSize().expandedTo(QSize(2, 2));
            im = im.scaled(petit, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .scaled((QSizeF(petit) * 1.0).toSize() * 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .scaled(s, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        p.save();
        p.setOpacity(opacite * std::min(1.0, an.a * 1.5));
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const double z = 1 + 0.07 * (1 - ralenti(an.a));
        p.translate(zone.center());
        p.scale(z, z);
        p.translate(-zone.center());
        p.drawImage(zone, im);
        p.restore();
    } else if (genre == QLatin1String("contour")) {
        const double tour = std::clamp(an.a / 0.7, 0.0, 1.0), plein = std::clamp((an.a - 0.6) / 0.4, 0.0, 1.0);
        if (plein > 0) {
            p.setOpacity(opacite * plein);
            peindre(p, lettres, st, an, h);
        }
        p.setOpacity(opacite * (1 - plein));
        for (int i = 0; i < n; ++i) {
            const double q = std::clamp((tour - (n > 1 ? double(i) / (n - 1) : 0) * 0.45) / 0.55, 0.0, 1.0);
            if (q > 0)
                tracer(p, lettres[i].chemin, q, QPen(st.couleur, h * 0.04, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
        p.setOpacity(opacite);
    } else if (genre == QLatin1String("machine")) {
        const int vues = int(std::ceil(an.a * n)) - (an.a < 1 ? 1 : 0);
        QRectF curseur = lettres[std::clamp(vues, 0, n - 1)].case_;
        for (int i = vues; i < n; ++i)
            lettres[i].opacite = 0;
        peindre(p, lettres, st, an, h);
        p.fillRect(QRectF(curseur.left() + h * 0.03, curseur.top() - h * 0.06, h * 0.07, curseur.height() + h * 0.14), st.couleur);
    } else if (genre == QLatin1String("decode")) {
        static const QString signes = QStringLiteral("ABCDEFGHJKLMNPQRSTUVWXYZ0123456789#%&?");
        QVector<Lettre> o;
        for (int i = 0; i < n; ++i) {
            Lettre l = lettres[i];
            const double q = part(i);
            if (an.a < double(i) / n * 0.3) // pas encore là
                continue;
            if (q < 0.9 && l.texte.size() == 1 && l.texte[0].isLetterOrNumber()) {
                QRandomGenerator g(quint32(i * 7919 + int(an.a * 22) * 104729));
                const QFontMetricsF fm(l.ligne->police);
                QString s(signes[g.bounded(int(signes.size()))]);
                for (int essai = 0; essai < 12 && fm.horizontalAdvance(s) * l.ligne->echelle > l.case_.width() * 1.12; ++essai)
                    s = signes[g.bounded(int(signes.size()))]; // pas plus large que la vraie lettre
                if (fm.horizontalAdvance(s) * l.ligne->echelle > l.case_.width() * 1.12)
                    s = QStringLiteral("Ilrt1j")[g.bounded(6)];
                const double x = (l.case_.center().x() - l.ligne->place.x()) / l.ligne->echelle - fm.horizontalAdvance(s) / 2;
                l.chemin = chemin(*l.ligne, s, x);
                l.opacite = 0.75;
            }
            o << l;
        }
        if (!o.isEmpty())
            peindre(p, o, st, an, h);
    } else {
        if (arrive) {
            for (int i = 0; i < n; ++i) {
                QRandomGenerator g(quint32(1000 + i * 31));
                bouger(lettres[i], genre, part(i), g);
            }
        }
        peindre(p, lettres, st, an, h);
    }

    // trait sous la première ligne
    if (an.effet == QLatin1String("souligne") && an.phase > 0 && an.force > 0 && !arrive) {
        QRectF r;
        for (const Lettre &l : std::as_const(lettres))
            if (l.ligne == &lignes.first())
                r |= l.case_;
        if (!r.isEmpty()) {
            const double long_ = r.width() * ralenti(an.phase) * an.force, e = h * 0.075;
            QPainterPath t;
            t.addRoundedRect(QRectF(r.left(), lignes.first().place.y() + h * 0.17, long_, e), std::min(e, long_) / 2, std::min(e, long_) / 2);
            p.fillPath(t, st.couleurEffet);
        }
    }
}

void lumiere(QPainter &p, const QPainterPath &forme, const QColor &couleur, double force, double taille, double trait)
{
    Ligne l;
    Lettre x;
    x.chemin = forme;
    x.ligne = &l;
    x.case_ = forme.boundingRect();
    lueur(p, {x}, couleur, force, taille, trait);
}

} // namespace texteanime
