// Essai automatique de l'exportation : un petit montage est exporté avec chaque préréglage, puis un montage court
// avec chaque format, codec et calcul (NVIDIA, Intel, processeur) ; chaque fichier produit est relu.
// Usage : essai_export.exe <vidéo de 150 images à 25 i/s> <dossier de sortie>
// Renvoie 0 si tout est juste.

#include "../src/exportation.h"
#include "../src/moteur.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonObject>
#include <QProcess>
#include <QSettings>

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
    // réglages à part (préréglages à soi), jamais ceux de la vraie installation ; effacés à la fin
    QCoreApplication::setOrganizationName(QStringLiteral("Pixane"));
    QCoreApplication::setApplicationName(QStringLiteral("Pixane Video essai export"));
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

        // un export : enregistre le montage, adapte la taille, lance pixane-export, relit le résultat
        auto essayer = [&](Moteur &mo, const QString &nom, const exportation::Reglages &r, int total) {
            const QString montage = dossier.filePath(nom + ".mlt");
            const bool suite = exportation::suiteImages(r);
            const QString sortie = suite ? QDir(dossier.filePath(nom)).filePath(QStringLiteral("img_%05d.png"))
                                         : dossier.filePath(nom + "." + exportation::extension(r));
            if (suite) {
                QDir(dossier.filePath(nom)).removeRecursively();
                QDir().mkpath(dossier.filePath(nom));
            }
            QFile::remove(sortie);
            exportation::Reglages rr = r;
            if (rr.cote == 0 && !rr.video.isEmpty())
                rr.cote = 720; // plus rapide
            const QSize taille = exportation::tailleExport(mo.tailleImage(), mo.rapportAffichage(), rr);
            bool ok = mo.enregistrerMontage(montage) && exportation::adapterTaille(montage, taille);
            QElapsedTimer chrono;
            chrono.start();
            QString journal;
            const int code = ok ? exporter(montage, sortie, exportation::proprietes(rr, taille, mo.ips()), journal) : -2;
            bool juste = false;
            QString infos;
            if (suite) {
                const int n = int(QDir(dossier.filePath(nom)).entryList({"*.png"}, QDir::Files).size());
                const InfosMedia i = mo.analyser(QDir(dossier.filePath(nom)).filePath("img_00001.png"));
                juste = code == 0 && std::abs(n - total) <= 1 && i.largeur == taille.width() && i.hauteur == taille.height();
                infos = QStringLiteral("%1 images PNG de %2 × %3").arg(n).arg(i.largeur).arg(i.hauteur);
            } else {
                const InfosMedia i = mo.analyser(sortie);
                const double secondes = i.ips > 0 ? i.duree / i.ips : i.duree / mo.ips();
                const bool video = !rr.video.isEmpty();
                const bool son = !rr.son.isEmpty();
                juste = code == 0 && i.valide && std::abs(secondes - total / mo.ips()) <= 0.12
                        && (!video || (i.largeur == taille.width() && i.hauteur == taille.height()))
                        && video == !i.codecVideo.isEmpty() && son == !i.codecAudio.isEmpty();
                infos = QStringLiteral("%1 s, %2 × %3, %4 / %5, %6 Ko")
                            .arg(secondes, 0, 'f', 2)
                            .arg(i.largeur)
                            .arg(i.hauteur)
                            .arg(i.codecVideo.isEmpty() ? "-" : i.codecVideo, i.codecAudio.isEmpty() ? "-" : i.codecAudio)
                            .arg(QFileInfo(sortie).size() / 1024);
            }
            verifier(juste, QStringLiteral("%1 [%2] : code %3, %4, %5 s")
                                .arg(nom, exportation::resume(rr))
                                .arg(code)
                                .arg(infos)
                                .arg(chrono.elapsed() / 1000.0, 0, 'f', 1));
            if (!juste && !journal.isEmpty())
                std::printf("        %s\n", qPrintable(journal.trimmed().replace('\n', "\n        ")));
            QFile::remove(montage);
        };

        // 1) chaque préréglage fourni, sur le montage complet
        for (const auto &p : exportation::prereglages())
            essayer(m, p.cle, p.r, attendu);

        // 2) toutes les combinaisons format / codec vidéo / codec son / calcul, sur un montage court (2 s)
        Moteur court;
        const int c1 = court.ajouterALaFin(video);
        court.rogner(c1, false, 50);
        for (const auto &f : exportation::formats()) {
            exportation::Reglages r;
            r.format = f.cle;
            r.qualite = 60;
            r.cote = 480;
            for (const QString &v : f.videos.isEmpty() ? QStringList{QString()} : f.videos) {
                QStringList materiels{"auto"};
                if (v == "h264")
                    materiels = {"nvidia", "intel", "processeur"};
                else if (v == "h265")
                    materiels = {"nvidia", "intel"};
                for (const QString &mat : materiels) {
                    r.video = v;
                    r.materiel = mat;
                    r.son = f.sons.value(0);
                    if ((mat == "nvidia" && !exportation::nvencDisponible())
                        || (mat == "intel" && !exportation::qsvDisponible()))
                        continue;
                    essayer(court, QStringLiteral("c-%1-%2-%3").arg(f.cle, v.isEmpty() ? "son" : v, mat), r, 50);
                }
            }
            r.video = f.videos.value(0);
            r.materiel = "auto";
            for (const QString &s : f.sons.mid(1)) {
                r.son = s;
                essayer(court, QStringLiteral("c-%1-son-%2").arg(f.cle, s), r, 50);
            }
        }
        {
            // débit fixe, ProRes 4444, mono 44,1 kHz, sans son, taille personnalisée
            exportation::Reglages r;
            r.debit = 4;
            r.materiel = "processeur";
            essayer(court, "c-debit-openh264", r, 50);
            r.materiel = "auto";
            essayer(court, "c-debit-auto", r, 50);
            r = exportation::Reglages();
            r.format = "mov";
            r.video = "prores";
            r.variante = 4;
            r.son = "pcm16";
            r.canaux = 1;
            r.frequence = 44100;
            essayer(court, "c-prores4444-mono", r, 50);
            r = exportation::Reglages();
            r.son.clear();
            r.cote = -3;
            r.perso = QSize(640, 640);
            essayer(court, "c-sans-son-640", r, 50);
        }
        {
            // préréglage à soi : enregistré, relu, supprimé
            exportation::Reglages r;
            r.format = "mkv";
            r.video = "vp9";
            r.son = "opus";
            exportation::enregistrerPrereglage(QStringLiteral("Essai Pixane"), r);
            const auto p = exportation::prereglage(QStringLiteral("perso:Essai Pixane"));
            verifier(p.perso && p.r.video == "vp9" && p.r.son == "opus", "préréglage à soi enregistré et relu");
            exportation::supprimerPrereglage(QStringLiteral("Essai Pixane"));
            verifier(exportation::mesPrereglages().isEmpty(), "préréglage à soi supprimé");
            // codec impossible dans un format : corrigé
            QJsonObject o = r.json();
            o["format"] = "webm";
            o["video"] = "h264";
            o["son"] = "aac";
            const auto c = exportation::Reglages::depuis(o);
            verifier(c.video == "vp9" && c.son == "opus", "WebM avec H.264 / AAC : remplacés par VP9 / Opus");
        }
        court.pause();
        m.pause();
    }
    QSettings().clear();
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
