#include "ducking.h"

#include "audio_mlt.h"
#include "separation.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace ducking {

QVector<QPoint> zonesVoix(const QVector<ClipPose> &clipsVoix, double ips, const std::atomic_bool &arret,
                          const std::function<void(double)> &avancement)
{
    // 1) niveau (dB) de chaque image de la ligne de temps où un clip de voix joue
    QMap<int, double> niveaux;
    const int num = int(std::lround(ips * 1000)), den = 1000;
    for (int k = 0; k < clipsVoix.size() && !arret; ++k) {
        const ClipPose &c = clipsVoix[k];
        const QString separe = c.separation.isEmpty() ? QString() : Separations::fichier(c.refSon(), c.separation);
        Mlt::Profile profil;
        profil.set_frame_rate(num, den);
        profil.set_width(16);
        profil.set_height(16);
        Mlt::Producer p(profil, "avformat", (separe.isEmpty() ? c.chemin : separe).toUtf8().constData());
        if (separe.isEmpty())
            pistesson::choisir(p, c.pisteSon);
        if (!p.is_valid() || p.get_int("audio_index") < 0)
            continue;
        p.set("video_index", -1);
        std::vector<float> s;
        for (int i = c.entree; i <= c.sortie && !arret; ++i) {
            const int image = int(std::lround(c.imageFichier(i)));
            p.seek(image);
            std::unique_ptr<Mlt::Frame> f(p.get_frame());
            if (!f)
                break;
            int freq = 48000, canaux = 2, n = mlt_audio_calculate_frame_samples(ips, freq, image);
            double e = 0;
            if (sonEnFlottants(*f, freq, canaux, n, s) && n > 0) {
                for (float v : s)
                    e += double(v) * v;
                e /= double(s.size());
            }
            const double db = 10 * std::log10(e + 1e-12) + c.volumeA(i);
            const int t = c.debut + (i - c.entree);
            niveaux[t] = std::max(niveaux.value(t, -120.0), db);
            if (avancement && (i - c.entree) % 50 == 0)
                avancement((k + double(i - c.entree) / std::max(1, c.duree())) / clipsVoix.size());
        }
    }
    QVector<QPoint> zones;
    if (arret || niveaux.isEmpty())
        return zones;
    // 2) seuil : 30 dB sous les passages forts de la voix (95e centile), jamais sous -50 dB
    QVector<double> tri(niveaux.cbegin(), niveaux.cend());
    std::sort(tri.begin(), tri.end());
    const double fort = tri[std::min<qsizetype>(tri.size() - 1, qsizetype(tri.size() * 0.95))];
    const double seuil = std::max(-50.0, fort - 30);
    for (auto it = niveaux.cbegin(); it != niveaux.cend(); ++it) {
        if (it.value() < seuil)
            continue;
        if (!zones.isEmpty() && it.key() <= zones.last().y())
            zones.last().setY(it.key() + 1);
        else
            zones << QPoint(it.key(), it.key() + 1);
    }
    // 3) silences courts comblés, sons très courts ignorés
    const int trou = int(std::lround(0.6 * ips)), court = int(std::lround(0.15 * ips));
    QVector<QPoint> propres;
    for (const QPoint &z : std::as_const(zones)) {
        if (!propres.isEmpty() && z.x() - propres.last().y() < trou)
            propres.last().setY(z.y());
        else
            propres << z;
    }
    propres.erase(std::remove_if(propres.begin(), propres.end(), [court](const QPoint &z) { return z.y() - z.x() < court; }),
                  propres.end());
    return propres;
}

QMap<int, double> pointsBaisses(const ClipPose &musique, const QVector<QPoint> &zones, double reduction, int descente,
                                int remontee)
{
    // baisse (0 à 1) à une image de la ligne de temps : rampes avant et après chaque zone
    auto baisse = [&](double t) {
        double b = 0;
        for (const QPoint &z : zones) {
            if (t >= z.x() && t < z.y())
                return 1.0;
            if (t < z.x() && t >= z.x() - descente)
                b = std::max(b, 1 - (z.x() - t) / std::max(1, descente));
            if (t >= z.y() && t < z.y() + remontee)
                b = std::max(b, 1 - (t - z.y() + 1) / double(std::max(1, remontee)));
        }
        return b;
    };
    // images (du clip) où placer des points : bords des rampes, anciens points, bords du clip
    QVector<int> cles{musique.entree, musique.sortie};
    for (auto it = musique.pointsVolume.cbegin(); it != musique.pointsVolume.cend(); ++it)
        cles << it.key();
    auto versClip = [&](int t) { return musique.entree + (t - musique.debut); };
    for (const QPoint &z : zones)
        for (int t : {z.x() - descente, z.x(), z.y() - 1, z.y() - 1 + remontee})
            cles << versClip(t);
    std::sort(cles.begin(), cles.end());
    cles.erase(std::unique(cles.begin(), cles.end()), cles.end());
    QMap<int, double> points;
    for (int k : std::as_const(cles)) {
        if (k < musique.entree || k > musique.sortie)
            continue;
        const double t = musique.debut + (k - musique.entree);
        points.insert(k, musique.volumeA(k) - reduction * baisse(t));
    }
    // points inutiles (même valeur que leurs voisins, en ligne droite) retirés
    bool retire = true;
    while (retire && points.size() > 2) {
        retire = false;
        for (auto it = std::next(points.begin()); std::next(it) != points.end(); ++it) {
            const auto a = std::prev(it), b = std::next(it);
            const double attendu = a.value() + (b.value() - a.value()) * (it.key() - a.key()) / double(b.key() - a.key());
            if (std::abs(attendu - it.value()) < 0.01) {
                points.erase(it);
                retire = true;
                break;
            }
        }
    }
    bool plat = true;
    for (double v : std::as_const(points))
        plat = plat && std::abs(v - musique.volumeDb) < 0.01;
    return plat && musique.pointsVolume.isEmpty() ? QMap<int, double>() : points;
}

} // namespace ducking
