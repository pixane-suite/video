// Barre d'outils personnalisable (même module dans Pixane Video et Pixane Motion) :
// chaque commande des menus reçoit un identifiant stable (nom d'objet, sinon « menu/texte » en français, pour que le
// choix survive à un changement de langue) ; la liste des commandes de la barre est enregistrée dans les réglages.
// Clic droit sur la barre (ou menu Affichage) : « Personnaliser la barre d'outils… ».
#pragma once

#include <QDialog>
#include <QIcon>
#include <QStringList>

#include <functional>

class QAction;
class QListWidget;
class QMenuBar;
class QToolBar;
class QTreeWidget;

class DialogueBarre : public QDialog
{
    Q_OBJECT
public:
    static inline const QString SEPARATEUR = QStringLiteral("|");

    // Donne un identifiant (objectName) aux commandes des menus qui n'en ont pas. francais : texte français d'un
    // texte affiché (langue de l'interface), pour un identifiant identique dans toutes les langues.
    static void nommer(QMenuBar *menus, const std::function<QString(const QString &)> &francais);
    // Commande d'après son identifiant (nullptr si elle n'existe plus)
    static QAction *trouver(QMenuBar *menus, const QString &id);
    // Remplit la barre (vidée d'abord) ; les commandes à icône n'en montrent que l'icône (nom dans la bulle)
    // (une commande sans icône reçoit une icône dessinée avec ses initiales ; avecTexte : nom à côté de l'icône)
    static void remplir(QToolBar *barre, QMenuBar *menus, const QStringList &ids,
                        const QStringList &avecTexte = {});
    static QIcon iconeLettres(const QString &texte, const QColor &couleur);

    DialogueBarre(QMenuBar *menus, const QStringList &actuels, const QStringList &defaut, QWidget *parent = nullptr);
    QStringList choisis() const;

private:
    QMenuBar *m_menus;
    QStringList m_defaut;
    QTreeWidget *m_disponibles;
    QListWidget *m_barre;
    void montrer(const QStringList &ids);
    void ajouter();
    void retirer();
    void deplacer(int sens);
};
