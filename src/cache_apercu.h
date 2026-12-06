// Aperçu calculé (Montage > Calculer l'aperçu des passages chargés) : les morceaux « chargés » du montage (voir
// Moteur::morceauCharge) sont calculés un par un par pixane-export, en tâche de fond et en priorité basse, dans le
// dossier de travail (travail\apercu). Une fois lancé, le calcul reprend tout seul après chaque modification, quand
// la lecture est arrêtée depuis quelques secondes.
#pragma once

#include <QObject>
#include <QString>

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
    void termine(int code);
    Moteur *m_moteur;
    QProcess *m_processus = nullptr;
    QTimer *m_attente;
    QString m_fichier, m_montage;
    bool m_actif = false;
    bool m_enAttente = false;
    int m_faits = 0;
};
