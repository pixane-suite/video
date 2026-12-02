#include "ondes.h"

#include "dossiers.h"

#include <QFile>
#include <QFileInfo>
#include <QMetaObject>

#include "audio_mlt.h"

#include <algorithm>
#include <cmath>

Ondes &Ondes::instance()
{
    static Ondes *o = new Ondes; // jamais détruit avant la fin (arrêté par arreter())
    return *o;
}

Ondes::~Ondes()
{
    arreter();
}

namespace {
QString fichierCache(const QString &chemin)
{
    return dossiers::travail(QStringLiteral("ondes")) + QLatin1Char('/') + dossiers::empreinte(chemin)
           + QStringLiteral(".ondes");
}
} // namespace

bool Ondes::impossible(const QString &chemin)
{
    QMutexLocker garde(&m_verrou);
    return m_impossibles.contains(chemin);
}

QByteArray Ondes::pics(const QString &chemin)
{
    QMutexLocker garde(&m_verrou);
    auto it = m_pics.constFind(chemin);
    if (it != m_pics.cend())
        return *it;
    if (m_impossibles.contains(chemin) || m_file.contains(chemin))
        return {};
    // déjà calculées une autre fois ?
    QFile f(fichierCache(chemin));
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray d = f.readAll();
        if (!d.isEmpty()) {
            m_pics.insert(chemin, d);
            return d;
        }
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

void Ondes::oublier()
{
    QMutexLocker garde(&m_verrou);
    m_pics.clear();
    m_impossibles.clear();
}

void Ondes::arreter()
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

void Ondes::travailler()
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
        const QByteArray d = calculer(chemin, m_arret);
        if (m_arret)
            return;
        {
            QMutexLocker garde(&m_verrou);
            m_file.removeAll(chemin);
            if (d.isEmpty()) {
                m_impossibles.insert(chemin);
                continue;
            }
            m_pics.insert(chemin, d);
        }
        QFile f(fichierCache(chemin));
        if (f.open(QIODevice::WriteOnly))
            f.write(d);
        QMetaObject::invokeMethod(this, [this, chemin] { emit pretes(chemin); }, Qt::QueuedConnection);
    }
}

QByteArray Ondes::calculer(const QString &chemin, const std::atomic_bool &arret)
{
    // le son seul, découpé en « images » de 1/100 de seconde
    Mlt::Profile profil;
    profil.set_frame_rate(PAR_SECONDE, 1);
    profil.set_width(16);
    profil.set_height(16);
    Mlt::Producer p(profil, "avformat", chemin.toUtf8().constData());
    if (!p.is_valid())
        return {};
    p.set("video_index", -1);
    const int n = p.get_length();
    if (n <= 0 || p.get_int("audio_index") < 0)
        return {};
    QByteArray d(n, '\0');
    std::vector<float> s;
    for (int i = 0; i < n && !arret; ++i) {
        p.seek(i);
        std::unique_ptr<Mlt::Frame> f(p.get_frame());
        if (!f)
            break;
        // format et fréquence d'origine du fichier (un WAV : entiers 16 bits)
        int frequence = 48000, canaux = 2;
        int echantillons = mlt_audio_calculate_frame_samples(PAR_SECONDE, frequence, i);
        if (!sonEnFlottants(*f, frequence, canaux, echantillons, s))
            continue;
        float crete = 0;
        for (float v : s)
            crete = std::max(crete, std::abs(v));
        d[i] = char(std::clamp(int(std::lround(std::sqrt(std::min(1.0f, crete)) * 255)), 0, 255)); // racine : petits sons visibles
    }
    return arret ? QByteArray() : d;
}
