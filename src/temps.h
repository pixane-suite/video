// Affichage du temps : images -> « HH:MM:SS:II » (II = image dans la seconde).
#pragma once

#include <QString>
#include <cmath>

namespace temps {

inline QString code(int images, double ips)
{
    if (ips <= 0)
        ips = 25;
    const int parSeconde = std::max(1, int(std::lround(ips)));
    if (images < 0)
        images = 0;
    const int i = images % parSeconde;
    const long long secondes = images / parSeconde;
    return QStringLiteral("%1:%2:%3:%4")
        .arg(secondes / 3600, 2, 10, QLatin1Char('0'))
        .arg((secondes / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(secondes % 60, 2, 10, QLatin1Char('0'))
        .arg(i, 2, 10, QLatin1Char('0'));
}

} // namespace temps
