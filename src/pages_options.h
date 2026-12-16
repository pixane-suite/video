// Fenêtre des préférences à la façon de TwinPanel (même fichier dans Pixane Video et Pixane Motion) : les rubriques
// en liste à gauche, la page choisie à droite (titre, libellés au-dessus des champs, largeur limitée, défilement), et
// des parties qui se déplient (« Traduire dans une autre langue »).
#pragma once

#include <QString>

class QBoxLayout;
class QFormLayout;
class QLabel;
class QTabWidget;
class QWidget;

namespace options {

// Rubriques à gauche + pages : à placer dans « dans ». Le QTabWidget renvoyé garde les pages (sa barre d'onglets est
// cachée, la liste de gauche la remplace) : currentIndex / setCurrentIndex marchent comme avant.
QTabWidget *rubriques(QWidget *parent, QBoxLayout *dans);
// Nouvelle page avec son titre ; renvoie son formulaire (libellé au-dessus de chaque champ).
QFormLayout *page(QTabWidget *rubriques, const QString &titre);
// Partie qui se déplie : un titre avec une flèche, le contenu caché au départ.
QWidget *depliable(const QString &titre, QWidget *contenu, QWidget *parent);
// À la fin de la fenêtre : assez large pour la liste des rubriques et une page entière (selon la police), sans
// dépasser l'écran.
void ajusterLargeur(QWidget *fenetre, QTabWidget *rubriques);
// Texte d'aide discret, sur plusieurs lignes.
QLabel *note(const QString &texte, QWidget *parent);

} // namespace options
