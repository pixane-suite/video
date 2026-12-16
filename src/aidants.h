// Aidants (comme TwinPanel) : chaque personne dont la traduction est ajoutée au logiciel y figure d'office, dans
// « À propos » et dans le README (partie « Aidants » / « Helpers »). La liste est dans aidants.cpp.
// À l'ajout d'une traduction reçue : ressources/langues/<code>.json, une ligne dans aidants.cpp, et le README
// français et anglais ; outils/essai_langues.py vérifie que chaque aidant a bien sa langue livrée.
#pragma once

#include <QList>
#include <QString>

namespace aidants {

struct Aidant
{
    QString nom;    // nom ou pseudo choisi par l'aidant (sinon son nom GitHub), jamais d'adresse e-mail
    QString langue; // code de la langue traduite (« nl ») ; pour une autre aide : vide
    QString quoi;   // pour une autre aide : ce qu'elle a apporté, en français
};

const QList<Aidant> &tous();
// « pseudo (traduction : Nederlands) »
QString decrire(const Aidant &a);
// Texte de « À propos » : les remerciements, ou une invitation à aider tant qu'il n'y a personne.
QString texteAPropos(const QString &logiciel);

} // namespace aidants
