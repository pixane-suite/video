// Essai automatique des opérations de montage du moteur (sans fenêtre).
// Usage : essai_montage.exe <vidéo de 150 images à 25 i/s>
// Vérifie aussi les titres, les fondus et les transitions sur des images rendues par MLT.
// Renvoie 0 si tout est juste ; affiche chaque vérification.

#include "../src/moteur.h"
#include "../src/transitions.h"

#include <Mlt.h>

#include <QDir>
#include <QGuiApplication>

#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {
int g_erreurs = 0;

void verifier(bool ok, const char *quoi)
{
    std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", quoi);
    if (!ok)
        ++g_erreurs;
}

// Rend une image du montage (comme l'exportation : montage enregistré puis relu par MLT).
QImage rendre(Moteur &m, int position)
{
    const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-montage.mlt"));
    if (!m.enregistrerMontage(fichier))
        return {};
    Mlt::Profile profil;
    Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
    if (!p.is_valid())
        return {};
    p.seek(position);
    std::unique_ptr<Mlt::Frame> f(p.get_frame());
    mlt_image_format format = mlt_image_rgba;
    int l = profil.width(), h = profil.height();
    const uint8_t *o = f->get_image(format, l, h);
    if (!o || format != mlt_image_rgba)
        return {};
    return QImage(o, l, h, l * 4, QImage::Format_RGBA8888).copy();
}

QRect zoneDe(const QImage &i, QRectF zone)
{
    return QRect(int(zone.x() * i.width()), int(zone.y() * i.height()), std::max(1, int(zone.width() * i.width())),
                 std::max(1, int(zone.height() * i.height())));
}

// Luminosité moyenne (0 à 255) d'une zone de l'image (en proportions) ; -1 si pas d'image.
double lumiere(const QImage &i, QRectF zone = QRectF(0, 0, 1, 1))
{
    if (i.isNull())
        return -1;
    const QRect r = zoneDe(i, zone);
    double s = 0;
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); y += 4)
        for (int x = r.left(); x <= r.right(); x += 4) {
            const QColor c = i.pixelColor(x, y);
            s += 0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue();
            ++n;
        }
    return n ? s / n : -1;
}

// Part des points nettement rouges dans une zone.
double partRouge(const QImage &i, QRectF zone)
{
    if (i.isNull())
        return -1;
    const QRect r = zoneDe(i, zone);
    int rouges = 0, n = 0;
    for (int y = r.top(); y <= r.bottom(); y += 2)
        for (int x = r.left(); x <= r.right(); x += 2) {
            const QColor c = i.pixelColor(x, y);
            rouges += (c.red() > 170 && c.green() < 90 && c.blue() < 90);
            ++n;
        }
    return n ? double(rouges) / n : -1;
}

QString resume(const Moteur &m)
{
    QString s;
    for (const ClipPose &c : m.clipsV1())
        s += QStringLiteral("[%1:%2-%3 in%4] ").arg(c.id).arg(c.debut).arg(c.fin()).arg(c.entree);
    return s.trimmed();
}
} // namespace

int main(int argc, char *argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // afficher tout de suite (utile si le programme s'arrête)
    // pas de module « offscreen » : il n'a pas les polices de Windows (lettres en carrés)
    QGuiApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 2) {
        std::printf("usage : essai_montage <video>\n");
        return 2;
    }
    verifier(Moteur::demarrer(), "démarrer MLT");
    const QString video = QString::fromLocal8Bit(argv[1]);
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        verifier(a && b, "poser deux clips");
        verifier(m.duree() == 300, "durée = 300 images");
        std::printf("        %s\n", qPrintable(resume(m)));

        verifier(m.couperA(50), "couper à l'image 50");
        verifier(m.clipsV1().size() == 3 && m.clipsV1()[1].debut == 50 && m.clipsV1()[1].entree == 50,
                 "le second morceau commence à 50, entrée 50");
        verifier(!m.couperA(50), "recouper au même endroit ne fait rien");

        verifier(m.supprimer(a, false), "supprimer le premier morceau (laisser l'espace)");
        verifier(m.clipsV1().first().debut == 50 && m.duree() == 300, "un espace de 50 images reste au début");

        verifier(m.annuler(), "annuler la suppression");
        verifier(m.clipsV1().size() == 3 && m.clipsV1().first().id == a, "le morceau est revenu");
        verifier(m.retablir(), "rétablir");
        verifier(m.clipsV1().size() == 2, "il est de nouveau supprimé");
        verifier(m.annuler(), "annuler encore");

        // déplacer le clip b (150..300) sur 100 : écrase 100..150 du morceau du milieu (50..150)
        verifier(m.deplacer(b, 100), "déplacer le 2e clip à 100");
        const auto c = m.clipsV1();
        std::printf("        %s\n", qPrintable(resume(m)));
        verifier(c.size() == 3 && c[1].debut == 50 && c[1].fin() == 100 && c[2].id == b && c[2].debut == 100,
                 "le morceau écrasé est raccourci à 50..100");
        verifier(m.duree() == 250, "durée = 250 images");

        // rogner le bord droit de b plus loin que la fin du fichier : limité
        verifier(m.rognageAutorise(b, false, 400) == 250, "rognage droit limité à la fin du fichier");
        verifier(m.rogner(b, false, 200), "rogner la fin du 2e clip à 200");
        verifier(m.duree() == 200, "durée = 200 images");
        // rogner le bord gauche de b vers la gauche : bloqué par le clip voisin (qui finit à 100)
        verifier(m.rognageAutorise(b, true, 20) == 100, "rognage gauche bloqué par le voisin");
        verifier(m.rogner(b, true, 120), "rogner le début du 2e clip à 120");
        const auto d = m.clipsV1();
        verifier(d.last().debut == 120 && d.last().entree == 20 && d.last().fin() == 200,
                 "début 120, entrée 20, fin 200");

        verifier(m.supprimer(d[1].id, true), "supprimer et refermer le morceau du milieu");
        const auto e = m.clipsV1();
        std::printf("        %s\n", qPrintable(resume(m)));
        verifier(e.size() == 2 && e.last().debut == 70, "le clip suivant a reculé de 50 images");

        int n = 0;
        while (m.annuler())
            ++n;
        verifier(m.clipsV1().isEmpty() && n == 7, "tout annuler revient au montage vide (7 étapes)");
        m.pause();
    }

    // --- fondus, transitions et titres (images rendues)
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const double ref = lumiere(rendre(m, 5));
        std::printf("        luminosité de la vidéo à l'image 5 : %.1f\n", ref);
        verifier(ref > 30, "la vidéo d'essai se rend (et n'est pas noire)");

        Fondu f;
        f.duree = 25;
        verifier(m.reglerFondu(a, true, f), "fondu d'ouverture depuis le noir (1 s)");
        const double l0 = lumiere(rendre(m, 0)), l12 = lumiere(rendre(m, 12)), l30 = lumiere(rendre(m, 30));
        std::printf("        image 0 : %.1f, image 12 : %.1f, image 30 : %.1f\n", l0, l12, l30);
        verifier(l0 >= 0 && l0 < 3, "image 0 noire");
        verifier(l12 > 5 && l12 < l30, "image 12 à moitié");
        verifier(l30 > 30, "image 30 normale");
        f.genre = QStringLiteral("blanc");
        verifier(m.reglerFondu(a, false, f), "fondu de fermeture vers le blanc");
        const double lFin = lumiere(rendre(m, 149));
        std::printf("        dernière image : %.1f\n", lFin);
        verifier(lFin > 240, "dernière image blanche");

        // transition : couper au milieu, puis passage par le blanc
        verifier(m.couperA(75), "couper à 75");
        const auto c = m.clipsV1();
        verifier(c.size() == 2 && c[0].fermeture.duree == 0 && c[1].fermeture.duree == 25,
                 "le fondu de fermeture suit le morceau de droite");
        const int t = m.ajouterTransition(c[0].id, c[1].id, QStringLiteral("blanc"), 25);
        verifier(t != 0, "ajouter une transition « passage par le blanc »");
        const TransitionPose *tp = m.transition(t);
        verifier(tp && tp->dureeEffective == 25 && tp->debut == 63, "transition de 25 images, de 63 à 88");
        verifier(m.duree() == 150, "la durée du montage ne change pas (150)");
        const double lMilieu = lumiere(rendre(m, 63 + 12));
        std::printf("        milieu de la transition : %.1f\n", lMilieu);
        verifier(lMilieu > 235, "milieu de la transition blanc");
        const double lAvant = lumiere(rendre(m, 40));
        verifier(lAvant > 0 && lAvant < 235, "avant la transition : image normale");

        // toutes les transitions se construisent et se rendent
        int rendues = 0;
        for (const auto &g : transitions::genres()) {
            m.modifierTransition(t, g.cle, 25);
            const QImage i = rendre(m, 70);
            if (!i.isNull() && lumiere(i) >= 0)
                ++rendues;
            else
                std::printf("        transition %s : pas d'image\n", qPrintable(g.cle));
        }
        verifier(rendues == transitions::genres().size(),
                 qPrintable(QStringLiteral("les %1 transitions se rendent").arg(transitions::genres().size())));

        // fondu enchaîné de 2 s : la coupe tombe au milieu
        m.modifierTransition(t, QStringLiteral("fondu"), 50);
        verifier(m.transition(t)->debut == 50 && m.transition(t)->dureeEffective == 50, "fondu enchaîné de 2 s");

        // titre sur V2 : texte sur un fond rouge au centre
        Titre ti = titres::parDefaut(QStringLiteral("centre"));
        ti.texte = QStringLiteral("ESSAI");
        ti.fond = true;
        ti.couleurFond = QColor(220, 20, 20);
        ti.entree = ti.sortie = QStringLiteral("aucune");
        const int idT = m.ajouterTitre(ti, 20);
        verifier(idT != 0 && m.clip(idT).piste == 1, "titre posé sur V2");
        const QRectF centre(0.3, 0.42, 0.4, 0.16);
        const double rouge = partRouge(rendre(m, 40), centre);
        std::printf("        part de rouge au centre avec le titre : %.2f\n", rouge);
        verifier(rouge > 0.2, "le titre est visible au-dessus de la vidéo");
        verifier(partRouge(rendre(m, 10), centre) < 0.05, "avant le titre : pas de rouge");

        ti.entree = QStringLiteral("fondu");
        verifier(m.modifierTitre(idT, ti), "modifier le titre (entrée en fondu)");
        const double rougeDebut = partRouge(rendre(m, 20), centre);
        std::printf("        part de rouge à la première image du titre : %.2f\n", rougeDebut);
        verifier(rougeDebut < rouge, "le titre apparaît en fondu");

        // générique qui défile (suite d'images)
        Titre g = titres::parDefaut(QStringLiteral("generique"));
        g.texte = QStringLiteral("Ligne 1\nLigne 2\nLigne 3");
        const int idG = m.ajouterTitre(g, 100);
        verifier(idG != 0, "générique ajouté");
        const QImage gi = rendre(m, m.clip(idG).debut + 10);
        verifier(!gi.isNull(), "générique rendu");

        // Annuler revient en arrière sur tout
        int n = 0;
        while (m.annuler())
            ++n;
        verifier(m.clips().isEmpty(), qPrintable(QStringLiteral("tout annuler (%1 étapes)").arg(n)));
        m.pause();
    }
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    std::fflush(stdout);
    // sortie immédiate : le module d'affichage de Qt plante parfois en se fermant après MLT (essai seulement)
    std::_Exit(g_erreurs ? 1 : 0);
}
