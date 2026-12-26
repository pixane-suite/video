#include "veille.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace veille {

static QSet<QString> g_qui;

void empecher(const QString &qui, bool oui)
{
    const bool avant = !g_qui.isEmpty();
    if (oui)
        g_qui.insert(qui);
    else
        g_qui.remove(qui);
    if (avant == !g_qui.isEmpty())
        return;
#ifdef Q_OS_WIN
    SetThreadExecutionState(g_qui.isEmpty() ? ES_CONTINUOUS : ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
#endif
}

bool empechee()
{
    return !g_qui.isEmpty();
}

} // namespace veille
