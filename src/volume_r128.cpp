#include "volume_r128.h"
#include "pistes_son.h"

#include "audio_mlt.h"

#include <QCoreApplication>
#include <QList>

#include <ebur128.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace sonie {

Mesure mesurer(const QString &chemin, int debut, int fin, int ipsNum, int ipsDen, const std::atomic_bool &arret,
               const std::function<void(double)> &avancement)
{
    Mesure m;
    Mlt::Profile profil;
    profil.set_frame_rate(std::max(1, ipsNum), std::max(1, ipsDen));
    profil.set_width(16);
    profil.set_height(16);
    Mlt::Producer p(profil, "avformat", pistesson::fichier(chemin).toUtf8().constData());
    pistesson::choisir(p, pistesson::piste(chemin));
    if (!p.is_valid() || p.get_int("audio_index") < 0)
        return m;
    p.set("video_index", -1); // le son seul
    debut = std::max(0, debut);
    fin = std::min(fin, p.get_length() - 1);
    if (fin < debut)
        return m;

    ebur128_state *etat = nullptr;
    int canauxEtat = 0;
    std::vector<float> s;
    const double ips = double(std::max(1, ipsNum)) / std::max(1, ipsDen);
    for (int i = debut; i <= fin && !arret; ++i) {
        p.seek(i);
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        if (!f)
            break;
        int freq = 48000, canaux = 2;
        int echantillons = mlt_audio_calculate_frame_samples(ips, freq, i);
        if (!sonEnFlottants(*f, freq, canaux, echantillons, s))
            continue;
        if (!etat) {
            canauxEtat = canaux;
            etat = ebur128_init(unsigned(canaux), unsigned(freq), EBUR128_MODE_I | EBUR128_MODE_SAMPLE_PEAK);
            if (!etat)
                return m;
        }
        if (canaux != canauxEtat)
            continue;
        ebur128_add_frames_float(etat, s.data(), size_t(echantillons));
        if (avancement && (i - debut) % 50 == 0)
            avancement(double(i - debut) / std::max(1, fin - debut));
    }
    if (!etat)
        return m;
    double sonie = 0, crete = 0;
    if (!arret && ebur128_loudness_global(etat, &sonie) == EBUR128_SUCCESS && std::isfinite(sonie) && sonie > -70) {
        for (int c = 0; c < canauxEtat; ++c) {
            double pc = 0;
            if (ebur128_sample_peak(etat, unsigned(c), &pc) == EBUR128_SUCCESS)
                crete = std::max(crete, pc);
        }
        m.ok = true;
        m.lufs = sonie;
        m.crete = crete > 0 ? 20 * std::log10(crete) : -100;
    }
    ebur128_destroy(&etat);
    return m;
}

QList<Cible> cibles()
{
    auto tr = [](const char *t) { return QCoreApplication::translate("sonie", t); };
    return {{-14, tr("-14 LUFS : YouTube, Instagram, TikTok, Spotify (conseillé)")},
            {-16, tr("-16 LUFS : podcasts, Apple Music")},
            {-23, tr("-23 LUFS : télévision (norme EBU R128)")}};
}

double gainPour(const Mesure &m, double cible, bool *limite)
{
    double g = cible - m.lufs;
    const double maxi = -1.0 - m.crete; // crête gardée sous -1 dB
    const bool l = g > maxi;
    if (l)
        g = maxi;
    if (limite)
        *limite = l;
    return std::clamp(g, -40.0, 30.0);
}

} // namespace sonie
