// Fenêtres d'essai (PIXANE_REGLAGES) : sur l'écran 2, pour laisser l'écran principal libre pendant les essais.
#pragma once

#include <QGuiApplication>
#include <QScreen>
#include <QWidget>

inline void surEcranEssais(QWidget *f)
{
    if (qEnvironmentVariableIsEmpty("PIXANE_REGLAGES") || qEnvironmentVariableIsSet("PIXANE_ESSAI_ECRANS"))
        return;
    for (QScreen *e : QGuiApplication::screens())
        if (e != QGuiApplication::primaryScreen()) {
            f->move(e->availableGeometry().topLeft());
            return;
        }
}
