#include "transitions.h"
#include "dossiers.h"

#include <Mlt.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QStandardPaths>

#include <cmath>
#include <functional>

namespace transitions {

namespace {

QString tr(const char *t)
{
    return QCoreApplication::translate("transitions", t);
}

constexpr int L = 640, H = 360; // taille des motifs (MLT les met à la taille de l'image)
constexpr double PI = 3.14159265358979323846;

// Valeur du motif (0 à 1) en chaque point : les points les plus bas passent en premier au clip suivant.
std::function<double(double, double)> fonctionMotif(const QString &cle)
{
    // x, y de 0 à 1
    if (cle == QLatin1String("volet_droite"))
        return [](double x, double) { return x; };
    if (cle == QLatin1String("volet_gauche"))
        return [](double x, double) { return 1 - x; };
    if (cle == QLatin1String("volet_bas"))
        return [](double, double y) { return y; };
    if (cle == QLatin1String("volet_haut"))
        return [](double, double y) { return 1 - y; };
    if (cle == QLatin1String("diagonale"))
        return [](double x, double y) { return (x + y) / 2; };
    if (cle == QLatin1String("cercle"))
        return [](double x, double y) {
            const double dx = (x - 0.5) * 16.0 / 9.0, dy = y - 0.5;
            return std::sqrt(dx * dx + dy * dy) / std::sqrt((8.0 / 9) * (8.0 / 9) + 0.25);
        };
    if (cle == QLatin1String("losange"))
        return [](double x, double y) { return (std::abs(x - 0.5) + std::abs(y - 0.5)); };
    if (cle == QLatin1String("portes"))
        return [](double x, double) { return std::abs(x - 0.5) * 2; };
    if (cle == QLatin1String("horloge"))
        return [](double x, double y) {
            double a = std::atan2(x - 0.5, 0.5 - y); // 0 en haut, sens des aiguilles
            if (a < 0)
                a += 2 * PI;
            return a / (2 * PI);
        };
    if (cle == QLatin1String("stores"))
        return [](double, double y) {
            const double bandes = 8;
            return std::fmod(y * bandes, 1.0);
        };
    if (cle == QLatin1String("noir") || cle == QLatin1String("blanc"))
        return [](double, double) { return 0.5; }; // passage d'un coup, au milieu (caché par la couleur)
    return {};
}

// adoucissement du bord des volets
double douceur(const QString &cle)
{
    return cle == QLatin1String("stores") ? 0.05 : 0.12;
}

QString dossier()
{
    return dossiers::travail(QStringLiteral("motifs")); // réglable dans les Préférences
}

} // namespace

QVector<Genre> genres()
{
    return {{"fondu", tr("Fondu enchaîné")},
            {"noir", tr("Passage par le noir")},
            {"blanc", tr("Passage par le blanc")},
            {"volet_droite", tr("Volet vers la droite")},
            {"volet_gauche", tr("Volet vers la gauche")},
            {"volet_bas", tr("Volet vers le bas")},
            {"volet_haut", tr("Volet vers le haut")},
            {"diagonale", tr("Volet en diagonale")},
            {"cercle", tr("Cercle")},
            {"losange", tr("Losange")},
            {"portes", tr("Portes")},
            {"horloge", tr("Horloge")},
            {"stores", tr("Stores")},
            {"glisser_gauche", tr("Glissement vers la gauche")},
            {"glisser_droite", tr("Glissement vers la droite")},
            {"glisser_haut", tr("Glissement vers le haut")},
            {"zoom", tr("Zoom")}};
}

QString nom(const QString &cle)
{
    for (const auto &g : genres())
        if (g.cle == cle)
            return g.nom;
    for (const auto &g : genresSon())
        if (g.cle == cle)
            return g.nom;
    return cle;
}

QVector<Genre> genresSon()
{
    return {{"fondu", tr("Gain constant")}, {"puissance", tr("Puissance constante")}};
}

QVector<Genre> transitionsSon()
{
    return {{QStringLiteral("sonfondu:0"), tr("Son : gain constant")},
            {QStringLiteral("sonfondu:1"), tr("Son : puissance constante")},
            {QStringLiteral("sonfondu:2"), tr("Son : exponentiel")},
            {QStringLiteral("sonfondu:3"), tr("Son : fin douce")}};
}

QString aideTransitionSon()
{
    return tr("Transition du son : à glisser sur la fin d'un clip de son (le son baisse jusqu'au silence, pour "
              "terminer), sur son début (le son monte), ou sur une coupe entre deux sons (fondu croisé).");
}

QVector<Genre> genresFondu()
{
    return {{"noir", tr("Noir")},
            {"blanc", tr("Blanc")},
            {"transparent", tr("Transparence")},
            {"flou", tr("Flou")},
            {"film", tr("Brûlure de film")}};
}

QString couleurPassage(const QString &cle)
{
    if (cle == QLatin1String("noir"))
        return QStringLiteral("#000000");
    if (cle == QLatin1String("blanc"))
        return QStringLiteral("#ffffff");
    return {};
}

QString motif(const QString &cle)
{
    const auto f = fonctionMotif(cle);
    if (!f)
        return {};
    const QString chemin = dossier() + QLatin1Char('/') + cle + QStringLiteral(".pgm");
    if (QFileInfo::exists(chemin))
        return chemin;
    // PGM 16 bits (« P5 », valeurs sur deux octets, poids fort en premier)
    QByteArray o = QStringLiteral("P5\n%1 %2\n65535\n").arg(L).arg(H).toLatin1();
    o.reserve(o.size() + L * H * 2);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < L; ++x) {
            const double v = std::clamp(f((x + 0.5) / L, (y + 0.5) / H), 0.0, 1.0);
            const int n = int(std::lround(v * 65535));
            o.append(char(n >> 8));
            o.append(char(n & 255));
        }
    QFile fichier(chemin + QStringLiteral(".tmp"));
    if (!fichier.open(QIODevice::WriteOnly))
        return {};
    fichier.write(o);
    fichier.close();
    QFile::remove(chemin);
    QFile::rename(chemin + QStringLiteral(".tmp"), chemin);
    return chemin;
}

Mlt::Transition *creer(Mlt::Profile &profil, const QString &cle, int duree, QSize taille)
{
    const int fin = std::max(1, duree - 1);
    const int l = taille.width(), h = taille.height();
    if (cle.startsWith(QLatin1String("glisser")) || cle == QLatin1String("zoom")) {
        auto *t = new Mlt::Transition(profil, "affine");
        QString depart;
        if (cle == QLatin1String("glisser_gauche"))
            depart = QStringLiteral("%1 0 %1 %2 1").arg(l).arg(h);   // arrive par la droite
        else if (cle == QLatin1String("glisser_droite"))
            depart = QStringLiteral("%1 0 %2 %3 1").arg(-l).arg(l).arg(h);
        else if (cle == QLatin1String("glisser_haut"))
            depart = QStringLiteral("0 %1 %2 %1 1").arg(h).arg(l);   // arrive par le bas
        else
            depart = QStringLiteral("%1 %2 0 0 0").arg(l / 2).arg(h / 2); // zoom depuis le centre
        t->set("rect", QStringLiteral("0=%1;%2=0 0 %3 %4 1").arg(depart).arg(fin).arg(l).arg(h).toUtf8().constData());
        t->set("fill", 1);
        t->set("distort", 1);
        return t;
    }
    auto *t = new Mlt::Transition(profil, "luma");
    const QString m = motif(cle);
    if (!m.isEmpty())
        t->set("resource", m.toUtf8().constData());
    const bool net = cle == QLatin1String("noir") || cle == QLatin1String("blanc");
    t->set("softness", net ? 0.0 : douceur(cle));
    return t;
}

QImage apercu(const QString &cle, QSize taille)
{
    // A en orange, B en bleu-violet, montrés à mi-chemin de la transition
    const QColor a(0xF2, 0x8C, 0x3A), b(0x6E, 0x7C, 0xFF);
    QImage im(taille, QImage::Format_ARGB32_Premultiplied);
    im.fill(a);
    QPainter p(&im);
    p.setRenderHint(QPainter::Antialiasing);
    const auto f = fonctionMotif(cle);
    if (cle == QLatin1String("fondu")) {
        QColor m((a.red() + b.red()) / 2, (a.green() + b.green()) / 2, (a.blue() + b.blue()) / 2);
        QLinearGradient g(0, 0, taille.width(), 0);
        g.setColorAt(0, a);
        g.setColorAt(1, b);
        p.fillRect(im.rect(), g);
    } else if (cle == QLatin1String("noir") || cle == QLatin1String("blanc")) {
        QLinearGradient g(0, 0, taille.width(), 0);
        g.setColorAt(0, a);
        g.setColorAt(0.5, cle == QLatin1String("noir") ? Qt::black : Qt::white);
        g.setColorAt(1, b);
        p.fillRect(im.rect(), g);
    } else if (f) {
        for (int y = 0; y < taille.height(); ++y)
            for (int x = 0; x < taille.width(); ++x)
                if (f((x + 0.5) / taille.width(), (y + 0.5) / taille.height()) < 0.45)
                    im.setPixelColor(x, y, b);
    } else if (cle == QLatin1String("zoom")) {
        const QRectF r(taille.width() * 0.25, taille.height() * 0.25, taille.width() * 0.5, taille.height() * 0.5);
        p.fillRect(r, b);
    } else {
        QRectF r(0, 0, taille.width() * 0.55, taille.height());
        if (cle == QLatin1String("glisser_gauche"))
            r.moveLeft(taille.width() * 0.45);
        else if (cle == QLatin1String("glisser_haut"))
            r = QRectF(0, taille.height() * 0.45, taille.width(), taille.height() * 0.55);
        p.fillRect(r, b);
    }
    return im;
}

namespace {

// part de « b » de 0 à 1 : seuil adouci, comme la transition « luma » de MLT
double partLuma(double valeur, double doux, double t)
{
    const double u = std::clamp((t * (1 + doux) - valeur) / doux, 0.0, 1.0);
    return u * u * (3 - 2 * u);
}

// chaque point : couleur de a, de b et part de b selon (x, y)
template <typename Part>
QImage melanger(const QImage &a, const QImage &b, Part part)
{
    QImage r(a.size(), QImage::Format_RGBA8888);
    for (int y = 0; y < r.height(); ++y) {
        const uchar *pa = a.constScanLine(y), *pb = b.constScanLine(y);
        uchar *o = r.scanLine(y);
        for (int x = 0; x < r.width(); ++x, pa += 4, pb += 4, o += 4) {
            const int k = int(std::lround(part((x + 0.5) / r.width(), (y + 0.5) / r.height()) * 256));
            for (int c = 0; c < 3; ++c)
                o[c] = uchar((pa[c] * (256 - k) + pb[c] * k) >> 8);
            o[3] = 255;
        }
    }
    return r;
}

// passage par une couleur : a s'efface vers la couleur, puis b en sort
QImage parCouleur(const QImage &a, const QImage &b, const QColor &couleur, const std::function<double(double)> &avance)
{
    QImage fond(a.size(), QImage::Format_RGBA8888);
    fond.fill(couleur);
    const QImage m = melanger(a, b, [&](double x, double) { return avance(x) < 0.5 ? 0.0 : 1.0; });
    return melanger(fond, m, [&](double x, double) { return std::abs(avance(x) - 0.5) * 2; });
}

} // namespace

QImage image(const QString &cle, const QImage &a0, const QImage &b0, double t)
{
    const QImage a = a0.convertToFormat(QImage::Format_RGBA8888);
    const QImage b = (b0.size() == a.size() ? b0 : b0.scaled(a.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation))
                         .convertToFormat(QImage::Format_RGBA8888);
    if (a.isNull() || b.isNull())
        return a;
    t = std::clamp(t, 0.0, 1.0);
    if (const QString couleur = couleurPassage(cle); !couleur.isEmpty())
        return parCouleur(a, b, QColor(couleur), [t](double) { return t; });
    if (cle.startsWith(QLatin1String("glisser")) || cle == QLatin1String("zoom")) {
        const double l = a.width(), h = a.height(), u = 1 - t;
        QRectF r(0, 0, l, h);
        if (cle == QLatin1String("glisser_gauche"))
            r.moveLeft(l * u);
        else if (cle == QLatin1String("glisser_droite"))
            r.moveLeft(-l * u);
        else if (cle == QLatin1String("glisser_haut"))
            r.moveTop(h * u);
        else
            r = QRectF(l / 2 * u, h / 2 * u, l * t, h * t);
        QImage sortie = a.copy();
        QPainter p(&sortie);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (cle == QLatin1String("zoom"))
            p.setOpacity(t);
        if (!r.isEmpty())
            p.drawImage(r, b);
        return sortie;
    }
    if (const auto f = fonctionMotif(cle)) {
        const double doux = douceur(cle);
        return melanger(a, b, [&](double x, double y) { return partLuma(f(x, y), doux, t); });
    }
    return melanger(a, b, [t](double, double) { return t; });
}

QImage resume(const QString &cle, const QImage &a, const QImage &b)
{
    if (a.isNull() || a.size() != b.size())
        return image(cle, a, b, 0.5);
    const QImage ia = a.convertToFormat(QImage::Format_RGBA8888), ib = b.convertToFormat(QImage::Format_RGBA8888);
    // fondus : l'avancement va de gauche à droite (les deux images et le passage se voient d'un coup)
    auto avance = [](double x) { return std::clamp((x - 0.2) / 0.6, 0.0, 1.0); };
    if (const QString couleur = couleurPassage(cle); !couleur.isEmpty())
        return parCouleur(ia, ib, QColor(couleur), avance);
    if (cle == QLatin1String("fondu"))
        return melanger(ia, ib, [&](double x, double) { return avance(x); });
    return image(cle, a, b, cle == QLatin1String("zoom") ? 0.65 : 0.5);
}

} // namespace transitions
