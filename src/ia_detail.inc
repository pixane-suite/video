// Détail réel dans ce que LaMa invente (inclus dans ia_texte.cpp).
//
// LaMa travaille en 512 × 512 : une grande zone est réduite, inventée, puis agrandie, donc floue (pavés, feuillages en
// « aquarelle »). Ici, la forme et la couleur restent celles de LaMa (basses fréquences) ; le petit détail (hautes
// fréquences) est pris dans la vraie image autour : pour chaque point inventé, le carré de vraie image dont les grandes
// formes ressemblent le plus à celles de LaMa à cet endroit, et dont le détail continue celui des voisins (recherche
// PatchMatch de Barnes et al. 2009 : propagation entre voisins et recherche au hasard autour de la meilleure place).
// Pendant la recherche, le détail estimé est la moyenne des carrés qui couvrent chaque point ; à la fin, chaque point
// prend le détail de sa meilleure source (une moyenne l'effacerait). Seul le détail perdu par la réduction est
// remplacé : plus large, des taches cernées apparaissent (essayé sur « Homem de dos2 », pire à l'œil).

namespace detail {

constexpr int RAYON = 5;     // carré de 11 × 11 pixels
constexpr int PAS = 2;       // points comparés : un sur deux (36 par carré)
constexpr int TOURS = 4;

struct Carre {
    int dx[64], dy[64];
    int n = 0;
    Carre()
    {
        for (int y = -RAYON; y <= RAYON; y += PAS)
            for (int x = -RAYON; x <= RAYON; x += PAS)
                dx[n] = x, dy[n] = y, ++n;
    }
};

} // namespace detail

// bgr : image autour (taille quelconque, le contenu du trou ne compte pas) ; trous : 255 = inventé ; guide : ce que
// LaMa a inventé, à la même taille ; reduction : facteur de réduction de LaMa (côté montré / 512). Rend le guide avec
// le détail réel dans le trou (inchangé ailleurs).
static cv::Mat detailReel(const cv::Mat &bgr, const cv::Mat &trous, const cv::Mat &guide, double reduction)
{
    using namespace detail;
    const int L = bgr.cols, H = bgr.rows;
    if (reduction < 1.15 || L < 4 * RAYON || H < 4 * RAYON || cv::countNonZero(trous) == 0)
        return guide.clone();
    // seulement le détail que la réduction de LaMa a perdu : plus large, il faudrait que les carrés recollés aient aussi
    // la même texture moyenne, sinon des taches cernées apparaissent (essayé : pire à l'œil)
    const double sigma = std::max(1.0, 0.6 * reduction);
    cv::Mat I, B, G, D;
    bgr.convertTo(I, CV_32FC3);
    cv::GaussianBlur(I, B, cv::Size(0, 0), sigma);
    D = I - B; // détail de la vraie image
    guide.convertTo(G, CV_32FC3);
    cv::GaussianBlur(G, G, cv::Size(0, 0), sigma);
    const cv::Mat trou = trous > 0;
    // à comparer : grandes formes (LaMa dans le trou, vraie image ailleurs) et détail (estimé dans le trou)
    cv::Mat formes = B.clone(), estime = D.clone();
    G.copyTo(formes, trou);
    estime.setTo(cv::Scalar::all(0), trou);
    // sources : carrés entièrement hors du trou
    cv::Mat libre;
    cv::erode(trou == 0, libre, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(2 * RAYON + 3, 2 * RAYON + 3)));
    libre.rowRange(0, RAYON + 1).setTo(0);
    libre.rowRange(H - RAYON - 1, H).setTo(0);
    libre.colRange(0, RAYON + 1).setTo(0);
    libre.colRange(L - RAYON - 1, L).setTo(0);
    std::vector<cv::Point> sources;
    cv::findNonZero(libre, sources);
    std::vector<cv::Point> cibles;
    cv::findNonZero(trou, cibles);
    if (sources.size() < 50)
        return guide.clone();

    const Carre c;
    cv::Mat place(H, L, CV_32SC2, cv::Scalar(-1, -1)), ecart(H, L, CV_32F, cv::Scalar(FLT_MAX));
    auto distance = [&](cv::Point p, cv::Point s, float borne, bool avecDetail) {
        float d = 0;
        for (int k = 0; k < c.n; ++k) {
            const int px = p.x + c.dx[k], py = p.y + c.dy[k];
            if (px < 0 || py < 0 || px >= L || py >= H)
                continue;
            const cv::Vec3f &a = formes.at<cv::Vec3f>(py, px), &b = B.at<cv::Vec3f>(s.y + c.dy[k], s.x + c.dx[k]);
            const cv::Vec3f e = a - b;
            d += e.dot(e);
            if (avecDetail) {
                const cv::Vec3f f2 = estime.at<cv::Vec3f>(py, px) - D.at<cv::Vec3f>(s.y + c.dy[k], s.x + c.dx[k]);
                d += 0.5f * f2.dot(f2);
            }
            if (d >= borne)
                return d;
        }
        return d;
    };
    cv::RNG hasard(0x5049584E); // toujours le même résultat
    const int rayonMax = std::max(L, H);
    for (int tour = 0; tour < TOURS; ++tour) {
        const bool detailConnu = true; // hors du trou, le vrai détail est connu dès le départ
        for (cv::Point p : cibles) { // départ : au hasard, ou la place gardée
            cv::Vec2i &pl = place.at<cv::Vec2i>(p);
            if (pl[0] < 0) {
                const cv::Point s = sources[size_t(hasard.uniform(0, int(sources.size())))];
                pl = cv::Vec2i(s.x, s.y);
            }
            ecart.at<float>(p) = distance(p, cv::Point(pl[0], pl[1]), FLT_MAX, detailConnu);
        }
        const bool endroit = tour % 2 == 0;
        const int d = endroit ? 1 : -1;
        for (size_t i = 0; i < cibles.size(); ++i) {
            const cv::Point p = cibles[endroit ? i : cibles.size() - 1 - i];
            cv::Vec2i &pl = place.at<cv::Vec2i>(p);
            float &meilleur = ecart.at<float>(p);
            auto essayer = [&](int sx, int sy) {
                if (sx < 0 || sy < 0 || sx >= L || sy >= H || !libre.at<uint8_t>(sy, sx))
                    return;
                const float e = distance(p, cv::Point(sx, sy), meilleur, detailConnu);
                if (e < meilleur) {
                    meilleur = e;
                    pl = cv::Vec2i(sx, sy);
                }
            };
            // propagation : la place du voisin déjà vu, décalée d'un pixel
            for (const cv::Point v : {cv::Point(-d, 0), cv::Point(0, -d)}) {
                const cv::Point q = p + v;
                if (q.x < 0 || q.y < 0 || q.x >= L || q.y >= H || !trou.at<uint8_t>(q))
                    continue;
                const cv::Vec2i &ql = place.at<cv::Vec2i>(q);
                essayer(ql[0] - v.x, ql[1] - v.y);
            }
            // recherche au hasard autour de la meilleure place, de plus en plus près
            for (int r = rayonMax; r >= 1; r /= 2)
                essayer(pl[0] + hasard.uniform(-r, r + 1), pl[1] + hasard.uniform(-r, r + 1));
        }
        // détail estimé : moyenne des carrés qui couvrent chaque point
        cv::Mat somme = cv::Mat::zeros(H, L, CV_32FC3), poids = cv::Mat::zeros(H, L, CV_32F);
        for (cv::Point q : cibles) {
            const cv::Vec2i &ql = place.at<cv::Vec2i>(q);
            for (int y = -RAYON; y <= RAYON; ++y)
                for (int x = -RAYON; x <= RAYON; ++x) {
                    const int px = q.x + x, py = q.y + y;
                    if (px < 0 || py < 0 || px >= L || py >= H || !trou.at<uint8_t>(py, px))
                        continue;
                    somme.at<cv::Vec3f>(py, px) += D.at<cv::Vec3f>(ql[1] + y, ql[0] + x);
                    poids.at<float>(py, px) += 1;
                }
        }
        for (cv::Point p : cibles)
            if (const float w = poids.at<float>(p); w > 0)
                estime.at<cv::Vec3f>(p) = somme.at<cv::Vec3f>(p) * (1 / w);
    }
    // grandes formes de LaMa + détail réel de la meilleure source de chaque point (une moyenne l'effacerait)
    for (cv::Point p : cibles) {
        const cv::Vec2i &pl = place.at<cv::Vec2i>(p);
        estime.at<cv::Vec3f>(p) = D.at<cv::Vec3f>(pl[1], pl[0]);
    }
    cv::Mat r = G + estime, sortie;
    r.convertTo(sortie, CV_8UC3);
    cv::Mat resultat = guide.clone();
    sortie.copyTo(resultat, trou);
    return resultat;
}
