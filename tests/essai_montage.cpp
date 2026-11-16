// Essai automatique des opérations de montage du moteur (sans fenêtre).
// Usage : essai_montage.exe <vidéo de 150 images à 25 i/s>
// Vérifie aussi les titres, les fondus et les transitions sur des images rendues par MLT.
// Renvoie 0 si tout est juste ; affiche chaque vérification.

#include "../src/moteur.h"
#include "../src/transitions.h"

#include <Mlt.h>

#include <QDir>
#include <QGuiApplication>

#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
#include <clocale>
#include <cmath>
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

// Volume moyen (0 à 1) du son du montage à une position ; -1 si pas de son.
double volume(Moteur &m, int position)
{
    const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-son.mlt"));
    if (!m.enregistrerMontage(fichier))
        return -1;
    Mlt::Profile profil;
    Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
    if (!p.is_valid())
        return -1;
    p.seek(position);
    std::unique_ptr<Mlt::Frame> f(p.get_frame());
    mlt_audio_format format = mlt_audio_f32le;
    int frequence = 48000, canaux = 2, echantillons = 1920;
    const float *s = static_cast<const float *>(f->get_audio(format, frequence, canaux, echantillons));
    if (!s || format != mlt_audio_f32le || echantillons <= 0)
        return -1;
    double somme = 0;
    for (int i = 0; i < echantillons * canaux; ++i)
        somme += std::abs(s[i]);
    return somme / (echantillons * canaux);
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
        verifier(idT != 0 && m.clip(idT).piste == m.pisteVideo(1), "titre posé sur V2");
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

    // --- pistes, son lié, transition centrée sur la jonction
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        const auto tout = m.clips();
        verifier(tout.size() == 4, "deux vidéos : 2 clips d'image + 2 clips de son");
        verifier(m.lies(a).size() == 2 && m.clip(m.lies(a).last()).estSon
                     && m.clip(m.lies(a).last()).piste == m.pisteAudio(0),
                 "le son de la 1re vidéo est sur A1, lié à l'image");

        const double son = volume(m, 50);
        std::printf("        volume du son à l'image 50 : %.4f\n", son);
        verifier(son > 0.001, "le son sort (piste A1)");
        m.reglerPiste(m.pisteAudio(0), false, true);
        verifier(volume(m, 50) >= 0 && volume(m, 50) < 0.0001, "A1 coupée : silence");
        m.annuler();

        // deux fichiers entiers : pas d'images en plus, la transition reste centrée (images répétées)
        const int t = m.ajouterTransition(a, b, QStringLiteral("fondu"), 25);
        const TransitionPose *tp = m.transition(t);
        verifier(tp && tp->dureeEffective == 25 && tp->debut == 138 && tp->figees == 25,
                 "transition centrée sur la jonction (138 à 163), 25 images répétées");
        int sons = 0;
        for (const auto &x : m.transitions())
            sons += x.son;
        verifier(m.transitions().size() == 2 && sons == 1, "le son se croise aussi (transition jumelle sur A1)");
        verifier(m.duree() == 300, "durée inchangée (300)");
        const QImage i150 = rendre(m, 150);
        verifier(!i150.isNull() && lumiere(i150) > 30, "image au milieu de la transition rendue");
        verifier(m.supprimerTransition(t) && m.transitions().isEmpty(), "retirer la transition retire aussi le son");

        // délier : l'image bouge seule
        verifier(m.delier(a) && m.lies(a).size() == 1, "délier l'image et le son");
        verifier(m.deplacer(a, 10) && m.clip(a).debut == 10 && m.clipsDe(m.pisteAudio(0)).first().debut == 0,
                 "l'image déplacée seule, le son reste");

        // poser sur V2 (le son va sur A2), puis rendre image et son
        const int sur2 = m.poser(video, 60, m.pisteVideo(1));
        verifier(sur2 && m.clip(m.lies(sur2).last()).piste == m.pisteAudio(1), "poser sur V2 : le son va sur A2");
        verifier(!rendre(m, 80).isNull() && volume(m, 80) > 0.001, "V2 et A2 rendus (image et son)");
        m.lire();
        QThread::msleep(1500);
        m.pause();
        verifier(true, "lecture avec V2 et A2 sans plantage");
        // aperçu là où V2 recouvre la transition (images figées), comme dans le logiciel
        m.annuler();
        {
            Moteur m2;
            const int x = m2.ajouterALaFin(video), y = m2.ajouterALaFin(video);
            const int tr2 = m2.ajouterTransition(x, y, QStringLiteral("fondu"), 25);
            m2.poser(video, 50, m2.pisteVideo(1));
            for (int pos : {130, 140, 145, 150, 160}) {
                m2.allerA(pos);
                QThread::msleep(300);
            }
            m2.allerA(120);
            m2.lire();
            QThread::msleep(2500);
            m2.pause();
            verifier(tr2 != 0, "aperçu de V2 sur la transition sans plantage");
        }

        // projet : enregistrer puis rouvrir dans un autre moteur
        {
            const int tp = m.ajouterTransition(m.clipsDe(m.pisteVideo(0))[0].id, m.clipsDe(m.pisteVideo(0))[1].id,
                                               QStringLiteral("cercle"), 20);
            Titre ti;
            ti.texte = QStringLiteral("Projet");
            m.ajouterTitre(ti, 30);
            verifier(m.modifie(), "montage modifié");
            const QJsonObject j = m.versJson(QDir::tempPath());
            m.marquerEnregistre();
            verifier(!m.modifie(), "montage enregistré");
            Moteur m3;
            QStringList manquants;
            verifier(m3.depuisJson(j, QDir::tempPath(), &manquants) && manquants.isEmpty(), "projet rouvert");
            bool pareil = m3.clips().size() == m.clips().size() && m3.transitions().size() == m.transitions().size()
                          && m3.pistes().size() == m.pistes().size() && m3.duree() == m.duree();
            for (const auto &c : m.clips()) {
                const ClipPose x = m3.clip(c.id);
                pareil = pareil && x.debut == c.debut && x.entree == c.entree && x.sortie == c.sortie
                         && x.piste == c.piste && x.lien == c.lien && x.estSon == c.estSon
                         && x.titre == c.titre && x.ouverture == c.ouverture;
            }
            verifier(pareil, "projet rouvert identique (clips, pistes, transitions, titres)");
            verifier(!m3.modifie() && !m3.peutAnnuler(), "projet rouvert : rien à annuler");
            const QImage i1 = rendre(m, 40), i2 = rendre(m3, 40);
            verifier(!i1.isNull() && i1 == i2, "même image rendue après réouverture");
            QJsonObject faux = j;
            QJsonArray cl = faux.value("clips").toArray();
            QJsonObject premier = cl[0].toObject();
            premier.insert("chemin", QStringLiteral("C:/nulle/part/absent.mp4"));
            premier.insert("relatif", QStringLiteral("absent.mp4"));
            cl[0] = premier;
            faux.insert("clips", cl);
            Moteur m4;
            verifier(m4.depuisJson(faux, QDir::tempPath(), &manquants) && manquants.size() == 1,
                     "fichier introuvable signalé");
            m.annuler();
            m.annuler();
            Q_UNUSED(tp);
        }

        // pistes
        const int v3 = m.ajouterPiste(true);
        verifier(m.pistes().size() == 5 && m.piste(v3).nom == QLatin1String("V3"), "ajouter une piste V3");
        const int a3 = m.ajouterPiste(false);
        verifier(m.piste(a3).nom == QLatin1String("A3"), "ajouter une piste A3");
        const int c3 = m.poser(video, 400, v3);
        verifier(c3 && m.clip(c3).piste == v3 && m.clip(m.lies(c3).last()).piste == a3,
                 "poser sur V3 : le son va sur A3");
        verifier(m.reglerPiste(v3, true, false) && m.piste(v3).masquee, "masquer V3");
        verifier(m.supprimerPiste(v3) && m.pistes().size() == 5 && m.clip(c3).id == 0, "supprimer V3 et son clip");
        verifier(!m.supprimerPiste(m.pisteAudio(0)) || m.pisteAudio(0) != 0, "il reste toujours une piste audio");

        int n = 0;
        while (m.annuler())
            ++n;
        verifier(m.clips().isEmpty() && m.pistes().size() == 4, "tout annuler : montage vide, 4 pistes");
        m.pause();
    }
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    std::fflush(stdout);
    // sortie immédiate : le module d'affichage de Qt plante parfois en se fermant après MLT (essai seulement)
    std::_Exit(g_erreurs ? 1 : 0);
}
