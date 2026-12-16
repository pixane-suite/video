// Thème clair / sombre de la Suite Pixane : mêmes couleurs et même feuille de style que Pixane Photo
// (D:\retouche-ia\pixane\theme.py), avec la couleur d'accent de Windows.
#pragma once

#include <QColor>
#include <QString>

class QApplication;

namespace theme {

enum class Mode { Auto, Clair, Sombre };

struct Couleurs {
    QString fond;          // fond de la fenêtre
    QString panneau;       // panneaux, cartes
    QString bordure;
    QString texte;
    QString discret;       // texte secondaire
    QString pastille;      // fond des pastilles, champs
    QString survol;
    QString canevas;       // autour de l'image (moniteur)
    QString accent;
    QString accentTexte;
    QString accentDoux;    // fond d'un élément choisi
    QString vert;
    QString orange;
    QString rouge;
    bool sombre = false;
};

Couleurs clair();
Couleurs sombre();

bool windowsSombre();
// Change quand l'utilisateur modifie la couleur d'accent ou le thème de Windows.
QString signatureWindows();

// Applique le thème à toute l'application et le retient (voir courantes()).
const Couleurs &appliquer(QApplication &app, Mode mode);
const Couleurs &courantes();
// Police et taille du texte (Préférences > Affichage, comme TwinPanel ; réglages « affichage/police » et
// « affichage/taille_texte ») : vide = Segoe UI, celle de Pixane ; taille de 9 à 28 points. Appliquées avec le thème.
inline constexpr int TAILLE_TEXTE = 10;
QString police();
int tailleTexte();

QString nomMode(Mode mode);
Mode modeDepuisNom(const QString &nom);

} // namespace theme
