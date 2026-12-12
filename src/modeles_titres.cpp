#include "modeles_titres.h"

#include "packs.h"

#include "logo3d.h"
#include "temps.h"
#include "texte_anime.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFontMetricsF>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace modeles {

namespace {

constexpr int CALQUES_MAX = 200;

// Texte selon la langue : une chaîne, ou {"fr": …, "en": …}.
QString local(const QJsonValue &v)
{
    if (v.isString())
        return v.toString();
    const QJsonObject o = v.toObject();
    const QString code = QLocale().name().section(QLatin1Char('_'), 0, 0);
    if (o.contains(code))
        return o.value(code).toString();
    return o.contains("en") ? o.value("en").toString() : o.isEmpty() ? QString() : o.begin().value().toString();
}

QJsonObject champ(const QJsonObject &definition, const QString &cle)
{
    for (const QJsonValue &v : definition.value("champs").toArray())
        if (v.toObject().value("cle").toString() == cle)
            return v.toObject();
    return {};
}

QJsonObject lire(const QString &chemin)
{
    QFile f(chemin);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

// « {nom} » remplacé par la valeur du champ
QString remplacer(const Titre &t, const QString &s)
{
    static const QRegularExpression re(QStringLiteral("\\{([a-z0-9_]+)\\}"));
    QString o;
    qsizetype i = 0;
    for (auto it = re.globalMatch(s); it.hasNext();) {
        const auto m = it.next();
        o += s.mid(i, m.capturedStart() - i) + texte(t, m.captured(1));
        i = m.capturedEnd();
    }
    return o + s.mid(i);
}

QColor couleurDe(const Titre &t, const QJsonObject &c, const char *cle, const QColor &defaut = Qt::white)
{
    const QString s = c.value(QLatin1String(cle)).toString();
    if (s.startsWith(QLatin1Char('{')) && s.endsWith(QLatin1Char('}')))
        return couleur(t, s.mid(1, s.size() - 2));
    const QColor q(s);
    return q.isValid() ? q : defaut;
}

double allure(const QString &nom, double a)
{
    if (nom == QLatin1String("doux"))
        return 1 - std::pow(1 - a, 3);
    if (nom == QLatin1String("accel"))
        return a * a * a;
    if (nom == QLatin1String("souple"))
        return a < 0.5 ? 4 * a * a * a : 1 - std::pow(2 - 2 * a, 3) / 2;
    if (nom == QLatin1String("rebond")) {
        const double c = 1.70158, u = a - 1;
        return 1 + (c + 1) * u * u * u + c * u * u;
    }
    return a;
}

double suiteDeCles(const QJsonArray &cles, double t, double defaut)
{
    double t0 = 0, v0 = defaut;
    for (int i = 0; i < cles.size(); ++i) {
        const QJsonArray k = cles[i].toArray();
        const double t1 = k.at(0).toDouble(), v1 = k.at(1).toDouble();
        if (t <= t1)
            return i == 0 || t1 <= t0 ? v1 : v0 + (v1 - v0) * allure(k.at(2).toString(), (t - t0) / (t1 - t0));
        t0 = t1;
        v0 = v1;
    }
    return v0;
}

double anime(const QJsonObject &c, const char *cle, double defaut, double f, double s)
{
    const QJsonValue v = c.value(QLatin1String(cle));
    if (v.isDouble())
        return v.toDouble();
    const QJsonObject o = v.toObject();
    if (o.isEmpty())
        return defaut;
    if (s >= 0 && o.contains("s"))
        return suiteDeCles(o.value("s").toArray(), s, defaut);
    return suiteDeCles(o.value("e").toArray(), f, defaut);
}

bool rempli(const Titre &t, const QString &cle)
{
    for (const Champ &c : champs(t))
        if (c.cle == cle)
            return c.genre == Champ::Logo ? !logo(t, cle).isEmpty() : !texte(t, cle).trimmed().isEmpty();
    return false;
}

bool present(const Titre &t, const QJsonObject &c)
{
    const QJsonArray si = c.value("si").toArray();
    if (si.isEmpty())
        return true;
    return std::any_of(si.begin(), si.end(), [&](const QJsonValue &v) { return rempli(t, v.toString()); });
}

// Tailles réglées à part (en %, gardées dans « valeurs ») : « part_titre » = textes de graisse « titre », « part_sous » =
// textes de graisse « normal ».
double part(const Titre &t, bool titre)
{
    return std::clamp(t.valeurs.value(titre ? QLatin1String("part_titre") : QLatin1String("part_sous")).toString(QStringLiteral("100")).toInt(),
                      Titre::PART_MIN, Titre::PART_MAX) / 100.0;
}

bool aTexte(const QJsonObject &definition, const QString &graisse)
{
    const QJsonArray l = definition.value("calques").toArray();
    return std::any_of(l.begin(), l.end(), [&](const QJsonValue &v) {
        const QJsonObject c = v.toObject();
        return c.value("type").toString() == QLatin1String("texte") && c.value("graisse").toString(QStringLiteral("titre")) == graisse;
    });
}

// Les calques avec ces tailles : chaque ligne de texte prend plus ou moins de hauteur, ce qui est dessous se décale, les
// barres verticales s'allongent, les autres formes et les logos gardent leur taille. Les plaques suivent leurs textes.
QJsonArray ajuster(const Titre &t, const QJsonArray &calques)
{
    const double ft = part(t, true), fs = part(t, false);
    if (ft == 1 && fs == 1)
        return calques;
    struct Bande { double y, h, plus; };
    QVector<Bande> bandes;
    auto texteDe = [](const QJsonObject &c) { return c.value("type").toString() == QLatin1String("texte"); };
    auto graisse = [](const QJsonObject &c) { return c.value("graisse").toString(QStringLiteral("titre")); };
    for (const QJsonValue &v : calques) {
        const QJsonObject c = v.toObject();
        if (!texteDe(c) || graisse(c) == QLatin1String("gras") || !present(t, c))
            continue;
        const double h = c.value("taille").toDouble(40) * 1.25;
        bandes << Bande{c.value("y").toDouble(), h, h * ((graisse(c) == QLatin1String("titre") ? ft : fs) - 1)};
    }
    auto place = [&](double y) {
        double r = y;
        for (const Bande &b : bandes)
            r += b.plus * std::clamp((y - b.y) / b.h, 0.0, 1.0);
        return r;
    };
    auto facteur = [&](const QJsonObject &c) {
        if (graisse(c) != QLatin1String("gras"))
            return graisse(c) == QLatin1String("titre") ? ft : fs;
        for (const QJsonValue &v : calques) // sur la même ligne que le second texte : comme lui
            if (const QJsonObject o = v.toObject(); texteDe(o) && graisse(o) == QLatin1String("normal") && o.value("y") == c.value("y"))
                return fs;
        return 1.0;
    };
    // formes en face du milieu des textes (cercles, logo…), et celles posées dessus : toutes déplacées pareil
    double debut = 1e9, fin = -1e9;
    for (const Bande &b : bandes) {
        debut = std::min(debut, b.y);
        fin = std::max(fin, b.y + b.h);
    }
    const double decale = (place(debut) + place(fin) - debut - fin) / 2;
    auto hauteur = [&](const QJsonObject &c) { // avec ses répétitions
        const QJsonObject cp = c.value("copies").toObject();
        return texteDe(c) ? c.value("taille").toDouble(40) * 1.25
                          : c.value("h").toDouble() + cp.value("dy").toDouble() * std::max(0, cp.value("n").toInt(1) - 1);
    };
    QVector<std::pair<double, double>> centrales;
    for (const QJsonValue &v : calques)
        if (const QJsonObject c = v.toObject(); !bandes.isEmpty() && c.contains("y") && !c.contains("suit")
                                                && (!texteDe(c) || graisse(c) == QLatin1String("gras"))) {
            const double y = c.value("y").toDouble(), h = hauteur(c);
            if (std::abs(y + h / 2 - (debut + fin) / 2) < 12)
                centrales << std::pair{y, y + h};
        }
    auto glisse = [&](const QJsonObject &c) { // déplacement d'une forme qui garde sa taille
        const double y = c.value("y").toDouble(), h = hauteur(c);
        for (const auto &z : centrales)
            if (y >= z.first && y + h <= z.second)
                return decale;
        return (place(y) + place(y + h)) / 2 - y - h / 2;
    };
    QHash<QString, QJsonObject> parId;
    for (const QJsonValue &v : calques)
        parId.insert(v.toObject().value("id").toString(), v.toObject());
    QJsonArray l;
    for (const QJsonValue &v : calques) {
        QJsonObject c = v.toObject();
        const double y = c.value("y").toDouble();
        if (c.value("type").toString() == QLatin1String("copie")) {
            // rien : elle suit son modèle
        } else if (const QJsonArray suit = c.value("suit").toArray(); !suit.isEmpty()) {
            // marge vers l'intérieur ou au-delà d'un texte (surlignage, rayures) : mesurée sur les hauteurs d'origine
            double haut = 1e9, bas = -1e9;
            for (const QJsonValue &s : suit)
                if (const QJsonObject o = parId.value(s.toString()); texteDe(o) && present(t, o)) {
                    haut = std::min(haut, o.value("y").toDouble());
                    bas = std::max(bas, o.value("y").toDouble() + o.value("taille").toDouble(40) * 1.25);
                }
            QJsonArray m = c.value("marge").toArray();
            if (haut < bas && m.size() == 4) {
                const double t0 = haut - m[1].toDouble(), b0 = bas + m[3].toDouble();
                if (m[1].toDouble() < 0)
                    m[1] = place(haut) - place(haut - m[1].toDouble());
                if (m[3].toDouble() < 0)
                    m[3] = place(bas + m[3].toDouble()) - place(bas);
                c.insert("marge", m);
                const double t1 = place(haut) - m[1].toDouble(), b1 = place(bas) + m[3].toDouble();
                if (b0 - t0 > 1 && b1 - t1 > 1) {
                    QJsonArray pts = c.value("points").toArray(); // chaque point reste à côté des mêmes lignes
                    for (int i = 0; i < pts.size(); ++i) {
                        QJsonArray q = pts[i].toArray();
                        q[1] = (place(t0 + q.at(1).toDouble() * (b0 - t0)) - t1) / (b1 - t1);
                        pts[i] = q;
                    }
                    if (!pts.isEmpty())
                        c.insert("points", pts);
                    if (c.contains("biais")) // la pente garde sa largeur
                        c.insert("biais", c.value("biais").toDouble() * (b0 - t0) / (b1 - t1));
                }
            }
        } else if (texteDe(c)) {
            const double taille = c.value("taille").toDouble(40), f = facteur(c), h = taille * 1.25;
            c.insert("taille", taille * f);
            c.insert("y", graisse(c) == QLatin1String("gras") ? y + glisse(c) + h * (1 - f) / 2 : place(y));
        } else {
            const double h = c.value("h").toDouble(), a = place(y), b = place(y + h);
            const bool barre = c.value("type").toString() == QLatin1String("rect") && h > 4 * c.value("l").toDouble();
            c.insert("y", barre ? a : y + glisse(c));
            if (barre) {
                c.insert("h", b - a);
                if (c.contains("biais") && b - a > 1)
                    c.insert("biais", c.value("biais").toDouble() * h / (b - a));
            }
        }
        l << c;
    }
    return l;
}

// Calques mis en place (sans les animations).
struct Scene {
    const Titre &t;
    double largeurMax; // place disponible (textes trop longs : réduits)
    QHash<QString, QJsonObject> parId;
    QHash<QString, QRectF> places;
    QHash<QString, double> reduits;
    int profondeur = 0;

    QFont police(const QJsonObject &c, double pixels) const
    {
        QFont f(t.police);
        f.setPixelSize(std::max(1, int(std::lround(pixels))));
        const QString g = c.value("graisse").toString(QStringLiteral("titre"));
        f.setBold(g == QLatin1String("gras") || (g == QLatin1String("titre") && t.gras));
        f.setItalic(t.italique);
        f.setHintingPreference(QFont::PreferNoHinting);
        if (const double e = c.value("interlettre").toDouble(); e != 0)
            f.setLetterSpacing(QFont::PercentageSpacing, 100 + e);
        return f;
    }

    QString contenu(const QJsonObject &c) const
    {
        const QString s = remplacer(t, c.value("texte").toString()).simplified();
        return c.value("majuscules").toBool() ? s.toUpper() : s;
    }

    QRectF place(const QString &id, const QJsonObject &c)
    {
        if (!id.isEmpty() && places.contains(id))
            return places.value(id);
        if (profondeur > 30) // description qui tourne en rond
            return {};
        ++profondeur;
        QRectF r;
        const QJsonArray suit = c.value("suit").toArray();
        if (!present(t, c)) {
            // rien
        } else if (!suit.isEmpty()) {
            for (const QJsonValue &v : suit)
                r |= place(v.toString(), parId.value(v.toString()));
            const QJsonArray m = c.value("marge").toArray();
            if (!r.isEmpty())
                r.adjust(-m.at(0).toDouble(), -m.at(1).toDouble(), m.at(2).toDouble(), m.at(3).toDouble());
        } else {
            double x = c.value("x").toDouble();
            const double y = c.value("y").toDouble();
            const QJsonValue apres = c.value("apres"); // un calque, ou plusieurs : le plus à droite
            if (const QJsonArray l = apres.isArray() ? apres.toArray() : apres.isString() ? QJsonArray{apres} : QJsonArray(); !l.isEmpty()) {
                QRectF avant;
                for (const QJsonValue &a : l)
                    if (const QRectF ra = place(a.toString(), parId.value(a.toString())); !ra.isEmpty() && (avant.isEmpty() || ra.right() > avant.right()))
                        avant = ra;
                if (!avant.isEmpty())
                    x = avant.right() + c.value("ecart").toDouble();
            }
            r = QRectF(x, y, c.value("l").toDouble(), c.value("h").toDouble());
            if (c.value("type").toString() == QLatin1String("texte")) {
                QString s = contenu(c);
                if (c.value("chiffres_fixes").toBool())
                    for (QChar &ch : s)
                        if (ch.isDigit())
                            ch = QLatin1Char('0');
                const double taille = std::clamp(c.value("taille").toDouble(40), 1.0, 1000.0);
                const double l = QFontMetricsF(police(c, 200)).horizontalAdvance(s) * taille / 200;
                const double libre = largeurMax - x - 40;
                const double z = l > libre && libre > 0 ? libre / l : 1;
                reduits.insert(id, z);
                r = s.isEmpty() ? QRectF() : QRectF(x, y, l * z, taille * 1.25);
            }
        }
        if (const QString cs = c.value("centre").toString(); !cs.isEmpty() && !r.isEmpty()) { // centré sous / sur un autre calque
            const QRectF ref = place(cs, parId.value(cs));
            if (!ref.isEmpty())
                r.moveLeft(ref.center().x() - r.width() / 2);
        }
        --profondeur;
        if (!id.isEmpty())
            places.insert(id, r);
        return r;
    }
};

QTransform mouvement(const QJsonObject &c, const QRectF &r, double f, double s)
{
    const QJsonArray pv = c.value("pivot").toArray();
    const QPointF pivot(r.left() + r.width() * (pv.isEmpty() ? 0.5 : pv.at(0).toDouble()),
                        r.top() + r.height() * (pv.isEmpty() ? 0.5 : pv.at(1).toDouble()));
    QTransform m;
    m.translate(anime(c, "dx", 0, f, s) + r.width() * anime(c, "dxp", 0, f, s),
                anime(c, "dy", 0, f, s) + r.height() * anime(c, "dyp", 0, f, s));
    m.translate(pivot.x(), pivot.y());
    m.rotate(anime(c, "rotation", 0, f, s));
    m.scale(anime(c, "ex", 1, f, s), anime(c, "ey", 1, f, s));
    m.translate(-pivot.x(), -pivot.y());
    return m;
}

QPainterPath forme(const QJsonObject &c, const QRectF &r)
{
    QPainterPath p;
    if (const QJsonArray pts = c.value("points").toArray(); !pts.isEmpty()) { // forme libre, en parts de la zone
        QPolygonF poly;
        for (const QJsonValue &v : pts)
            poly << QPointF(r.left() + r.width() * v.toArray().at(0).toDouble() + v.toArray().at(2).toDouble(), r.top() + r.height() * v.toArray().at(1).toDouble());
        p.addPolygon(poly);
        if (!c.value("ouvert").toBool())
            p.closeSubpath();
    } else if (c.value("type").toString() == QLatin1String("ellipse")) {
        p.addEllipse(r);
    } else if (const double b = c.value("biais").toDouble() * r.height(); b != 0) {
        p.addPolygon(QPolygonF({QPointF(r.left() + b, r.top()), QPointF(r.right() + b, r.top()), r.bottomRight(), r.bottomLeft()}));
        p.closeSubpath();
    } else {
        const double a = std::min({c.value("rayon").toDouble(), r.width() / 2, r.height() / 2});
        p.addRoundedRect(r, a, a);
    }
    return p;
}

// rect, ellipse, forme libre : « couleur2 » + « angle » = dégradé ; « trait » = contour seul de cette épaisseur, « trace »
// (animé, 0 à 1) = part du contour déjà dessinée ; « lumiere » = couleur d'une lumière douce autour (« force » animée)
void peindreForme(QPainter &p, const Titre &t, const QJsonObject &dessin, const QJsonObject &c, const QRectF &r, double f, double s, double k)
{
    const QPainterPath chemin = forme(dessin, r);
    const QColor c1 = couleurDe(t, dessin, "couleur");
    QBrush pinceau(c1);
    if (dessin.contains("couleur2")) {
        const double a = dessin.value("angle").toDouble() * 3.14159265358979 / 180;
        const QPointF m = r.center(), u(std::cos(a) * r.width() / 2, std::sin(a) * r.height() / 2);
        QLinearGradient g(m - u, m + u);
        g.setColorAt(0, c1);
        g.setColorAt(1, couleurDe(t, dessin, "couleur2"));
        if (dessin.contains("couleur3")) {
            g.setColorAt(0.5, couleurDe(t, dessin, "couleur3"));
        }
        pinceau = QBrush(g);
    }
    const double trait = dessin.value("trait").toDouble();
    const double part = std::clamp(anime(c, "trace", 1, f, s), 0.0, 1.0);
    if (part <= 0.001)
        return;
    QPen stylo(pinceau, trait, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
    if (trait > 0 && part < 0.999) { // tracé progressif : un tiret de la longueur voulue
        const double longueur = chemin.length() / trait;
        stylo.setDashPattern({std::max(0.0001, longueur * part), longueur * 2 + 1});
        stylo.setCapStyle(Qt::FlatCap);
    }
    if (const QString l = dessin.value("lumiere").toString(); !l.isEmpty()) {
        const double force = anime(c, "force", 1, f, s);
        if (force > 0.001) {
            QColor cl = couleurDe(t, dessin, "lumiere");
            texteanime::lumiere(p, trait > 0 && part < 0.999 ? QPainterPathStroker(stylo).createStroke(chemin) : chemin, cl, force,
                                dessin.value("taille_lumiere").toDouble(60), trait > 0 && part >= 0.999 ? trait : 0);
        }
    }
    if (trait > 0)
        p.strokePath(chemin, stylo);
    else
        p.fillPath(chemin, pinceau);
}

QImage imageLogo(const QByteArray &o)
{
    static thread_local QByteArray cle;
    static thread_local QImage im;
    if (cle != o) {
        cle = o;
        im = QImage::fromData(o);
    }
    return im;
}

double echelle(const Titre &t, QSize taille)
{
    return std::min(taille.height() / 1080.0, taille.width() / 1400.0) * std::clamp(t.taille, 10, 400) / 100.0;
}

struct Cadre { // place de l'ensemble dans l'image
    double k = 1;
    QPointF origine;
    QRectF zone;
};

Cadre cadrer(Scene &sc, const QJsonArray &calques, QSize taille)
{
    Cadre d;
    for (const QJsonValue &v : calques) {
        const QJsonObject c = v.toObject();
        if (c.value("type").toString() != QLatin1String("copie"))
            d.zone |= sc.place(c.value("id").toString(), c);
    }
    d.k = echelle(sc.t, taille);
    const double mx = taille.width() * 0.06, my = taille.height() * 0.08, l = d.zone.width() * d.k, h = d.zone.height() * d.k;
    const int col = sc.t.position % 3, ran = sc.t.position / 3;
    const double x = col == 0 ? mx : col == 1 ? (taille.width() - l) / 2 : taille.width() - mx - l;
    const double y = ran == 0 ? my : ran == 1 ? (taille.height() - h) / 2 : taille.height() - my - h;
    d.origine = QPointF(std::round(x), std::round(y)) - d.zone.topLeft() * d.k;
    return d;
}

// « aPart » : dessine seulement les logos en relief et les lettres animées (ils ont leurs propres mouvements), sinon le reste
void peindre(QPainter &p, Scene &sc, const QJsonArray &calques, const Cadre &d, double f0, double s0, double phase, bool aPart)
{
    const bool lettres = texteanime::estArrivee(sc.t.arriveeTexte);
    const Titre &t = sc.t;
    for (const QJsonValue &v : calques) {
        const QJsonObject c = v.toObject();
        if (c.value("sans_dessin").toBool())
            continue;
        QString id = c.value("id").toString();
        QJsonObject dessin = c; // ce qui est dessiné ; « c » : son mouvement
        if (c.value("type").toString() == QLatin1String("copie")) {
            id = c.value("de").toString();
            dessin = sc.parId.value(id);
        }
        const QString type = dessin.value("type").toString();
        const bool anime_ = lettres && type == QLatin1String("texte");
        if ((type == QLatin1String("logo3d") || anime_) != aPart || !present(t, dessin))
            continue;
        const QRectF r = sc.place(id, dessin);
        const QJsonObject cp = c.value("copies").toObject(); // la même forme répétée, chacune un peu plus tard
        const int copies = std::clamp(cp.value("n").toInt(1), 1, 80);
        for (int q = 0; q < copies; ++q) {
            const double retard = cp.value("retard").toDouble() * q;
            const double f = f0 - retard, s = s0 < 0 ? s0 : s0 - cp.value("retard").toDouble() * (copies - 1 - q);
            const QPointF dq(cp.value("dx").toDouble() * q, cp.value("dy").toDouble() * q);
            const double opacite = anime_ ? 1 : std::clamp(anime(c, "opacite", 1, f, s), 0.0, 1.0);
            const bool aplati = !anime_ && (std::abs(anime(c, "ex", 1, f, s)) < 0.001 || std::abs(anime(c, "ey", 1, f, s)) < 0.001);
            if (r.isEmpty() || opacite <= 0.001 || aplati) // aplati : un trait fin resterait
                continue;
            p.save();
            p.translate(d.origine);
            p.scale(d.k, d.k);
            p.translate(dq);
            p.setOpacity(opacite);
            if (const QString k = c.value("cache").toString(); !k.isEmpty() && !anime_) {
                const QJsonObject cc = sc.parId.value(k);
                const QRectF rc = sc.place(k, cc);
                p.setClipPath(mouvement(cc, rc, f, s).map(forme(cc, rc)));
            }
            if (!anime_)
                p.setTransform(mouvement(c, r, f, s), true);
            if (type == QLatin1String("rect") || type == QLatin1String("ellipse")) {
                peindreForme(p, t, dessin, c, r, f, s, d.k);
            } else if (type == QLatin1String("texte")) {
                const QFont police = sc.police(dessin, 200); // dessiné grand puis réduit : régulier à toutes les tailles
                const double z = std::clamp(dessin.value("taille").toDouble(40), 1.0, 1000.0) / 200 * sc.reduits.value(id, 1);
                const QFontMetricsF fm(police);
                const QPointF base(r.left(), r.top() + r.height() / 2 + (fm.ascent() - fm.descent()) / 2 * z);
                const bool effet = !t.effetTexte.isEmpty() && dessin.value("graisse").toString(QStringLiteral("titre")) == QLatin1String("titre");
                if (anime_ || effet) {
                    const QJsonArray te = c.value("arrivee_texte").toArray(), ts = c.value("sortie_texte").toArray();
                    const double e0 = te.at(0).toDouble(13), e1 = te.at(1).toDouble(48), s0 = ts.at(0).toDouble(4), s1 = ts.at(1).toDouble(32);
                    texteanime::Style st;
                    st.couleur = couleurDe(t, dessin, "couleur");
                    st.couleurEffet = t.couleurEffet;
                    st.bordSombre = t.ombre ? 3.2 : 0;
                    texteanime::Anim an;
                    if (anime_) {
                        an.arrivee = t.arriveeTexte;
                        an.a = s >= 0 ? 1 - (s - s0) / std::max(1.0, s1 - s0) : (f - e0) / std::max(1.0, e1 - e0);
                    }
                    if (effet)
                        an.effet = t.effetTexte;
                    an.phase = phase;
                    an.force = s >= 0 ? std::clamp(1 - s / 15, 0.0, 1.0) : 1;
                    texteanime::dessiner(p, {{sc.contenu(dessin), police, base, z}}, st, an);
                    p.restore();
                    continue;
                }
                QPainterPath ch;
                ch.addText(0, 0, police, sc.contenu(dessin));
                p.translate(base);
                p.scale(z, z);
                if (t.ombre)
                    p.strokePath(ch, QPen(QColor(0, 0, 0, 170), 3.2 / z, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.fillPath(ch, couleurDe(t, dessin, "couleur"));
            } else if (type == QLatin1String("logo")) {
                const QImage im = imageLogo(logo(t, dessin.value("champ").toString()));
                if (!im.isNull()) {
                    const QSizeF q = QSizeF(im.size()).scaled(r.size(), Qt::KeepAspectRatio);
                    p.drawImage(QRectF(r.center() - QPointF(q.width(), q.height()) / 2, q), im);
                }
            } else if (type == QLatin1String("logo3d")) {
                logo3d::Reglages g;
                g.logo = logo(t, dessin.value("champ").toString());
                g.tranche = couleurDe(t, dessin, "tranche", QColor(0xC6, 0xC3, 0xC6));
                g.lisere = couleurDe(t, dessin, "lisere");
                g.particules = couleurDe(t, dessin, "particules");
                g.zone = r.size();
                g.centre = r.center();
                g.k = d.k;
                g.arrivee = t.arriveeLogo.isEmpty() ? dessin.value("arrivee").toString() : t.arriveeLogo;
                g.effet = t.effetLogo.isEmpty() ? dessin.value("effet").toString() : t.effetLogo;
                logo3d::dessiner(p, g, s >= 0 ? std::min(50.0, 62 - s) : f - dessin.value("debut").toDouble());
            }
            p.restore();
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------

QString nom(const QJsonObject &definition)
{
    return local(definition.value("nom"));
}

bool valide(const QJsonObject &d)
{
    const int format = d.value("format").toInt();
    const qsizetype n = d.value("calques").toArray().size();
    return format >= 1 && format <= FORMAT && !d.value("id").toString().isEmpty() && n > 0 && n <= CALQUES_MAX;
}

static QString cleOptions(const QJsonObject &definition)
{
    return QStringLiteral("titres/modele/") + definition.value("id").toString().replace(QLatin1Char('/'), QLatin1Char('_'));
}

Titre nouveau(const QJsonObject &definition)
{
    Titre t;
    const QJsonObject o = QJsonDocument::fromJson(QSettings().value(cleOptions(definition)).toByteArray()).object();
    if (!o.isEmpty()) {
        t = Titre::depuisJson(o);
    } else {
        t.taille = 100;
        t.ombre = false;
        t.position = std::clamp(definition.value("position").toInt(6), 0, 8);
    }
    t.modele = QStringLiteral("modele");
    t.entree = t.sortie = QStringLiteral("aucune"); // animations à lui
    t.definition = definition;
    for (const Champ &c : champs(t))
        if (c.genre == Champ::Texte)
            reglerTexte(t, c.cle, local(champ(definition, c.cle).value("valeur")));
        else if (c.genre == Champ::Logo && logo(t, c.cle).isEmpty() && !o.value("sans_logo").toBool())
            reglerLogo(t, c.cle, titres::logoExemple());
    return t;
}

void garderOptions(const Titre &t)
{
    if (t.estClip()) {
        titres::garderOptionsClip(t);
        return;
    }
    Titre o = t;
    o.texte.clear();
    bool sansLogo = false; // enlevé par l'utilisateur : le logo d'exemple ne revient pas
    for (const Champ &c : champs(t))
        if (c.genre == Champ::Texte)
            o.valeurs.remove(c.cle);
        else if (c.genre == Champ::Logo && logo(t, c.cle).isEmpty())
            sansLogo = true;
    o.definition = QJsonObject();
    QJsonObject j = o.versJson();
    j.insert("sans_logo", sansLogo);
    QSettings().setValue(cleOptions(t.definition), QJsonDocument(j).toJson(QJsonDocument::Compact));
}

static QString tr(const char *s)
{
    return QCoreApplication::translate("modeles", s);
}

// arrivée du logo et effet, juste après le logo ; puis ceux du texte
static void ajouterChoix(QVector<Champ> &l)
{
    for (int i = 0; i < l.size(); ++i)
        if (l[i].genre == Champ::Logo) {
            l.insert(i + 1, Champ{"arrivee_logo", tr("Arrivée du logo"), Champ::Choix, titres::arriveesLogo()});
            l.insert(i + 2, Champ{"effet_logo", tr("Effet du logo"), Champ::Choix, titres::effetsLogo()});
            break;
        }
    // arrivée du texte et effet, avant les couleurs
    int i = 0;
    while (i < l.size() && l[i].genre != Champ::Couleur)
        ++i;
    l.insert(i, Champ{"arrivee_texte", tr("Arrivée du texte"), Champ::Choix, titres::arriveesTexte()});
    l.insert(i + 1, Champ{"effet_texte", tr("Effet du texte"), Champ::Choix, titres::effetsTexte()});
    l << Champ{"couleur_effet", tr("Effet du texte"), Champ::Couleur, {}};
}

QVector<Champ> champs(const Titre &t)
{
    if (t.estClip())
    {
        const Champ style{"style_clip", tr("Style"), Champ::Choix, titres::stylesClip()};
        if (!t.styleClip.isEmpty()) // nos styles ont leurs propres arrivées
            return {style, {"artiste", tr("Artiste"), Champ::Texte},      {"titre", tr("Titre"), Champ::Texte},
                    {"annee", tr("Année"), Champ::Texte},          {"taille_titre", tr("Taille du titre et de l'année"), Champ::Part},
                    {"taille_artiste", tr("Taille de l'artiste"), Champ::Part}, {"logo", tr("Logo"), Champ::Logo},
                    {"barre", tr("Première couleur"), Champ::Couleur}, {"couleur2", tr("Deuxième couleur"), Champ::Couleur},
                    {"c_titre", tr("Titre"), Champ::Couleur},      {"c_artiste", tr("Artiste"), Champ::Couleur}};
        QVector<Champ> l{style, {"artiste", tr("Artiste"), Champ::Texte},     {"titre", tr("Titre"), Champ::Texte},
                {"annee", tr("Année"), Champ::Texte},         {"taille_titre", tr("Taille du titre et de l'année"), Champ::Part},
                {"taille_artiste", tr("Taille de l'artiste"), Champ::Part}, {"logo", tr("Logo"), Champ::Logo},
                {"barre", tr("Barres"), Champ::Couleur},      {"c_titre", tr("Titre"), Champ::Couleur},
                {"c_artiste", tr("Artiste"), Champ::Couleur}, {"tranche", tr("Épaisseur du logo"), Champ::Couleur},
                {"lisere", tr("Contour du logo"), Champ::Couleur}};
        ajouterChoix(l);
        return l;
    }
    QVector<Champ> l;
    for (const QJsonValue &v : t.definition.value("champs").toArray()) {
        const QJsonObject o = v.toObject();
        const QString g = o.value("genre").toString();
        Champ c{o.value("cle").toString(), local(o.value("nom")),
                g == QLatin1String("couleur") ? Champ::Couleur : g == QLatin1String("logo") ? Champ::Logo : Champ::Texte};
        if (g == QLatin1String("choix")) {
            c.genre = Champ::Choix;
            for (const QJsonValue &x : o.value("choix").toArray())
                c.choix << titres::Modele{x.toObject().value("cle").toString(), local(x.toObject().value("nom"))};
        }
        l << c;
    }
    int i = 0; // tailles à part, après les textes
    while (i < l.size() && l[i].genre == Champ::Texte)
        ++i;
    const bool titre = aTexte(t.definition, QStringLiteral("titre")), sous = aTexte(t.definition, QStringLiteral("normal"));
    if (sous)
        l.insert(i, Champ{"part_sous", tr("Taille du second texte"), Champ::Part, {}});
    if (titre)
        l.insert(i, Champ{"part_titre", sous ? tr("Taille du texte principal") : tr("Taille du texte"), Champ::Part, {}});
    ajouterChoix(l);
    return l;
}

QString texte(const Titre &t, const QString &cle)
{
    if (cle == QLatin1String("style_clip"))
        return t.styleClip;
    if (cle == QLatin1String("arrivee_texte"))
        return t.arriveeTexte;
    if (cle == QLatin1String("effet_texte"))
        return t.effetTexte;
    if (cle == QLatin1String("arrivee_logo"))
        return t.arriveeLogo;
    if (cle == QLatin1String("effet_logo"))
        return t.effetLogo;
    if (t.estModele() && (cle == QLatin1String("part_titre") || cle == QLatin1String("part_sous")))
        return QString::number(std::lround(part(t, cle == QLatin1String("part_titre")) * 100));
    if (t.estClip() && cle.startsWith(QLatin1String("taille_")))
        return QString::number(cle == QLatin1String("taille_titre") ? t.partTitre : t.partArtiste);
    if (t.estClip())
        return cle == QLatin1String("artiste") ? t.sousTexte : cle == QLatin1String("annee") ? t.annee : t.texte;
    return t.valeurs.value(cle).toString();
}

static QColor *couleurClip(Titre &t, const QString &cle)
{
    return cle == QLatin1String("barre")       ? &t.couleurBarre
           : cle == QLatin1String("c_titre")   ? &t.couleur
           : cle == QLatin1String("c_artiste") ? &t.couleurArtiste
           : cle == QLatin1String("tranche")   ? &t.couleurTranche
           : cle == QLatin1String("couleur2")  ? &t.couleurClip2
                                               : &t.couleurLisere;
}

QColor couleur(const Titre &t, const QString &cle)
{
    if (cle == QLatin1String("couleur_effet"))
        return t.couleurEffet;
    if (t.estClip())
        return *couleurClip(const_cast<Titre &>(t), cle);
    QColor c(t.valeurs.value(cle).toString());
    if (!c.isValid())
        c = QColor(champ(t.definition, cle).value("valeur").toString());
    return c.isValid() ? c : QColor(Qt::white);
}

QByteArray logo(const Titre &t, const QString &cle)
{
    return t.estClip() ? t.logo : QByteArray::fromBase64(t.valeurs.value(cle).toString().toLatin1());
}

void reglerTexte(Titre &t, const QString &cle, const QString &s)
{
    if (cle == QLatin1String("style_clip")) {
        titres::reglerStyleClip(t, s);
        return;
    }
    if (cle == QLatin1String("arrivee_texte") || cle == QLatin1String("effet_texte")) {
        (cle == QLatin1String("effet_texte") ? t.effetTexte : t.arriveeTexte) = s;
        return;
    }
    if (cle == QLatin1String("arrivee_logo") || cle == QLatin1String("effet_logo")) {
        (cle == QLatin1String("effet_logo") ? t.effetLogo : t.arriveeLogo) = s;
        return;
    }
    if (t.estClip() && cle.startsWith(QLatin1String("taille_"))) {
        (cle == QLatin1String("taille_titre") ? t.partTitre : t.partArtiste) = std::clamp(s.toInt(), Titre::PART_MIN, Titre::PART_MAX);
        return;
    }
    if (t.estClip()) {
        (cle == QLatin1String("artiste") ? t.sousTexte : cle == QLatin1String("annee") ? t.annee : t.texte) = s;
        return;
    }
    if ((cle == QLatin1String("part_titre") || cle == QLatin1String("part_sous")) && s.toInt() == 100) { // rien à garder
        t.valeurs.remove(cle);
        return;
    }
    t.valeurs.insert(cle, s);
    const auto l = champs(t);
    if (!l.isEmpty() && l.first().cle == cle)
        t.texte = s;
}

void reglerCouleur(Titre &t, const QString &cle, const QColor &c)
{
    if (cle == QLatin1String("couleur_effet"))
        t.couleurEffet = c;
    else if (t.estClip())
        *couleurClip(t, cle) = c;
    else
        t.valeurs.insert(cle, c.name(QColor::HexArgb));
}

void reglerLogo(Titre &t, const QString &cle, const QByteArray &o)
{
    if (t.estClip())
        t.logo = o;
    else
        t.valeurs.insert(cle, QString::fromLatin1(o.toBase64()));
}

// ---------------------------------------------------------------------------------------------------------------

QString dossier()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Pixane/Pixane Video/");
    const QString essai = qEnvironmentVariable("PIXANE_REGLAGES"); // essais : jamais les modèles du vrai logiciel
    return essai.isEmpty() ? base + QStringLiteral("modeles") : base + QStringLiteral("modeles-essais/") + essai;
}

// Modèles enregistrés par l'utilisateur
static QVector<Entree> lesMiens()
{
    QVector<Entree> l;
    const QDir dir(dossier());
    for (const QString &f : dir.entryList({QStringLiteral("*.json")}, QDir::Files)) {
        const QJsonObject o = lire(dir.filePath(f));
        const Titre t = Titre::depuisJson(o.value("titre").toObject());
        if (t.estClip() || (t.estModele() && valide(t.definition)))
            l << Entree{f, o.value("nom").toString(), true, t};
    }
    std::sort(l.begin(), l.end(), [](const Entree &a, const Entree &b) { return a.nom.localeAwareCompare(b.nom) < 0; });
    return l;
}

QVector<Entree> tous()
{
    QVector<Entree> l;
    for (const titres::Modele &s : titres::stylesClip()) { // bandeau artiste et titre : un modèle par style
        Titre t = titres::parDefaut(QStringLiteral("clip"));
        titres::reglerStyleClip(t, s.cle);
        l << Entree{s.cle.isEmpty() ? QStringLiteral("clip") : QStringLiteral("clip-") + s.cle, tr("%1 : artiste et titre").arg(s.nom), false, t,
                    tr("Présentation")};
    }
    static const QVector<QJsonObject> livres = [] { // lus une seule fois
        QVector<QJsonObject> v;
        for (const QString &n : QDir(QStringLiteral(":/modeles")).entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
            if (const QJsonObject d = lire(QStringLiteral(":/modeles/") + n); valide(d))
                v << d;
        std::stable_sort(v.begin(), v.end(), [](const QJsonObject &a, const QJsonObject &b) {
            return a.value("ordre").toInt(1000) < b.value("ordre").toInt(1000);
        });
        return v;
    }();
    for (const QJsonObject &d : livres)
        l << Entree{d.value("id").toString(), nom(d), false, nouveau(d), local(d.value("famille"))};
    // packs Pixane ajoutés par l'utilisateur : une famille par pack
    for (const packs::Pack &p : packs::installes())
        for (const QString &f : p.titres) {
            const QJsonObject o = packs::lireJson(f);
            const QString id = QStringLiteral("pack:") + f;
            if (valide(o)) {
                l << Entree{id, nom(o), false, nouveau(o), p.nom};
            } else {
                const Titre t = Titre::depuisJson(o.value("titre").toObject());
                if (t.estClip() || (t.estModele() && valide(t.definition)))
                    l << Entree{id, o.value("nom").toString(QFileInfo(f).completeBaseName()), false, t, p.nom};
            }
        }
    return l + lesMiens();
}

static QString fichierDe(const QString &nomVoulu)
{
    for (const Entree &e : lesMiens())
        if (e.nom.compare(nomVoulu, Qt::CaseInsensitive) == 0)
            return e.id;
    return {};
}

bool existe(const QString &nomVoulu)
{
    return !fichierDe(nomVoulu).isEmpty();
}

bool enregistrer(const QString &nomVoulu, const Titre &t)
{
    QString f = fichierDe(nomVoulu);
    if (f.isEmpty())
        f = QUuid::createUuid().toString(QUuid::Id128) + QStringLiteral(".json");
    if (!QDir().mkpath(dossier()))
        return false;
    QSaveFile s(dossier() + QLatin1Char('/') + f);
    if (!s.open(QIODevice::WriteOnly))
        return false;
    s.write(QJsonDocument(QJsonObject{{"nom", nomVoulu}, {"titre", t.versJson()}}).toJson(QJsonDocument::Compact));
    return s.commit();
}

bool supprimer(const QString &id)
{
    if (id.contains(QLatin1Char('/')) || id.contains(QLatin1Char('\\')) || !id.endsWith(QLatin1String(".json")))
        return false;
    return QFile::remove(dossier() + QLatin1Char('/') + id);
}

double dureeEntree(const Titre &t)
{
    return std::clamp(t.definition.value("entree").toDouble(25), 1.0, 1000.0);
}

double dureeSortie(const Titre &t)
{
    return std::clamp(t.definition.value("sortie").toDouble(25), 1.0, 1000.0);
}

double secondes(const Titre &t)
{
    return std::clamp(t.definition.value("duree").toDouble(6), 0.5, 600.0);
}

bool aHorloge(const Titre &t)
{
    return t.estModele() && !texte(t, QStringLiteral("temps")).isEmpty();
}

QString horloge(const Titre &t, int imageMontage, int imageTitre, double ips)
{
    const QString genre = t.estModele() ? texte(t, QStringLiteral("temps")) : QString();
    ips = ips > 0 ? ips : 25;
    if (genre == QLatin1String("code"))
        return temps::code(imageMontage, ips);
    if (genre == QLatin1String("chrono")) {
        const int dixiemes = int(std::floor(std::max(0, imageTitre) * 10 / ips));
        return QStringLiteral("%1:%2.%3")
            .arg(dixiemes / 600, 2, 10, QLatin1Char('0'))
            .arg(dixiemes / 10 % 60, 2, 10, QLatin1Char('0'))
            .arg(dixiemes % 10);
    }
    if (genre == QLatin1String("heure")) {
        // « 14:30 », « 14h30 », « 14:30:05 » ; sinon minuit
        static const QRegularExpression re(QStringLiteral("(\\d{1,2})\\s*[:hH.]\\s*(\\d{1,2})(?:\\s*[:m.]\\s*(\\d{1,2}))?"));
        const auto m = re.match(texte(t, QStringLiteral("heure")));
        const long long depart = m.hasMatch() ? m.captured(1).toInt() * 3600LL + m.captured(2).toInt() * 60 + m.captured(3).toInt() : 0;
        const long long x = (depart + (long long)(std::floor(std::max(0, imageTitre) / ips))) % 86400;
        return QStringLiteral("%1:%2:%3")
            .arg(x / 3600, 2, 10, QLatin1Char('0'))
            .arg(x / 60 % 60, 2, 10, QLatin1Char('0'))
            .arg(x % 60, 2, 10, QLatin1Char('0'));
    }
    return {};
}

QImage dessiner(const Titre &t0, QSize taille, double f, double s, double phase, const QString &horloge)
{
    Titre copie;
    if (!horloge.isEmpty()) {
        copie = t0;
        copie.valeurs.insert(QStringLiteral("horloge"), horloge);
    }
    const Titre &t = horloge.isEmpty() ? t0 : copie;
    QImage image(taille, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const QJsonArray calques = ajuster(t, t.definition.value("calques").toArray());
    Scene sc{t, taille.width() * 0.88 / std::max(0.001, echelle(t, taille)), {}, {}, {}, 0};
    for (const QJsonValue &v : calques)
        if (const QString id = v.toObject().value("id").toString(); !id.isEmpty())
            sc.parId.insert(id, v.toObject());
    const Cadre d = cadrer(sc, calques, taille);
    if (d.zone.isEmpty())
        return image;
    auto dessin = [&](QImage &im, const Cadre &cadre, double ff, double ss, bool aPart) {
        QPainter p(&im);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        peindre(p, sc, calques, cadre, ff, ss, phase, aPart);
    };
    if (s < 0 && f >= dureeEntree(t)) {
        dessin(image, d, f, s, false);
    } else { // flou de mouvement : moyenne de plusieurs instants, seulement dans les lignes où quelque chose bouge
        constexpr int INSTANTS = 8;
        const double milieu = d.origine.y() + d.zone.center().y() * d.k, demi = (d.zone.height() / 2 + 160) * d.k;
        const int haut = std::clamp(int(milieu - demi), 0, taille.height() - 1);
        const int bas = std::clamp(int(milieu + demi), haut + 1, taille.height());
        const int l = taille.width(), h = bas - haut;
        Cadre decale = d;
        decale.origine -= QPointF(0, haut);
        std::vector<quint16> somme(size_t(l) * size_t(h) * 4, 0);
        for (int i = 0; i < INSTANTS; ++i) {
            const double q = -(i + 0.5) / INSTANTS * 0.5; // la moitié de la durée d'une image
            QImage un(l, h, QImage::Format_ARGB32_Premultiplied);
            un.fill(Qt::transparent);
            dessin(un, decale, std::max(0.0, f + q), s >= 0 ? std::max(0.0, s + q) : s, false);
            for (int y = 0; y < h; ++y) {
                const uchar *src = un.constScanLine(y);
                quint16 *dst = somme.data() + size_t(y) * size_t(l) * 4;
                for (int x = 0; x < l * 4; ++x)
                    dst[x] = quint16(dst[x] + src[x]);
            }
        }
        for (int y = 0; y < h; ++y) {
            uchar *dst = image.scanLine(haut + y);
            const quint16 *src = somme.data() + size_t(y) * size_t(l) * 4;
            for (int x = 0; x < l * 4; ++x)
                dst[x] = uchar((src[x] + INSTANTS / 2) / INSTANTS);
        }
    }
    dessin(image, d, f, s, true);
    return image;
}

} // namespace modeles
