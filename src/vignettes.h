// Vignettes des clips vidéo sur la ligne de temps : petites images du fichier (une toutes les « pas » secondes),
// fabriquées dans un fil à part (un fichier à la fois) et gardées dans le dossier de travail (travail\vignettes).
#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QStringList>

#include <atomic>
#include <thread>

class Vignettes : public QObject
{
    Q_OBJECT
public:
    static constexpr int HAUTEUR = 54;      // hauteur d'une vignette (pixels)
    static constexpr int NOMBRE_MAX = 400;  // au plus, par fichier

    struct Bande {
        QImage image;     // vignettes côte à côte, toutes de même largeur
        int largeur = 0;  // largeur d'une vignette
        double pas = 1;   // secondes entre deux vignettes (0 : image fixe, une seule vignette)
        bool valide() const { return !image.isNull() && largeur > 0; }
        int nombre() const { return largeur > 0 ? image.width() / largeur : 0; }
        // Vignette la plus proche de la seconde « t » du fichier.
        QImage a(double t) const;
    };

    static Vignettes &instance();

    // Bande d'un fichier ; non valide si elle n'est pas encore prête (le calcul est alors lancé).
    Bande bande(const QString &chemin, bool image);
    void oublier();  // dossier de travail vidé : tout est à refaire
    void arreter();  // à la fermeture du logiciel

    // Calcul direct (pour les essais).
    static Bande calculer(const QString &chemin, bool image, const std::atomic_bool &arret);

signals:
    void pretes(const QString &chemin);

private:
    Vignettes() = default;
    ~Vignettes() override;
    void travailler();

    QMutex m_verrou;
    QHash<QString, Bande> m_bandes;
    QSet<QString> m_impossibles;
    QStringList m_file;
    QSet<QString> m_images; // fichiers de la file qui sont des images fixes
    std::thread m_fil;
    bool m_filActif = false;
    std::atomic_bool m_arret{false};
};
