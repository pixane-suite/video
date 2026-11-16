// Essai automatique de l'exportation : un petit montage est exporté avec chaque préréglage (avec la carte NVIDIA
// et par le processeur), puis chaque fichier produit est relu (durée, taille de l'image, codecs).
// Usage : essai_export.exe <vidéo de 150 images à 25 i/s> <dossier de sortie>
// Renvoie 0 si tout est juste.

#include "../src/exportation.h"
#include "../src/moteur.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>

#include <clocale>
#include <cstdio>

namespace {
int g_erreurs = 0;

void verifier(bool ok, const QString &quoi)
{
    std::printf("%s  %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
    if (!ok)
        ++g_erreurs;
}

// Lance pixane-export comme la file d'exportation ; renvoie le code de retour.
int exporter(const QString &montage, const QString &sortie, const QStringList &proprietes, QString &journal)
{
    QProcess p;
    p.start(exportation::programme(), QStringList{montage, sortie} + proprietes);
    p.waitForFinished(600000);
    journal = QString::fromUtf8(p.readAllStandardError()).right(600);
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}
} // namespace

int main(int argc, char *argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QCoreApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 3) {
        std::printf("usage : essai_export <video> <dossier de sortie>\n");
        return 2;
    }
    verifier(Moteur::demarrer(), "démarrer MLT");
    const QString video = QString::fromLocal8Bit(argv[1]);
    const QDir dossier(QString::fromLocal8Bit(argv[2]));
    QDir().mkpath(dossier.absolutePath());
    const bool nvidia = exportation::nvencDisponible();
    std::printf("        carte NVIDIA (NVENC) : %s\n", nvidia ? "oui" : "non");
    {
        Moteur m;
        // montage : clip entier, puis un morceau de 50 images après un espace de 25 images (fond noir)
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        m.rogner(b, false, 200);
        m.deplacer(b, 175);
        {
            // effets sur le 1er clip : l'exportation (processus à part) doit connaître nos filtres et « affine »
            Effets e;
            e.luminosite = 20;
            e.gauche = 10;
            e.anime = true;
            e.zoom = 80;
            e.zoomFin = 120;
            e.rotation = 5;
            m.reglerEffets(a, e);
        }
        const int attendu = m.duree();
        verifier(a && b && attendu == 225, QStringLiteral("montage de %1 images (225 attendues)").arg(attendu));
        const QSize tailleMontage = m.tailleImage();

        for (const auto &p : exportation::prereglages()) {
            for (int variante = 0; variante < 2; ++variante) {
                const QStringList proprietes = variante == 0 ? p.nvidia : p.processeur;
                if (proprietes.isEmpty() || (variante == 0 && !nvidia && proprietes.join(' ').contains("_nvenc")))
                    continue;
                const QString nom = QStringLiteral("%1-%2").arg(p.cle, variante == 0 ? "nvidia" : "processeur");
                const QString montage = dossier.filePath(nom + ".mlt");
                const QString sortie = dossier.filePath(nom + "." + p.extension);
                QFile::remove(sortie);
                bool ok = m.enregistrerMontage(montage);
                const QSize taille = exportation::tailleExport(tailleMontage, m.rapportAffichage(),
                                                               p.vertical ? 1080 : 720, p.vertical);
                ok = ok && exportation::adapterTaille(montage, taille);
                QElapsedTimer chrono;
                chrono.start();
                QString journal;
                const int code = ok ? exporter(montage, sortie, proprietes, journal) : -2;
                const InfosMedia i = m.analyser(sortie);
                const bool juste = code == 0 && i.valide && std::abs(i.duree - attendu) <= 1
                                   && i.largeur == taille.width() && i.hauteur == taille.height();
                verifier(juste, QStringLiteral("%1 : code %2, %3 images, %4 × %5 (attendu %6 × %7), %8 / %9, "
                                               "%10 Ko, %11 s")
                                    .arg(nom)
                                    .arg(code)
                                    .arg(i.duree)
                                    .arg(i.largeur)
                                    .arg(i.hauteur)
                                    .arg(taille.width())
                                    .arg(taille.height())
                                    .arg(i.codecVideo, i.codecAudio.isEmpty() ? "-" : i.codecAudio)
                                    .arg(QFileInfo(sortie).size() / 1024)
                                    .arg(chrono.elapsed() / 1000.0, 0, 'f', 1));
                if (!juste && !journal.isEmpty())
                    std::printf("        %s\n", qPrintable(journal.trimmed().replace('\n', "\n        ")));
                QFile::remove(montage);
            }
        }
        m.pause();
    }
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
