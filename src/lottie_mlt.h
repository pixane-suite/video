// Animations Lottie dans MLT (voir lottie_mlt.cpp).
#pragma once

#include <framework/mlt_types.h>

// le lecteur « pixane_lottie » (déclaré à MLT avec les filtres, voir filtres_pixane.cpp)
mlt_producer lottieInit(mlt_profile profile, mlt_service_type type, const char *id, const void *arg);
bool estLottie(const char *chemin); // un .json qui est bien une animation Lottie
