// Modèles de titres : un modèle est une description (JSON, sans programme) : des champs que l'utilisateur remplit (textes,
// couleurs, logo) et des calques animés dessinés par notre moteur. La description est gardée dans le titre : le projet peut
// être déplacé sans la perdre. Mesures pour une image de 1080 lignes, temps en 25es de seconde.
//
// Calques (dans l'ordre du dessin) : texte, rect, ellipse, logo, logo3d, copie (dessine un calque « sans_dessin »).
//   place   : x, y, l, h ; « apres » + « ecart » (à droite d'un autre calque, ou de plusieurs : ["a", "b"]) ; « suit » + « marge » (autour de calques)
//   points  : forme libre, en parts de la zone : [x, y] ou [x, y, décalage de x en pixels]
//   centre  : id d'un calque : centré horizontalement sur lui
//   si      : champs dont l'un au moins doit être rempli
//   cache   : le calque n'est visible que dans un autre calque, tel qu'il est à cet instant
//   animés  : dx, dy (pixels), dxp, dyp (parts de sa taille), ex, ey (échelle, autour de « pivot »), rotation, opacite :
//             {"e": [[temps, valeur, allure]…] (depuis le début), "s": […] (depuis le début de la sortie)}
//   texte   : « {horloge} » = le temps qui défile choisi dans le champ « temps » (voir horloge()) ; « chiffres_fixes » :
//             largeur mesurée avec des 0 (le texte ne bouge pas quand les chiffres changent)
//   texte   : « arrivee_texte » / « sortie_texte » ([début, fin]) : quand il arrive, si l'utilisateur choisit une arrivée
//             lettre par lettre ; l'effet sur le texte va aux textes de graisse « titre »
//   allures : doux, accel, souple, rebond (rien : régulière)
#pragma once

#include "titres.h"

namespace modeles {

constexpr int FORMAT = 1;

struct Champ {
    enum Genre { Texte, Couleur, Logo, Choix, Part }; // Part : une taille en %
    QString cle, nom;
    Genre genre = Texte;
    QVector<titres::Modele> choix; // genre Choix : clé, nom montré
};

struct Entree { // ce que montre la fenêtre « Modèles de titres »
    QString id, nom;
    bool amoi = false; // réglages enregistrés par l'utilisateur
    Titre titre;
    QString famille;   // « famille » de la description (vide : mes modèles)
};

QVector<Entree> tous(); // ceux de Pixane Video (« ordre » de la description), puis ceux de l'utilisateur
QString nom(const QJsonObject &definition);
bool valide(const QJsonObject &definition);

// Titre neuf d'après une description (textes d'exemple, derniers réglages utilisés).
Titre nouveau(const QJsonObject &definition);
void garderOptions(const Titre &t); // logo, couleurs, police… pour le prochain titre de ce modèle

// Champs d'un titre (aussi pour le bandeau artiste et titre).
QVector<Champ> champs(const Titre &t);
QString texte(const Titre &t, const QString &cle);
QColor couleur(const Titre &t, const QString &cle);
QByteArray logo(const Titre &t, const QString &cle);
void reglerTexte(Titre &t, const QString &cle, const QString &texte);
void reglerCouleur(Titre &t, const QString &cle, const QColor &couleur);
void reglerLogo(Titre &t, const QString &cle, const QByteArray &logo);

// Réglages de l'utilisateur gardés sous un nom (%LOCALAPPDATA%\Pixane\Pixane Video\modeles).
QString dossier();
bool existe(const QString &nom);
bool enregistrer(const QString &nom, const Titre &t);
bool supprimer(const QString &id);

double dureeEntree(const Titre &t); // en 25es de seconde
double dureeSortie(const Titre &t);
double secondes(const Titre &t); // durée conseillée

// « f » : temps depuis le début ; « s » : temps depuis le début de la sortie (négatif : pas encore).
// « phase » : effet sur le texte, voir texte_anime.h
QImage dessiner(const Titre &t, QSize taille, double f, double s, double phase = 0, const QString &horloge = {});

// Temps qui défile (champ « temps ») : « code » = code temporel du montage, « chrono » = depuis le début du titre,
// « heure » = heure qui avance depuis le champ « heure » ; vide si le titre n'en montre pas.
bool aHorloge(const Titre &t);
QString horloge(const Titre &t, int imageMontage, int imageTitre, double ips);

} // namespace modeles
