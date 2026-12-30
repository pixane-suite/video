// Cartes du panneau PROPRIÉTÉS (même présentation dans toute la Suite) : un sujet par carte, une seule ouverte à la fois ;
// dans une carte à liste (effets, masques, animations), une ligne par élément, repliée tant qu'on ne la choisit pas.
#pragma once

#include <QCheckBox>
#include <QFrame>
#include <QGroupBox>

#include <functional>

class QFormLayout;
class QHBoxLayout;
class QLabel;
class QVBoxLayout;

class CarteProp : public QFrame
{
public:
    CarteProp(const QString &id, const QString &titre, const QString &icone, const QString &resume, QWidget *parent = nullptr);
    const QString id;
    QVBoxLayout *pile() const { return m_pile; }
    QString titre() const { return m_nom; }
    void ouvrir(bool oui);
    bool ouverte() const { return m_ouverte; }
    void setResume(const QString &t);
    void setModifiee(bool oui);              // point de couleur : quelque chose n'est plus d'origine
    std::function<void()> clic;

private:
    QString m_nom;
    bool m_ouverte = false;
    QWidget *m_corps;
    QVBoxLayout *m_pile;
    QLabel *m_resume, *m_point;
};

// un effet, un masque, une animation : son nom sur une ligne, ses réglages dessous quand elle est ouverte
class LigneProp : public QGroupBox
{
public:
    explicit LigneProp(const QString &titre, QWidget *parent = nullptr);
    QFormLayout *form() const { return m_form; }
    void ouvrir(bool oui);
    bool ouverte() const { return m_ouverte; }
    void ajouterBouton(QWidget *w);          // à droite du nom
    void permettreOrdre(const std::function<void(int)> &deplacer);   // poignée : tirer change la place dans la liste
    std::function<void()> clic;

private:
    friend class Poignee;
    QList<LigneProp *> soeurs() const;
    bool m_ouverte = false;
    QWidget *m_corps;
    QLabel *m_fleche;
    QHBoxLayout *m_haut;
    QFormLayout *m_form;
};

// case à cocher dessinée comme un œil : montrer / cacher
class OeilProp : public QCheckBox
{
public:
    explicit OeilProp(QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    bool hitButton(const QPoint &) const override { return true; }
    void paintEvent(QPaintEvent *) override;
};
