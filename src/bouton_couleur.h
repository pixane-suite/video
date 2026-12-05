// Bouton qui montre une couleur (pastille arrondie, damier sous les couleurs transparentes) et ouvre le choix de
// couleur au clic.
#pragma once

#include <QColor>
#include <QPushButton>

class BoutonCouleur : public QPushButton
{
    Q_OBJECT
public:
    explicit BoutonCouleur(const QColor &couleur, QWidget *parent = nullptr, bool transparence = false);
    QColor couleur() const { return m_couleur; }
    void setCouleur(const QColor &c);

signals:
    void couleurChangee(const QColor &c);

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    QColor m_couleur;
    bool m_transparence;
};
