// Suivre un élément d'une image à l'autre (SAM 2.1 « tiny » de Meta, Apache 2.0, par ONNX Runtime) : montré sur une
// image par un cadre ou des points, retrouvé image par image grâce à une mémoire des images précédentes.
// Les quatre modèles ne contiennent que les calculs ; la mémoire (quelles images, dans quel ordre) est assemblée ici.

#pragma once

#include <opencv2/core.hpp>
#include <onnxruntime_cxx_api.h>

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

struct Suiveur {
    static constexpr int COTE = 1024; // taille des images données au modèle
    using Tableau = std::vector<float>;

    std::unique_ptr<Ort::Session> vision, decodeur, attention, memoire;

    // Ce que le modèle voit d'une image (commun à tous les éléments suivis).
    struct Vue {
        std::vector<Ort::Value> v; // feats0, feats1, feats2, pos0, pos1, pos2
    };
    Vue voir(const cv::Mat &bgr1024);

    struct Souvenir {
        Tableau jetons, positions, pointeur;
    };
    // Un élément : montré sur l'image n° « depart », puis suivi dans un sens (1 ou -1).
    struct Element {
        std::vector<cv::Point2f> points; // fractions de l'image
        std::vector<int32_t> marques;    // 1 = dedans, 0 = dehors, 2 et 3 = coins du cadre
        int depart = 0;
        Souvenir origine;
        std::map<int, Souvenir> recents;
    };
    cv::Mat commencer(Element &e, int numero, Vue &vue); // masque 1024 x 1024 (0 / 255)
    cv::Mat suivre(Element &e, int numero, Vue &vue, int sens);
    // Sans mémoire : l'élément montré par des points ou un cadre sur cette vue seulement.
    cv::Mat decouper(Vue &vue, const std::vector<cv::Point2f> &points, const std::vector<int32_t> &marques);

private:
    struct Decode {
        Tableau fin; // masque 1024 x 1024 (valeurs)
        Tableau pointeur;
        float present = 0;
    };
    Decode decoder(Vue &vue, Tableau &traits, const std::vector<cv::Point2f> &p, std::vector<int32_t> m);
    Souvenir retenir(Vue &vue, Decode &d, bool montre);
};
