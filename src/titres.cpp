#include "titres.h"

#include "bandeaux_clip.h"
#include "logo3d.h"
#include "modeles_titres.h"
#include "texte_anime.h"

#include <QRegularExpression>

#include <QJsonArray>
#include "dossiers.h"
#include "visu_dessin.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>
#include <utility>
#include <vector>

namespace titres {

namespace {

QString tr(const char *t)
{
    return QCoreApplication::translate("titres", t);
}

constexpr double SECONDES_ANIMATION = 0.6; // durée d'une entrée ou d'une sortie animée

// État d'une image du titre pendant une animation.
struct Etat {
    double opacite = 1.0;
    double echelle = 1.0;
    QPointF decalage;        // en pixels
    int caracteres = -1;     // machine à écrire : nombre de lettres visibles (-1 = toutes)
    double haut = -1;        // générique : position du haut du texte (en pixels), -1 = selon la position
    double gauche = 0;       // texte défilant : position du bord gauche du texte (en pixels)
    double clip = -1;        // bandeau artiste et titre : temps depuis le début (en 25es de seconde)
    double clipSortie = -1;  // temps depuis le début de la sortie (négatif : pas encore)
    QString texteArrivee;    // arrivée lettre par lettre en cours (avancement « avance »)
    double avance = 1;
    double phase = 0;        // effet sur le texte : où il en est
    double force = 1;
    double chantes = -1;     // karaoké : mots déjà dits (3,5 = trois mots et la moitié du quatrième ; -1 = aucun)
    QString horloge;         // modèles : temps qui défile montré à cette image
};

bool defilant(const Titre &t)
{
    return t.modele == QLatin1String("defilant");
}

struct Ligne {
    QString texte;
    QFont police;
    double largeur = 0, hauteur = 0, montee = 0;
};

// Lignes du titre (texte puis sous-texte) avec leurs polices, à l'échelle de l'image.
QVector<Ligne> lignes(const Titre &t, double k, double largeurMax = 0)
{
    QVector<Ligne> l;
    QFont f(t.police);
    f.setPixelSize(std::max(4, int(std::lround(t.taille * k))));
    f.setBold(t.gras);
    f.setItalic(t.italique);
    f.setHintingPreference(QFont::PreferNoHinting);
    QFont fs = f;
    fs.setPixelSize(std::max(4, int(std::lround(t.taille * k * 0.5))));
    fs.setBold(false);
    auto ajouter = [&l, largeurMax](const QString &texte, const QFont &police) {
        const QStringList morceaux = texte.split(QLatin1Char('\n'));
        QFontMetricsF fm(police);
        for (const QString &m : morceaux) {
            if (largeurMax <= 0) {
                l << Ligne{m, police, fm.horizontalAdvance(m), fm.height() * 1.12, fm.ascent()};
                continue;
            }
            // sous-titres : retour à la ligne entre deux mots quand la ligne est trop large
            QString ligne;
            for (const QString &mot : m.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
                const QString essai = ligne.isEmpty() ? mot : ligne + QLatin1Char(' ') + mot;
                if (!ligne.isEmpty() && fm.horizontalAdvance(essai) > largeurMax) {
                    l << Ligne{ligne, police, fm.horizontalAdvance(ligne), fm.height() * 1.12, fm.ascent()};
                    ligne = mot;
                } else {
                    ligne = essai;
                }
            }
            l << Ligne{ligne, police, fm.horizontalAdvance(ligne), fm.height() * 1.12, fm.ascent()};
        }
    };
    if (defilant(t)) { // une seule ligne : les retours à la ligne deviennent des points
        if (!t.texte.isEmpty())
            ajouter(QString(t.texte).replace(QLatin1Char('\n'), QStringLiteral("     •     ")), f);
        return l;
    }
    if (!t.texte.isEmpty())
        ajouter(t.texte, f);
    if (!t.sousTexte.isEmpty() && t.modele != QLatin1String("generique"))
        ajouter(t.sousTexte, fs);
    return l;
}

// ---- Bandeau artiste et titre -------------------------------------------------------------------------------
// Deux barres montent du bas, glissent vers la gauche et découvrent le titre et l'artiste (flou de mouvement) ; le logo
// arrive en relief, posé à plat, puis se redresse (logo3d). La sortie fait le chemin inverse. Temps en 25es de seconde, mesures pour une image de 1080 lignes.
constexpr double CLIP_ENTREE = 50, CLIP_SORTIE = 62;
constexpr double CLIP_TAILLE = 44; // hauteur des lettres de l'artiste à la taille normale

struct CleAnim {
    double t, v;
};

double valeur(std::initializer_list<CleAnim> cles, double t)
{
    const CleAnim *p = nullptr;
    for (const CleAnim &c : cles) {
        if (t <= c.t)
            return p ? p->v + (c.v - p->v) * (t - p->t) / (c.t - p->t) : c.v;
        p = &c;
    }
    return p->v;
}

// Nos styles (vinyle, onde, pixels) ; sinon les deux barres.
bool styleNous(const Titre &t)
{
    return t.estClip() && bandeaux::connu(t.styleClip);
}
double dureeEntree(const Titre &t)
{
    return t.estModele() ? modeles::dureeEntree(t) : styleNous(t) ? bandeaux::dureeEntree(t.styleClip) : CLIP_ENTREE;
}
double dureeSortie(const Titre &t)
{
    return t.estModele() ? modeles::dureeSortie(t) : styleNous(t) ? bandeaux::dureeSortie(t.styleClip) : CLIP_SORTIE;
}

// Temps du bandeau à l'image « i » d'un clip de « duree » images (clips courts : animations accélérées).
Etat etatClip(const Titre &t0, double i, double duree, double ips)
{
    const double entree = dureeEntree(t0), sortie = dureeSortie(t0);
    const double total = duree * 25 / ips, t = i * 25 / ips;
    const double q = std::clamp(total / (entree + sortie), 0.001, 1.0);
    Etat e;
    e.clip = t / q;
    e.clipSortie = (t - (total - sortie * q)) / q;
    return e;
}

// Effet sur le texte d'un bandeau ou d'un modèle : où il en est à l'image « i ».
double phaseClip(const Titre &t, int i, int duree, double ips)
{
    if (styleNous(t)) { // le disque tourne, l'onde bat : les images reviennent à chaque période
        const int n = int(std::lround(bandeaux::periode(t.styleClip) * ips));
        return n > 0 ? double(i % n) / n : 0;
    }
    if (t.effetTexte.isEmpty())
        return 0;
    const double entree = dureeEntree(t), sortie = dureeSortie(t);
    const double q = std::clamp(duree * 25 / ips / (entree + sortie), 0.001, 1.0);
    return texteanime::phase(t.effetTexte, i, int(std::ceil(entree * q * ips / 25)), ips);
}

QString titreClip(const Titre &t)
{
    const QString titre = t.texte.simplified(), annee = t.annee.simplified();
    if (annee.isEmpty())
        return titre;
    return titre.isEmpty() ? annee : QStringLiteral("%1 (%2)").arg(titre, annee);
}

// Barres : places des deux lignes selon leurs tailles ; l'ensemble reste centré en face du logo.
struct LignesBarres {
    double ft, fa;      // taille du titre et de l'artiste (1 = celle du style)
    double decale;      // les deux lignes, vers le bas
    double monte;       // le titre en plus, vers le haut (l'artiste prend plus de place)
    double baseTitre() const { return 882 - monte + decale; }
    double baseArtiste() const { return 929 + decale; }
    double bande() const { return 270 + 70 * std::max(0.0, std::max(ft, fa) - 1); } // bas de l'image où tout se passe
};
LignesBarres lignesBarres(const Titre &t)
{
    const double ft = t.partTitre / 100.0, fa = t.partArtiste / 100.0, a = 42.4 * (fa - 1), b = 28 * (ft - 1);
    return {ft, fa, (a + b) / 2, a};
}

// Les barres et les textes à un instant donné (le logo est dessiné à part) : le bas de l'image, sur « h » lignes.
QImage dessinerBarres(const Titre &t, QSize taille, double f, double s, bool avecLogo, int h, double phase, bool textes = true)
{
    QImage image(taille.width(), h, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    // en bas à gauche ; images verticales : un peu plus petit pour garder de la place au texte
    const double k = std::min(taille.height() / 1080.0, taille.width() / 1400.0) * std::clamp(t.taille, 10, 400) / CLIP_TAILLE;
    const double gauche = avecLogo ? 0 : -155; // sans logo, le texte prend sa place
    const bool sortie = s >= 0;
    const LignesBarres li = lignesBarres(t);

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(0, h);
    p.scale(k, k);
    p.translate(0, -1080);
    const double largeur = taille.width() / k;
    const QRectF tout(-10, -4000, largeur + 20, 6000);

    // barres (milieu) : celle du bas (artiste) et celle du haut (titre)
    const double repos = 293.3 + gauche, depart = 595.5 + gauche;
    double x1, y1, x2, y2;
    if (!sortie) {
        y1 = valeur({{0, 1149.1}, {1, 1042.1}, {8, 910.8}}, f);
        x1 = repos + (depart - repos) * valeur({{10, 1}, {11, 0.994}, {12, 0.961}, {13, 0.86}, {14, 0.7}, {15, 0.538}, {16, 0.407},
                                                {18, 0.25}, {20, 0.151}, {22, 0.09}, {24, 0.048}, {28, 0.007}, {32, 0}}, f);
        y2 = valeur({{0, 1105.1}, {7.3, 1042.1}, {14.6, 896.8}, {16.7, 879}}, f);
        x2 = repos + (depart - repos) * valeur({{16, 1}, {18, 0.978}, {20, 0.927}, {22, 0.825}, {24, 0.683}, {26, 0.52}, {28, 0.359},
                                                {30, 0.21}, {32, 0.09}, {34, 0.025}, {36, 0}}, f);
    } else {
        auto glisse = [](double q) {
            return valeur({{22, 0}, {25, 0.003}, {28, 0.0225}, {31, 0.0665}, {34, 0.15}, {35.5, 0.22}, {37, 0.314}, {38.5, 0.48},
                           {40, 0.719}, {41.5, 0.91}, {43, 0.991}, {44, 1}}, q);
        };
        x1 = repos + (depart - repos) * glisse(s - 6);
        y1 = valeur({{51, 910.8}, {53, 918}, {55, 948.5}, {56.5, 1000}, {58, 1056.7}, {61, 1112}}, s);
        x2 = repos + (depart - repos) * glisse(s);
        y2 = valeur({{43.5, 879}, {46, 897.5}, {47.5, 918}, {49, 948.2}, {50.5, 1005}, {52, 1062.7}, {55, 1114.8}}, s);
    }

    // textes : ils sortent de derrière leur barre (cachés à sa gauche)
    auto texte = [&](bool artiste, const QString &contenu, double pixels, double base, double barre, double avance, const QColor &couleur) {
        if (contenu.isEmpty() || avance <= 0 || !textes)
            return;
        QFont police(t.police);
        police.setPixelSize(200); // dessiné grand puis réduit : lettres régulières à toutes les tailles
        police.setBold(t.gras);
        police.setItalic(t.italique);
        police.setHintingPreference(QFont::PreferNoHinting);
        const QFontMetricsF fm(police);
        double e = pixels / 200;
        const double large = fm.horizontalAdvance(contenu) * e, place = largeur - (317 + gauche) - 40;
        if (large > place && place > 0) // texte trop long : réduit pour tenir
            e *= place / large;
        const double course = std::max(1500.0, std::min(large, place) + 40);
        if (!t.effetTexte.isEmpty()) {
            texteanime::Style st;
            st.couleur = couleur;
            st.couleurEffet = t.couleurEffet;
            st.bordSombre = t.ombre ? 3.6 : 0;
            st.couleurBord = QColor(0, 0, 0, 190);
            texteanime::Anim an;
            an.effet = t.effetTexte == QLatin1String("souligne") && !artiste ? QString() : t.effetTexte;
            an.phase = phase;
            an.force = sortie ? std::clamp(1 - s / 15, 0.0, 1.0) : 1;
            p.save();
            p.setClipRect(QRectF(barre, tout.top(), largeur + 20 - barre, tout.height()));
            texteanime::dessiner(p, {{contenu, police, QPointF(317 + gauche - course * (1 - avance), base), e}}, st, an);
            p.restore();
            return;
        }
        // le texte est dessiné une fois, puis seulement déplacé (flou de mouvement : 16 places par image)
        struct Garde {
            QString cle;
            QImage image;
            QPointF origine;
        };
        static thread_local Garde gardes[2];
        Garde &g = gardes[artiste ? 1 : 0];
        const QString cle = QStringLiteral("%1|%2|%3|%4|%5|%6").arg(police.toString(), contenu, couleur.name(QColor::HexArgb))
                                .arg(e, 0, 'f', 6).arg(k, 0, 'f', 6).arg(t.ombre);
        if (g.cle != cle) {
            QPainterPath chemin;
            chemin.addText(0, 0, police, contenu);
            const double z = e * k;
            const QRectF b = chemin.boundingRect().adjusted(-4 / e, -4 / e, 4 / e, 4 / e);
            const QPointF o(std::floor(b.left() * z), std::floor(b.top() * z));
            QImage im(std::max(1, int(std::ceil(b.right() * z - o.x()))), std::max(1, int(std::ceil(b.bottom() * z - o.y()))),
                      QImage::Format_ARGB32_Premultiplied);
            im.fill(Qt::transparent);
            QPainter q(&im);
            q.setRenderHint(QPainter::Antialiasing);
            q.translate(-o);
            q.scale(z, z);
            if (t.ombre) // bord sombre, pour rester lisible sur une image claire
                q.strokePath(chemin, QPen(QColor(0, 0, 0, 190), 3.6 / e, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            q.fillPath(chemin, couleur);
            q.end();
            g = {cle, im, o};
        }
        p.save();
        p.setClipRect(QRectF(barre, tout.top(), largeur + 20 - barre, tout.height()));
        const QPointF place0 = p.transform().map(QPointF(317 + gauche - course * (1 - avance), base)) + g.origine;
        p.resetTransform();
        p.drawImage(QPointF(avance >= 1 ? std::round(place0.x()) : place0.x(), std::round(place0.y())), g.image);
        p.restore();
    };
    const double a1 = 1 - (sortie ? valeur({{28, 0}, {31, 0.0027}, {34, 0.018}, {37, 0.052}, {40, 0.113}, {43, 0.22}, {44.5, 0.31},
                                            {46, 0.43}, {47.5, 0.63}, {49, 0.9}, {50, 1}}, s)
                                  : valeur({{7, 1}, {8, 0.825}, {9, 0.577}, {10, 0.33}, {11, 0.218}, {12, 0.17}, {14, 0.11}, {16, 0.068},
                                            {18, 0.044}, {20, 0.028}, {24, 0.0097}, {28, 0.0017}, {32, 0}}, f));
    const double a2 = 1 - (sortie ? valeur({{22, 0}, {25, 0.002}, {28, 0.012}, {31, 0.033}, {34, 0.067}, {37, 0.123}, {40, 0.212},
                                            {41.5, 0.28}, {43, 0.371}, {44.5, 0.51}, {46, 0.72}, {47.5, 1}}, s)
                                  : valeur({{12.5, 1}, {14, 0.95}, {16, 0.877}, {20, 0.711}, {24, 0.548}, {28, 0.4}, {32, 0.272},
                                            {36, 0.167}, {40, 0.086}, {44, 0.031}, {46, 0.013}, {48, 0.0035}, {50, 0}}, f));
    texte(false, titreClip(t), CLIP_TAILLE * 34 / 44 * li.ft, li.baseTitre(), x2, a2, t.couleur);
    texte(true, t.sousTexte.simplified(), CLIP_TAILLE * li.fa, li.baseArtiste(), x1, a1, t.couleurArtiste);

    // (en place : déplacées selon les tailles ; hors de l'image : pas du tout)
    // (hors de l'image, une grande barre descend d'autant plus : rien ne dépasse)
    const double q1 = std::clamp((1112 - y1) / (1112 - 910.8), 0.0, 1.0), q2 = std::clamp((1105 - y2) / (1105 - 879.0), 0.0, 1.0);
    const double bas1 = y1 + 21.2 + li.decale * q1 + 42.4 * std::max(0.0, li.fa - 1) * (1 - q1);
    const QRectF bas(x1 - 12.5, bas1 - 42.4 * li.fa, 25, 42.4 * li.fa);
    p.fillRect(bas, t.couleurBarre);
    // petit espace entre les deux barres quand elles sont l'une au-dessus de l'autre
    const double bas2 = y2 + 6 + (li.decale - li.monte) * q2 + 28 * std::max(0.0, li.ft - 1) * (1 - q2);
    QRectF haut(x2 - 12.5, bas2 - 28 * li.ft, 25, 28 * li.ft);
    if (x1 < repos + 25 && std::abs(x1 - x2) < 25 && y2 < y1 && haut.bottom() > bas.top() - 4.6)
        haut.setBottom(std::max(haut.top(), bas.top() - 4.6));
    p.fillRect(haut, t.couleurBarre);

    p.end();
    return image;
}

// Textes du bandeau qui arrivent lettre par lettre (sans flou de mouvement), à la place du glissement derrière les barres.
void textesClip(QPainter &p, const Titre &t, double largeur, double gauche, double f, double s, double phase)
{
    const LignesBarres li = lignesBarres(t);
    auto texte = [&](bool artiste, const QString &contenu, double pixels, double base, double debut, double debutSortie, const QColor &couleur) {
        if (contenu.isEmpty())
            return;
        QFont police(t.police);
        police.setPixelSize(200);
        police.setBold(t.gras);
        police.setItalic(t.italique);
        police.setHintingPreference(QFont::PreferNoHinting);
        double e = pixels / 200;
        const double large = QFontMetricsF(police).horizontalAdvance(contenu) * e, place = largeur - (317 + gauche) - 40;
        if (large > place && place > 0)
            e *= place / large;
        texteanime::Style st;
        st.couleur = couleur;
        st.couleurEffet = t.couleurEffet;
        st.bordSombre = t.ombre ? 3.6 : 0;
        st.couleurBord = QColor(0, 0, 0, 190);
        texteanime::Anim an;
        an.arrivee = t.arriveeTexte;
        an.a = s >= 0 ? 1 - (s - debutSortie) / 23 : (f - debut) / (CLIP_ENTREE - debut);
        // (une fois les barres passées) ; le trait seulement sous l'artiste
        an.effet = t.effetTexte == QLatin1String("souligne") && !artiste ? QString() : t.effetTexte;
        an.phase = phase;
        an.force = s >= 0 ? std::clamp(1 - s / 15, 0.0, 1.0) : 1;
        texteanime::dessiner(p, {{contenu, police, QPointF(317 + gauche, base), e}}, st, an);
    };
    texte(false, titreClip(t), CLIP_TAILLE * 34 / 44 * li.ft, li.baseTitre(), 27, 0, t.couleur);
    texte(true, t.sousTexte.simplified(), CLIP_TAILLE * li.fa, li.baseArtiste(), 21, 4, t.couleurArtiste);
}

QImage dessinerClip(const Titre &t, QSize taille, double f, double s, double phase)
{
    const bool lettres = texteanime::estArrivee(t.arriveeTexte);
    const double k = std::min(taille.height() / 1080.0, taille.width() / 1400.0) * std::clamp(t.taille, 10, 400) / CLIP_TAILLE;
    const bool logo = !t.logo.isEmpty(), sortie = s >= 0;
    QImage image(taille, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const int bande = std::clamp(int(std::ceil(lignesBarres(t).bande() * k)), 1, taille.height()), dessus = taille.height() - bande;
    // flou de mouvement : moyenne de plusieurs instants, seulement dans la bande où quelque chose bouge
    const bool bouge = sortie ? s > 22 : f < CLIP_ENTREE;
    if (!bouge) {
        QPainter p(&image);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(0, dessus, dessinerBarres(t, taille, f, s, logo, bande, phase, !lettres));
    } else {
        constexpr int INSTANTS = 16;
        const int l = taille.width(), h = bande;
        std::vector<quint16> somme(size_t(l) * size_t(h) * 4, 0);
        int haut = h, bas = -1;
        for (int i = 0; i < INSTANTS; ++i) {
            const double d = -(i + 0.5) / INSTANTS * 0.5; // la moitié de la durée d'une image
            const QImage un = dessinerBarres(t, taille, sortie ? f : std::max(0.0, f + d), sortie ? std::max(0.0, s + d) : s, logo, bande,
                                             phase, !lettres);
            for (int y = 0; y < h; ++y) {
                const uchar *src = un.constScanLine(y);
                const quint32 *mots = reinterpret_cast<const quint32 *>(src);
                if (std::all_of(mots, mots + l, [](quint32 m) { return m == 0; }))
                    continue;
                haut = std::min(haut, y);
                bas = std::max(bas, y);
                quint16 *dst = somme.data() + size_t(y) * size_t(l) * 4;
                for (int x = 0; x < l * 4; ++x)
                    dst[x] = quint16(dst[x] + src[x]);
            }
        }
        for (int y = haut; y <= bas; ++y) {
            uchar *dst = image.scanLine(dessus + y);
            const quint16 *src = somme.data() + size_t(y) * size_t(l) * 4;
            for (int x = 0; x < l * 4; ++x)
                dst[x] = uchar((src[x] + INSTANTS / 2) / INSTANTS);
        }
    }
    if (lettres) {
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(0, taille.height());
        p.scale(k, k);
        p.translate(0, -1080);
        textesClip(p, t, taille.width() / k, logo ? 0 : -155, f, s, phase);
    }
    if (logo) {
        logo3d::Reglages r;
        r.logo = t.logo;
        r.tranche = t.couleurTranche;
        r.lisere = t.couleurLisere;
        r.particules = t.couleurBarre;
        r.arrivee = t.arriveeLogo;
        r.effet = t.effetLogo;
        r.zone = QSizeF(142, 117); // sans le déformer
        r.centre = QPointF(198, 896);
        r.k = k;
        QPainter p(&image);
        p.translate(0, taille.height());
        p.scale(k, k);
        p.translate(0, -1080);
        logo3d::dessiner(p, r, sortie ? std::min(50.0, CLIP_SORTIE - s) : f);
    }
    return image;
}

QImage dessiner(const Titre &t, QSize taille, const Etat &e)
{
    if (styleNous(t))
        return bandeaux::dessiner(t, taille, e.clip, e.clipSortie, e.phase);
    if (t.estClip())
        return dessinerClip(t, taille, e.clip, e.clipSortie, e.phase);
    if (t.estModele())
        return modeles::dessiner(t, taille, e.clip, e.clipSortie, e.phase, e.horloge);
    QImage image(taille, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (e.opacite <= 0.001)
        return image;
    const double k = taille.height() / 1080.0;
    const QVector<Ligne> l = lignes(t, k, t.modele == QLatin1String("legende") ? taille.width() * 0.86 : 0);
    if (l.isEmpty())
        return image;
    double largeurBloc = 0, hauteurBloc = 0;
    for (const Ligne &x : l) {
        largeurBloc = std::max(largeurBloc, x.largeur);
        hauteurBloc += x.hauteur;
    }
    const bool generique = t.modele == QLatin1String("generique");
    const bool bandeau = t.modele == QLatin1String("bandeau");
    const int colonne = generique ? 1 : defilant(t) ? 0 : t.position % 3;
    const int rangee = t.position / 3;
    const double margeX = taille.width() * 0.07, margeY = taille.height() * 0.08;
    const double rembourrage = t.fond ? l.first().hauteur * 0.35 : 0;
    const double barre = bandeau ? 10 * k : 0; // bandeau : barre de couleur à gauche

    // place du bloc de texte
    double x0 = colonne == 0 ? margeX + rembourrage + barre
                : colonne == 1 ? (taille.width() - largeurBloc) / 2
                              : taille.width() - margeX - rembourrage - largeurBloc;
    double y0 = rangee == 0 ? margeY + rembourrage
                : rangee == 1 ? (taille.height() - hauteurBloc) / 2
                             : taille.height() - margeY - rembourrage - hauteurBloc;
    if (generique)
        y0 = e.haut;
    if (defilant(t))
        x0 = e.gauche;

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setOpacity(e.opacite);
    // zoom autour du centre du bloc, puis décalage (glissement)
    const QPointF centre(x0 + largeurBloc / 2, y0 + hauteurBloc / 2);
    p.translate(e.decalage);
    p.translate(centre);
    p.scale(e.echelle, e.echelle);
    p.translate(-centre);

    // fond (encadré, bandeau)
    if (t.fond) {
        QRectF cadre(x0 - rembourrage - barre, y0 - rembourrage * 0.8, largeurBloc + 2 * rembourrage + barre,
                     hauteurBloc + 1.6 * rembourrage);
        if (defilant(t)) // bandeau sur toute la largeur, le texte glisse dedans
            cadre = QRectF(-2, cadre.top(), taille.width() + 4, cadre.height());
        QPainterPath forme;
        forme.addRoundedRect(cadre, 14 * k, 14 * k);
        p.setOpacity(e.opacite * (e.texteArrivee.isEmpty() ? 1 : std::clamp(e.avance * 3, 0.0, 1.0)));
        p.fillPath(forme, t.couleurFond);
        if (bandeau) {
            QPainterPath trait;
            trait.addRoundedRect(QRectF(cadre.left(), cadre.top(), barre, cadre.height()), barre / 2, barre / 2);
            p.fillPath(trait, QColor(0x7C, 0x6C, 0xFF));
        }
    }

    p.setOpacity(e.opacite);

    // texte : chemin de chaque ligne (alignée selon la colonne), limité aux lettres visibles
    QPainterPath chemin;
    int reste = e.caracteres < 0 ? INT_MAX : e.caracteres;
    double y = y0;
    QVector<texteanime::Ligne> animees;
    for (const Ligne &x : l) {
        const double dx = colonne == 0 ? 0 : colonne == 1 ? (largeurBloc - x.largeur) / 2 : largeurBloc - x.largeur;
        const QString visible = x.texte.left(std::max(0, reste));
        reste -= int(x.texte.size());
        if (!visible.isEmpty()) {
            const QPointF base(x0 + dx, y + x.montee + (x.hauteur - x.hauteur / 1.12) / 2);
            chemin.addText(base, x.police, visible);
            animees << texteanime::Ligne{visible, x.police, base, 1};
        }
        y += x.hauteur;
    }
    if (!t.karaoke && (!e.texteArrivee.isEmpty() || !t.effetTexte.isEmpty())) { // lettres animées, effet sur le texte
        texteanime::Style st;
        st.couleur = t.couleur;
        st.couleurEffet = t.couleurEffet;
        st.ombreDouce = t.ombre ? std::max(1.5, 4 * k) : 0;
        st.contour = t.contour ? t.epaisseurContour * k * 2 : 0;
        st.couleurContour = t.couleurContour;
        texteanime::dessiner(p, animees, st, {e.texteArrivee, e.avance, t.effetTexte, e.phase, e.force});
        p.end();
        return image;
    }
    if (t.ombre) {
        const double d = std::max(1.5, 4 * k);
        for (int i = 3; i >= 1; --i) { // ombre un peu douce : trois passages de plus en plus nets
            p.save();
            p.translate(d * i / 2.0, d * i / 2.0);
            p.fillPath(chemin, QColor(0, 0, 0, 55));
            p.restore();
        }
    }
    if (t.contour && t.epaisseurContour > 0) {
        QPen stylo(t.couleurContour, t.epaisseurContour * k * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.strokePath(chemin, stylo);
    }
    p.fillPath(chemin, t.couleur);
    if (t.karaoke && e.chantes > 0) {
        // karaoké : la partie déjà dite, de gauche à droite, mot après mot
        QPainterPath zone;
        double reste = e.chantes, yy = y0;
        static const QRegularExpression motRe(QStringLiteral("\\S+"));
        for (const Ligne &x : l) {
            const double dx = colonne == 0 ? 0 : colonne == 1 ? (largeurBloc - x.largeur) / 2 : largeurBloc - x.largeur;
            QFontMetricsF fm(x.police);
            double coupe = -1;
            for (auto it = motRe.globalMatch(x.texte); it.hasNext() && reste > 0;) {
                const auto m = it.next();
                const double a = fm.horizontalAdvance(x.texte.left(m.capturedStart()));
                const double b = fm.horizontalAdvance(x.texte.left(m.capturedEnd()));
                coupe = a + (b - a) * std::min(1.0, reste);
                reste -= 1;
            }
            if (coupe > 0)
                zone.addRect(QRectF(x0 + dx - x.hauteur, yy, coupe + x.hauteur, x.hauteur));
            yy += x.hauteur;
            if (reste <= 0)
                break;
        }
        p.setClipPath(zone);
        p.fillPath(chemin, t.couleurChantee);
    }
    p.end();
    return image;
}

// Karaoké : nombre de mots dits à l'image « i » du clip (par quarts de mot, pour réutiliser les images).
double motsChantes(const Titre &t, int i, int duree)
{
    static const QRegularExpression motRe(QStringLiteral("\\S+"));
    QVector<int> lettres;
    for (auto it = motRe.globalMatch(t.texte); it.hasNext();)
        lettres << int(it.next().capturedLength());
    const int n = int(lettres.size());
    if (n == 0)
        return -1;
    QVector<QPoint> mots = t.mots;
    if (mots.size() != n) { // pas de temps (ou texte changé) : mots répartis sur le clip selon leur longueur
        mots.clear();
        int total = 0;
        for (int l : lettres)
            total += l + 1;
        double debut = 0;
        for (int l : lettres) {
            const double d = double(duree) * (l + 1) / std::max(1, total);
            mots << QPoint(int(std::lround(debut)), int(std::lround(debut + d)));
            debut += d;
        }
    }
    double chantes = 0;
    for (int k = 0; k < n; ++k) {
        const QPoint m = mots[k];
        if (i >= m.y())
            chantes = k + 1;
        else if (i >= m.x()) {
            const double a = double(i - m.x() + 1) / std::max(1, m.y() - m.x());
            chantes = k + std::floor(std::min(1.0, a) * 4) / 4;
            break;
        } else
            break;
    }
    return chantes;
}

// Largeur du texte (texte défilant).
double largeurTexte(const Titre &t, QSize taille)
{
    double l = 0;
    for (const Ligne &x : lignes(t, taille.height() / 1080.0))
        l = std::max(l, x.largeur);
    return l;
}

// Hauteur totale du texte (générique).
double hauteurTexte(const Titre &t, QSize taille)
{
    double h = 0;
    for (const Ligne &x : lignes(t, taille.height() / 1080.0))
        h += x.hauteur;
    return h;
}

int nombreLettres(const Titre &t)
{
    int n = 0;
    for (const Ligne &x : lignes(t, 1))
        n += int(x.texte.size());
    return n;
}

int imagesAnimation(const QString &genre, double ips, bool sortie)
{
    if (genre == QLatin1String("aucune"))
        return 0;
    const double s = !texteanime::estArrivee(genre) ? SECONDES_ANIMATION : sortie ? texteanime::SECONDES_SORTIE : texteanime::SECONDES_ARRIVEE;
    return std::max(1, int(std::lround(s * ips)));
}

// État d'une animation d'entrée (avancement a de 0 à 1 ; pour la sortie : a de 1 à 0).
Etat etatAnimation(const QString &genre, double a, QSize taille, bool bandeau)
{
    Etat e;
    a = std::clamp(a, 0.0, 1.0);
    const double doux = 1 - std::pow(1 - a, 3); // ralentit en arrivant
    if (texteanime::estArrivee(genre)) {
        e.texteArrivee = genre;
        e.avance = a;
        return e;
    }
    if (genre == QLatin1String("fondu")) {
        e.opacite = a;
    } else if (genre == QLatin1String("glisser")) {
        e.opacite = std::min(1.0, a * 1.6);
        if (bandeau)
            e.decalage = QPointF(-(1 - doux) * taille.width() * 0.25, 0);
        else
            e.decalage = QPointF(0, (1 - doux) * taille.height() * 0.10);
    } else if (genre == QLatin1String("zoom")) {
        e.opacite = std::min(1.0, a * 1.4);
        e.echelle = 0.6 + 0.4 * doux;
    } else if (genre == QLatin1String("gauche") || genre == QLatin1String("droite")) {
        e.opacite = std::min(1.0, a * 2);
        e.decalage = QPointF((genre == QLatin1String("gauche") ? -1 : 1) * (1 - doux) * taille.width() * 0.6, 0);
    } else if (genre == QLatin1String("haut") || genre == QLatin1String("bas")) {
        e.opacite = std::min(1.0, a * 2);
        e.decalage = QPointF(0, (genre == QLatin1String("haut") ? -1 : 1) * (1 - doux) * taille.height() * 0.5);
    } else if (genre == QLatin1String("rebond")) {
        // grossit un peu trop, puis revient (« retour élastique »)
        const double c = 1.70158, u = a - 1;
        e.opacite = std::min(1.0, a * 2.5);
        e.echelle = std::max(0.05, 0.3 + 0.7 * (1 + (c + 1) * u * u * u + c * u * u));
    }
    return e;
}

// Nombre d'images de l'entrée et de la sortie (titres très courts : animations raccourcies).
std::pair<int, int> imagesEntreeSortie(const Titre &t, double ips, int duree)
{
    int nEntree = imagesAnimation(t.entree, ips, false), nSortie = imagesAnimation(t.sortie, ips, true);
    while (nEntree + nSortie > duree - 1 && (nEntree > 0 || nSortie > 0)) {
        if (nEntree >= nSortie && nEntree > 0)
            --nEntree;
        else if (nSortie > 0)
            --nSortie;
    }
    return {nEntree, nSortie};
}

QString cle(const QByteArray &donnees)
{
    return QString::fromLatin1(QCryptographicHash::hash(donnees, QCryptographicHash::Sha1).toHex().left(16));
}

// Images d'un titre à dessiner : le nom de chacune est connu tout de suite, le dessin se fait ensuite sur plusieurs cœurs.
struct ADessiner {
    QString chemin;
    Etat etat;
};

void dessinerTout(const Titre &t, QSize taille, const QVector<ADessiner> &l)
{
    std::atomic<int> suivante{0};
    auto travail = [&] {
        for (int i; (i = suivante++) < l.size();)
            ecrireQoi(dessiner(t, taille, l[i].etat), l[i].chemin);
    };
    const int n = std::min<int>(int(std::clamp(std::thread::hardware_concurrency(), 1u, 16u)), int(l.size()));
    std::vector<std::thread> fils;
    for (int i = 1; i < n; ++i)
        fils.emplace_back(travail);
    travail();
    for (auto &f : fils)
        f.join();
}

// Chemin de l'image ; ajoutée à « reste » si elle n'existe pas encore.
QString fichierImage(const Titre &t, QSize taille, const QByteArray &etat, const Etat &e, QVector<ADessiner> &reste)
{
    const QByteArray donnees = QJsonDocument(t.versJson()).toJson(QJsonDocument::Compact) + '|'
                               + QByteArray::number(taille.width()) + 'x' + QByteArray::number(taille.height())
                               + '|' + etat;
    const QString chemin = dossierCache() + QLatin1Char('/') + cle(donnees) + QStringLiteral(".qoi");
    if (!QFileInfo::exists(chemin) && std::none_of(reste.begin(), reste.end(), [&](const ADessiner &a) { return a.chemin == chemin; }))
        reste << ADessiner{chemin, e};
    return chemin;
}

} // namespace
} // namespace titres

// ---------------------------------------------------------------------------------------------------------------

QJsonObject Titre::versJson() const
{
    QJsonObject o{{"modele", modele},
                       {"texte", texte},
                       {"sous_texte", sousTexte},
                       {"police", police},
                       {"taille", taille},
                       {"gras", gras},
                       {"italique", italique},
                       {"couleur", couleur.name(QColor::HexArgb)},
                       {"contour", contour},
                       {"couleur_contour", couleurContour.name(QColor::HexArgb)},
                       {"epaisseur_contour", epaisseurContour},
                       {"ombre", ombre},
                       {"fond", fond},
                       {"couleur_fond", couleurFond.name(QColor::HexArgb)},
                       {"position", position},
                       {"entree", entree},
                       {"sortie", sortie},
                       {"vitesse", vitesse}};
    if (karaoke || !mots.isEmpty()) {
        QJsonArray m;
        for (const QPoint &p : mots)
            m.append(QJsonArray{p.x(), p.y()});
        o.insert("karaoke", QJsonObject{{"actif", karaoke}, {"couleur", couleurChantee.name(QColor::HexRgb)}, {"mots", m}});
    }
    if (estClip()) {
        QJsonObject b{{"annee", annee},
                                     {"logo", QString::fromLatin1(logo.toBase64())},
                                     {"couleur_artiste", couleurArtiste.name(QColor::HexArgb)},
                                     {"couleur_barre", couleurBarre.name(QColor::HexArgb)},
                                     {"couleur_tranche", couleurTranche.name(QColor::HexArgb)},
                                     {"couleur_lisere", couleurLisere.name(QColor::HexArgb)}};
        if (!styleClip.isEmpty()) {
            b.insert("style", styleClip);
            b.insert("couleur2", couleurClip2.name(QColor::HexArgb));
        }
        if (partTitre != 100)
            b.insert("taille_titre", partTitre);
        if (partArtiste != 100)
            b.insert("taille_artiste", partArtiste);
        o.insert("clip", b);
    }
    if (!arriveeTexte.isEmpty())
        o.insert("arrivee_texte", arriveeTexte);
    if (!effetTexte.isEmpty()) {
        o.insert("effet_texte", effetTexte);
        o.insert("couleur_effet", couleurEffet.name(QColor::HexArgb));
    }
    if (!arriveeLogo.isEmpty())
        o.insert("arrivee_logo", arriveeLogo);
    if (!effetLogo.isEmpty())
        o.insert("effet_logo", effetLogo);
    if (estModele())
        o.insert("modele_titre", QJsonObject{{"definition", definition}, {"valeurs", valeurs}});
    if (estParticules())
        o.insert("particules", QJsonObject{{"sorte", style},
                                           {"couleur2", couleur2.name(QColor::HexRgb)},
                                           {"quantite", quantite},
                                           {"vent", vent}});
    if (estVisualiseur()) // le visualiseur audio garde ses réglages à part
        o.insert("visualiseur", QJsonObject{{"style", style},
                                            {"couleur2", couleur2.name(QColor::HexRgb)},
                                            {"barres", barres},
                                            {"largeur", largeurZone},
                                            {"hauteur", hauteurZone},
                                            {"gain", gain},
                                            {"piste_son", pisteSon}});
    return o;
}

Titre Titre::depuisJson(const QJsonObject &o)
{
    Titre t;
    t.modele = o.value("modele").toString(t.modele);
    t.texte = o.value("texte").toString();
    t.sousTexte = o.value("sous_texte").toString();
    t.police = o.value("police").toString(t.police);
    t.taille = o.value("taille").toInt(t.taille);
    t.gras = o.value("gras").toBool(t.gras);
    t.italique = o.value("italique").toBool(t.italique);
    t.couleur = QColor(o.value("couleur").toString(t.couleur.name(QColor::HexArgb)));
    t.contour = o.value("contour").toBool(t.contour);
    t.couleurContour = QColor(o.value("couleur_contour").toString(t.couleurContour.name(QColor::HexArgb)));
    t.epaisseurContour = o.value("epaisseur_contour").toInt(t.epaisseurContour);
    t.ombre = o.value("ombre").toBool(t.ombre);
    t.fond = o.value("fond").toBool(t.fond);
    t.couleurFond = QColor(o.value("couleur_fond").toString(t.couleurFond.name(QColor::HexArgb)));
    t.position = std::clamp(o.value("position").toInt(t.position), 0, 8);
    t.entree = o.value("entree").toString(t.entree);
    t.sortie = o.value("sortie").toString(t.sortie);
    t.vitesse = o.value("vitesse").toInt(t.vitesse);
    if (t.estParticules()) {
        const QJsonObject pa = o.value("particules").toObject();
        t.style = pa.value("sorte").toString(QStringLiteral("neige"));
        t.couleur2 = QColor(pa.value("couleur2").toString(t.couleur2.name(QColor::HexRgb)));
        t.quantite = std::clamp(pa.value("quantite").toInt(t.quantite), 0, 100);
        t.vent = std::clamp(pa.value("vent").toInt(t.vent), -100, 100);
        return t;
    }
    const QJsonObject v = o.value("visualiseur").toObject();
    t.style = v.value("style").toString(t.style);
    t.couleur2 = QColor(v.value("couleur2").toString(t.couleur2.name(QColor::HexRgb)));
    t.barres = std::clamp(v.value("barres").toInt(t.barres), 8, 160);
    t.largeurZone = std::clamp(v.value("largeur").toInt(t.largeurZone), 10, 100);
    t.hauteurZone = std::clamp(v.value("hauteur").toInt(t.hauteurZone), 10, 100);
    t.gain = std::clamp(v.value("gain").toInt(t.gain), 25, 400);
    t.pisteSon = v.value("piste_son").toInt(t.pisteSon);
    const QJsonObject b = o.value("clip").toObject();
    t.annee = b.value("annee").toString();
    t.logo = QByteArray::fromBase64(b.value("logo").toString().toLatin1());
    t.couleurArtiste = QColor(b.value("couleur_artiste").toString(t.couleurArtiste.name(QColor::HexArgb)));
    t.couleurBarre = QColor(b.value("couleur_barre").toString(t.couleurBarre.name(QColor::HexArgb)));
    t.couleurTranche = QColor(b.value("couleur_tranche").toString(t.couleurTranche.name(QColor::HexArgb)));
    t.couleurLisere = QColor(b.value("couleur_lisere").toString(t.couleurLisere.name(QColor::HexArgb)));
    t.styleClip = b.value("style").toString();
    t.partTitre = std::clamp(b.value("taille_titre").toInt(100), Titre::PART_MIN, Titre::PART_MAX);
    t.partArtiste = std::clamp(b.value("taille_artiste").toInt(100), Titre::PART_MIN, Titre::PART_MAX);
    t.couleurClip2 = QColor(b.value("couleur2").toString(t.couleurClip2.name(QColor::HexArgb)));
    t.arriveeTexte = o.value("arrivee_texte").toString();
    t.effetTexte = o.value("effet_texte").toString();
    t.couleurEffet = QColor(o.value("couleur_effet").toString(t.couleurEffet.name(QColor::HexArgb)));
    t.arriveeLogo = o.value("arrivee_logo").toString();
    t.effetLogo = o.value("effet_logo").toString();
    const QJsonObject d = o.value("modele_titre").toObject();
    t.definition = d.value("definition").toObject();
    t.valeurs = d.value("valeurs").toObject();
    const QJsonObject k = o.value("karaoke").toObject();
    t.karaoke = k.value("actif").toBool(false);
    t.couleurChantee = QColor(k.value("couleur").toString(t.couleurChantee.name(QColor::HexRgb)));
    for (const QJsonValue &m : k.value("mots").toArray())
        t.mots << QPoint(m.toArray().at(0).toInt(), m.toArray().at(1).toInt());
    return t;
}

namespace titres {

QVector<Modele> modeles()
{
    return {{"centre", tr("Titre centré")},     {"sous_titre", tr("Titre et sous-titre")},
            {"bandeau", tr("Bandeau (nom, lieu)")}, {"clip", tr("Bandeau artiste et titre (logo)")},
            {"encadre", tr("Texte encadré")},
            {"machine", tr("Machine à écrire")}, {"generique", tr("Générique qui défile")},
            {"defilant", tr("Texte défilant (bandeau)")}, {"legende", tr("Sous-titre (paroles)")}};
}

QString nomModele(const QString &cle)
{
    if (cle == QLatin1String("visualiseur"))
        return tr("Visualiseur audio");
    for (const auto &m : modeles())
        if (m.cle == cle)
            return m.nom;
    return cle;
}

QVector<Modele> sortesParticules()
{
    return {{"neige", tr("Neige")},           {"pluie", tr("Pluie")},       {"confettis", tr("Confettis")},
            {"etincelles", tr("Étincelles")}, {"braises", tr("Braises")},   {"poussiere", tr("Poussière dans la lumière")},
            {"bulles", tr("Bulles")},         {"etoiles", tr("Étoiles scintillantes")}};
}

QString nomTitre(const Titre &t)
{
    if (t.estParticules())
        for (const Modele &m : sortesParticules())
            if (m.cle == t.style)
                return tr("Particules : %1").arg(m.nom);
    if (t.estModele())
        if (const QString n = modeles::nom(t.definition); !n.isEmpty())
            return n;
    return nomModele(t.modele);
}

QVector<Modele> animations()
{
    return QVector<Modele>{{"aucune", tr("Aucune")},          {"fondu", tr("Fondu")},
            {"glisser", tr("Glissement")},      {"zoom", tr("Zoom")},
            {"rebond", tr("Zoom avec rebond")}, {"gauche", tr("Par la gauche")},
            {"droite", tr("Par la droite")},    {"haut", tr("Par le haut")},
            {"bas", tr("Par le bas")}}
           + arriveesTexte().mid(1);
}

QVector<Modele> arriveesLogo()
{
    return {{"", tr("Celle du modèle")},     {"relief", tr("Posé à plat, en relief")}, {"pirouette", tr("Pirouette")},
            {"bascule", tr("Suspendu, il se balance")}, {"rebond", tr("Tombe et rebondit")}, {"roulade", tr("Arrive en roulant")},
            {"morceaux", tr("Assemblé en morceaux")},  {"trace", tr("Contour dessiné")}};
}

QVector<Modele> arriveesTexte()
{
    return {{"", tr("Celle du modèle")},
            {"monte", tr("Lettres qui montent")},
            {"tombe", tr("Lettres qui tombent et rebondissent")},
            {"pivote", tr("Lettres qui pivotent en 3D")},
            {"lettres", tr("Zoom lettre par lettre")},
            {"vague", tr("Vague")},
            {"machine", tr("Machine à écrire (curseur)")},
            {"flou", tr("Flou qui devient net")},
            {"eparpille", tr("Lettres éparpillées")},
            {"decode", tr("Lettres au hasard (décodage)")},
            {"mots", tr("Mot par mot")},
            {"contour", tr("Contour dessiné, puis rempli")}};
}

QVector<Modele> effetsTexte()
{
    return {{"", tr("Aucun")},          {"reflet", tr("Reflet")},        {"lueur", tr("Lueur (néon)")},
            {"degrade", tr("Dégradé qui bouge")}, {"souligne", tr("Soulignement")}, {"relief", tr("Épaisseur 3D")},
            {"neon", tr("Néon en tubes (s'allume en grésillant)")}, {"neon_deux", tr("Néon en tubes, deux couleurs")},
            {"neon_cadre", tr("Néon en tubes, avec un cadre")},
            {"glitch", tr("Glitch (l'image saute)")},
            {"aberration", tr("Couleurs séparées")},
            {"chrome", tr("Chrome")},
            {"dore", tr("Doré")},
            {"ombre_longue", tr("Ombre longue")},
            {"double", tr("Double contour")},
            {"coupe", tr("Coupées en deux, puis rejointes")},
            {"tranches", tr("Tranches qui glissent")},
            {"surligneur", tr("Surligneur qui passe")},
            {"craie", tr("Craie")},
            {"pochoir", tr("Pochoir")},
            {"paillettes", tr("Paillettes")},
            {"led", tr("Lettres en points (LED)")},
            {"grossit", tr("Mots qui grossissent à tour de rôle")},
            {"ondule", tr("Ondulation")},
            {"verre", tr("Lettres en verre")},
            {"tampon", tr("Tampon")},
            {"fourmis", tr("Contour en pointillés qui tourne")},
            {"feu", tr("Feu doux")},
            {"retro80", tr("Rétro années 80")}};
}

QVector<Modele> effetsLogo()
{
    return {{"", tr("Celui du modèle")},   {"particules", tr("Particules")}, {"onde", tr("Ondes")},
            {"etincelles", tr("Étincelles")}, {"confettis", tr("Confettis")},   {"rayons", tr("Rayons de lumière")},
            {"poussiere", tr("Nuage de poussière")}, {"reflet", tr("Reflet qui traverse le logo")}, {"aucun", tr("Aucun")}};
}

QVector<Modele> stylesVisualiseur()
{
    return {{"barres", tr("Barres")}, {"miroir", tr("Barres en miroir")}, {"cercle", tr("Cercle")},
            {"onde", tr("Onde")}};
}

Titre parDefaut(const QString &modele)
{
    Titre t;
    t.modele = modele;
    if (modele == QLatin1String("particules")) {
        t.style = QStringLiteral("neige");
        t.taille = 100;
        t.vitesse = 100;
        t.couleur = Qt::white;
        t.couleur2 = QColor(0xDD, 0xEE, 0xFF);
        t.entree = t.sortie = QStringLiteral("aucune");
        return t;
    }
    if (modele == QLatin1String("visualiseur")) {
        t.couleur = QColor(0xA7, 0x8B, 0xFA); // violet -> bleu, comme le logo de Pixane Video
        t.position = 7;                       // en bas, au centre
        t.entree = t.sortie = QStringLiteral("aucune");
        return t;
    }
    if (modele == QLatin1String("sous_titre")) {
        t.texte = tr("Mon titre");
        t.sousTexte = tr("Un sous-titre");
    } else if (modele == QLatin1String("bandeau")) {
        t.texte = tr("Prénom Nom");
        t.sousTexte = tr("Lieu ou fonction");
        t.taille = 56;
        t.position = 6;
        t.fond = true;
        t.ombre = false;
        t.couleurFond = QColor(18, 20, 28, 200);
        t.entree = t.sortie = QStringLiteral("glisser");
    } else if (modele == QLatin1String("clip")) {
        t.couleur = t.couleurBarre = QColor(0x4F, 0x7C, 0xFF);
        t.taille = int(CLIP_TAILLE);
        t.position = 6;
        t.entree = t.sortie = QStringLiteral("aucune"); // animations à lui
        // options du dernier bandeau
        const QJsonObject o = QJsonDocument::fromJson(QSettings().value("titres/bandeau_clip").toByteArray()).object();
        if (!o.isEmpty()) {
            t = Titre::depuisJson(o);
            t.modele = modele;
        } else {
            reglerStyleClip(t, QStringLiteral("pixels"));
        }
        if (t.logo.isEmpty() && !o.value("sans_logo").toBool())
            t.logo = logoExemple();
        t.texte = tr("Titre du morceau");
        t.sousTexte = tr("Artiste");
        t.annee.clear();
    } else if (modele == QLatin1String("encadre")) {
        t.texte = tr("Texte encadré");
        t.taille = 72;
        t.fond = true;
        t.ombre = false;
        t.couleur = QColor(0x1d, 0x1f, 0x24);
        t.couleurFond = QColor(255, 255, 255, 235);
        t.entree = t.sortie = QStringLiteral("zoom");
    } else if (modele == QLatin1String("machine")) {
        t.texte = tr("Il était une fois…");
        t.taille = 80;
        t.gras = false;
        t.police = QStringLiteral("Consolas");
        t.entree = QStringLiteral("aucune");
        t.vitesse = 150; // 15 lettres par seconde
    } else if (modele == QLatin1String("defilant")) {
        t.texte = tr("Dernière nouvelle : le texte défile de droite à gauche\nAjoutez d'autres lignes");
        t.taille = 54;
        t.gras = false;
        t.fond = true;
        t.position = 7; // en bas
        t.entree = t.sortie = QStringLiteral("aucune");
        t.vitesse = 200;
    } else if (modele == QLatin1String("legende")) {
        t.texte = tr("Texte du sous-titre");
        t.taille = 50;
        t.gras = false;
        t.police = QStringLiteral("Segoe UI Semibold");
        t.fond = true;
        t.ombre = false;
        t.couleurFond = QColor(0, 0, 0, 165);
        t.position = 7; // en bas, au milieu
        t.entree = t.sortie = QStringLiteral("aucune");
    } else if (modele == QLatin1String("generique")) {
        t.texte = tr("Merci d'avoir regardé\n\nRéalisation\nVotre nom\n\nMusique\nTitre du morceau\n\nAvec\n"
                     "Toute la famille");
        t.taille = 60;
        t.gras = false;
        t.entree = t.sortie = QStringLiteral("aucune");
        t.vitesse = 100;
    } else {
        t.texte = tr("Mon titre");
    }
    return t;
}

void garderOptionsClip(const Titre &t)
{
    Titre o = t;
    o.texte.clear();
    o.sousTexte.clear();
    o.annee.clear();
    QJsonObject j = o.versJson();
    j.insert("sans_logo", o.logo.isEmpty()); // enlevé par l'utilisateur : le logo d'exemple ne revient pas
    QSettings().setValue("titres/bandeau_clip", QJsonDocument(j).toJson(QJsonDocument::Compact));
}

QVector<Modele> stylesClip()
{
    return {{"pixels", tr("Pixels")}, {"vinyle", tr("Vinyle")}, {"onde", tr("Onde sonore")}, {"", tr("Barres")}};
}

void reglerStyleClip(Titre &t, const QString &style)
{
    const QColor bleu(0x4F, 0x7C, 0xFF), blanc(Qt::white), pale(0xC9, 0xD2, 0xFF);
    const bool avant = bandeaux::connu(t.styleClip), apres = bandeaux::connu(style);
    if (avant != apres && t.couleur == (avant ? blanc : bleu) && t.couleurArtiste == (avant ? pale : blanc)) {
        t.couleur = apres ? blanc : bleu;
        t.couleurArtiste = apres ? pale : blanc;
    }
    t.styleClip = style;
}

QByteArray logoExemple()
{
    static const QByteArray o = logoPng(QImage(QStringLiteral(":/logo-exemple.png")));
    return o;
}

QByteArray logoPng(const QImage &source)
{
    QImage im = source.convertToFormat(QImage::Format_ARGB32);
    if (im.isNull())
        return {};
    // bords transparents enlevés : le logo remplit bien sa zone
    int x0 = im.width(), y0 = im.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < im.height(); ++y) {
        const QRgb *l = reinterpret_cast<const QRgb *>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x)
            if (qAlpha(l[x]) > 8) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = y;
            }
    }
    if (x1 < 0)
        return {};
    im = im.copy(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
    if (im.width() > 600 || im.height() > 600)
        im = im.scaled(600, 600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray o;
    QBuffer tampon(&o);
    tampon.open(QIODevice::WriteOnly);
    im.save(&tampon, "PNG");
    return o;
}

void lireNomClip(const QString &nom, QString &artiste, QString &titre, QString &annee)
{
    static const QRegularExpression anneeRe(QStringLiteral("[(\\[]((?:19|20)\\d\\d)[)\\]]"));
    QString s = nom;
    const auto m = anneeRe.match(s);
    if (m.hasMatch()) {
        annee = m.captured(1);
        s = s.left(m.capturedStart()); // ce qui suit l'année : qualité, numéro…
    }
    s = s.simplified();
    const int i = int(s.indexOf(QStringLiteral(" - ")));
    if (i > 0) {
        artiste = s.left(i).trimmed();
        titre = s.mid(i + 3).trimmed();
    } else if (m.hasMatch()) {
        titre = s;
    }
}

int dureeConseillee(const Titre &t, QSize taille, double ips)
{
    if (defilant(t)) {
        const double pixelsParImage = std::max(1, t.vitesse) * (taille.height() / 1080.0) / ips;
        return int(std::ceil((taille.width() + largeurTexte(t, taille)) / pixelsParImage)) + 1;
    }
    if (t.modele == QLatin1String("generique")) {
        const double k = taille.height() / 1080.0;
        const double pixelsParImage = std::max(1, t.vitesse) * k / ips;
        return int(std::ceil((taille.height() + hauteurTexte(t, taille)) / pixelsParImage)) + 1;
    }
    if (t.estClip())
        return int(std::lround((t.styleClip == QLatin1String("vinyle") ? 10.2 : 7.2) * ips)); // vinyle : ouvert plus longtemps
    if (t.estModele())
        return std::max(1, int(std::lround(modeles::secondes(t) * ips)));
    int duree = int(std::lround(5 * ips));
    if (t.modele == QLatin1String("machine"))
        duree = std::max(duree, int(std::ceil(nombreLettres(t) * 10.0 / std::max(1, t.vitesse) * ips)) + int(2 * ips));
    return duree;
}

QString dossierCache()
{
    return dossiers::travail(QStringLiteral("titres")); // réglable dans les Préférences
}

bool defile(const Titre &t)
{
    return t.modele == QLatin1String("generique") || defilant(t);
}

Defilement preparerDefilement(const Titre &t, QSize taille, double ips)
{
    Defilement d;
    d.horizontal = defilant(t);
    const double k = taille.height() / 1080.0;
    d.pas = std::max(1, t.vitesse) * k / std::max(1.0, ips);
    d.depart = d.horizontal ? taille.width() : taille.height();
    const QVector<Ligne> l = lignes(t, k);
    double largeurBloc = 0, hauteurBloc = 0;
    for (const Ligne &x : l) {
        largeurBloc = std::max(largeurBloc, x.largeur);
        hauteurBloc += x.hauteur;
    }
    const double rembourrage = t.fond && !l.isEmpty() ? l.first().hauteur * 0.35 : 0;
    const double margeY = taille.height() * 0.08;
    const int rangee = t.position / 3;
    // place du texte : dans le sens du défilement, 0 = son début
    const double x0 = d.horizontal ? 0 : (taille.width() - largeurBloc) / 2;
    const double y0 = !d.horizontal ? 0
                      : rangee == 0 ? margeY + rembourrage
                      : rangee == 1 ? (taille.height() - hauteurBloc) / 2
                                    : taille.height() - margeY - rembourrage - hauteurBloc;
    const QRectF cadre(x0 - rembourrage, y0 - rembourrage * 0.8, largeurBloc + 2 * rembourrage, hauteurBloc + 1.6 * rembourrage);
    if (t.fond && d.horizontal && !l.isEmpty()) {
        d.bandeY = cadre.top();
        d.bandeH = cadre.height();
        d.bande = t.couleurFond;
    }

    // la vitesse ne change pas le dessin : pas dans la clé
    Titre sansVitesse = t;
    sansVitesse.vitesse = 100;
    const QByteArray donnees = QJsonDocument(sansVitesse.versJson()).toJson(QJsonDocument::Compact) + "|defile1|"
                               + QByteArray::number(taille.width()) + 'x' + QByteArray::number(taille.height());
    d.fichier = dossierCache() + QLatin1Char('/') + cle(donnees) + QStringLiteral(".defile");
    if (QFileInfo::exists(d.fichier))
        return d;

    // tout ce qui est dessiné : texte, ombre, contour (les lettres dépassent un peu de leur ligne), fond
    const double ombre = std::max(1.5, 4 * k);
    const double autour = std::ceil((t.contour ? t.epaisseurContour * k : 0) + ombre * 1.5 + t.taille * k * 0.35 + 2);
    QRectF tout(x0, y0, largeurBloc, hauteurBloc);
    tout.adjust(-autour, -autour, autour, autour);
    if (t.fond && !d.horizontal)
        tout |= cadre.adjusted(-1, -1, 1, 1);
    QRect r = tout.toAlignedRect();
    // en travers du défilement : seulement ce qui se voit
    r = d.horizontal ? QRect(r.left(), std::max(0, r.top()), r.width(), std::min(taille.height(), r.bottom() + 1) - std::max(0, r.top()))
                     : QRect(std::max(0, r.left()), r.top(), std::min(taille.width(), r.right() + 1) - std::max(0, r.left()), r.height());

    struct Trace {
        QPainterPath chemin;
        QRectF cadre;
    };
    QVector<Trace> traces;
    double y = y0;
    for (const Ligne &x : l) {
        const double dx = d.horizontal ? 0 : (largeurBloc - x.largeur) / 2;
        // par groupes de mots : une très longue ligne (texte défilant) n'est pas redessinée en entier dans chaque tuile
        QFontMetricsF fm(x.police);
        double avance = 0;
        for (qsizetype i = 0; i < x.texte.size();) {
            qsizetype j = std::min<qsizetype>(i + 60, x.texte.size());
            while (j < x.texte.size() && x.texte[j - 1] != QLatin1Char(' ') && j < i + 400)
                ++j;
            const QString groupe = x.texte.mid(i, j - i);
            if (!groupe.trimmed().isEmpty()) {
                Trace tr;
                tr.chemin.addText(QPointF(x0 + dx + avance, y + x.montee + (x.hauteur - x.hauteur / 1.12) / 2), x.police, groupe);
                tr.cadre = tr.chemin.boundingRect().adjusted(-autour, -autour, autour, autour);
                traces << tr;
            }
            avance += fm.horizontalAdvance(groupe);
            i = j;
        }
        y += x.hauteur;
    }

    // tuiles de 256 pixels dans le sens du défilement, dessinées et compressées sur plusieurs cœurs
    struct Tuile {
        QRect r;
        QByteArray z;
    };
    QVector<Tuile> tuiles;
    if (!l.isEmpty() && r.width() > 0 && r.height() > 0) {
        const int longueur = d.horizontal ? r.width() : r.height();
        for (int i = 0; i < longueur; i += 256) {
            const int n = std::min(256, longueur - i);
            tuiles << Tuile{d.horizontal ? QRect(r.left() + i, r.top(), n, r.height()) : QRect(r.left(), r.top() + i, r.width(), n), {}};
        }
    }
    auto dessinerTuile = [&](Tuile &tu) {
        QImage im(tu.r.size(), QImage::Format_RGBA8888_Premultiplied);
        im.fill(Qt::transparent);
        QPainter p(&im);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(-tu.r.topLeft());
        bool rien = true;
        if (t.fond && !d.horizontal) {
            QPainterPath forme;
            forme.addRoundedRect(cadre, 14 * k, 14 * k);
            p.fillPath(forme, t.couleurFond);
            rien = false;
        }
        QVector<const Trace *> ici;
        for (const Trace &x : std::as_const(traces))
            if (x.cadre.intersects(QRectF(tu.r)))
                ici << &x;
        if (t.ombre)
            for (int i = 3; i >= 1; --i)
                for (const Trace *x : std::as_const(ici))
                    p.fillPath(x->chemin.translated(ombre * i / 2.0, ombre * i / 2.0), QColor(0, 0, 0, 55));
        if (t.contour && t.epaisseurContour > 0)
            for (const Trace *x : std::as_const(ici))
                p.strokePath(x->chemin, QPen(t.couleurContour, t.epaisseurContour * k * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (const Trace *x : std::as_const(ici))
            p.fillPath(x->chemin, t.couleur);
        p.end();
        if (rien && ici.isEmpty())
            return; // tuile vide
        QByteArray brut;
        brut.reserve(qsizetype(im.width()) * im.height() * 4);
        for (int y = 0; y < im.height(); ++y)
            brut.append(reinterpret_cast<const char *>(im.constScanLine(y)), im.width() * 4);
        tu.z = qCompress(brut, 1).mid(4); // sans la taille ajoutée par Qt : zlib tout simple
    };
    {
        std::atomic<int> suivante{0};
        auto travail = [&] {
            for (int i; (i = suivante++) < tuiles.size();)
                dessinerTuile(tuiles[i]);
        };
        tuiles.detach();
        const int n = std::min<int>(int(std::clamp(std::thread::hardware_concurrency(), 1u, 8u)), int(tuiles.size()));
        std::vector<std::thread> fils;
        for (int i = 1; i < n; ++i)
            fils.emplace_back(travail);
        travail();
        for (auto &f : fils)
            f.join();
    }
    // « PXDEFI01 », nombre, puis x, y, l, h, début, taille de chaque tuile, puis les tuiles
    QByteArray o("PXDEFI01", 8);
    auto ajouter = [&o](auto v) { o.append(reinterpret_cast<const char *>(&v), sizeof v); };
    quint32 nombre = 0;
    for (const Tuile &x : std::as_const(tuiles))
        nombre += !x.z.isEmpty();
    ajouter(nombre);
    quint64 debut = 12 + quint64(nombre) * 28;
    for (const Tuile &x : std::as_const(tuiles)) {
        if (x.z.isEmpty())
            continue;
        ajouter(qint32(x.r.x()));
        ajouter(qint32(x.r.y()));
        ajouter(qint32(x.r.width()));
        ajouter(qint32(x.r.height()));
        ajouter(debut);
        ajouter(quint32(x.z.size()));
        debut += quint64(x.z.size());
    }
    QDir().mkpath(dossierCache());
    QFile f(d.fichier + QStringLiteral(".tmp"));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(o);
        for (const Tuile &x : std::as_const(tuiles))
            f.write(x.z);
        f.close();
        QFile::rename(f.fileName(), d.fichier);
    }
    return d;
}

QVector<Morceau> preparer(const Titre &t, QSize taille, double ips, int duree, int debutMontage)
{
    QVector<Morceau> m;
    QVector<ADessiner> reste;
    duree = std::max(1, duree);
    if (t.estClip() || t.estModele()) {
        // entrée, image fixe, sortie ; les images qui manquent sont dessinées sur plusieurs cœurs
        QVector<Etat> etats;
        const double entree = dureeEntree(t);
        for (int i = 0; i < duree;) {
            Etat e = etatClip(t, i + 0.5, duree, ips);
            const bool fixe = e.clip >= entree && e.clipSortie < 0;
            if (fixe)
                e.clip = entree;
            e.clipSortie = std::max(-1.0, fixe ? -1.0 : e.clipSortie);
            if (e.clipSortie >= 0)
                e.clip = entree;
            int j = i + 1;
            e.phase = phaseClip(t, i, duree, ips);
            e.horloge = modeles::horloge(t, debutMontage + i, i, ips);
            while (fixe && j < duree && etatClip(t, j + 0.5, duree, ips).clipSortie < 0 && phaseClip(t, j, duree, ips) == e.phase
                   && modeles::horloge(t, debutMontage + j, j, ips) == e.horloge)
                ++j;
            etats << e;
            m << Morceau{QString(), j - i};
            i = j;
        }
        for (int i = 0; i < etats.size(); ++i) {
            const Etat &e = etats.at(i);
            m[i].fichier = fichierImage(t, taille, (t.estModele() ? "m2 " : styleNous(t) ? "c3 " : "c2 ") + QByteArray::number(e.clip, 'f', 3) + ' '
                                                       + QByteArray::number(e.clipSortie, 'f', 3)
                                                       + (t.effetTexte.isEmpty() && !styleNous(t) ? QByteArray() : " r" + QByteArray::number(e.phase, 'f', 5))
                                                       + (e.horloge.isEmpty() ? QByteArray() : " h" + e.horloge.toUtf8()),
                                        e, reste);
        }
        dessinerTout(t, taille, reste);
        return m;
    }
    const bool bandeau = t.modele == QLatin1String("bandeau");
    const auto [nEntree, nSortie] = imagesEntreeSortie(t, ips, duree);
    // effet sur le texte : où il en est à l'image « i »
    auto phase = [&, ne = nEntree](int i) { return t.karaoke ? 0 : texteanime::phase(t.effetTexte, i, ne, ips); };
    auto suffixe = [&](const Etat &e) {
        return t.effetTexte.isEmpty() ? QByteArray() : " r" + QByteArray::number(e.phase, 'f', 4) + ' ' + QByteArray::number(e.force, 'f', 4);
    };
    for (int i = 0; i < nEntree; ++i) {
        const double a = double(i + 1) / (nEntree + 1);
        Etat e = etatAnimation(t.entree, a, taille, bandeau);
        e.phase = phase(i);
        m << Morceau{fichierImage(t, taille, "e" + t.entree.toUtf8() + QByteArray::number(a, 'f', 5) + suffixe(e), e, reste), 1};
    }
    int milieu = duree - nEntree - nSortie;
    if (t.modele == QLatin1String("machine")) {
        // une image par nombre de lettres visibles, chacune montrée le temps de taper une lettre
        const int n = nombreLettres(t);
        const double imagesParLettre = ips * 10.0 / std::max(1, t.vitesse);
        double avance = 0;
        int utilise = 0;
        for (int c = 0; c < n && utilise < milieu - 1; ++c) {
            avance += imagesParLettre;
            const int d = std::max(1, int(std::lround(avance)) - utilise);
            const int dd = std::min(d, milieu - 1 - utilise);
            Etat e;
            e.caracteres = c;
            m << Morceau{fichierImage(t, taille, "m" + QByteArray::number(c), e, reste), dd};
            utilise += dd;
        }
        milieu -= utilise;
    }
    if (t.karaoke && milieu > 0) {
        // karaoké : une image par étape (quart de mot), montrée tant que l'étape ne change pas
        const int premier = duree - nSortie - milieu;
        int i = premier;
        while (i < premier + milieu) {
            const double c = motsChantes(t, i, duree);
            int j = i + 1;
            while (j < premier + milieu && motsChantes(t, j, duree) == c)
                ++j;
            Etat e;
            e.chantes = c;
            m << Morceau{fichierImage(t, taille, "k" + QByteArray::number(c, 'f', 2), e, reste), j - i};
            i = j;
        }
        milieu = 0;
    }
    for (int i = duree - nSortie - milieu; milieu > 0;) { // une seule image si rien ne bouge
        Etat e;
        e.phase = phase(i);
        int n = 1;
        while (n < milieu && phase(i + n) == e.phase)
            ++n;
        m << Morceau{fichierImage(t, taille, "fixe" + suffixe(e), e, reste), n};
        i += n;
        milieu -= n;
    }
    for (int i = 0; i < nSortie; ++i) {
        const double a = 1.0 - double(i + 1) / (nSortie + 1);
        Etat e = etatAnimation(t.sortie, a, taille, bandeau);
        e.phase = phase(duree - nSortie + i);
        e.force = a;
        if (t.karaoke)
            e.chantes = 1e9; // tout est dit
        m << Morceau{fichierImage(t, taille, "s" + t.sortie.toUtf8() + QByteArray::number(a, 'f', 5)
                                                 + (t.karaoke ? "k" : "") + suffixe(e), e, reste), 1};
    }
    dessinerTout(t, taille, reste);
    return m;
}

void reglagesVisualiseur(const Titre &t, visu::Reglages &r)
{
    const QVector<Modele> styles = stylesVisualiseur();
    r.style = visu::Barres;
    for (int i = 0; i < styles.size(); ++i)
        if (styles[i].cle == t.style)
            r.style = i;
    const QColor c1 = t.couleur.toRgb(), c2 = t.couleur2.toRgb();
    r.c1[0] = uint8_t(c1.red());
    r.c1[1] = uint8_t(c1.green());
    r.c1[2] = uint8_t(c1.blue());
    r.c2[0] = uint8_t(c2.red());
    r.c2[1] = uint8_t(c2.green());
    r.c2[2] = uint8_t(c2.blue());
    r.barres = t.barres;
    r.gain = float(t.gain / 100.0);
    visu::zone(t.position, t.largeurZone, t.hauteurZone, r);
}

QImage apercu(const Titre &t, QSize taille, double ips, int duree, int image)
{
    if (t.estVisualiseur()) { // musique d'exemple
        QImage im(taille, QImage::Format_RGBA8888);
        im.fill(Qt::transparent);
        visu::Reglages r;
        reglagesVisualiseur(t, r);
        float bandes[visu::BANDES];
        visu::exemple(image / std::max(1.0, ips), bandes);
        visu::dessiner(im.bits(), im.width(), im.height(), r, bandes);
        return im;
    }
    if (t.estClip() || t.estModele())
    {
        Etat e = etatClip(t, image + 0.5, duree, ips);
        e.phase = phaseClip(t, image, duree, ips);
        e.horloge = modeles::horloge(t, image, image, ips);
        return dessiner(t, taille, e);
    }
    if (t.modele == QLatin1String("generique") || defilant(t)) {
        Etat e;
        const double avance = image * std::max(1, t.vitesse) * (taille.height() / 1080.0) / ips;
        e.haut = taille.height() - avance;
        e.gauche = taille.width() - avance;
        return dessiner(t, taille, e);
    }
    Etat e;
    if (t.modele == QLatin1String("machine"))
        e.caracteres = int(image * std::max(1, t.vitesse) / (ips * 10.0));
    const auto [nEntree, nSortie] = imagesEntreeSortie(t, ips, duree);
    if (image < nEntree) {
        e = etatAnimation(t.entree, double(image + 1) / (nEntree + 1), taille, t.modele == QLatin1String("bandeau"));
    } else if (image >= duree - nSortie) {
        const double a = double(duree - image) / (nSortie + 1);
        e = etatAnimation(t.sortie, a, taille, t.modele == QLatin1String("bandeau"));
        e.force = a;
    }
    if (!t.karaoke)
        e.phase = texteanime::phase(t.effetTexte, image, nEntree, ips);
    if (t.karaoke)
        e.chantes = motsChantes(t, image, duree);
    return dessiner(t, taille, e);
}

Titre decale(const Titre &t, int decalage)
{
    if (decalage == 0 || t.mots.isEmpty())
        return t;
    Titre d = t;
    for (QPoint &p : d.mots)
        p -= QPoint(decalage, decalage);
    return d;
}

// ---------------------------------------------------------------------------------------------------------------

bool ecrireQoi(const QImage &source, const QString &chemin)
{
    // format QOI : en-tête, puis chaque pixel codé par rapport au précédent (répétition, index, petite différence)
    const QImage image = source.convertToFormat(QImage::Format_RGBA8888);
    const int l = image.width(), h = image.height();
    QByteArray o;
    o.reserve(14 + l * h + 8);
    auto u32 = [&o](quint32 v) {
        o.append(char(v >> 24));
        o.append(char(v >> 16));
        o.append(char(v >> 8));
        o.append(char(v));
    };
    o.append("qoif", 4);
    u32(quint32(l));
    u32(quint32(h));
    o.append(char(4)); // RGBA
    o.append(char(0)); // sRGB
    struct Px {
        quint8 r = 0, g = 0, b = 0, a = 255;
        bool operator==(const Px &x) const { return r == x.r && g == x.g && b == x.b && a == x.a; }
    };
    Px index[64];
    Px prec;
    int suite = 0;
    for (int y = 0; y < h; ++y) {
        const uchar *ligne = image.constScanLine(y);
        for (int x = 0; x < l; ++x) {
            const Px px{ligne[4 * x], ligne[4 * x + 1], ligne[4 * x + 2], ligne[4 * x + 3]};
            const bool dernier = (y == h - 1 && x == l - 1);
            if (px == prec) {
                ++suite;
                if (suite == 62 || dernier) {
                    o.append(char(0xC0 | (suite - 1)));
                    suite = 0;
                }
                continue;
            }
            if (suite > 0) {
                o.append(char(0xC0 | (suite - 1)));
                suite = 0;
            }
            const int pos = (px.r * 3 + px.g * 5 + px.b * 7 + px.a * 11) % 64;
            if (index[pos] == px) {
                o.append(char(pos));
            } else {
                index[pos] = px;
                if (px.a == prec.a) {
                    const int dr = int(px.r) - prec.r, dg = int(px.g) - prec.g, db = int(px.b) - prec.b;
                    const int8_t vr = int8_t(dr), vg = int8_t(dg), vb = int8_t(db);
                    const int vgr = vr - vg, vgb = vb - vg;
                    if (vr > -3 && vr < 2 && vg > -3 && vg < 2 && vb > -3 && vb < 2) {
                        o.append(char(0x40 | ((vr + 2) << 4) | ((vg + 2) << 2) | (vb + 2)));
                    } else if (vgr > -9 && vgr < 8 && vg > -33 && vg < 32 && vgb > -9 && vgb < 8) {
                        o.append(char(0x80 | (vg + 32)));
                        o.append(char(((vgr + 8) << 4) | (vgb + 8)));
                    } else {
                        o.append(char(0xFE));
                        o.append(char(px.r));
                        o.append(char(px.g));
                        o.append(char(px.b));
                    }
                } else {
                    o.append(char(0xFF));
                    o.append(char(px.r));
                    o.append(char(px.g));
                    o.append(char(px.b));
                    o.append(char(px.a));
                }
            }
            prec = px;
        }
    }
    o.append(QByteArray(7, '\0'));
    o.append(char(1));
    QFile f(chemin + QStringLiteral(".tmp"));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(o);
    f.close();
    QFile::remove(chemin);
    return QFile::rename(chemin + QStringLiteral(".tmp"), chemin);
}

} // namespace titres
