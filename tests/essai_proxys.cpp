// Essai des copies allégées (proxys) : essai_proxys <vidéo plus haute que 1080 lignes>
// Vérifie : copie faite (540 lignes, même durée), aperçu branché dessus, et montage d'exportation qui désigne
// l'original (jamais la copie). Le dossier de travail utilisé est un dossier d'essai à part.
#include "../src/moteur.h"
#include "../src/proxys.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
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
    const QString source = QDir::fromNativeSeparators(QString::fromLocal8Bit(argv[1]));
    const QString travail = QDir::tempPath() + "/pixane-essai-proxys";
    QDir(travail).removeRecursively();
    QSettings().setValue("dossiers/travail", travail);
    QSettings().setValue("proxys/mode", "grandes");

    verifier(Moteur::demarrer(), "démarrer MLT");
    {
        Moteur m;
        const InfosMedia i = m.analyser(source);
        verifier(i.valide && i.hauteur > 1080, QStringLiteral("source %1 × %2, %3 images").arg(i.largeur).arg(i.hauteur).arg(i.duree));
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
        verifier(!copie.isEmpty() && c.valide && c.hauteur == proxys::HAUTEUR && std::abs(c.duree - i.duree) <= 1,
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
    Moteur::arreter();
    QSettings().remove("");
    QDir(travail).removeRecursively();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    return g_erreurs ? 1 : 0;
}
