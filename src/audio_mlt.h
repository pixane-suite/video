// Échantillons d'une image MLT en nombres à virgule entrelacés (-1 à 1), quel que soit le format rendu par le
// lecteur : un WAV donne des entiers 16 bits, une vidéo AAC des nombres à virgule… (pas de filtre de conversion ici).
#pragma once

#include <Mlt.h>

#include <cstdint>
#include <vector>

inline bool sonEnFlottants(Mlt::Frame &f, int frequence, int &canaux, int &echantillons, std::vector<float> &sortie)
{
    mlt_audio_format format = mlt_audio_f32le;
    void *d = f.get_audio(format, frequence, canaux, echantillons);
    if (!d || canaux <= 0 || echantillons <= 0)
        return false;
    const size_t n = size_t(echantillons) * canaux;
    sortie.resize(n);
    switch (format) {
    case mlt_audio_f32le: {
        const auto *s = static_cast<const float *>(d);
        sortie.assign(s, s + n);
        return true;
    }
    case mlt_audio_float: { // plans séparés
        const auto *s = static_cast<const float *>(d);
        for (int i = 0; i < echantillons; ++i)
            for (int c = 0; c < canaux; ++c)
                sortie[size_t(i) * canaux + c] = s[size_t(c) * echantillons + i];
        return true;
    }
    case mlt_audio_s16: {
        const auto *s = static_cast<const int16_t *>(d);
        for (size_t i = 0; i < n; ++i)
            sortie[i] = s[i] / 32768.0f;
        return true;
    }
    case mlt_audio_s32le: {
        const auto *s = static_cast<const int32_t *>(d);
        for (size_t i = 0; i < n; ++i)
            sortie[i] = float(s[i] / 2147483648.0);
        return true;
    }
    case mlt_audio_s32: { // plans séparés
        const auto *s = static_cast<const int32_t *>(d);
        for (int i = 0; i < echantillons; ++i)
            for (int c = 0; c < canaux; ++c)
                sortie[size_t(i) * canaux + c] = float(s[size_t(c) * echantillons + i] / 2147483648.0);
        return true;
    }
    case mlt_audio_u8: {
        const auto *s = static_cast<const uint8_t *>(d);
        for (size_t i = 0; i < n; ++i)
            sortie[i] = (s[i] - 128) / 128.0f;
        return true;
    }
    default:
        return false;
    }
}
