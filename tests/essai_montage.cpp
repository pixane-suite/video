// Essai automatique des opérations de montage du moteur (sans fenêtre).
// Usage : essai_montage.exe <vidéo de 150 images à 25 i/s>
// Vérifie aussi les titres, les fondus et les transitions sur des images rendues par MLT.
// Renvoie 0 si tout est juste ; affiche chaque vérification.

#include "../src/modeles_titres.h"
#include "../src/zoom_souris.h"
#include <functional>
#include <chrono>
#include <random>
#include <thread>
#include <atomic>
#include <QDir>
#include <QJsonArray>
#include "../src/sauvegarde_auto.h"
#include <QTemporaryDir>
#include "../src/exportation.h"
#include "../src/moteur.h"
#include "../src/projets_motion.h"
#include "../src/temps.h"
#include "../src/signature_maj.h"
#include "../src/effets_image.h"
#include "../src/ofx_hote.h"
#include "../src/image_calcul.h"
#include "../src/recadrage_auto.h"
#include "../src/cache_apercu.h"
#include "../src/multicam.h"
#include "../src/particules.h"
#include <QPainter>
#include "../src/dossiers.h"
#include "../src/menage.h"
#include "../src/export_montage.h"
#include "../src/import_montage.h"
#include "../src/sous_titres.h"
#include "../src/traduction.h"
#include "../src/cartes_ia.h"
#include "../src/packs.h"
#include "../src/couleurs_calcul.h"
#include "../src/hote_son.h"
#include "../src/plugins_audio.h"
#include "../src/infos_fichier.h"
#include "../src/polices_chaud.h"
#include "../src/carte_ia.h"
#include "../src/detourage.h"
#include "../src/texte_efface.h"
#include "../src/moteur_ia.h"
#include "../src/installation_moteur.h"
#include "../src/modeles_ia.h"
#include "../src/ondes.h"
#include "../src/rassembler.h"
#include "../src/rythme.h"
#include "../src/separation.h"
#include "../src/pistes_son.h"
#include "../src/volume_r128.h"
#include "../src/ducking.h"
#include "../src/spectres.h"
#include "../src/titres.h"
#include "../src/visu_dessin.h"
#include "../src/vignettes.h"
#include "../src/transitions.h"

#include <Mlt.h>

#include <QDateTime>
#include <QDir>
#include <QRegularExpression>
#include <QFileInfo>
#include <QTimer>
#include <QPainter>
#include <QProcess>
#include <QEventLoop>
#include <QSettings>
#include <QUrl>
#include <QFile>
#include <QDataStream>
#include <QElapsedTimer>
#include <QLinearGradient>
#include <QSet>
#include <QGuiApplication>

#include <QJsonArray>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <windows.h>
#include <psapi.h>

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

// niveau du son de chaque image de debut à fin, lues à la suite (comme une lecture : les mélanges du son de MLT
// gardent des échantillons d'une image à l'autre)
std::vector<double> volumesSuite(Moteur &m, int debut, int fin)
{
    std::vector<double> v;
    const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-son.mlt"));
    if (!m.enregistrerMontage(fichier))
        return v;
    Mlt::Profile profil;
    Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
    if (!p.is_valid())
        return v;
    p.seek(debut);
    for (int i = debut; i <= fin; ++i) {
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        mlt_audio_format format = mlt_audio_f32le;
        int frequence = 48000, canaux = 2, n = mlt_audio_calculate_frame_samples(float(profil.fps()), 48000, i);
        const float *s = static_cast<const float *>(f->get_audio(format, frequence, canaux, n));
        double somme = 0;
        for (int k = 0; s && k < n * canaux; ++k)
            somme += std::abs(s[k]);
        v.push_back(s && n > 0 ? somme / (n * canaux) : -1);
        p.seek(i + 1);
    }
    return v;
}

// échantillons du son (gauche, droite…) à une image du montage
std::vector<float> echantillons(Moteur &m, int position)
{
    const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-son.mlt"));
    if (!m.enregistrerMontage(fichier))
        return {};
    Mlt::Profile profil;
    Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
    if (!p.is_valid())
        return {};
    p.seek(position);
    std::unique_ptr<Mlt::Frame> f(p.get_frame());
    mlt_audio_format format = mlt_audio_f32le;
    int frequence = 48000, canaux = 2, n = 1920;
    const float *s = static_cast<const float *>(f->get_audio(format, frequence, canaux, n));
    if (!s || format != mlt_audio_f32le || n <= 0)
        return {};
    return std::vector<float>(s, s + n * canaux);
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

// Écart moyen entre deux images (0 = pareilles, 255 = opposées), sur des copies réduites.
double ecart(const QImage &a, const QImage &b)
{
    if (a.isNull() || b.isNull())
        return 255;
    const QImage x = a.scaled(64, 36).convertToFormat(QImage::Format_RGB32);
    const QImage y = b.scaled(64, 36).convertToFormat(QImage::Format_RGB32);
    double somme = 0;
    for (int j = 0; j < 36; ++j)
        for (int i = 0; i < 64; ++i) {
            const QRgb u = x.pixel(i, j), v = y.pixel(i, j);
            somme += std::abs(qRed(u) - qRed(v)) + std::abs(qGreen(u) - qGreen(v)) + std::abs(qBlue(u) - qBlue(v));
        }
    return somme / (64 * 36 * 3);
}

// Position horizontale moyenne (0 à 1) des points rougeâtres d'une zone ; -1 s'il n'y en a pas.
double milieuRouge(const QImage &i, QRectF zone)
{
    if (i.isNull())
        return -1;
    const QRect r = zoneDe(i, zone);
    double s = 0;
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); y += 2)
        for (int x = r.left(); x <= r.right(); x += 2) {
            const QColor c = i.pixelColor(x, y);
            if (c.red() > c.blue() + 40) {
                s += double(x) / i.width();
                ++n;
            }
        }
    return n > 20 ? s / n : -1;
}

QString resume(const Moteur &m)
{
    QString s;
    for (const ClipPose &c : m.clipsV1())
        s += QStringLiteral("[%1:%2-%3 in%4] ").arg(c.id).arg(c.debut).arg(c.fin()).arg(c.entree);
    return s.trimmed();
}
// Plus grand écart moyen par pixel (0 à 255) entre deux séries d'images
double ecartMax(const QVector<QImage> &a, const QVector<QImage> &b, int *ou = nullptr)
{
    double pire = a.size() == b.size() && !a.isEmpty() ? 0 : 999;
    for (int i = 0; i < std::min(a.size(), b.size()); ++i) {
        double d = 999;
        if (!a[i].isNull() && a[i].size() == b[i].size()) {
            d = 0;
            for (int y = 0; y < a[i].height(); y += 4)
                for (int x = 0; x < a[i].width() * 4; x += 4)
                    d += std::abs(a[i].constScanLine(y)[x] - b[i].constScanLine(y)[x]);
            d /= double(a[i].height() / 4) * a[i].width();
        }
        if (d > pire || i == 0) {
            pire = std::max(pire, d);
            if (ou)
                *ou = i;
        }
    }
    return pire;
}

// Netteté dans un montage 4K : chaque élément du menu Montage est comparé au même élément d'un montage 1080p agrandi deux
// fois (1 = simplement agrandi, donc flou ; plus = redessiné en 4K). PIXANE_ESSAI_SEUL=nettete : cet essai seulement.
void essaiNettete()
{
    const QString noir = QDir::temp().filePath(QStringLiteral("pixane-essai-nettete.png"));
    QImage n(320, 180, QImage::Format_RGB32);
    n.fill(Qt::black);
    n.save(noir);
    const QString json = QDir::temp().filePath(QStringLiteral("pixane-essai-nettete.json"));
    {
        QFile f(json);
        f.open(QIODevice::WriteOnly);
        f.write(R"({"v":"5.7.0","fr":25,"ip":0,"op":50,"w":200,"h":200,"nm":"essai","ddd":0,"assets":[],"layers":[{"ddd":0,"ind":1,"ty":4,"nm":"carre","sr":1,"ks":{"o":{"a":0,"k":100},"r":{"a":0,"k":30},"p":{"a":0,"k":[100,100,0]},"a":{"a":0,"k":[0,0,0]},"s":{"a":0,"k":[100,100,100]}},"ao":0,"shapes":[{"ty":"gr","it":[{"ty":"rc","d":1,"s":{"a":0,"k":[50,50]},"p":{"a":0,"k":[0,0]},"r":{"a":0,"k":0}},{"ty":"fl","c":{"a":0,"k":[1,0,0,1]},"o":{"a":0,"k":100}},{"ty":"tr","p":{"a":0,"k":[0,0]},"a":{"a":0,"k":[0,0]},"s":{"a":0,"k":[100,100]},"r":{"a":0,"k":0},"o":{"a":0,"k":100}}]}],"ip":0,"op":50,"st":0,"bm":0}]})");
    }
    auto bords = [](const QImage &im) { // force des bords : somme des écarts au carré entre voisins
        const QImage x = im.convertToFormat(QImage::Format_RGB888);
        double t = 0;
        for (int y = 0; y < x.height(); ++y) {
            const uchar *l = x.constScanLine(y);
            for (int i = 3; i < x.width() * 3; ++i)
                t += (l[i] - l[i - 3]) * (l[i] - l[i - 3]);
        }
        return t;
    };
    auto mesurer = [&](const QString &nom, const std::function<int(Moteur &)> &poser, int position, double mini) {
        QImage im[2];
        bool pose = true;
        for (int k = 0; k < 2; ++k) {
            Moteur m;
            m.reglerMontage(k ? QSize(3840, 2160) : QSize(1920, 1080), 25, 1, false);
            m.poser(noir, 0, m.pisteVideo(0));
            pose = pose && poser(m);
            im[k] = rendre(m, position);
        }
        const double a = im[0].isNull() ? 0 : bords(im[0].scaled(3840, 2160, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        const double r = a > 0 && !im[1].isNull() ? bords(im[1]) / a : 0;
        verifier(pose && im[1].size() == QSize(3840, 2160) && r > mini,
                 qPrintable(QStringLiteral("netteté en 4K : %1 (%2)").arg(nom).arg(r, 0, 'f', 2)));
    };
    for (const auto &m : titres::modeles()) {
        Titre t = titres::parDefaut(m.cle);
        if (!m.nom.contains(qEnvironmentVariable("PIXANE_ESSAI_NOM")) || m.cle == QLatin1String("visualiseur") || m.cle == QLatin1String("particules"))
            continue;
        if (t.texte.isEmpty())
            t.texte = QStringLiteral("Pixane");
        mesurer(QStringLiteral("titre « %1 »").arg(m.nom), [t](Moteur &x) { return x.ajouterTitre(t, 0); }, 60, 1.25);
    }
    for (const auto &e : modeles::tous()) {
        if (e.amoi || !e.nom.contains(qEnvironmentVariable("PIXANE_ESSAI_NOM")))
            continue;
        const Titre t = e.titre;
        mesurer(QStringLiteral("modèle « %1 »").arg(e.nom), [t](Moteur &x) { return x.ajouterTitre(t, 0); },
                std::min(60, int(modeles::secondes(t) * 25 / 2)), 1.25); // au milieu, s'il est court
    }
    mesurer(QStringLiteral("animation Lottie"), [&](Moteur &x) { return x.poser(json, 0, x.ajouterPiste(true)); }, 10, 1.25);
    mesurer(QStringLiteral("particules"), [](Moteur &x) { return x.ajouterParticules(titres::parDefaut(QStringLiteral("particules")), 0, 100); }, 60, 0.8);
    QFile::remove(json);
    QFile::remove(noir);
}

// Exportation : nom, infos et format pris sur le clip d'origine, pas sur un petit passage posé dessus
// Fin douce (transition du son) : courbe, voix enlevée sur la fin, relance, écho dans le noir, silence final, projet relu.
// Son fabriqué : une « musique » (440 Hz) et une « voix » (1500 Hz) ; les fichiers séparés sont fabriqués aussi (pas d'IA).
void essaiFinDouce()
{
    const QString dossier = QDir::temp().filePath(QStringLiteral("pixane-essai-fin-douce"));
    QDir().mkpath(dossier);
    auto wav = [](const QString &nom, int frequence, double secondes, double musique, double voix, double retard = 0) {
        QFile f(nom);
        QDir().mkpath(QFileInfo(nom).absolutePath());
        if (!f.open(QIODevice::WriteOnly))
            return;
        const int n = int(frequence * secondes);
        QByteArray d;
        QDataStream o(&d, QIODevice::WriteOnly);
        o.setByteOrder(QDataStream::LittleEndian);
        o.writeRawData("RIFF", 4);
        o << quint32(36 + n * 4);
        o.writeRawData("WAVEfmt ", 8);
        o << quint32(16) << quint16(1) << quint16(2) << quint32(frequence) << quint32(frequence * 4) << quint16(4) << quint16(16);
        o.writeRawData("data", 4);
        o << quint32(n * 4);
        for (int k = 0; k < n; ++k) {
            const double t = double(k) / frequence - retard;
            const qint16 x = qint16(32767 * (musique * std::sin(2 * M_PI * 440 * t) + voix * std::sin(2 * M_PI * 1500 * t)));
            o << x << x;
        }
        f.write(d);
    };
    const QString chanson = dossier + QStringLiteral("/chanson.wav");
    wav(chanson, 48000, 20, 0.25, 0.25);
    const QString base = dossiers::travail(QStringLiteral("voix")) + QLatin1Char('/') + pistesson::empreinte(pistesson::reference(chanson, 0));
    // niveau d'une fréquence dans quelques images lues à la suite (Goertzel) ; « avant » images d'élan
    double phase = 0;
    auto niveau = [&phase](Moteur &m, int image, double hz, int avant) {
        const QString xml = QDir::temp().filePath(QStringLiteral("pixane-essai-fin-douce.mlt"));
        if (!m.enregistrerMontage(xml))
            return -1.0;
        Mlt::Profile profil;
        Mlt::Producer p(profil, "xml", xml.toUtf8().constData());
        double re = 0, im = 0, somme = 0;
        int k = 0;
        p.seek(image - avant);
        for (int i = image - avant; i < image + 4; ++i) {
            std::unique_ptr<Mlt::Frame> f(p.get_frame());
            mlt_audio_format format = mlt_audio_f32le;
            int frequence = 48000, canaux = 2, n = mlt_audio_calculate_frame_samples(float(profil.fps()), 48000, i);
            const float *a = static_cast<const float *>(f->get_audio(format, frequence, canaux, n));
            for (int j = 0; i >= image && a && j < n; ++j, ++k) {
                re += a[j * canaux] * std::cos(2 * M_PI * hz * k / 48000);
                im += a[j * canaux] * std::sin(2 * M_PI * hz * k / 48000);
                somme += a[j * canaux] * a[j * canaux];
            }
            p.seek(i + 1);
        }
        phase = std::atan2(im, re);
        return hz > 0 ? 2 * std::hypot(re, im) / std::max(1, k) : std::sqrt(somme / std::max(1, k));
    };
    Moteur m;
    const int id = m.ajouterALaFin(chanson);
    const double ips = m.ips();
    const int d = m.clip(id).duree(), fin = m.clip(id).fin();
    verifier(id && m.clip(id).estSon && std::abs(d - 20 * ips) <= 2, "fin douce : son de 20 s posé");
    verifier(m.poserTransitionSon(id, 3, false) == -id && m.clip(id).fermeture.courbe == Fondu::DOUCE
                 && m.clip(id).fermeture.duree == int(std::lround(5 * ips)),
             "fin douce : posée sur la fin, 5 secondes au départ");
    Fondu f = m.clip(id).fermeture;
    f.duree = int(std::lround(10 * ips));
    m.reglerFondu(id, false, f);
    const double plein = niveau(m, int(5 * ips), 440, 3), milieu = niveau(m, fin - int(5 * ips), 440, 3),
                 quart = niveau(m, fin - int(2.5 * ips), 440, 3), bout = niveau(m, fin - 5, 440, 3);
    std::printf("        fin douce : plein %.4f, milieu %.4f, au 3/4 %.4f, dernières images %.5f\n", plein, milieu, quart, bout);
    verifier(plein > 0.2 && std::abs(milieu / plein - 0.5) < 0.04 && std::abs(quart / plein - 0.146) < 0.03 && bout < plein * 0.004,
             "fin douce : cosinus au carré (1/2 au milieu, 0,15 aux trois quarts, silence au bout)");
    const int longueur = m.duree();

    f.silence = int(std::lround(2 * ips));
    m.reglerFondu(id, false, f);
    verifier(m.duree() == longueur + f.silence, "fin douce : silence final de 2 s, le montage est plus long");
    verifier(niveau(m, fin + 10, 0, 3) < 1e-5, "fin douce : rien ne s'entend dans le silence final");

    const double sans = niveau(m, fin - int(1 * ips), 0, 60);
    f.resonance = 100;
    m.reglerFondu(id, false, f);
    const double avec = niveau(m, fin - int(1 * ips), 0, 100), queue = niveau(m, fin + 5, 0, 100), eteint = niveau(m, fin + int(2 * ips) - 5, 0, 150);
    std::printf("        écho : 1 s avant la fin %.5f -> %.5f, juste après le clip %.5f, fin du silence %.6f\n", sans, avec, queue, eteint);
    verifier(avec > sans * 1.3 && queue > 3e-5 && eteint < queue * 0.1, "fin douce : l'écho monte, déborde dans le noir et s'éteint");
    verifier(std::abs(niveau(m, int(5 * ips), 440, 3) - plein) < 0.002, "fin douce : l'écho ne touche pas le reste du clip");
    f.resonance = 0;

    const int ici = int(2 * ips);
    m.reglerFondu(id, false, f);
    const double avantRelance = niveau(m, fin - ici - 15, 440, 3), apres0 = niveau(m, fin - ici + 10, 440, 3);
    f.relance = 6;
    f.relanceA = ici;
    m.reglerFondu(id, false, f);
    const double avant1 = niveau(m, fin - ici - 15, 440, 3), apres1 = niveau(m, fin - ici + 10, 440, 3);
    verifier(std::abs(avant1 / avantRelance - 1) < 0.03 && std::abs(apres1 / apres0 - 1.995) < 0.06,
             "fin douce : +6 dB après la chute, rien de changé avant");
    f.relance = 0;

    f.sansVoix = int(std::lround(8 * ips));
    m.reglerFondu(id, false, f);
    verifier(m.sonsASeparer().contains(chanson), "fin douce sans la voix : la séparation est demandée");
    verifier(niveau(m, fin - int(6 * ips), 1500, 3) > 0.02, "fin douce sans la voix : son d'origine en attendant");
    const double conversion = 17.4 / 48000; // une vraie séparation passe d'abord le son en 44 100 Hz (mesuré)
    wav(base + QStringLiteral("-musique.wav"), 44100, 20, 0.25, 0, conversion);
    wav(base + QStringLiteral("-voix.wav"), 44100, 20, 0, 0.25, conversion);
    verifier(m.sonsASeparer().isEmpty(), "fin douce sans la voix : séparation prête");
    emit Separations::instance().pret(pistesson::reference(chanson, 0));
    const int bascule = fin - f.sansVoix;
    { // même son aux mêmes échantillons des deux côtés : sinon le raccord creuse
        niveau(m, bascule + 12, 440, 3);
        const double p1 = phase;
        Fondu g = f;
        g.sansVoix = 0;
        m.reglerFondu(id, false, g);
        niveau(m, bascule + 12, 440, 3);
        m.reglerFondu(id, false, f);
        const double ecart = std::remainder(p1 - phase, 2 * M_PI) / (2 * M_PI * 440) * 48000;
        std::printf("        décalage de la musique seule : %.1f échantillons\n", ecart);
        verifier(std::abs(ecart - 34) < 1.5, "conversions 48 -> 44,1 -> 48 kHz : 34 échantillons, ce que « pixane_retard » rattrape");
    }
    const double voixAvant = niveau(m, bascule - 8, 1500, 3), voixApres = niveau(m, bascule + 6, 1500, 3), musAvant = niveau(m, bascule - 8, 440, 3),
                 mus = niveau(m, bascule, 440, 3), musApres = niveau(m, bascule + 6, 440, 3);
    std::printf("        voix %.4f -> %.5f, musique %.4f, %.4f, %.4f\n", voixAvant, voixApres, musAvant, mus, musApres);
    verifier(voixAvant > 0.2 && voixApres < 0.002, "fin douce sans la voix : la voix s'arrête au bon moment");
    verifier(mus > musApres * 0.95 && mus < musAvant * 1.05, "fin douce sans la voix : la musique continue sans trou au raccord");

    f.resonance = 40;
    f.relance = 4.5;
    m.reglerFondu(id, false, f);
    Moteur m2;
    verifier(m2.depuisJson(m.versJson(dossier), dossier) && m2.clip(id).fermeture == f && m2.duree() == m.duree(), "fin douce : relue depuis le projet");
    const int suite = m.ajouterALaFin(chanson); // le clip ne termine plus le montage : pas de trou, pas de silence en plus
    verifier(suite && m.duree() >= 2 * d - 1 && m.clip(suite).debut >= fin, "fin douce : un clip ajouté ensuite, le montage reste juste");
    for (const char *n : {"-musique.wav", "-voix.wav"})
        QFile::remove(base + QLatin1String(n));
    m.pause();
    QFile::remove(chanson);
}

void essaiClipPrincipal(const QString &video)
{
    std::puts("\n--- Clip principal (nom et infos de l'exportation)");
    const QString petit = QDir::temp().filePath(QStringLiteral("pixane-essai-passage.mp4"));
    QFile::remove(petit);
    QFile::copy(video, petit);
    Moteur m;
    verifier(m.clipPrincipal().chemin.isEmpty(), "montage vide : pas de fichier");
    const int a = m.ajouterALaFin(video);
    const int v1 = m.clip(a).piste;
    const int v2 = m.pisteVideo(1) ? m.pisteVideo(1) : m.ajouterPiste(true);
    const int passage = m.poserMorceau(petit, 30, v2, 0, 19);
    m.deplacer(passage, 30, v1); // coupe l'original en deux
    verifier(passage && m.clipsDe(v1).size() == 3, "passage posé : l'original coupé en deux");
    {
        const QVector<ClipPose> l = m.clipsDe(v1);
        verifier(m.lies(l[0].id).size() == 2 && m.lies(l[2].id).size() == 2 && l[0].lien != l[2].lien && m.lies(passage).size() == 2,
                 "passage posé : chaque morceau lié à son propre son seulement");
        m.annuler();
        verifier(m.clipsDe(v1).size() == 1 && m.lies(a).size() == 2, "passage posé : annulable");
        m.retablir();
        // passage sans son (son supprimé) : le son de l'original continue dessous, tout reste lié
        Moteur s;
        const int o = s.ajouterALaFin(video);
        const int haut = s.pisteVideo(1) ? s.pisteVideo(1) : s.ajouterPiste(true);
        const int muet = s.poserMorceau(petit, 30, haut, 0, 19);
        const int sonMuet = s.lies(muet).last();
        s.delier(muet);
        s.supprimer(sonMuet, false);
        s.deplacer(muet, 30, s.clip(o).piste);
        verifier(s.clipsV1().size() == 3 && s.lies(o).size() == 3, "passage sans son : les deux images restent liées au son qui continue");
    }
    verifier(m.supprimer(m.clipsDe(v1).first().id, false) && m.clipsDe(v1).first().id == passage
                 && m.clipsDe(v1).last().id > passage,
             "début de l'original supprimé : le passage a le plus petit numéro");
    verifier(m.clipPrincipal().chemin == m.clip(m.clipsDe(v1).last().id).chemin && m.clipPrincipal().chemin != m.clip(passage).chemin,
             "fichier principal : l'original");
    const QString original = m.clipPrincipal().chemin;
    QVector<int> l;
    for (const ClipPose &c : m.clipsDe(v1))
        l << c.id;
    verifier(!m.fusionner(l).isEmpty() && m.clipPrincipal().chemin == original, "fichier principal : l'original, même fusionné");
    m.vider();
    QFile::remove(petit);
}

// Photo posée dans le montage : elle se voit à toutes ses images (un JPEG de plus de 2 Ko sortait tout blanc, 30/12/2026).
// PIXANE_ESSAI_SEUL=photo : cet essai seulement.
void essaiPhotos()
{
    std::puts("\n--- Photos");
    QImage n(1201, 800, QImage::Format_RGB32); // largeur impaire, et assez de détails pour un vrai poids
    for (int y = 0; y < n.height(); ++y)
        for (int x = 0; x < n.width(); ++x)
            n.setPixelColor(x, y, QColor(60 + (x * 7 + y * 3) % 40, 40 + (x * y) % 30, 90));
    for (const char *format : {"jpg", "png", "bmp", "webp"}) {
        const QString photo = QDir::temp().filePath(QStringLiteral("pixane-essai-photo été.") + QLatin1String(format));
        if (!n.save(photo)) {
            verifier(false, qPrintable(QStringLiteral("photo %1 : pas écrite").arg(QLatin1String(format))));
            continue;
        }
        Moteur m;
        m.reglerMontage(QSize(1280, 720), 25, 1, false);
        m.poser(photo, 0, m.pisteVideo(0));
        bool bon = true;
        for (int position : {0, 40, 3}) {
            const double l = lumiere(rendre(m, position), QRectF(0.4, 0.4, 0.2, 0.2));
            bon = bon && l > 40 && l < 100;
        }
        verifier(bon, qPrintable(QStringLiteral("photo %1 visible à toutes ses images").arg(QLatin1String(format))));
        QFile::remove(photo);
    }
}

// Fusionner des clips en un seul élément : même image et même son qu'avant, réversible, enregistré dans le projet
void essaiFusion(const QString &video)
{
    std::puts("\n--- Fusionner des clips");
    const QString photo = QDir::temp().filePath(QStringLiteral("pixane-essai-fusion.png"));
    {
        QImage i(960, 1280, QImage::Format_RGB32); // en hauteur : pas la forme du montage
        i.fill(QColor(200, 80, 30));
        i.save(photo);
    }
    Moteur m;
    const int fond = m.ajouterALaFin(video); // V1, dessous
    const int v2 = m.pisteVideo(1) ? m.pisteVideo(1) : m.ajouterPiste(true);
    const int a = m.poserMorceau(video, 20, v2, 80, 119), b = m.poserMorceau(video, 60, v2, 30, 69);
    const int tr = m.ajouterTransition(a, b, QStringLiteral("fondu"), 12);
    const int ph = m.poserMorceau(photo, 100, v2, 0, 14);
    Titre t;
    t.texte = QStringLiteral("Fusion");
    const int ti = m.ajouterTitre(t, 125, v2); // un vide de 10 images avant
    m.rogner(ti, false, 145);
    Effets e = m.clip(b).effets;
    e.saturation = 0;
    e.zoom = 70;
    m.reglerEffets(b, e);
    m.reglerFondu(a, true, Fondu{8, QStringLiteral("transparent")});
    for (int l : m.lies(b))
        if (m.clip(l).estSon)
            m.reglerVolume(l, -9, {});
    verifier(fond && a && b && tr && ph && ti && m.clipsDe(v2).size() == 4 && m.clip(ti).debut == 125, "fusion : montage d'essai (4 clips sur V2)");
    const QVector<int> positions = {10, 22, 26, 40, 56, 59, 60, 63, 80, 99, 105, 117, 130, 144, 148};
    auto images = [&](Moteur &x) {
        QVector<QImage> l;
        for (int p : positions)
            l << rendre(x, p);
        return l;
    };
    auto ecartSon = [](const std::vector<double> &x, const std::vector<double> &y) {
        double d = x.size() == y.size() && !x.empty() ? 0 : 9;
        for (size_t i = 0; i < std::min(x.size(), y.size()); ++i)
            d = std::max(d, std::abs(x[i] - y[i]));
        return d;
    };
    const QVector<QImage> avant = images(m);
    const std::vector<double> sonAvant = volumesSuite(m, 10, 110);
    const int duree = m.duree(), clipsAvant = int(m.clips().size()), transAvant = int(m.transitions().size());

    QVector<int> choisis;
    for (const ClipPose &c : m.clipsDe(v2))
        choisis << c.id;
    const QVector<int> crees = m.fusionner(choisis);
    verifier(crees.size() == 2 && m.clipsDe(v2).size() == 1, "fusion : un seul élément sur V2, un pour ses sons sur A2");
    if (crees.isEmpty())
        return;
    int el = m.clipsDe(v2).first().id;
    verifier(m.clip(el).debut == 20 && m.clip(el).fin() == 145 && m.clip(el).morceaux.size() == 4 && m.duree() == duree
                 && m.lies(el).size() == 2,
             "fusion : même place, même durée, image et son liés");
    int ou = 0;
    double d = ecartMax(avant, images(m), &ou);
    std::printf("        plus grand écart d'image : %.3f (image %d)\n", d, positions[ou]);
    verifier(d < 0.6, "fusion : mêmes images (transition, effets, fondu, vide transparent, photo, titre)");
    d = ecartSon(sonAvant, volumesSuite(m, 10, 110));
    std::printf("        plus grand écart de son : %.5f\n", d);
    verifier(d < 0.004, "fusion : même son (volumes, fondu croisé)");

    // projet enregistré puis relu
    {
        const QJsonObject o = m.versJson(QDir::tempPath());
        Moteur r;
        QStringList manquants;
        verifier(r.depuisJson(QJsonDocument::fromJson(QJsonDocument(o).toJson()).object(), QDir::tempPath(), &manquants) && manquants.isEmpty()
                     && r.clipsDe(v2).size() == 1 && r.clipsDe(v2).first().morceaux.size() == 4,
                 "fusion : gardée dans le projet");
        verifier(ecartMax(avant, images(r)) < 0.6, "fusion : projet relu, mêmes images");
        const auto texte = [](const QJsonObject &x) { return QJsonDocument(QJsonObject{{"c", x.value("clips")}, {"t", x.value("transitions")}}).toJson(); };
        const QJsonObject o2 = r.versJson(QDir::tempPath());
        Moteur r2; // (la première relecture complète la durée du fichier des titres, sans effet : 0 -> 1)
        r2.depuisJson(o2, QDir::tempPath());
        verifier(texte(o2) == texte(r2.versJson(QDir::tempPath())) && texte(o2).size() == texte(o).size(), "fusion : projet relu, enregistré pareil");
        verifier(r.defusionner(r.clipsDe(v2).first().id) && ecartMax(avant, images(r)) < 0.6, "fusion : défusionnée après relecture");
        Moteur seul; // un projet qui n'a plus que l'élément fusionné
        seul.depuisJson(o, QDir::tempPath());
        seul.supprimer(seul.clipsV1().first().id, false);
        const QStringList l = rassembler::fichiers(QJsonObject{{"montage", seul.versJson(QDir::tempPath())}});
        verifier(l.size() == 2 && l.contains(QDir::cleanPath(photo)), "fusion : ses fichiers comptent dans le projet rassemblé");
    }
    // déplacer, effets et fondu sur l'élément entier
    m.commencerLot();
    Effets ee = m.clip(el).effets;
    ee.opacite = 0;
    verifier(m.reglerEffets(el, ee), "fusion : effet posé sur l'élément");
    m.finirLot(QStringLiteral("essai"));
    {
        Moteur seul;
        seul.ajouterALaFin(video);
        QVector<QImage> l1, l2;
        for (int p : {40, 80, 117, 130}) {
            l1 << rendre(seul, p);
            l2 << rendre(m, p);
        }
        verifier(ecartMax(l1, l2) < 0.6, "fusion : opacité 0 sur l'élément, on voit V1 partout (espace vide compris)");
    }
    m.annuler();
    // couper l'élément en deux, puis défusionner le morceau de droite
    verifier(m.couperA(80, el) && m.clipsDe(v2).size() == 2 && ecartMax(avant, images(m)) < 0.6, "fusion : coupée en deux, mêmes images");
    const int droite = m.clipsDe(v2).last().id;
    verifier(m.defusionner(droite) && m.clipsDe(v2).size() == 4 && m.clipsDe(v2)[1].debut == 80 && m.clipsDe(v2)[1].fin() == 100,
             "fusion : le morceau de droite rendu à ses clips (3), coupés au bon endroit");
    d = ecartMax(avant, images(m), &ou);
    std::printf("        plus grand écart d'image : %.3f (image %d)\n", d, positions[ou]);
    verifier(d < 0.6, "fusion : mêmes images après coupe et défusion");
    m.annuler();
    m.annuler();
    // rallonger l'élément : les images en plus du premier clip
    verifier(m.rogner(el, true, 10) && m.clip(el).debut == 10, "fusion : rallongée de 10 images au début");
    {
        const QImage x = rendre(m, 12);
        verifier(m.defusionner(el) && m.clipsDe(v2).first().debut == 10 && m.clipsDe(v2).first().entree == 70
                     && ecartMax({x}, {rendre(m, 12)}) < 0.6,
                 "fusion : rallongée puis défusionnée, même image");
        m.annuler();
        m.annuler();
    }
    // vitesse et image figée : pas sur un élément
    verifier(!m.reglerVitesse(el, 2, false), "fusion : pas de vitesse sur un élément (à régler sur ses clips)");
    // fusion d'une fusion, transition avec un voisin
    {
        const int x = m.poserMorceau(video, 145, v2, 100, 149);
        const int tx = m.ajouterTransition(el, x, QStringLiteral("fondu"), 10);
        const QVector<QImage> av = images(m);
        verifier(tx && m.fusionner({el, x}).size() == 2 && m.clipsDe(v2).size() == 1 && m.clipsDe(v2).first().morceaux.size() == 5,
                 "fusion : un élément fusionné avec un autre clip");
        d = ecartMax(av, images(m), &ou);
        std::printf("        plus grand écart d'image : %.3f (image %d)\n", d, positions[ou]);
        // un niveau de couleur sur 255 d'arrondi dans la transition (même image : vérifié avec ses voisines)
        verifier(d < 1.1, "fusion dans une fusion : mêmes images");
        verifier(m.defusionner(m.clipsDe(v2).first().id) && m.clipsDe(v2).size() == 2 && m.clipsDe(v2).first().fusionne()
                     && ecartMax(av, images(m)) < 0.6,
                 "fusion dans une fusion : défusionnée d'un niveau");
        m.annuler();
        m.annuler();
        m.annuler();
        m.annuler();
    }
    el = m.clipsDe(v2).first().id;
    verifier(m.defusionner(el) && m.clips().size() == clipsAvant && m.transitions().size() == transAvant
                 && m.clipsDe(v2).first().effets == m.clipsDe(v2).first().effets,
             "défusionner : tous les clips et transitions remis");
    d = ecartMax(avant, images(m), &ou);
    std::printf("        plus grand écart d'image : %.3f (image %d)\n", d, positions[ou]);
    verifier(d < 0.6 && ecartSon(sonAvant, volumesSuite(m, 10, 110)) < 0.004, "défusionner : mêmes images, même son");
    bool lies = true;
    for (const ClipPose &c : m.clipsDe(v2))
        if (!c.estTitre && !c.estImage)
            lies = lies && m.lies(c.id).size() == 2;
    verifier(lies, "défusionner : chaque vidéo de nouveau liée à son son seulement");
    m.annuler();
    m.annuler();
    verifier(m.clipsDe(v2).size() == 4 && m.clipsDe(v2).first().id == a, "Ctrl+Z : revenu avant la fusion");
    // clip entre deux clips choisis : pris aussi ; un seul clip : refusé ; piste verrouillée : refusé
    verifier(m.fusionner({fond}).isEmpty(), "fusion : un seul clip, rien à faire");
    verifier(m.fusionner({a, ti}).size() == 2 && m.clipsDe(v2).first().morceaux.size() == 4, "fusion : les clips entre deux clips choisis sont pris aussi");
    m.annuler();
    m.verrouillerPiste(v2, true);
    verifier(m.fusionner({a, b}).isEmpty() && m.clipsDe(v2).size() == 4, "fusion : piste verrouillée, rien ne change");
    m.verrouillerPiste(v2, false);
    // vraie exportation, avant et après la fusion
    const QString xml = QDir::temp().filePath(QStringLiteral("pixane-essai-fusion.mlt")), sortie = QDir::temp().filePath(QStringLiteral("pixane-essai-fusion.mkv"));
    auto exporter = [&] {
        QFile::remove(sortie);
        m.enregistrerMontage(xml);
        QProcess p;
        p.start(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                {xml, sortie, QStringLiteral("f=matroska"), QStringLiteral("vcodec=mjpeg"), QStringLiteral("qscale=2"),
                 QStringLiteral("pix_fmt=yuvj420p"), QStringLiteral("acodec=pcm_s16le")});
        p.waitForFinished(120000);
        Moteur ex;
        ex.ajouterALaFin(sortie);
        return p.exitCode() == 0 ? images(ex) : QVector<QImage>();
    };
    const QVector<QImage> exporteAvant = exporter();
    m.fusionner(choisis);
    d = ecartMax(exporteAvant, exporter(), &ou);
    std::printf("        plus grand écart d'image : %.3f (image %d)\n", d, positions[ou]);
    verifier(d < 0.6, "fusion : exportée, mêmes images que sans fusion");
    m.allerA(0);
    m.lire();
    QThread::msleep(1500);
    m.pause();
    verifier(m.position() > 10, "fusion : lecture sans plantage");
    QFile::remove(sortie);
    QFile::remove(xml);
    QFile::remove(photo);
}

} // namespace

// « Modifier dans Pixane Motion » : chaque vidéo donnée part et revient ; mêmes images, mêmes couleurs, même place.
// Vidéos « compte » : le numéro de l'image est écrit en 8 barres noires ou blanches en haut.
int numeroImage(const QImage &i)
{
    int n = 0;
    for (int b = 0; b < 8; ++b)
        n |= (qGray(i.pixel(i.width() * (2 * b + 1) / 16, i.height() / 6)) > 128) << b;
    return n;
}

double ecartImages(const QImage &a, const QImage &b)
{
    if (a.size() != b.size() || a.isNull())
        return 999;
    double s = 0;
    qint64 n = 0;
    for (int y = 0; y < a.height(); y += 7)
        for (int x = 0; x < a.width(); x += 7, ++n) {
            const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
            s += std::abs(qRed(p) - qRed(q)) + std::abs(qGreen(p) - qGreen(q)) + std::abs(qBlue(p) - qBlue(q));
        }
    return s / 3 / n;
}

void changerMotion(const QString &projet, const std::function<void(QJsonObject &)> &f)
{
    QFile fp(projet);
    fp.open(QIODevice::ReadOnly);
    QJsonObject o = QJsonDocument::fromJson(fp.readAll()).object();
    fp.close();
    QJsonArray comps = o["compositions"].toArray();
    QJsonObject c = comps[0].toObject();
    f(c);
    comps[0] = c;
    o["compositions"] = comps;
    fp.open(QIODevice::WriteOnly | QIODevice::Truncate);
    fp.write(QJsonDocument(o).toJson());
}

void essaiClipMotion(const QString &video)
{
    using namespace projets_motion;
    std::printf("--- clip vers Pixane Motion : %s\n", qPrintable(QFileInfo(video).fileName()));
    const bool compte = QFileInfo(video).fileName().startsWith(QLatin1String("compte"));
    QTemporaryDir dossier;
    auto pm = std::make_unique<Moteur>();
    Moteur &m = *pm;
    const bool debout = m.analyser(video).hauteur > m.analyser(video).largeur;
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_IPS"))
        m.reglerMontage(debout ? QSize(720, 1280) : QSize(1280, 720), qEnvironmentVariable("PIXANE_ESSAI_IPS").toDouble(), 1, false);
    const int id = m.ajouterALaFin(video);
    std::printf("        montage à %.3f images par seconde\n", m.ips());
    m.rogner(id, false, 160);
    m.couperA(60, id);
    int milieu = 0;
    for (const ClipPose &c : m.clips())
        if (!c.estSon && c.debut == 60)
            milieu = c.id;
    m.couperA(120, milieu);
    Effets e = m.clip(milieu).effets;
    e.contraste = 10;
    e.cles["zoom"] = Cles{{70, {100, 1}}, {110, {130, 1}}};
    m.reglerEffets(milieu, e);
    const ClipPose avant = m.clip(milieu);
    std::vector<std::pair<int, QImage>> images;
    for (int p : {60, 61, 75, 90, 118, 119})
        images.emplace_back(p, rendre(m, p));
    const InfosMedia infos = m.analyser(video);
    ClipVideo v;
    v.fichier = video;
    v.nom = QStringLiteral("Mon clip : essai / 1");
    v.taille = {infos.largeur, infos.hauteur};
    v.affichee = m.tailleAffichee(video).toSize();
    v.ips = m.ips();
    v.ipsFichier = infos.ips;
    v.entree = avant.entree;
    v.sortie = avant.sortie;
    v.dureeSource = avant.dureeSource;
    v.bits = infos.bits;
    v.marge = 25;
    LienMotion lien;
    lien.projet = creerPourClip(v, dossier.path(), &lien.decalage);
    lien.origine = video;
    lien.empreinte = contenu(lien.projet);
    verifier(QFileInfo::exists(lien.projet) && lien.decalage == avant.entree - 25, "clip Motion : projet écrit, une seconde de marge");
    verifier(m.lierMotion(milieu, lien) && m.clip(milieu).chemin == video, "clip Motion : lié, image inchangée");
    m.couperA(100, milieu); // découpé pendant que Pixane Motion travaille : les deux morceaux suivent
    double coupe = 0;
    for (auto &[p, i] : images) {
        const QImage j = rendre(m, p);
        coupe = std::max(coupe, ecartImages(i, j));
        i = j;
    }
    verifier(coupe < 0.01, "découper un clip ne change pas ses images clés");
    std::printf("        découper seul change l'image de %.2f\n", coupe);
    const QString rendu = calculer(lien.projet, nullptr);
    verifier(!rendu.isEmpty(), "clip Motion : calculé");
    int refuses = 0;
    verifier(m.remplacerParMotion(lien.projet, rendu, contenu(lien.projet), &refuses) == 2 && !refuses, "clip Motion : les deux morceaux remplacés");
    const ClipPose apres = m.clip(milieu);
    verifier(apres.chemin == rendu && apres.debut == 60 && apres.entree == 25 && apres.effets.contraste == 10
                 && apres.effets.cles["zoom"].contains(70 - lien.decalage), "clip Motion : même place, effets et images clés gardés");
    bool sonIntact = true;
    for (const ClipPose &c : m.clips())
        sonIntact = sonIntact && (!c.estSon || c.chemin == video);
    verifier(sonIntact, "clip Motion : le son reste celui du montage");
    double pire = 0;
    bool memes = true;
    for (const auto &[p, i] : images) {
        const QImage j = rendre(m, p);
        const double d = ecartImages(i, j);
        pire = std::max(pire, d);
        if (compte) {
            memes = memes && (p >= 75 || numeroImage(i) == numeroImage(j)); // (avant le zoom : barres bien en place)
            std::printf("        image %d : %d -> %d, écart %.2f\n", p, numeroImage(i), numeroImage(j), d);
        }
        if (const QString s = qEnvironmentVariable("PIXANE_ESSAI_SORTIE"); !s.isEmpty() && (p == 90 || p == 118)) {
            i.save(s + QLatin1Char('/') + QFileInfo(video).completeBaseName() + QStringLiteral("-%1-avant.png").arg(p));
            j.save(s + QLatin1Char('/') + QFileInfo(video).completeBaseName() + QStringLiteral("-%1-apres.png").arg(p));
        }
    }
    verifier(memes, "clip Motion : exactement les mêmes images");
    verifier(pire < 0.6, qPrintable(QStringLiteral("clip Motion : mêmes couleurs (écart moyen %1 sur 255)").arg(pire, 0, 'f', 2)));

    // une seule annulation, puis retour
    m.annuler();
    verifier(m.clip(milieu).chemin == video && m.clip(milieu).entree == avant.entree, "clip Motion : annulé en une fois");
    m.retablir();
    verifier(m.clip(milieu).chemin == rendu, "clip Motion : rétabli");

    // vraie modification dans Pixane Motion : image à moitié transparente
    changerMotion(lien.projet, [](QJsonObject &c) {
        QJsonArray l = c["calques"].toArray();
        QJsonObject k = l[0].toObject(), t = k["transformation"].toObject();
        t["opacite"] = QJsonArray{50};
        k["transformation"] = t;
        l[0] = k;
        c["calques"] = l;
    });
    const QString r2 = calculer(lien.projet, nullptr);
    verifier(r2 != rendu && m.remplacerParMotion(lien.projet, r2, contenu(lien.projet)) == 2 && ecartImages(rendre(m, 61), images[1].second) > 20,
             "clip Motion : la modification se voit dans le montage");

    const QJsonObject o = m.versJson(dossier.path());
    const LienMotion lie = m.clip(milieu).motion;
    double duree = 0;
    // composition raccourcie : refusé, rien ne bouge
    changerMotion(lien.projet, [&](QJsonObject &c) { duree = c["duree"].toDouble(); c["duree"] = 1.0; });
    const QString r3 = calculer(lien.projet, nullptr);
    const QString avantRefus = m.clip(milieu).chemin;
    verifier(m.remplacerParMotion(lien.projet, r3, contenu(lien.projet), &refuses) == 0 && refuses == 2 && m.clip(milieu).chemin == avantRefus,
             "clip Motion : animation trop courte refusée");
    verifier(m.revenirOrigine(milieu), "clip Motion : revenir au clip d'origine");
    const ClipPose fin = m.clip(milieu);
    verifier(fin.chemin == video && fin.entree == avant.entree && fin.motion.vide() && fin.effets.cles == avant.effets.cles
                 && ecartImages(rendre(m, 61), images[1].second) < 0.01, "clip Motion : exactement comme avant");
    // projet enregistré puis rouvert : fichier calculé effacé, refait ; tout perdu, la vidéo d'origine revient
    pm.reset();
    changerMotion(lien.projet, [&](QJsonObject &c) { c["duree"] = duree; });
    verifier(QFile::remove(r2), "clip Motion : (essai) fichier calculé effacé");
    QString refait;
    QJsonObject o2 = o;
    retrouver(o2, nullptr, true, dossier.path());
    QStringList manquants;
    {
        Moteur m2;
        verifier(m2.depuisJson(o2, dossier.path(), &manquants) && manquants.isEmpty() && QFileInfo::exists(refait = m2.clip(milieu).chemin)
                     && refait != video && m2.clip(milieu).motion == lie, "clip Motion : refait à l'ouverture du projet");
    }
    verifier(QFile::remove(refait) && QFile::remove(lien.projet), "clip Motion : (essai) tout effacé");
    QJsonObject o3 = o;
    retrouver(o3, nullptr, true, dossier.path());
    {
        Moteur m3;
        verifier(m3.depuisJson(o3, dossier.path(), &manquants) && m3.clip(milieu).chemin == video && m3.clip(milieu).entree == avant.entree
                     && ecartImages(rendre(m3, 61), images[1].second) < 1, "clip Motion : projet perdu, la vidéo d'origine revient");
    }
    for (const QString &f : {rendu, r2, r3, refait})
        QDir(QFileInfo(f).absolutePath()).removeRecursively();
}

int main(int argc, char *argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // afficher tout de suite (utile si le programme s'arrête)
    // pas de module « offscreen » : il n'a pas les polices de Windows (lettres en carrés)
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("Pixane");
    QCoreApplication::setApplicationName("Pixane Video essais"); // réglages à part, jamais ceux du logiciel
    std::setlocale(LC_NUMERIC, "C");
    if (QDir(QStringLiteral("D:/dev-pixane/ofx-plugins")).exists()) // plugins OpenFX d'exemple
        qputenv("OFX_PLUGIN_PATH", "D:\\dev-pixane\\ofx-plugins");
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("fin_douce")) {
        Moteur::demarrer();
        // à écouter : PIXANE_ESSAI_CHANSON=<fichier> PIXANE_ESSAI_SORTIE=<dossier> : la chanson coupée à 45 s, fin droite puis fin
        // douce de 11 s avec ses options (vraie séparation par IA) ; montages écrits pour pixane-export
        if (const QString chanson = qEnvironmentVariable("PIXANE_ESSAI_CHANSON"); !chanson.isEmpty()) {
            Moteur m;
            const int id = m.ajouterALaFin(chanson);
            const double ips = m.ips();
            m.rogner(id, false, int(45 * ips));
            Fondu f;
            f.duree = int(11 * ips);
            const QString sortie = qEnvironmentVariable("PIXANE_ESSAI_SORTIE");
            m.reglerFondu(id, false, f);
            m.enregistrerMontage(sortie + QStringLiteral("/1-fondu-droit.mlt"));
            f.courbe = Fondu::DOUCE;
            m.reglerFondu(id, false, f);
            m.enregistrerMontage(sortie + QStringLiteral("/2-fin-douce.mlt"));
            f.sansVoix = f.duree;
            f.resonance = 50;
            f.silence = int(2 * ips);
            m.reglerFondu(id, false, f);
            const QString ref = pistesson::reference(chanson, 0);
            QEventLoop boucle;
            QObject::connect(&Separations::instance(), &Separations::pret, &boucle, &QEventLoop::quit);
            QObject::connect(&Separations::instance(), &Separations::echec, &boucle, &QEventLoop::quit);
            if (!Separations::prete(ref)) {
                Separations::instance().demander(ref);
                boucle.exec();
            }
            verifier(Separations::prete(ref) && m.sonsASeparer().isEmpty(), "vraie séparation prête");
            m.reglerVolume(id, 0.1, {}); // reconstruit le montage avec la musique seule
            verifier(m.enregistrerMontage(sortie + QStringLiteral("/3-fin-douce-options.mlt")), "montage écrit");
            m.pause();
        } else {
            essaiFinDouce();
        }
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        std::fflush(stdout);
        std::_Exit(g_erreurs ? 1 : 0);
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("clip_motion")) { // PIXANE_MOTION=<dossier de Pixane Motion>
        Moteur::demarrer();
        for (int i = 1; i < argc; ++i)
            essaiClipMotion(QDir::fromNativeSeparators(QString::fromLocal8Bit(argv[i])));
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        std::fflush(stdout);
        std::_Exit(g_erreurs ? 1 : 0);
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("fusion")) {
        Moteur::demarrer();
        essaiClipPrincipal(QString::fromLocal8Bit(argv[1])); essaiFusion(QString::fromLocal8Bit(argv[1]));
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        std::fflush(stdout);
        std::_Exit(g_erreurs ? 1 : 0);
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("bornes")) {
        // vidéo (argument 1) plus lente que le montage : plans de 7 images, sombres puis clairs ; coupée à chaque changement
        // de plan, la dernière image d'un clip ne montre jamais le plan suivant, ni la première le plan d'avant
        Moteur::demarrer();
        const double source = argc > 2 ? QString::fromLocal8Bit(argv[2]).toDouble() : 25;
        for (const auto &[num, den, vitesse] : {std::tuple{30000, 1001, 1.0}, {60, 1, 1.0}, {25, 1, 1.0}, {24, 1, 1.0}, {30000, 1001, 0.5}}) {
            Moteur m;
            m.reglerMontage(QSize(320, 180), num, den, false);
            const int id = m.ajouterALaFin(QString::fromLocal8Bit(argv[1]));
            if (vitesse != 1)
                m.reglerVitesse(id, vitesse, false);
            const double ips = double(num) / den;
            const int plans = 14;
            QVector<int> coupes;
            for (int k = 1; k <= plans; ++k)
                coupes << int(std::lround(k * 7 / source * ips / vitesse));
            for (int c : coupes)
                m.couperA(c);
            const auto plan = [](const QImage &i) { return i.isNull() ? -1 : i.pixelColor(i.width() / 2, i.height() / 2).red() > 120 ? 1 : 0; };
            // exportation
            const QString xml = QDir::temp().filePath(QStringLiteral("pixane-bornes.mlt"));
            m.enregistrerMontage(xml);
            Mlt::Profile profil;
            Mlt::Producer p(profil, "xml", xml.toUtf8().constData());
            profil.set_explicit(1);
            const auto rendre = [&](int pos) {
                p.seek(pos);
                std::unique_ptr<Mlt::Frame> f(p.get_frame());
                mlt_image_format format = mlt_image_rgba;
                int l = profil.width(), h = profil.height();
                const uint8_t *o = f->get_image(format, l, h);
                return o ? QImage(o, l, h, l * 4, QImage::Format_RGBX8888).copy() : QImage();
            };
            int faux = 0, fauxSuite = 0, fauxApercu = 0;
            for (int i = 0; i < coupes.size(); ++i) { // dans le désordre : la suivante, puis la précédente
                faux += plan(rendre(coupes[i])) != (i + 1) % 2;
                faux += plan(rendre(coupes[i] - 1)) != i % 2;
            }
            for (int pos = 0; pos < coupes.last(); ++pos) { // à la suite
                const int n = int(std::upper_bound(coupes.cbegin(), coupes.cend(), pos) - coupes.cbegin());
                fauxSuite += plan(rendre(pos)) != n % 2;
            }
            QImage vue;
            QObject::connect(&m, &Moteur::imagePrete, &app, [&](const QImage &i, int) { vue = i; });
            for (int i = 0; i < coupes.size(); ++i)
                for (int d : {0, -1}) {
                    QCoreApplication::processEvents();
                    vue = {};
                    m.allerA(coupes[i] + d);
                    QElapsedTimer t;
                    t.start();
                    while (vue.isNull() && t.elapsed() < 3000)
                        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
                    fauxApercu += plan(vue) != (i + 1 + d) % 2;
                }
            verifier(faux == 0 && fauxSuite == 0 && fauxApercu == 0,
                     qPrintable(QStringLiteral("montage à %1 i/s, vitesse %2 : %3 coupes, images du mauvais plan : %4 au hasard, %5 à la "
                                               "suite, %6 dans l'aperçu").arg(ips, 0, 'f', 2).arg(vitesse).arg(plans).arg(faux).arg(fauxSuite).arg(fauxApercu)));
        }
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        std::fflush(stdout);
        std::_Exit(g_erreurs ? 1 : 0);
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("photo")) {
        Moteur::demarrer();
        essaiPhotos();
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        std::_Exit(g_erreurs ? 1 : 0);
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("nettete")) {
        Moteur::demarrer();
        essaiNettete();
        std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
        std::_Exit(g_erreurs ? 1 : 0);
    }
    // lecture d'un montage 4K selon la qualité : vidéo (argument 1) et titre par-dessus (PIXANE_ESSAI_TITRE) ; images montrées
    // par seconde, taille de l'aperçu calculé, place et durée du calcul
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("qualite")) {
        Moteur::demarrer();
        Moteur m;
        m.ajouterALaFin(QString::fromLocal8Bit(argv[1]));
        m.poser(qEnvironmentVariable("PIXANE_ESSAI_TITRE"), 0, m.ajouterPiste(true));
        auto lire = [&](const char *nom) {
            int images = 0;
            QImage im;
            auto lien = QObject::connect(&m, &Moteur::imagePrete, [&](const QImage &i, int p) { ++images; if (p <= 70) im = i; });
            m.allerA(0);
            m.lire();
            QElapsedTimer t;
            t.start();
            while (t.elapsed() < 6000 && m.position() < m.longueurMorceau() * 2 - 5)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            const double s = t.elapsed() / 1000.0;
            m.pause();
            QObject::disconnect(lien);
            std::printf("%s : %.1f images/s montrees (montage a %.2f), position %d en %.1f s, image %dx%d\n", nom, images / s, m.ips(),
                        m.position(), s, im.width(), im.height());
            im.save(QDir::temp().filePath(QStringLiteral("pixane-qualite-%1.png").arg(QLatin1String(nom))));
        };
        for (const auto &[q, nom] : {std::pair{0, "automatique"}, {1, "pleine"}}) {
            m.reglerQualiteApercu(q);
            if (q)
                lire("pleine-avant-calcul");
            CacheApercu cache(&m);
            QElapsedTimer t;
            t.start();
            cache.demarrer();
            while (m.morceauxPrets().count(true) < 2 && t.elapsed() < 120000)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            const qint64 ms = t.elapsed();
            cache.arreter();
            const QSize z = m.tailleApercuCalcule();
            std::printf("%s : apercu calcule %dx%d, 2 passages de 4 s en %.1f s, %.1f Mo par passage\n", nom, z.width(), z.height(), ms / 1000.0,
                        QFileInfo(m.fichierMorceau(0)).size() / 1048576.0);
            lire(nom);
        }
        std::fflush(stdout);
        std::_Exit(0);
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("son_croise")) { // recherche : fondu croisé du son
        Moteur::demarrer();
        Moteur m;
        const QString video = QString::fromLocal8Bit(argv[1]);
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        const int sa = m.lies(a).last(), sb = m.lies(b).last();
        const int coupe = m.clip(sa).fin();
        auto ligne = [&](const char *nom) {
            std::printf("%-10s", nom);
            const std::vector<double> v = volumesSuite(m, coupe - 40, coupe + 30);
            for (int d = -30; d <= 30; d += 10)
                std::printf(" %+d:%.4f", d, v[size_t(d + 40)]);
            std::printf("%c", 10);
        };
        ligne("aucune");
        const int t = m.ajouterTransition(sa, sb, QStringLiteral("fondu"), 50);
        ligne("gain");
        m.modifierTransition(t, QStringLiteral("puissance"), 50);
        std::printf("genre %s, debut %d, duree %d%c", qPrintable(m.transition(t)->genre), m.transition(t)->debut,
                    m.transition(t)->dureeEffective, 10);
        ligne("puissance");
        m.enregistrerMontage(QDir::temp().filePath(QStringLiteral("pixane-son-croise.mlt")));
        return 0;
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("vitesse")) { // vitesse de l'aperçu d'un projet (mesure)
    QFile f(qEnvironmentVariable("PIXANE_ESSAI_PROJET"));
    f.open(QIODevice::ReadOnly);
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    Moteur::demarrer();
    std::puts("lecture");
    std::fflush(stdout);
    Moteur m;
    std::puts("moteur pret");
    std::fflush(stdout);
    if (const QString v = qEnvironmentVariable("PIXANE_ESSAI_VIDEO"); !v.isEmpty()) { // une vidéo, avec un flou (0 à 100)
        const int id = m.ajouterALaFin(v);
        Effets e = m.clip(id).effets;
        e.flou = qEnvironmentVariableIntValue("PIXANE_ESSAI_FLOU");
        m.reglerEffets(id, e);
    } else {
        m.depuisJson(o.value("montage").toObject(), QFileInfo(f).absolutePath());
    }
    const QString xml = qEnvironmentVariableIsEmpty("PIXANE_ESSAI_XML") ? QDir::temp().filePath(QStringLiteral("pixane-essai-vitesse.mlt")) : qEnvironmentVariable("PIXANE_ESSAI_XML");
    if (const QString d = qEnvironmentVariable("PIXANE_ESSAI_PROXYS"); !d.isEmpty()) { // copies allégées existantes
        for (const ClipPose &c : m.clips())
            if (const QString p = d + QLatin1Char('/') + dossiers::empreinte(c.chemin) + QStringLiteral(".mkv"); QFile::exists(p)) {
                m.ajouterProxy(c.chemin, p);
                std::puts(qPrintable(QStringLiteral("copie allegee : ") + QFileInfo(p).fileName()));
            }
        m.setProxysActifs(true);
    }
    std::printf("montage lu : %d clips", int(m.clips().size()));
    std::puts("");
    std::fflush(stdout);
    if (qEnvironmentVariableIsEmpty("PIXANE_ESSAI_XML"))
        m.enregistrerMontage(xml);
    std::puts("xml ecrit");
    std::fflush(stdout);
    const int depart = qEnvironmentVariableIntValue("PIXANE_ESSAI_DEPART"), n = qEnvironmentVariableIntValue("PIXANE_ESSAI_NOMBRE");
    if (const QString img = qEnvironmentVariable("PIXANE_ESSAI_IMAGE"); !img.isEmpty()) { // une image du montage
        m.allerA(depart);
        rendre(m, depart).save(img);
        return 0;
    }
    struct Essai { int largeur, hauteur, temps_reel; };
    const Essai essais[] = {{0, 0, 1}, {1920, 0, 1}, {1280, 0, 1}, {0, 0, -4}, {1920, 0, -4}, {1280, 0, -4}};
    for (const Essai &e : essais) {
        if (qEnvironmentVariableIsSet("PIXANE_ESSAI_RAPIDE") && !(e.largeur == 0 && e.temps_reel == -4))
            continue; // seulement : pleine taille, 4 cœurs
        Mlt::Profile profil;
        const QString seul = qEnvironmentVariable("PIXANE_ESSAI_FICHIER"); // un fichier seul (décodage)
        Mlt::Producer p(profil, seul.isEmpty() ? "xml" : "avformat", (seul.isEmpty() ? xml : seul).toUtf8().constData());
        if (!seul.isEmpty()) {
            // video_index : choisi par MLT (dans un .mkv, le flux 0 est souvent le son)
            p.set("audio_index", -1);
            if (qEnvironmentVariableIsSet("PIXANE_ESSAI_THREADS"))
                p.set("threads", qEnvironmentVariableIntValue("PIXANE_ESSAI_THREADS"));
            profil.from_producer(p);
            std::printf("fichier : %s, %d images, %dx%d, %s\n", p.is_valid() ? "ouvert" : "NON OUVERT", p.get_length(),
                        profil.width(), profil.height(), p.get("meta.media.0.codec.name"));
        }
        profil.set_explicit(1);
        const int L = e.largeur ? e.largeur : profil.width();
        const int H = e.largeur ? (L * profil.height() / profil.width()) & ~1 : profil.height();
        p.set_in_and_out(depart, depart + n - 1);
        if (e.temps_reel == 1) { // chaque image calculée, une par une (débit réel, sans images sautées)
            QElapsedTimer t;
            t.start();
            p.seek(0);
            for (int i = 0; i < n; ++i) {
                std::unique_ptr<Mlt::Frame> fr(p.get_frame());
                mlt_image_format fmt = qEnvironmentVariableIsSet("PIXANE_ESSAI_YUV") ? mlt_image_yuv420p : mlt_image_rgba;
                int l = L, h = H;
                fr->set("consumer.rescale", "bilinear");
                fr->get_image(fmt, l, h);
                mlt_audio_format fa = mlt_audio_s16;
                int frequence = 48000, canaux = 2, echantillons = 1602;
                fr->get_audio(fa, frequence, canaux, echantillons);
                p.seek(i + 1);
            }
            std::printf("%4dx%-4d une par une : %.1f images/s\n", L, H, n / (t.elapsed() / 1000.0));
            std::fflush(stdout);
            continue;
        }
        Mlt::Consumer c(profil, "null");
        c.set("width", L);
        c.set("height", H);
        c.set("real_time", e.temps_reel);
        c.set("mlt_image_format", "rgba");
        c.set("rescale", "bilinear");
        c.set("terminate_on_pause", 1);
        c.connect(p);
        QElapsedTimer t;
        t.start();
        c.start();
        while (!c.is_stopped())
            QThread::msleep(20);
        const double s = t.elapsed() / 1000.0;
        std::printf("%4dx%-4d coeurs %d : %.1f images/s\n", L, H, e.temps_reel < 0 ? -e.temps_reel : 1, n / s);
        std::fflush(stdout);
    }
        return 0;
    }
    // banc de mesure de l'aperçu : une vidéo (PIXANE_ESSAI_VIDEO) dans les situations courantes d'un montage, chacune
    // calculée comme en lecture (4 fils, pleine taille, RGBA). PIXANE_ESSAI_BANC=<mots> : seulement celles-là.
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("banc")) {
        Moteur::demarrer();
        const QString video = qEnvironmentVariable("PIXANE_ESSAI_VIDEO");
        const int depart = qEnvironmentVariable("PIXANE_ESSAI_DEPART", "300").toInt();
        const int n = qEnvironmentVariable("PIXANE_ESSAI_NOMBRE", "150").toInt();
        const int reel = -qEnvironmentVariable("PIXANE_ESSAI_THREADS", "4").toInt();
        const QStringList voulus = qEnvironmentVariable("PIXANE_ESSAI_BANC").split(QLatin1Char(','), Qt::SkipEmptyParts);
        struct Cas {
            const char *nom;
            std::function<void(Moteur &, int)> regler; // montage avec la vidéo posée sur V1 (id)
        };
        auto effets = [](const std::function<void(Effets &)> &f) {
            return [f](Moteur &m, int id) {
                Effets e = m.clip(id).effets;
                f(e);
                m.reglerEffets(id, e);
            };
        };
        auto dessus = [&](const std::function<void(Effets &)> &f) {
            return [&, f](Moteur &m, int id) {
                int piste = -1;
                for (const ClipPose &c : m.clips())
                    if (c.id == id)
                        piste = c.piste;
                const int v2 = m.ajouterPiste(true);
                const int b = m.poser(video, 0, v2);
                if (!b)
                    std::printf("(piste %d : clip du dessus non pose) ", piste);
                Effets e = m.clip(b).effets;
                f(e);
                m.reglerEffets(b, e);
            };
        };
        const Cas cas[] = {
            {"seul", [](Moteur &, int) {}},
            {"couleurs", effets([](Effets &e) { e.luminosite = 10; e.contraste = 15; e.saturation = 120; })},
            {"zoom", effets([](Effets &e) { e.zoom = 120; })},
            {"kenburns", effets([](Effets &e) { e.anime = true; e.zoomFin = 115; e.xFin = 3; })},
            {"rotation", effets([](Effets &e) { e.rotation = 3; e.zoom = 110; })},
            {"flou", effets([](Effets &e) { e.flou = 60; })},
            {"nettete", effets([](Effets &e) { e.nettete = 50; })},
            {"vignette", effets([](Effets &e) { e.vignette = 50; })},
            {"grain", effets([](Effets &e) { e.grain = 40; })},
            {"recadre", effets([](Effets &e) { e.gauche = e.droite = 12; })},
            {"opacite", effets([](Effets &e) { e.opacite = 70; })},
            {"titre", [](Moteur &m, int) {
                 Titre t = titres::parDefaut(QStringLiteral("centre"));
                 t.texte = QStringLiteral("Vacances en famille");
                 m.ajouterTitre(t, 310);
             }},
            {"petit", dessus([](Effets &e) { e.zoom = 35; e.x = 28; e.y = 28; })},
            {"fondflou", [&](Moteur &m, int id) {
                 Effets e = m.clip(id).effets;
                 e.flou = 100;
                 e.zoom = 140;
                 m.reglerEffets(id, e);
                 dessus([](Effets &d) { d.gauche = d.droite = 12; })(m, id);
             }},
            {"fusion", dessus([](Effets &e) { e.fusion = 2; e.opacite = 60; })},
        };
        for (const Cas &c : cas) {
            if (!voulus.isEmpty() && !voulus.contains(QLatin1String(c.nom)))
                continue;
            const QString xml = QDir::temp().filePath(QStringLiteral("pixane-banc.mlt"));
            QElapsedTimer ouverture;
            ouverture.start();
            {
                Moteur m;
                const int id = m.ajouterALaFin(video);
                c.regler(m, id);
                m.enregistrerMontage(xml);
            }
            Mlt::Profile profil;
            Mlt::Producer p(profil, "xml", xml.toUtf8().constData());
            profil.set_explicit(1);
            const double sOuverture = ouverture.elapsed() / 1000.0;
            p.set_in_and_out(depart, depart + n - 1);
            Mlt::Consumer sortie(profil, "null");
            sortie.set("real_time", reel);
            sortie.set("mlt_image_format", "rgba");
            sortie.set("rescale", "bilinear");
            sortie.set("terminate_on_pause", 1);
            sortie.connect(p);
            auto processeur = [] { // secondes de calcul, tous cœurs additionnés
                FILETIME a, b, k, u;
                GetProcessTimes(GetCurrentProcess(), &a, &b, &k, &u);
                auto v = [](const FILETIME &f) { return (quint64(f.dwHighDateTime) << 32 | f.dwLowDateTime) / 1e7; };
                return v(k) + v(u);
            };
            QElapsedTimer t;
            t.start();
            const double cpu = processeur();
            sortie.start();
            while (!sortie.is_stopped())
                QThread::msleep(5);
            const double s = t.elapsed() / 1000.0, calcul = processeur() - cpu;
            if (const QString d = qEnvironmentVariable("PIXANE_ESSAI_IMAGE"); !d.isEmpty()) { // image témoin (comparaisons)
                p.seek(n / 2);
                std::unique_ptr<Mlt::Frame> fr(p.get_frame());
                mlt_image_format f = mlt_image_rgba;
                int l = profil.width(), h = profil.height();
                fr->set("consumer.rescale", "bilinear");
                if (const uint8_t *o = fr->get_image(f, l, h))
                    QImage(o, l, h, l * 4, QImage::Format_RGBA8888).save(d + QLatin1Char('/') + QLatin1String(c.nom) + QStringLiteral(".png"));
            }
            PROCESS_MEMORY_COUNTERS mem{};
            GetProcessMemoryInfo(GetCurrentProcess(), &mem, sizeof mem);
            std::printf("%-10s %dx%d %.1f i/s (video %.2f i/s), calcul %.0f ms par image, ouverture %.1f s, memoire %d Mo\n", c.nom, profil.width(),
                        profil.height(), n / s, profil.fps(), calcul * 1000 / n, sOuverture, int(mem.WorkingSetSize >> 20));
            std::fflush(stdout);
        }
        return 0;
    }
    if (qEnvironmentVariable("PIXANE_ESSAI_SEUL") == QLatin1String("telechargement")) { // téléchargement seul
        modelesia::Modele petit;
        for (const auto &m : traduction::modeles(traduction::chemin("de", "en")))
            if (m.fichier.endsWith("config.json"))
                petit = m;
        if (!qEnvironmentVariableIsEmpty("PIXANE_ESSAI_URL")) { // autre adresse (recherche d'une panne du réseau)
            petit.url = qEnvironmentVariable("PIXANE_ESSAI_URL");
            petit.empreinte.clear();
            petit.taille = qEnvironmentVariableIntValue("PIXANE_ESSAI_TAILLE");
        }
        const bool avant = modelesia::installe(petit);
        TelechargementModele t(petit);
        bool ok = false;
        QString err;
        QEventLoop boucle;
        QObject::connect(&t, &TelechargementModele::fini, [&](bool r, const QString &e) { ok = r; err = e; boucle.quit(); });
        t.demarrer();
        if (t.enCours())
            boucle.exec();
        std::printf("%s %s %s\n", ok && modelesia::installe(petit) ? "OK" : "ERREUR", qPrintable(modelesia::chemin(petit)), qPrintable(err));
        if (!avant)
            QFile::remove(modelesia::chemin(petit));
        return ok ? 0 : 1;
    }
    if (argc < 2) {
        std::printf("usage : essai_montage <video>\n");
        return 2;
    }
    verifier(Moteur::demarrer(), "démarrer MLT");
    // à la demande : PIXANE_ESSAI_BLOCAGE=<nombre> : lecture, pause et modifications du montage en lecture, au hasard,
    // autant de fois ; un chien de garde arrête tout si plus rien n'avance pendant 20 s (blocage du 09/12/2026)
    if (const int tours = qEnvironmentVariableIntValue("PIXANE_ESSAI_BLOCAGE"); tours > 0) {
        std::atomic<int> battement{0};
        std::atomic<bool> fini{false};
        std::thread garde([&] {
            int vu = -1;
            QElapsedTimer t;
            t.start();
            while (!fini) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                if (battement != vu) {
                    vu = battement;
                    t.restart();
                } else if (t.elapsed() > 20000) {
                    std::printf("ERREUR : BLOQUÉ au tour %d (plus rien depuis 20 s)\n", vu);
                    std::fflush(stdout);
                    std::_Exit(3);
                }
            }
        });
        Moteur m;
        const int a = m.ajouterALaFin(QString::fromLocal8Bit(argv[1]));
        verifier(a != 0 && m.duree() > 100, "blocage : vidéo posée");
        std::mt19937 hasard(12345);
        auto attendre = [&](int ms) {
            QElapsedTimer t;
            t.start();
            while (t.elapsed() < ms)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        };
        const char *noms[] = {"pause", "lire", "déplacer", "couper", "annuler", "aller", "lire / pause vite"};
        int compte[7] = {};
        for (int i = 0; i < tours; ++i) {
            if (!m.enLecture())
                m.lire();
            attendre(int(hasard() % 250));
            const int action = int(hasard() % 7);
            ++compte[action];
            switch (action) {
            case 0: m.pause(); break;
            case 1: m.lire(); break;
            case 2: if (!m.clips().isEmpty()) m.deplacer(m.clips().first().id, int(hasard() % 50)); break;
            case 3: m.couperA(int(50 + hasard() % std::max(1, m.duree() - 100))); break;
            case 4: m.annuler(); break;
            case 5: m.allerA(int(hasard() % std::max(1, m.duree()))); break;
            case 6:
                for (int k = 0; k < 5; ++k) {
                    m.lireOuPause();
                    attendre(int(hasard() % 40));
                }
                break;
            }
            ++battement;
            if (i % 50 == 49)
                std::printf("        %d tours\n", i + 1);
        }
        m.pause();
        fini = true;
        garde.join();
        std::printf("        actions :");
        for (int k = 0; k < 7; ++k)
            std::printf(" %s %d,", noms[k], compte[k]);
        std::printf("\n");
        verifier(true, qPrintable(QStringLiteral("blocage : %1 tours sans blocage").arg(tours)));
        return g_erreurs ? 1 : 0;
    }
    { // zoom qui suit la souris : clics à 2 s et 3 s (un seul zoom), puis à 12 s ; souris en haut à gauche puis à droite
        const QString v = QDir::temp().filePath(QStringLiteral("pixane-essai-zoom.mkv"));
        QFile f(zoomsouris::fichier(v));
        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream t(&f);
            t << "taille 1920 1080\n";
            for (int ms = 0; ms <= 15000; ms += 33) {
                const bool clic = (ms >= 2000 && ms < 2100) || (ms >= 3000 && ms < 3100) || (ms >= 12000 && ms < 12100);
                t << ms << ' ' << (ms < 8000 ? 100 : 1800) << ' ' << (ms < 8000 ? 80 : 1000) << ' ' << (clic ? 1 : 0) << '\n';
            }
        }
        f.close();
        verifier(zoomsouris::clics(v) == 3 && zoomsouris::disponible(v), "zoom souris : 3 clics lus");
        const auto k = zoomsouris::cles(v, 30, 30 * 15, 200);
        const Cles z = k.value(QStringLiteral("zoom")), x = k.value(QStringLiteral("x")), y = k.value(QStringLiteral("y"));
        int pleins = 0;
        for (const Cle &c : z)
            pleins += c.valeur > 199;
        verifier(z.size() >= 6 && z.size() == x.size() && x.size() == y.size(), "zoom souris : images clés de zoom, x, y");
        verifier(std::abs(cles::valeur(z, 60, 0) - 200) < 1e-6, "zoom souris : agrandi au premier clic");
        verifier(cles::valeur(z, 30 * 8, 0) < 100.5, "zoom souris : revenu à l'image entière entre les deux groupes");
        // en haut à gauche : décalage le plus grand possible sans montrer de bord ((200 - 100) / 2 = 50)
        verifier(std::abs(cles::valeur(x, 60, 0) - 50) < 1e-6 && std::abs(cles::valeur(y, 60, 0) - 50) < 1e-6,
                 "zoom souris : coin en haut à gauche, sans bord visible");
        verifier(cles::valeur(x, 30 * 12, 0) < -40 && cles::valeur(y, 30 * 12, 0) < -40, "zoom souris : suit la souris en bas à droite");
        verifier(pleins >= 4, "zoom souris : zoom tenu pendant les clics");
        QFile::remove(zoomsouris::fichier(v));
    }
    // à la demande : PIXANE_ESSAI_MODELE=<id du modèle>|<image .png> : planche de 8 instants du modèle sur un fond gris
    if (const QStringList a = qEnvironmentVariable("PIXANE_ESSAI_MODELE").split(QLatin1Char('|')); a.size() == 2) {
        for (const auto &e : modeles::tous()) {
            if (e.id != a[0])
                continue;
            const QSize taille(640, 360);
            QImage planche(taille.width() * 4, taille.height() * 2, QImage::Format_ARGB32_Premultiplied);
            QPainter p(&planche);
            const double total = modeles::secondes(e.titre) * 25, sortie = modeles::dureeSortie(e.titre);
            for (int k = 0; k < 8; ++k) {
                const double f = total * k / 7.0, s = f - (total - sortie);
                QImage fond(taille, QImage::Format_ARGB32_Premultiplied);
                fond.fill(QColor(70, 90, 110));
                QPainter pf(&fond);
                pf.drawImage(0, 0, modeles::dessiner(e.titre, taille, f, s >= 0 ? s : -1));
                pf.setPen(Qt::white);
                pf.drawText(8, 20, QString::number(f / 25, 'f', 2) + QStringLiteral(" s"));
                pf.end();
                p.drawImage((k % 4) * taille.width(), (k / 4) * taille.height(), fond);
            }
            p.end();
            const bool ok = planche.save(a[1]);
            std::printf("modèle %s : %s\n", qPrintable(a[0]), ok ? "planche écrite" : "écriture impossible");
            return ok ? 0 : 1;
        }
        std::printf("modèle %s introuvable\n", qPrintable(a[0]));
        return 1;
    }
    // à la demande : PIXANE_ESSAI_EFFETS=<dossier> PIXANE_ESSAI_LOGO=<image> : une vidéo par arrivée et par effet des titres
    // (texte et logo), et une vidéo par famille, exportées comme par le logiciel
    if (const QString dossier = qEnvironmentVariable("PIXANE_ESSAI_EFFETS"); !dossier.isEmpty()) {
        const QByteArray png = titres::logoPng(QImage(qEnvironmentVariable("PIXANE_ESSAI_LOGO")));
        struct Vue {
            QString nom;
            Titre t;
        };
        struct Famille {
            QString nom;
            QVector<Vue> vues;
        };
        Titre simple = titres::parDefaut(QStringLiteral("centre"));
        simple.texte = QStringLiteral("Vacances d'été");
        simple.taille = 130;
        simple.entree = simple.sortie = QStringLiteral("fondu");
        Titre nomFonction;
        for (const auto &e : modeles::tous())
            if (e.id == QLatin1String("pixane.nom-fonction"))
                nomFonction = e.titre;
        modeles::reglerTexte(nomFonction, QStringLiteral("nom"), QStringLiteral("Camille Martin"));
        modeles::reglerTexte(nomFonction, QStringLiteral("fonction"), QStringLiteral("Photographe, Bruxelles"));
        for (const auto &ch : modeles::champs(nomFonction))
            if (ch.genre == modeles::Champ::Logo)
                modeles::reglerLogo(nomFonction, ch.cle, png);
        Titre bandeau = titres::parDefaut(QStringLiteral("clip"));
        bandeau.texte = QStringLiteral("Belle soirée");
        bandeau.sousTexte = QStringLiteral("Les Voisins");
        bandeau.logo = png;
        QVector<Famille> familles(6);
        familles[0].nom = QStringLiteral("1 Titre simple - arrivées et sorties");
        for (const auto &a : titres::animations())
            if (a.cle != QLatin1String("aucune")) {
                Titre t = simple;
                t.entree = t.sortie = a.cle;
                familles[0].vues << Vue{a.nom, t};
            }
        familles[1].nom = QStringLiteral("2 Titre simple - effets du texte");
        for (int f = 0; f < 2; ++f) { // modèle, bandeau : les textes
            Famille &q = familles[2 + f];
            q.nom = f ? QStringLiteral("4 Bandeau artiste et titre - texte") : QStringLiteral("3 Nom et fonction - texte");
            for (const auto &a : titres::arriveesTexte()) {
                Titre t = f ? bandeau : nomFonction;
                t.arriveeTexte = a.cle;
                q.vues << Vue{QStringLiteral("Arrivée - ") + a.nom, t};
            }
        }
        for (const auto &e : titres::effetsTexte()) {
            if (e.cle.isEmpty())
                continue;
            for (int f = 1; f < 4; ++f) {
                Titre t = f == 1 ? simple : f == 2 ? nomFonction : bandeau;
                t.effetTexte = e.cle;
                familles[f].vues << Vue{f == 1 ? e.nom : QStringLiteral("Effet - ") + e.nom, t};
            }
        }
        familles[4].nom = QStringLiteral("5 Logo - arrivées");
        for (const auto &a : titres::arriveesLogo()) {
            Titre t = nomFonction;
            t.arriveeLogo = a.cle;
            familles[4].vues << Vue{a.nom, t};
        }
        familles[5].nom = QStringLiteral("6 Logo - effets");
        for (const auto &e : titres::effetsLogo()) {
            Titre t = nomFonction;
            t.effetLogo = e.cle;
            familles[5].vues << Vue{e.nom, t};
        }
        QTemporaryDir travail;
        auto propre = [](QString n) { return n.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("-")); };
        int rates = 0, faites = 0;
        auto exporter = [&](const QVector<Vue> &vues, const QString &fichier, double secondes) {
            if (QFileInfo::exists(QDir(dossier).filePath(fichier + QStringLiteral(".mp4")))) // déjà faite (effacer pour refaire)
                return;
            Moteur m;
            const int n = int(secondes * 25);
            for (int i = 0; i < vues.size(); ++i) { // fond uni avec le nom de l'effet
                QImage fond(1920, 1080, QImage::Format_RGB32);
                QPainter p(&fond);
                QLinearGradient g(0, 0, 1920, 1080);
                g.setColorAt(0, QColor(0x3A, 0x46, 0x58));
                g.setColorAt(1, QColor(0x20, 0x26, 0x32));
                p.fillRect(fond.rect(), g);
                QFont police(QStringLiteral("Segoe UI"));
                police.setPixelSize(40);
                p.setFont(police);
                p.setPen(QColor(255, 255, 255, 190));
                p.drawText(QRect(0, 50, 1920, 70), Qt::AlignCenter, vues[i].nom);
                p.end();
                const QString f = travail.filePath(QStringLiteral("fond-%1-%2.png").arg(faites).arg(i));
                fond.save(f);
                const int id = m.ajouterALaFin(f);
                m.rogner(id, false, (i + 1) * n);
                const int it = m.ajouterTitre(vues[i].t, i * n);
                m.rogner(it, false, (i + 1) * n);
                if (m.clip(id).duree() != n || m.clip(it).debut != i * n || m.clip(it).duree() != n || std::abs(m.ips() - 25) > 0.01)
                    ++rates, std::printf("durée : %s, fond %d, titre %d + %d, %.2f i/s\n", qPrintable(vues[i].nom), m.clip(id).duree(),
                                         m.clip(it).debut, m.clip(it).duree(), m.ips());
            }
            const QString xml = travail.filePath(QStringLiteral("m.mlt")), sortie = QDir(dossier).filePath(fichier + QStringLiteral(".mp4"));
            QDir().mkpath(QFileInfo(sortie).path());
            m.enregistrerMontage(xml);
            const int code = QProcess::execute(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                                               {xml, sortie, QStringLiteral("f=mp4"), QStringLiteral("vcodec=h264_nvenc"), QStringLiteral("vb=14M"),
                                                QStringLiteral("pix_fmt=yuv420p"), QStringLiteral("an=1"), QStringLiteral("movflags=+faststart")});
            const bool ok = code == 0 && QFileInfo(sortie).size() > 10000;
            rates += !ok;
            ++faites;
            std::printf("%s %s\n", ok ? "ok" : "ÉCHEC", qPrintable(fichier));
            std::fflush(stdout);
            m.pause();
        };
        for (const Famille &f : std::as_const(familles)) {
            const double secondes = f.nom.startsWith(QLatin1Char('1')) ? 4.5 : 7;
            exporter(f.vues, f.nom + QStringLiteral(" (tout)"), secondes);
            for (int i = 0; i < f.vues.size(); ++i)
                exporter({f.vues[i]}, f.nom + QStringLiteral("/%1 ").arg(i + 1, 2, 10, QLatin1Char('0')) + propre(f.vues[i].nom), secondes);
        }
        std::printf("%d vidéos, %d problème(s)\n", faites, rates);
        return rates;
    }
    // essai à la demande sur une vraie chanson : PIXANE_ESSAI_CHANSON=<fichier> PIXANE_ESSAI_SORTIE=<dossier>
    // (karaoké : sous-titres automatiques, puis images de quelques sous-titres pendant qu'ils sont chantés)
    if (const QString chanson = qEnvironmentVariable("PIXANE_ESSAI_CHANSON"); !chanson.isEmpty()) {
        const QString sortie = qEnvironmentVariable("PIXANE_ESSAI_SORTIE");
        Moteur mp;
        mp.ajouterALaFin(chanson);
        Transcription tr;
        QVector<SousTitre> st;
        QEventLoop boucle;
        QObject::connect(&tr, &Transcription::fini, &boucle, [&](const QVector<SousTitre> &s, const QString &) {
            st = s;
            boucle.quit();
        });
        QObject::connect(&tr, &Transcription::echec, &boucle, [&](const QString &e) {
            std::printf("échec : %s\n", qPrintable(e));
            boucle.quit();
        });
        QElapsedTimer chrono;
        chrono.start();
        if (tr.demarrer(mp, QStringLiteral("auto"), 84))
            boucle.exec();
        std::printf("%lld sous-titres en %lld ms\n", qlonglong(st.size()), chrono.elapsed());
        const double ips = mp.ips();
        int image = 0;
        for (int i = 0; i < st.size(); ++i) {
            const SousTitre &s = st[i];
            QString mots;
            for (const QPoint &m : s.mots)
                mots += QStringLiteral("%1 ").arg(m.x() / ips, 0, 'f', 2);
            std::printf("[%.2f-%.2f] %s\n      mots à : %s\n", s.debut / ips, s.fin / ips, qPrintable(s.texte),
                        qPrintable(mots));
            if (i % 8 == 4 && image < 4 && !sortie.isEmpty()) { // quelques sous-titres, au milieu de leur durée
                Titre t = titres::parDefaut(QStringLiteral("legende"));
                t.karaoke = true;
                t.texte = s.texte;
                for (const QPoint &m : s.mots)
                    t.mots << m - QPoint(s.debut, s.debut);
                QImage fond(960, 540, QImage::Format_ARGB32_Premultiplied);
                fond.fill(QColor(30, 34, 44));
                QPainter p(&fond);
                const int milieu = (s.fin - s.debut) / 2;
                p.drawImage(0, 0, titres::apercu(t, fond.size(), ips, s.fin - s.debut, milieu));
                p.setPen(Qt::white);
                p.drawText(10, 20, QStringLiteral("%1 s").arg((s.debut + milieu) / ips, 0, 'f', 2));
                p.end();
                fond.save(QDir(sortie).filePath(QStringLiteral("karaoke-%1.png").arg(image++)));
            }
        }
        mp.pause();
        Moteur::arreter();
        return 0;
    }
    const QString video = QString::fromLocal8Bit(argv[1]);
    QJsonObject projetVolume; // montage avec des points de volume (relu plus bas)
    QMap<int, double> pointsVolume;
    int idSonVolume = 0;
    { // images clés d'un effet ajouté (pile) : postériser 16 niveaux jusqu'à l'image 100, puis 2
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const QImage net10 = rendre(m, 10), net100 = rendre(m, 100);
        Effets e = m.clip(a).effets;
        e.pile << EffetAjoute{QStringLiteral("posteriser"), {16}, true};
        Cles c;
        c.insert(m.clip(a).entree, Cle{16, 4}); // garde 16 jusqu'à la clé suivante
        c.insert(m.clip(a).entree + 100, Cle{2, 1});
        e.cles.insert(cles::pile(0, 0), c);
        verifier(m.reglerEffets(a, e), "effet ajouté avec images clés");
        auto ecart = [](const QImage &x, const QImage &y) {
            if (x.isNull() || x.size() != y.size())
                return 999.0;
            const QImage u = x.convertToFormat(QImage::Format_RGB32), v = y.convertToFormat(QImage::Format_RGB32);
            double t = 0;
            for (int j = 0; j < u.height(); j += 2)
                for (int i = 0; i < u.width(); i += 2) {
                    const QRgb p = u.pixel(i, j), q = v.pixel(i, j);
                    t += std::abs(qGray(p) - qGray(q));
                }
            return t / ((u.width() / 2) * (u.height() / 2));
        };
        const double e10 = ecart(rendre(m, 10), net10), e100 = ecart(rendre(m, 100), net100);
        std::printf("        écart image 10 : %.2f, image 100 : %.2f%c", e10, e100, 10);
        verifier(e10 < 3.0 && e100 > e10 + 5.0, "images clés de l'effet ajouté : presque intact à l'image 10, postérisé à l'image 100");
        const QJsonObject proj = m.versJson(QDir::tempPath());
        Moteur m2;
        verifier(m2.depuisJson(proj, QDir::tempPath()) && m2.clips().first().effets.cles.value(cles::pile(0, 0)).size() == 2,
                 "images clés de l'effet ajouté : relues depuis le projet");
    }
    { // groupe E : effets du son et forme des fondus du son
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const int son = m.lies(a).last();
        const double avant = volume(m, 60);
        const std::vector<float> brut = echantillons(m, 60);
        for (const char *id : {"son_telephone", "son_abime", "son_graves", "son_echo", "son_salle", "son_compresseur"}) {
            Effets e = m.clip(son).effets;
            e.pile.clear();
            EffetAjoute x;
            x.id = QString::fromLatin1(id);
            for (double v : effets::valeursParDefaut(id))
                x.valeurs << v;
            e.pile << x;
            verifier(m.reglerEffets(son, e), qPrintable(QStringLiteral("effet du son %1 posé").arg(id)));
            const double apres = volume(m, 60);
            const std::vector<float> ech = echantillons(m, 60);
            double ecart = 0;
            for (size_t i = 0; i < ech.size() && i < brut.size(); ++i)
                ecart += std::abs(ech[i] - brut[i]);
            ecart /= std::max<size_t>(1, ech.size());
            std::printf("        %s : niveau %.4f (avant %.4f), écart %.4f%c", id, apres, avant, ecart, 10);
            verifier(apres > 0.0005 && ech.size() == brut.size() && ecart > avant * 0.02,
                     qPrintable(QStringLiteral("effet du son %1 : le son change").arg(id)));
        }
        const QJsonObject proj = m.versJson(QDir::tempPath());
        Moteur m2;
        verifier(m2.depuisJson(proj, QDir::tempPath()) && m2.clip(son).effets.pile.size() == 1,
                 "effets du son : relus depuis le projet");
        Effets vide = m.clip(son).effets;
        vide.pile.clear();
        m.reglerEffets(son, vide);
        // fondu d'ouverture de 4 s : au quart, la puissance constante est plus forte que le linéaire
        const int ips = int(std::lround(m.ips()));
        Fondu f;
        f.duree = 4 * ips;
        m.reglerFondu(son, true, f);
        const double lin = volume(m, ips);
        f.courbe = 1;
        m.reglerFondu(son, true, f);
        const double doux = volume(m, ips);
        f.courbe = 2;
        m.reglerFondu(son, true, f);
        const double expo = volume(m, ips);
        std::printf("        fondu au quart : linéaire %.4f, puissance constante %.4f, exponentiel %.4f%c", lin, doux, expo, 10);
        verifier(doux > lin * 1.2 && expo < lin, "fondu du son : formes différentes (doux > linéaire > exponentiel)");
        Moteur m3;
        verifier(m3.depuisJson(m.versJson(QDir::tempPath()), QDir::tempPath()) && m3.clip(son).ouverture.courbe == 2,
                 "forme du fondu relue depuis le projet");
    }
    { // groupe E : fondus « flou » et « brûlure de film »
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const ClipPose c = m.clip(a);
        auto detail = [](const QImage &i) {
            double s = 0;
            int n = 0;
            for (int y = i.height() / 4; y < i.height() * 3 / 4; y += 3)
                for (int x = i.width() / 4; x < i.width() * 3 / 4; x += 3, ++n)
                    s += std::abs(qGray(i.pixel(x, y)) - qGray(i.pixel(x + 1, y)));
            return n ? s / n : 0.0;
        };
        auto clarte = [](const QImage &i) {
            double s = 0;
            int n = 0;
            for (int y = 0; y < i.height(); y += 7)
                for (int x = 0; x < i.width(); x += 7, ++n)
                    s += qGray(i.pixel(x, y));
            return n ? s / n : 0.0;
        };
        const int pos = c.fin() - 12; // fondu de 24 images : à mi-chemin
        const QImage ref = rendre(m, pos);
        Fondu f;
        f.duree = 24;
        f.genre = QStringLiteral("flou");
        verifier(m.reglerFondu(a, false, f), "fondu de fermeture « flou » posé");
        const QImage fl = rendre(m, pos);
        std::printf("        flou : détail %.2f -> %.2f, clarté %.1f -> %.1f%c", detail(ref), detail(fl), clarte(ref), clarte(fl), 10);
        verifier(detail(fl) < detail(ref) * 0.7 && clarte(fl) < clarte(ref), "fondu flou : l'image est floue et plus sombre");
        f.genre = QStringLiteral("film");
        m.reglerFondu(a, false, f);
        const QImage fi = rendre(m, pos);
        std::printf("        brûlure de film : clarté %.1f -> %.1f, rouge %d bleu %d%c", clarte(ref), clarte(fi),
                    qRed(fi.pixel(fi.width() / 2, fi.height() / 2)), qBlue(fi.pixel(fi.width() / 2, fi.height() / 2)), 10);
        verifier(clarte(fi) > clarte(ref) + 30, "brûlure de film : l'image s'éclaire");
        const QImage derniere = rendre(m, c.fin() - 1);
        verifier(qGray(derniere.pixel(derniere.width() / 2, derniere.height() / 2)) > 200, "brûlure de film : finit en blanc chaud");
    }
    { // transitions du son : fondu croisé gain constant / puissance constante
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        const int sa = m.lies(a).last(), sb = m.lies(b).last();
        const int t = m.ajouterTransition(sa, sb, QStringLiteral("fondu"), 50);
        verifier(t != 0, "fondu croisé du son posé sur la coupe des deux sons");
        const int milieu = m.clip(sa).fin();
        const double avant = volumesSuite(m, milieu - 40, milieu - 30).back();
        const double lin = volumesSuite(m, milieu - 30, milieu).back();
        verifier(lin < avant * 0.7, "fondu croisé du son : le son baisse vers la coupe (plus de coupure nette)");
        verifier(m.modifierTransition(t, QStringLiteral("puissance"), 50), "fondu croisé du son : puissance constante");
        const double doux = volumesSuite(m, milieu - 30, milieu).back();
        std::printf("        milieu du fondu croisé : gain constant %.4f, puissance constante %.4f%c", lin, doux, 10);
        verifier(doux > lin * 1.15, "puissance constante : plus fort au milieu (pas de creux)");
        Moteur m2;
        verifier(m2.depuisJson(m.versJson(QDir::tempPath()), QDir::tempPath()) && m2.transition(t)
                     && m2.transition(t)->genre == QLatin1String("puissance"),
                 "fondu croisé du son relu depuis le projet");
        // transition du son déposée (panneaux) : fin de la 2e vidéo -> fondu de fin du son ; coupe -> fondu croisé
        m.supprimerTransition(t);
        const int r = m.poserTransitionSon(b, 2, false);
        verifier(r == -sb && m.clip(sb).fermeture.duree > 0 && m.clip(sb).fermeture.courbe == 2,
                 "transition du son sur la fin d'une vidéo : fondu de fin exponentiel de son son lié");
        const double fin = volume(m, m.clip(sb).fin() - 3), avantFin = volume(m, m.clip(sb).fin() - 40);
        verifier(fin < avantFin * 0.3, "fin de la vidéo : le son baisse jusqu'au silence");
        const int r2 = m.poserTransitionSon(sb, 1, true);
        verifier(r2 > 0 && m.transition(r2) && m.transition(r2)->genre == QLatin1String("puissance"),
                 "transition du son sur le début du 2e son (touche le 1er) : fondu croisé puissance constante");
    }
    { // groupe E : retourner (miroir) l'image
        QImage moitie(640, 360, QImage::Format_RGB32);
        moitie.fill(Qt::black);
        for (int y = 0; y < 360; ++y)
            for (int x = 320; x < 640; ++x)
                moitie.setPixel(x, y, qRgb(255, 255, 255)); // moitié droite blanche
        const QString fm = QDir::temp().filePath(QStringLiteral("pixane-moitie.png"));
        moitie.save(fm);
        Moteur m;
        m.ajouterALaFin(video);
        const int id = m.poser(fm, m.duree(), m.pisteVideo(0));
        const int pos = m.clip(id).debut + 5;
        auto gaucheClaire = [](const QImage &i) { return !i.isNull() && i.pixelColor(i.width() / 8, i.height() / 2).red() > 128; };
        verifier(!gaucheClaire(rendre(m, pos)), "retourner : avant, la gauche est noire");
        Effets e = m.clip(id).effets;
        e.miroir = 1;
        verifier(m.reglerEffets(id, e) && gaucheClaire(rendre(m, pos)), "retourner de gauche à droite : la gauche devient blanche");
        const QJsonObject proj = m.versJson(QDir::tempPath());
        Moteur m2;
        verifier(m2.depuisJson(proj, QDir::tempPath()) && m2.clip(id).effets.miroir == 1, "retourner : relu depuis le projet");
    }
    { // réglages du montage : vidéo 16:10 (comme 3456 × 2160) passée en montage 16:9 -> bandes noires sur les côtés
        const QString b1610 = QStringLiteral("D:/dev-pixane/essais/blanc_16x10.mp4");
        if (QFileInfo::exists(b1610)) {
            Moteur m;
            m.ajouterALaFin(b1610);
            verifier(m.tailleImage() == QSize(1600, 1000), "16:10 : le montage prend la taille de la vidéo");
            auto largeurBlanche = [](const QImage &i) {
                int l = 0;
                for (int x = 0; x < i.width(); ++x)
                    l += i.pixelColor(x, i.height() / 2).red() > 128;
                std::printf("        blanc : %d sur %d%c", l, i.width(), 10);
                return l;
            };
            verifier(largeurBlanche(rendre(m, 10)) >= 1595, "16:10 : toute l'image avant le changement");
            verifier(m.reglerMontage(QSize(1920, 1080), 25, 1, false) && m.tailleImage() == QSize(1920, 1080),
                     "16:10 -> 1920 x 1080");
            const int l = largeurBlanche(rendre(m, 10));
            verifier(std::abs(l - 1728) <= 4, "16:10 dans 16:9 : bandes noires sur les côtés (1728 de large)");
            // et dans l'aperçu (la sortie gardait l'ancienne taille : pas de bandes)
            QImage vue;
            auto lien = QObject::connect(&m, &Moteur::imagePrete, [&](const QImage &im, int) { vue = im; });
            vue = QImage();
            m.allerA(12);
            for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 3000 && vue.isNull();)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            QObject::disconnect(lien);
            const double part = vue.isNull() ? 0 : double(largeurBlanche(vue)) / vue.width();
            verifier(!vue.isNull() && std::abs(part - 0.9) < 0.01,
                     qPrintable(QStringLiteral("16:10 dans 16:9 : bandes aussi dans l'aperçu (%1 x %2, blanc %3)")
                                    .arg(vue.width()).arg(vue.height()).arg(part, 0, 'f', 3)));
        }
    }
    { // montage vidé : ce que MLT rend encore (l'aperçu doit rester noir, voir Moniteur)
        Moteur m;
        const int id = m.poserMorceau(video, 0, m.pisteVideo(0), 0, 50);
        QImage vue;
        auto lien = QObject::connect(&m, &Moteur::imagePrete, [&](const QImage &im, int) { vue = im; });
        verifier(id != 0 && m.supprimer(id, true) && m.duree() <= 0, "montage vidé : durée nulle");
        m.allerA(0);
        for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 3000 && vue.isNull();)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QObject::disconnect(lien);
        double clair = 0;
        if (!vue.isNull()) {
            const QImage g = vue.convertToFormat(QImage::Format_Grayscale8).scaled(64, 36);
            for (int y = 0; y < g.height(); ++y)
                for (int x = 0; x < g.width(); ++x)
                    clair += g.pixelColor(x, y).red();
            clair /= g.width() * g.height();
        }
        std::printf("        montage vidé : image de MLT %s, clarté moyenne %.0f (le Moniteur l'ignore)\n",
                    vue.isNull() ? "aucune" : "reçue", clair);
    }
    { // taille du montage changée avec des clips posés : la taille affichée en bas à droite suit
        Moteur m;
        const int id = m.poserMorceau(video, 0, m.pisteVideo(0), 0, 50);
        int signaux = 0;
        auto lien = QObject::connect(&m, &Moteur::montageChange, [&] { ++signaux; });
        const bool ok = m.reglerMontage(QSize(3840, 2160), m.ipsNum(), m.ipsDen(), false);
        QObject::disconnect(lien);
        verifier(id != 0 && ok && signaux > 0 && m.tailleImage() == QSize(3840, 2160)
                     && m.descriptionProfil().startsWith(QStringLiteral("3840 × 2160")),
                 qPrintable(QStringLiteral("taille du montage changée : affichée (%1)").arg(m.descriptionProfil())));
    }
    { // groupe D : temps tapé, durée dans MÉDIAS, place des titres, plusieurs clips déplacés ensemble
        verifier(temps::lire(QStringLiteral("1:20:05"), 30, 0) == (80 * 30 + 5), "temps tapé : 1:20:05");
        verifier(temps::lire(QStringLiteral("1000"), 25, 0) == 250, "temps tapé : 1000 = 10 s");
        verifier(temps::lire(QStringLiteral("+2:00"), 25, 100) == 150, "temps tapé : +2:00 depuis la position");
        verifier(temps::duree(QStringLiteral("1,5"), 30) == 45 && temps::duree(QStringLiteral("2 s"), 25) == 50,
                 "durée tapée : secondes (1,5 ; 2 s)");
        verifier(temps::duree(QStringLiteral("12 i"), 25) == 12 && temps::duree(QStringLiteral("8 images"), 25) == 8,
                 "durée tapée : images (12 i ; 8 images)");
        verifier(temps::duree(QStringLiteral("1:12"), 25) == 37 && temps::duree(QStringLiteral("abc"), 25) == -1,
                 "durée tapée : 1:12 = 1 s 12 images ; illisible refusé");
        verifier(temps::lire(QStringLiteral("abc"), 25, 0) < 0, "temps tapé : texte illisible refusé");
        const QString v30 = QStringLiteral("D:/dev-pixane/essais/essai_30ips.mp4");
        if (QFileInfo::exists(v30)) {
            Moteur m;
            const InfosMedia i = m.analyser(v30);
            verifier(std::abs(i.ips - 30) < 0.01 && std::abs(i.duree - 180) <= 1,
                     "MÉDIAS : durée d'une vidéo à 30 i/s comptée en images du fichier (180)");
        }
        Moteur m;
        const int v1 = m.ajouterALaFin(video);
        const int v2 = m.poser(video, 0, m.pisteVideo(1) ? m.pisteVideo(1) : m.ajouterPiste(true));
        verifier(v1 && v2, "titres : vidéo sur V1 et sur V2");
        const int nV2 = int(m.clips().size());
        const int t1 = m.ajouterTitre(titres::parDefaut(QStringLiteral("centre")), 50);
        verifier(t1 && m.clip(t1).piste == m.pisteVideo(2), "titres : V2 occupée, le titre va sur V3 (nouvelle)");
        verifier(int(m.clips().size()) == nV2 + 1, "titres : la vidéo de V2 n'est pas coupée");
        const int t2 = m.ajouterTitre(titres::parDefaut(QStringLiteral("centre")), 50, m.pisteVideo(2));
        verifier(t2 && m.clip(t2).piste == m.pisteVideo(3), "titres : piste choisie occupée, la suivante au-dessus");
        const int t3 = m.ajouterTitre(titres::parDefaut(QStringLiteral("centre")), 2000, m.pisteVideo(3));
        verifier(t3 && m.clip(t3).piste == m.pisteVideo(3), "titres : piste choisie libre, le titre y va");
        const int d1 = m.clip(t1).debut, d3 = m.clip(t3).debut;
        verifier(m.deplacer(t1, d1 + 100, -1, {t1, t3}) && m.clip(t1).debut == d1 + 100 && m.clip(t3).debut == d3 + 100,
                 "plusieurs clips choisis : déplacés ensemble");
    }
    { // réglages du montage : choisis avant le premier clip, ils restent ; cadence fixe une fois des clips posés
        Moteur m;
        verifier(m.reglerMontage(QSize(3840, 2160), 30000, 1001, false), "réglages du montage : montage vide en 4K 29,97");
        verifier(m.ajouterALaFin(video) != 0, "réglages du montage : poser un clip");
        verifier(m.tailleImage() == QSize(3840, 2160) && m.ipsNum() == 30000 && m.ipsDen() == 1001,
                 "réglages du montage : le clip posé ne change ni la taille ni la cadence");
        verifier(!m.reglerMontage(QSize(3840, 2160), 25, 1, false), "réglages du montage : cadence refusée avec des clips");
        verifier(m.reglerMontage(QSize(1920, 1080), 30000, 1001, false) && m.tailleImage() == QSize(1920, 1080),
                 "réglages du montage : taille changée avec des clips");
        m.vider();
        verifier(m.reglerMontage(QSize(1280, 720), 25, 1, true) && !m.profilFixe(),
                 "réglages du montage : « automatique » laisse le premier clip décider");
    }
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

    // --- supprimer et refermer : l'image et le son liés des clips suivants reculent ensemble
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        m.ajouterALaFin(video);
        m.ajouterALaFin(video);
        const int duree = m.clip(a).duree();
        auto ensemble = [&] { // chaque image commence avec son son lié
            for (const ClipPose &c : m.clips())
                for (int l : m.lies(c.id))
                    if (m.clip(l).debut != c.debut)
                        return false;
            return true;
        };
        const auto sonsDepart = m.clipsDe(m.pisteAudio(0));
        verifier(sonsDepart.size() == 3 && ensemble(), "trois clips avec leur son");
        int reste = -1;
        verifier(m.supprimer(a, true, &reste) && reste == 0 && ensemble() && m.clipsV1().first().debut == 0,
                 "refermer après un clip avec son");
        m.annuler();

        m.delier(a);
        const int sonA = m.clipsDe(m.pisteAudio(0)).first().id;
        verifier(m.supprimer(sonA, false) && m.clipsDe(m.pisteAudio(0)).size() == 2, "premier clip sans son");
        verifier(m.supprimer(a, true, &reste) && reste == 0 && ensemble() && m.clipsV1().first().debut == 0
                     && m.clipsDe(m.pisteAudio(0)).first().debut == 0,
                 "refermer après un clip sans son : le son lié recule aussi");
        m.annuler();
        m.annuler(); // le son du premier clip est revenu, délié
        verifier(m.supprimer(a, true, &reste) && reste == duree && ensemble() && m.clipsV1().first().debut == duree
                     && m.clipsDe(m.pisteAudio(0)).size() == 3,
                 "un son seul dans le chemin : rien n'est écrasé ni décalé");
        m.annuler();
        verifier(m.rogner(sonA, false, 100) && m.supprimer(a, true, &reste) && reste == 100 && ensemble()
                     && m.clipsV1().first().debut == 100,
                 "un son plus court dans le chemin : espace refermé en partie");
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

        // vignettes animées du panneau TRANSITIONS : même image que le rendu (deux photos, milieu et quart)
        {
            QTemporaryDir d;
            auto dessin = [](QColor haut, QColor bas, bool rond) {
                QImage i(640, 360, QImage::Format_RGBA8888);
                QPainter p(&i);
                QLinearGradient g(0, 0, 640, 360);
                g.setColorAt(0, haut);
                g.setColorAt(1, bas);
                p.fillRect(i.rect(), g);
                p.setBrush(QColor(128, 128, 128));
                rond ? p.drawEllipse(60, 60, 200, 200) : p.drawRect(380, 120, 180, 180);
                p.end();
                return i;
            };
            const QImage a = dessin(QColor(230, 150, 60), QColor(60, 160, 80), true);
            const QImage b = dessin(QColor(40, 50, 150), QColor(190, 60, 160), false);
            a.save(d.filePath("a.png"));
            b.save(d.filePath("b.png"));
            Moteur mv;
            const int ia = mv.ajouterALaFin(d.filePath("a.png")), ib = mv.ajouterALaFin(d.filePath("b.png"));
            const int tv = mv.ajouterTransition(ia, ib, QStringLiteral("fondu"), 25);
            verifier(tv != 0, "transition entre deux photos");
            double pire = 0;
            QString laquelle;
            for (const auto &g : transitions::genres()) {
                mv.modifierTransition(tv, g.cle, 25);
                const TransitionPose *x = mv.transition(tv);
                for (int k : {6, 12, 17}) {
                    const QImage vrai = rendre(mv, x->debut + k).scaled(160, 90, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                            .convertToFormat(QImage::Format_RGBA8888);
                    const QImage v = transitions::image(g.cle, a, b, k / double(x->dureeEffective - 1))
                                         .scaled(160, 90, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                         .convertToFormat(QImage::Format_RGBA8888);
                    if (vrai.isNull() || v.isNull()) {
                        std::printf("        vignette %s, image %d : pas d'image (rendu %d, vignette %d)\n", qPrintable(g.cle), k,
                                    !vrai.isNull(), !v.isNull());
                        pire = 255;
                        continue;
                    }
                    double e = 0;
                    for (int y = 0; y < 90; ++y)
                        for (int c = 0; c < 160 * 4; ++c)
                            e += std::abs(vrai.constScanLine(y)[c] - v.constScanLine(y)[c]);
                    e /= 160 * 90 * 3;
                    std::printf("        vignette %s, image %d : écart moyen %.1f\n", qPrintable(g.cle), k, e);
                    if (e > pire) {
                        pire = e;
                        laquelle = g.cle;
                    }
                }
            }
            verifier(pire < 8, qPrintable(QStringLiteral("vignettes des transitions comme au rendu (pire : %1, %2)").arg(laquelle).arg(pire)));
        }

        { // lignes finies gardées après la fermeture, ménage du dossier de travail (21/12/2026)
            QTemporaryDir tmp;
            const QString d = tmp.path();
            auto fichier = [](const QString &f, int jours) {
                QDir().mkpath(QFileInfo(f).path());
                QFile x(f);
                x.open(QIODevice::WriteOnly);
                x.write("123456789");
                x.setFileTime(QDateTime::currentDateTime().addDays(-jours), QFileDevice::FileModificationTime);
                x.setFileTime(QDateTime::currentDateTime().addDays(-jours), QFileDevice::FileAccessTime);
            };
            const qint64 maintenant = QDateTime::currentMSecsSinceEpoch();
            fichier(d + "/m-recente.mlt", 0);
            fichier(d + "/m-recente.mlt.pixvid", 0);
            fichier(d + "/m-vieille.mlt", 0);
            fichier(d + "/m-pasfinie.mlt", 0);
            QJsonArray a;
            a << QJsonObject{{"fichier", d + "/a.mp4"}, {"montage", d + "/m-recente.mlt"}, {"prereglage", "P"},
                             {"etat", "fini"}, {"fin", double(maintenant - 3600000)}, {"duree", 5000.0}};
            a << QJsonObject{{"fichier", d + "/b.mp4"}, {"montage", d + "/m-vieille.mlt"}, {"prereglage", "P"},
                             {"etat", "erreur"}, {"fin", double(maintenant - 40LL * 24 * 3600000)}};
            a << QJsonObject{{"fichier", d + "/c.mp4"}, {"montage", d + "/m-pasfinie.mlt"}, {"prereglage", "P"}};
            const QString liste = d + "/liste-1.json";
            {
                QFile f(liste);
                f.open(QIODevice::WriteOnly);
                f.write(QJsonDocument(QJsonObject{{"exportations", a}}).toJson());
            }
            FileExport::reglerFinies(true, 30);
            verifier(FileExport::nombreDansListe(liste) == 1 && FileExport::finiesDansListe(liste) == 2,
                     "exportation : liste gardée, 1 pas finie et 2 lignes finies");
            {
                FileExport fe;
                verifier(fe.reprendre(liste, false) == 0 && fe.taches().size() == 1
                             && fe.taches()[0].etat == FileExport::Etat::Fini && fe.taches()[0].dureeMs == 5000
                             && fe.taches()[0].finLe == maintenant - 3600000,
                         "exportation : la ligne finie récente revient telle quelle");
                verifier(QFileInfo::exists(d + "/m-recente.mlt") && QFileInfo::exists(d + "/m-recente.mlt.pixvid")
                             && !QFileInfo::exists(d + "/m-vieille.mlt") && !QFileInfo::exists(d + "/m-pasfinie.mlt")
                             && !QFileInfo::exists(liste),
                         "exportation : ligne trop vieille et pas finie refusée oubliées, montage gardé pour la récente");
                fe.activerListe(d + "/l");
                fe.toutArreter();
                const QString propre = d + QStringLiteral("/l/liste-%1.json").arg(QCoreApplication::applicationPid());
                verifier(QFileInfo::exists(d + "/m-recente.mlt") && FileExport::finiesDansListe(propre) == 1,
                         "exportation : à la fermeture, la ligne finie et son montage sont gardés");
                FileExport::reglerFinies(false, 30);
                FileExport fe2;
                fe2.reprendre(propre, true);
                verifier(fe2.taches().isEmpty() && !QFileInfo::exists(d + "/m-recente.mlt"),
                         "exportation : option décochée, lignes finies oubliées au démarrage");
                FileExport::reglerFinies(true, 30);
            }
            const QString w = d + "/travail";
            fichier(w + "/apercu/vieux.mkv", 40);
            fichier(w + "/apercu/garde-morceau.mkv", 40);
            fichier(w + "/apercu/a1.mkv", 3);
            fichier(w + "/apercu/a2.mkv", 2);
            fichier(w + "/apercu/a3.mkv", 1);
            fichier(w + "/proxys/vieux.mkv", 40);
            fichier(w + "/proxys/EMPREINTE.mkv", 40);
            fichier(w + "/texte/vieux.texte", 40);
            const int n = menage::faire(w, {"EMPREINTE", "garde-morceau"}, 30, 18);
            verifier(n == 3 && !QFileInfo::exists(w + "/apercu/vieux.mkv") && !QFileInfo::exists(w + "/proxys/vieux.mkv")
                         && QFileInfo::exists(w + "/proxys/EMPREINTE.mkv") && QFileInfo::exists(w + "/apercu/garde-morceau.mkv")
                         && QFileInfo::exists(w + "/texte/vieux.texte"),
                     "ménage : vieux fichiers effacés, ceux du montage ouvert et de l'IA gardés");
            verifier(!QFileInfo::exists(w + "/apercu/a1.mkv") && QFileInfo::exists(w + "/apercu/a2.mkv")
                         && QFileInfo::exists(w + "/apercu/a3.mkv"),
                     "ménage : aperçu ramené sous la limite, le plus ancien d'abord");
            verifier(QFileInfo(w + "/proxys/EMPREINTE.mkv").lastModified().daysTo(QDateTime::currentDateTime()) == 0,
                     "ménage : fichier du montage ouvert marqué servi aujourd'hui");
        }

        { // avertissements de la fenêtre d'exportation : image plus petite que le montage, débit trop bas
            exportation::Reglages r;
            r.video = QStringLiteral("h264");
            const QSize k4(3840, 2160), hd(1920, 1080);
            r.cote = 1080;
            r.debit = 5;
            const QSize t = exportation::tailleExport(k4, 16.0 / 9.0, r);
            verifier(t == hd && exportation::reduit(k4, t, r) && exportation::debitConseille(r, t, 23.976) == 0,
                     "exportation : 4K vers 1080p à 5 Mb/s signalé comme plus petit, débit accepté");
            verifier(!exportation::reduit(hd, t, r), "exportation : 1080p vers 1080p, rien à signaler");
            {
                exportation::Reglages m = r;
                m.plafond = true;
                const exportation::Reglages relu = exportation::Reglages::depuis(m.json());
                verifier(relu.plafond && relu.debit == 5 && !exportation::Reglages::depuis(r.json()).plafond
                             && exportation::tailleEstimee(m, hd, 25, 60) <= exportation::tailleEstimee(r, hd, 25, 60),
                         "exportation : qualité constante plafonnée relue, jamais plus lourde que le débit moyen");
                exportation::Reglages c = m;
                c.video = QStringLiteral("vp9");
                c.compression = 1;
                const QStringList pc = exportation::proprietes(c, hd, 25);
                c.compression = 0;
                const QStringList p0 = exportation::proprietes(c, hd, 25);
                verifier(exportation::Reglages::depuis(m.json()).compression == 0 && pc.contains("passes=2") && !p0.contains("passes=2")
                             && exportation::Reglages::depuis([&] { auto x = c; x.compression = 2; return x; }().json()).compression == 2,
                         "exportation : compression relue, 2 passes seulement en « Meilleure »");
            }
            r.cote = 0;
            verifier(!exportation::reduit(k4, k4, r) && exportation::debitConseille(r, k4, 25) == 15,
                     "exportation : 4K à 5 Mb/s, 15 Mb/s conseillés");
            r.debit = 15;
            verifier(exportation::debitConseille(r, k4, 25) == 0 && exportation::debitConseille(r, k4, 50) == 0,
                     "exportation : 4K à 15 Mb/s, rien à signaler");
            r.debit = 0;
            verifier(exportation::debitConseille(r, k4, 25) == 0, "exportation : qualité constante, rien à signaler");
            r.cote = -1;
            verifier(!exportation::reduit(k4, QSize(1080, 1920), r), "exportation : vertical pour les réseaux, rien à signaler");
        }

        // fondu enchaîné de 2 s : la coupe tombe au milieu
        m.modifierTransition(t, QStringLiteral("fondu"), 50);
        verifier(m.transition(t)->debut == 50 && m.transition(t)->dureeEffective == 50, "fondu enchaîné de 2 s");

        // titre sur V2 : texte sur un fond rouge au centre
        {   // sauvegarde automatique : une par fenêtre
            QTemporaryDir d;
            auto a = std::make_unique<SauvegardeAuto>();
            SauvegardeAuto b;
            const QString fa = a->fichier(d.path()), fb = b.fichier(d.path());
            verifier(fa != fb && a->fichier(d.path()) == fa, "sauvegarde automatique : deux fenêtres, deux fichiers");
            QFile f(fa);
            verifier(f.open(QIODevice::WriteOnly) && f.write("x") == 1, "sauvegarde automatique : écrite");
            f.close();
            SauvegardeAuto c;
            verifier(c.fichier(d.path()) != fa, "sauvegarde automatique : celle d'une fenêtre ouverte n'est pas proposée");
            a.reset(); // fermée sans effacer son fichier (plantage)
            SauvegardeAuto e;
            verifier(e.fichier(d.path()) == fa, "sauvegarde automatique : celle d'un plantage est proposée");
        }
        {   // lettres animées et effets sur le texte : titres simples, dessin de l'aperçu et du montage
            const QSize s(960, 540);
            Titre b = titres::parDefaut(QStringLiteral("centre"));
            b.texte = QStringLiteral("Vacances d'été");
            b.entree = b.sortie = QStringLiteral("aucune");
            const QImage pose = titres::apercu(b, s, 25, 150, 75);
            for (const auto &a : titres::arriveesTexte()) {
                if (a.cle.isEmpty())
                    continue;
                Titre q = b;
                q.entree = q.sortie = a.cle;
                const QImage d = titres::apercu(q, s, 25, 150, 12), f = titres::apercu(q, s, 25, 150, 140);
                verifier(d != pose && f != pose && titres::apercu(q, s, 25, 150, 75) == pose, qPrintable("lettres animées : " + a.cle));
                int somme = 0;
                for (const auto &x : titres::preparer(q, QSize(320, 180), 25, 20))
                    somme += QFileInfo::exists(x.fichier) ? x.duree : 0;
                verifier(somme == 20, "lettres animées : titre très court");
            }
            for (const auto &e : titres::effetsTexte()) {
                if (e.cle.isEmpty())
                    continue;
                Titre q = b;
                q.effetTexte = e.cle;
                q.couleurEffet = QColor(1, 200, 3);
                int somme = 0;
                QSet<QString> fichiers;
                for (const auto &x : titres::preparer(q, QSize(320, 180), 25, 500)) {
                    somme += QFileInfo::exists(x.fichier) ? x.duree : 0;
                    fichiers << x.fichier;
                }
                const bool autre = titres::apercu(q, s, 25, 500, 15) != pose;
                verifier(somme == 500 && fichiers.size() <= 101 && autre && Titre::depuisJson(q.versJson()) == q,
                         qPrintable("effet sur le texte : " + e.cle));
            }
            for (const QString &texte : {QStringLiteral("مرحبا بالعالم"), QStringLiteral("नमस्ते"), QStringLiteral("日本語 🎬 é"), QStringLiteral(" ")})
                for (const char *a : {"monte", "decode", "machine", "flou", "contour", "mots"}) {
                    Titre q = b;
                    q.texte = texte;
                    q.entree = QString::fromLatin1(a);
                    q.effetTexte = QStringLiteral("souligne");
                    titres::apercu(q, s, 25, 150, 12);
                }
            verifier(true, "lettres animées : autres écritures");
            // temps pour redessiner un titre après une lettre tapée (1920 × 1080)
            Moteur mt;
            mt.ajouterALaFin(video);
            for (int genre = 0; genre < 4; ++genre) {
                Titre q = b;
                if (genre == 1)
                    q.entree = q.sortie = QStringLiteral("tombe");
                if (genre == 2)
                    q.entree = q.sortie = QStringLiteral("tombe"), q.effetTexte = QStringLiteral("lueur");
                if (genre == 3)
                    q = titres::parDefaut(QStringLiteral("clip"));
                const int id = mt.ajouterTitre(q, 0);
                QElapsedTimer ch;
                ch.start();
                q.texte += QString::number(QDateTime::currentMSecsSinceEpoch());
                mt.modifierTitre(id, q);
                std::printf("        titre animé %d : %lld ms après une lettre\n", genre, ch.elapsed());
                if (genre == 2) { // le montage montre la même chose que l'aperçu
                    const int n = mt.clip(id).duree();
                    for (int i : {8, 60, n - 6}) {
                        const QImage im = rendre(mt, i), ap = titres::apercu(q, mt.tailleImage(), mt.ips(), n, i);
                        int opaques = 0, pareils = 0;
                        for (int y = 0; y < ap.height(); y += 2)
                            for (int x = 0; x < ap.width(); x += 2)
                                if (const QColor c = ap.pixelColor(x, y); c.alpha() == 255) {
                                    ++opaques;
                                    const QColor v = im.pixelColor(x, y);
                                    pareils += std::abs(v.red() - c.red()) + std::abs(v.green() - c.green()) + std::abs(v.blue() - c.blue()) < 60;
                                }
                        std::printf("        image %d : %d / %d pixels pareils\n", i, pareils, opaques);
                        verifier(pareils >= opaques * 0.9, "lettres animées : le montage montre l'aperçu");
                    }
                }
                mt.supprimer(id, false);
            }
        }
        {   // modèles de titres : champs, projet, animation, modèle enregistré
            Titre b;
            for (const auto &e : modeles::tous())
                if (e.id == QLatin1String("pixane.nom-fonction"))
                    b = e.titre;
            verifier(b.estModele() && modeles::champs(b).size() >= 5, "modèle : « Nom et fonction » lu");
            modeles::reglerTexte(b, "nom", QStringLiteral("Camille Martin"));
            modeles::reglerCouleur(b, "accent", QColor(255, 0, 0));
            verifier(b.texte == QLatin1String("Camille Martin") && modeles::couleur(b, "accent") == QColor(255, 0, 0)
                         && titres::nomTitre(b) != QLatin1String("modele"),
                     "modèle : champs réglés");
            verifier(Titre::depuisJson(b.versJson()) == b, "modèle : gardé dans le projet");
            auto rouges = [](const QImage &im) {
                int n = 0;
                for (int y = 0; y < im.height(); ++y)
                    for (int x = 0; x < im.width(); ++x)
                        n += im.pixelColor(x, y) == QColor(255, 0, 0);
                return n;
            };
            const QSize s(960, 540);
            verifier(rouges(titres::apercu(b, s, 25, 150, 70)) > 1000, "modèle : la couleur est dessinée");
            auto alpha = [](const QImage &im) {
                int n = 0;
                for (int y = 0; y < im.height(); ++y)
                    for (int x = 0; x < im.width(); ++x)
                        n += qAlpha(im.pixel(x, y)) > 2;
                return n;
            };
            verifier(alpha(titres::apercu(b, s, 25, 150, 0)) == 0 && alpha(titres::apercu(b, s, 25, 150, 149)) == 0,
                     "modèle : vide au début et à la fin");
            {   // arrivées et effets du logo : différents en route, le même logo à la fin, rien au début
                QImage lo(200, 200, QImage::Format_ARGB32);
                lo.fill(QColor(0, 200, 0));
                Titre bl = b;
                modeles::reglerLogo(bl, "logo", titres::logoPng(lo));
                const QImage fin = titres::apercu(bl, s, 25, 150, 60);
                QVector<QImage> vues;
                for (int genre = 0; genre < 2; ++genre)
                    for (const auto &a : genre ? titres::effetsLogo() : titres::arriveesLogo()) {
                        Titre q = bl;
                        modeles::reglerTexte(q, genre ? "effet_logo" : "arrivee_logo", a.cle);
                        verifier(Titre::depuisJson(q.versJson()) == q && alpha(titres::apercu(q, s, 25, 150, 0)) == 0
                                     && alpha(titres::apercu(q, s, 25, 150, 149)) == 0 && titres::apercu(q, s, 25, 150, 60) == fin,
                                 qPrintable("logo : arrivée ou effet " + a.cle));
                        const int quand = a.cle == QLatin1String("reflet") ? 39 : 18;
                        if (!a.cle.isEmpty() && a.cle != QLatin1String("pirouette") && a.cle != QLatin1String("onde")) // ceux du modèle
                            verifier(titres::apercu(q, s, 25, 150, quand) != titres::apercu(bl, s, 25, 150, quand), "logo : différent en route");
                    }
            }
            Titre lg = b;
            modeles::reglerTexte(lg, "nom", QString(60, QLatin1Char('W')));
            const QImage il = titres::apercu(lg, s, 25, 150, 70);
            int droite = 0;
            for (int y = 0; y < il.height(); ++y)
                droite += qAlpha(il.pixel(il.width() - 1, y)) > 2;
            verifier(droite == 0, "modèle : texte trop long réduit");
            for (const QSize &z : {QSize(1920, 1080), QSize(1080, 1920)})
                for (int duree : {1, 20, 150}) {
                    int somme = 0;
                    bool tous = true;
                    if (duree == 150 && z.height() > z.width())
                        continue;
                    for (const auto &x : titres::preparer(b, z / 4, 25, duree)) {
                        somme += x.duree;
                        tous = tous && QFileInfo::exists(x.fichier);
                    }
                    verifier(somme == duree && tous, "modèle : images de l'animation");
                }
            if (qEnvironmentVariableIsSet("PIXANE_REGLAGES")) { // dossier à part
                verifier(modeles::enregistrer(QStringLiteral("Essai « é »"), b) && modeles::existe(QStringLiteral("essai « É »")),
                         "modèle : enregistré sous un nom");
                int n = 0;
                for (const auto &e : modeles::tous())
                    if (e.amoi || !e.nom.contains(qEnvironmentVariable("PIXANE_ESSAI_NOM"))) {
                        ++n;
                        verifier(e.titre == b && modeles::supprimer(e.id), "modèle : relu à l'identique, puis enlevé");
                    }
                verifier(n == 1 && !modeles::existe(QStringLiteral("Essai « é »")) && !modeles::supprimer("../x.json"), "modèle : liste");
                QDir().rmdir(modeles::dossier());
            }
            QJsonObject rond = b.definition; // description qui tourne en rond : pas de blocage
            rond.insert("calques", QJsonArray{QJsonObject{{"id", "a"}, {"type", "rect"}, {"suit", QJsonArray{"b"}}},
                                              QJsonObject{{"id", "b"}, {"type", "rect"}, {"apres", "a"}, {"suit", QJsonArray{"a"}}}});
            Titre tr = b;
            tr.definition = rond;
            verifier(!titres::apercu(tr, s, 25, 150, 70).isNull(), "modèle : description fausse sans danger");
        }
        {   // tous les modèles de Pixane Video : vides au début et à la fin, quelque chose au milieu, avec et sans logo
            QImage lo(300, 300, QImage::Format_ARGB32);
            lo.fill(Qt::transparent);
            {
                QPainter pl(&lo);
                pl.setRenderHint(QPainter::Antialiasing);
                pl.setBrush(QColor(0x4F, 0x7C, 0xFF));
                pl.setPen(Qt::NoPen);
                pl.drawEllipse(20, 20, 260, 260);
                pl.setBrush(Qt::white);
                pl.drawPolygon(QPolygonF({QPointF(115, 85), QPointF(215, 150), QPointF(115, 215)}));
            }
            const QString sortie = qEnvironmentVariable("PIXANE_ESSAI_LIEU");
            int n = 0;
            for (const auto &e : modeles::tous()) {
                if (e.amoi || !e.titre.estModele())
                    continue; // le bandeau artiste et titre a ses propres essais
                ++n;
                for (int avecLogo = 0; avecLogo < 2; ++avecLogo) {
                    Titre q = e.titre;
                    for (const auto &c : modeles::champs(q))
                        if (c.genre == modeles::Champ::Logo)
                            modeles::reglerLogo(q, c.cle, avecLogo ? titres::logoPng(lo) : QByteArray());
                    const QSize s(960, 540);
                    const int d = int(modeles::secondes(q) * 25);
                    auto plein = [&](int i) {
                        const QImage im = titres::apercu(q, s, 25, d, i);
                        int k = 0;
                        for (int y = 0; y < im.height(); y += 2)
                            for (int x = 0; x < im.width(); x += 2)
                                k += qAlpha(im.pixel(x, y)) > 2;
                        return k;
                    };
                    const int p0 = plein(0), pFin = plein(d - 1), pMilieu = plein(d / 2);
                    verifier(p0 == 0 && pFin == 0 && pMilieu > 500,
                             qPrintable(QStringLiteral("modèle %1 : vide au début et à la fin (%2, %3 ; milieu %4)")
                                            .arg(e.id).arg(p0).arg(pFin).arg(pMilieu)));
                    if (avecLogo) {
                        const Titre q0 = q;
                        const QImage im0 = titres::apercu(q, s, 25, d, d / 2);
                        bool bon = true;
                        for (const QString cle : {QStringLiteral("part_titre"), QStringLiteral("part_sous")}) {
                            bool a = false;
                            for (const auto &c : modeles::champs(q0))
                                a = a || c.cle == cle;
                            if (!a)
                                continue;
                            for (const QString v : {QStringLiteral("50"), QStringLiteral("200")}) {
                                q = q0;
                                modeles::reglerTexte(q, cle, v);
                                bon = bon && plein(0) == 0 && plein(d - 1) == 0 && titres::apercu(q, s, 25, d, d / 2) != im0
                                      && Titre::depuisJson(q.versJson()) == q;
                                modeles::reglerTexte(q, cle, QStringLiteral("100"));
                                bon = bon && q == q0;
                            }
                        }
                        q = q0;
                        verifier(bon, qPrintable(QStringLiteral("modèle %1 : tailles des textes à part").arg(e.id)));
                    }
                    if (!sortie.isEmpty() && avecLogo)
                        for (int i : {6, 14, 22, 32, std::min(d / 2, int(modeles::dureeEntree(q)) + 6), d - 22, d - 10})
                            titres::apercu(q, QSize(1920, 1080), 25, d, i)
                                .save(QStringLiteral("%1/m-%2-%3-%4.png").arg(sortie, e.id).arg(avecLogo).arg(i, 3, 10, QLatin1Char('0')));
                }
            }
            verifier(n >= 4, "modèles : nom et fonction, lieu et date, réseaux sociaux, logo seul");
            if (!sortie.isEmpty()) // néon : images pour contrôler à l'œil
                for (const auto &eff : titres::effetsTexte()) {
                    if (eff.cle.isEmpty())
                        continue;
                    const QByteArray efb = eff.cle.toLatin1();
                    const char *ef = efb.constData();
                    Titre q = titres::parDefaut(QStringLiteral("centre"));
                    q.texte = QStringLiteral("Bar Le Soleil");
                    q.entree = q.sortie = QStringLiteral("aucune");
                    q.effetTexte = QString::fromLatin1(ef);
                    q.couleurEffet = QColor(0xFF, 0x3C, 0xA8);
                    q.couleur = QColor(0x3C, 0xC8, 0xFF);
                    for (int i : {5, 12, 18, 24, 30, 40, 60, 125, 130})
                        titres::apercu(q, QSize(1920, 1080), 25, 400, i).save(QStringLiteral("%1/n-%2-%3.png").arg(sortie, ef).arg(i, 3, 10, QLatin1Char('0')));
                }
        }
        {   // « Lieu et date » : temps qui défile (code temporel du montage, chronomètre, heure qui avance)
            Titre ld;
            for (const auto &e : modeles::tous())
                if (e.id == QLatin1String("pixane.lieu-date"))
                    ld = e.titre;
            verifier(ld.estModele() && !modeles::aHorloge(ld), "lieu et date : lu, sans temps qui défile au départ");
            bool choix = false;
            for (const auto &c : modeles::champs(ld))
                choix = choix || (c.cle == QLatin1String("temps") && c.genre == modeles::Champ::Choix && c.choix.size() == 4);
            verifier(choix, "lieu et date : choix du temps qui défile");
            const QSize s(960, 540);
            const QImage sans = titres::apercu(ld, s, 25, 150, 70);
            const QString sortie = qEnvironmentVariable("PIXANE_ESSAI_LIEU");
            for (const char *genre : {"code", "chrono", "heure"}) {
                Titre q = ld;
                modeles::reglerTexte(q, "temps", QString::fromLatin1(genre));
                const QImage a = titres::apercu(q, s, 25, 150, 70), b = titres::apercu(q, s, 25, 150, 73);
                verifier(modeles::aHorloge(q) && a != sans && Titre::depuisJson(q.versJson()) == q, qPrintable(QStringLiteral("lieu et date : ") + genre));
                verifier((a != b) == (QByteArray(genre) != "heure"), qPrintable(QStringLiteral("lieu et date : change à chaque image ") + genre));
                if (!sortie.isEmpty())
                    for (int i : {8, 20, 32, 44, 70, 120, 140})
                        titres::apercu(q, QSize(1920, 1080), 25, 150, i).save(QStringLiteral("%1/ld-%2-%3.png").arg(sortie, genre).arg(i));
            }
            verifier(modeles::horloge([&] { Titre q = ld; modeles::reglerTexte(q, "temps", "heure"); modeles::reglerTexte(q, "heure", "23h59"); return q; }(), 0, 75, 25)
                         == QLatin1String("23:59:03")
                         && modeles::horloge([&] { Titre q = ld; modeles::reglerTexte(q, "temps", "code"); return q; }(), 25 * 61 + 7, 0, 25)
                                == QLatin1String("00:01:01:07"),
                     "lieu et date : textes du temps");
            Titre q = ld;
            modeles::reglerTexte(q, "temps", "code");
            auto images = [&](int debut) {
                QStringList l;
                int somme = 0;
                for (const auto &x : titres::preparer(q, s / 2, 25, 100, debut)) {
                    somme += x.duree;
                    if (QFileInfo::exists(x.fichier))
                        l << x.fichier;
                }
                return std::make_pair(somme, l);
            };
            const auto [n1, l1] = images(0);
            const auto [n2, l2] = images(250);
            verifier(n1 == 100 && n2 == 100 && l1.size() == 100 && l1 != l2, "lieu et date : une image par image, selon la place sur la ligne de temps");
            Titre h = ld;
            modeles::reglerTexte(h, "temps", "heure");
            verifier(titres::preparer(h, s / 2, 25, 500).size() < 120, "lieu et date : heure qui avance, une image par seconde");
        }
        {   // bandeau artiste et titre : noms lus, logo ramené dans sa zone, images de l'animation
            QString a, n, an;
            titres::lireNomClip(QStringLiteral("Un Groupe - La Chanson ft Elle (2015) o 1080pv1"), a, n, an);
            verifier(a == QLatin1String("Un Groupe") && n == QLatin1String("La Chanson ft Elle") && an == QLatin1String("2015"),
                     "bandeau : artiste, titre et année lus dans le nom");
            a.clear(), n.clear(), an.clear();
            titres::lireNomClip(QStringLiteral("IMG_0042"), a, n, an);
            verifier(a.isEmpty() && n.isEmpty() && an.isEmpty(), "bandeau : rien d'inventé pour un autre nom");
            Titre b = titres::parDefaut(QStringLiteral("clip"));
            titres::reglerStyleClip(b, QStringLiteral("pixels"));
            b.annee = QStringLiteral("2015");
            QImage grand(3000, 900, QImage::Format_ARGB32);
            grand.fill(Qt::red);
            b.logo = titres::logoPng(grand);
            verifier(Titre::depuisJson(b.versJson()) == b, "bandeau : gardé dans le projet (logo compris)");
            const QImage im = titres::apercu(b, QSize(1920, 1080), 25, 180, 90);
            int x0 = 9999, x1 = -1, y0 = 9999, y1 = -1;
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x) {
                    const QColor q = im.pixelColor(x, y);
                    if (q.alpha() > 200 && q.red() > 200 && q.green() < 60 && q.blue() < 60)
                        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
                }
            std::printf("        logo du bandeau : %d x %d en %d\n", x1 - x0 + 1, y1 - y0 + 1, x0);
            verifier(x1 > x0 && x1 < 400 && std::abs((x1 - x0 + 1) / double(y1 - y0 + 1) - 10 / 3.0) < 0.25,
                     "bandeau : grand logo ramené dans sa zone sans être déformé");
            auto vide = [](const QImage &x) {
                for (int y = 0; y < x.height(); ++y)
                    for (int i = 0; i < x.width(); ++i)
                        if (qAlpha(x.pixel(i, y)) > 12)
                            return false;
                return true;
            };
            verifier(vide(titres::apercu(b, QSize(960, 540), 25, 180, 179)), "bandeau : plus rien à la dernière image");
            for (const int duree : {180, 60, 5, 1}) {
                const auto m = titres::preparer(b, QSize(640, 360), 25, duree);
                int somme = 0;
                bool tous = true;
                for (const auto &x : m)
                    somme += x.duree, tous = tous && QFileInfo::exists(x.fichier);
                verifier(somme == duree && tous, "bandeau : images de l'animation");
            }
            {   // ancien projet : style « Barres » (sans nom de style), retiré
                QJsonObject o = b.versJson(), c = o["clip"].toObject();
                c.remove("style");
                c.remove("couleur2");
                c["couleur_artiste"] = QStringLiteral("#ffffffff");
                o["clip"] = c;
                o["couleur"] = QStringLiteral("#ff4f7cff");
                const Titre ancien = Titre::depuisJson(o);
                verifier(ancien.styleClip == QLatin1String("pixels") && ancien.couleur == QColor(Qt::white) && ancien.logo == b.logo
                             && ancien.texte == b.texte && ancien.annee == b.annee && !vide(titres::apercu(ancien, QSize(960, 540), 25, 180, 95)),
                         "bandeau : ancien projet (barres) ouvert en « Pixels », textes et logo gardés");
            }
            {
                Moteur mv;
                Titre v = b;
                const int id = mv.ajouterTitre(v, 0);
                const int court = mv.clip(id).duree();
                titres::reglerStyleClip(v, QStringLiteral("vinyle"));
                mv.modifierTitre(id, v);
                verifier(mv.clip(id).duree() == court + int(std::lround(3 * mv.ips())), "bandeau : vinyle choisi ensuite, 3 secondes de plus");
            }
            QVector<QImage> milieux;
            for (const titres::Modele &st : titres::stylesClip()) {
                Titre q = b;
                titres::reglerStyleClip(q, st.cle);
                const QByteArray nom = st.cle.toUtf8();
                verifier(q.couleur == QColor(Qt::white) && Titre::depuisJson(q.versJson()) == q, "bandeau, style : couleurs et projet : " + nom);
                verifier(vide(titres::apercu(q, QSize(960, 540), 25, 180, 0)) && vide(titres::apercu(q, QSize(960, 540), 25, 180, 179)),
                         "bandeau, style : rien à la première ni à la dernière image : " + nom);
                const QImage mi = titres::apercu(q, QSize(960, 540), 25, 180, 95);
                verifier(!vide(mi) && !milieux.contains(mi), "bandeau, style : différent des autres : " + nom);
                milieux << mi;
                Titre sans = q;
                sans.logo.clear();
                sans.texte.clear();
                sans.sousTexte.clear();
                sans.annee.clear();
                titres::apercu(sans, QSize(960, 540), 25, 180, 95); // tout vide : ne plante pas
                for (const double ips : {25.0, 60.0})
                    for (const int duree : {400, 60, 5, 1}) {
                        int somme = 0;
                        bool tous = true;
                        for (const auto &x : titres::preparer(q, QSize(320, 180), ips, duree))
                            somme += x.duree, tous = tous && QFileInfo::exists(x.fichier);
                        verifier(somme == duree && tous, "bandeau, style : images de l'animation : " + nom);
                    }
                Titre grandi = q, petit = q;
                grandi.partTitre = 200;
                petit.partArtiste = 50;
                verifier(Titre::depuisJson(grandi.versJson()) == grandi && titres::apercu(grandi, QSize(960, 540), 25, 180, 95) != mi
                             && titres::apercu(petit, QSize(960, 540), 25, 180, 95) != mi
                             && vide(titres::apercu(grandi, QSize(960, 540), 25, 180, 0)) && vide(titres::apercu(grandi, QSize(960, 540), 25, 180, 179)),
                         "bandeau, style : taille du titre et de l'artiste : " + nom);
                q.couleur = Qt::red;
                titres::reglerStyleClip(q, st.cle);
                verifier(q.couleur == QColor(Qt::red), "bandeau, style : couleur choisie gardée : " + nom);
            }
        }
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
        ti.entree = QStringLiteral("droite");
        m.modifierTitre(idT, ti);
        const QRectF bande(0, 0.42, 1, 0.16);
        const double xDebut = milieuRouge(rendre(m, 25), bande), xFin = milieuRouge(rendre(m, 40), bande);
        std::printf("        arrivée par la droite : milieu du rouge %.2f puis %.2f\n", xDebut, xFin);
        verifier(xDebut > 0.58 && std::abs(xFin - 0.5) < 0.05, "le titre arrive par la droite");
        ti.entree = QStringLiteral("rebond");
        m.modifierTitre(idT, ti);
        verifier(partRouge(rendre(m, 21), centre) < rouge && partRouge(rendre(m, 40), centre) > 0.2,
                 "zoom avec rebond : petit au début, normal ensuite");

        // générique qui défile (suite d'images)
        Titre g = titres::parDefaut(QStringLiteral("generique"));
        g.texte = QStringLiteral("Ligne 1\nLigne 2\nLigne 3");
        const int idG = m.ajouterTitre(g, 100);
        verifier(idG != 0, "générique ajouté");
        const QImage gi = rendre(m, m.clip(idG).debut + 10);
        verifier(!gi.isNull(), "générique rendu");

        // long générique : taper du texte ne bloque pas, il défile du bas vers le haut, coupé il continue
        {
            Moteur mg;
            mg.ajouterALaFin(video);
            Titre lg = titres::parDefaut(QStringLiteral("generique"));
            lg.couleur = QColor(230, 20, 20);
            lg.ombre = lg.contour = false;
            QStringList texte;
            for (int i = 0; i < 80; ++i)
                texte << QStringLiteral("NOM NUMERO %1").arg(i);
            lg.texte = texte.join(QLatin1Char('\n'));
            const int id = mg.ajouterTitre(lg, 0);
            QElapsedTimer ch;
            qint64 pire = 0;
            for (int i = 0; i < 5; ++i) { // comme en tapant
                lg.texte += QStringLiteral(" mot%1-%2").arg(i).arg(QDateTime::currentMSecsSinceEpoch());
                ch.restart();
                mg.modifierTitre(id, lg);
                pire = std::max(pire, ch.elapsed());
            }
            std::printf("        long générique (%d images) : retouche la plus longue %lld ms\n", mg.clip(id).duree(), pire);
            verifier(pire < 400, "générique : taper du texte ne bloque pas");
            verifier(mg.clip(id).duree() == titres::dureeConseillee(lg, mg.tailleImage(), mg.ips()),
                     "générique : la durée suit le texte");
            const int milieu = mg.clip(id).duree() / 2;
            const double r0 = partRouge(rendre(mg, 0), QRectF(0, 0, 1, 1)), r1 = partRouge(rendre(mg, milieu), QRectF(0, 0, 1, 1));
            const QImage avantCoupe = rendre(mg, milieu + 20);
            // une image : le dessin direct de l'aperçu donne la même chose que le filtre
            const QImage direct = titres::apercu(lg, mg.tailleImage(), mg.ips(), mg.clip(id).duree(), milieu + 20);
            double ecartMax = 0;
            int lignesRouges = 0;
            for (int y = 0; y < direct.height(); ++y) {
                double a = 0, b = 0;
                for (int x = 0; x < direct.width(); ++x) {
                    const QColor c = avantCoupe.pixelColor(x, y);
                    a += c.red() > 150 && c.green() < 80 && c.blue() < 80;
                    b += direct.pixelColor(x, y).alpha() > 150;
                }
                lignesRouges += b > 0;
                ecartMax = std::max(ecartMax, std::abs(a - b));
            }
            std::printf("        générique : rouge %.3f au début, %.3f au milieu ; %d lignes de pixels, écart %.0f pixels\n", r0, r1,
                        lignesRouges, ecartMax);
            verifier(r0 < 0.001 && r1 > 0.01 && ecartMax < direct.width() * 0.12, "générique : défile, comme l'aperçu");
            verifier(mg.couperA(milieu, id) && ecart(rendre(mg, milieu + 20), avantCoupe) < 0.5,
                     "générique coupé : la suite continue au lieu de recommencer");
            mg.pause();
        }
        // le même en 4K : PIXANE_ESSAI_GENERIQUE=<vidéo 4K> [PIXANE_ESSAI_SORTIE=<dossier> : image et montage .mlt]
        if (const QString v4 = qEnvironmentVariable("PIXANE_ESSAI_GENERIQUE"); !v4.isEmpty()) {
            Moteur mg;
            mg.ajouterALaFin(v4);
            for (const QString &modele : {QStringLiteral("generique"), QStringLiteral("defilant")}) {
                Titre lg = titres::parDefaut(modele);
                QStringList texte;
                for (int i = 0; i < 150; ++i)
                    texte << QStringLiteral("Prénom Nom numéro %1").arg(i);
                lg.texte = texte.join(QLatin1Char('\n'));
                const int id = mg.ajouterTitre(lg, 0);
                QElapsedTimer ch;
                qint64 pire = 0;
                for (int i = 0; i < 4; ++i) {
                    lg.texte += QStringLiteral(" %1").arg(QDateTime::currentMSecsSinceEpoch());
                    ch.restart();
                    mg.modifierTitre(id, lg);
                    pire = std::max(pire, ch.elapsed());
                }
                std::printf("        %s de 150 lignes, %d x %d, %d images : %lld ms\n", qPrintable(modele),
                            mg.tailleImage().width(), mg.tailleImage().height(), mg.clip(id).duree(), pire);
                const QString dossier = qEnvironmentVariable("PIXANE_ESSAI_SORTIE");
                if (!dossier.isEmpty()) {
                    rendre(mg, mg.clip(id).debut + 300).save(dossier + "/" + modele + ".png");
                    mg.enregistrerMontage(dossier + "/" + modele + ".mlt");
                }
                verifier(pire < 1500, "long générique en 4K");
                mg.annuler();
            }
            mg.pause();
        }
        // visualiseur : chaque place est vraiment à sa place
        {
            auto centre = [](int style, int position, int largeur) {
                visu::Reglages r;
                r.style = style;
                visu::zone(position, largeur, 30, r);
                QImage im(640, 360, QImage::Format_RGBA8888);
                im.fill(Qt::transparent);
                float bandes[visu::BANDES];
                for (float &b : bandes)
                    b = 0.8f;
                visu::dessiner(im.bits(), 640, 360, r, bandes);
                double sx = 0, sy = 0, n = 0;
                for (int y = 0; y < 360; ++y)
                    for (int x = 0; x < 640; ++x)
                        if (im.pixelColor(x, y).alpha() > 60) {
                            sx += x;
                            sy += y;
                            ++n;
                        }
                return n ? QPointF(sx / n / 640, sy / n / 360) : QPointF(-1, -1);
            };
            for (int style : {int(visu::Barres), int(visu::Miroir), int(visu::Cercle), int(visu::Onde)}) {
                bool juste = true;
                for (int i = 0; i < 9; ++i) {
                    const QPointF c = centre(style, i, style == visu::Cercle ? 90 : i % 3 == 1 ? 90 : 45);
                    juste = juste && (i % 3 == 0 ? c.x() < 0.36 : i % 3 == 1 ? std::abs(c.x() - 0.5) < 0.02 : c.x() > 0.64)
                            && (i / 3 == 0 ? c.y() < 0.36 : i / 3 == 1 ? std::abs(c.y() - 0.5) < 0.12 : c.y() > 0.64);
                    std::printf(i ? " (%.2f %.2f)" : "        style : (%.2f %.2f)", c.x(), c.y());
                }
                std::printf("\n");
                verifier(juste, "visualiseur : les neuf places");
            }
        }

        // texte défilant (bandeau) : entre par la droite, sort par la gauche
        {
            Moteur md;
            md.ajouterALaFin(video);
            Titre d = titres::parDefaut(QStringLiteral("defilant"));
            d.texte = QStringLiteral("ESSAI DEFILANT");
            d.fond = d.ombre = false;
            d.couleur = QColor(230, 20, 20);
            d.vitesse = 1200;
            const int idD = md.ajouterTitre(d, 0);
            const int duree = md.clip(idD).duree();
            const int attendue = titres::dureeConseillee(d, md.tailleImage(), md.ips());
            const QRectF bas(0, 0.75, 1, 0.2);
            const double r0 = partRouge(rendre(md, 0), bas), r1 = partRouge(rendre(md, duree / 2), bas),
                         r2 = partRouge(rendre(md, duree - 1), bas);
            std::printf("        texte défilant : %d images (%d conseillées), rouge %.3f / %.3f / %.3f\n", duree,
                        attendue, r0, r1, r2);
            verifier(duree == attendue && r0 < 0.001 && r1 > 0.003 && r2 < 0.001,
                     "texte défilant : durée juste, il traverse l'image de droite à gauche");
            md.pause();
        }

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
        {   // ce que la fenêtre d'exportation signale ; chaque changement est annulé
            const int a1 = m.pisteAudio(0), v1 = m.pisteVideo(0), sonDeA = m.lies(a).last();
            const QString nomA1 = m.piste(a1).nom, nomV1 = m.piste(v1).nom, nomVideo = QFileInfo(video).fileName();
            verifier(m.controlePistes() == ControlePistes{}, "exportation : rien à signaler");
            m.reglerPiste(a1, false, true);
            verifier(m.controlePistes() == ControlePistes{true, {nomA1}, {}, {}}, "exportation : A1 coupée, aucun son");
            m.annuler();
            m.reglerPiste(v1, true, false);
            verifier(m.controlePistes() == ControlePistes{false, {}, {nomV1}, {}}, "exportation : V1 masquée");
            m.annuler();
            m.reglerPiste(m.pisteAudio(1), false, true);
            verifier(m.controlePistes() == ControlePistes{}, "exportation : piste coupée mais vide, pas signalée");
            m.annuler();
            m.delier(sonDeA);
            m.supprimer(sonDeA, false);
            verifier(m.controlePistes() == ControlePistes{false, {}, {}, {nomVideo}}, "exportation : une vidéo sans son");
            m.annuler();
            m.annuler();
            verifier(m.controlePistes() == ControlePistes{} && m.clips().size() == 4, "exportation : tout est remis");
        }
        m.reglerPiste(m.pisteAudio(0), false, true);
        verifier(volume(m, 50) >= 0 && volume(m, 50) < 0.0001, "A1 coupée : silence");
        m.annuler();

        // volume d'un clip de son : -6 dB = moitié ; points de 0 dB à muet
        const int sonA = m.lies(a).last();
        verifier(m.reglerVolume(sonA, -6.0206, {}), "volume du clip à -6 dB");
        const double moitie = volume(m, 50);
        verifier(std::abs(moitie / son - 0.5) < 0.03, qPrintable(QStringLiteral("-6 dB : son divisé par 2 (%1)").arg(moitie / son, 0, 'f', 3)));
        const ClipPose cs = m.clip(sonA);
        QMap<int, double> pts{{cs.entree, 0.0}, {cs.entree + 100, Moteur::VOLUME_MIN}};
        verifier(m.reglerVolume(sonA, 0, pts), "deux points de volume (0 dB puis muet)");
        const double v0 = volume(m, 2), v50 = volume(m, 50), v100 = volume(m, 105);
        verifier(v0 > son * 0.8 && v50 < v0 && v50 > 0 && v100 < 0.0001,
                 qPrintable(QStringLiteral("le volume suit les points (%1 / %2 / %3)").arg(v0).arg(v50).arg(v100)));
        verifier(std::abs(m.clip(sonA).volumeA(cs.entree + 50) - (-30)) < 0.01, "volume calculé entre deux points : -30 dB");
        projetVolume = m.versJson(QDir::tempPath());
        pointsVolume = pts;
        idSonVolume = sonA;
        m.annuler(); // les réglages de volume qui se suivent sur un clip = une seule étape
        verifier(m.clip(sonA).volumeDb == 0 && m.clip(sonA).pointsVolume.isEmpty() && m.clips().size() == 4,
                 "Annuler (une fois) : volume d'origine");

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
        // relier : l'image et le son (décalés) se déplacent de nouveau ensemble, le décalage gardé
        {
            const int son = m.clipsDe(m.pisteAudio(0)).first().id;
            verifier(m.lier({a, son}) && m.lies(a).size() == 2, "relier l'image et le son");
            verifier(m.deplacer(son, 40) && m.clip(son).debut == 40 && m.clip(a).debut == 50,
                     "reliés : déplacer le son déplace aussi l'image (décalage de 10 images gardé)");
            m.annuler();
            m.annuler();
            verifier(m.lies(a).size() == 1 && m.clip(a).debut == 10, "Annuler : de nouveau déliés");
        }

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
    // --- vignettes des clips (bande d'images du fichier)
    {
        QElapsedTimer chrono;
        chrono.start();
        const std::atomic_bool arret{false};
        const Vignettes::Bande b = Vignettes::calculer(video, false, arret);
        std::printf("        vignettes : %d de %dx%d en %lld ms, pas %.0f s\n", b.nombre(), b.largeur, b.image.height(),
                    chrono.elapsed(), b.pas);
        verifier(b.valide() && b.nombre() == 6 && b.largeur == 96 && b.image.height() == Vignettes::HAUTEUR,
                 "vignettes : une par seconde, aux proportions de la vidéo");
        // essai_son.mp4 : bleu #2850d0
        const QColor c = b.a(2).pixelColor(b.largeur / 2, 40);
        verifier(std::abs(c.red() - 40) < 20 && std::abs(c.green() - 80) < 20 && std::abs(c.blue() - 208) < 20,
                 "vignettes : l'image du fichier");
    }
    // --- marqueurs : poser, déplacer, annuler, projet, chapitres
    {
        Moteur m;
        m.ajouterALaFin(video);
        m.ajouterALaFin(video);
        verifier(m.ajouterMarqueur(50, QStringLiteral("Refrain"), 2) && m.ajouterMarqueur(10) && !m.ajouterMarqueur(10),
                 "marqueurs : poser (un seul par image)");
        verifier(m.marqueurs().size() == 2 && m.marqueurs()[0].position == 10, "marqueurs : triés");
        verifier(m.marqueurSuivant(10) == 50 && m.marqueurPrecedent(50) == 10 && m.marqueurSuivant(50) == -1,
                 "marqueurs : suivant / précédent");
        Marqueur n = m.marqueurs()[1];
        n.position = 125;
        verifier(m.modifierMarqueur(50, n) && m.marqueurs()[1].position == 125 && m.marqueurs()[1].nom == "Refrain",
                 "marqueurs : déplacer");
        m.annuler();
        verifier(m.marqueurs()[1].position == 50, "marqueurs : annuler");
        const QJsonObject j = m.versJson(QString());
        Moteur m2;
        m2.depuisJson(j, QString());
        verifier(m2.marqueurs() == m.marqueurs(), "marqueurs gardés dans le projet");
        const QString ch = m.chapitres();
        std::printf("        chapitres : %s\n", qPrintable(QString(ch).replace(QLatin1Char('\n'), QStringLiteral(" | "))));
        verifier(ch.startsWith(QStringLiteral("0:00 ")) && ch.contains(QStringLiteral("0:02 Refrain")),
                 "chapitres pour YouTube");
        verifier(m.supprimerMarqueurs() && m.marqueurs().isEmpty(), "supprimer tous les marqueurs");
        m.pause();
        m2.pause();
    }
    // --- rassembler le projet : fichiers copiés dans un dossier, projet relu depuis là
    {
        const QString dossier = QDir::tempPath() + QStringLiteral("/pixane-essai-rassembler");
        QDir(dossier).removeRecursively();
        Moteur m;
        m.ajouterALaFin(video);
        m.ajouterALaFin(video);
        Titre t;
        t.texte = QStringLiteral("Bonjour");
        m.ajouterTitre(t, 0);
        const QJsonObject projet{{"format", "Pixane Video"},
                                 {"montage", m.versJson(QString())},
                                 {"medias", QJsonArray{video, QStringLiteral("C:/introuvable/absent.mp4")}}};
        qint64 taille = 0;
        const QStringList l = rassembler::fichiers(projet, &taille);
        verifier(l.size() == 2 && taille == QFileInfo(video).size(), "rassembler : fichiers du projet, sans doublon");
        int appels = 0;
        const rassembler::Bilan b = rassembler::rassembler(projet, dossier, QStringLiteral("Essai.pixvid"),
                                                           [&](qint64, qint64) { return ++appels > 0; });
        std::printf("        rassemblé : %d fichier(s), %lld octets, %d manquant(s) %s\n", b.fichiers, b.octets,
                    int(b.manquants.size()), qPrintable(b.erreur));
        const QString copie = dossier + QStringLiteral("/Médias/") + QFileInfo(video).fileName();
        verifier(b.fini && b.fichiers == 1 && b.manquants.size() == 1 && QFileInfo(copie).size() == QFileInfo(video).size(),
                 "rassembler : vidéo copiée dans Médias, fichier absent signalé");
        QFile f(b.projet);
        f.open(QIODevice::ReadOnly);
        const QJsonObject relu = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        {
        Moteur m2;
        verifier(m2.depuisJson(relu.value("montage").toObject(), dossier) && m2.clips().size() == m.clips().size(),
                 "rassembler : projet relu, mêmes clips");
        bool tousCopies = true;
        for (const ClipPose &c : m2.clips())
            if (!c.estTitre)
                tousCopies &= QDir::cleanPath(c.chemin) == QDir::cleanPath(copie);
        verifier(tousCopies, "rassembler : les clips utilisent la copie");
        m2.pause();
        } // copie refermée : le dossier peut être déplacé
        // le dossier déplacé : le projet retrouve ses fichiers (chemins relatifs)
        const QString deplace = dossier + QStringLiteral("-deplace");
        QDir(deplace).removeRecursively();
        verifier(QDir().rename(dossier, deplace), "rassembler : dossier déplacé");
        QJsonObject montage = relu.value("montage").toObject();
        QJsonArray clips;
        for (const QJsonValue &v : montage.value("clips").toArray()) {
            QJsonObject c = v.toObject();
            if (c.contains("chemin"))
                c.insert("chemin", QStringLiteral("C:/ailleurs/") + QFileInfo(c.value("chemin").toString()).fileName());
            clips.append(c);
        }
        montage.insert("clips", clips);
        Moteur m3;
        QStringList manquants;
        verifier(m3.depuisJson(montage, deplace, &manquants) && manquants.isEmpty() && m3.clips().size() == m.clips().size(),
                 "rassembler : dossier déplacé, fichiers retrouvés");
        m.pause();
        m3.pause();
        QDir(deplace).removeRecursively();
    }
    // --- rythme : piste de clics à 120 bpm (un temps fort sur 4), fabriquée ici
    {
        const QString wav = QDir::tempPath() + QStringLiteral("/pixane-essai-rythme.wav");
        constexpr int F = 48000, SECONDES = 12;
        QByteArray pcm;
        pcm.resize(F * SECONDES * 4);
        auto *e = reinterpret_cast<qint16 *>(pcm.data());
        quint32 graine = 12345;
        for (int i = 0; i < F * SECONDES; ++i) {
            const double t = double(i) / F;
            const double depuis = std::fmod(t - 0.25 + 10, 0.5); // clics à 0,25 s puis toutes les 0,5 s
            const int numero = int(std::floor((t - 0.25) / 0.5 + 1e-9));
            double v = 0.02 * std::sin(2 * 3.14159265 * 110 * t); // fond grave continu
            if (t >= 0.25 && depuis < 0.03) {
                graine = graine * 1664525u + 1013904223u;
                const double bruit = (int((graine >> 8) & 0xFFFF) - 32768) / 32768.0;
                v += (numero % 4 == 0 ? 0.9 : 0.5) * bruit * std::exp(-depuis * 120);
            }
            e[2 * i] = e[2 * i + 1] = qint16(std::clamp(v, -1.0, 1.0) * 32000);
        }
        QFile f(wav);
        f.open(QIODevice::WriteOnly);
        QDataStream d(&f);
        d.setByteOrder(QDataStream::LittleEndian);
        f.write("RIFF");
        d << quint32(36 + pcm.size());
        f.write("WAVEfmt ");
        d << quint32(16) << quint16(1) << quint16(2) << quint32(F) << quint32(F * 4) << quint16(4) << quint16(16);
        f.write("data");
        d << quint32(pcm.size());
        f.write(pcm);
        f.close();
        QElapsedTimer chrono;
        chrono.start();
        const rythme::Resultat r = rythme::analyser(wav);
        int justes = 0;
        for (double t : r.temps) {
            const double k = std::round((t - 0.25) / 0.5);
            if (std::abs(t - (0.25 + k * 0.5)) < 0.04)
                ++justes;
        }
        std::printf("        rythme : %.1f bpm, %d temps dont %d sur les clics, premier temps fort n° %d, %lld ms\n",
                    r.bpm, int(r.temps.size()), justes, r.premierDuTemps, chrono.elapsed());
        for (double t : r.temps)
            std::printf(" %.2f", t);
        std::printf("\n");
        verifier(r.valide && std::abs(r.bpm - 120) < 2, "rythme : tempo 120 bpm");
        verifier(r.temps.size() >= 20 && justes >= r.temps.size() - 2, "rythme : les temps tombent sur les clics");
        if (!r.temps.isEmpty()) {
            const double fort = r.temps.value(r.premierDuTemps);
            const double k = std::round((fort - 0.25) / 0.5);
            verifier(int(k) % 4 == 0, "rythme : temps forts trouvés (1 sur 4)");
        }
        // une partie du fichier seulement (de 3 à 9 s)
        const rythme::Resultat p = rythme::analyser(wav, 3, 9);
        verifier(p.valide && !p.temps.isEmpty() && p.temps.first() >= 3 && p.temps.last() < 9.05
                     && std::abs(p.temps.first() - 3.25) < 0.04,
                 "rythme : une partie du fichier, temps comptés depuis le début du fichier");
        QFile::remove(wav);
    }
    // --- copier / coller, coller les effets
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const int b = m.ajouterALaFin(video);
        Effets e;
        e.luminosite = 30;
        e.rotation = 10;
        m.reglerEffets(a, e);
        const int avant = int(m.clips().size());
        verifier(m.copier(a) && m.peutColler(), "copier un clip (avec son son lié)");
        const QVector<int> poses = m.coller(400);
        verifier(poses.size() == int(m.lies(a).size()) && int(m.clips().size()) == avant + poses.size(),
                 "coller : le clip et son son lié");
        const ClipPose c = m.clip(poses.first());
        verifier(c.debut == 400 && c.effets.luminosite == 30 && c.lien != 0 && c.lien != m.clip(a).lien,
                 "coller : à la tête de lecture, avec ses effets, lié à part");
        verifier(m.lies(poses.first()).size() == poses.size(), "coller : image et son collés restent liés");
        verifier(m.collerEffets(b) && m.clip(b).effets.rotation == 10, "coller les effets sur un autre clip");
        m.annuler();
        verifier(m.clip(b).effets.rotation == 0, "annuler « coller les effets »");
        m.annuler();
        verifier(int(m.clips().size()) == avant, "annuler « coller »");
        // Alt + glisser : une copie posée ailleurs, l'original reste à sa place
        {
            const int nb = int(m.clips().size());
            const int debutA = m.clip(a).debut;
            const QVector<int> d = m.dupliquer(a, 900);
            verifier(d.size() == int(m.lies(a).size()) && int(m.clips().size()) == nb + d.size() && m.clip(a).debut == debutA
                         && m.clip(d.first()).debut == 900 && m.clip(d.first()).effets.luminosite == 30
                         && m.lies(d.first()).size() == d.size() && m.clip(d.first()).lien != m.clip(a).lien,
                     "Alt + glisser : copie à 900 avec son son lié et ses effets, original à sa place");
            m.annuler();
            verifier(int(m.clips().size()) == nb, "annuler « dupliquer »");
            const auto parties = infosfichier::lire(video);
            const QString t = infosfichier::enTexte(parties);
            verifier(parties.size() >= 3 && t.contains(QStringLiteral("1280 × 720")) && t.contains(QStringLiteral("h264"))
                         && t.contains(QStringLiteral("aac")) && t.contains(QStringLiteral("25 images/s")),
                     "informations sur le fichier : général, vidéo (1280 × 720, H.264, 25 i/s), son (AAC)");
            // « Comme le fichier d'origine » : format, codecs, débit repris du fichier ; taille : celle du montage
            exportation::Reglages base;
            base.format = QStringLiteral("webm");
            base.video = QStringLiteral("vp9");
            base.son = QStringLiteral("opus");
            bool lu = false;
            const exportation::Reglages o = exportation::depuisFichier(video, base, QSize(1920, 1080), &lu);
            verifier(lu && o.format == QLatin1String("mp4") && o.video == QLatin1String("h264") && o.son == QLatin1String("aac")
                         && o.debit > 0 && o.cote == 0,
                     qPrintable(QStringLiteral("comme le fichier d'origine : MP4, H.264, AAC, %1 Mb/s, taille du montage").arg(o.debit)));
        }
        // coller par-dessus un clip : la place est libérée (pas de chevauchement)
        m.coller(100);
        QVector<ClipPose> v1 = m.clipsV1();
        bool chevauche = false;
        for (int i = 1; i < v1.size(); ++i)
            chevauche |= v1[i - 1].fin() > v1[i].debut;
        verifier(!chevauche, "coller par-dessus : pas de chevauchement");
        m.pause();
    }
    // --- polices installées pendant que le programme tourne (dossier d'essai, jamais celui de Windows)
    {
        const QString d = QDir::temp().filePath(QStringLiteral("pixane-essai-polices"));
        QDir(d).removeRecursively();
        QDir().mkpath(d);
        SurveillancePolices s(nullptr, {d});
        const QString source = qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows")) + QStringLiteral("/Fonts/consola.ttf");
        QFile::copy(source, d + QStringLiteral("/essai-police.ttf"));
        const QStringList f = s.verifier();
        verifier(f.contains(QStringLiteral("Consolas")), qPrintable(QStringLiteral("police ajoutée à chaud : %1").arg(f.join(", "))));
        QFile::remove(d + QStringLiteral("/essai-police.ttf"));
        verifier(s.verifier().isEmpty(), "police retirée : rien de nouveau");
        QDir(d).removeRecursively();
    }
    // --- effets de base : couleurs, recadrage, zoom / position (Ken Burns), rotation
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const QImage depart = rendre(m, 20);
        const double l0 = lumiere(depart);
        const QRectF coin(0, 0, 0.08, 0.08), centre(0.4, 0.4, 0.2, 0.2), gauche(0, 0.3, 0.2, 0.4);
        Moteur::s_delaiFusion = 600000; // les rendus intercalés sont lents : garder une seule étape
        Effets e;
        e.luminosite = 40;
        verifier(m.reglerEffets(a, e), "effets : luminosité +40");
        const double l1 = lumiere(rendre(m, 20));
        verifier(l1 > l0 + 20, qPrintable(QStringLiteral("image plus claire (%1 -> %2)").arg(l0).arg(l1)));
        e = Effets{};
        e.saturation = 0;
        m.reglerEffets(a, e);
        {
            const QImage i = rendre(m, 20);
            const QColor c = i.pixelColor(i.width() / 2, i.height() / 2);
            const QColor c0 = depart.pixelColor(depart.width() / 2, depart.height() / 2);
            verifier(std::abs(c.red() - c.blue()) < 6 && std::abs(c0.red() - c0.blue()) > 60,
                     "saturation 0 : image en gris");
        }
        e = Effets{};
        e.gauche = 25;
        m.reglerEffets(a, e);
        {
            const QImage i = rendre(m, 20);
            verifier(lumiere(i, gauche) < 3 && std::abs(lumiere(i, centre) - lumiere(depart, centre)) < 3,
                     "recadrage à gauche : bord retiré (fond noir), centre intact");
        }
        e = Effets{};
        e.zoom = 50;
        m.reglerEffets(a, e);
        {
            const QImage i = rendre(m, 20);
            verifier(lumiere(i, coin) < 3 && std::abs(lumiere(i, centre) - lumiere(depart, centre)) < 4,
                     "zoom 50 % : l'image rapetisse au milieu");
        }
        e.zoom = 100;
        e.rotation = 45;
        m.reglerEffets(a, e);
        verifier(lumiere(rendre(m, 20), QRectF(0, 0, 0.03, 0.03)) < 3, "rotation 45° : les coins se vident");
        e = Effets{};
        e.anime = true;
        e.zoom = 50;
        e.zoomFin = 100;
        m.reglerEffets(a, e);
        const int fin = m.clip(a).duree() - 1;
        const double debutCoin = lumiere(rendre(m, 0), coin), finCoin = lumiere(rendre(m, fin), coin);
        verifier(debutCoin < 3 && finCoin > l0 - 5,
                 qPrintable(QStringLiteral("Ken Burns : zoom 50 % -> 100 % (coin %1 -> %2)").arg(debutCoin).arg(finCoin)));
        {   // images clés : opacité 0 -> 100 sur les 40 premières images, luminosité qui monte puis redescend
            Effets k;
            const int e0 = m.clip(a).entree;
            k.cles[QStringLiteral("opacite")] = Cles{{e0, Cle{0, 0}}, {e0 + 40, Cle{100, 1}}};
            k.cles[QStringLiteral("luminosite")] = Cles{{e0 + 60, Cle{0, 3}}, {e0 + 80, Cle{60, 4}}, {e0 + 100, Cle{0, 1}}};
            k.cles[QStringLiteral("rotation")] = Cles{{e0 + 110, Cle{0, 1}}, {e0 + 120, Cle{45, 1}}};
            verifier(m.reglerEffets(a, k), "images clés posées");
            verifier(std::abs(k.a(QStringLiteral("opacite"), e0 + 20) - 50) < 1e-6
                         && std::abs(k.a(QStringLiteral("luminosite"), e0 + 70) - 45) < 1e-6
                         && std::abs(k.a(QStringLiteral("luminosite"), e0 + 99) - 60) < 1e-6,
                     "images clés : valeurs entre deux clés (régulière, qui ralentit, par saut)");
            const double o0 = lumiere(rendre(m, 0)), o20 = lumiere(rendre(m, 20)), o40 = lumiere(rendre(m, 40));
            verifier(o0 < 3 && o20 > o0 + 5 && o40 > o20 + 5,
                     qPrintable(QStringLiteral("images clés : l'opacité monte (%1 -> %2 -> %3)").arg(o0).arg(o20).arg(o40)));
            const double b60 = lumiere(rendre(m, 60)), b80 = lumiere(rendre(m, 80)), b101 = lumiere(rendre(m, 101));
            verifier(b80 > b60 + 15 && b101 < b80 - 15,
                     qPrintable(QStringLiteral("images clés : la luminosité monte puis retombe (%1, %2, %3)").arg(b60).arg(b80).arg(b101)));
            verifier(lumiere(rendre(m, 105), QRectF(0, 0, 0.03, 0.03)) > 3 && lumiere(rendre(m, 125), QRectF(0, 0, 0.03, 0.03)) < 3,
                     "images clés : la rotation arrive à 45°");
            Moteur m3;
            m3.depuisJson(m.versJson(QDir::tempPath()), QDir::tempPath());
            verifier(m3.clip(a).effets == k, "images clés gardées dans le projet");
            m.reglerEffets(a, e);
        }
        {   // recadrage automatique : format vertical, le cadre suit le sujet
            Moteur mr;
            const int id = mr.ajouterALaFin(video);
            const QSize avant = mr.tailleImage();
            mr.changerFormat(QSize(1080, 1920));
            verifier(mr.tailleImage() == QSize(1080, 1920) && std::abs(mr.rapportAffichage() - 0.5625) < 1e-3,
                     "format du montage : vertical 9:16");
            const ClipPose c = mr.clip(id);
            // sujet à gauche pendant 2 s, puis à droite (passage brusque) : le cadre glisse de l'un à l'autre
            QVector<recadrageauto::Point> pts;
            for (double t = 0; t < 6; t += 0.25)
                pts << recadrageauto::Point{t, t < 2 ? 0.25 : 0.75, 0.5, 0.2};
            const double k = mr.facteurCadrage(QStringLiteral("remplir"), c.chemin);
            const Effets e = recadrageauto::recadrer(c.effets, pts, c, mr.ips(), k, true);
            const double x0 = e.a(QStringLiteral("x"), c.entree), x5 = e.a(QStringLiteral("x"), c.entree + int(5 * mr.ips()));
            verifier(e.cadrage == QLatin1String("remplir") && x0 > 20 && x5 < -20 && e.cles.value(QStringLiteral("x")).size() < 30,
                     qPrintable(QStringLiteral("recadrage : le cadre suit le sujet (%1 -> %2, %3 images clés, k %4)")
                                    .arg(x0).arg(x5).arg(e.cles.value(QStringLiteral("x")).size()).arg(k)));
            const double borne = 50 * (k - 1);
            bool dedans = true;
            for (const Cle &cl : e.cles.value(QStringLiteral("x")))
                dedans = dedans && std::abs(cl.valeur) <= borne + 1e-6;
            verifier(dedans, "recadrage : jamais de bord vide");
            // un sujet qui tremble un peu autour du centre : le cadre ne bouge pas
            QVector<recadrageauto::Point> calme;
            for (double t = 0; t < 6; t += 0.25)
                calme << recadrageauto::Point{t, 0.5 + 0.03 * std::sin(t * 7), 0.5, 0.2};
            const Effets ec = recadrageauto::recadrer(c.effets, calme, c, mr.ips(), k, true);
            verifier(!ec.aDesCles(QStringLiteral("x")) && std::abs(ec.x) < 2, "recadrage : sujet presque immobile, cadre fixe");
            // l'image rendue : le côté gauche de la vidéo au début
            mr.reglerEffets(id, e);
            const QImage im = rendre(mr, c.debut + 2);
            verifier(im.width() == 1080 && im.height() == 1920 && lumiere(im) > 10, "recadrage : image verticale remplie");
            // analyse réelle par pixane-ia (avec le modèle s'il est là)
            QString erreur;
            QFile::remove(recadrageauto::cheminAnalyse(video));
            const bool ok = recadrageauto::analyser(video, &erreur, [](int) { return true; });
            const auto lus = recadrageauto::lire(video);
            verifier(ok && lus.size() >= 4 && lus.first().t < 0.3,
                     qPrintable(QStringLiteral("recadrage : analyse du fichier (%1 instants) %2").arg(lus.size()).arg(erreur)));
            mr.changerFormat(avant);
            verifier(mr.tailleImage() == avant, "format du montage : retour à l'ancien");
            if (const QString vr = qEnvironmentVariable("PIXANE_ESSAI_RECADRAGE"); !vr.isEmpty()) { // images à regarder
                Moteur mv;
                const int iv = mv.ajouterALaFin(vr);
                mv.changerFormat(QSize(1080, 1920));
                recadrageauto::analyser(vr, nullptr, [](int) { return true; });
                const ClipPose cv = mv.clip(iv);
                mv.reglerEffets(iv, recadrageauto::recadrer(cv.effets, recadrageauto::lire(vr), cv, mv.ips(),
                                                            mv.facteurCadrage(QStringLiteral("remplir"), vr), true));
                const QString lieu = qEnvironmentVariable("PIXANE_ESSAI_LIEU");
                for (int i = 0; i < 12; ++i)
                    rendre(mv, cv.debut + cv.duree() * (i + 1) / 14).scaled(270, 480).save(QDir(lieu).filePath(QStringLiteral("vertical-%1.png").arg(i)));
            }
        }
        {   // fond vert et masque
            const QString sortie = qEnvironmentVariable("PIXANE_ESSAI_LIEU");
            m.reglerEffets(a, Effets{});
            // image : fond vert de studio, carré rouge au centre (une « personne »), bord vert-jaune (reflet)
            QImage vert(640, 360, QImage::Format_RGB32);
            vert.fill(QColor(30, 175, 70));
            {
                QPainter pt(&vert);
                pt.fillRect(QRect(240, 110, 160, 140), QColor(200, 40, 40));
            }
            const QString fichierVert = QDir::temp().filePath(QStringLiteral("pixane-essai-vert.png"));
            vert.save(fichierVert);
            const uint32_t trouvee = image::couleurDuFond(vert.convertToFormat(QImage::Format_RGBA8888).constBits(), 640, 360);
            verifier(std::abs(int((trouvee >> 8) & 255) - 175) < 12 && int((trouvee >> 16) & 255) < 60,
                     qPrintable(QStringLiteral("fond vert : couleur trouvée (#%1)").arg(trouvee, 6, 16, QLatin1Char('0'))));
            Moteur mv; // à part : les étapes d'annulation du montage « m » sont comptées plus bas
            const int va = mv.ajouterALaFin(video);
            const int pos = mv.clip(va).debut + 20;
            const int iv = mv.poser(fichierVert, mv.clip(va).debut, mv.pisteVideo(1));
            const QImage avant = rendre(mv, pos);
            Effets k;
            k.incruster = true;
            k.couleurFond = int(trouvee);
            mv.reglerEffets(iv, k);
            const QImage apres = rendre(mv, pos);
            mv.reglerEffets(iv, Effets{});
            mv.supprimer(iv, false);
            const QImage dessous = rendre(mv, pos);
            if (!sortie.isEmpty()) {
                avant.save(QDir(sortie).filePath(QStringLiteral("incruste-avant.png")));
                apres.save(QDir(sortie).filePath(QStringLiteral("incruste-apres.png")));
            }
            const QRectF coin(0.05, 0.05, 0.1, 0.1), milieu(0.45, 0.45, 0.1, 0.1);
            auto couleur = [](const QImage &i, QRectF z) {
                return i.pixelColor(int((z.x() + z.width() / 2) * i.width()), int((z.y() + z.height() / 2) * i.height()));
            };
            verifier(couleur(avant, coin).green() > 150, "fond vert : avant, le vert se voit");
            verifier(std::abs(lumiere(apres, coin) - lumiere(dessous, coin)) < 6,
                     qPrintable(QStringLiteral("fond vert : on voit la vidéo du dessous (%1 / %2)")
                                    .arg(lumiere(apres, coin)).arg(lumiere(dessous, coin))));
            verifier(couleur(apres, milieu).red() > 170 && couleur(apres, milieu).green() < 80,
                     "fond vert : la « personne » reste");
            const int posM = m.clip(a).debut + 20;
            // masque en ellipse : coins transparents (noirs, rien dessous), centre gardé
            Effets mq;
            mq.masque = 2;
            mq.masqueL = mq.masqueH = 50;
            const QImage dessousM = rendre(m, posM);
            m.reglerEffets(a, mq);
            const QImage ellipse = rendre(m, posM);
            if (!sortie.isEmpty())
                ellipse.save(QDir(sortie).filePath(QStringLiteral("masque.png")));
            verifier(lumiere(ellipse, coin) < 3 && std::abs(lumiere(ellipse, milieu) - lumiere(dessousM, milieu)) < 4,
                     "masque ellipse : les coins disparaissent, le centre reste");
            mq.masqueInverse = true;
            m.reglerEffets(a, mq);
            const QImage inverse = rendre(m, posM);
            verifier(lumiere(inverse, milieu) < 3 && std::abs(lumiere(inverse, coin) - lumiere(dessousM, coin)) < 4,
                     "masque inversé : le centre disparaît");
            mq.masqueInverse = false;
            mq.masque = 1;
            mq.cles[QStringLiteral("masque_x")] = Cles{{m.clip(a).entree + 10, Cle{25, 0}}, {m.clip(a).entree + 30, Cle{75, 0}}};
            m.reglerEffets(a, mq);
            const QRectF gauche(0.2, 0.45, 0.1, 0.1), droite(0.7, 0.45, 0.1, 0.1);
            const QImage m10 = rendre(m, m.clip(a).debut + 10), m30 = rendre(m, m.clip(a).debut + 30);
            verifier(lumiere(m10, gauche) > 3 && lumiere(m10, droite) < 3 && lumiere(m30, droite) > 3 && lumiere(m30, gauche) < 3,
                     "masque avec images clés : le rectangle se déplace");
            const Effets relu = Effets::depuisJson(mq.versJson());
            verifier(relu == mq && Effets::depuisJson(k.versJson()) == k, "fond vert et masque gardés dans le projet");
            m.reglerEffets(a, e);
        }
        {   // effets d'image : flou, netteté, vignette, grain, glitch
            m.reglerEffets(a, Effets{});
            const QImage ref = rendre(m, 20);
            auto ecartVoisins = [](const QImage &i) { // détail : différence moyenne entre pixels voisins
                double s = 0;
                int n = 0;
                for (int y = i.height() / 4; y < i.height() * 3 / 4; y += 3)
                    for (int x = i.width() / 4; x < i.width() * 3 / 4; x += 3, ++n)
                        s += std::abs(qGray(i.pixel(x, y)) - qGray(i.pixel(x + 1, y)));
                return n ? s / n : 0.0;
            };
            const QString sortie = qEnvironmentVariable("PIXANE_ESSAI_LIEU");
            auto essai = [&](double Effets::*champ, const char *nom) {
                Effets s;
                s.*champ = 80;
                m.reglerEffets(a, s);
                const QImage i = rendre(m, 20);
                if (!sortie.isEmpty())
                    i.save(QDir(sortie).filePath(QStringLiteral("style-%1.png").arg(QLatin1String(nom))));
                return i;
            };
            const double d0 = ecartVoisins(ref);
            const QImage fl = essai(&Effets::flou, "flou"), ne = essai(&Effets::nettete, "nettete");
            verifier(ecartVoisins(fl) < d0 * 0.8 + 0.01, qPrintable(QStringLiteral("flou : moins de détail (%1 -> %2)").arg(d0).arg(ecartVoisins(fl))));
            verifier(ecartVoisins(ne) >= d0, qPrintable(QStringLiteral("netteté : plus de détail (%1 -> %2)").arg(d0).arg(ecartVoisins(ne))));
            const QImage vi = essai(&Effets::vignette, "vignette");
            verifier(lumiere(vi, QRectF(0, 0, 0.06, 0.06)) < lumiere(ref, QRectF(0, 0, 0.06, 0.06)) * 0.6
                         && std::abs(lumiere(vi, centre) - lumiere(ref, centre)) < 10,
                     qPrintable(QStringLiteral("vignette : coins plus sombres (%1 -> %2), centre intact (%3 -> %4)")
                                    .arg(lumiere(ref, QRectF(0, 0, 0.06, 0.06))).arg(lumiere(vi, QRectF(0, 0, 0.06, 0.06)))
                                    .arg(lumiere(ref, centre)).arg(lumiere(vi, centre))));
            const QImage gr = essai(&Effets::grain, "grain");
            verifier(ecartVoisins(gr) > d0 + 3, "grain : du grain apparaît");
            const QImage db = essai(&Effets::debruit, "debruit");
            verifier(ecartVoisins(db) < d0 && db != ref,
                     qPrintable(QStringLiteral("réduire le bruit : image plus lisse (%1 -> %2)").arg(d0).arg(ecartVoisins(db))));
            {
                Effets x;
                x.debruit = 42;
                verifier(Effets::depuisJson(x.versJson()).debruit == 42 && !x.neutres(), "réduire le bruit : enregistré dans le projet");
            }
            const QImage gl = essai(&Effets::glitch, "glitch");
            verifier(gl != ref, "glitch : l'image est dérangée");
            Effets k;
            const int e0 = m.clip(a).entree;
            k.cles[QStringLiteral("flou")] = Cles{{e0 + 10, Cle{0, 0}}, {e0 + 30, Cle{100, 0}}};
            m.reglerEffets(a, k);
            verifier(ecartVoisins(rendre(m, 30)) < ecartVoisins(rendre(m, 10)) * 0.8 + 0.01, "flou avec images clés : l'image devient floue");
            // pile d'effets Pixane : tous les effets changent l'image ; projet enregistré puis relu ; effet coupé = sans effet
            int changes = 0, total = 0;
            for (const effets::Definition &d : effets::catalogue()) {
                if (effets::estSon(d.id)) // effets du son : essayés à part (groupe E)
                    continue;
                Effets p;
                EffetAjoute ea;
                ea.id = QString::fromLatin1(d.id);
                for (double x : effets::valeursParDefaut(d.id))
                    ea.valeurs << x;
                if (ea.id == QLatin1String("rayons"))
                    ea.valeurs[4] = 0; // image d'essai sombre : seuil au plus bas
                p.pile << ea;
                m.reglerEffets(a, p);
                ++total;
                if (rendre(m, 20) != ref)
                    ++changes;
                else
                    std::printf("  effet sans changement : %s\n", d.id);
            }
            verifier(changes == total, qPrintable(QStringLiteral("pile : %1 effets sur %2 changent l'image").arg(changes).arg(total)));
            Effets p2;
            p2.pile << EffetAjoute{QStringLiteral("vhs"), {55}, true} << EffetAjoute{QStringLiteral("miroir"), {3}, false};
            verifier(Effets::depuisJson(p2.versJson()) == p2, "pile : enregistrée puis relue à l'identique");
            p2.pile[0].actif = false;
            m.reglerEffets(a, p2);
            verifier(rendre(m, 20) == ref, "pile : effets décochés = image d'origine");
            // plugins OpenFX d'exemple (D:\dev-pixane\ofx-plugins, compilés par build-ofx-exemples.cmd)
            if (QDir(QStringLiteral("D:/dev-pixane/ofx-plugins")).exists()) {
                const std::vector<ofx::Plugin> &pl = ofx::plugins();
                for (const ofx::Plugin &x : pl) {
                    std::printf("  plugin OpenFX : %s (%s, %s) :", x.libelle.c_str(), x.id.c_str(), x.groupe.c_str());
                    for (const ofx::Parametre &q : x.parametres)
                        std::printf(" %s[%d %g..%g]", q.nom.c_str(), q.dimensions, q.min, q.max);
                    std::printf("\n");
                }
                verifier(ofx::plugin("net.sf.openfx.invertPlugin"), "OpenFX : plugin Invert trouvé");
                // directement : chaque pixel inversé
                QImage im(64, 36, QImage::Format_RGBA8888);
                im.fill(QColor(200, 50, 10, 255));
                const bool ok = effets::appliquer("ofx:net.sf.openfx.invertPlugin", im.bits(), im.width(), im.height(), {}, 0, 1);
                const QColor c = im.pixelColor(10, 10);
                verifier(ok && std::abs(c.red() - 55) <= 1 && std::abs(c.green() - 205) <= 1 && std::abs(c.blue() - 245) <= 1,
                         qPrintable(QStringLiteral("OpenFX : Invert inverse les couleurs (%1 %2 %3)").arg(c.red()).arg(c.green()).arg(c.blue())));
                // dans le montage (filtre pixane_pile) : image inversée
                Effets o;
                o.pile << EffetAjoute{QStringLiteral("ofx:net.sf.openfx.invertPlugin"), {}, true};
                m.reglerEffets(a, o);
                const QImage inv = rendre(m, 20);
                verifier(inv != ref, "OpenFX dans le montage : Invert change l'image");
                // Invert inverse aussi la transparence : deux fois de suite = image d'origine
                o.pile << EffetAjoute{QStringLiteral("ofx:net.sf.openfx.invertPlugin"), {}, true};
                m.reglerEffets(a, o);
                const QImage deux = rendre(m, 20);
                const QColor r0 = ref.pixelColor(ref.width() / 3, ref.height() / 2), r1 = deux.pixelColor(deux.width() / 3, deux.height() / 2);
                verifier(std::abs(r0.red() - r1.red()) <= 2 && std::abs(r0.green() - r1.green()) <= 2,
                         qPrintable(QStringLiteral("OpenFX dans le montage : Invert deux fois = image d'origine (%1 -> %2)").arg(r0.red()).arg(r1.red())));
                // un plugin avec réglages : les réglages changent l'image
                for (const ofx::Plugin &x : pl) {
                    if (x.parametres.empty() || x.parametres[0].type != ofx::Type::Reel)
                        continue;
                    const std::string id = std::string(ofx::PREFIXE) + x.id;
                    std::vector<double> v = effets::valeursParDefaut(id);
                    QImage i1(64, 36, QImage::Format_RGBA8888), i2;
                    i1.fill(QColor(100, 120, 140, 255));
                    i2 = i1.copy();
                    v[0] = x.parametres[0].min + (x.parametres[0].max - x.parametres[0].min) * 0.2;
                    const bool a1 = effets::appliquer(id, i1.bits(), 64, 36, v, 0, 1);
                    v[0] = x.parametres[0].min + (x.parametres[0].max - x.parametres[0].min) * 0.8;
                    const bool a2 = effets::appliquer(id, i2.bits(), 64, 36, v, 0, 1);
                    verifier(a1 && a2 && i1 != i2, qPrintable(QStringLiteral("OpenFX : le réglage « %1 » de %2 change l'image")
                                                                   .arg(QString::fromStdString(x.parametres[0].libelle), QString::fromStdString(x.libelle))));
                }
                verifier(!effets::appliquer("ofx:inconnu.absent", im.bits(), 64, 36, {}, 0, 1), "OpenFX : plugin absent refusé sans planter");
            }
            m.reglerEffets(a, e);
        }
        {   // étalonnage : roues, courbes, LUT, teinte
            const QImage ref = rendre(m, 20);
            const QColor c0 = ref.pixelColor(ref.width() / 2, ref.height() / 2);
            Effets g;
            g.lumieres.niveau = 60;
            m.reglerEffets(a, g);
            verifier(lumiere(rendre(m, 20)) > lumiere(ref) + 15, "étalonnage : roue des lumières +60 éclaircit");
            g = Effets{};
            g.moyens = {1, 0, 0}; // vers le rouge
            m.reglerEffets(a, g);
            {
                const QImage i = rendre(m, 20);
                const QColor c = i.pixelColor(i.width() / 2, i.height() / 2);
                verifier(c.red() - c.blue() > c0.red() - c0.blue() + 20, "étalonnage : roue des tons moyens vers le rouge");
            }
            g = Effets{};
            g.courbes[0] = {{0, 1}, {1, 0}}; // négatif
            m.reglerEffets(a, g);
            {
                const QImage i = rendre(m, 20);
                const QColor c = i.pixelColor(i.width() / 2, i.height() / 2);
                verifier(std::abs(c.red() - (255 - c0.red())) < 8 && std::abs(c.blue() - (255 - c0.blue())) < 8,
                         "étalonnage : courbe inversée = négatif");
            }
            verifier(std::abs(couleurs::courbe({{0, 0}, {0.5, 0.7}, {1, 1}}, 0.5) - 0.7) < 1e-9
                         && couleurs::courbe({{0, 0}, {0.5, 0.7}, {1, 1}}, 0.25) > 0.25,
                     "courbe : passe par ses points");
            // LUT 2×2×2 qui échange le rouge et le bleu
            const QString cube = QDir::temp().filePath(QStringLiteral("pixane-essai-é.cube"));
            {
                QFile f(cube);
                f.open(QIODevice::WriteOnly);
                QByteArray t = "TITLE \"essai\"\nLUT_3D_SIZE 2\n";
                for (int b = 0; b < 2; ++b)
                    for (int v = 0; v < 2; ++v)
                        for (int r = 0; r < 2; ++r)
                            t += QByteArray::number(b) + ' ' + QByteArray::number(v) + ' ' + QByteArray::number(r) + '\n';
                f.write(t);
            }
            g = Effets{};
            g.lut = cube;
            m.reglerEffets(a, g);
            {
                const QImage i = rendre(m, 20);
                const QColor c = i.pixelColor(i.width() / 2, i.height() / 2);
                verifier(std::abs(c.red() - c0.blue()) < 10 && std::abs(c.blue() - c0.red()) < 10,
                         qPrintable(QStringLiteral("LUT .cube (nom avec accent) : rouge et bleu échangés (%1,%2 -> %3,%4)")
                                        .arg(c0.red()).arg(c0.blue()).arg(c.red()).arg(c.blue())));
            }
            g.forceLut = 0;
            m.reglerEffets(a, g);
            {
                const QImage i = rendre(m, 20);
                const QColor c = i.pixelColor(i.width() / 2, i.height() / 2);
                verifier(std::abs(c.red() - c0.red()) < 8 && std::abs(c.blue() - c0.blue()) < 9, qPrintable(QStringLiteral("LUT à 0 % : rien ne change (%1 %2 %3 / %4 %5 %6)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c0.red()).arg(c0.green()).arg(c0.blue())));
            }
            g = Effets{};
            g.teinte = 100;
            m.reglerEffets(a, g);
            {
                const QImage i = rendre(m, 20);
                const QColor c = i.pixelColor(i.width() / 2, i.height() / 2);
                verifier(c.green() < c0.green() - 7, qPrintable(QStringLiteral("teinte +100 : moins de vert (%1 -> %2)").arg(c0.green()).arg(c.green())));
            }
            g.ombres = {0.3, -0.2, 10};
            g.courbes[2] = {{0, 0.1}, {1, 0.9}};
            g.lut = cube;
            g.forceLut = 40;
            m.reglerEffets(a, g);
            Moteur m3;
            m3.depuisJson(m.versJson(QDir::tempPath()), QDir::tempPath());
            verifier(m3.clip(a).effets == g, "étalonnage gardé dans le projet");
            verifier(!m.imageDuClip(a, 20, QSize(96, 54)).isNull(), "image du clip sans ses effets (balance des blancs)");
            QFile::remove(cube);
            m.reglerEffets(a, e);
        }
        Moteur m2;
        m2.depuisJson(m.versJson(QDir::tempPath()), QDir::tempPath());
        verifier(m2.clip(a).effets == e, "effets gardés dans le projet");
        verifier(!m.reglerEffets(m.lies(a).last(), e), "pas d'effets d'image sur un clip de son");
        int n = 0;
        while (m.annuler())
            ++n;
        verifier(n == 2 && m.clips().isEmpty(), qPrintable(QStringLiteral("effets : une étape d'annulation (%1 étapes en tout)").arg(n)));
        Moteur::s_delaiFusion = 2000;
        m.pause();
        m2.pause();
    }

    // --- vitesse : ralenti, accéléré, marche arrière ; image figée
    {
        Moteur m;
        const int a = m.ajouterALaFin(video);
        const int n = m.clip(a).duree();
        const int sonA = m.lies(a).last();
        verifier(m.reglerVitesse(a, 0.5, false), "ralenti à 50 %");
        verifier(m.clip(a).duree() == 2 * n && m.clip(sonA).duree() == 2 * n && m.clip(sonA).vitesse == 0.5,
                 qPrintable(QStringLiteral("50 % : deux fois plus long, image et son (%1 -> %2)").arg(n).arg(m.clip(a).duree())));
        verifier(!rendre(m, 2 * n - 5).isNull() && volume(m, n) > 0.001, "ralenti : image et son rendus");
        verifier(m.reglerVitesse(a, 2, false) && m.clip(a).duree() == n / 2, "accéléré à 200 % : deux fois plus court");
        verifier(m.reglerVitesse(a, 1, true) && m.clip(a).duree() == n && m.clip(a).inverse, "marche arrière à 100 %");
        verifier(!rendre(m, 10).isNull() && volume(m, 10) > 0.001, "marche arrière : image et son rendus");
        {
            const QString xml = QDir::temp().filePath(QStringLiteral("pixane-essai-vitesse.mlt"));
            m.enregistrerMontage(xml);
            QFile f(xml);
            verifier(f.open(QIODevice::ReadOnly) && f.readAll().contains("timewarp"), "montage exporté : lecteur « timewarp »");
        }
        verifier(m.reglerVitesse(a, 1, false) && m.clip(a).duree() == n && m.clip(a).entree == 0
                     && m.clip(a).sortie == n - 1,
                 "retour à 100 % : le clip d'origine");
        m.annuler();
        verifier(m.clip(a).inverse && m.clip(a).duree() == n, "Annuler : marche arrière (vitesse = une étape à la fois)");

        // ralenti contre le clip suivant : il s'arrête au clip suivant
        Moteur m2;
        const int c1 = m2.ajouterALaFin(video);
        m2.ajouterALaFin(video);
        verifier(m2.reglerVitesse(c1, 0.5, false) && m2.clip(c1).duree() == n && m2.clip(c1).entree == 0
                     && m2.clip(c1).sortie == n - 1,
                 "ralenti : le clip s'arrête au clip suivant (première moitié du passage)");
        const QJsonObject j = m2.versJson(QDir::tempPath());
        verifier(m2.figerImage(n / 2, c1), "figer l'image au milieu du 1er clip");
        int figees = 0, sons = 0;
        for (const ClipPose &c : m2.clips()) {
            figees += c.figee >= 0;
            sons += c.estSon;
        }
        verifier(figees == 1 && sons == 3 && m2.clips().size() == 6, "image figée : clip coupé, le son continue");
        const ClipPose *fg = nullptr;
        const auto tous = m2.clips();
        for (const ClipPose &c : tous)
            if (c.figee >= 0)
                fg = &c;
        verifier(fg && fg->debut == n / 2 && fg->duree() == n - n / 2 && std::abs(fg->figee - n / 4) <= 1,
                 qPrintable(QStringLiteral("image figée : image %1 du fichier (ralenti 50 %)").arg(fg ? fg->figee : -1)));
        verifier(!rendre(m2, n - 3).isNull(), "image figée rendue");
        {
            Moteur m3;
            m3.depuisJson(m2.versJson(QDir::tempPath()), QDir::tempPath());
            int f3 = 0;
            for (const ClipPose &c : m3.clips())
                f3 += c.figee >= 0;
            Moteur m4;
            m4.depuisJson(j, QDir::tempPath());
            verifier(f3 == 1 && m4.clip(c1).vitesse == 0.5 && m4.clip(c1).duree() == n,
                     "vitesse et image figée gardées dans le projet");
            m3.pause();
            m4.pause();
        }
        m.pause();
        m2.pause();
    }
    // vitesse sur une vraie vidéo qui bouge (3e argument, facultatif) : les images montrées sont les bonnes
    if (argc > 3) {
        const QString mouvement = QString::fromLocal8Bit(argv[3]);
        Moteur m;
        const int a = m.ajouterALaFin(mouvement);
        {
            // longueur du fichier à la cadence du montage (avant 0.10 : comptée à 25 i/s, fin perdue)
            Mlt::Profile pr;
            Mlt::Producer px(pr, mouvement.toUtf8().constData());
            pr.from_producer(px);
            Mlt::Producer juste(pr, mouvement.toUtf8().constData());
            verifier(m.clip(a).duree() == juste.get_length(),
                     qPrintable(QStringLiteral("vidéo qui bouge : longueur entière (%1 images à %2 i/s)")
                                    .arg(m.clip(a).duree()).arg(pr.fps())));
        }
        verifier(a && m.rogner(a, false, 200), "vidéo qui bouge : 200 premières images");
        const QImage i40 = rendre(m, 40), i80 = rendre(m, 80), i199 = rendre(m, 199), i150 = rendre(m, 150),
                     i60 = rendre(m, 60);
        const double different = ecart(i40, i80);
        m.reglerVitesse(a, 2, false);
        const double e2 = ecart(rendre(m, 40), i80);
        m.reglerVitesse(a, 1, true);
        const double e3 = ecart(rendre(m, 0), i199), e4 = ecart(rendre(m, 49), i150);
        m.reglerVitesse(a, 1, false);
        m.figerImage(60, a);
        const double e5 = ecart(rendre(m, 150), i60);
        std::printf("        écarts : images différentes %.1f ; 200 %% %.1f ; arrière %.1f / %.1f ; figée %.1f\n", different,
                    e2, e3, e4, e5);
        verifier(different > 3 * std::max({e2, e3, e4, e5}) && std::max({e2, e3, e4, e5}) < 6,
                 "vidéo qui bouge : accéléré, marche arrière et image figée montrent les bonnes images");
        m.pause();
    }

    // --- export en Final Cut Pro XML, puis relu par notre import
    {
        QTemporaryDir d;
        const QString xml = d.filePath(QStringLiteral("Essai & accents é.xml"));
        Moteur m;
        const int a = m.ajouterALaFin(video), b = m.ajouterALaFin(video), c = m.ajouterALaFin(video), e = m.ajouterALaFin(video);
        m.couperA(m.clip(a).debut + 100, a);
        const int v1 = m.pisteVideo(0);
        auto surV1 = [&] {
            QVector<ClipPose> l = m.clipsDe(v1);
            std::sort(l.begin(), l.end(), [](const ClipPose &x, const ClipPose &y) { return x.debut < y.debut; });
            return l;
        };
        (void)b;
        m.ajouterTransition(surV1()[0].id, surV1()[1].id, QStringLiteral("fondu"), 20);
        Effets ef = m.clip(c).effets;
        ef.opacite = 50;
        m.reglerEffets(c, ef);
        Fondu fo;
        fo.duree = 10;
        m.reglerFondu(c, true, fo);
        ef = m.clip(e).effets;
        ef.saturation = 0; // noir et blanc : à calculer
        m.reglerEffets(e, ef);
        Titre t;
        t.texte = QStringLiteral("Essai XML");
        const int titre = m.ajouterTitre(t, 10, m.pisteVideo(1) ? m.pisteVideo(1) : m.ajouterPiste(true));
        m.ajouterMarqueur(33, QStringLiteral("Repère"));
        const int nV1 = int(surV1().size());
        const auto p = exportmontage::preparer(m, xml);
        std::printf("        export XML : %d clips modifiables, %d calculés, %d Mo au plus\n", p.clips, int(p.elements.size()), int(p.octets >> 20));
        verifier(titre && p.elements.size() == 2 && p.ecartes == 0 && p.sansEffets == 0, "export XML : le titre et le clip en noir et blanc sont à calculer");
        for (const auto &x : p.elements) {
            QString err;
            double vu = 0;
            verifier(exportmontage::calculer(x, [&](double k) { vu = std::max(vu, k); return true; }, &err) && QFileInfo::exists(x.fichier),
                     qPrintable(QStringLiteral("export XML : %1 calculé %2").arg(QFileInfo(x.fichier).fileName(), err)));
            Mlt::Profile profil;
            Mlt::Producer lu(profil, x.fichier.toUtf8().constData());
            profil.from_producer(lu);
            Mlt::Producer pr(profil, x.fichier.toUtf8().constData());
            verifier(pr.is_valid() && std::abs(pr.get_length() - (x.fin - x.debut + 1)) <= 1, "export XML : durée de l'élément");
            pr.seek((x.fin - x.debut) / 2);
            std::unique_ptr<Mlt::Frame> im(pr.get_frame());
            mlt_image_format format = mlt_image_rgba;
            int l = profil.width(), h = profil.height();
            const uint8_t *o = im->get_image(format, l, h);
            int vides = 0, pleins = 0;
            double couleur = 0;
            for (int i = 0; o && i < l * h; ++i) {
                vides += o[i * 4 + 3] < 8;
                pleins += o[i * 4 + 3] > 247;
                couleur = std::max(couleur, double(std::abs(o[i * 4] - o[i * 4 + 2])));
            }
            std::printf("        %s : transparent %.1f %%, opaque %.1f %%, écart de couleur %.0f\n", qPrintable(QFileInfo(x.fichier).fileName()),
                        100.0 * vides / (l * h), 100.0 * pleins / (l * h), couleur);
            if (x.transparent)
                verifier(vides > l * h / 2 && pleins > 0, "export XML : titre sur fond transparent");
            else
                verifier(pleins > l * h * 0.99 && couleur < 12, "export XML : effet dans l'image (noir et blanc)");
        }
        {
            bool continuer = true;
            QString err;
            verifier(!exportmontage::calculer(p.elements.first(), [&](double) { return std::exchange(continuer, false); }, &err) && err.isEmpty()
                         && !QFileInfo::exists(p.elements.first().fichier + QStringLiteral(".part")) && QFileInfo::exists(p.elements.first().fichier),
                     "export XML : arrêt demandé, rien d'abîmé");
        }
        QFile f(xml);
        verifier(f.open(QIODevice::WriteOnly) && f.write(p.xml) == p.xml.size(), "export XML : écrit");
        f.close();
        if (const QString copie = qEnvironmentVariable("PIXANE_ESSAI_SORTIE_XML"); !copie.isEmpty()) {
            QFile::remove(copie);
            QFile::copy(xml, copie);
        }
        const QString lu = QString::fromUtf8(p.xml);
        verifier(lu.contains(QLatin1String("<effectid>opacity</effectid>")) && lu.contains(QLatin1String("<keyframe>"))
                     && lu.contains(QStringLiteral("<name>Repère</name>")) && lu.count(QLatin1String("<pathurl>")) == 3,
                 "export XML : opacité, fondu, marqueur, chaque fichier décrit une fois");
        Moteur m2;
        const auto r = importation::importer(xml, m2, 0);
        std::printf("        relu : %d clips, %d transition(s), %d manquant(s) %s\n", r.clips, r.transitions, int(r.manquants.size()), qPrintable(r.erreur));
        verifier(r.lu && r.manquants.isEmpty() && r.ignores == 0 && r.clips == nV1 + 1 && r.transitions == 1 && m2.duree() == m.duree(),
                 "export XML relu : tous les clips, le fondu, la même durée");
        QVector<ClipPose> l1 = surV1(), l2 = m2.clipsDe(m2.pisteVideo(0));
        std::sort(l2.begin(), l2.end(), [](const ClipPose &x, const ClipPose &y) { return x.debut < y.debut; });
        bool pareil = l1.size() == l2.size();
        for (int i = 0; pareil && i < l1.size(); ++i) {
            pareil = l1[i].debut == l2[i].debut && l1[i].duree() == l2[i].duree() && (l1[i].id == e || std::abs(l1[i].entree - l2[i].entree) <= 1);
            if (!pareil)
                std::printf("        clip %d : %d+%d (de %d) devient %d+%d (de %d)\n", i, l1[i].debut, l1[i].duree(), l1[i].entree, l2[i].debut, l2[i].duree(), l2[i].entree);
        }
        verifier(pareil, "export XML relu : places et passages justes, aussi après le fondu");
        const auto sans = exportmontage::preparer(m, xml, false);
        verifier(sans.elements.isEmpty() && sans.ecartes == 1 && sans.sansEffets == 1, "export XML sans calcul : titre laissé de côté, effet signalé");
    }

    // --- import d'un montage Premiere : Final Cut Pro XML et EDL
    {
        const QString url = QStringLiteral("file://localhost/")
                            + QString::fromLatin1(QUrl::toPercentEncoding(QDir::fromNativeSeparators(video), "/"));
        const QString xml = QDir::temp().filePath(QStringLiteral("pixane-essai-import.xml"));
        {
            QFile f(xml);
            if (f.open(QIODevice::WriteOnly))
                f.write(QStringLiteral(R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE xmeml>
<xmeml version="4"><sequence id="sequence-1"><name>Essai</name><rate><timebase>25</timebase><ntsc>FALSE</ntsc></rate>
<media><video>
<track>
 <clipitem id="clipitem-1"><name>a</name><start>0</start><end>-1</end><in>25</in><out>125</out>
  <file id="file-1"><name>essai_son.mp4</name><pathurl>%1</pathurl><rate><timebase>25</timebase></rate></file></clipitem>
 <transitionitem><start>90</start><end>110</end><alignment>center</alignment><effect><name>Cross Dissolve</name></effect></transitionitem>
 <clipitem id="clipitem-2"><name>b</name><start>-1</start><end>200</end><in>10</in><out>110</out><file id="file-1"/></clipitem>
</track>
<track>
 <clipitem id="clipitem-3"><name>c</name><start>250</start><end>300</end><in>0</in><out>50</out><file id="file-1"/></clipitem>
 <clipitem id="clipitem-4"><name>titre</name><start>300</start><end>350</end><in>0</in><out>50</out></clipitem>
</track>
</video><audio><track>
 <clipitem id="clipitem-5"><name>a</name><start>0</start><end>100</end><in>25</in><out>125</out><file id="file-1"/></clipitem>
</track></audio></media></sequence></xmeml>
)").arg(url.toHtmlEscaped()).toUtf8());
        }
        Moteur m;
        const auto r = importation::importer(xml, m, 0);
        std::printf("        import XML : %d clips, %d transition(s), %d ignoré(s), %d manquant(s) %s\n", r.clips,
                    r.transitions, r.ignores, int(r.manquants.size()), qPrintable(r.erreur));
        verifier(r.lu && r.clips == 3 && r.transitions == 1 && r.ignores == 1 && r.manquants.isEmpty(),
                 "Final Cut Pro XML : 3 clips, 1 fondu enchaîné, le titre ignoré");
        QVector<ClipPose> images;
        int sons = 0;
        for (const ClipPose &c : m.clips())
            c.estSon ? ++sons : (images << c, 0);
        std::sort(images.begin(), images.end(), [](const ClipPose &a, const ClipPose &b) { return a.debut < b.debut; });
        verifier(images.size() == 3 && sons == 3, "image et son de chaque clip (le son seul de la vidéo n'est pas doublé)");
        if (images.size() == 3) {
            std::printf("        clips : %d+%d (de %d), %d+%d (de %d), %d+%d (de %d) sur %s\n", images[0].debut,
                        images[0].duree(), images[0].entree, images[1].debut, images[1].duree(), images[1].entree,
                        images[2].debut, images[2].duree(), images[2].entree, qPrintable(m.piste(images[2].piste).nom));
            verifier(images[0].debut == 0 && images[0].duree() == 100 && images[0].entree == 25
                         && images[1].debut == 100 && images[1].duree() == 100 && images[1].entree == 10
                         && images[2].debut == 250 && images[2].duree() == 50 && m.piste(images[2].piste).nom == QLatin1String("V2"),
                     "XML : positions, passages et pistes justes");
        }
        const bool annule = m.annuler();
        verifier(annule && m.clips().isEmpty(), "Annuler une fois retire tout l'import");
        m.pause();

        const QString edl = QDir::temp().filePath(QStringLiteral("pixane-essai-import.edl"));
        {
            QFile f(edl);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text))
                f.write("TITLE: ESSAI\nFCM: NON-DROP FRAME\n\n"
                        "001  AX       V     C        00:00:01:00 00:00:03:00 01:00:00:00 01:00:02:00\n"
                        "* FROM CLIP NAME: essai_son.mp4\n\n"
                        "002  AX       V     C        00:00:00:00 00:00:00:00 01:00:02:00 01:00:02:00\n"
                        "002  AX       V     D    025 00:00:02:00 00:00:04:00 01:00:02:00 01:00:04:00\n"
                        "* FROM CLIP NAME: essai_son.mp4\n\n"
                        "003  AX       V     C        00:00:00:00 00:00:01:00 01:00:05:00 01:00:06:00\n"
                        "* FROM CLIP NAME: introuvable.mov\n");
        }
        Moteur m2;
        const auto r2 = importation::importer(edl, m2, 10, {video});
        std::printf("        import EDL : %d clips, %d transition(s), manquants : %s\n", r2.clips, r2.transitions,
                    qPrintable(r2.manquants.join(QStringLiteral(", "))));
        QVector<ClipPose> i2;
        for (const ClipPose &c : m2.clips())
            if (!c.estSon)
                i2 << c;
        std::sort(i2.begin(), i2.end(), [](const ClipPose &a, const ClipPose &b) { return a.debut < b.debut; });
        verifier(r2.clips == 2 && r2.transitions == 1 && r2.manquants == QStringList{QStringLiteral("introuvable.mov")}
                     && i2.size() == 2 && i2[0].debut == 10 && i2[0].duree() == 50 && i2[0].entree == 25
                     && i2[1].debut == 60 && i2[1].duree() == 50 && i2[1].entree == 50,
                 "EDL : 2 clips aux bonnes places, fondu de 25 images, fichier manquant signalé");
        m2.pause();
    }

    // --- mesure du niveau (indicateur à côté de l'aperçu) : crête du son de chaque image
    {
        Mlt::Profile profil;
        Mlt::Producer p(profil, "avformat", video.toUtf8().constData());
        Mlt::Filter niveau(profil, "pixane_niveau");
        verifier(p.is_valid() && niveau.is_valid(), "filtre pixane_niveau");
        p.attach(niveau);
        p.seek(10);
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        mlt_audio_format format = mlt_audio_f32le;
        int frequence = 48000, canaux = 2, echantillons = 1920;
        const float *s = static_cast<const float *>(f->get_audio(format, frequence, canaux, echantillons));
        float vrai = 0;
        for (int i = 0; s && i < echantillons * canaux; i += canaux)
            vrai = std::max(vrai, std::abs(s[i]));
        const double g = f->get_double("pixane.niveau.0");
        std::printf("        niveau mesuré %.3f (crête réelle %.3f)\n", g, vrai);
        verifier(g > 0.05 && std::abs(g - vrai) < 0.01, "niveau mesuré = crête du son");
    }

    // --- points de volume gardés dans le projet ; projet d'exemple pour essayer à la main (2e argument)
    {
        Moteur m2;
        m2.depuisJson(projetVolume, QDir::tempPath());
        verifier(m2.clip(idSonVolume).pointsVolume == pointsVolume, "points de volume gardés dans le projet");
        m2.pause();
        if (argc > 2) {
            QFile f(QString::fromLocal8Bit(argv[2]));
            if (f.open(QIODevice::WriteOnly))
                f.write(QJsonDocument(QJsonObject{{"format", "Pixane Video"}, {"version", 1},
                                                  {"montage", projetVolume}, {"medias", QJsonArray{video}}})
                            .toJson());
        }
    }

    // --- rythme d'une vraie chanson (3e argument), 60 s à partir de 30 s
    if (argc > 3) {
        QElapsedTimer chrono;
        chrono.start();
        const rythme::Resultat r = rythme::analyser(QString::fromLocal8Bit(argv[3]), 30, 90);
        double ecart = 0;
        for (int i = 1; i < r.temps.size(); ++i)
            ecart = std::max(ecart, std::abs((r.temps[i] - r.temps[i - 1]) - 60.0 / std::max(1.0, r.bpm)));
        std::printf("        chanson : %.1f bpm, %d temps, écart le plus grand %.3f s, %lld ms\n", r.bpm,
                    int(r.temps.size()), ecart, chrono.elapsed());
        verifier(r.valide && r.bpm > 60 && r.bpm < 200 && ecart < 0.15, "rythme d'une chanson");
    }
    // --- vignettes d'une longue vidéo (3e argument) : temps de calcul
    if (argc > 3) {
        QElapsedTimer chrono;
        chrono.start();
        const std::atomic_bool arret{false};
        const Vignettes::Bande b = Vignettes::calculer(QString::fromLocal8Bit(argv[3]), false, arret);
        std::printf("        vignettes longue vidéo : %d en %lld ms (pas %.0f s)\n", b.nombre(), chrono.elapsed(), b.pas);
        verifier(b.valide() && b.nombre() > 100, "vignettes d'une longue vidéo");
    }
    // --- détourage des personnes (vidéo avec des personnes en 3e argument, modèle MODNet installé)
    if (argc > 3 && modelesia::installe(modelesia::modnet())) {
        const QString mouvement = QString::fromLocal8Bit(argv[3]);
        // extrait de 2 s (50 images) du clip, fait par pixane-export
        const QString extrait = QDir::temp().filePath(QStringLiteral("pixane-essai-personne.mp4"));
        const QString mlt = QDir::temp().filePath(QStringLiteral("pixane-essai-personne.mlt"));
        {
            QFile f(mlt);
            f.open(QIODevice::WriteOnly);
            f.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<mlt><profile width=\"1280\" height=\"720\" "
                                   "frame_rate_num=\"25\" frame_rate_den=\"1\" sample_aspect_num=\"1\" sample_aspect_den=\"1\" "
                                   "display_aspect_num=\"16\" display_aspect_den=\"9\" progressive=\"1\" colorspace=\"709\"/>"
                                   "<producer id=\"v\"><property name=\"resource\">%1</property></producer>"
                                   "<playlist id=\"pl\"><entry producer=\"v\" in=\"1580\" out=\"1629\"/></playlist></mlt>\n")
                        .arg(mouvement.toHtmlEscaped())
                        .toUtf8());
        }
        QFile::remove(extrait);
        QProcess::execute(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                          {mlt, extrait, QStringLiteral("f=mp4"), QStringLiteral("vcodec=libopenh264"),
                           QStringLiteral("an=1")});
        verifier(QFileInfo(extrait).size() > 1000, "détourage : extrait de 2 s fabriqué");
        QFile::remove(detourage::cheminMasque(extrait));

        FileDetourage file;
        QEventLoop boucle;
        bool fini = false;
        QString erreur;
        QObject::connect(&file, &FileDetourage::pret, &boucle, [&] {
            fini = true;
            boucle.quit();
        });
        QObject::connect(&file, &FileDetourage::echec, &boucle, [&](const QString &, const QString &e) {
            erreur = e;
            boucle.quit();
        });
        QElapsedTimer chrono;
        chrono.start();
        QTimer::singleShot(300000, &boucle, &QEventLoop::quit);
        file.demander(extrait);
        if (!fini)
            boucle.exec();
        std::printf("        masques calculés en %lld ms %s\n", chrono.elapsed(), qPrintable(erreur));
        verifier(fini && detourage::pret(extrait), "détourage : masques calculés en arrière-plan");

        Moteur m;
        const int fond = m.ajouterALaFin(video);          // fond bleu sur V1
        const int v2 = m.ajouterPiste(true);
        const int perso = m.poser(extrait, 0, v2);
        verifier(fond && perso, "personne posée sur V2 au-dessus du fond");
        m.reglerPiste(m.pisteAudio(0), false, true);
        const QImage sansFond = rendre(m, 25);
        Effets e;
        e.detourer = true;
        verifier(m.reglerEffets(perso, e) && m.fichiersDetoures() == QStringList{extrait}, "effet « Détourer la personne »");
        const QImage avec = rendre(m, 25);
        // part de l'image où l'on voit le fond bleu (B nettement plus grand que R)
        auto partBleue = [](const QImage &i) {
            if (i.isNull())
                return 0.0;
            int n = 0, total = 0;
            for (int y = 0; y < i.height(); y += 4)
                for (int x = 0; x < i.width(); x += 4, ++total) {
                    const QColor c = i.pixelColor(x, y);
                    n += c.blue() > c.red() + 80 && c.blue() > 120;
                }
            return double(n) / std::max(1, total);
        };
        const double b0 = partBleue(sansFond), b1 = partBleue(avec);
        std::printf("        fond bleu visible : %.1f %% sans détourage, %.1f %% avec\n", b0 * 100, b1 * 100);
        verifier(b0 < 0.05 && b1 > 0.25 && b1 < 0.97, "le fond apparaît autour des personnes");
        // projet : l'effet est gardé
        const QJsonObject projet = m.versJson(QDir::tempPath());
        Moteur m2;
        m2.depuisJson(projet, QDir::tempPath());
        verifier(m2.fichiersDetoures() == QStringList{extrait}, "détourage gardé dans le projet");
        m2.pause();
        // ralenti à 50 % : le masque suit toujours l'image (même découpe à l'image 50 qu'à l'image 25 avant)
        verifier(m.reglerVitesse(perso, 0.5, false), "ralenti du clip détouré");
        const QImage lent = rendre(m, 50);
        std::printf("        ralenti : écart avec l'image normale %.2f\n", ecart(lent, avec));
        verifier(ecart(lent, avec) < 6, "ralenti : la découpe suit l'image");
        m.pause();
    } else {
        std::printf("        (détourage non essayé : vidéo avec des personnes ou modèle MODNet absents)\n");
    }

    // --- enlever un texte (IA) : PIXANE_ESSAI_TEXTE=<vidéo avec un titre de 0 à 8 s>, modèles installés
    if (const QString video = qEnvironmentVariable("PIXANE_ESSAI_TEXTE");
        !video.isEmpty() && modelesia::installe(modelesia::reperageTexte()) && modelesia::installe(modelesia::lama())) {
        QString image, erreur;
        QVector<QRectF> zones;
        QElapsedTimer chrono;
        chrono.start();
        const bool ok = texteefface::reperer(video, 4, image, zones, erreur);
        std::printf("        repérage : %d zone(s) en %lld ms %s\n", int(zones.size()), chrono.elapsed(), qPrintable(erreur));
        verifier(ok && !zones.isEmpty() && !QImage(image).isNull(), "texte : image et zones trouvées");
        Moteur m;
        const int ips = 25;
        const int id = m.poserMorceau(video, 0, m.pisteVideo(0), 0, 8 * ips - 1);
        verifier(id != 0, "texte : clip de 8 s posé");
        m.reglerPiste(m.pisteAudio(0), false, true);
        QFile::remove(texteefface::chemin(video, zones, 0)); // calcul refait (et image d'origine d'abord)
        const QImage avant = rendre(m, 4 * ips);
        Effets e;
        e.textes = {texteefface::Couche{zones, 0}};
        verifier(m.reglerEffets(id, e) && m.textesAEnlever().size() == 1, "texte : zones posées sur le clip");
        const auto travail = m.textesAEnlever().value(0);
        std::printf("        partie du fichier : %.2f à %.2f s\n", travail.t0, travail.t1);
        verifier(std::abs(travail.t0) < 0.05 && std::abs(travail.t1 - (8.0 * ips - 1) / ips) < 0.05, "texte : partie du clip");
        verifier(ecart(rendre(m, 4 * ips), avant) < 0.5, "texte : image inchangée avant le calcul");
        QFile::remove(travail.fichier);
        FileTextes file;
        QEventLoop boucle;
        bool fini = false;
        QObject::connect(&file, &FileTextes::pret, &boucle, [&] {
            fini = true;
            boucle.quit();
        });
        QObject::connect(&file, &FileTextes::echec, &boucle, [&](const QString &, const QString &er) {
            erreur = er;
            boucle.quit();
        });
        QTimer::singleShot(1800000, &boucle, &QEventLoop::quit);
        chrono.restart();
        file.demander(travail);
        if (!fini)
            boucle.exec();
        std::printf("        texte enlevé en %lld s %s\n", chrono.elapsed() / 1000, qPrintable(erreur));
        verifier(fini && texteefface::pret(travail.fichier, travail.t0, travail.t1), "texte : calcul en arrière-plan");
        m.actualiser();
        const QImage apres = rendre(m, 4 * ips);
        // dans les zones : l'image a changé ; hors des zones : identique
        auto ecartZone = [](const QImage &a, const QImage &b, const QVector<QRectF> &z, bool dedans) {
            double s = 0;
            int n = 0;
            for (int y = 0; y < a.height(); y += 3)
                for (int x = 0; x < a.width(); x += 3) {
                    const QPointF p((x + 0.5) / a.width(), (y + 0.5) / a.height());
                    bool d = false;
                    for (const QRectF &r : z)
                        d = d || r.adjusted(-0.01, -0.01, 0.01, 0.01).contains(p);
                    if (d != dedans)
                        continue;
                    const QColor u = a.pixelColor(x, y), v = b.pixelColor(x, y);
                    s += std::abs(u.red() - v.red()) + std::abs(u.green() - v.green()) + std::abs(u.blue() - v.blue());
                    ++n;
                }
            return n ? s / (3.0 * n) : 0.0;
        };
        const double dedans = ecartZone(avant, apres, zones, true), dehors = ecartZone(avant, apres, zones, false);
        std::printf("        écart moyen : %.1f dans les zones, %.2f ailleurs\n", dedans, dehors);
        verifier(dedans > 4 && dehors < 0.5, "texte : seul ce qui est dans les zones change");
        apres.save(QDir::temp().filePath(QStringLiteral("pixane-essai-texte.png")));
        const QJsonObject projet = m.versJson(QDir::tempPath());
        Moteur m2;
        m2.depuisJson(projet, QDir::tempPath());
        verifier(m2.textesAEnlever().size() == 1 && m2.textesAEnlever()[0].fichier == travail.fichier,
                 "texte : zones gardées dans le projet");
        m2.pause();
        verifier(m.reglerEffets(id, Effets{}) && ecart(rendre(m, 4 * ips), avant) < 0.5, "texte : remis d'origine");
        {
            const bool ok = m.annuler();
            std::printf("        annuler %d, écart %.2f, couches %d\n", ok, ecart(rendre(m, 4 * ips), apres),
                        int(m.clip(id).effets.textes.size()));
        }
        verifier(m.clip(id).effets.textes.size() == 1 && ecart(rendre(m, 4 * ips), apres) < 0.5, "texte : annuler la remise");
        // couches : un 2e texte s'ajoute, calculé sur l'image où le 1er est enlevé (le 1er reste enlevé)
        {
            Effets e2 = m.clip(id).effets;
            e2.textes << texteefface::Couche{{QRectF(0.05, 0.05, 0.2, 0.1)}, 2};
            verifier(m.reglerEffets(id, e2), "texte : 2e couche ajoutée");
            const auto travaux = m.textesAEnlever();
            for (const auto &x : travaux)
                std::printf("        couche %s avant [%s]\n", qPrintable(QFileInfo(x.fichier).fileName()),
                            qPrintable(x.avant.join(QLatin1Char(' '))));
            verifier(travaux.size() == 2 && travaux[0].fichier == travail.fichier && travaux[1].avant == QStringList{travail.fichier}
                         && travaux[1].fichier != travail.fichier,
                     "texte : la 2e couche attend la 1re, qui garde son résultat");
            verifier(ecart(rendre(m, 4 * ips), apres) < 0.5, "texte : le 1er texte reste enlevé pendant le calcul du 2e");
            Moteur m3;
            m3.depuisJson(m.versJson(QDir::tempPath()), QDir::tempPath());
            verifier(m3.textesAEnlever().size() == 2, "texte : couches gardées dans le projet");
            m3.pause();
            // projet du début (une seule zone, clé « texte ») : relu comme une couche
            const Effets ancien = Effets::depuisJson(QJsonObject{
                {"texte", QJsonObject{{"mode", 1}, {"zones", QJsonArray{QJsonValue(QJsonArray{0.1, 0.2, 0.3, 0.4})}}}}});
            verifier(ancien.textes.size() == 1 && ancien.textes[0].mode == 1, "texte : ancien projet relu");
            // zone peinte au pinceau : gardée dans le projet, et son propre résultat
            QImage peint(640, 360, QImage::Format_Grayscale8);
            peint.fill(0);
            {
                QPainter p(&peint);
                p.fillRect(QRect(100, 100, 50, 30), Qt::white);
            }
            Effets ep;
            ep.textes << texteefface::Couche{{}, 2, peint};
            const Effets relu = Effets::depuisJson(ep.versJson());
            verifier(relu.textes.size() == 1 && relu.textes[0].pinceau.size() == peint.size()
                         && relu.textes[0].pinceau.pixelColor(120, 110).value() == 255
                         && relu.textes[0].pinceau.pixelColor(10, 10).value() == 0,
                     "texte : zone peinte gardée dans le projet");
            QImage autre = peint;
            autre.setPixelColor(5, 5, Qt::white);
            verifier(texteefface::chemin(video, {texteefface::Couche{{}, 2, peint}}, 0)
                         != texteefface::chemin(video, {texteefface::Couche{{}, 2, autre}}, 0)
                         && !texteefface::Couche{{}, 2, peint}.vide() && texteefface::Couche{{}, 2, QImage()}.vide(),
                     "texte : une autre peinture donne un autre résultat");
        }
        // début et fin, parties d'une série
        {
            using texteefface::Couche;
            const Couche entier{{QRectF(0.1, 0.1, 0.2, 0.2)}, 2};
            Couche p1 = entier, p2 = entier;
            p1.debut = 2;
            p1.fin = 2.96;
            p2.debut = 3;
            p2.fin = 4;
            p2.suite = true;
            p2.zones = {QRectF(0.3, 0.1, 0.2, 0.2)};
            Couche sv = p1;
            sv.suivi = p1.debut + 0.2;
            verifier(texteefface::chemin(video, {sv}, 0) != texteefface::chemin(video, {p1}, 0)
                         && texteefface::cheminMasques(video, sv) != texteefface::cheminMasques(video, entier),
                     "suivi : un autre résultat");
            verifier(texteefface::chemin(video, {entier}, 0) != texteefface::chemin(video, {p1}, 0)
                         && texteefface::chemin(video, {p1}, 0) != texteefface::chemin(video, {p1, p2}, 0),
                     "parties : chacune son résultat, qui dépend de la suite de la série");
            Effets ep;
            ep.textes = {p1, p2};
            verifier(Effets::depuisJson(ep.versJson()).textes == ep.textes, "parties : gardées dans le projet");
            verifier(m.reglerEffets(id, ep), "parties : posées sur le clip");
            const auto tv = m.textesAEnlever();
            verifier(tv.size() == 2 && std::abs(tv[0].t0 - 2) < 1e-6 && std::abs(tv[0].t1 - 2.96) < 1e-6
                         && tv[0].interdits.size() == 1 && tv[1].interdits.isEmpty() && tv[1].avant == QStringList{tv[0].fichier},
                     "parties : seule la partie choisie est calculée");
            const QImage a15 = rendre(m, int(1.5 * ips)), a25 = rendre(m, int(2.5 * ips)), a35 = rendre(m, int(3.5 * ips));
            for (const auto &t : tv) {
                QFile::remove(t.fichier);
                fini = false;
                file.demander(t);
                if (!fini)
                    boucle.exec();
                verifier(fini && texteefface::pret(t.fichier, t.t0, t.t1), "parties : calcul");
            }
            m.actualiser();
            verifier(ecart(rendre(m, int(1.5 * ips)), a15) < 0.5, "parties : image d'avant le début inchangée");
            const QImage b25 = rendre(m, int(2.5 * ips)), b35 = rendre(m, int(3.5 * ips));
            const double d1 = ecartZone(a25, b25, p1.zones, true), h1 = ecartZone(a25, b25, p1.zones, false);
            const double d2 = ecartZone(a35, b35, p2.zones, true), h2 = ecartZone(a35, b35, p2.zones, false);
            std::printf("        partie 1 : %.2f dedans, %.2f ailleurs ; partie 2 : %.2f, %.2f\n", d1, h1, d2, h2);
            verifier(d1 > 0.2 && h1 < 0.5 && d2 > 0.2 && h2 < 0.5, "parties : chacune à son moment et à son endroit");
            // clip coupé avant la partie : plus rien à calculer
            m.couperA(2 * ips - 5, id);
            int reste = 0;
            for (const auto &c : m.clips())
                if (c.id == id)
                    reste = c.duree();
            verifier(reste > 0 && m.textesAEnlever().size() == 2, "parties : clip coupé, calculées une seule fois");
            for (const auto &t : tv)
                QFile::remove(t.fichier);
        }
        m.pause();
    } else {
        std::printf("        (texte enlevé non essayé : PIXANE_ESSAI_TEXTE ou modèles absents)\n");
    }

    // --- moteur IA de la Suite (Flux Fill) : PIXANE_ESSAI_MOTEUR=1 (démarre ComfyUI au besoin, jusqu'à 4 min)
    if (qEnvironmentVariableIsSet("PIXANE_ESSAI_MOTEUR")) {
        // sur ce PC : ComfyUI et Flux Fill déjà installés, vus sans démarrer le moteur (fenêtre d'installation inutile)
        verifier(moteuria::fluxFillSurDisque(), "moteur IA et Flux Fill vus sur le disque (pas de fenêtre au démarrage)");
        verifier(!moteuria::dossierComfyUi().isEmpty(), "moteur IA : ComfyUI trouvé sur le disque");
        QString argument = QStringLiteral("?");
        QEventLoop boucle;
        QObject contexte;
        moteuria::Moteur::instance().preparer(&contexte, [&](const QString &a) {
            argument = a;
            boucle.quit();
        });
        QTimer::singleShot(300000, &boucle, &QEventLoop::quit);
        boucle.exec();
        std::printf("        moteur IA : %s\n", qPrintable(argument));
        verifier(argument.contains(QStringLiteral("fill"), Qt::CaseInsensitive), "moteur IA prêt, avec Flux Fill");
        moteuria::setAffinageVoulu(false);
        verifier(!moteuria::affinagePossible(), "affinage arrêté par le réglage");
        moteuria::setAffinageVoulu(true);
        // ce qui manque à un moteur existant : rien ici (Flux Fill, T5, CLIP, VAE déjà là)
        int port = -1;
        moteuria::Moteur::instance().joindre(&contexte, [&](int p) {
            port = p;
            boucle.quit();
        });
        QTimer::singleShot(300000, &boucle, &QEventLoop::quit);
        boucle.exec();
        QStringList notes;
        const auto rien = installmoteur::manquants(moteuria::Moteur::lire(port, QStringLiteral("/object_info"), 60000),
                                                   moteuria::Moteur::lire(port, QStringLiteral("/experiment/models"), 30000),
                                                   moteuria::dossierComfyUi(), &notes);
        for (const auto &e : rien)
            std::printf("        manque : %s -> %s\n", qPrintable(e.cle), qPrintable(e.dest));
        verifier(port > 0 && rien.isEmpty(), "moteur IA : rien ne manque à un moteur complet");
        // moteur vide (rien de vu) : extension GGUF, Flux Fill, T5, CLIP, VAE, rangés dans ses dossiers
        const QByteArray dossiers = R"([{"name":"diffusion_models","folders":["X:/m/diffusion_models"]},
                                        {"name":"checkpoints","folders":["X:/m/checkpoints"]}])";
        const auto tout = installmoteur::manquants("{}", dossiers, QStringLiteral("X:/ComfyUI"), &notes);
        QStringList cles;
        for (const auto &e : tout)
            cles << e.cle + QLatin1Char('=') + e.dest;
        std::printf("        moteur vide : %s\n", qPrintable(cles.join(QStringLiteral(", "))));
        verifier(cles == QStringList{QStringLiteral("gguf=X:/ComfyUI/custom_nodes/ComfyUI-GGUF"),
                                     QStringLiteral("fill=X:/m/diffusion_models/flux1-fill-dev-Q8_0.gguf"),
                                     QStringLiteral("t5=X:/m/text_encoders/t5xxl_fp8_e4m3fn_scaled.safetensors"),
                                     QStringLiteral("clip=X:/m/text_encoders/clip_l.safetensors"),
                                     QStringLiteral("vae=X:/m/vae/ae.safetensors")},
                 "moteur IA : ce qui manque à un moteur vide, à sa place");
        moteuria::Moteur::instance().arreter();
    }

    // --- installation du moteur IA dans un dossier d'essai : PIXANE_ESSAI_INSTALLATION=<dossier>|<clés séparées par des
    // virgules> (vrais téléchargements ; « clip » : arrêté puis repris)
    if (const QStringList s = qEnvironmentVariable("PIXANE_ESSAI_INSTALLATION").split(QLatin1Char('|')); s.size() == 2) {
        QVector<installmoteur::Element> choix;
        for (const auto &e : installmoteur::catalogue(installmoteur::versionPilote() >= 580))
            if (s[1].split(QLatin1Char(',')).contains(e.cle))
                choix << e;
        auto installer = [&](int arretApres) {
            installmoteur::Installation inst(s[0], choix);
            bool ok = false;
            QString message;
            QEventLoop boucle;
            QObject::connect(&inst, &installmoteur::Installation::fini, &boucle, [&](bool r, const QString &m) {
                ok = r;
                message = m;
                boucle.quit();
            });
            QObject::connect(&inst, &installmoteur::Installation::etat, &boucle, [](const QString &c, const QString &t) {
                if (!t.endsWith(QLatin1Char('%')))
                    std::printf("        %s : %s\n", qPrintable(c), qPrintable(t));
            });
            inst.lancer();
            if (arretApres > 0)
                QTimer::singleShot(arretApres, &boucle, [&] { inst.arreter(); });
            boucle.exec();
            std::printf("        fin : %s\n", qPrintable(message));
            return ok;
        };
        if (!QFileInfo::exists(installmoteur::racine(s[0]) + QStringLiteral("/ComfyUI/main.py"))) {
            verifier(!installer(8000), "installation : arrêtée");
            qint64 recu = 0; // le fichier en cours (.part) est gardé pour la reprise
            for (QDirIterator it(s[0], {QStringLiteral("*.part")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();)
                recu += it.nextFileInfo().size();
            std::printf("        reçu avant l'arrêt : %lld octets\n", recu);
            verifier(recu > 0, "installation : début gardé pour la reprise");
        }
        verifier(installer(0), "installation : terminée");
        bool tous = true;
        for (const auto &e : choix)
            tous = tous && installmoteur::present(s[0], e);
        verifier(tous, "installation : tout est en place");
        QFile infos(installmoteur::racine(s[0]) + QStringLiteral("/pixane.json"));
        verifier(infos.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(infos.readAll()).object().value("versions").toObject().size()
                                                         >= choix.size() - 1,
                 "installation : fiche pixane.json écrite (comme Pixane Photo)");
    }

    // --- suivre un élément (IA) : PIXANE_ESSAI_SUIVI=<vidéo>|x,y,l,h|seconde|fin
    if (const QStringList s = qEnvironmentVariable("PIXANE_ESSAI_SUIVI").split(QLatin1Char('|'));
        s.size() == 4 && modelesia::installes(modelesia::suivi())) {
        Moteur m;
        const int ips = 25;
        const int n = int(s[3].toDouble() * ips);
        const int id = m.poserMorceau(s[0], 0, m.pisteVideo(0), 0, n);
        verifier(id != 0, "suivi : clip posé");
        const QStringList z = s[1].split(QLatin1Char(','));
        Effets e;
        texteefface::Couche c{{QRectF(z.value(0).toDouble(), z.value(1).toDouble(), z.value(2).toDouble(), z.value(3).toDouble())}, 2};
        c.suivi = s[2].toDouble();
        e.textes << c;
        verifier(Effets::depuisJson(e.versJson()).textes == e.textes, "suivi : gardé dans le projet");
        verifier(m.reglerEffets(id, e) && m.textesAEnlever().size() == 1 && m.textesAEnlever()[0].suivi == c.suivi,
                 "suivi : posé sur le clip");
        const auto t = m.textesAEnlever().value(0);
        QFile::remove(t.fichier);
        QFile::remove(texteefface::cheminMasques(s[0], c));
        m.actualiser();
        QVector<QImage> avant;
        for (int i = 2; i < n; i += 8)
            avant << rendre(m, i);
        FileTextes file;
        QEventLoop boucle;
        bool fini = false;
        QString erreur;
        QObject::connect(&file, &FileTextes::pret, &boucle, [&] {
            fini = true;
            boucle.quit();
        });
        QObject::connect(&file, &FileTextes::echec, &boucle, [&](const QString &, const QString &er) {
            erreur = er;
            boucle.quit();
        });
        file.demander(t);
        boucle.exec();
        std::printf("        suivi : %s\n", qPrintable(erreur));
        texteefface::Suivi masques;
        verifier(fini && texteefface::pret(t.fichier, t.t0, t.t1), "suivi : calcul en arrière-plan");
        verifier(masques.ouvrir(texteefface::cheminMasques(s[0], c)) && masques.absents() == 0
                     && !masques.masque(c.suivi).isNull(),
                 "suivi : élément trouvé sur toutes les images");
        m.actualiser();
        double moins = 255;
        for (int i = 2, k = 0; i < n; i += 8, ++k)
            moins = std::min(moins, ecart(rendre(m, i), avant[k]));
        std::printf("        suivi : plus petit changement %.3f\n", moins);
        verifier(moins > 0.05, "suivi : élément enlevé sur toutes les images");
        m.pause();
    } else {
        std::printf("        (suivi non essayé : PIXANE_ESSAI_SUIVI ou modèles absents)\n");
    }

    // --- projet Pixane Motion (.pixmot) : PIXANE_ESSAI_MOTION=<projet>, PIXANE_MOTION=<dossier de Pixane Motion>
    if (const QString pm = qEnvironmentVariable("PIXANE_ESSAI_MOTION"); !pm.isEmpty() && !projets_motion::dossierMotion().isEmpty()) {
        // copie de travail du projet (on la modifie pour essayer la mise à jour)
        const QString copie = QDir::temp().filePath(QStringLiteral("pixane-essai-motion.pixmot"));
        QFile::remove(copie);
        QFile::copy(pm, copie);
        QFile::setPermissions(copie, QFile::ReadOwner | QFile::WriteOwner);
        verifier(projets_motion::estProjet(copie), "pixmot : reconnu");
        const QString f1 = projets_motion::calculer(copie, nullptr);
        verifier(!f1.isEmpty() && QFileInfo::exists(f1), "pixmot : calculé par Pixane Motion");
        verifier(projets_motion::source(f1) == QDir::fromNativeSeparators(QFileInfo(copie).absoluteFilePath()),
                 "pixmot : projet d'origine retrouvé");
        verifier(projets_motion::calculer(copie, nullptr) == f1, "pixmot : pas recalculé s'il n'a pas changé");
        Moteur m;
        const int id = m.ajouterALaFin(f1);
        verifier(id > 0, "pixmot : posé sur la ligne de temps");
        int avant = 0;
        for (const ClipPose &c : m.clips())
            if (c.id == id)
                avant = c.duree();
        std::printf("        pixmot : %d images\n", avant);
        // projet modifié : durée de chaque composition divisée par deux
        QFile fp(copie);
        fp.open(QIODevice::ReadOnly);
        QJsonObject o = QJsonDocument::fromJson(fp.readAll()).object();
        fp.close();
        QJsonArray comps = o.value("compositions").toArray();
        for (int i = 0; i < comps.size(); ++i) {
            QJsonObject c = comps[i].toObject();
            c.insert("duree", c.value("duree").toDouble() / 2);
            comps[i] = c;
        }
        o.insert("compositions", comps);
        fp.open(QIODevice::WriteOnly | QIODevice::Truncate);
        fp.write(QJsonDocument(o).toJson());
        fp.close();
        fp.open(QIODevice::ReadWrite);
        fp.setFileTime(QDateTime::currentDateTime().addSecs(5), QFileDevice::FileModificationTime);
        fp.close();
        const QString f2 = projets_motion::calculer(copie, nullptr);
        verifier(!f2.isEmpty() && f2 != f1, "pixmot modifié : nouveau calcul");
        verifier(m.remplacerFichier(f1, f2) >= 1, "pixmot : clips mis à jour");
        int apres = 0;
        for (const ClipPose &c : m.clips())
            if (c.id == id)
                apres = c.duree();
        std::printf("        pixmot mis à jour : %d images\n", apres);
        verifier(apres > 0 && apres <= avant / 2 + 1, "pixmot : nouvelle durée prise");
        verifier(m.annuler(), "pixmot : mise à jour annulable");
        QFile::remove(copie);
    } else {
        std::printf("        (pixmot non essayé : PIXANE_ESSAI_MOTION ou Pixane Motion absent)\n");
    }

    // --- valeurs publiées d'un projet Pixane Motion : PIXANE_ESSAI_MOTION_PUB=<projet dont une composition publie>
    if (const QString pm = qEnvironmentVariable("PIXANE_ESSAI_MOTION_PUB"); !pm.isEmpty() && !projets_motion::dossierMotion().isEmpty()) {
        const QString copie = QDir::temp().filePath(QStringLiteral("pixane-essai-motion-pub.pixmot"));
        QFile::remove(copie);
        QFile fp(pm);
        fp.open(QIODevice::ReadOnly);
        QJsonObject o = QJsonDocument::fromJson(fp.readAll()).object();
        fp.close();
        for (const QJsonValue &v : o.value("compositions").toArray())      // la composition qui publie devient active
            if (!v.toObject().value("publiees").toArray().isEmpty())
                o.insert("active", v.toObject().value("id"));
        QFile fc(copie);
        fc.open(QIODevice::WriteOnly);
        fc.write(QJsonDocument(o).toJson());
        fc.close();
        const projets_motion::Reglables rg = projets_motion::reglables(copie);
        verifier(rg.publiees.size() == 4 && rg.protege_debut == 1 && rg.protege_fin == 1 && rg.duree == 4,
                 "pixmot : valeurs publiées, durée et parties protégées lues");
        const QString f1 = projets_motion::calculer(copie, nullptr);
        projets_motion::Choix ch;
        ch.reglages = QJsonObject{{"Fond", "#00ff00"}, {"Titre", QStringLiteral("Réglé depuis Video")}};
        ch.duree = 6;
        const QString f2 = projets_motion::calculer(copie, nullptr, ch);
        verifier(!f1.isEmpty() && !f2.isEmpty() && f1 != f2, "pixmot : autres réglages, autre fichier calculé");
        const projets_motion::Choix relu = projets_motion::choixDe(f2);
        verifier(relu.reglages == ch.reglages && relu.duree == 6 && projets_motion::choixDe(f1).vide(),
                 "pixmot : réglages retrouvés depuis le fichier calculé");
        Moteur m;
        const int i1 = m.ajouterALaFin(f1), i2 = m.ajouterALaFin(f2);
        int d1 = 0, d2 = 0;
        for (const ClipPose &c : m.clips()) {
            if (c.id == i1) d1 = c.duree();
            if (c.id == i2) d2 = c.duree();
        }
        std::printf("        pixmot réglé : %d images (au lieu de %d)\n", d2, d1);
        verifier(d1 > 0 && std::abs(d2 * 4 - d1 * 6) <= 8, "pixmot : durée voulue prise (4 s -> 6 s)");
        QFile::remove(copie);
    }

    // --- sous-titres : fichiers .srt, piste de sous-titres, reconnaissance de la parole
    {
        const double ips = 25;
        const QVector<SousTitre> st{{0, 50, QStringLiteral("Première ligne")},
                                    {60, 120, QStringLiteral("Deuxième, avec « accents »\net deux lignes")},
                                    {3600 * 25 + 13, 3600 * 25 + 40, QStringLiteral("Après une heure")}};
        const QString srt = QDir::temp().filePath(QStringLiteral("pixane-essai.srt"));
        verifier(soustitres::ecrireSrt(srt, st, ips), "écrire un fichier .srt");
        QFile f(srt);
        f.open(QIODevice::ReadOnly);
        const QString contenu = QString::fromUtf8(f.readAll());
        f.close();
        verifier(contenu.contains(QStringLiteral("00:00:02,400 --> 00:00:04,800"))
                     && contenu.contains(QStringLiteral("01:00:00,520 --> 01:00:01,600")),
                 ".srt : temps au format 00:00:00,000");
        verifier(soustitres::lireSrt(srt, ips) == st, ".srt relu à l'identique");
        {
            QFile g(srt);
            g.open(QIODevice::WriteOnly);
            g.write("\xEF\xBB\xBF" "1\r\n00:00:01,000 --> 00:00:02,500\r\n<i>Bonjour</i> {\\an8}\r\n\r\n"
                    "2\r\n00:00:03.5 --> 00:00:04,000\r\nLigne A\r\nLigne B\r\n");
        }
        const auto lus = soustitres::lireSrt(srt, ips);
        verifier(lus.size() == 2 && lus[0].debut == 25 && lus[0].fin == 63 && lus[0].texte == QStringLiteral("Bonjour")
                     && lus[1].debut == 88 && lus[1].texte == QStringLiteral("Ligne A\nLigne B"),
                 ".srt d'un autre logiciel (balises, retours Windows, BOM)");

        Moteur m;
        m.ajouterALaFin(video);
        const int pistesAvant = int(m.pistes().size());
        const int piste = m.ajouterSousTitres(st.mid(0, 2), titres::parDefaut(QStringLiteral("legende")));
        const QVector<PisteInfo> pistes = m.pistes();
        const int nVideo = int(std::count_if(pistes.begin(), pistes.end(), [](const PisteInfo &p) { return p.video; }));
        verifier(piste && pistes.size() == pistesAvant + 1 && m.piste(piste).video
                     && pistes.indexOf(m.piste(piste)) == nVideo - 1,
                 "sous-titres sur une nouvelle piste vidéo, au-dessus des autres");
        verifier(m.clipsDe(piste).size() == 2 && m.sousTitres() == st.mid(0, 2), "deux sous-titres, relus à l'identique");
        {   // couleurs de tous les sous-titres d'un coup, en une étape à annuler
            const QColor rouge(220, 30, 40), bleu(10, 20, 200), vert(30, 200, 60);
            const int n = m.reglerCouleursSousTitres(piste, rouge, bleu, vert);
            bool toutes = true;
            for (const ClipPose &c : m.clipsDe(piste))
                toutes = toutes && c.titre.couleur == rouge && c.titre.couleurContour == bleu && c.titre.couleurChantee == vert;
            verifier(n == 2 && toutes, "couleurs des sous-titres : texte, contour et karaoké changés sur toute la piste");
            m.annuler();
            verifier(m.clipsDe(piste).first().titre.couleur != rouge && m.clipsDe(piste).last().titre.couleur != rouge,
                     "couleurs des sous-titres : une seule étape à annuler");
        }
        {   // recherche dans ce qui est dit
            QVector<SousTitre> p{{100, 200, QStringLiteral("Bonjour à tous, l'été arrive !"),
                                  {{100, 110}, {110, 120}, {120, 130}, {130, 150}, {150, 200}}},
                                 {300, 400, QStringLiteral("Il fait CHAUD en été.")}};
            auto t = soustitres::chercher(p, QStringLiteral("ete"));
            verifier(t.size() == 2 && t[0].position == 130 && t[0].index == 0 && t[1].position == 300,
                     qPrintable(QStringLiteral("recherche : « ete » trouvé deux fois, au mot exact (%1 trouvaille(s), %2)")
                                    .arg(t.size()).arg(t.isEmpty() ? -1 : t[0].position)));
            verifier(soustitres::chercher(p, QStringLiteral("A TOUS")).size() == 1
                         && soustitres::chercher(p, QStringLiteral("à tous")).first().position == 110,
                     "recherche : majuscules et accents ignorés, phrase de deux mots");
            verifier(soustitres::chercher(p, QStringLiteral("hiver")).isEmpty() && soustitres::chercher(p, QStringLiteral(" ")).isEmpty(),
                     "recherche : rien pour un mot absent ou un texte vide");
            const QString fp = QDir::temp().filePath(QStringLiteral("pixane-essai-parole.json"));
            QString langue;
            verifier(soustitres::enregistrerParole(fp, p, QStringLiteral("fr")) && soustitres::lireParole(fp, &langue) == p
                         && langue == QLatin1String("fr"),
                     "recherche : parole entendue enregistrée puis relue à l'identique");
            QFile::remove(fp);
            const QString e1 = soustitres::empreinteMontage(m), e2 = soustitres::empreinteMontage(m);
            {   // recherche des plugins audio (seulement les plugins d'essai : jamais ceux de l'ordinateur)
                QStringList d{QCoreApplication::applicationDirPath() + QStringLiteral("/plugins-essai")};
                if (QFileInfo::exists(QStringLiteral("D:/dev-pixane/vst3-build/VST3/Release/again.vst3")))
                    d << QStringLiteral("D:/dev-pixane/vst3-build/VST3/Release");
                qputenv("PIXANE_PLUGINS_AUDIO", d.join(QLatin1Char(';')).toUtf8());
                qputenv("PIXANE_PLUGINS_AUDIO_SEUL", "1");
                int etapes = 0;
                const auto trouves = pluginsaudio::chercher([&etapes](int, int, const QString &) { ++etapes; return true; });
                bool gain = false, again = d.size() < 2;
                for (const auto &p : trouves) {
                    gain = gain || (p.genre == "clap" && p.nom == QStringLiteral("Gain d'essai"));
                    again = again || (p.genre == "vst3" && p.nom == QStringLiteral("AGain VST3"));
                }
                verifier(gain && again && pluginsaudio::connus().size() == trouves.size() && etapes > 1,
                         qPrintable(QStringLiteral("plugins audio : %1 trouvé(s) (CLAP d'essai, AGain VST3)").arg(trouves.size())));
                qunsetenv("PIXANE_PLUGINS_AUDIO_SEUL");
                qunsetenv("PIXANE_PLUGINS_AUDIO");
            }
            {   // packs Pixane : créer un .pixpack depuis un dossier, l'ajouter, le lire, le retirer
                const QString src = dossiers::travail(QStringLiteral("essai-pack/source"));
                const QString sous = QDir(src).filePath(QStringLiteral("looks"));
                QDir().mkpath(sous);
                auto ecrire = [](const QString &f, const QByteArray &d) {
                    QFile x(f);
                    return x.open(QIODevice::WriteOnly) && x.write(d) == d.size();
                };
                QByteArray cube = "LUT_3D_SIZE 2\n";
                for (int b = 0; b < 2; ++b)
                    for (int g = 0; g < 2; ++g)
                        for (int r = 0; r < 2; ++r)
                            cube += QByteArray::number(r) + ' ' + QByteArray::number(g) + ' ' + QByteArray::number(b) + '\n';
                ecrire(QDir(sous).filePath("Chaud.cube"), cube);
                ecrire(QDir(src).filePath("anim.json"), R"({"v":"5.7.0","fr":25,"ip":0,"op":25,"w":64,"h":64,"layers":[]})");
                QImage(32, 32, QImage::Format_ARGB32).save(QDir(src).filePath("etincelle.png"));
                ecrire(QDir(src).filePath("lisez-moi.txt"), "rien");
                ecrire(QDir(src).filePath("titre.json"),
                       QJsonDocument(QJsonObject{{"nom", "Titre du pack"}, {"titre", titres::parDefaut("clip").versJson()}}).toJson());
                const QString fichier = dossiers::travail(QStringLiteral("essai-pack")) + QStringLiteral("/Essai été.pixpack");
                const QString e1 = packs::creer(src, QJsonObject{{"nom", "Pack d'essai été"}, {"licence", "CC0-1.0"}}, fichier);
                verifier(e1.isEmpty() && QFileInfo(fichier).size() > 100, qPrintable(QStringLiteral("packs : .pixpack créé %1").arg(e1)));
                QString nom;
                const QString e2 = packs::installer(fichier, &nom);
                packs::Pack p;
                for (const packs::Pack &x : packs::installes())
                    if (x.nom == nom)
                        p = x;
                verifier(e2.isEmpty() && nom == QStringLiteral("Pack d'essai été") && p.licence == "CC0-1.0" && p.luts.size() == 1
                             && p.lotties.size() == 1 && p.videos.size() == 1 && p.titres.size() == 1
                             && !QFile::exists(QDir(p.dossier).filePath("lisez-moi.txt")),
                         qPrintable(QStringLiteral("packs : ajouté et lu (%1 : %2 LUT, %3 Lottie, %4 vidéos, %5 titres) %6")
                                        .arg(nom).arg(p.luts.size()).arg(p.lotties.size()).arg(p.videos.size()).arg(p.titres.size()).arg(e2)));
                bool titre = false;
                for (const modeles::Entree &x : modeles::tous())
                    titre = titre || (x.famille == nom && x.nom == QStringLiteral("Titre du pack"));
                verifier(titre, "packs : modèle de titre du pack dans « Modèles de titres »");
                verifier(couleurs::lut(p.luts.value(0).toUtf8().toStdString()) != nullptr, "packs : LUT du pack lisible");
                verifier(!packs::installer(src + QStringLiteral("/lisez-moi.txt")).isEmpty()
                             && !packs::retirer(src) && packs::retirer(p.dossier) && !QDir(p.dossier).exists(),
                         "packs : fichier non valable refusé, retrait (seulement dans le dossier des packs)");
                QDir(dossiers::travail(QStringLiteral("essai-pack"))).removeRecursively();
            }
            {   // carte graphique pour l'IA
                const QStringList cartes = cartesia::noms();
                std::printf("        cartes : %s (automatique : %s)\n", qPrintable(cartes.join(", ")),
                            qPrintable(cartesia::automatique()));
                verifier(cartes.isEmpty() || cartes.contains(cartesia::automatique()), "carte IA : l'automatique est une des cartes");
                QSettings().setValue("ia/carte", "processeur");
                cartesia::appliquer();
                const bool proc = carteia::processeur();
                QSettings().setValue("ia/carte", cartes.value(cartes.size() - 1));
                cartesia::appliquer();
                const bool derniere = cartes.isEmpty() || carteia::utilisee().nom == cartes.last().toStdWString();
                QSettings().remove("ia/carte");
                cartesia::appliquer();
                verifier(proc && derniere && !carteia::processeur() && qEnvironmentVariableIsEmpty("PIXANE_CARTE"),
                         "carte IA : processeur, carte choisie, automatique (PIXANE_CARTE)");
                verifier(carteia::memeNom("NVIDIA GeForce RTX 3060 Ti", "nvidia geforce rtx 3060 ti ")
                             && !carteia::memeNom("Intel(R) UHD Graphics", "NVIDIA GeForce RTX 3060 Ti"),
                         "carte IA : même carte malgré l'écriture");
            }
            {   // traduction des sous-titres
                verifier(traduction::chemin("fr", "en").size() == 1 && traduction::chemin("fr", "de").size() == 1
                             && traduction::chemin("ko", "fr").size() == 2 && traduction::chemin("fr", "fr").isEmpty(),
                         "traduction : paire directe, ou deux temps par l'anglais");
                const auto fichiers = traduction::modeles(traduction::chemin("ko", "fr"));
                verifier(fichiers.size() == 12 && fichiers[0].url.contains("/resolve/") && !fichiers[0].empreinte.isEmpty()
                             && fichiers[0].fichier.startsWith("traduction/ko-en/"),
                         "traduction : fichiers des modèles (version fixée, empreintes)");
                verifier(traduction::cibles("fr").size() >= 10 && traduction::sources().size() >= 15,
                         qPrintable(QStringLiteral("traduction : %1 langues de départ, %2 d'arrivée depuis le français")
                                        .arg(traduction::sources().size()).arg(traduction::cibles("fr").size())));
                verifier(traduction::commeOriginal("one two three four five six", "a\nb") == "one two three\nfour five six"
                             && traduction::commeOriginal("one two three four", "ab") == "one two three four",
                         "traduction : deux lignes si l'original en avait deux");
                {   // téléchargement d'un petit fichier sans empreinte (taille vérifiée) dans un sous-dossier
                    modelesia::Modele petit;
                    for (const auto &m : traduction::modeles(traduction::chemin("de", "en")))
                        if (m.fichier.endsWith("config.json"))
                            petit = m;
                    const bool avant = modelesia::installe(petit);
                    TelechargementModele t(petit);
                    bool ok = false;
                    QString err;
                    QEventLoop boucle;
                    QObject::connect(&t, &TelechargementModele::fini, [&](bool r, const QString &e) { ok = r; err = e; boucle.quit(); });
                    t.demarrer();
                    if (t.enCours())
                        boucle.exec();
                    if (!ok && (err.contains("host", Qt::CaseInsensitive) || err.contains("unreachable", Qt::CaseInsensitive) || err.contains("denied", Qt::CaseInsensitive)))
                        std::printf("        (téléchargement non essayé : pas d'Internet)\n");
                    else
                        verifier(ok && modelesia::installe(petit), qPrintable(QStringLiteral("traduction : petit fichier téléchargé dans son sous-dossier %1").arg(err)));
                    if (!avant)
                        QFile::remove(modelesia::chemin(petit));
                }
                const auto ch = traduction::chemin("fr", "en");
                if (modelesia::installes(traduction::modeles(ch)) && QFile::exists(soustitres::programme())) {
                    Traduction tr;
                    QStringList res;
                    QString err;
                    QEventLoop boucle;
                    QObject::connect(&tr, &Traduction::fini, [&](const QStringList &r) { res = r; boucle.quit(); });
                    QObject::connect(&tr, &Traduction::echec, [&](const QString &e) { err = e; boucle.quit(); });
                    QElapsedTimer ch2;
                    ch2.start();
                    if (tr.demarrer({QStringLiteral("Bonjour et bienvenue."), QString(),
                                     QStringLiteral("Le soleil brillait sur la plage\net les enfants jouaient.")}, ch))
                        boucle.exec();
                    std::printf("        traduction : %lld ms : %s\n", ch2.elapsed(), qPrintable(res.join(" | ")));
                    verifier(err.isEmpty() && res.size() == 3 && res[0].contains("welcome", Qt::CaseInsensitive)
                                 && res[1].isEmpty() && res[2].contains("beach", Qt::CaseInsensitive),
                             qPrintable(QStringLiteral("traduction réelle français -> anglais %1").arg(err)));
                } else {
                    std::printf("        (traduction réelle non essayée : modèle fr-en absent)\n");
                }
            }
            verifier(!e1.isEmpty() && e1 == e2, "recherche : empreinte du montage stable");
        }
        const QImage dessin = titres::apercu(m.clip(m.clipsDe(piste)[1].id).titre, QSize(1280, 720), ips, 60, 30);
        verifier(lumiere(dessin, QRectF(0.1, 0.70, 0.8, 0.25)) > 0.02 && lumiere(dessin, QRectF(0, 0, 1, 0.6)) < 0.001,
                 "le sous-titre est dessiné en bas de l'image");
        // texte long : coupé en lignes qui tiennent dans l'image
        Titre long_ = titres::parDefaut(QStringLiteral("legende"));
        long_.texte = QStringLiteral("Une phrase très longue qui ne tient pas sur une seule ligne dans une image "
                                     "en hauteur pour les réseaux sociaux");
        const QImage vertical = titres::apercu(long_, QSize(540, 960), ips, 60, 30);
        verifier(lumiere(vertical, QRectF(0, 0.5, 0.03, 0.5)) < 0.001 && lumiere(vertical, QRectF(0.97, 0.5, 0.03, 0.5)) < 0.001
                     && lumiere(vertical, QRectF(0.1, 0.6, 0.8, 0.35)) > 0.02,
                 "un long sous-titre passe à la ligne sans sortir de l'image");
        verifier(m.annuler() && m.pistes().size() == pistesAvant && m.sousTitres().isEmpty(),
                 "Annuler retire la piste et tous les sous-titres d'un coup");
        m.pause();

        // reconnaissance de la parole (si le modèle est installé), voix de synthèse de Windows
        if (!soustitres::modeleInstalle()) {
            std::printf("        (modèle Whisper absent : reconnaissance non essayée)\n");
        } else {
            const QString dossier = QDir::temp().filePath(QStringLiteral("pixane-essai-parole"));
            QDir().mkpath(dossier);
            QProcess::execute(QStringLiteral("powershell"),
                              {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                               QStringLiteral("-File"),
                               QCoreApplication::applicationDirPath() + QStringLiteral("/../tests/parole.ps1"), dossier});
            struct Cas {
                const char *fichier, *langue, *attendu1, *attendu2;
            };
            for (const Cas &c : {Cas{"parole_fr.wav", "auto", "vacances", "plage"},
                                 Cas{"parole_en.wav", "en", "holiday", "beach"}}) {
                Moteur mp;
                const QString wav = QDir(dossier).filePath(QString::fromLatin1(c.fichier));
                mp.ajouterALaFin(video); // image de 6 s, puis la parole à 2 s : les temps doivent suivre
                const int idSon = mp.poser(wav, 50, mp.pisteAudio(1) ? mp.pisteAudio(1) : mp.ajouterPiste(false));
                verifier(idSon, "poser la parole à 2 s sur A2");
                // la piste A1 (son de la vidéo) coupée : seule la parole est écoutée
                mp.reglerPiste(mp.pisteAudio(0), false, true);
                Transcription tr;
                QVector<SousTitre> trouves;
                QString langue, erreur, carte;
                QEventLoop boucle;
                QObject::connect(&tr, &Transcription::fini, &boucle, [&](const QVector<SousTitre> &s, const QString &l) {
                    trouves = s;
                    langue = l;
                    boucle.quit();
                });
                QObject::connect(&tr, &Transcription::echec, &boucle, [&](const QString &e) {
                    erreur = e;
                    boucle.quit();
                });
                QObject::connect(&tr, &Transcription::materiel, &boucle, [&](const QString &n) {
                    if (carte.isEmpty())
                        carte = n;
                });
                QElapsedTimer chrono;
                chrono.start();
                QTimer::singleShot(300000, &boucle, &QEventLoop::quit);
                if (tr.demarrer(mp, QString::fromLatin1(c.langue), 84))
                    boucle.exec();
                QString texte;
                for (const SousTitre &s : std::as_const(trouves))
                    texte += QStringLiteral("[%1-%2] %3 ").arg(s.debut).arg(s.fin).arg(s.texte);
                std::printf("        %s (%s) : %lld ms, carte « %s », langue %s, %s\n        %s\n", c.fichier, c.langue,
                            chrono.elapsed(), qPrintable(carte), qPrintable(langue), qPrintable(erreur),
                            qPrintable(texte));
                verifier(erreur.isEmpty() && !trouves.isEmpty()
                             && texte.contains(QLatin1String(c.attendu1), Qt::CaseInsensitive)
                             && texte.contains(QLatin1String(c.attendu2), Qt::CaseInsensitive),
                         "la parole est reconnue");
                verifier(!trouves.isEmpty() && trouves.first().debut >= 40 && trouves.first().debut <= 75,
                         "le premier sous-titre commence avec la parole (vers 2 s)");
                if (QLatin1String(c.langue) == QLatin1String("auto")) {
                    verifier(langue == QLatin1String("fr"), "langue française reconnue toute seule");
                    // recherche dans la vraie parole reconnue : « plage » est dit vers la fin (après 9 s)
                    const auto t = soustitres::chercher(trouves, QStringLiteral("PLAGE"));
                    verifier(t.size() == 1 && t[0].position > trouves[t[0].index].debut && t[0].position < trouves[t[0].index].fin,
                             qPrintable(QStringLiteral("recherche dans la parole reconnue : « plage » trouvé au mot (image %1)")
                                            .arg(t.isEmpty() ? -1 : t[0].position)));
                }
                // karaoké : un temps par mot, dans l'ordre, à l'intérieur du sous-titre
                bool motsOk = !trouves.isEmpty();
                for (const SousTitre &s : std::as_const(trouves)) {
                    const int n = int(s.texte.split(QLatin1Char(' '), Qt::SkipEmptyParts).size());
                    motsOk = motsOk && s.mots.size() == n;
                    for (int k = 0; motsOk && k < s.mots.size(); ++k)
                        motsOk = s.mots[k].x() >= s.debut - 3 && s.mots[k].y() <= s.fin + 12
                                 && (k == 0 || s.mots[k].x() >= s.mots[k - 1].x());
                    if (!motsOk)
                        std::printf("        mots : %lld pour « %s »\n", qlonglong(s.mots.size()), qPrintable(s.texte));
                }
                verifier(motsOk, "karaoké : chaque mot reconnu a son temps");
                mp.pause();
            }
        }
    }

    // --- karaoké : les mots se colorent au moment où ils sont dits
    {
        Titre k = titres::parDefaut(QStringLiteral("legende"));
        k.texte = QStringLiteral("un deux trois");
        k.karaoke = true;
        k.couleurChantee = QColor(255, 0, 0);
        k.fond = false;
        k.mots = {QPoint(0, 10), QPoint(10, 20), QPoint(20, 30)};
        auto rouges = [](const QImage &im) {
            int n = 0;
            const QImage i = im.convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < i.height(); ++y)
                for (int x = 0; x < i.width(); ++x) {
                    const QRgb c = i.pixel(x, y);
                    n += qAlpha(c) > 200 && qRed(c) > 200 && qGreen(c) < 60;
                }
            return n;
        };
        const QSize s(640, 360);
        const int r0 = rouges(titres::apercu(k, s, 25, 40, 1)), r1 = rouges(titres::apercu(k, s, 25, 40, 12)),
                  r2 = rouges(titres::apercu(k, s, 25, 40, 35));
        std::printf("        karaoké : %d, %d, %d points colorés\n", r0, r1, r2);
        verifier(r0 == 0 && r1 > 0 && r2 > r1, "karaoké : les mots se colorent l'un après l'autre");
        // clip rogné de 10 images au début : le 1er mot est déjà dit
        verifier(rouges(titres::apercu(titres::decale(k, 10), s, 25, 30, 1)) > 0, "karaoké : temps suivent le rognage");
        verifier(Titre::depuisJson(k.versJson()) == k, "karaoké : relu du projet");
        Titre sans = k; // sans temps (texte retouché) : mots répartis sur la durée
        sans.mots.clear();
        verifier(rouges(titres::apercu(sans, s, 25, 40, 39)) > r1, "karaoké : sans temps, réparti sur le sous-titre");
    }

    // --- égaliser le volume (EBU R128) : la parole et la note de 440 Hz réglées à -14 LUFS (sans dépasser -1 dB de
    // crête), puis le montage exporté est mesuré : chaque partie doit avoir le volume prévu (à 0,5 LU près)
    {
        const QString dossierParole = QDir::temp().filePath(QStringLiteral("pixane-essai-parole"));
        const QString parole = QDir(dossierParole).filePath(QStringLiteral("parole_fr.wav"));
        if (!QFileInfo::exists(parole)) {
            QDir().mkpath(dossierParole);
            QProcess::execute(QStringLiteral("powershell"),
                              {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                               QStringLiteral("-File"),
                               QCoreApplication::applicationDirPath() + QStringLiteral("/../tests/parole.ps1"),
                               dossierParole});
        }
        Moteur mv;
        const int a1 = mv.ajouterALaFin(video);
        const int a2 = mv.poser(parole, mv.duree(), mv.pisteAudio(0));
        int s1 = 0;
        for (int l : mv.lies(a1))
            if (mv.clip(l).estSon)
                s1 = l;
        verifier(s1 && a2, "volume : deux sons posés l'un après l'autre");
        std::atomic_bool non = false;
        const int ipsNum = int(std::lround(mv.ips() * 1000));
        QMap<int, double> volumes, attendu;
        for (int id : {s1, a2}) {
            const ClipPose c = mv.clip(id);
            const sonie::Mesure m = sonie::mesurer(c.chemin, c.entree, c.sortie, ipsNum, 1000, non);
            std::printf("        %s : %.1f LUFS, crête %.1f dB\n", qPrintable(QFileInfo(c.chemin).fileName()), m.lufs, m.crete);
            verifier(m.ok, "volume : mesuré");
            volumes.insert(id, sonie::gainPour(m, -14));
            attendu.insert(id, m.lufs + volumes[id]); // -14, ou moins si la crête l'empêche (pas de saturation)
        }
        verifier(mv.reglerVolumes(volumes) && std::abs(mv.clip(s1).volumeDb - volumes[s1]) < 0.01,
                 "volume : les deux clips réglés d'un coup");
        const QString xml = QDir::temp().filePath(QStringLiteral("pixane-essai-volume.mlt"));
        const QString wav = QDir::temp().filePath(QStringLiteral("pixane-essai-volume.wav"));
        QFile::remove(wav);
        verifier(mv.enregistrerMontage(xml), "volume : montage enregistré");
        QProcess::execute(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                          {xml, wav, QStringLiteral("f=wav"), QStringLiteral("acodec=pcm_s16le"), QStringLiteral("vn=1")});
        const ClipPose c1 = mv.clip(s1), c2 = mv.clip(a2);
        const sonie::Mesure r1 = sonie::mesurer(wav, c1.debut, c1.fin() - 1, ipsNum, 1000, non);
        const sonie::Mesure r2 = sonie::mesurer(wav, c2.debut, c2.fin() - 1, ipsNum, 1000, non);
        std::printf("        après réglage, dans l'export : %.1f et %.1f LUFS (attendu %.1f et %.1f)\n", r1.lufs, r2.lufs,
                    attendu[s1], attendu[a2]);
        verifier(r1.ok && r2.ok && std::abs(r1.lufs - attendu[s1]) < 0.5 && std::abs(r2.lufs - attendu[a2]) < 0.5
                     && std::abs(attendu[s1] + 14) < 0.01,
                 "volume : dans l'export, chaque son a le volume voulu (-14 LUFS, ou le plus fort sans saturer)");
        verifier(mv.annuler() && std::abs(mv.clip(s1).volumeDb) < 0.01 && std::abs(mv.clip(a2).volumeDb) < 0.01,
                 "volume : Annuler remet les deux volumes d'un coup");
        mv.pause();
    }

    // --- ducking : la « musique » (note de 440 Hz, A1) baisse pendant la voix (parole posée à 2 s sur A2)
    {
        const QString parole = QDir(QDir::temp().filePath(QStringLiteral("pixane-essai-parole")))
                                   .filePath(QStringLiteral("parole_fr.wav"));
        Moteur md;
        md.ajouterALaFin(video);
        md.ajouterALaFin(video);
        const int pisteMusique = md.pisteAudio(0);
        const int pisteVoix = md.ajouterPiste(false);
        const int v = md.poser(parole, 50, pisteVoix);
        verifier(v != 0, "ducking : voix posée à 2 s");
        QVector<ClipPose> voix, musique;
        for (const ClipPose &c : md.clips()) {
            if (c.estSon && c.piste == pisteVoix)
                voix << c;
            if (c.estSon && c.piste == pisteMusique)
                musique << c;
        }
        std::atomic_bool non = false;
        const QVector<QPoint> zones = ducking::zonesVoix(voix, md.ips(), non);
        QString z;
        for (const QPoint &p : zones)
            z += QStringLiteral("[%1-%2] ").arg(p.x()).arg(p.y());
        std::printf("        zones de voix : %s\n", qPrintable(z));
        verifier(!zones.isEmpty() && zones.first().x() >= 48 && zones.first().x() <= 75, "ducking : la voix est trouvée vers 2 s");
        QMap<int, QMap<int, double>> points;
        for (const ClipPose &c : std::as_const(musique))
            points.insert(c.id, ducking::pointsBaisses(c, zones, 12, 6, 20));
        verifier(md.reglerPointsVolumes(points, QStringLiteral("ducking")), "ducking : points posés sur la musique");
        const ClipPose m0 = md.clip(musique.first().id);
        const int dedans = (zones.first().x() + zones.first().y()) / 2;
        std::printf("        volume de la musique : %.1f dB avant la voix, %.1f dB pendant\n", m0.volumeA(10),
                    m0.volumeA(m0.entree + dedans - m0.debut));
        verifier(std::abs(m0.volumeA(10)) < 0.01 && std::abs(m0.volumeA(m0.entree + dedans - m0.debut) + 12) < 0.01,
                 "ducking : musique normale avant la voix, -12 dB pendant");
        // dans l'export, la musique seule (voix coupée) est bien plus faible pendant la voix
        md.reglerPiste(pisteVoix, false, true);
        const QString xml = QDir::temp().filePath(QStringLiteral("pixane-essai-ducking.mlt"));
        const QString wav = QDir::temp().filePath(QStringLiteral("pixane-essai-ducking.wav"));
        QFile::remove(wav);
        md.enregistrerMontage(xml);
        QProcess::execute(QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe"),
                          {xml, wav, QStringLiteral("f=wav"), QStringLiteral("acodec=pcm_s16le"), QStringLiteral("vn=1")});
        const int ipsNum = int(std::lround(md.ips() * 1000));
        const sonie::Mesure avant = sonie::mesurer(wav, 0, 40, ipsNum, 1000, non);
        const sonie::Mesure pendant = sonie::mesurer(wav, dedans - 10, dedans + 10, ipsNum, 1000, non);
        std::printf("        export : %.1f LUFS avant la voix, %.1f LUFS pendant\n", avant.lufs, pendant.lufs);
        verifier(avant.ok && pendant.ok && std::abs(avant.lufs - pendant.lufs - 12) < 1.5,
                 "ducking : dans l'export, la musique est 12 dB plus bas pendant la voix");
        md.annuler(); // la piste voix coupée pour la mesure
        verifier(md.annuler() && md.clip(m0.id).pointsVolume.isEmpty(), "ducking : Annuler retire tous les points");
        md.pause();
    }

    // --- voix et musique (IA HT-Demucs, si le modèle est installé) : une voix seule va dans « voix », un son
    // sans voix (440 Hz) dans « musique » ; puis un clip joue sans la voix
    if (!modelesia::installe(modelesia::demucs())) {
        std::printf("        (modèle HT-Demucs absent : séparation non essayée)\n");
    } else {
        const QString dossierParole = QDir::temp().filePath(QStringLiteral("pixane-essai-parole"));
        QDir().mkpath(dossierParole);
        const QString parole = QDir(dossierParole).filePath(QStringLiteral("parole_fr.wav"));
        if (!QFileInfo::exists(parole))
            QProcess::execute(QStringLiteral("powershell"),
                              {QStringLiteral("-NoProfile"), QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                               QStringLiteral("-File"),
                               QCoreApplication::applicationDirPath() + QStringLiteral("/../tests/parole.ps1"),
                               dossierParole});
        auto niveau = [](const QString &f) { // niveau moyen (RMS) d'un WAV 16 bits écrit par pixane-ia
            QFile w(f);
            if (!w.open(QIODevice::ReadOnly) || w.size() <= 44)
                return -1.0;
            w.seek(44);
            const QByteArray d = w.readAll();
            const auto *s = reinterpret_cast<const int16_t *>(d.constData());
            const qsizetype n = d.size() / 2;
            double e = 0;
            for (qsizetype i = 0; i < n; ++i)
                e += double(s[i]) * s[i];
            return std::sqrt(e / std::max<qsizetype>(1, n)) / 32768.0;
        };
        for (const QString &f : {parole, video}) {
            QDir(dossiers::travail(QStringLiteral("voix"))).remove(dossiers::empreinte(f) + QStringLiteral("-voix.wav"));
            QDir(dossiers::travail(QStringLiteral("voix"))).remove(dossiers::empreinte(f) + QStringLiteral("-musique.wav"));
            QEventLoop boucle;
            QString erreur;
            QObject::connect(&Separations::instance(), &Separations::pret, &boucle, [&](const QString &s) {
                if (s == f)
                    boucle.quit();
            });
            QObject::connect(&Separations::instance(), &Separations::echec, &boucle, [&](const QString &s, const QString &e) {
                if (s == f) {
                    erreur = e;
                    boucle.quit();
                }
            });
            QTimer::singleShot(300000, &boucle, &QEventLoop::quit);
            QElapsedTimer chrono;
            chrono.start();
            Separations::instance().demander(f);
            boucle.exec();
            QObject::disconnect(&Separations::instance(), nullptr, &boucle, nullptr);
            const double v = niveau(Separations::fichier(f, QStringLiteral("voix")));
            const double mu = niveau(Separations::fichier(f, QStringLiteral("sans_voix")));
            std::printf("        %s : %lld ms, voix %.4f, musique %.4f %s\n", qPrintable(QFileInfo(f).fileName()),
                        chrono.elapsed(), v, mu, qPrintable(erreur));
            if (f == parole)
                verifier(v > 0.01 && v > 5 * mu, "séparation : la parole va dans « voix »");
            else
                verifier(mu > 0.01 && mu > 5 * v, "séparation : un son sans voix va dans « musique »");
        }
        Moteur ms;
        const int idV = ms.ajouterALaFin(video);
        int idS = 0;
        for (int l : ms.lies(idV))
            if (ms.clip(l).estSon)
                idS = l;
        {   // réduction du bruit de fond : un souffle constant baisse nettement
            const QString wav = QDir::temp().filePath(QStringLiteral("pixane-essai-souffle.wav"));
            {
                QFile f(wav);
                f.open(QIODevice::WriteOnly);
                const int n = 48000 * 6;
                auto u32 = [&f](quint32 x) { f.write(reinterpret_cast<const char *>(&x), 4); };
                auto u16 = [&f](quint16 x) { f.write(reinterpret_cast<const char *>(&x), 2); };
                f.write("RIFF");
                u32(36 + n * 2);
                f.write("WAVEfmt ");
                u32(16);
                u16(1);
                u16(1);
                u32(48000);
                u32(96000);
                u16(2);
                u16(16);
                f.write("data");
                u32(n * 2);
                quint32 graine = 12345;
                for (int k = 0; k < n; ++k) {
                    graine = graine * 1664525u + 1013904223u;
                    const qint16 x = qint16((int(graine >> 16) % 2001 - 1000) * 2); // souffle d'environ -24 dB
                    f.write(reinterpret_cast<const char *>(&x), 2);
                }
            }
            Moteur mb;
            const int id = mb.poser(wav, 0, mb.pisteAudio(0));
            // niveau moyen sur une seconde, lue d'un trait (le débruitage apprend le bruit en écoutant)
            auto niveau = [&mb]() {
                const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-souffle.mlt"));
                if (!mb.enregistrerMontage(fichier))
                    return -1.0;
                Mlt::Profile profil;
                Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
                if (!p.is_valid())
                    return -1.0;
                p.seek(0);
                double somme = 0;
                int compte = 0;
                for (int i = 0; i < 148; ++i) {
                    std::unique_ptr<Mlt::Frame> f(p.get_frame());
                    mlt_audio_format format = mlt_audio_f32le;
                    int frequence = 48000, canaux = 2, echantillons = mlt_audio_calculate_frame_samples(25, 48000, i);
                    const float *a = static_cast<const float *>(f->get_audio(format, frequence, canaux, echantillons));
                    if (i >= 100 && a)
                        for (int k = 0; k < echantillons * canaux; ++k, ++compte)
                            somme += std::abs(a[k]);
                }
                return compte ? somme / compte : -1.0;
            };
            const double avant = niveau();
            verifier(id && mb.reglerDebruitage(id, 3) && mb.clip(id).debruitage == 3, "réduction du bruit réglée");
            const double apres = niveau();
            verifier(avant > 0.005 && apres >= 0 && apres < avant * 0.5,
                     qPrintable(QStringLiteral("réduction du bruit : le souffle baisse (%1 -> %2)").arg(avant).arg(apres)));
            Moteur mc;
            mc.depuisJson(mb.versJson(QDir::tempPath()), QDir::tempPath());
            verifier(mc.clip(id).debruitage == 3, "réduction du bruit gardée dans le projet");
            {   // égaliseur et compresseur d'une piste : sons de 50 Hz et de 5 kHz mêlés
                const QString f2 = QDir::temp().filePath(QStringLiteral("pixane-essai-eq.wav"));
                {
                    QFile w(f2);
                    w.open(QIODevice::WriteOnly);
                    const int n = 48000 * 6;
                    QByteArray d(n * 4, '\0');
                    auto *e = reinterpret_cast<qint16 *>(d.data());
                    for (int i = 0; i < n; ++i) {
                        // 2 s fort, 2 s faible, 2 s fort : pour le compresseur
                        const double fort = (i / 96000) % 2 == 0 ? 1.0 : 0.15;
                        const double v = fort * (0.25 * std::sin(2 * M_PI * 50 * i / 48000.0) + 0.25 * std::sin(2 * M_PI * 5000 * i / 48000.0));
                        e[2 * i] = e[2 * i + 1] = qint16(v * 32000);
                    }
                    QByteArray t("RIFF");
                    auto u32 = [&t](quint32 v) { t.append(reinterpret_cast<const char *>(&v), 4); };
                    auto u16 = [&t](quint16 v) { t.append(reinterpret_cast<const char *>(&v), 2); };
                    u32(36 + d.size());
                    t += "WAVEfmt ";
                    u32(16); u16(1); u16(2); u32(48000); u32(48000 * 4); u16(4); u16(16);
                    t += "data";
                    u32(d.size());
                    w.write(t + d);
                }
                Moteur me;
                const int ide = me.ajouterALaFin(f2);
                const int pa = me.clip(ide).piste;
                // niveau de chaque bande : sortie filtrée par deux tests simples (Goertzel) sur 0,5 s
                auto bandes = [&me](int depuis, double &bas, double &haut, double &crete) {
                    const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-eq.mlt"));
                    me.enregistrerMontage(fichier);
                    Mlt::Profile profil;
                    Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
                    p.seek(depuis);
                    std::vector<float> g;
                    for (int i = 0; i < 25; ++i) {
                        std::unique_ptr<Mlt::Frame> f(p.get_frame());
                        mlt_audio_format format = mlt_audio_f32le;
                        int frequence = 48000, canaux = 2, ech = mlt_audio_calculate_frame_samples(25, 48000, depuis + i);
                        const float *a = static_cast<const float *>(f->get_audio(format, frequence, canaux, ech));
                        if (i >= 10 && a)
                            for (int k = 0; k < ech; ++k)
                                g.push_back(a[k * canaux]);
                    }
                    auto goertzel = [&g](double hz) {
                        const double w = 2 * M_PI * hz / 48000, c = 2 * std::cos(w);
                        double s1 = 0, s2 = 0;
                        for (float x : g) {
                            const double s0 = x + c * s1 - s2;
                            s2 = s1;
                            s1 = s0;
                        }
                        return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / std::max<size_t>(1, g.size()) * 2;
                    };
                    bas = goertzel(50);
                    haut = goertzel(5000);
                    crete = 0;
                    for (float x : g)
                        crete = std::max(crete, double(std::abs(x)));
                };
                double b0, h0, c0, b1, h1, c1;
                bandes(0, b0, h0, c0);
                SonPiste sp;
                sp.bandes[0] = 9;  // graves +9 dB
                sp.bandes[3] = -9; // présence -9 dB
                verifier(me.reglerSonPiste(pa, sp), "égaliseur réglé sur la piste");
                bandes(0, b1, h1, c1);
                verifier(b1 > b0 * 1.8 && h1 < h0 * 0.6,
                         qPrintable(QStringLiteral("égaliseur : graves montés (%1 -> %2), présence baissée (%3 -> %4)")
                                        .arg(b0).arg(b1).arg(h0).arg(h1)));
                verifier(c1 < 0.95, qPrintable(QStringLiteral("égaliseur : pas de saturation (crête %1)").arg(c1)));
                double bf, hf, cf, bq, hq, cq, bf2, hf2, cf2, bq2, hq2, cq2;
                me.reglerSonPiste(pa, SonPiste{});
                bandes(0, bf, hf, cf);
                bandes(50, bq, hq, cq);
                SonPiste comp;
                comp.compresseur = 3;
                me.reglerSonPiste(pa, comp);
                bandes(0, bf2, hf2, cf2);
                bandes(50, bq2, hq2, cq2);
                verifier(cf2 / cq2 < cf / cq * 0.7,
                         qPrintable(QStringLiteral("compresseur : écart fort / faible réduit (%1 -> %2)").arg(cf / cq).arg(cf2 / cq2)));
                {   // plugin CLAP d'essai (gain) sur la piste : -12 dB baisse le son ; coupé = son d'origine ; projet
                    const QString gainClap = QCoreApplication::applicationDirPath() + QStringLiteral("/plugins-essai/essai-gain.clap");
                    auto inst = hoteson::Instance::creer("clap", gainClap.toUtf8().toStdString(), "net.pixane.essai.gain", 48000, 2, 4096);
                    verifier(inst != nullptr, "plugin CLAP d'essai chargé");
                    if (inst) {
                        double bp0, hp0, cp0, bp1, hp1, cp1, bp2, hp2, cp2;
                        me.reglerSonPiste(pa, SonPiste{});
                        bandes(0, bp0, hp0, cp0);
                        inst->reglerParametre(0, 0.25); // -12 dB (de -24 à +24)
                        SonPiste sp2;
                        sp2.plugins << PluginSon{QStringLiteral("clap"), gainClap, QStringLiteral("net.pixane.essai.gain"),
                                                 QStringLiteral("Gain d'essai"), QByteArray::fromStdString(inst->etat()), true};
                        verifier(me.reglerSonPiste(pa, sp2), "plugin posé sur la piste");
                        bandes(0, bp1, hp1, cp1);
                        verifier(cp1 < cp0 * 0.33 && cp1 > cp0 * 0.18,
                                 qPrintable(QStringLiteral("plugin CLAP : son baissé de 12 dB (crête %1 -> %2)").arg(cp0).arg(cp1)));
                        sp2.plugins[0].actif = false;
                        me.reglerSonPiste(pa, sp2);
                        bandes(0, bp2, hp2, cp2);
                        verifier(std::abs(cp2 - cp0) < cp0 * 0.05, "plugin coupé : son d'origine");
                        sp2.plugins[0].actif = true;
                        me.reglerSonPiste(pa, sp2);
                        Moteur me3;
                        me3.depuisJson(me.versJson(QDir::tempPath()), QDir::tempPath());
                        verifier(me3.piste(pa).son == sp2, "plugins de la piste gardés dans le projet (avec leurs réglages)");
                        me.reglerSonPiste(pa, comp);
                    }
                }
                const QJsonObject js = me.versJson(QDir::tempPath());
                Moteur me2;
                me2.depuisJson(js, QDir::tempPath());
                verifier(me2.piste(pa).son == comp, "égaliseur et compresseur gardés dans le projet");
                QFile::remove(f2);
            }
            {   // un son qui n'est pas du bruit (le son de la vidéo d'essai) reste presque entier
                const int idv = mb.poser(QStringLiteral("D:/dev-pixane/essais/essai_son.mp4"), 200, mb.pisteVideo(0));
                const QVector<int> l = mb.lies(idv);
                const int ids = l.size() > 1 ? l.last() : 0;
                auto niveauA = [&mb](int depuis) {
                    const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-souffle.mlt"));
                    mb.enregistrerMontage(fichier);
                    Mlt::Profile profil;
                    Mlt::Producer p(profil, "xml", fichier.toUtf8().constData());
                    p.seek(depuis);
                    double somme = 0;
                    int compte = 0;
                    for (int i = 0; i < 60; ++i) {
                        std::unique_ptr<Mlt::Frame> f(p.get_frame());
                        mlt_audio_format format = mlt_audio_f32le;
                        int frequence = 48000, canaux = 2, echantillons = mlt_audio_calculate_frame_samples(25, 48000, depuis + i);
                        const float *a = static_cast<const float *>(f->get_audio(format, frequence, canaux, echantillons));
                        if (i >= 20 && a)
                            for (int k = 0; k < echantillons * canaux; ++k, ++compte)
                                somme += std::abs(a[k]);
                    }
                    return compte ? somme / compte : -1.0;
                };
                const double avant = niveauA(230);
                mb.reglerDebruitage(ids, 2);
                const double apres = niveauA(230);
                verifier(ids && avant > 0.01 && apres > avant * 0.75,
                         qPrintable(QStringLiteral("réduction du bruit : le vrai son reste (%1 -> %2)").arg(avant).arg(apres)));
            }
            mb.pause();
            QFile::remove(wav);
        }
        verifier(idS && ms.separerSon(idV, QStringLiteral("sans_voix")) && ms.clip(idS).separation == QLatin1String("sans_voix"),
                 "séparation : le son lié à la vidéo joue sans la voix");
        const QString xmlSep = QDir::temp().filePath(QStringLiteral("pixane-essai-separation.mlt"));
        QFile fx(xmlSep);
        verifier(ms.enregistrerMontage(xmlSep) && fx.open(QIODevice::ReadOnly)
                     && QString::fromUtf8(fx.readAll()).contains(QStringLiteral("-musique.wav")),
                 "séparation : le montage (et l'export) utilise la musique seule");
        fx.close();
        verifier(ms.annuler() && ms.clip(idS).separation.isEmpty(), "séparation : Annuler remet le son d'origine");
        verifier(ms.retablir() && ms.clip(idS).separation == QLatin1String("sans_voix"), "séparation : Rétablir");
        ms.pause();
    }

    // --- visualiseur audio : spectre du son (440 Hz dans la vidéo d'essai), puis barres dessinées sur l'image
    {
        const QString fichierSpectre = Spectres::fichierCache(video);
        QFile::remove(fichierSpectre); // calcul refait à chaque essai
        Spectres::instance().oublier();
        QElapsedTimer chrono;
        chrono.start();
        Moteur m;
        const int a = m.ajouterALaFin(video);
        verifier(a != 0, "visualiseur : vidéo posée");
        verifier(Spectres::instance().fichier(video).isEmpty(), "visualiseur : calcul du spectre lancé");
        while (Spectres::instance().fichier(video).isEmpty() && !Spectres::instance().impossible(video)
               && chrono.elapsed() < 120000) {
            QCoreApplication::processEvents();
            QThread::msleep(50);
        }
        std::printf("        spectre calculé en %lld ms\n", chrono.elapsed());
        visu::Spectre s;
        verifier(s.lire(fichierSpectre.toStdString()) && s.bandes == visu::BANDES
                     && std::abs(s.pas - 6 * visu::PAR_SECONDE) <= 3,
                 "spectre : 64 bandes, 60 valeurs par seconde pendant 6 s");
        float b[visu::BANDES] = {};
        s.valeurs(3.0, b);
        const int fort = int(std::max_element(b, b + visu::BANDES) - b);
        // fréquence au centre de cette bande (bandes de 40 Hz à 95 % de la moitié de la fréquence mono)
        bool proche = false;
        for (double fmax : {48000.0 / 4 * 0.95, 44100.0 / 4 * 0.95}) {
            const double fc = 40 * std::pow(fmax / 40, (fort + 0.5) / visu::BANDES);
            proche = proche || (fc > 380 && fc < 520);
        }
        std::printf("        bande la plus forte : n° %d (%.2f), bande 5 : %.2f\n", fort, b[fort], b[5]);
        verifier(proche && b[fort] > 0.6 && b[fort] - b[5] > 0.5, "spectre : la bande la plus forte est celle du 440 Hz");

        int debut = 0, fin = 0;
        verifier(m.etendueSon(debut, fin) && debut == 0 && fin == 150, "étendue du son : 0 à 150");
        Titre t = titres::parDefaut(QStringLiteral("visualiseur"));
        t.couleur = QColor(255, 0, 0);
        t.couleur2 = QColor(255, 255, 0);
        t.barres = visu::BANDES; // une barre par bande
        t.largeurZone = 100;
        t.hauteurZone = 50;
        t.position = 7;
        const int v = m.ajouterVisualiseur(t, debut, fin);
        verifier(v != 0, "visualiseur ajouté");
        verifier(m.clip(v).piste != m.pisteVideo(0) && m.clip(v).titre.estVisualiseur() && m.clip(v).duree() == 150,
                 "visualiseur sur sa propre piste, toute la durée du son");
        const QImage im = rendre(m, 75);
        verifier(!im.isNull(), "visualiseur : image rendue");
        // barre la plus haute : colonne avec le plus de pixels rouges / jaunes (la vidéo est bleue)
        int meilleure = -1, hauteurMax = 0, colonnes = 0;
        const int n = visu::BANDES;
        for (int i = 0; i < n && !im.isNull(); ++i) {
            const int x = int((i + 0.5) * im.width() / n);
            int h = 0;
            for (int y = 0; y < im.height(); ++y) {
                const QColor c = im.pixelColor(x, y);
                if (c.red() > 200 && c.blue() < 90)
                    ++h;
            }
            if (h > 2)
                ++colonnes;
            if (h > hauteurMax) {
                hauteurMax = h;
                meilleure = i;
            }
        }
        std::printf("        barre la plus haute : n° %d (%d pixels), %d barres visibles\n", meilleure, hauteurMax,
                    colonnes);
        verifier(std::abs(meilleure - fort) <= 1 && hauteurMax > im.height() / 5,
                 "la barre la plus haute est celle du 440 Hz");
        verifier(m.annuler() && m.clips().size() == 2, "annuler retire le visualiseur");
        verifier(m.retablir(), "rétablir le visualiseur");
        // relu depuis le projet
        const QJsonObject proj = m.versJson(QDir::tempPath());
        Moteur m2;
        verifier(m2.depuisJson(proj, QDir::tempPath()) && m2.clip(v).titre == m.clip(v).titre, "visualiseur relu depuis le projet");
        Spectres::instance().arreter();
    }

    // --- taille dans le montage : ajuster, remplir, taille d'origine
    {
        auto image = [](const QString &nom, int l, int h, bool rayures) {
            QImage i(l, h, QImage::Format_RGB32);
            i.fill(Qt::white);
            if (rayures) // colonnes noires ou blanches au hasard, d'un pixel : perdues si l'image est rétrécie
                for (int y = 0; y < h; ++y) {
                    auto *o = reinterpret_cast<QRgb *>(i.scanLine(y));
                    for (int x = 0; x < l; ++x)
                        if ((unsigned(x) * 2654435761u >> 16) & 1)
                            o[x] = qRgb(0, 0, 0);
                }
            const QString f = QDir::temp().filePath(nom);
            i.save(f);
            return f;
        };
        const QString petite = image("pixane-petite.png", 480, 270, false);
        const QString haute = image("pixane-haute.png", 1080, 1920, false);
        const QString grande = image("pixane-grande.png", 3840, 2160, true);
        Moteur m;
        verifier(!m.tailleDifferente(video), "le premier clip vidéo ne pose pas de question");
        m.ajouterALaFin(video);
        const QSize taille = m.tailleImage();
        std::printf("        montage : %d x %d\n", taille.width(), taille.height());
        verifier(!m.tailleDifferente(video), "même taille que le montage : pas de question");
        verifier(m.tailleDifferente(petite) && m.tailleDifferente(haute) && m.tailleDifferente(grande),
                 "autre taille : question");
        verifier(m.tailleAffichee(haute) == QSizeF(1080, 1920), "taille d'un fichier en hauteur");
        const int id = m.poser(petite, m.duree(), m.pisteVideo(0), QStringLiteral("origine"));
        const int pos = m.clip(id).debut + 10;
        // largeur et hauteur blanches, en parts de l'image
        auto blanc = [&](const QImage &i) {
            int l = 0, h = 0;
            for (int x = 0; x < i.width(); ++x)
                l += i.pixelColor(x, i.height() / 2).red() > 128;
            for (int y = 0; y < i.height(); ++y)
                h += i.pixelColor(i.width() / 2, y).red() > 128;
            std::printf("        blanc : %d x %d\n", l, h);
            return QSize(l, h);
        };
        auto proche = [](QSize a, double l, double h) { return std::abs(a.width() - l) <= 3 && std::abs(a.height() - h) <= 3; };
        verifier(proche(blanc(rendre(m, pos)), 480, 270), "taille d'origine : 480 x 270 au milieu");
        verifier(m.reglerCadrage(id, QString()) && proche(blanc(rendre(m, pos)), taille.width(), taille.height()),
                 "ajuster : toute l'image");
        verifier(m.annuler() && m.clip(id).effets.cadrage == "origine", "annuler remet la taille d'origine");
        const QJsonObject proj = m.versJson(QDir::tempPath());
        Moteur m2;
        verifier(m2.depuisJson(proj, QDir::tempPath()) && m2.clip(id).effets.cadrage == "origine", "cadrage relu depuis le projet");
        const int iv = m.poser(haute, m.duree(), m.pisteVideo(0));
        const int pv = m.clip(iv).debut + 10;
        const double largeurHaute = taille.height() * 1080.0 / 1920;
        verifier(proche(blanc(rendre(m, pv)), largeurHaute, taille.height()), "en hauteur, ajustée : bandes sur les côtés");
        m.reglerCadrage(iv, QStringLiteral("remplir"));
        verifier(proche(blanc(rendre(m, pv)), taille.width(), taille.height()), "en hauteur, remplir : plus de bandes");
        Effets e = m.clip(iv).effets;
        e.zoom = 50;
        m.reglerEffets(iv, e);
        const double voulu = 0.5 * taille.width();
        verifier(std::abs(blanc(rendre(m, pv)).width() - voulu) <= 3, "remplir + zoom 50 % : moitié de la largeur");
        // export dans d'autres proportions : « remplir » est refait
        e.zoom = 100;
        m.reglerEffets(iv, e);
        const QString fichier = QDir::temp().filePath("pixane-essai-cadrage.mlt");
        m.enregistrerMontage(fichier);
        exportation::adapterTaille(fichier, QSize(720, 1280));
        QFile f(fichier);
        f.open(QIODevice::ReadOnly);
        const QString xml = QString::fromUtf8(f.readAll());
        f.close();
        const auto r = QRegularExpression("pixane\\.rapport\">[^<]*</property>\\s*<property name=\"transition\\.rect\">([^<]*)<")
                           .match(xml);
        verifier(r.hasMatch() && r.captured(1).startsWith("0.000% 0.000% 100.000%"),
                 "export en hauteur : l'image en hauteur remplit sans agrandir");
        // netteté du zoom : les vrais pixels du fichier 4K
        const int ig = m.poser(grande, m.duree(), m.pisteVideo(0));
        const int pg = m.clip(ig).debut + 10;
        // part (en %) des colonnes du milieu identiques à celles du fichier, montrées à un pixel pour un pixel
        auto contraste = [](const QImage &i) {
            int n = 0, justes = 0;
            for (int x = 0; x < i.width(); ++x, ++n) {
                const unsigned s = unsigned(x + (3840 - i.width()) / 2);
                justes += (i.pixelColor(x, i.height() / 2).red() < 128) == bool((s * 2654435761u >> 16) & 1);
            }
            return n ? 100 * justes / n : 0;
        };
        const int flou = contraste(rendre(m, pg));
        e = m.clip(ig).effets;
        e.zoom = 100.0 * 3840 / taille.width();
        m.reglerEffets(ig, e);
        const int net = contraste(rendre(m, pg));
        e.zoom = 100;
        m.reglerEffets(ig, e);
        m.reglerCadrage(ig, QStringLiteral("origine"));
        const int origine = contraste(rendre(m, pg));
        std::printf("        colonnes exactes (%%) : ajustée %d, zoom %d, taille d'origine %d\n", flou, net, origine);
        verifier(net > 95 && origine > 95 && flou < 80, "le zoom utilise les vrais pixels du fichier");
        // coller les effets garde la taille du clip
        m.copier(id);
        m.collerEffets(ig);
        verifier(m.clip(ig).effets.cadrage == "origine", "coller les effets garde la taille dans le montage");
        for (const QString &x : {petite, haute, grande, fichier})
            QFile::remove(x);
    }

    // --- forme d'onde : calculée dans un fil à part, puis gardée dans le dossier de travail
    {
        Ondes &o = Ondes::instance();
        QFile::remove(dossiers::travail(QStringLiteral("ondes")) + QLatin1Char('/') + dossiers::empreinte(video)
                      + QStringLiteral(".ondes")); // calcul refait à chaque essai
        verifier(o.pics(video).isEmpty(), "forme d'onde : calcul lancé");
        QElapsedTimer chrono;
        chrono.start();
        QByteArray pics;
        while ((pics = o.pics(video)).isEmpty() && chrono.elapsed() < 120000) {
            QCoreApplication::processEvents();
            QThread::msleep(50);
        }
        int maxi = 0;
        for (char c : std::as_const(pics))
            maxi = std::max(maxi, int(quint8(c)));
        std::printf("        forme d'onde : %d valeurs en %lld ms, crête %d\n", int(pics.size()), chrono.elapsed(), maxi);
        verifier(pics.size() > 500 && maxi > 50, "forme d'onde calculée (100 valeurs par seconde)");
        o.oublier();
        verifier(o.pics(video) == pics, "forme d'onde relue depuis le dossier de travail");
        o.arreter();
    }
    {   // capture de l'écran par pixane-capture : 2 s d'une petite zone, posées dans un montage
        const QString prog = QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-capture.exe");
        QProcess liste;
        liste.start(prog, {QStringLiteral("lister")});
        liste.waitForFinished(15000);
        const QString lu = QString::fromUtf8(liste.readAllStandardOutput());
        verifier(lu.contains(QLatin1String("ecran ")) && lu.contains(QLatin1String("fini")), "capture : écrans trouvés");
        const QString fichier = QDir::temp().filePath(QStringLiteral("pixane-essai-capture.mkv"));
        QFile::remove(fichier);
        QProcess p;
        p.start(prog, {QStringLiteral("enregistrer"), fichier, QStringLiteral("ecran"), QStringLiteral("0"),
                       QStringLiteral("0"), QStringLiteral("320"), QStringLiteral("240"), QStringLiteral("30"),
                       QStringLiteral("1")});
        p.waitForStarted();
        QByteArray vu;
        for (QElapsedTimer ch = [] { QElapsedTimer x; x.start(); return x; }(); !vu.contains("debut") && ch.elapsed() < 10000;) {
            p.waitForReadyRead(50);
            vu += p.readAllStandardOutput();
        }
        QElapsedTimer ch;
        ch.start();
        while (ch.elapsed() < 2000)
            p.waitForReadyRead(50);
        p.write("q\n");
        p.closeWriteChannel();
        p.waitForFinished(10000);
        const QString sortie = QString::fromUtf8(vu + p.readAllStandardOutput());
        Moteur mc;
        const int id = mc.ajouterALaFin(fichier);
        const double secondes = id ? mc.clip(id).duree() / mc.ips() : 0;
        verifier(sortie.contains(QLatin1String("fini")) && secondes > 1.75 && secondes < 2.6,
                 qPrintable(QStringLiteral("capture : 2 s d'écran enregistrées (%1 s, %2)").arg(secondes).arg(sortie.simplified())));
        verifier(id && mc.tailleImage() == QSize(320, 240), "capture : à la taille de la zone");
        QFile::remove(fichier);
    }
    {   // aperçu calculé : morceaux chargés calculés en tâche de fond, relus à la lecture
        QDir(dossiers::travail(QStringLiteral("apercu"))).removeRecursively();
        Moteur ma;
        const int id = ma.ajouterALaFin(video);
        const int lm = ma.longueurMorceau();
        verifier(ma.nombreMorceaux() >= 2 && !ma.morceauCharge(0), "aperçu : clip simple, rien à calculer");
        Effets e;
        e.luminosite = 20;
        ma.reglerEffets(id, e);
        const QByteArray e1 = ma.empreinteMorceau(0);
        verifier(ma.morceauCharge(0) && !e1.isEmpty(), "aperçu : clip avec effet = passage chargé");
        CacheApercu cache(&ma);
        cache.demarrer();
        QElapsedTimer ch;
        ch.start();
        while (cache.restants() > 0 && ch.elapsed() < 180000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        const QVector<bool> prets = ma.morceauxPrets();
        std::printf("        aperçu : %d morceaux de %d images calculés en %lld ms\n", int(prets.count(true)), lm, ch.elapsed());
        verifier(cache.restants() == 0 && prets.value(0) && prets.count(true) == ma.nombreMorceaux(),
                 "aperçu : tous les morceaux chargés sont calculés");
        Mlt::Profile profil;
        Mlt::Producer f(profil, ma.fichierMorceau(0).toUtf8().constData());
        verifier(f.is_valid() && std::abs(f.get_length() - lm) <= 1,
                 qPrintable(QStringLiteral("aperçu : morceau de la bonne longueur (%1 / %2)").arg(f.is_valid() ? f.get_length() : -1).arg(lm)));
        {   // lecture sur les morceaux calculés
            int images = 0;
            QImage derniere;
            auto lien = QObject::connect(&ma, &Moteur::imagePrete, [&](const QImage &im, int) { ++images; derniere = im; });
            ma.allerA(0);
            ma.lire();
            for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < 2000;)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            ma.pause();
            QObject::disconnect(lien);
            verifier(images > 20 && ma.position() > 20 && !derniere.isNull() && lumiere(derniere) > 10,
                     qPrintable(QStringLiteral("aperçu : la lecture passe par les morceaux calculés (%1 images, position %2)").arg(images).arg(ma.position())));
        }
        {   // qualité de la lecture : jamais plus petit que le choix
            const QSize plein = ma.tailleImage();
            ma.reglerQualiteApercu(1);
            verifier(ma.tailleApercuCalcule() == plein && !ma.morceauxPrets().value(0) && ma.empreinteMorceau(0) != e1,
                     "qualité Pleine : aperçu calculé à la taille du montage");
            ma.reglerQualiteApercu(2);
            verifier(ma.tailleApercuCalcule() == QSize(plein.width() / 4 * 2, plein.height() / 4 * 2), "qualité 1/2 : moitié");
            ma.reglerQualiteApercu(0);
            verifier(ma.empreinteMorceau(0) == e1 && ma.morceauxPrets().value(0), "qualité Automatique : morceau d'avant retrouvé");
            Moteur m4;
            m4.reglerMontage({3840, 2160}, 25, 1, false);
            bool juste = m4.copiesPourApercu() && m4.tailleApercuCalcule() == QSize(960, 540);
            for (const auto &[q, copies] : {std::pair{1, false}, {2, false}, {4, true}, {8, true}}) {
                m4.reglerQualiteApercu(q);
                juste = juste && m4.copiesPourApercu() == copies && m4.tailleApercuCalcule() == QSize(3840 / q / 2 * 2, 2160 / q / 2 * 2);
            }
            verifier(juste, "qualité en 4K : copies allégées seulement en Automatique et à partir de 1/4");
        }
        e.luminosite = 30;
        ma.reglerEffets(id, e);
        verifier(ma.empreinteMorceau(0) != e1 && !ma.morceauxPrets().value(0), "aperçu : un effet changé = à recalculer");
        ma.annuler();
        verifier(ma.morceauxPrets().value(0), "aperçu : annuler retrouve le morceau déjà calculé");
        cache.arreter();
        cache.effacer();
        verifier(!ma.morceauxPrets().contains(true), "aperçu : effacé");
    }
    {   // multicaméra : deux prises du même son (des bips au hasard), la 2e commence 3 s plus tard
        const QString mlt = QDir::temp().filePath(QStringLiteral("pixane-essai-multicam.mlt"));
        QString bips;
        std::srand(7);
        for (int t = 0; t < 500;) { // 20 s à 25 i/s
            const int son = 2 + std::rand() % 6, silence = 3 + std::rand() % 15;
            bips += QStringLiteral("<entry producer=\"a\" in=\"0\" out=\"%1\"/><blank length=\"%2\"/>").arg(son - 1).arg(silence);
            t += son + silence;
        }
        QFile f(mlt);
        f.open(QIODevice::WriteOnly);
        f.write(QStringLiteral("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<mlt><profile width=\"640\" height=\"360\" "
                               "frame_rate_num=\"25\" frame_rate_den=\"1\" sample_aspect_num=\"1\" sample_aspect_den=\"1\" "
                               "display_aspect_num=\"16\" display_aspect_den=\"9\" progressive=\"1\" colorspace=\"709\"/>"
                               "<producer id=\"v\" in=\"0\" out=\"499\"><property name=\"mlt_service\">noise</property></producer>"
                               "<producer id=\"a\" in=\"0\" out=\"499\"><property name=\"mlt_service\">tone</property>"
                               "<property name=\"frequency\">880</property><property name=\"level\">-6</property></producer>"
                               "<playlist id=\"pv\"><entry producer=\"v\" in=\"0\" out=\"499\"/></playlist>"
                               "<playlist id=\"pa\">%1</playlist>"
                               "<tractor id=\"t\" in=\"0\" out=\"499\"><track producer=\"pv\" hide=\"audio\"/><track producer=\"pa\" hide=\"video\"/>"
                               "<transition mlt_service=\"mix\" a_track=\"0\" b_track=\"1\"><property name=\"always_active\">1</property>"
                               "<property name=\"sum\">1</property></transition></tractor></mlt>\n").arg(bips).toUtf8());
        f.close();
        const QString camA = QDir::temp().filePath(QStringLiteral("pixane-essai-cam-a.mp4"));
        const QString camB = QDir::temp().filePath(QStringLiteral("pixane-essai-cam-b.mp4"));
        for (const QString &c : {camA, camB})
            QFile::remove(c);
        const QString exe = QCoreApplication::applicationDirPath() + QStringLiteral("/pixane-export.exe");
        const QStringList reglages = {QStringLiteral("f=mp4"), QStringLiteral("vcodec=libopenh264"), QStringLiteral("acodec=aac")};
        QProcess::execute(exe, QStringList{mlt, camA} + reglages);
        QProcess::execute(exe, QStringList{mlt, camB, QStringLiteral("morceau_debut=75"), QStringLiteral("morceau_fin=449")} + reglages);
        verifier(QFileInfo(camA).size() > 1000 && QFileInfo(camB).size() > 1000, "multicaméra : deux prises fabriquées");
        QByteArray pa, pb;
        for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); (pa.isEmpty() || pb.isEmpty()) && t.elapsed() < 60000;) {
            pa = Ondes::instance().pics(camA);
            pb = Ondes::instance().pics(camB);
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        }
        const multicam::Calage c = multicam::caler(pa, pb);
        verifier(std::abs(c.decalage - 300) <= 2 && c.sur(),
                 qPrintable(QStringLiteral("multicaméra : calage par le son (%1 / 300 centièmes, confiance %2)").arg(c.decalage).arg(c.confiance, 0, 'f', 1)));
        const multicam::Calage inverse = multicam::caler(pb, pa);
        verifier(std::abs(inverse.decalage + 300) <= 2, "multicaméra : calage dans l'autre sens");
        Moteur mm;
        const int res = mm.poserMulticam({camA, camB}, {0, c.decalage}, 0, 0);
        verifier(res && mm.nombreAngles() == 2 && mm.pisteAngle(-1) == res, "multicaméra : deux caméras et la piste du résultat");
        const int a1 = mm.clipAngle(1, 100), a2 = mm.clipAngle(2, 100);
        verifier(a1 && a2 && mm.clip(a2).debut - mm.clip(a1).debut == 75, "multicaméra : la 2e prise posée 3 s plus loin");
        bool sonCoupe = false, sonGarde = false;
        for (const PisteInfo &p : mm.pistes())
            for (const ClipPose &x : mm.clips())
                if (!p.video && x.piste == p.id && x.estSon) {
                    if (x.chemin == camB)
                        sonCoupe = p.muette;
                    else
                        sonGarde = !p.muette;
                }
        verifier(sonCoupe && sonGarde, "multicaméra : seul le son de la caméra choisie s'entend");
        verifier(mm.angleA(100) == 1 && mm.piste(mm.pisteAngle(1)).masquee, "multicaméra : le résultat commence par la caméra 1");
        verifier(mm.basculerAngle(2, 150) && mm.angleA(149) == 1 && mm.angleA(150) == 2 && mm.angleA(400) == 2,
                 "multicaméra : passer à la caméra 2");
        verifier(mm.basculerAngle(1, 300) && mm.angleA(299) == 2 && mm.angleA(300) == 1, "multicaméra : revenir à la caméra 1");
        verifier(mm.basculerAngle(1, 200) && mm.angleA(199) == 2 && mm.angleA(250) == 1 && mm.angleA(150) == 2,
                 "multicaméra : changer un passage du milieu");
        verifier(!mm.basculerAngle(2, 10), "multicaméra : pas de caméra 2 avant son début");
        mm.annuler();
        verifier(mm.angleA(250) == 2, "multicaméra : annuler un changement d'angle");
        {   // images des caméras (panneau)
            const QImage im = mm.imageDuClip(mm.clipAngle(2, 120), 120, QSize(160, 90));
            verifier(!im.isNull() && im.width() == 160, "multicaméra : image d'une caméra pour le panneau");
        }
        const QJsonObject j = mm.versJson(QString());
        Moteur mj;
        mj.depuisJson(j, QString());
        verifier(mj.nombreAngles() == 2 && mj.angleA(150) == 2, "multicaméra : gardée dans le projet");
    }
    {   // animation Lottie : un carré rouge qui va de gauche à droite en 2 s (50 images à 25 i/s), fond transparent
        const QString json = QDir::temp().filePath(QStringLiteral("pixane-essai-animé.json"));
        QFile f(json);
        f.open(QIODevice::WriteOnly);
        f.write(R"({"v":"5.7.0","fr":25,"ip":0,"op":50,"w":200,"h":200,"nm":"essai","ddd":0,"assets":[],"layers":[{"ddd":0,"ind":1,"ty":4,"nm":"carre","sr":1,"ks":{"o":{"a":0,"k":100},"r":{"a":0,"k":0},"p":{"a":1,"k":[{"t":0,"s":[40,100,0],"i":{"x":[0.5],"y":[0.5]},"o":{"x":[0.5],"y":[0.5]}},{"t":49,"s":[160,100,0]}]},"a":{"a":0,"k":[0,0,0]},"s":{"a":0,"k":[100,100,100]}},"ao":0,"shapes":[{"ty":"gr","it":[{"ty":"rc","d":1,"s":{"a":0,"k":[50,50]},"p":{"a":0,"k":[0,0]},"r":{"a":0,"k":0}},{"ty":"fl","c":{"a":0,"k":[1,0,0,1]},"o":{"a":0,"k":100}},{"ty":"tr","p":{"a":0,"k":[0,0]},"a":{"a":0,"k":[0,0]},"s":{"a":0,"k":[100,100]},"r":{"a":0,"k":0},"o":{"a":0,"k":100}}]}],"ip":0,"op":50,"st":0,"bm":0}]})");
        f.close();
        Moteur ml;
        ml.ajouterALaFin(video);
        const int v2 = ml.ajouterPiste(true);
        const int id = ml.poser(json, 0, v2);
        verifier(id && ml.clip(id).duree() == 50, qPrintable(QStringLiteral("Lottie : posée, une boucle de 2 s (%1 images)").arg(id ? ml.clip(id).duree() : -1)));
        const QImage debut = rendre(ml, 0), fin = rendre(ml, 49);
        const double x0 = milieuRouge(debut, QRectF(0, 0, 1, 1)), x1 = milieuRouge(fin, QRectF(0, 0, 1, 1));
        verifier(x0 > 0 && x0 < 0.45 && x1 > 0.55, qPrintable(QStringLiteral("Lottie : le carré se déplace (%1 -> %2)").arg(x0, 0, 'f', 2).arg(x1, 0, 'f', 2)));
        // autour du carré, la vidéo du dessous se voit (bande bleue en haut de la vidéo d'essai)
        int bleus = 0, n = 0;
        for (int x = 0; x < debut.width(); x += 8) {
            const QColor c = debut.pixelColor(x, debut.height() / 10);
            bleus += c.blue() > 150 && c.red() < 100;
            ++n;
        }
        verifier(n && bleus > n * 0.8, "Lottie : fond transparent");
        verifier(ml.rogner(id, false, 125) && ml.clip(id).fin() == 125, "Lottie : clip rallongé (l'animation se répète)");
        const double xr = milieuRouge(rendre(ml, 75), QRectF(0, 0, 1, 1));
        verifier(xr > 0.4 && xr < 0.6, qPrintable(QStringLiteral("Lottie : 2e passage de l'animation (%1)").arg(xr, 0, 'f', 2)));
        const InfosMedia im = ml.analyser(json);
        verifier(im.valide && im.largeur == 200, "Lottie : reconnue à l'import (MÉDIAS)");
        QFile::remove(json);
    }
    {   // fichiers ouverts : protégés dans le montage, lâchés une fois retirés, rouverts par Ctrl+Z
        const QString copie = QDir::temp().filePath(QStringLiteral("pixane-essai-ouvert.mp4")), autre = copie + QStringLiteral(".x");
        QFile::remove(copie);
        QFile::remove(autre);
        QFile::copy(video, copie);
        auto attendre = [](int ms) {
            for (QElapsedTimer t = [] { QElapsedTimer x; x.start(); return x; }(); t.elapsed() < ms;)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        };
        auto libre = [&] { return QFile::rename(copie, autre) && QFile::rename(autre, copie); };
        Moteur mo;
        QStringList absents;
        QObject::connect(&mo, &Moteur::fichiersAbsents, [&](const QStringList &l) { absents = l; });
        mo.ajouterALaFin(video); // un autre clip reste
        const int id = mo.ajouterALaFin(copie);
        const int debut = mo.clip(id).debut;
        mo.couperA(debut + 20, id);
        mo.allerA(debut + 5);
        mo.lire();
        attendre(700);
        mo.pause();
        attendre(700);
        verifier(!libre() && QFile::exists(copie), "fichier du montage : protégé");
        mo.copier(id); // presse-papiers
        auto vider = [&] {
            for (bool encore = true; encore;) {
                encore = false;
                for (const ClipPose &c : mo.clips())
                    if (c.chemin == copie) {
                        mo.supprimer(c.id, false);
                        encore = true;
                        break;
                    }
            }
            attendre(900);
        };
        vider();
        verifier(libre(), "clip supprimé : son fichier peut être effacé");
        mo.allerA(10);
        attendre(300);
        verifier(mo.annuler() && mo.fichiersDuMontage().contains(copie) && absents.isEmpty(), "Ctrl+Z : le clip revient, fichier rouvert");
        mo.allerA(debut + 25);
        attendre(400);
        verifier(lumiere(rendre(mo, debut + 25)) > 10 && !libre(), "Ctrl+Z : son image est là, fichier de nouveau protégé");
        vider();
        verifier(!mo.coller(mo.duree()).isEmpty() && !libre(), "coller un clip supprimé : fichier rouvert");
        vider();
        verifier(QFile::remove(copie), "fichier effacé du disque");
        const int reste = int(mo.clips().size());
        verifier(mo.coller(mo.duree()).isEmpty() && int(mo.clips().size()) == reste, "coller un fichier effacé : rien, sans plantage");
        absents.clear();
        mo.annuler();
        verifier(absents == QStringList{copie} && !mo.fichiersDuMontage().contains(copie) && !mo.clips().isEmpty(),
                 "Ctrl+Z après l'effacement : clip enlevé et signalé, sans plantage");
        while (mo.annuler()) { }
        while (mo.retablir()) { }
        QFile::copy(video, copie);
        mo.ajouterALaFin(copie);
        attendre(300);
        mo.vider();
        verifier(libre(), "projet fermé : fichier lâché tout de suite");
        QFile::remove(copie);
    }
    {   // modes de fusion : une image noire (puis blanche) sur la vidéo d'essai (bande bleue en haut)
        auto bleu = [](const QImage &i) {
            if (i.isNull())
                return QColor();
            return i.pixelColor(i.width() / 2, i.height() / 10);
        };
        const QString noir = QDir::temp().filePath(QStringLiteral("pixane-essai-noir.png"));
        const QString blanc = QDir::temp().filePath(QStringLiteral("pixane-essai-blanc.png"));
        {
            QImage n(320, 180, QImage::Format_RGB32);
            n.fill(Qt::black);
            n.save(noir);
            n.fill(Qt::white);
            n.save(blanc);
        }
        Moteur mf;
        mf.ajouterALaFin(video);
        const int v2 = mf.ajouterPiste(true);
        const int id = mf.poser(noir, 0, v2);
        const QColor normal = bleu(rendre(mf, 20));
        verifier(normal.blue() < 30, qPrintable(QStringLiteral("fusion normale : l'image noire cache la vidéo (%1)").arg(normal.blue())));
        Effets e;
        e.fusion = 1;
        mf.reglerEffets(id, e);
        const QColor ecran = bleu(rendre(mf, 20));
        verifier(ecran.blue() > 150, qPrintable(QStringLiteral("fusion « Écran » : le noir disparaît (%1)").arg(ecran.blue())));
        e.fusion = 3;
        mf.reglerEffets(id, e);
        verifier(bleu(rendre(mf, 20)).blue() < 30, "fusion « Produit » : le noir assombrit tout");
        const int id2 = mf.poser(blanc, 0, v2);
        mf.reglerEffets(id2, e);
        verifier(bleu(rendre(mf, 20)).blue() > 150, "fusion « Produit » : le blanc disparaît");
        e.fusion = 2;
        e.opacite = 50;
        mf.reglerEffets(id2, e);
        const QColor moitie = bleu(rendre(mf, 20));
        verifier(moitie.red() > 100 && moitie.red() < 160 && moitie.blue() > 200, qPrintable(QStringLiteral("fusion « Addition » à 50 % (%1 %2 %3)").arg(moitie.red()).arg(moitie.green()).arg(moitie.blue())));
        Moteur mj;
        mj.depuisJson(mf.versJson(QString()), QString());
        verifier(mj.clip(id2).effets.fusion == 2, "fusion gardée dans le projet");
        QFile::remove(noir);
        QFile::remove(blanc);
    }
    {   // particules (à l'essai) : les 8 sortes se dessinent, toujours pareil au même instant, et bougent
        const int l = 480, h = 270;
        bool toutes = true, pareilles = true, bougent = true;
        QString detail;
        for (int type = 0; type < particules::NombreTypes; ++type) {
            particules::Reglages r;
            r.type = type;
            auto image = [&](double t) {
                std::vector<uint8_t> px(size_t(l) * h * 4, 0);
                particules::dessiner(px.data(), l, h, t, r);
                return px;
            };
            const auto a = image(3.0), b = image(3.0), c = image(3.4);
            int visibles = 0;
            for (size_t i = 3; i < a.size(); i += 4)
                visibles += a[i] > 20;
            detail += QStringLiteral("%1:%2 ").arg(QString::fromLatin1(particules::cle(type))).arg(visibles);
            toutes &= visibles > 30;
            pareilles &= a == b;
            bougent &= a != c;
        }
        verifier(toutes, qPrintable(QStringLiteral("particules : les 8 sortes se dessinent (%1)").arg(detail.trimmed())));
        verifier(pareilles, "particules : la même image au même instant (aperçu = exportation)");
        verifier(bougent, "particules : elles bougent");
        // dans le montage : sur une image noire
        const QString noir = QDir::temp().filePath(QStringLiteral("pixane-essai-noir2.png"));
        {
            QImage n(320, 180, QImage::Format_RGB32);
            n.fill(Qt::black);
            n.save(noir);
        }
        Moteur mp;
        mp.ajouterALaFin(video);
        mp.poser(noir, 0, mp.pisteVideo(0));
        const double sans = lumiere(rendre(mp, 30));
        Titre t = titres::parDefaut(QStringLiteral("particules"));
        const int id = mp.ajouterParticules(t, 0, 100);
        const double avec = lumiere(rendre(mp, 30));
        verifier(id && avec > sans + 0.2, qPrintable(QStringLiteral("particules : neige posée sur le montage (%1 -> %2)").arg(sans).arg(avec)));
        verifier(mp.piste(mp.clip(id).piste).nom == QStringLiteral("V2") || mp.clip(id).piste != mp.pisteVideo(0),
                 "particules : sur leur propre piste");
        t = mp.clip(id).titre;
        t.style = QStringLiteral("etincelles");
        t.quantite = 80;
        verifier(mp.modifierTitre(id, t) && mp.clip(id).nom.contains(QStringLiteral("Étincelles")), "particules : changer de sorte");
        Moteur mj;
        mj.depuisJson(mp.versJson(QString()), QString());
        verifier(mj.clip(id).titre.estParticules() && mj.clip(id).titre.style == QStringLiteral("etincelles")
                     && mj.clip(id).titre.quantite == 80,
                 "particules : gardées dans le projet");
        QFile::remove(noir);
    }
    {   // arrivées, sorties et effets des titres : chaque choix donne une animation différente
        auto differentes = [](const Titre &base, const char *genre, const QVector<titres::Modele> &choix, bool simple) {
            QVector<QImage> images;
            int pareilles = 0;
            QString noms;
            for (const titres::Modele &o : choix) {
                if (o.cle.isEmpty())
                    continue;
                Titre t = base;
                if (simple)
                    t.entree = t.sortie = o.cle;
                else
                    modeles::reglerTexte(t, QString::fromLatin1(genre), o.cle);
                const int n = std::max(10, titres::dureeConseillee(t, QSize(1920, 1080), 25));
                const bool effets = QByteArray(genre) == "effet_texte"; // ils peuvent commencer après l'arrivée : toute la durée
                // au début (arrivée) ; pour les effets, au milieu
                // toute la première moitié (une image sur trois) : l'arrivée peut commencer après un temps
                QImage im(480 * 13, 270, QImage::Format_ARGB32_Premultiplied);
                im.fill(Qt::transparent);
                {
                    QPainter pe(&im);
                    for (int j = 0; j < 13; ++j)
                        pe.drawImage(480 * j, 0, titres::apercu(t, QSize(480, 270), 25, n, std::min(n - 1, j * std::max(1, n / (effets ? 13 : 26)))));
                }
                for (const QImage &x : std::as_const(images))
                    if (x == im) {
                        ++pareilles;
                        noms += o.cle + QLatin1Char(' ');
                        break;
                    }
                images << im;
            }
            return QStringLiteral("%1 sur %2 en double (%3)").arg(pareilles).arg(images.size()).arg(noms.trimmed());
        };
        Titre simple = titres::parDefaut(QStringLiteral("centre"));
        simple.texte = QStringLiteral("Bonjour Pixane");
        const QString r1 = differentes(simple, "animation", titres::animations(), true);
        std::printf("        titre simple, arrivées : %s\n", qPrintable(r1));
        verifier(r1.startsWith(QLatin1String("0 ")), qPrintable(QStringLiteral("titres : arrivées différentes (%1)").arg(r1)));
        const QVector<modeles::Entree> tous = modeles::tous();
        int verifies = 0;
        {   // dans le montage : un modèle avec deux arrivées du texte différentes
            for (const modeles::Entree &e : modeles::tous()) {
                if (e.amoi || e.nom != QStringLiteral("Nom et fonction"))
                    continue;
                QVector<QImage> vues;
                for (const char *arrivee : {"tombe", "machine", "eparpille"}) {
                    Moteur mt;
                    mt.ajouterALaFin(video);
                    Titre t = e.titre;
                    modeles::reglerTexte(t, QStringLiteral("arrivee_texte"), QString::fromLatin1(arrivee));
                    mt.ajouterTitre(t, 0);
                    QImage bande(64 * 8, 36, QImage::Format_RGB32);
                    QPainter pe(&bande);
                    for (int j = 0; j < 8; ++j)
                        pe.drawImage(64 * j, 0, rendre(mt, 3 + j * 4).scaled(64, 36));
                    pe.end();
                    vues << bande;
                }
                verifier(vues.size() == 3 && vues[0] != vues[1] && vues[1] != vues[2],
                         qPrintable(QStringLiteral("titres : dans le montage, arrivées différentes (%1 %2)").arg(ecart(vues.value(0), vues.value(1))).arg(ecart(vues.value(1), vues.value(2)))));
            }
        }
        for (const modeles::Entree &e : tous) {
            if (e.amoi || verifies >= 3 || !e.titre.styleClip.isEmpty()) // (vinyle, onde, pixels : leurs propres arrivées)
                continue;
            ++verifies;
            Titre deuxMots = e.titre; // « deux couleurs » : une couleur par mot
            modeles::reglerTexte(deuxMots, QStringLiteral("pseudo"), QStringLiteral("Mon pseudo"));
            for (const char *genre : {"arrivee_texte", "effet_texte"}) {
                const QString r = differentes(deuxMots, genre, QByteArray(genre) == "arrivee_texte" ? titres::arriveesTexte() : titres::effetsTexte(), false);
                std::printf("        modèle %s, %s : %s\n", qPrintable(e.nom), genre, qPrintable(r));
                verifier(r.startsWith(QLatin1String("0 ")), qPrintable(QStringLiteral("titres : %1 différentes pour « %2 » (%3)").arg(QString::fromLatin1(genre), e.nom, r)));
            }
        }
    }
    {   // titre placé et agrandi à la souris (effets du clip : x, y, zoom), recadré
        const QString noir = QDir::temp().filePath(QStringLiteral("pixane-essai-noir3.png"));
        {
            QImage n(320, 180, QImage::Format_RGB32);
            n.fill(Qt::black);
            n.save(noir);
        }
        Moteur mt;
        mt.ajouterALaFin(video);
        mt.poser(noir, 0, mt.pisteVideo(0));
        Titre t = titres::parDefaut(QStringLiteral("centre"));
        t.texte = QStringLiteral("PIXANE");
        t.entree = t.sortie = QStringLiteral("aucune");
        const int id = mt.ajouterTitre(t, 0);
        // centre horizontal de ce qui est clair
        auto centreX = [](const QImage &im) {
            double somme = 0, n = 0;
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x)
                    if (qGray(im.pixel(x, y)) > 128) {
                        somme += x;
                        ++n;
                    }
            return n > 0 ? somme / n / im.width() : -1.0;
        };
        auto clairs = [](const QImage &im) {
            int n = 0;
            for (int y = 0; y < im.height(); ++y)
                for (int x = 0; x < im.width(); ++x)
                    n += qGray(im.pixel(x, y)) > 128;
            return n;
        };
        const QImage a = rendre(mt, 10);
        Effets e = mt.clip(id).effets;
        e.x = 25;
        const bool regle = mt.reglerEffets(id, e);
        const QImage b = rendre(mt, 10);
        verifier(regle && centreX(a) > 0.4 && centreX(a) < 0.6 && centreX(b) > centreX(a) + 0.18,
                 qPrintable(QStringLiteral("titre déplacé à la souris (centre %1 -> %2)").arg(centreX(a)).arg(centreX(b))));
        e.x = 0;
        e.zoom = 200;
        mt.reglerEffets(id, e);
        const int grand = clairs(rendre(mt, 10));
        verifier(grand > clairs(a) * 2.5, qPrintable(QStringLiteral("titre agrandi à la souris (%1 -> %2 points)").arg(clairs(a)).arg(grand)));
        e.zoom = 100;
        e.droite = 50;
        mt.reglerEffets(id, e);
        const QImage c = rendre(mt, 10);
        verifier(clairs(c) < clairs(a) * 0.7 && centreX(c) < 0.5, "titre recadré (moitié droite retirée)");
        Moteur mj;
        mj.depuisJson(mt.versJson(QString()), QString());
        verifier(mj.clip(id).effets.droite == 50, "titre : place et recadrage gardés dans le projet");
        QFile::remove(noir);
    }
    {   // menu du clic droit : clip désactivé, couleur, nom, canaux
        Moteur mc;
        mc.ajouterALaFin(video);
        const ClipPose v = mc.clipsV1().first();
        int son = 0;
        for (int l : mc.lies(v.id))
            if (mc.clip(l).estSon)
                son = l;
        const double avant = lumiere(rendre(mc, 20));
        verifier(mc.reglerActif(v.id, false) && !mc.clip(v.id).actif && (!son || !mc.clip(son).actif), "clip désactivé (avec son son)");
        const double apres = lumiere(rendre(mc, 20));
        verifier(avant > 5 && apres < 1, qPrintable(QStringLiteral("clip désactivé : plus d'image (%1 -> %2)").arg(avant).arg(apres)));
        mc.reglerActif(v.id, true);
        verifier(lumiere(rendre(mc, 20)) > 5, "clip réactivé : l'image revient");
        verifier(mc.reglerCouleur(v.id, 3) && mc.clip(v.id).couleur == 3, "couleur du clip");
        verifier(mc.renommer(v.id, QStringLiteral("Plan large")) && mc.clip(v.id).nom == QStringLiteral("Plan large"), "renommer le clip");
        verifier(!son || (mc.reglerCanaux(son, 3) && mc.clip(son).canaux == 3), "canaux : mono");
        rendre(mc, 20); // le filtre mono ne casse pas la lecture
        mc.reglerActif(v.id, false);
        Moteur mj;
        mj.depuisJson(mc.versJson(QString()), QString());
        verifier(!mj.clip(v.id).actif && mj.clip(v.id).couleur == 3 && mj.clip(v.id).nom == QStringLiteral("Plan large")
                     && (!son || mj.clip(son).canaux == 3),
                 "menu du clic droit : tout est gardé dans le projet");
        verifier(mc.annuler() && mc.clip(v.id).actif, "désactiver : annulable");
    }
    {   // outils de la ligne de temps et pistes verrouillées
        Moteur mo;
        mo.ajouterALaFin(video);
        mo.ajouterALaFin(video);
        auto v1 = [&] { return mo.clipsV1(); };
        auto sonDe = [&](int id) {
            for (int l : mo.lies(id))
                if (mo.clip(l).estSon)
                    return mo.clip(l);
            return ClipPose{};
        };
        const int a = v1()[0].id, b = v1()[1].id;
        const int pv = v1()[0].piste;
        verifier(mo.verrouillerPiste(pv, true) && mo.pisteVerrouillee(pv) && mo.clipVerrouille(a), "piste verrouillée");
        const int debutB = mo.clip(b).debut;
        verifier(!mo.deplacer(b, debutB + 50) && !mo.rogner(a, false, mo.clip(a).fin() - 10) && !mo.couperA(20, a)
                     && !mo.reglerEffets(a, Effets{}) && mo.clipsDepuis(0).isEmpty() && mo.clip(b).debut == debutB,
                 "piste verrouillée : rien ne change (déplacer, rogner, couper, effets, tout ce qui suit)");
        {
            Moteur mj;
            mj.depuisJson(mo.versJson(QString()), QString());
            verifier(mj.pisteVerrouillee(pv), "verrou gardé dans le projet");
        }
        verifier(mo.verrouillerPiste(pv, false) && !mo.clipVerrouille(a), "piste déverrouillée");
        // rogner en décalant la suite : pas de trou, la suite suit (image et son)
        auto montrer = [&](const char *q) {
            std::printf("   %s : ", q);
            for (const ClipPose &x : mo.clips())
                std::printf("[%d p%d %d-%d e%d s%d] ", x.id, x.piste, x.debut, x.fin(), x.entree, x.sortie);
            std::printf("\n");
        };
        const int dureeA = mo.clip(a).duree();
        verifier(mo.rognerDecaler(a, false, mo.clip(a).fin() - 10) && mo.clip(a).duree() == dureeA - 10
                     && mo.clip(b).debut == mo.clip(a).fin() && sonDe(b).debut == mo.clip(b).debut,
                 qPrintable(QStringLiteral("rogner la fin en décalant la suite : %1 / %2").arg(mo.clip(a).fin()).arg(mo.clip(b).debut)));
        verifier(mo.rognerDecaler(a, true, 5) && mo.clip(a).debut == 0 && mo.clip(a).entree == 5
                     && mo.clip(b).debut == mo.clip(a).fin(),
                 "rogner le début en décalant la suite : le clip garde sa place");
        {   // le second clip : raccourcir son début de 5, puis le rallonger de 3 (il garde sa place)
            const int db = mo.clip(b).debut, fb = mo.clip(b).fin();
            verifier(mo.rognerDecaler(b, true, db + 5) && mo.clip(b).debut == db && mo.clip(b).entree == 5 && mo.clip(b).fin() == fb - 5,
                     "raccourcir le début du clip suivant en décalant");
            verifier(mo.rognerDecaler(b, true, db - 3) && mo.clip(b).debut == db && mo.clip(b).entree == 2 && mo.clip(b).fin() == fb - 2
                         && mo.clip(a).fin() == db,
                     "rallonger le début en décalant la suite");
        }
        // glisser le contenu
        mo.rogner(b, false, mo.clip(b).fin() - 20);
        const int debut = mo.clip(b).debut, duree = mo.clip(b).duree();
        verifier(mo.glisserContenu(b, 10) && mo.clip(b).entree == 12 && mo.clip(b).debut == debut && mo.clip(b).duree() == duree
                     && sonDe(b).entree == 12,
                 "glisser le contenu : autre passage, même place, même durée (son compris)");
        verifier(mo.glissementAutorise(b, 1000) == 10, "glisser le contenu : pas au-delà du fichier");
        // déplacer la coupe
        const int coupe = mo.clip(a).fin(), finB = mo.clip(b).fin();
        verifier(mo.deplacerCoupe(a, b, coupe - 8) && mo.clip(a).fin() == coupe - 8 && mo.clip(b).debut == coupe - 8
                     && mo.clip(b).fin() == finB && mo.clip(b).entree == 4,
                 "déplacer une coupe vers la gauche");
        verifier(mo.deplacerCoupe(a, b, coupe + 4) && mo.clip(a).fin() == coupe + 4 && mo.clip(b).debut == coupe + 4
                     && mo.clip(b).fin() == finB,
                 "déplacer une coupe vers la droite");
        // tout ce qui suit
        const QVector<int> suite = mo.clipsDepuis(mo.clip(b).debut);
        verifier(suite.contains(b) && suite.contains(sonDe(b).id) && !suite.contains(a), "tout ce qui suit : le bon choix");
        const int avant = mo.clip(b).debut;
        verifier(mo.decaler(suite, 25) && mo.clip(b).debut == avant + 25 && sonDe(b).debut == avant + 25, "tout ce qui suit : décalé");
        verifier(mo.decalageAutorise(suite, -1000) == -25, "tout ce qui suit : pas sur le clip d'avant");
        verifier(mo.annuler() && mo.clip(b).debut == avant, "outils : annulables");
    }
    {   // mises à jour signées : vérification par Windows (clé jetable faite pour l'essai)
        const QByteArray cle = "-----BEGIN PUBLIC KEY-----\n"
                               "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEGoRbWqaxvLfCFpBavfN1tdpkLHLQ\n"
                               "0EWgeVQRV1Rsa0rOXsIsGCdATZOZSuYjB9ufnmTcEaPuKWZvAlO8s15uHQ==\n"
                               "-----END PUBLIC KEY-----\n";
        const QByteArray sig = "xknda1b7RXZj3IZo//QRCU9xveTQnxzYBcSwZojVzrciRSQUfObVgRsfc5GeQTSFqP3//IZqSGdGC5IYpw5IBQ==";
        const QByteArray donnees = "{\"produit\": \"Pixane Video\", \"version\": \"9.9.9\"}\n";
        verifier(signature::verifier(donnees, sig, cle), "signature juste : acceptée");
        QByteArray change = donnees;
        change[30] = '8';
        verifier(!signature::verifier(change, sig, cle), "manifeste modifié : refusé");
        QByteArray autre = sig;
        autre[5] = autre[5] == 'A' ? 'B' : 'A';
        verifier(!signature::verifier(donnees, autre, cle), "signature modifiée : refusée");
        verifier(!signature::verifier(donnees, sig, "pas une clé"), "clé illisible : refusée");
        verifier(signature::clePublique().startsWith("-----BEGIN PUBLIC KEY-----"), "clé de la Suite dans le programme");
        const QByteArray m = "{\"produit\": \"Pixane Video\", \"version\": \"1.2.3\", \"fichiers\": [{\"nom\": "
                             "\"Pixane-Video-Setup-1.2.3-64bits.exe\", \"taille\": 1234, \"sha256\": \""
                             + QByteArray(64, 'a') + "\"}]}";
        QString e;
        qint64 t = 0;
        verifier(signature::fichierDuManifeste(m, "Pixane Video", "1.2.3", "Pixane-Video-Setup-1.2.3-64bits.exe", &e, &t)
                     && t == 1234 && e == QString(64, QLatin1Char('a')),
                 "manifeste : empreinte et taille lues");
        verifier(!signature::fichierDuManifeste(m, "Pixane Photo", "1.2.3", "Pixane-Video-Setup-1.2.3-64bits.exe", &e, &t)
                     && !signature::fichierDuManifeste(m, "Pixane Video", "1.2.4", "Pixane-Video-Setup-1.2.3-64bits.exe", &e, &t),
                 "manifeste d'un autre produit ou d'une autre version : refusé");
    }
    // --- modèle de titre Pixane Motion modifié dans le montage : PIXANE_ESSAI_MODELE=<modèle qui publie « Artiste »>
    if (const QString pm = qEnvironmentVariable("PIXANE_ESSAI_MODELE"); !pm.isEmpty() && !projets_motion::dossierMotion().isEmpty()) {
        using namespace projets_motion;
        const Choix c0 = choixNeuf(pm, QStringLiteral("Corona - Baby Baby (1995) 1080p"));
        Choix c1 = c0;
        c1.reglages["Artiste"] = QStringLiteral("Essai");
        c1.duree = 9;
        verifier(c0.reglages["Artiste"].toString() == QStringLiteral("Corona") && c0.reglages["Titre"].toString() == QStringLiteral("Baby Baby")
                     && c0.reglages["Année"].toString() == QStringLiteral("1995"),
                 "titre Motion : artiste, titre et année lus dans le nom de la vidéo");
        const QString f0 = calculer(pm, nullptr, c0), f1 = calculer(pm, nullptr, c1);
        verifier(!f0.isEmpty() && !f1.isEmpty() && f0 != f1, "titre Motion : deux réglages, deux fichiers");
        Moteur mt;
        const int v = mt.pisteVideo(1) ? mt.pisteVideo(1) : mt.ajouterPiste(true);
        const int a = mt.poser(f0, 0, v), b = mt.poser(f0, mt.clip(a).fin() + 1, v);
        const int bDebut = mt.clip(b).debut, bDuree = mt.clip(b).duree();
        verifier(a && b && mt.remplacerFichier(f0, f1, b) >= 1, "titre Motion : modifié");
        verifier(mt.clip(b).chemin == f1 && mt.clip(a).chemin == f0, "titre Motion : seulement le clip choisi");
        verifier(mt.clip(b).debut == bDebut && mt.clip(b).duree() > bDuree, "titre Motion : la nouvelle durée est montrée en entier");
        verifier(mt.remplacerFichier(f0, f1, a) >= 1 && mt.clip(a).debut + mt.clip(a).duree() <= bDebut,
                 "titre Motion : allongé sans recouvrir le clip suivant");
        verifier(mt.annuler() && mt.clip(a).chemin == f0, "titre Motion : modification annulable");
        QJsonObject projet = mt.versJson(QDir::tempPath());
        verifier(!QFile::remove(f1), "titre Motion : fichier du montage protégé");
        mt.vider();
        verifier(QFile::remove(f1) && !QFileInfo::exists(f1), "titre Motion : fichier calculé effacé");
        retrouver(projet, nullptr);
        Moteur mr;
        QStringList manquants;
        verifier(QFileInfo::exists(f1) && mr.depuisJson(projet, QDir::tempPath(), &manquants) && manquants.isEmpty(),
                 "titre Motion : refait à l'ouverture du projet");
        verifier(choixDe(f1).reglages["Artiste"].toString() == QStringLiteral("Essai") && std::abs(choixDe(f1).duree - 9) < 1e-6,
                 "titre Motion : réglages retrouvés");
        // net à toutes les tailles de montage (le modèle d'essai est une composition 1920 × 1080)
        const struct { QSize t; const char *cadrage; double e; } tailles[] = {
            {{1920, 1080}, "", 1}, {{3840, 2160}, "", 2}, {{4096, 2160}, "", 2}, {{4096, 2160}, "remplir", 4096 / 1920.0},
            {{2560, 1440}, "", 2560 / 1920.0}, {{1280, 720}, "", 1}, {{1080, 1920}, "", 1}, {{1080, 1920}, "remplir", 1920 / 1080.0},
            {{1080, 1080}, "", 1}, {{1080, 1350}, "remplir", 1.25}, {{2160, 3840}, "", 2160 / 1920.0}, {{3456, 2160}, "", 1.8},
            {{3840, 1600}, "", 1600 / 1080.0}, {{7680, 4320}, "", 4}, {{3840, 2160}, "origine", 1}, {{0, 0}, "", 1}};
        for (const auto &x : tailles)
            verifier(std::abs(echelle(pm, x.t, QLatin1String(x.cadrage)) - x.e) < 1e-6,
                     qPrintable(QStringLiteral("titre Motion : échelle dans un montage %1 × %2 %3")
                                    .arg(x.t.width()).arg(x.t.height()).arg(QLatin1String(x.cadrage))));
        Choix grand = choixDe(f1);
        grand.echelle = echelle(pm, {3840, 2160});
        const QString f4 = calculer(pm, nullptr, grand);
        verifier(!f4.isEmpty() && f4 != f1 && mt.tailleAffichee(f4).toSize() == QSize(3840, 2160), "titre Motion : calculé en 4K");
        verifier(std::abs(choixDe(f4).echelle - 2) < 1e-6 && rendu(pm, choixDe(f4)) == f4 && std::abs(choixDe(f1).echelle - 1) < 1e-6,
                 "titre Motion : taille gardée avec ses réglages");
        Moteur m4;
        m4.reglerMontage({3840, 2160}, 25, 1, false);
        verifier(m4.poser(f4, 0, m4.pisteVideo(0)) && !m4.tailleDifferente(f4) && m4.tailleDifferente(f1),
                 "titre Motion : à la taille du montage 4K");
        QJsonObject p4 = m4.versJson(QDir::tempPath());
        QFile::remove(f4);
        retrouver(p4, nullptr);
        verifier(QFileInfo::exists(f4), "titre Motion : refait en 4K à l'ouverture du projet");
    }
    essaiFinDouce();
    essaiPhotos(); essaiClipPrincipal(QString::fromLocal8Bit(argv[1])); essaiFusion(QString::fromLocal8Bit(argv[1]));
    Moteur::arreter();
    std::printf("\n%s (%d erreur(s))\n", g_erreurs ? "ÉCHEC" : "TOUT EST JUSTE", g_erreurs);
    std::fflush(stdout);
    // sortie immédiate : le module d'affichage de Qt plante parfois en se fermant après MLT (essai seulement)
    std::_Exit(g_erreurs ? 1 : 0);
}
