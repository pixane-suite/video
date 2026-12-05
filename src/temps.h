// Affichage du temps : images -> « HH:MM:SS:II » (II = image dans la seconde).
#pragma once

#include <QString>
#include <QStringList>

#include <algorithm>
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

// Temps tapé au clavier -> images (-1 si illisible). « 1:20:05 » = 1 min 20 s image 5 (les parties se lisent depuis
// la droite : image, secondes, minutes, heures) ; chiffres seuls : par deux depuis la droite (« 1000 » = 10 s 00) ;
// « +2:00 » / « -10 » : par rapport à la position actuelle.
inline int lire(QString texte, double ips, int actuelle)
{
    if (ips <= 0)
        ips = 25;
    const int parSeconde = std::max(1, int(std::lround(ips)));
    texte = texte.trimmed();
    int signe = 0;
    if (texte.startsWith(QLatin1Char('+')) || texte.startsWith(QLatin1Char('-'))) {
        signe = texte.startsWith(QLatin1Char('+')) ? 1 : -1;
        texte = texte.mid(1).trimmed();
    }
    if (texte.isEmpty())
        return -1;
    QStringList parties;
    bool separe = false;
    for (QChar c : texte)
        if (!c.isDigit())
            separe = true;
    if (separe) {
        QString t = texte;
        for (QChar &c : t)
            if (!c.isDigit())
                c = QLatin1Char(':');
        parties = t.split(QLatin1Char(':'), Qt::SkipEmptyParts);
    } else {
        for (int fin = int(texte.size()); fin > 0; fin -= 2)
            parties.prepend(texte.mid(std::max(0, fin - 2), fin - std::max(0, fin - 2)));
    }
    if (parties.isEmpty() || parties.size() > 4)
        return -1;
    const long long facteurs[4] = {1, parSeconde, 60LL * parSeconde, 3600LL * parSeconde};
    long long images = 0;
    for (int k = 0; k < parties.size(); ++k) {
        bool ok = false;
        const long long v = parties[parties.size() - 1 - k].toLongLong(&ok);
        if (!ok)
            return -1;
        images += v * facteurs[k];
    }
    if (signe)
        images = actuelle + signe * images;
    return int(std::clamp<long long>(images, 0, 1LL << 30));
}

} // namespace temps
