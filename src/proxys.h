// Copies allégées (« proxys ») : pour qu'un aperçu de vidéos 4K reste fluide, Pixane Video fabrique en arrière-plan
// une petite copie de chaque grosse vidéo (540 lignes, sans le son) dans le dossier de travail (travail\proxys).
// L'aperçu lit la copie, l'exportation reprend TOUJOURS l'original (voir Moteur::enregistrerMontage).
// Les copies sont faites par pixane-export.exe (processus séparé, priorité basse), une à la fois :
// par la carte NVIDIA (H.264, NVENC) si elle est là, sinon en MJPEG (calcul par le processeur).
#pragma once

#include "moteur.h"

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVector>

namespace proxys {

// Réglage (Préférences) : "grandes" = vidéos plus hautes que 1080 lignes (4K…), "toutes" = vidéos plus hautes que
// 540 lignes, "jamais".
QString mode();
void setMode(const QString &m);
bool utile(const InfosMedia &infos);          // faut-il une copie pour ce fichier ?
QString fichier(const QString &source, bool transparente = false); // chemin de la copie (qu'elle existe ou non)
bool prete(const QString &source, bool transparente = false);
constexpr int HAUTEUR = 540;

} // namespace proxys

class FileProxys : public QObject
{
    Q_OBJECT
public:
    explicit FileProxys(QObject *parent = nullptr);
    ~FileProxys() override;

    // Demande la copie d'un fichier (rien si elle est inutile ; signal « prete » tout de suite si elle existe).
    void demander(const InfosMedia &infos);
    void garderSeulement(const QStringList &sources); // abandonne les copies des autres fichiers
    void toutArreter();                       // vide la file et arrête la copie en cours
    int restantes() const;                    // copies en cours ou en attente
    int pourcentEnCours() const { return m_pourcent; }

signals:
    void prete(const QString &source, const QString &copie);
    void avance();                            // la file ou le pourcentage a changé

private:
    void suivante();
    void termine(bool ok);

    struct Demande {
        QString source;
        int largeur = 0, hauteur = 0;
        double ips = 25;
        bool transparente = false;
    };
    QVector<Demande> m_file;
    Demande m_actuelle;
    QProcess *m_processus = nullptr;
    QString m_montage, m_partiel;
    int m_pourcent = 0;
};
