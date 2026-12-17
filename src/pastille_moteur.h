// Pastille « Moteur IA » de la barre d'état (comme dans Pixane Photo).
#pragma once

#include "moteur_ia.h"
#include "pastille_couleur.h"
#include "theme.h"

#include <QEvent>
#include <QLabel>

// pastille « Moteur IA » de la barre d'état
class PastilleMoteur : public QLabel
{
    Q_OBJECT
public:
    using QLabel::QLabel;
    void peindre()
    {
        if (m_enCours) // setStyleSheet ci-dessous renvoie un StyleChange : pas de boucle
            return;
        m_enCours = true;
        const QString e = moteuria::Moteur::instance().etatCourant();
        pastille::Etat etat = pastille::Etat::Orange;
        QString texte, aide;
        if (e == QLatin1String("pret")) {
            etat = pastille::Etat::Vert;
            texte = tr("prêt");
            aide = tr("Le moteur IA de la Suite Pixane est ouvert, avec Flux Fill.");
        } else if (e == QLatin1String("demarrage")) {
            texte = tr("démarrage…");
            aide = tr("Le moteur IA démarre (jusqu'à quelques minutes).");
        } else if (e == QLatin1String("veille")) {
            etat = pastille::Etat::Gris;
            texte = tr("en veille");
            aide = tr("Le moteur IA est installé ; il démarre tout seul quand une fonction en a besoin, et s'arrête quand "
                      "Pixane Video se ferme.");
        } else if (e == QLatin1String("incomplet")) {
            etat = pastille::Etat::Rouge;
            texte = tr("sans Flux Fill");
            aide = tr("Le moteur IA est ouvert, mais Flux Fill n'y est pas : cliquez pour l'ajouter.");
        } else {
            etat = pastille::Etat::Rouge;
            texte = tr("pas installé");
            aide = tr("Le moteur IA de la Suite Pixane n'est pas installé : cliquez pour l'installer.");
        }
        setText(tr("Moteur IA : %1").arg(texte));
        pastille::colorer(this, etat, e == QLatin1String("demarrage")); // orange qui clignote pendant le démarrage
        setToolTip(aide);
        setCursor(e == QLatin1String("absent") || e == QLatin1String("incomplet") ? Qt::PointingHandCursor : Qt::ArrowCursor);
        m_enCours = false;
    }

signals:
    void clic();

private:
    bool m_enCours = false;

protected:
    void mousePressEvent(QMouseEvent *) override { emit clic(); }
    void changeEvent(QEvent *ev) override
    {
        QLabel::changeEvent(ev);
        if (ev->type() == QEvent::PaletteChange || ev->type() == QEvent::StyleChange)
            peindre();
    }
};
