// Images des panneaux TRANSITIONS et EFFETS : photos d'exemple livrées (ressources/exemples), ou images du montage si
// l'utilisateur le choisit (Affichage > Vignettes avec mes images). Sous la souris, la vignette s'anime.
#pragma once

#include <QIcon>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QTimer>

#include <QElapsedTimer>
#include <functional>

class QListWidget;
class QListWidgetItem;

namespace vignettes_panneaux {

constexpr QSize TAILLE(96, 54); // à l'écran ; les images sont calculées deux fois plus grandes

enum class Photo { Effet, Avant, Apres };
QImage photo(Photo p, QSize taille = TAILLE * 2); // RGBA8888
QImage cadrer(const QImage &image, QSize taille = TAILLE * 2); // remplit la taille, RGBA8888
QPixmap arrondir(const QImage &image); // coins arrondis, densité 2

bool mesImages(); // réglage « vignettes_mes_images »
void setMesImages(bool oui);

} // namespace vignettes_panneaux

// Anime la vignette sous la souris : « image(élément, secondes) » donne chaque image (nulle : pas d'animation).
class AnimateurVignettes : public QObject
{
    Q_OBJECT
public:
    using Dessin = std::function<QImage(QListWidgetItem *, double)>;
    AnimateurVignettes(QListWidget *liste, Dessin dessin);
    void arreter(); // remet l'image de départ

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;

private:
    void suivre(QListWidgetItem *element);
    void avancer();

    QListWidget *m_liste;
    Dessin m_dessin;
    QListWidgetItem *m_element = nullptr;
    QIcon m_depart;
    QTimer m_minuterie;
    QElapsedTimer m_temps;
};
