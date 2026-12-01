#include "ia_suivi.h"

#include <array>
#include <cmath>
#include <cstdlib>

#include "suivi_constantes.inc"

namespace {

constexpr int GRILLE = 64, CANAUX = 256, MEMOIRE = 64, JETONS = GRILLE * GRILLE;
constexpr int IMAGES = 7; // images gardées en mémoire (celle montrée + 6)
constexpr int POINTEURS = 16;

const float *reels(const uint32_t *t)
{
    return reinterpret_cast<const float *>(t);
}

const Ort::MemoryInfo &memoireVive()
{
    static const Ort::MemoryInfo m = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    return m;
}

Ort::Value tenseur(std::vector<float> &v, const std::vector<int64_t> &forme)
{
    return Ort::Value::CreateTensor<float>(memoireVive(), v.data(), v.size(), forme.data(), forme.size());
}

std::vector<Ort::Value> lancer(Ort::Session &s, const std::vector<const char *> &noms, std::vector<Ort::Value> &entrees,
                               const std::vector<const char *> &sorties)
{
    return s.Run(Ort::RunOptions{nullptr}, noms.data(), entrees.data(), entrees.size(), sorties.data(), sorties.size());
}

std::vector<float> copie(const Ort::Value &v)
{
    const float *p = v.GetTensorData<float>();
    return {p, p + v.GetTensorTypeAndShapeInfo().GetElementCount()};
}

// Un résultat déjà calculé, redonné en entrée sans copie.
Ort::Value partage(Ort::Value &v)
{
    const auto info = v.GetTensorTypeAndShapeInfo();
    const auto forme = info.GetShape();
    return Ort::Value::CreateTensor<float>(memoireVive(), v.GetTensorMutableData<float>(), info.GetElementCount(),
                                           forme.data(), forme.size());
}

// Place dans le temps d'un pointeur (écart en images) : sinus et cosinus, puis projection 256 -> 64.
void placeTemps(float ecart, float *sortie)
{
    const float x = ecart / float(POINTEURS - 1);
    float pe[CANAUX];
    for (int i = 0; i < CANAUX / 2; ++i) {
        const float d = x / std::pow(10000.0f, 2.0f * float(i / 2) / float(CANAUX / 2));
        pe[i] = std::sin(d);
        pe[i + CANAUX / 2] = std::cos(d);
    }
    const float *poids = reels(PROJ_POIDS), *biais = reels(PROJ_BIAIS);
    for (int j = 0; j < MEMOIRE; ++j) {
        float s = biais[j];
        for (int i = 0; i < CANAUX; ++i)
            s += poids[j * CANAUX + i] * pe[i];
        sortie[j] = s;
    }
}

cv::Mat enMasque(std::vector<float> &fin, float present)
{
    cv::Mat m = cv::Mat::zeros(Suiveur::COTE, Suiveur::COTE, CV_8U);
    if (present > 0)
        m = cv::Mat(Suiveur::COTE, Suiveur::COTE, CV_32F, fin.data()) > 0;
    return m;
}

} // namespace

Suiveur::Vue Suiveur::voir(const cv::Mat &bgr)
{
    static const float moy[3] = {0.485f, 0.456f, 0.406f}, ect[3] = {0.229f, 0.224f, 0.225f};
    const size_t plan = size_t(COTE) * COTE;
    Tableau x(3 * plan);
    for (int y = 0; y < COTE; ++y) {
        const uint8_t *p = bgr.ptr<uint8_t>(y);
        for (int xx = 0; xx < COTE; ++xx)
            for (int c = 0; c < 3; ++c) // BGR -> RGB
                x[c * plan + size_t(y) * COTE + xx] = (p[xx * 3 + 2 - c] / 255.0f - moy[c]) / ect[c];
    }
    std::vector<Ort::Value> e;
    e.push_back(tenseur(x, {1, 3, COTE, COTE}));
    Vue r;
    r.v = lancer(*vision, {"pixel_values"}, e, {"feats0", "feats1", "feats2", "pos2"});
    return r;
}

Suiveur::Decode Suiveur::decoder(Vue &vue, Tableau &traits, const std::vector<cv::Point2f> &p, std::vector<int32_t> m)
{
    Tableau pts;
    for (const cv::Point2f &q : p) {
        pts.push_back(q.x * COTE);
        pts.push_back(q.y * COTE);
    }
    const std::array<int64_t, 3> formeM{1, 1, int64_t(m.size())};
    std::vector<Ort::Value> e;
    e.push_back(partage(vue.v[0]));
    e.push_back(partage(vue.v[1]));
    e.push_back(tenseur(traits, {1, CANAUX, GRILLE, GRILLE}));
    e.push_back(tenseur(pts, {1, 1, int64_t(p.size()), 2}));
    e.push_back(Ort::Value::CreateTensor<int32_t>(memoireVive(), m.data(), m.size(), formeM.data(), 3));
    auto r = lancer(*decodeur, {"feats0", "feats1", "feats2", "input_points", "input_labels"}, e,
                    {"high_res_masks", "object_pointer", "object_score_logits"});
    Decode d;
    d.fin = copie(r[0]);
    d.pointeur = copie(r[1]);
    d.present = r[2].GetTensorData<float>()[0];
    return d;
}

Suiveur::Souvenir Suiveur::retenir(Vue &vue, Decode &d, bool montre)
{
    Tableau present{d.present};
    bool points[1] = {montre};
    const int64_t un = 1;
    std::vector<Ort::Value> e;
    e.push_back(partage(vue.v[2]));
    e.push_back(tenseur(d.fin, {1, 1, COTE, COTE}));
    e.push_back(tenseur(present, {1, 1}));
    e.push_back(Ort::Value::CreateTensor<bool>(memoireVive(), points, 1, &un, 1));
    auto r = lancer(*memoire, {"vision_features", "pred_masks_high_res", "object_score_logits", "is_mask_from_pts"}, e,
                    {"memory_tokens", "memory_pos_enc"});
    return {copie(r[0]), copie(r[1]), d.pointeur};
}

cv::Mat Suiveur::commencer(Element &e, int numero, Vue &vue)
{
    Tableau traits = copie(vue.v[2]);
    const float *sans = reels(SANS_MEMOIRE);
    for (int c = 0; c < CANAUX; ++c)
        for (int i = 0; i < JETONS; ++i)
            traits[size_t(c) * JETONS + i] += sans[c];
    Decode d = decoder(vue, traits, e.points, e.marques);
    e.depart = numero;
    e.recents.clear();
    e.origine = retenir(vue, d, true);
    return enMasque(d.fin, d.present);
}

cv::Mat Suiveur::decouper(Vue &vue, const std::vector<cv::Point2f> &points, const std::vector<int32_t> &marques)
{
    Tableau traits = copie(vue.v[2]);
    const float *sans = reels(SANS_MEMOIRE);
    for (int c = 0; c < CANAUX; ++c)
        for (int i = 0; i < JETONS; ++i)
            traits[size_t(c) * JETONS + i] += sans[c];
    Decode d = decoder(vue, traits, points, marques);
    return enMasque(d.fin, d.present);
}

cv::Mat Suiveur::suivre(Element &e, int numero, Vue &vue, int sens)
{
    Tableau mem, pos, ptr, ptrPos;
    auto ajouter = [&](const Souvenir &s, int rang) {
        mem.insert(mem.end(), s.jetons.begin(), s.jetons.end());
        const size_t debut = pos.size();
        pos.insert(pos.end(), s.positions.begin(), s.positions.end());
        const float *t = reels(TEMPS_MEMOIRE) + rang * MEMOIRE;
        for (size_t i = debut; i < pos.size(); ++i)
            pos[i] += t[(i - debut) % MEMOIRE];
    };
    auto ajouterPointeur = [&](const Souvenir &s, int ecart) {
        ptr.insert(ptr.end(), s.pointeur.begin(), s.pointeur.end()); // 256 = 4 jetons de 64
        float p[MEMOIRE];
        placeTemps(float(ecart), p);
        for (int k = 0; k < CANAUX / MEMOIRE; ++k)
            ptrPos.insert(ptrPos.end(), p, p + MEMOIRE);
    };
    ajouter(e.origine, IMAGES - 1);
    for (int k = IMAGES - 1; k > 0; --k)
        if (auto it = e.recents.find(numero - sens * k); it != e.recents.end())
            ajouter(it->second, k - 1);
    ajouterPointeur(e.origine, std::abs(numero - e.depart));
    for (int k = 1; k < POINTEURS; ++k)
        if (auto it = e.recents.find(numero - sens * k); it != e.recents.end())
            ajouterPointeur(it->second, k);

    auto enJetons = [](const Ort::Value &v) { // 1, 256, 64, 64 -> 4096, 1, 256
        const float *s = v.GetTensorData<float>();
        Tableau r(size_t(JETONS) * CANAUX);
        for (int c = 0; c < CANAUX; ++c)
            for (int i = 0; i < JETONS; ++i)
                r[size_t(i) * CANAUX + c] = s[size_t(c) * JETONS + i];
        return r;
    };
    Tableau vf = enJetons(vue.v[2]), vp = enJetons(vue.v[3]);
    std::vector<Ort::Value> x;
    x.push_back(tenseur(vf, {JETONS, 1, CANAUX}));
    x.push_back(tenseur(vp, {JETONS, 1, CANAUX}));
    x.push_back(tenseur(mem, {int64_t(mem.size() / MEMOIRE), 1, MEMOIRE}));
    x.push_back(tenseur(pos, {int64_t(pos.size() / MEMOIRE), 1, MEMOIRE}));
    x.push_back(tenseur(ptr, {int64_t(ptr.size() / MEMOIRE), 1, MEMOIRE}));
    x.push_back(tenseur(ptrPos, {int64_t(ptrPos.size() / MEMOIRE), 1, MEMOIRE}));
    auto r = lancer(*attention,
                    {"current_vision_features", "current_vision_position_embeddings", "spatial_memory",
                     "spatial_memory_position_embeddings", "pointer_memory", "pointer_memory_position_embeddings"},
                    x, {"conditioned_features"});
    const float *c = r[0].GetTensorData<float>();
    Tableau traits(size_t(JETONS) * CANAUX);
    for (int i = 0; i < JETONS; ++i)
        for (int k = 0; k < CANAUX; ++k)
            traits[size_t(k) * JETONS + i] = c[size_t(i) * CANAUX + k];
    Decode d = decoder(vue, traits, {{0.f, 0.f}}, {-1});
    e.recents[numero] = retenir(vue, d, false);
    e.recents.erase(numero - sens * POINTEURS);
    return enMasque(d.fin, d.present);
}
