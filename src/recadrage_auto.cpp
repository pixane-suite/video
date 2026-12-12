#include "recadrage_auto.h"

#include "dossiers.h"
#include "modeles_ia.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTextStream>

#include <algorithm>
#include <cmath>

namespace recadrageauto {

QString cheminAnalyse(const QString &source)
{
    return dossiers::travail(QStringLiteral("cadrage")) + QLatin1Char('/') + dossiers::empreinte(source)
           + QStringLiteral("-v2.txt"); // v2 : avec les changements de plan
}

QVector<Point> lire(const QString &source)
{
    QVector<Point> v;
    QFile f(cheminAnalyse(source));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return v;
    QTextStream in(&f);
    bool coupe = false;
    while (!in.atEnd()) {
        const QStringList l = in.readLine().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (l.size() == 2 && l[0] == QLatin1String("coupe")) {
            coupe = true;
            continue;
        }
        if (l.size() < 4)
            continue;
        Point p;
        p.t = l[0].toDouble();
        p.x = std::clamp(l[1].toDouble(), 0.0, 1.0);
        p.y = std::clamp(l[2].toDouble(), 0.0, 1.0);
        p.personne = l[3].toDouble();
        p.coupe = coupe && !v.isEmpty();
        coupe = false;
        v << p;
    }
    return v;
}

bool analyser(const QString &source, QString *erreur, const std::function<bool(int)> &avance)
{
    auto tr = [](const char *t) { return QCoreApplication::translate("recadrageauto", t); };
    const QString sortie = cheminAnalyse(source);
    if (QFileInfo(sortie).size() > 0)
        return true;
    QProcess p;
    p.setProgram(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-ia.exe"));
    // sans le modèle de détourage, l'analyse se fait quand même (ce qui bouge et le détail)
    p.setArguments({QStringLiteral("cadrer"), source, modelesia::chemin(modelesia::modnet()), sortie + QStringLiteral(".part")});
    p.start();
    if (!p.waitForStarted(10000)) {
        if (erreur)
            *erreur = tr("Le programme d'analyse (pixane-ia.exe) ne démarre pas.");
        return false;
    }
    QByteArray reste;
    while (p.state() != QProcess::NotRunning) {
        p.waitForReadyRead(15); // court : l'aperçu reste consultable pendant le calcul
        reste += p.readAllStandardOutput();
        int n;
        while ((n = int(reste.indexOf('\n'))) >= 0) {
            const QByteArray ligne = reste.left(n).trimmed();
            reste.remove(0, n + 1);
            if (ligne.startsWith("progression ") && avance && !avance(ligne.mid(12).toInt())) {
                p.kill();
                p.waitForFinished(3000);
                QFile::remove(sortie + QStringLiteral(".part"));
                return false;
            }
        }
        if (avance && !avance(-1)) { // -1 : laisser la fenêtre vivre, sans nouvelle avance
            p.kill();
            p.waitForFinished(3000);
            QFile::remove(sortie + QStringLiteral(".part"));
            return false;
        }
    }
    if (p.exitCode() != 0 || !QFile::exists(sortie + QStringLiteral(".part"))) {
        if (erreur)
            *erreur = tr("L'analyse de « %1 » n'a pas abouti.")
                          .arg(QFileInfo(source).fileName());
        QFile::remove(sortie + QStringLiteral(".part"));
        return false;
    }
    QFile::remove(sortie);
    return QFile::rename(sortie + QStringLiteral(".part"), sortie);
}

namespace {

QVector<Point> lisserPlan(const QVector<Point> &points, bool horizontal);

} // namespace

QVector<Point> lisser(const QVector<Point> &points, bool horizontal)
{
    // chaque plan à part : au changement de plan, le cadre saute directement au nouveau sujet
    QVector<Point> r;
    int debut = 0;
    for (int i = 1; i <= points.size(); ++i)
        if (i == points.size() || points[i].coupe) {
            r += lisserPlan(points.mid(debut, i - debut), horizontal);
            debut = i;
        }
    return r;
}

namespace {

QVector<Point> lisserPlan(const QVector<Point> &points, bool horizontal)
{
    QVector<Point> v = points;
    const int n = int(v.size());
    if (n < 3)
        return v;
    auto val = [horizontal](const Point &p) { return horizontal ? p.x : p.y; };
    // 1. médiane sur 5 instants : un instant isolé (personne mal vue) ne fait pas sauter le cadre
    QVector<double> m(n);
    for (int i = 0; i < n; ++i) {
        double w[5];
        int c = 0;
        for (int j = std::max(0, i - 2); j <= std::min(n - 1, i + 2); ++j)
            w[c++] = val(v[j]);
        std::sort(w, w + c);
        m[i] = w[c / 2];
    }
    // 2. cadreur : immobile tant que le sujet reste près du centre, puis il suit en douceur (dans les deux sens du
    // temps : le cadre part avant le sujet, sans retard)
    const double zone = 0.06;
    auto suivre = [&](QVector<double> in, bool retour) {
        QVector<double> out(n);
        double c = 0; // départ : la moyenne des 2 premières (ou dernières) secondes
        const int m8 = std::min(n, 8);
        for (int j = 0; j < m8; ++j)
            c += in[retour ? n - 1 - j : j] / m8;
        for (int s = 0; s < n; ++s) {
            const int i = retour ? n - 1 - s : s;
            const double e = in[i] - c;
            if (std::abs(e) > zone)
                c += (e - std::copysign(zone, e)) * 0.35;
            out[i] = c;
        }
        return out;
    };
    const QVector<double> a = suivre(m, false), b = suivre(m, true);
    QVector<double> r(n);
    for (int i = 0; i < n; ++i)
        r[i] = (a[i] + b[i]) / 2;
    // 3. adoucir encore (moyenne sur une seconde)
    for (int i = 0; i < n; ++i) {
        double s = 0;
        int c = 0;
        for (int j = std::max(0, i - 2); j <= std::min(n - 1, i + 2); ++j, ++c)
            s += r[j];
        (horizontal ? v[i].x : v[i].y) = s / c;
    }
    return v;
}

// garde les points utiles d'une courbe (Ramer-Douglas-Peucker) : une ligne droite reste une ligne droite
void simplifier(const QVector<QPointF> &p, int a, int b, double tolerance, QVector<bool> &garder)
{
    if (b <= a + 1)
        return;
    double pire = -1;
    int ou = -1;
    for (int i = a + 1; i < b; ++i) {
        const double t = (p[i].x() - p[a].x()) / std::max(1e-9, p[b].x() - p[a].x());
        const double d = std::abs(p[i].y() - (p[a].y() + t * (p[b].y() - p[a].y())));
        if (d > pire) {
            pire = d;
            ou = i;
        }
    }
    if (pire > tolerance) {
        garder[ou] = true;
        simplifier(p, a, ou, tolerance, garder);
        simplifier(p, ou, b, tolerance, garder);
    }
}

} // namespace

Effets recadrer(const Effets &e, const QVector<Point> &points, const ClipPose &clip, double ips, double k, bool horizontal)
{
    Effets r = e;
    r.cadrage = QStringLiteral("remplir");
    const QString nom = horizontal ? QStringLiteral("x") : QStringLiteral("y");
    r.cles.remove(QStringLiteral("x"));
    r.cles.remove(QStringLiteral("y"));
    r.anime = false;
    const double z = std::max(1.0, r.zoom / 100 * k);
    const double borne = 50 * (z - 1);              // au-delà, on verrait un bord vide
    auto decalage = [&](double centre) { return std::clamp(100 * z * (0.5 - centre), -borne, borne); };
    double &fixe = horizontal ? r.x : r.y;
    (horizontal ? r.y : r.x) = 0;
    if (points.isEmpty() || ips <= 0) {
        fixe = 0;
        return r;
    }
    const QVector<Point> lisse = lisser(points, horizontal);
    auto aT = [&](double t) { // centre lissé à un temps du fichier (pas de mélange de deux plans)
        auto it = std::lower_bound(lisse.cbegin(), lisse.cend(), t, [](const Point &p, double v) { return p.t < v; });
        if (it == lisse.cbegin())
            return horizontal ? it->x : it->y;
        if (it == lisse.cend())
            return horizontal ? lisse.last().x : lisse.last().y;
        const Point &b = *it, &a = *std::prev(it);
        if (b.coupe)
            return horizontal ? a.x : a.y;
        const double f = (t - a.t) / std::max(1e-6, b.t - a.t);
        return horizontal ? a.x + f * (b.x - a.x) : a.y + f * (b.y - a.y);
    };
    // une valeur tous les quarts de seconde du clip, puis seulement les points utiles
    QVector<QPointF> courbe;
    const int pas = std::max(1, int(std::lround(ips / 4)));
    QVector<int> images;
    for (int s = clip.entree;; s += pas) {
        images << std::min(s, clip.sortie);
        if (images.last() >= clip.sortie)
            break;
    }
    if (!clip.estImage) // changements de plan : la dernière image de l'ancien plan et la première du nouveau
        for (const Point &p : lisse)
            if (p.coupe)
                for (int img = clip.entree; img <= clip.sortie; ++img)
                    if (clip.imageFichier(img) / ips >= p.t - 1e-3) {
                        if (img > clip.entree)
                            images << img - 1 << img;
                        break;
                    }
    std::sort(images.begin(), images.end());
    images.erase(std::unique(images.begin(), images.end()), images.end());
    for (int img : std::as_const(images)) {
        const double t = clip.estImage ? 0 : clip.imageFichier(img) / ips;
        courbe << QPointF(img, decalage(aT(t)));
    }
    QVector<bool> garder(courbe.size(), false);
    garder.first() = garder.last() = true;
    simplifier(courbe, 0, int(courbe.size()) - 1, 0.4, garder);
    Cles cles;
    for (int i = 0; i < courbe.size(); ++i)
        if (garder[i])
            cles.insert(int(courbe[i].x()), Cle{std::round(courbe[i].y() * 100) / 100, 0});
    double mini = 1e9, maxi = -1e9, somme = 0;
    for (const Cle &c : std::as_const(cles)) {
        mini = std::min(mini, c.valeur);
        maxi = std::max(maxi, c.valeur);
        somme += c.valeur;
    }
    if (maxi - mini < 1.5) // le cadre bougerait à peine : une seule valeur, sans image clé
        fixe = std::round(somme / cles.size() * 100) / 100;
    else {
        fixe = cles.first().valeur;
        r.cles.insert(nom, cles);
    }
    return r;
}

} // namespace recadrageauto
