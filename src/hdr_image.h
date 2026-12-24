// Image d'une vidéo HDR lue par l'IA, ramenée en couleurs normales comme dans l'aperçu (voir hdr_normal.h). À inclure
// après les en-têtes de FFmpeg.
#pragma once

#include "hdr_normal.h"

#include <thread>

inline bool estHdr(int courbe) { return courbe == AVCOL_TRC_SMPTE2084 || courbe == AVCOL_TRC_ARIB_STD_B67; }

// « sortie » : RVB ou BVR, 8 bits, l x h. Faux si l'image n'est pas HDR (rien n'est écrit).
inline bool hdrVersNormal(const AVFrame *im, uint8_t *sortie, int pas, int l, int h, bool bvr, int filtre)
{
    if (!estHdr(im->color_trc))
        return false;
    SwsContext *sws = sws_getContext(im->width, im->height, AVPixelFormat(im->format), l, h, AV_PIX_FMT_RGB48LE, filtre, nullptr, nullptr, nullptr);
    if (!sws)
        return false;
    const int *c = sws_getCoefficients(SWS_CS_BT2020);
    sws_setColorspaceDetails(sws, c, im->color_range == AVCOL_RANGE_JPEG, c, 1, 0, 1 << 16, 1 << 16);
    std::vector<uint16_t> t(size_t(l) * h * 3);
    uint8_t *d[1] = {reinterpret_cast<uint8_t *>(t.data())};
    const int lignes[1] = {l * 6};
    sws_scale(sws, im->data, im->linesize, 0, im->height, d, lignes);
    sws_freeContext(sws);
    const CourbesHdr &courbes = CourbesHdr::lui();
    const bool hlg = im->color_trc == AVCOL_TRC_ARIB_STD_B67;
    const int n = std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, 8);
    std::vector<std::thread> fils;
    for (int k = 0; k < n; ++k)
        fils.emplace_back([&, k] {
            for (int y = h * k / n; y < h * (k + 1) / n; ++y) {
                uint8_t *o = sortie + ptrdiff_t(y) * pas;
                courbes.normale(t.data() + size_t(y) * l * 3, 3, o, 3, size_t(l), hlg);
                for (int x = 0; bvr && x < l; ++x)
                    std::swap(o[x * 3], o[x * 3 + 2]);
            }
        });
    for (auto &f : fils)
        f.join();
    return true;
}
