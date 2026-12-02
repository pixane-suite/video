// Noms affichés des effets Pixane (pile d'effets) : français, traduits par en.json.
#pragma once

#include <QCoreApplication>
#include <QString>
#include <QStringList>

class EffetsNoms
{
    Q_DECLARE_TR_FUNCTIONS(EffetsNoms)

public:
    static QString effet(const QString &id);
    static QString description(const QString &id);
    static QString categorie(const QString &id);
    static QString reglage(const QString &cle);
    static QStringList choix(const QString &effet, const QString &cle); // réglage à choix (miroir, filtre…)
    static QStringList categories();                                    // dans l'ordre d'affichage
};
