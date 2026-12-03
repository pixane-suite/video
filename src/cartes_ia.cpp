#include "cartes_ia.h"

#include "carte_ia.h"

#include <QSettings>

namespace cartesia {

QStringList noms()
{
    QStringList l;
    for (const carteia::Carte &c : carteia::cartes())
        l << QString::fromStdWString(c.nom);
    return l;
}

QString automatique()
{
    const std::wstring avant = carteia::choix();
    SetEnvironmentVariableW(L"PIXANE_CARTE", nullptr);
    const QString nom = QString::fromStdWString(carteia::utilisee().nom);
    if (!avant.empty())
        SetEnvironmentVariableW(L"PIXANE_CARTE", avant.c_str());
    return nom;
}

QString choix()
{
    return QSettings().value("ia/carte").toString();
}

void appliquer()
{
    const QString c = choix();
    SetEnvironmentVariableW(L"PIXANE_CARTE", c.isEmpty() ? nullptr : reinterpret_cast<const wchar_t *>(c.utf16()));
}

} // namespace cartesia
