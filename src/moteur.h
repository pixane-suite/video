// Lien avec MLT : le montage (une « tractor » avec ses pistes), la lecture et l'aperçu.
#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QVector>

#include <memory>

namespace Mlt {
class Consumer;
class Event;
class Playlist;
class Producer;
class Profile;
class Tractor;
class Transition;
} // namespace Mlt

// Ce que l'on sait d'un fichier après l'avoir ouvert.
struct InfosMedia {
    bool valide = false;
    QString chemin;
    QString nom;
    QString genre;        // "video", "image" ou "son"
    int duree = 0;        // en images
    double ips = 0;       // images par seconde du fichier
    int largeur = 0, hauteur = 0;
    QString codecVideo, codecAudio;
    QImage vignette;
};

// Un clip posé sur la ligne de temps.
struct ClipPose {
    QString nom;
    int debut = 0;        // en images, sur la ligne de temps
    int duree = 0;
};

class Moteur : public QObject
{
    Q_OBJECT
public:
    explicit Moteur(QObject *parent = nullptr);
    ~Moteur() override;

    // À appeler une seule fois, au démarrage ; false si MLT n'a pas pu démarrer.
    static bool demarrer();
    static void arreter();

    // Ouvre un fichier pour en lire les infos et fabriquer une vignette (sans le poser sur la ligne de temps).
    InfosMedia analyser(const QString &chemin, QSize tailleVignette = QSize(160, 90));

    // Ajoute le fichier à la fin de la piste V1 ; false si le fichier ne peut pas être lu.
    bool ajouterALaFin(const QString &chemin);

    QVector<ClipPose> clipsV1() const;
    int duree() const;          // durée totale du montage, en images
    int position() const;
    double ips() const;
    QString descriptionProfil() const;
    double rapportAffichage() const; // largeur / hauteur de l'image affichée
    bool enLecture() const;

public slots:
    void lire();
    void pause();
    void lireOuPause();
    void allerA(int image);
    void avancer(int images);

signals:
    void imagePrete(const QImage &image, int position);
    void montageChange();
    void lectureChangee(bool enLecture);

public:
    // Appelé par MLT (fil de lecture) quand une image est prête à être montrée.
    void imageDeMlt(void *trame);

private:
    void demarrerSortie();
    void rafraichir();

    std::unique_ptr<Mlt::Profile> m_profil;
    std::unique_ptr<Mlt::Tractor> m_tracteur;
    std::unique_ptr<Mlt::Playlist> m_pisteV1;
    std::unique_ptr<Mlt::Playlist> m_pisteA1;
    std::unique_ptr<Mlt::Transition> m_mixage;
    std::unique_ptr<Mlt::Consumer> m_sortie;
    std::unique_ptr<Mlt::Event> m_ecoute;
    bool m_profilFixe = false;
    int m_position = 0;
};
