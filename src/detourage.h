// Détourage des personnes (effet « Détourer la personne ») : le masque de chaque image d'un fichier est calculé en
// arrière-plan par pixane-ia.exe (MODNet, ONNX Runtime, carte graphique par DirectML ou processeur) et rangé dans le
// dossier de travail (travail\detourage) ; le filtre pixane_detourage l'applique à la lecture et à l'exportation.
// Un fichier n'est calculé qu'une fois, quel que soit le nombre de ses clips détourés.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

namespace detourage {

QString cheminMasque(const QString &source); // qu'il existe ou non
bool pret(const QString &source);

} // namespace detourage

class FileDetourage : public QObject
{
    Q_OBJECT
public:
    explicit FileDetourage(QObject *parent = nullptr);
    ~FileDetourage() override;

    // Demande le calcul d'un fichier (rien s'il est fait, en cours ou en attente). Le modèle doit être installé.
    void demander(const QString &source);
    void toutArreter();
    int restantes() const;                     // calculs en cours ou en attente
    int pourcentEnCours() const { return m_pourcent; }
    bool attendu(const QString &source) const; // en cours ou en attente

signals:
    void pret(const QString &source);
    void echec(const QString &source, const QString &erreur);
    void avance();

private:
    void suivante();
    void termine(int code);

    QStringList m_file;
    QString m_actuelle;
    QProcess *m_processus = nullptr;
    QString m_journal;
    int m_pourcent = 0;
};
