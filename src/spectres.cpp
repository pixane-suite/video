#include "spectres.h"

#include "audio_mlt.h"
#include "dossiers.h"
#include "pistes_son.h"
#include "visu_dessin.h"

#include <QFile>
#include <QFileInfo>
#include <QMetaObject>

#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>

namespace {
constexpr double PI = 3.14159265358979323846;

void fft(std::vector<std::complex<float>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * PI / double(len);
        const std::complex<float> wl(float(std::cos(ang)), float(std::sin(ang)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}
} // namespace

Spectres &Spectres::instance()
{
    static Spectres *s = new Spectres; // jamais détruit avant la fin (arrêté par arreter())
    return *s;
}

Spectres::~Spectres()
{
    arreter();
}

QString Spectres::fichierCache(const QString &chemin)
{
    return dossiers::travail(QStringLiteral("spectres")) + QLatin1Char('/') + pistesson::empreinte(chemin)
           + QStringLiteral(".spectre");
}

QString Spectres::fichier(const QString &chemin)
{
    const QString f = fichierCache(chemin);
    QMutexLocker garde(&m_verrou);
    if (m_prets.contains(chemin))
        return f;
    if (m_impossibles.contains(chemin) || m_file.contains(chemin))
        return {};
    if (QFileInfo(f).size() > 20) { // déjà calculé une autre fois
        m_prets.insert(chemin);
        return f;
    }
    m_file << chemin;
    if (!m_filActif) {
        if (m_fil.joinable())
            m_fil.join();
        m_filActif = true;
        m_arret = false;
        m_fil = std::thread([this] { travailler(); });
    }
    return {};
}

bool Spectres::impossible(const QString &chemin)
{
    QMutexLocker garde(&m_verrou);
    return m_impossibles.contains(chemin);
}

void Spectres::oublier()
{
    QMutexLocker garde(&m_verrou);
    m_prets.clear();
    m_impossibles.clear();
}

void Spectres::arreter()
{
    {
        QMutexLocker garde(&m_verrou);
        m_file.clear();
    }
    m_arret = true;
    if (m_fil.joinable())
        m_fil.join();
    m_filActif = false;
}

void Spectres::travailler()
{
    for (;;) {
        QString chemin;
        {
            QMutexLocker garde(&m_verrou);
            if (m_file.isEmpty() || m_arret) {
                m_filActif = false;
                return;
            }
            chemin = m_file.first();
        }
        const bool ok = calculer(chemin, fichierCache(chemin), m_arret);
        if (m_arret)
            return;
        {
            QMutexLocker garde(&m_verrou);
            m_file.removeAll(chemin);
            if (ok)
                m_prets.insert(chemin);
            else
                m_impossibles.insert(chemin);
        }
        if (ok)
            QMetaObject::invokeMethod(this, [this, chemin] { emit pret(chemin); }, Qt::QueuedConnection);
    }
}

bool Spectres::calculer(const QString &chemin, const QString &sortie, const std::atomic_bool &arret)
{
    // le son seul, lu par tranches de 1/100 s, mis en mono (et réduit de moitié : jusqu'à 12 kHz environ)
    constexpr int TRANCHES = 100, REDUCTION = 2, N = 2048;
    Mlt::Profile profil;
    profil.set_frame_rate(TRANCHES, 1);
    profil.set_width(16);
    profil.set_height(16);
    Mlt::Producer p(profil, "avformat", pistesson::fichier(chemin).toUtf8().constData());
    pistesson::choisir(p, pistesson::piste(chemin));
    if (!p.is_valid() || p.get_int("audio_index") < 0)
        return false;
    p.set("video_index", -1);
    const int total = p.get_length();
    if (total <= 0)
        return false;

    std::vector<float> mono;       // échantillons pas encore consommés
    double debutMono = 0;          // numéro (dans tout le fichier) du premier échantillon de « mono »
    int frequence = 0;             // fréquence du son mono
    double prochain = 0;           // centre (en échantillons) du prochain pas d'analyse
    std::vector<float> fenetre(N);
    for (int i = 0; i < N; ++i)
        fenetre[i] = float(0.5 - 0.5 * std::cos(2 * PI * i / N));
    std::vector<std::complex<float>> buf(N);
    std::vector<float> db;         // pas × BANDES, en décibels
    std::vector<int> bas(visu::BANDES), haut(visu::BANDES);
    std::vector<float> pente(visu::BANDES);
    bool sonLu = false;
    float accu = 0;
    int nAccu = 0;
    std::vector<float> s;

    auto analyser = [&](bool finFichier) {
        if (frequence <= 0)
            return;
        const double pas = double(frequence) / visu::PAR_SECONDE;
        for (;;) {
            const double centre = prochain - debutMono;
            const int deb = int(std::lround(centre)) - N / 2;
            if (deb + N > int(mono.size()) && !finFichier)
                break;
            if (centre >= double(mono.size()))
                break;
            for (int i = 0; i < N; ++i) {
                const int j = deb + i;
                buf[i] = std::complex<float>(j >= 0 && j < int(mono.size()) ? mono[j] * fenetre[i] : 0.0f, 0.0f);
            }
            fft(buf);
            for (int b = 0; b < visu::BANDES; ++b) {
                double e = 0;
                for (int k = bas[b]; k <= haut[b]; ++k)
                    e += std::norm(buf[k]);
                e /= (haut[b] - bas[b] + 1);
                db.push_back(float(10 * std::log10(e + 1e-12)) + pente[b]);
            }
            prochain += pas;
        }
        // oublier ce qui ne sert plus
        const int garder = int(std::lround(prochain - debutMono)) - N;
        if (garder > 4 * N) {
            mono.erase(mono.begin(), mono.begin() + garder);
            debutMono += garder;
        }
    };

    for (int i = 0; i < total && !arret; ++i) {
        p.seek(i);
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        if (!f)
            break;
        int freq = frequence > 0 ? frequence * REDUCTION : 48000, canaux = 2;
        int echantillons = mlt_audio_calculate_frame_samples(TRANCHES, freq, i);
        if (!sonEnFlottants(*f, freq, canaux, echantillons, s)) {
            for (int k = 0; k < echantillons / REDUCTION; ++k)
                mono.push_back(0.0f);
        } else {
            sonLu = true;
            if (frequence <= 0) {
                frequence = freq / REDUCTION;
                // bandes : de 40 Hz à 16 kHz (ou la moitié de la fréquence), réparties en logarithme
                const double fmin = 40, fmax = std::min(16000.0, frequence / 2.0 * 0.95);
                for (int b = 0; b < visu::BANDES; ++b) {
                    const double f0 = fmin * std::pow(fmax / fmin, double(b) / visu::BANDES);
                    const double f1 = fmin * std::pow(fmax / fmin, double(b + 1) / visu::BANDES);
                    const double fc = std::sqrt(f0 * f1);
                    bas[b] = std::clamp(int(std::floor(f0 * N / frequence)), 1, N / 2 - 1);
                    haut[b] = std::clamp(int(std::ceil(f1 * N / frequence)) - 1, bas[b], N / 2 - 1);
                    // la musique a moins d'énergie dans l'aigu : +4,5 dB par octave au-dessus de 1 kHz
                    pente[b] = float(4.5 * std::log2(fc / 1000.0));
                }
            }
            for (int k = 0; k < echantillons; ++k) {
                float v = 0;
                for (int ca = 0; ca < canaux; ++ca)
                    v += s[size_t(k) * canaux + ca];
                accu += v / canaux;
                if (++nAccu == REDUCTION) {
                    mono.push_back(accu / REDUCTION);
                    accu = 0;
                    nAccu = 0;
                }
            }
        }
        analyser(false);
    }
    if (arret || !sonLu)
        return false;
    analyser(true);
    const int pas = int(db.size() / visu::BANDES);
    if (pas <= 0)
        return false;

    // référence : la bande la plus forte de chaque pas, dans les passages forts du morceau (90e centile de ces
    // maximums) ; 48 dB en dessous = rien. Un son seul (une note) ressort donc sans faire monter le bruit de fond.
    std::vector<float> tri(static_cast<size_t>(pas));
    for (int k = 0; k < pas; ++k)
        tri[size_t(k)] = *std::max_element(db.begin() + long(k) * visu::BANDES, db.begin() + long(k + 1) * visu::BANDES);
    const size_t rang = std::min(tri.size() - 1, size_t(tri.size() * 0.9));
    std::nth_element(tri.begin(), tri.begin() + long(rang), tri.end());
    const float ref = tri[rang], plage = 48;
    std::vector<uint8_t> d(db.size());
    std::vector<float> lisse(visu::BANDES, 0.0f);
    const float descente = 1.0f / (0.35f * visu::PAR_SECONDE); // tout le haut en 0,35 s
    for (int t = 0; t < pas; ++t)
        for (int b = 0; b < visu::BANDES; ++b) {
            float v = std::clamp((db[size_t(t) * visu::BANDES + b] - (ref - plage)) / plage, 0.0f, 1.0f);
            v = std::pow(v, 1.4f); // les sommets ressortent
            lisse[b] = std::max(v, lisse[b] - descente);
            d[size_t(t) * visu::BANDES + b] = uint8_t(std::lround(lisse[b] * 255));
        }

    QFile f(sortie + QStringLiteral(".part"));
    if (!f.open(QIODevice::WriteOnly))
        return false;
    const uint32_t b = visu::BANDES, n = uint32_t(pas);
    const double ps = visu::PAR_SECONDE;
    f.write("PXSPEC01", 8);
    f.write(reinterpret_cast<const char *>(&b), 4);
    f.write(reinterpret_cast<const char *>(&ps), 8);
    f.write(reinterpret_cast<const char *>(&n), 4);
    f.write(reinterpret_cast<const char *>(d.data()), qint64(d.size()));
    f.close();
    QFile::remove(sortie);
    return QFile::rename(sortie + QStringLiteral(".part"), sortie);
}
