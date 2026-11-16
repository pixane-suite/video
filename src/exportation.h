// Exportation : préréglages (YouTube, Instagram / TikTok, famille…) et file d'exportation en arrière-plan.
// Chaque export est calculé par pixane-export.exe dans un processus séparé, un à la fois.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

class QProcess;

namespace exportation {

struct Prereglage {
    QString cle;            // nom fixe, enregistré dans les réglages
    QString nom;            // nom montré (traduit)
    QString description;    // une phrase : codecs, usage
    QString extension;      // mp4, mkv, webm
    bool vertical = false;  // image en hauteur (1080 × 1920)
    QStringList nvidia;     // propriétés de l'encodeur avec la carte NVIDIA (NVENC)
    QStringList processeur; // propriétés sans carte NVIDIA (vide = identiques)
};

QVector<Prereglage> prereglages();
Prereglage prereglage(const QString &cle);

// Tailles proposées : 0 = celle du montage, sinon le petit côté de l'image (2160, 1440, 1080, 720).
QVector<int> tailles();
QSize tailleExport(QSize montage, double rapport, int cote, bool vertical);

// La carte graphique sait-elle encoder (NVENC) ? Essai fait une seule fois (environ 1 s), puis retenu.
bool nvencDisponible();

// Change la taille d'image d'un montage enregistré (balise <profile> du fichier MLT).
bool adapterTaille(const QString &cheminMontage, QSize taille);

QString programme(); // chemin de pixane-export.exe

} // namespace exportation

// La file d'exportation : les exports passent un par un, en arrière-plan.
class FileExport : public QObject
{
    Q_OBJECT
public:
    enum class Etat { Attente, EnCours, Fini, Erreur, Annule };
    struct Tache {
        int id = 0;
        QString fichier;     // fichier vidéo produit
        QString montage;     // fichier MLT temporaire
        QStringList proprietes;
        QString prereglage;  // nom montré
        Etat etat = Etat::Attente;
        int image = 0, total = 0;
        qint64 debutMs = 0;  // moment du début du calcul
        qint64 dureeMs = 0;  // durée totale, une fois fini
        QString erreur;
    };

    explicit FileExport(QObject *parent = nullptr);
    ~FileExport() override;

    int ajouter(const QString &fichier, const QString &montage, const QStringList &proprietes,
                const QString &prereglage);
    void annuler(int id);   // arrête l'export en cours ou retire une tâche en attente
    void retirer(int id);   // efface une tâche finie de la liste
    void toutArreter();     // à la fermeture du logiciel

    const QVector<Tache> &taches() const { return m_taches; }
    const Tache *tache(int id) const;
    bool occupe() const;    // un export est en cours ou en attente
    QString tempsRestant(const Tache &t) const;

signals:
    void tacheAjoutee(int id);
    void tacheChangee(int id);
    void tacheRetiree(int id);

private:
    void suivante();
    void lireSortie();
    void termine(int code);
    Tache *trouver(int id);

    QVector<Tache> m_taches;
    QProcess *m_processus = nullptr;
    int m_enCours = 0;
    int m_prochainId = 1;
    QString m_journal;      // ce que l'encodeur a écrit (pour expliquer une erreur)
    QElapsedTimer m_horloge;
};
