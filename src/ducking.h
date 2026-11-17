// Ducking : la musique baisse toute seule pendant que quelqu'un parle. Les moments de parole sont trouvés sur les
// clips d'une piste (la voix) ; la musique reçoit des points de volume (visibles, retouchables, annulables).
#pragma once

#include "moteur.h"

#include <QMap>
#include <QPoint>
#include <QVector>

#include <atomic>
#include <functional>

namespace ducking {

// Moments où l'on entend la voix, en images de la ligne de temps : x = début, y = fin (première image après).
// Silences de moins de 0,6 s comblés, sons de moins de 0,15 s ignorés.
QVector<QPoint> zonesVoix(const QVector<ClipPose> &clipsVoix, double ips, const std::atomic_bool &arret,
                          const std::function<void(double)> &avancement = {});

// Points de volume du clip de musique : son volume actuel, baissé de « reduction » dB pendant les zones, avec une
// descente de « descente » images avant la voix et une remontée de « remontee » images après.
QMap<int, double> pointsBaisses(const ClipPose &musique, const QVector<QPoint> &zones, double reduction, int descente,
                                int remontee);

} // namespace ducking
