#include "sauvegarde_auto.h"

#include <QDir>
#include <QFileInfo>
#include <QLockFile>

namespace {

constexpr int PLACES = 30; // fenêtres ouvertes en même temps

QString base(const QString &dossier, int n)
{
    return dossier + (n == 1 ? QStringLiteral("/sauvegarde-auto") : QStringLiteral("/sauvegarde-auto-%1").arg(n));
}

QString projet(const QString &dossier, int n)
{
    return base(dossier, n) + QStringLiteral(".pixvid");
}

} // namespace

SauvegardeAuto::SauvegardeAuto() = default;
SauvegardeAuto::~SauvegardeAuto() = default; // le verrou est rendu

QString SauvegardeAuto::fichier(const QString &dossier)
{
    if (dossier == m_dossier && !m_fichier.isEmpty())
        return m_fichier;
    QDir().mkpath(dossier);
    m_verrou.reset();
    m_dossier = dossier;
    // d'abord une sauvegarde abandonnée, puis la première place libre
    for (const bool abandonnee : {true, false})
        for (int n = 1; n <= PLACES; ++n) {
            if (abandonnee && !QFileInfo::exists(projet(dossier, n)))
                continue;
            auto v = std::make_unique<QLockFile>(base(dossier, n) + QStringLiteral(".verrou"));
            v->setStaleLockTime(0); // jamais périmé par l'âge, seulement si le programme n'existe plus
            if (!v->tryLock(0))
                continue;
            m_verrou = std::move(v);
            return m_fichier = projet(dossier, n);
        }
    return m_fichier = projet(dossier, PLACES + 1); // dossier sans droit d'écriture, ou toutes les places prises
}
