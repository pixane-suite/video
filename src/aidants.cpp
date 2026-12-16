#include "aidants.h"

#include "langue.h"

#include <QCoreApplication>
#include <QStringList>

namespace aidants {

namespace {
QString tr(const char *texte)
{
    return QCoreApplication::translate("aidants", texte);
}
} // namespace

const QList<Aidant> &tous()
{
    // Une ligne par aidant, par exemple : {QStringLiteral("pseudo"), QStringLiteral("nl"), {}},
    static const QList<Aidant> liste{
    };
    return liste;
}

QString decrire(const Aidant &a)
{
    if (!a.langue.isEmpty())
        return tr("%1 (traduction : %2)").arg(a.nom, langue::nom(a.langue));
    if (!a.quoi.isEmpty())
        return QStringLiteral("%1 (%2)").arg(a.nom, QCoreApplication::translate("aidants", a.quoi.toUtf8().constData()));
    return a.nom;
}

QString texteAPropos(const QString &logiciel)
{
    if (tous().isEmpty())
        return tr("Aidants : aucun pour l'instant. Envie d'aider à traduire %1 dans votre langue ? Préférences > "
                  "Affichage > Traduire dans une autre langue.").arg(logiciel);
    QStringList noms;
    for (const Aidant &a : tous())
        noms << decrire(a);
    return tr("Aidants : merci à %1.").arg(noms.join(QStringLiteral(", ")));
}

} // namespace aidants
