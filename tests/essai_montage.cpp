// Essai automatique des opérations de montage du moteur (sans fenêtre).
// Usage : essai_montage.exe <vidéo de 150 images à 25 i/s>
// Renvoie 0 si tout est juste ; affiche chaque vérification.

#include "../src/moteur.h"

#include <QCoreApplication>

#include <clocale>
#include <cstdio>

namespace {
int g_erreurs = 0;

void verifier(bool ok, const char *quoi)
{
    std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", quoi);
    if (!ok)
        ++g_erreurs;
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
    QCoreApplication app(argc, argv);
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
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
