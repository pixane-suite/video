// Fenêtres d'essai (PIXANE_REGLAGES) : sur l'écran 2, pour laisser l'écran principal libre pendant les essais ; les
// fenêtres ouvertes ensuite (réglages, messages) y vont aussi.
#pragma once

#include <QApplication>
#include <QEvent>
#include <QScreen>
#include <QWidget>

class FiltreEcranEssais : public QObject {
public:
    using QObject::QObject;
    static QScreen *second()
    {
        for (QScreen *e : QGuiApplication::screens())
            if (e != QGuiApplication::primaryScreen())
                return e;
        return nullptr;
    }

protected:
    bool eventFilter(QObject *o, QEvent *ev) override
    {
        if (ev->type() == QEvent::Show && o->isWidgetType()) {
            auto *w = static_cast<QWidget *>(o);
            const Qt::WindowType genre = w->windowType();
            QScreen *e = second();
            if (e && w->isWindow() && (genre == Qt::Window || genre == Qt::Dialog || genre == Qt::Tool)) {
                // place toujours fixée : sinon Windows recentre lui-même un dialogue sur l'écran principal
                QPoint p = w->pos();
                if (!e->geometry().contains(w->frameGeometry().center())) {
                    const QRect z = e->availableGeometry();
                    QRect r(QPoint(), w->size());
                    r.moveCenter(z.center());
                    p = {std::max(z.left(), r.left()), std::max(z.top(), r.top())};
                }
                w->move(p);
            }
        }
        return QObject::eventFilter(o, ev);
    }
};

// l'écran des essais, ou rien : vraie utilisation, un seul écran, ou essai qui choisit lui-même (PIXANE_ESSAI_ECRANS)
inline QScreen *ecranEssais()
{
    if (qEnvironmentVariableIsEmpty("PIXANE_REGLAGES") || qEnvironmentVariableIsSet("PIXANE_ESSAI_ECRANS"))
        return nullptr;
    return FiltreEcranEssais::second();
}

inline void surEcranEssais(QWidget *f)
{
    if (QScreen *e = ecranEssais()) {
        f->move(e->availableGeometry().topLeft());
        qApp->installEventFilter(new FiltreEcranEssais(qApp));
    }
}
