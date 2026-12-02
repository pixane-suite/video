// Traduction des sous-titres (Sous-titres > Traduire les sous-titres…) : modèles Opus-MT de l'université d'Helsinki
// (Apache-2.0 ou CC-BY-4.0), version ONNX des dépôts Xenova, une paire de langues par modèle (environ 110 Mo),
// téléchargés à la demande dans %LOCALAPPDATA%\Pixane\modeles\traduction\<source>-<cible>. Sans paire directe, la
// traduction passe par l'anglais. Calcul par pixane-ia (processus séparé), sur cet ordinateur.
#pragma once

#include "modeles_ia.h"
#include "sous_titres.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QProcess;

namespace traduction {

struct Paire {
    QString source, cible, depot, commit, licence;
};

QVector<soustitres::Langue> sources();          // langues que l'on peut traduire
QVector<soustitres::Langue> cibles(const QString &source); // langues possibles depuis « source »
QVector<Paire> chemin(const QString &source, const QString &cible); // vide : impossible
QString dossier(const Paire &p);                // dossier du modèle
QVector<modelesia::Modele> modeles(const QVector<Paire> &chemin); // fichiers à télécharger
QString licences(const QVector<Paire> &chemin); // « Apache-2.0 », « CC-BY-4.0 »…

// Un sous-titre sur une ligne (les retours à la ligne deviennent des espaces) ; au retour, coupé en deux lignes si
// l'original en avait deux (à l'espace le plus proche du milieu).
QString surUneLigne(const QString &texte);
QString commeOriginal(const QString &traduit, const QString &original);

} // namespace traduction

// Traduction en arrière-plan (pixane-ia traduire).
class Traduction : public QObject
{
    Q_OBJECT
public:
    explicit Traduction(QObject *parent = nullptr);
    ~Traduction() override;
    bool demarrer(const QStringList &textes, const QVector<traduction::Paire> &chemin);
    void annuler();
    bool enCours() const { return m_processus != nullptr; }

signals:
    void progression(int pourcent);
    void fini(const QStringList &traduits);
    void echec(const QString &erreur);

private:
    QProcess *m_processus = nullptr;
    QString m_sortie, m_journal;
    int m_nombre = 0;
};
