// Aperçu calculé (Montage > Calculer l'aperçu des passages chargés) : les morceaux « chargés » du montage (voir
// Moteur::morceauCharge) sont calculés un par un par pixane-export, en tâche de fond et en priorité basse, dans le
// dossier de travail (travail\apercu). Une fois lancé, le calcul reprend tout seul après chaque modification, quand
// la lecture est arrêtée depuis quelques secondes.
#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class Moteur;
class QProcess;
class QTimer;

class CacheApercu : public QObject
{
    Q_OBJECT
public:
    explicit CacheApercu(Moteur *moteur, QObject *parent = nullptr);
    ~CacheApercu() override;

    void demarrer();         // calculer les morceaux chargés (et continuer après chaque modification)
    void arreter();          // ne plus calculer (ce qui est calculé reste)
    void effacer();          // effacer tous les morceaux calculés
    bool actif() const { return m_actif; }
    void setEnAttente(bool oui); // copies allégées en cours : attendre qu'elles soient prêtes
    int restants() const;    // morceaux chargés pas encore calculés
    static qint64 tailleDossier();

signals:
    void avance(const QString &texte); // pour la barre d'état (vide : rien en cours)

private:
    void suivant();
    struct Calcul { // un passage en cours de calcul
        QProcess *processus = nullptr;
        int morceau = -1;
        QString fichier, montage;
    };
    void termine(QProcess *p, int code);
    void annuler();          // arrêter les calculs en cours (leurs passages seront refaits)
    void oublierPerimes();   // arrêter ceux qui ne correspondent plus au montage
    bool enCours(const QString &fichier) const;
    int ensemble() const;
    Moteur *m_moteur;
    QVector<Calcul> m_calculs;
    int m_numero = 0;        // un fichier de montage par calcul
    QTimer *m_attente;
    bool m_actif = false;
    bool m_enAttente = false;
    int m_faits = 0;
};
