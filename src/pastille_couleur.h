// Pastilles de la barre d'état colorées en entier (Moteur IA, Assistant IA) : gris = pas branché, orange (qui clignote si
// demandé) = en cours, vert = prêt / connecté, rouge = problème. Texte blanc ou noir selon la clarté du fond.
#pragma once

#include "theme.h"

#include <QColor>
#include <QLabel>
#include <QTimer>

namespace pastille {

enum class Etat { Gris, Orange, Vert, Rouge };

inline QString couleur(Etat e)
{
    const theme::Couleurs &c = theme::courantes();
    switch (e) {
    case Etat::Vert:
        return c.vert;
    case Etat::Orange:
        return c.orange;
    case Etat::Rouge:
        return c.rouge;
    default:
        return QStringLiteral("#6B7280"); // gris moyen, lisible en thème clair et sombre
    }
}

// peint le fond retenu (propriété « fond »), plus pâle si « pale »
inline void peindre(QLabel *l)
{
    const QColor f(l->property("fond").toString());
    const QColor affiche = l->property("pale").toBool() ? f.lighter(150) : f;
    // clarté vue par l'œil (l'orange du thème sombre demande un texte noir)
    const bool clair = 0.299 * affiche.redF() + 0.587 * affiche.greenF() + 0.114 * affiche.blueF() > 0.6;
    l->setStyleSheet(QStringLiteral("QLabel { background: %1; color: %2; border-radius: 10px; padding: 2px 10px; }")
                         .arg(affiche.name(), clair ? QStringLiteral("#111111") : QStringLiteral("#FFFFFF")));
}

// fond de la pastille ; clignote : alterne avec une teinte plus pâle toutes les 0,6 s
inline void colorer(QLabel *l, Etat e, bool clignote = false)
{
    auto *minuterie = l->findChild<QTimer *>(QStringLiteral("clignotement"));
    if (!minuterie) {
        minuterie = new QTimer(l);
        minuterie->setObjectName(QStringLiteral("clignotement"));
        minuterie->setInterval(600);
        QObject::connect(minuterie, &QTimer::timeout, l, [l] {
            l->setProperty("pale", !l->property("pale").toBool());
            peindre(l);
        });
    }
    l->setProperty("fond", couleur(e));
    l->setProperty("pale", false);
    if (!clignote)
        minuterie->stop();
    else if (!minuterie->isActive())
        minuterie->start();
    peindre(l);
}

} // namespace pastille
