// Essai des copies allégées (proxys) : essai_proxys <vidéo plus haute que 1080 lignes>
// Vérifie : copie faite (540 lignes, même durée), aperçu branché dessus, et montage d'exportation qui désigne
// l'original (jamais la copie). Le dossier de travail utilisé est un dossier d'essai à part.
#include "../src/moteur.h"
#include "../src/proxys.h"
#include "../src/exportation.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QTimer>

#include <clocale>
#include <cstdio>

namespace {
int g_erreurs = 0;
void verifier(bool ok, const QString &quoi)
{
    std::printf("%s %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
    if (!ok)
        ++g_erreurs;
}
} // namespace

int main(int argc, char *argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("Pixane");
    QCoreApplication::setApplicationName("Pixane Video essais"); // réglages à part, jamais ceux du logiciel
    std::setlocale(LC_NUMERIC, "C");
    if (argc < 2) {
        std::printf("Usage : essai_proxys <video 4K>\n");
        return 1;
    }
    const QString source = QFileInfo(QString::fromLocal8Bit(argv[1])).absoluteFilePath(); // relatif : MLT ne le trouverait pas
    const QString travail = QDir::tempPath() + "/pixane-essai-proxys";
    QDir(travail).removeRecursively();
    QSettings().setValue("dossiers/travail", travail);
    QSettings().setValue("proxys/mode", "grandes");

    verifier(Moteur::demarrer(), "démarrer MLT");
    {   // exportation en attente : ses fichiers ne peuvent pas être effacés, même retirés du montage
        const QString copie = travail + "/a-exporter.mp4", montage = travail + "/a-exporter.mlt";
        QDir().mkpath(travail);
        QFile::copy(QStringLiteral("D:/dev-pixane/essais/essai_son.mp4"), copie);
        {
            Moteur m;
            const int id = m.ajouterALaFin(copie);
            m.reglerVitesse(id, 0.5, false);
            m.enregistrerMontage(montage);
            m.vider();
        }
        auto libre = [&] { return QFile::rename(copie, copie + ".x") && QFile::rename(copie + ".x", copie); };
        verifier(libre(), "avant l'exportation : fichier libre");
        {
            FileExport f;
            f.ajouter(travail + "/sortie1.mkv", montage, {"f=matroska", "vcodec=mjpeg", "pix_fmt=yuvj420p", "color_range=pc", "an=1"}, "essai");
            const QString m2 = travail + "/a-exporter2.mlt";
            QFile::copy(montage, m2);
            const int id2 = f.ajouter(travail + "/sortie2.mkv", m2, {"f=matroska", "vcodec=mjpeg"}, "essai");
            f.pauser(id2, true);
            verifier(!libre(), "exportation pas encore démarrée : fichier protégé");
            f.demarrer();
            verifier(!libre(), "exportation en cours : fichier protégé");
            QElapsedTimer t;
            t.start();
            while (t.elapsed() < 120000 && f.taches().first().etat != FileExport::Etat::Fini && f.taches().first().etat != FileExport::Etat::Erreur)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            verifier(f.taches().first().etat == FileExport::Etat::Fini, "première exportation réussie " + f.taches().first().erreur);
            verifier(!libre(), "la suivante est en pause : toujours protégé");
            f.annuler(id2);
            verifier(libre(), "exportations finies : fichier libéré");
        }
    }
    {
        Moteur m;
        const InfosMedia i = m.analyser(source);
        verifier(i.valide && i.hauteur > 1080, QStringLiteral("source %1 × %2, %3 images").arg(i.largeur).arg(i.hauteur).arg(i.duree));
        if (!i.valide)
            return 1; // fichier absent : inutile d'attendre
        verifier(proxys::utile(i), "copie utile pour une vidéo 4K");
        InfosMedia petite = i;
        petite.hauteur = 1080;
        verifier(!proxys::utile(petite), "pas de copie pour du 1080p (réglage « grandes »)");

        FileProxys file;
        QString copie;
        QEventLoop boucle;
        QObject::connect(&file, &FileProxys::prete, &boucle, [&](const QString &, const QString &c) {
            copie = c;
            boucle.quit();
        });
        QObject::connect(&file, &FileProxys::avance, &boucle, [&] {
            if (file.restantes() == 0)
                boucle.quit();
        });
        QElapsedTimer chrono;
        chrono.start();
        file.demander(i);
        QTimer::singleShot(15 * 60 * 1000, &boucle, &QEventLoop::quit);
        boucle.exec();
        const InfosMedia c = m.analyser(copie);
        // 2 images de marge : la durée annoncée par un MKV est parfois plus courte que ses images (« Crispie », 26/12/2026 :
        // 4433 annoncées, 4435 copiées, chacune à son temps, vérifié du début à la fin contre l'original)
        verifier(!copie.isEmpty() && c.valide && c.hauteur == proxys::HAUTEUR && std::abs(c.duree - i.duree) <= 2,
                 QStringLiteral("copie %1 × %2, %3 images, %4 Mo, %5, faite en %6 s")
                     .arg(c.largeur)
                     .arg(c.hauteur)
                     .arg(c.duree)
                     .arg(QFileInfo(copie).size() / 1048576)
                     .arg(c.codecVideo)
                     .arg(chrono.elapsed() / 1000));
        verifier(c.codecAudio.isEmpty(), "copie sans le son");

        // une deuxième demande ne refait pas la copie
        bool tout_de_suite = false;
        QObject::connect(&file, &FileProxys::prete, &app, [&] { tout_de_suite = true; });
        file.demander(i);
        verifier(tout_de_suite && file.restantes() == 0, "copie déjà faite : resservie tout de suite");

        // aperçu branché sur la copie, exportation sur l'original
        const int id = m.poser(source, 0, m.pisteVideo(0));
        verifier(id > 0, "vidéo posée sur V1");
        m.ajouterProxy(source, copie);
        verifier(m.nombreProxys() == 1, "copie branchée sur l'aperçu");
        m.allerA(100);
        QElapsedTimer attente;
        attente.start();
        while (attente.elapsed() < 1500)
            QCoreApplication::processEvents();
        const QString montage = travail + "/essai.mlt";
        verifier(m.enregistrerMontage(montage), "montage d'exportation écrit");
        QFile f(montage);
        verifier(f.open(QIODevice::ReadOnly), "montage relu");
        const QString xml = QString::fromUtf8(f.readAll());
        verifier(xml.contains(source.toHtmlEscaped()) && !xml.contains(copie.toHtmlEscaped()),
                 "le montage d'exportation désigne l'original, pas la copie");
        m.setProxysActifs(false);
        verifier(!m.proxysActifs(), "aperçu avec les originaux (copies désactivées)");
        m.pause();
    }
    if (argc > 2) { // titre transparent plus haut que 1080 lignes : sa copie garde la transparence (en H.264 : rectangle noir)
        const QString titre = QDir::fromNativeSeparators(QString::fromLocal8Bit(argv[2]));
        Moteur m;
        const InfosMedia i = m.analyser(titre);
        verifier(i.valide && i.hauteur > 1080 && i.transparence, QStringLiteral("titre transparent %1 × %2").arg(i.largeur).arg(i.hauteur));
        verifier(!m.analyser(source).transparence, "vidéo ordinaire : pas de transparence");
        FileProxys file;
        QString copie;
        QEventLoop boucle;
        QObject::connect(&file, &FileProxys::prete, &boucle, [&](const QString &, const QString &c) { copie = c; });
        QObject::connect(&file, &FileProxys::avance, &boucle, [&] {
            if (file.restantes() == 0)
                boucle.quit();
        });
        QElapsedTimer chrono;
        chrono.start();
        file.demander(i);
        QTimer::singleShot(120 * 1000, &boucle, &QEventLoop::quit);
        boucle.exec();
        const qint64 ms = chrono.elapsed();
        const InfosMedia c = m.analyser(copie);
        verifier(c.valide && c.hauteur == proxys::HAUTEUR && c.transparence && std::abs(c.duree - i.duree) <= 1,
                 QStringLiteral("copie transparente %1 × %2, %3 images (%4), %5 Ko, %6, faite en %7 ms")
                     .arg(c.largeur).arg(c.hauteur).arg(c.duree).arg(i.duree).arg(QFileInfo(copie).size() / 1024).arg(c.codecVideo).arg(ms));
        // aperçu calculé en petit avec les deux copies : le fond se voit toujours derrière le titre
        const QString fond = proxys::fichier(source);
        m.poser(source, 0, m.pisteVideo(0));
        const int v2 = m.ajouterPiste(true);
        auto calculer = [&](const QString &nom) {
            const QString mlt = travail + "/" + nom + ".mlt", mkv = travail + "/" + nom + ".mkv";
            m.enregistrerMontage(mlt, false);
            QFile x(mlt);
            x.open(QIODevice::ReadOnly);
            const QString xml = QString::fromUtf8(x.readAll());
            QProcess p;
            QElapsedTimer t;
            t.start();
            p.start(exportation::programme(), {mlt, mkv, "morceau_debut=60", "morceau_fin=155", "f=matroska", "vcodec=mjpeg", "qscale=3",
                                               "pix_fmt=yuvj420p", "color_range=pc", "an=1", "width=960", "height=540"});
            p.waitForFinished(120000);
            std::printf("        passage %s : %lld ms\n", qPrintable(nom), t.elapsed());
            return std::pair{xml, m.analyser(mkv, QSize(320, 180)).vignette};
        };
        m.ajouterProxy(source, fond);
        const QImage sans = calculer("sans").second;
        m.poser(titre, 0, v2);
        m.ajouterProxy(titre, copie);
        const auto [xml, avec] = calculer("avec");
        verifier(xml.contains(copie.toHtmlEscaped()) && xml.contains(fond.toHtmlEscaped()), "aperçu calculé à partir des deux copies");
        int pareils = 0, total = 0;
        for (int y = 2; y < std::min(sans.height(), avec.height()); y += 4)
            for (int x = 2; x < std::min(sans.width(), avec.width()); x += 4, ++total)
                pareils += std::abs(qGray(sans.pixel(x, y)) - qGray(avec.pixel(x, y))) < 12;
        verifier(total > 1000 && pareils > total * 0.8 && pareils < total,
                 QStringLiteral("fond visible derrière le titre (%1 % de l'image inchangée)").arg(total ? 100 * pareils / total : 0));
        avec.save(QDir::temp().filePath("pixane-titre-copie.png"));
    }
    Moteur::arreter();
    QSettings().remove("");
    QDir(travail).removeRecursively();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
