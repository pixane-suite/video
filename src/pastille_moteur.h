// Pastille « Moteur IA » de la barre d'état (comme dans Pixane Photo).
#pragma once

#include "moteur_ia.h"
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
        const theme::Couleurs &c = theme::courantes();
        const QString e = moteuria::Moteur::instance().etatCourant();
        QString couleur = c.orange, texte, aide;
        if (e == QLatin1String("pret")) {
            couleur = c.vert;
            texte = tr("prêt");
            aide = tr("Le moteur IA de la Suite Pixane est ouvert, avec Flux Fill.");
        } else if (e == QLatin1String("demarrage")) {
            texte = tr("démarrage…");
            aide = tr("Le moteur IA démarre (jusqu'à quelques minutes).");
        } else if (e == QLatin1String("veille")) {
            couleur = c.discret;
            texte = tr("en veille");
            aide = tr("Le moteur IA est installé ; il démarre tout seul quand une fonction en a besoin, et s'arrête quand "
                      "Pixane Video se ferme.");
        } else if (e == QLatin1String("incomplet")) {
            couleur = c.rouge;
            texte = tr("sans Flux Fill");
            aide = tr("Le moteur IA est ouvert, mais Flux Fill n'y est pas : cliquez pour l'ajouter.");
        } else {
            couleur = c.rouge;
            texte = tr("pas installé");
            aide = tr("Le moteur IA de la Suite Pixane n'est pas installé : cliquez pour l'installer.");
        }
        setText(QStringLiteral("<span style=\"color:%1\">●</span>&nbsp; %2").arg(couleur, tr("Moteur IA : %1").arg(texte)));
        setToolTip(aide);
        setCursor(e == QLatin1String("absent") || e == QLatin1String("incomplet") ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }

signals:
    void clic();

protected:
    void mousePressEvent(QMouseEvent *) override { emit clic(); }
    void changeEvent(QEvent *ev) override
    {
        QLabel::changeEvent(ev);
        if (ev->type() == QEvent::PaletteChange || ev->type() == QEvent::StyleChange)
            peindre();
    }
};
