// Essai de la recherche des textes dans tout un clip, de l'avant / après, de « Plus tard » et de la durée d'exportation
// estimée : essai_effacements <vidéo de 16 s, deux textes : 2 à 5 s en bas à gauche, 8 à 12 s en haut à droite> <dossier>
// Réglages et dossier de travail à part. Images des fenêtres dans <dossier>.
#include "../src/avant_apres.h"
#include "../src/dialogue_texte.h"
#include "../src/dossiers.h"
#include "../src/exportation.h"
#include "../src/modeles_ia.h"
#include "../src/recherche_textes.h"
#include "../src/veille.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QListWidget>
#include <QSettings>
#include <QTimer>

#include <cmath>
#include <cstdio>

namespace {
int g_erreurs = 0;
void verifier(bool ok, const QString &quoi)
{
    std::printf("%s %s\n", ok ? "OK    " : "ERREUR", qPrintable(quoi));
    if (!ok)
        ++g_erreurs;
}
double ecart(const QImage &a, const QImage &b, QRectF z) // écart moyen dans une zone (fractions)
{
    const QImage x = a.convertToFormat(QImage::Format_RGB888), y = b.convertToFormat(QImage::Format_RGB888);
    if (x.isNull() || x.size() != y.size())
        return -1;
    double s = 0;
    qint64 n = 0;
    for (int j = int(z.top() * x.height()); j < int(z.bottom() * x.height()); ++j)
        for (int i = 3 * int(z.left() * x.width()); i < 3 * int(z.right() * x.width()); ++i, ++n)
            s += std::abs(int(x.constScanLine(j)[i]) - int(y.constScanLine(j)[i]));
    return n ? s / n : -1;
}
} // namespace

int main(int argc, char *argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("Pixane");
    QCoreApplication::setApplicationName("Pixane Video essais effacements"); // réglages à part
    if (argc < 3) {
        std::printf("Usage : essai_effacements <video> <dossier>\n");
        return 1;
    }
    QSettings().clear();
    const QString video = QFileInfo(QString::fromLocal8Bit(argv[1])).absoluteFilePath();
    const QString sortie = QFileInfo(QString::fromLocal8Bit(argv[2])).absoluteFilePath();
    QDir().mkpath(sortie);
    QSettings().setValue("dossiers/travail", sortie + "/travail");

    // --- durée d'exportation
    {
        using namespace exportation;
        Reglages r;
        const QSize hd(1920, 1080), uhd(3840, 2160);
        verifier(secondesEstimees(r, hd, 1000) == 0, "durée : inconnue avant la première exportation");
        noterVitesse(r, hd, 1000, 20000);
        verifier(std::abs(secondesEstimees(r, hd, 3000) - 60) < 0.01, "durée : proportionnelle aux images");
        verifier(std::abs(secondesEstimees(r, QSize(1280, 720), 3000) - 60 / 2.25) < 0.01, "durée : et à la taille");
        verifier(secondesEstimees(r, uhd, 1000) == 0, "durée : la 4K est apprise à part");
        noterVitesse(r, hd, 1000, 40000);
        verifier(std::abs(secondesEstimees(r, hd, 1000) - 30) < 0.01, "durée : moyenne des dernières exportations");
        noterVitesse(r, hd, 10, 90000);
        verifier(std::abs(secondesEstimees(r, hd, 1000) - 30) < 0.01, "durée : un essai de quelques images ne compte pas");
        Reglages lent = r;
        lent.compression = 2;
        verifier(secondesEstimees(lent, hd, 1000) == 0, "durée : autre compression, apprise à part");
    }
    // --- mise en veille
    veille::empecher("a", true);
    veille::empecher("b", true);
    veille::empecher("a", false);
    verifier(veille::empechee(), "veille : empêchée tant qu'un calcul reste");
    veille::empecher("b", false);
    verifier(!veille::empechee(), "veille : permise à la fin");
    // --- lecture des lignes
    {
        const auto t = texteefface::lireTrouves("progression 5\ntexte 1.5 3.5 0.1 0.2 0.3 0.4 D:/un dossier/a b.jpg\r\ntexte 2 1 0 0 1 1 x.jpg\nfini\n");
        verifier(t.size() == 1 && t[0].image == "D:/un dossier/a b.jpg" && std::abs(t[0].zone.width() - 0.2) < 1e-6,
                 "recherche : lignes lues, temps à l'envers refusé, espaces du chemin gardés");
    }
    if (!modelesia::installe(modelesia::reperageTexte()) || !modelesia::installe(modelesia::lama())) {
        std::printf("(modèles absents : recherche et avant / après non essayés)\n");
        return g_erreurs ? 1 : 0;
    }
    // --- recherche dans tout le clip (de 1 à 15 s du fichier)
    QVector<texteefface::Couche> couches;
    for (int tour = 0; tour < 2; ++tour) { // 0 : cocher les deux ; 1 : « Montrer » le second
        DialogueTexte d(video, 1, 15, 1.2, 25, {}, {}, false, {}, -1);
        d.show();
        QTimer attente;
        int vues = 0;
        QObject::connect(&attente, &QTimer::timeout, [&] {
            auto *liste = qobject_cast<DialogueTextesTrouves *>(QApplication::activeModalWidget());
            if (!liste)
                return;
            ++vues;
            attente.stop();
            QTimer::singleShot(200, liste, [&, liste] {
                auto *l = liste->findChild<QListWidget *>();
                if (tour == 0) {
                    for (int i = 0; i < l->count(); ++i)
                        std::printf("        %s\n", qPrintable(l->item(i)->text()));
                    verifier(l->count() >= 2 && liste->coches().isEmpty(), "recherche : les textes sont dans la liste, rien n'est coché d'avance");
                    liste->cocher(0, true);
                    liste->cocher(1, true);
                    liste->grab().save(sortie + "/liste.png");
                    liste->accept();
                } else {
                    l->setCurrentRow(1);
                    emit l->itemDoubleClicked(l->item(1));
                }
            });
        });
        attente.start(50);
        QEventLoop boucle;
        QElapsedTimer chrono;
        chrono.start();
        QTimer fin;
        QObject::connect(&fin, &QTimer::timeout, [&] {
            if ((vues && !QApplication::activeModalWidget()) || chrono.elapsed() > 60000)
                boucle.quit();
        });
        fin.start(300);
        d.chercherPartout();
        boucle.exec();
        std::printf("        recherche : %lld ms\n", chrono.elapsed());
        if (tour == 0) {
            couches = d.plusieurs();
            bool ok = couches.size() == 2;
            verifier(ok, "recherche : deux effacements demandés");
            if (ok) {
                verifier(couches[0].debut > 1.1 && couches[0].debut <= 2 && couches[0].fin >= 5 && couches[0].fin < 6
                             && couches[0].zones[0].bottom() > 0.95,
                         "recherche : premier texte, ses deux lignes, de 2 à 5 s");
                verifier(couches[1].debut > 7 && couches[1].debut <= 8 && couches[1].fin >= 11.9 && couches[1].fin < 13,
                         "recherche : second texte, de 8 à 12 s");
            }
        } else {
            const auto c = d.choix();
            d.grab().save(sortie + "/montrer.png");
            verifier(d.plusieurs().isEmpty() && c.zones.size() == 1 && c.zones[0].left() > 0.5 && c.debut > 7 && c.fin < 13,
                     "recherche : « Montrer » règle le cadre, le début et la fin du texte");
        }
    }
    // --- arrêter la recherche, puis fermer la fenêtre pendant une recherche
    {
        DialogueTexte d(video, 1, 15, 1.2, 25, {}, {}, false, {}, -1);
        d.chercherPartout();
        d.chercherPartout();
        QEventLoop b;
        QTimer::singleShot(1500, &b, &QEventLoop::quit);
        b.exec();
        verifier(d.plusieurs().isEmpty(), "recherche : arrêtée sans rien demander");
        d.chercherPartout();
    }
    verifier(true, "recherche : fenêtre fermée pendant la recherche");
    // --- « Plus tard », puis avant / après
    if (couches.size() == 2) {
        couches[1].fin = couches[1].debut + 2; // calcul court
        const QVector<texteefface::Couche> une{couches[1]};
        texteefface::Travail t;
        t.source = video;
        t.zones = une[0].zones;
        t.mode = une[0].mode;
        t.fichier = texteefface::chemin(video, une, 0);
        t.t0 = une[0].debut;
        t.t1 = une[0].fin;
        t.debut = une[0].debut;
        t.fin = une[0].fin;
        QFile::remove(t.fichier);
        FileTextes f;
        f.remettre(true);
        f.demander(t);
        verifier(f.restantes() == 1 && !f.enCalcul(), "plus tard : l'effacement attend");
        verifier(FileTextes().plusTard(), "plus tard : retenu pour la prochaine ouverture");
        QEventLoop b;
        QString erreur;
        QObject::connect(&f, &FileTextes::pret, &b, &QEventLoop::quit);
        QObject::connect(&f, &FileTextes::echec, &b, [&](const QString &, const QString &e) { erreur = e; b.quit(); });
        QTimer::singleShot(300000, &b, &QEventLoop::quit);
        f.remettre(false);
        verifier(f.enCalcul(), "démarrer : le calcul part");
        b.exec();
        verifier(texteefface::pret(t.fichier, t.t0, t.t1), "démarrer : effacement calculé " + erreur);
        DialogueAvantApres d(video, 0, 15.9, 0, 25, une, {t.fichier});
        d.show();
        QEventLoop p;
        QTimer::singleShot(400, &p, &QEventLoop::quit);
        p.exec();
        d.grab().save(sortie + "/avant-apres.png");
        verifier(ecart(d.imageAvant(), d.imageApres(), une[0].zones[0]) > 4, "avant / après : ouverte là où le texte est enlevé");
        verifier(ecart(d.imageAvant(), d.imageApres(), QRectF(0, 0.5, 0.4, 0.5)) < 0.5, "avant / après : le reste est identique");
        const QImage clair = DialogueAvantApres::eclairci(d.imageAvant(), 100);
        verifier(qGray(clair.pixel(5, 5)) >= qGray(d.imageAvant().pixel(5, 5)), "avant / après : éclaircir");
    }
    QSettings().clear();
    std::printf("\n%d erreur(s)\n", g_erreurs);
    return g_erreurs ? 1 : 0;
}
