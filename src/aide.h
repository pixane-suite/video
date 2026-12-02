// Fenêtres d'aide, les mêmes que dans Pixane Photo (pixane/aide.py, pixane/mises_a_jour.py) :
// - le guide (docs/guide.fr.md ou guide.en.md) : chapitres à gauche avec une recherche, page mise en forme à droite ;
// - les éléments tiers : tableau Élément / Rôle / Licence, nom cliquable vers le site du projet ;
// - la licence de Pixane : image et texte complet (LICENSE, ou LICENSE.en.txt en anglais) ;
// - À propos ;
// - la recherche d'une nouvelle version sur GitHub (sur demande, ou au démarrage si l'option est cochée).
// Le guide est lu dans le fichier livré avec le programme : une seule version à tenir à jour.
#pragma once

#include "theme.h"

#include <QDialog>
#include <QObject>
#include <QPointer>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QTextBrowser;
class QNetworkAccessManager;

namespace aide {

// Markdown du guide -> HTML (titres, paragraphes, listes, tableaux, citations, gras / italique / code / liens).
QString markdownHtml(const QString &md, const theme::Couleurs &c);

struct Chapitre {
    QString titre;
    QString texte;
};
QList<Chapitre> chapitres(const QString &md);
QString fichierGuide();   // docs/guide.fr.md ou guide.en.md (selon la langue de l'interface)
QString fichierLicence(); // LICENSE ou LICENSE.en.txt
QString dossierTutoriels();          // docs/tutoriels/fr ou docs/tutoriels/en
QList<Chapitre> tutoriels();         // un par fichier .md de ce dossier, dans l'ordre des noms

class FenetreGuide : public QDialog
{
    Q_OBJECT
public:
    // tutos : les tutoriels pas à pas (docs/tutoriels) au lieu du guide
    explicit FenetreGuide(QWidget *parent = nullptr, bool tutos = false);
    // Montre la fenêtre sur le chapitre dont le titre contient ce mot (le premier sinon).
    void ouvrir(const QString &chapitre = QString());
    bool sombre() const { return m_c.sombre; }

private:
    void filtrer(const QString &texte);
    void montrer(QListWidgetItem *item);
    theme::Couleurs m_c;
    QList<Chapitre> m_tous;
    QLineEdit *m_recherche;
    QListWidget *m_liste;
    class PageTexte *m_page;
    bool m_tutos;
};

class FenetreTiers : public QDialog
{
    Q_OBJECT
public:
    explicit FenetreTiers(QWidget *parent = nullptr);
};

// Image « Licence Pixane : gratuit, non commercial, modifiable », dans la langue de l'interface.
QLabel *imageLicence(int largeur, QWidget *parent);

class FenetreLicence : public QDialog
{
    Q_OBJECT
public:
    explicit FenetreLicence(QWidget *parent = nullptr);
};

class APropos : public QDialog
{
    Q_OBJECT
public:
    explicit APropos(QWidget *parent = nullptr);
signals:
    void guideDemande();
};

// Recherche d'une nouvelle version (dépôt pixane-suite/video). silencieux : rien n'est montré si Pixane Video est
// à jour ou si la recherche échoue (recherche au démarrage).
class MisesAJour : public QObject
{
    Q_OBJECT
public:
    explicit MisesAJour(QWidget *fenetre);
    void chercher(bool silencieux);

    // Installateur d'une version publiée, vérifiable (empreinte SHA-256 donnée par GitHub) ; nom vide = aucun.
    struct Installateur {
        QString nom, url, empreinte;
        qint64 taille = 0;
        QString manifeste, signature; // pixane-maj.json et sa signature (versions signées par l'auteur)
    };
    struct Version {
        QString numero, notes, page;
        Installateur installateur;
    };
    // Installation faite par l'installateur (inscrite dans Windows, dans ce dossier-ci) : « /CURRENTUSER » ou
    // « /ALLUSERS » ; vide pour une version de travail ou une copie : pas de mise à jour automatique.
    static QString portee();
    // Après la fermeture du logiciel : installe la mise à jour téléchargée, s'il y en a une (dernière ligne de main).
    static void installerSiPrete();
    void installer(const Version &v);
    // Versions publiées plus récentes que « locale », de la plus récente à la plus ancienne.
    static QList<Version> plusRecentes(const QByteArray &json, const QString &locale);
    static bool plusRecente(const QString &distante, const QString &locale);

private:
    QPointer<QWidget> m_fenetre;
    QNetworkAccessManager *m_reseau;
    bool m_enCours = false;
};

} // namespace aide
