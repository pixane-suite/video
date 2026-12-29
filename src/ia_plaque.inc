// Grand élément immobile sur un plan (presque) fixe : un monument, une affiche, une voiture garée (29/12/2026).
// Rien du décor derrière lui n'est visible dans aucune image : le deviner image par image donne une bouillie qui change.
// Ici, une seule image est redessinée, puis posée sur tout le plan :
//   1. médiane du plan, images recalées : ce qui passe (voitures, gens) disparaît ;
//   2. contour de l'élément (suivi SAM, sinon les zones), élargi ;
//   3. LaMa invente le décor de cette image, une fois (il prolonge le ciel, l'horizon, les lignes) ; Flux Fill, si le
//      moteur IA l'a, l'affine à partir de là (sans ce départ, il redessine un autre monument dans le trou) ; couleurs
//      recalées sur celles du bord. Aucune phrase : elle ne vaudrait que pour une vidéo, seul compte ce qui entoure ;
//   4. pour chaque image : le décor redessiné, à la place et dans la lumière du moment, et par-dessus ce qui passait
//      vraiment devant l'élément. Un véhicule flou est à moitié transparent : la part de l'élément vue au travers est
//      mesurée par son relief retrouvé dans l'image, puis remplacée par celle du décor.
// Refusé (la méthode habituelle prend la suite) : caméra qui bouge, élément petit ou qui se déplace, décor visible avant
// ou après. Demandé par « plaque=<port|modèle|gguf ou complet|force> » (« plaque=- » : LaMa seul) et, pour un cadre qui reste en
// place, « contour=<dossier des modèles>|<seconde>|<fichier .masques> ».

namespace plaque {

constexpr double FORCE_PLAQUE = 0.5; // part redessinée par Flux Fill : assez pour la netteté ; à 0,65 il ajoute des objets (colonne, lampadaires)

static cv::Mat pente(const cv::Mat &x, double a, double b) // 0 sous a, 1 au-dessus de b, en douceur
{
    cv::Mat t;
    x.convertTo(t, CV_32F, 1.0 / (b - a), -a / (b - a));
    t = cv::max(cv::min(t, 1.0), 0.0);
    return t.mul(t).mul(3.0 - 2.0 * t);
}

static cv::Mat flou(const cv::Mat &x, double sigma)
{
    // grand flou : sur une image réduite (même résultat, bien plus rapide)
    if (sigma < 6) {
        cv::Mat r;
        cv::GaussianBlur(x, r, cv::Size(0, 0), sigma);
        return r;
    }
    const int k = int(std::clamp(sigma / 3.0, 2.0, 8.0));
    cv::Mat p, r;
    cv::resize(x, p, cv::Size(std::max(1, x.cols / k), std::max(1, x.rows / k)), 0, 0, cv::INTER_AREA);
    cv::GaussianBlur(p, p, cv::Size(0, 0), sigma / k);
    cv::resize(p, r, x.size(), 0, 0, cv::INTER_LINEAR);
    return r;
}

static cv::Mat trois(const cv::Mat &m)
{
    cv::Mat r;
    cv::merge(std::vector<cv::Mat>{m, m, m}, r);
    return r;
}

static cv::Mat ecartMax(const cv::Mat &a, const cv::Mat &b) // plus grand écart des trois couleurs
{
    cv::Mat d;
    cv::absdiff(a, b, d);
    std::vector<cv::Mat> c;
    cv::split(d, c);
    return cv::max(cv::max(c[0], c[1]), c[2]);
}

static cv::Mat grisPetit(const cv::Mat &bgr, cv::Size t)
{
    cv::Mat p, g;
    cv::resize(bgr, p, t, 0, 0, cv::INTER_AREA);
    cv::cvtColor(p, g, cv::COLOR_BGR2GRAY);
    return g;
}

// W : place du modèle dans l'image (affine) ; false si les deux ne se ressemblent pas
static bool recaler(const cv::Mat &modele, const cv::Mat &image, cv::Mat &W)
{
    try {
        return cv::findTransformECC(modele, image, W, cv::MOTION_AFFINE,
                                    cv::TermCriteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 40, 1e-5), cv::noArray(), 5)
               > 0.5;
    } catch (const cv::Exception &) {
        return false;
    }
}

// Un gros véhicule qui passe attire le calage à lui, et tout le décor ajouté tressaute. Pour chaque image : son calage, ou celui
// de ses voisines s'il place le décor au moins aussi bien (moitié la mieux placée des détails : le véhicule ne compte pas).
class Calages {
public:
    explicit Calages(const cv::Mat &modele) : m_modele(modele)
    {
        cv::Mat x, y;
        cv::Sobel(modele, x, CV_32F, 1, 0);
        cv::Sobel(modele, y, CV_32F, 0, 1);
        cv::magnitude(x, y, x);
        m_details = x > 60;
        m_details.row(0).setTo(0);
        if (cv::countNonZero(m_details) < 200)
            m_details.release();
    }
    void ajouter(const cv::Mat &image, const cv::Mat &W)
    {
        m_images.push_back(image);
        m_W.push_back(W.clone());
    }
    std::vector<cv::Mat> assurer(int voisines) const
    {
        std::vector<cv::Mat> r;
        const int N = int(m_W.size());
        for (int n = 0; n < N; ++n) {
            cv::Mat milieu(2, 3, CV_32F);
            for (int i = 0; i < 6; ++i) {
                std::vector<float> t;
                for (int j = std::max(0, n - voisines); j <= std::min(N - 1, n + voisines); ++j)
                    t.push_back(m_W[size_t(j)].at<float>(i / 3, i % 3));
                std::nth_element(t.begin(), t.begin() + t.size() / 2, t.end());
                milieu.at<float>(i / 3, i % 3) = t[t.size() / 2];
            }
            const bool voisin = !m_details.empty() && ecart(m_images[size_t(n)], milieu) <= 1.02 * ecart(m_images[size_t(n)], m_W[size_t(n)]) + 0.02;
            r.push_back(voisin ? milieu : m_W[size_t(n)]);
        }
        return r;
    }

private:
    double ecart(const cv::Mat &image, const cv::Mat &W) const
    {
        cv::Mat a, b, x;
        image.convertTo(a, CV_32F);
        cv::warpAffine(a, x, W, m_modele.size(), cv::INTER_LINEAR | cv::WARP_INVERSE_MAP, cv::BORDER_REPLICATE);
        m_modele.convertTo(b, CV_32F);
        x = cv::abs(x - b);
        std::vector<float> t;
        for (int y = 0; y < x.rows; ++y)
            for (int c = 0; c < x.cols; ++c)
                if (m_details.at<uchar>(y, c))
                    t.push_back(x.at<float>(y, c));
        std::sort(t.begin(), t.end());
        double s = 0;
        for (size_t i = 0; i < t.size() / 2; ++i)
            s += t[i];
        return s / double(std::max<size_t>(1, t.size() / 2));
    }
    cv::Mat m_modele, m_details;
    std::vector<cv::Mat> m_images, m_W;
};

// même transformation, pour la partie « r » d'une image f fois plus grande
static cv::Mat agrandie(const cv::Mat &W, double f)
{
    cv::Mat M;
    W.convertTo(M, CV_64F);
    M.at<double>(0, 2) *= f;
    M.at<double>(1, 2) *= f;
    return M;
}

static double deplacement(const cv::Mat &W, cv::Size t) // plus grand déplacement d'un coin
{
    double m = 0;
    for (const cv::Point2d &p : {cv::Point2d(0, 0), cv::Point2d(t.width, 0), cv::Point2d(0, t.height), cv::Point2d(t.width, t.height)}) {
        const double x = W.at<float>(0, 0) * p.x + W.at<float>(0, 1) * p.y + W.at<float>(0, 2) - p.x;
        const double y = W.at<float>(1, 0) * p.x + W.at<float>(1, 1) * p.y + W.at<float>(1, 2) - p.y;
        m = std::max(m, std::hypot(x, y));
    }
    return m;
}

// décor uni (ciel, mur, eau calme) : 1 ; feuillage, façades : 0
static cv::Mat uni(const cv::Mat &q, double k)
{
    // un trait isolé dans le ciel (traînée d'avion, fil) reste du décor uni ; feuillage et façades, serrés, n'en sont pas
    cv::Mat gris, haut, bas;
    cv::cvtColor(q, gris, cv::COLOR_BGR2GRAY);
    const int c = 2 * int(15 * k) + 1;
    const cv::Mat rond = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(c, c));
    cv::morphologyEx(gris, bas, cv::MORPH_OPEN, rond);   // sans les traits clairs
    cv::morphologyEx(gris, haut, cv::MORPH_CLOSE, rond); // sans les traits sombres
    const cv::Mat clair = cv::abs(bas - flou(bas, 9 * k)), sombre = haut - gris;
    return 1.0 - pente(flou(clair + sombre, 12 * k), 3, 7);
}

// Parties unies qui sont du ciel (ou un fond de studio) : elles touchent le haut de l'image, ou se voient à travers
// l'élément (sous une voûte) et sont aussi claires. Un haut d'image sombre (arbres, nuit) ne compte pas. Une piste, une route, une pelouse n'en sont pas : leur grain et leurs lignes
// peintes ne bougent pas, un raccord large et des traits recalculés s'y verraient.
static void cielSeul(const cv::Mat &q, cv::Mat &calme, const cv::Rect &element, double k)
{
    cv::Mat gris, lieux, chiffres, centres, r = cv::Mat::zeros(calme.size(), CV_8U);
    cv::cvtColor(q, gris, cv::COLOR_BGR2GRAY);
    const int n = cv::connectedComponentsWithStats(cv::Mat(calme > 0.5), lieux, chiffres, centres);
    std::vector<char> garde(static_cast<size_t>(n), 0);
    std::vector<double> clarte(static_cast<size_t>(n), 0.0);
    double somme = 0, aire = 0;
    for (int i = 1; i < n; ++i) {
        const int a = chiffres.at<int>(i, cv::CC_STAT_AREA);
        if (a < 400 * k * k)
            continue;
        const cv::Rect o(chiffres.at<int>(i, cv::CC_STAT_LEFT), chiffres.at<int>(i, cv::CC_STAT_TOP), chiffres.at<int>(i, cv::CC_STAT_WIDTH),
                         chiffres.at<int>(i, cv::CC_STAT_HEIGHT));
        clarte[size_t(i)] = cv::mean(gris(o), lieux(o) == i)[0];
        if (o.y <= 12 * k && a > 0.01 * calme.total() && clarte[size_t(i)] > 60) {
            garde[size_t(i)] = 1;
            somme += clarte[size_t(i)] * a;
            aire += a;
        }
    }
    if (aire <= 0) {
        calme.setTo(0);
        return;
    }
    for (int i = 1; i < n; ++i)
        if (clarte[size_t(i)] > somme / aire - 15) {
            const cv::Rect o(chiffres.at<int>(i, cv::CC_STAT_LEFT), chiffres.at<int>(i, cv::CC_STAT_TOP), chiffres.at<int>(i, cv::CC_STAT_WIDTH),
                             chiffres.at<int>(i, cv::CC_STAT_HEIGHT));
            if ((o & element) == o)
                garde[size_t(i)] = 1;
        }
    for (int y = 0; y < r.rows; ++y)
        for (int x = 0; x < r.cols; ++x)
            r.at<uchar>(y, x) = garde[size_t(lieux.at<int>(y, x))] ? 255 : 0;
    // plusieurs traînées serrées ne font plus un décor « uni » : ces creux étroits, aussi clairs que le ciel autour, en sont
    const int c = 2 * int(28 * k) + 1;
    cv::Mat creux, g;
    cv::morphologyEx(r, creux, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(c, c)));
    gris.convertTo(g, CV_32F);
    const cv::Mat autour = flou(prolonger(q, r), 10 * k);
    cv::cvtColor(autour, gris, cv::COLOR_BGR2GRAY);
    creux &= cv::Mat(g > gris - 10);
    cv::morphologyEx(creux, creux, cv::MORPH_OPEN, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(int(5 * k) | 1, int(5 * k) | 1)));
    calme.setTo(0, ~(elargir(r, int(12 * k)) | creux)); // le passage progressif autour est gardé
    creux.convertTo(creux, CV_32F, 1.0 / 255);
    calme = cv::max(calme, flou(creux, 3 * k));
    r = calme > 0.5;
    std::printf("plaque : ciel, %.0f %% de l'image\n", 100.0 * cv::countNonZero(r) / double(r.total()));
}

#include "ia_traits.inc"

static cv::Mat sansBord(const cv::Mat &m, double k) // le bord d'une vidéo a parfois quelques lignes noires : jamais une référence
{
    cv::Mat r = cv::Mat::zeros(m.size(), CV_8U);
    const int b = int(6 * k) + 1;
    if (m.cols <= 2 * b || m.rows <= 2 * b)
        return m;
    const cv::Rect dans(b, b, m.cols - 2 * b, m.rows - 2 * b);
    m(dans).copyTo(r(dans));
    return r;
}

// Couleurs du dedans raccordées à celles du bord : LaMa teinte parfois toute la zone (brun sur une piste rouge). Seuls les
// petits écarts comptent (une teinte) : là où un autre décor touche le bord (herbe, ligne, bande noire), rien n'est mesuré.
static void raccorder(cv::Mat &r, const cv::Mat &vrai, const cv::Mat &trou, double k)
{
    const cv::Mat t = elargir(trou, int(3 * k) + 1), hors = sansBord(t == 0, k);
    if (cv::countNonZero(hors) == 0)
        return;
    const cv::Mat cible = flou(prolonger(vrai, hors), 3 * k), ici = flou(r, 3 * k);
    const cv::Mat pres = t & elargir(hors, int(10 * k) + 3) & (ecartMax(cible, ici) < 15);
    const cv::Mat bande = t & elargir(hors, int(10 * k) + 3);
    if (cv::countNonZero(pres) < cv::countNonZero(bande) / 4)
        return;
    cv::Mat corrige = r + flou(prolonger(cible - ici, pres), 12 * k);
    corrige.copyTo(r, t);
}

// Sol ou mur uni redessiné : sa teinte de fond est celle des alentours, prolongée d'un bord à l'autre ; LaMa la rend un peu brune
// ou grise. Les lignes et le grain ne sont pas touchés ; un grand écart est un autre décor, laissé tel quel.
static void teinteDuSol(cv::Mat &r, const cv::Mat &vrai, const cv::Mat &trou, const cv::Mat &ciel, double k)
{
    const cv::Mat hors = sansBord(elargir(trou, int(3 * k) + 1) == 0, k), plein = prolonger(vrai, hors);
    const cv::Mat connu = hors & (uni(plein, k) > 0.7);
    if (cv::countNonZero(connu) < 2000 * k * k)
        return;
    const cv::Mat net = prolonger(r, sansBord(cv::Mat(r.size(), CV_8U, cv::Scalar(255)), k));
    const cv::Mat ecart = flou(prolonger(sansTraits(plein, k), connu), 15 * k) - flou(sansTraits(net, k), 15 * k);
    const cv::Mat part = flou(uni(net, k), 6 * k).mul(1.0 - pente(ecartMax(ecart, cv::Mat::zeros(ecart.size(), ecart.type())), 14, 28)).mul(1.0 - ciel);
    cv::Mat corrige = r + ecart.mul(trois(part));
    corrige.copyTo(r, trou);
}

// essais : images intermédiaires dans le dossier PIXANE_DIAG_PLAQUE
static void diag(const char *nom, const cv::Mat &x)
{
    if (const char *d = std::getenv("PIXANE_DIAG_PLAQUE")) {
        cv::Mat y;
        x.convertTo(y, CV_8U);
        cv::imwrite(std::string(d) + "/" + nom + ".jpg", y);
    }
}

static int refus(const char *pourquoi)
{
    std::printf("plaque non : %s\n", pourquoi);
    std::fflush(stdout);
    return 1;
}

// 0 : fait (fichier écrit) ; 1 : pas pour ce plan, la méthode habituelle prend la suite
static int essayer(int argc, wchar_t **argv)
{
    if (argc < 10 || std::wstring(argv[8]) != L"rectangle")
        return 1;
    affinage::Adresse flux;
    bool voulue = false;
    std::filesystem::path modelesSuivi, fichierSuivi, cheminPeint;
    double secondeSuivi = 0, debut = -1, fin = -1;
    bool bouge = false; // « suivre= » : l'élément montré est exactement celui à enlever
    std::vector<std::wstring> couches;
    for (int i = 10; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a.rfind(L"plaque=", 0) == 0) {
            voulue = true;
            if (a != L"plaque=-")
                flux = affinage::lire(utf8(a.substr(7)));
        } else if (a.rfind(L"suivre=", 0) == 0 || a.rfind(L"contour=", 0) == 0) {
            std::vector<std::wstring> m;
            std::wstringstream flot(a.substr(a.find(L'=') + 1));
            for (std::wstring x; std::getline(flot, x, L'|');)
                m.push_back(x);
            m.resize(3);
            modelesSuivi = m[0];
            bouge = a[0] == L's';
            secondeSuivi = _wtof(m[1].c_str());
            fichierSuivi = m[2];
        } else if (a.rfind(L"pinceau=", 0) == 0) {
            cheminPeint = a.substr(8);
        } else if (a.rfind(L"debut=", 0) == 0) {
            debut = _wtof(a.c_str() + 6);
        } else if (a.rfind(L"fin=", 0) == 0) {
            fin = _wtof(a.c_str() + 4);
        } else if (a.rfind(L"interdit=", 0) == 0) {
            return 1;
        } else if (a.find(L'=') == std::wstring::npos || a.find(L'=') > 12) {
            couches.push_back(a);
        }
    }
    if (!voulue)
        return 1;
    double t0 = _wtof(argv[6]), t1 = _wtof(argv[7]);
    if (t1 < t0)
        std::swap(t0, t1);
    Lecteur v;
    if (!v.ouvrir(argv[2]))
        return 1;
    for (const std::wstring &c : couches)
        if (!v.ajouterCouche(c))
            return 1;
    const int L = v.L, H = v.H;
    const double ips = v.ips;
    const int premiere = std::max(0, int(std::lround(t0 * ips))), derniere = std::max(premiere, int(std::lround(t1 * ips)));
    if (derniere - premiere < 10)
        return refus("trop court");
    if ((debut >= 0 && debut * ips > premiere + 2) || (fin >= 0 && fin * ips < derniere - 2))
        return refus("le vrai decor est visible avant ou apres");
    cv::Mat peint;
    if (!cheminPeint.empty())
        peint = lirePinceau(cheminPeint);
    const auto zonesFrac = lireZones(utf8(argv[9]));
    const double k = H / 1080.0; // réglages donnés pour 1080 lignes
    const cv::Size tr = tailleReperage(L, H);
    const double f = double(L) / tr.width;
    cv::Mat peintR;
    if (!peint.empty()) {
        cv::resize(peint, peintR, tr, 0, 0, cv::INTER_LINEAR);
        peintR = peintR > 127;
    }
    const cv::Mat demande = masqueZones(tr, zonesEnPixels(zonesFrac, tr.width, tr.height), peintR);
    if (cv::countNonZero(demande) < tr.area() * 0.04) // assez grand pour en valoir la peine (avant tout calcul)
        return refus("petit element");

    // ---------- 1) images témoins, caméra fixe ?
    const int voulues = std::min(21, derniere - premiere + 1);
    std::vector<cv::Mat> temoins;
    std::vector<int> numeros;
    cv::Mat image;
    int n = 0;
    v.aller(std::max(0.0, double(premiere) / ips - 1.0));
    while (v.suivante(image, n) && n <= derniere)
        if (n >= premiere && (n - premiere) * (voulues - 1) >= int(temoins.size()) * (derniere - premiere)) {
            temoins.push_back(image.clone());
            numeros.push_back(n);
        }
    if (temoins.size() < 8)
        return refus("trop peu d'images");
    std::printf("progression 6\n");
    const size_t milieu = temoins.size() / 2;
    const cv::Mat reference = grisPetit(temoins[milieu], tr);
    std::vector<cv::Mat> bons;
    std::vector<int> bonsNumeros;
    Calages calagesTemoins(reference);
    std::vector<size_t> places;
    for (size_t i = 0; i < temoins.size(); ++i) {
        cv::Mat W = cv::Mat::eye(2, 3, CV_32F);
        const cv::Mat petit = grisPetit(temoins[i], tr);
        if (i != milieu && (!recaler(reference, petit, W) || deplacement(W, tr) > tr.width * 0.02))
            continue;
        calagesTemoins.ajouter(petit, W);
        places.push_back(i);
    }
    const std::vector<cv::Mat> WT = calagesTemoins.assurer(4);
    for (size_t j = 0; j < places.size(); ++j) {
        const size_t i = places[j];
        cv::Mat x;
        cv::warpAffine(temoins[i], x, agrandie(WT[j], f), cv::Size(L, H), cv::INTER_LINEAR | cv::WARP_INVERSE_MAP, cv::BORDER_REPLICATE);
        bons.push_back(x);
        bonsNumeros.push_back(numeros[i]);
    }
    if (bons.size() < temoins.size() * 3 / 4)
        return refus("la camera bouge");
    temoins.clear();
    std::printf("progression 12\n");
    std::fflush(stdout);

    // ---------- 2) contour de l'élément
    cv::Mat masque, reconnu; // reconnu : ce que le suivi a vu, même si tout le cadre est enlevé
    if (!fichierSuivi.empty()) {
        MasquesSuivi suivis;
        try {
            Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
            bool carte = false;
            masquesDuFichier(suivis, fichierSuivi, premiere, derniere, [&] {
                return calculerSuivi(env, modelesSuivi, v, premiere, derniere, int(std::lround(secondeSuivi * ips)), zonesFrac, peint, carte,
                                     [](double x) {
                                         std::printf("progression %d\n", std::clamp(12 + int(23 * x), 12, 35));
                                         std::fflush(stdout);
                                     });
            });
        } catch (const Ort::Exception &e) {
            std::printf("contour impossible : %s\n", e.what());
        }
        if (suivis.m.nombre() > 0) {
            cv::Mat somme = cv::Mat::zeros(tr, CV_32F);
            for (int i : bonsNumeros) {
                cv::Mat x;
                suivis.lire(i, tr).convertTo(x, CV_32F, 1.0 / 255);
                somme += x;
            }
            somme /= double(bonsNumeros.size());
            // cadre resté en place et seulement un morceau reconnu : tout le cadre est enlevé, ce contour ne dit rien
            reconnu = somme > 0.12;
            const bool morceau = !bouge && cv::countNonZero((somme > 0.3) & demande) < cv::countNonZero(demande) * 0.45;
            // place au début et à la fin du plan (vote de plusieurs images : une voiture devant ne compte pas)
            auto vote = [&](size_t a, size_t b) {
                cv::Mat s = cv::Mat::zeros(tr, CV_32F);
                for (size_t i = a; i < b; ++i) {
                    cv::Mat x;
                    suivis.lire(bonsNumeros[i], tr).convertTo(x, CV_32F, 1.0 / 255);
                    s += x;
                }
                return cv::Mat(s > 0.5 * double(b - a));
            };
            const size_t nt = bonsNumeros.size(), tiers = std::max<size_t>(3, nt / 4);
            const cv::Mat d0 = vote(0, tiers), d1 = vote(nt - tiers, nt);
            const int reunion = cv::countNonZero(d0 | d1);
            const double pareil = reunion ? double(cv::countNonZero(d0 & d1)) / reunion : 1.0;
            std::printf("plaque : place au debut et a la fin, %.2f\n", pareil);
            if (!morceau && pareil < 0.88)
                return refus("l'element se deplace");
            const int souvent = cv::countNonZero(somme > 0.5), parfois = cv::countNonZero(somme > 0.12);
            if (!morceau && parfois > 0 && souvent < parfois * (bouge ? 0.88 : 0.6)) // « il bouge » : seulement s'il est vraiment immobile
                return refus("l'element se deplace");
            if (souvent > 0 && !morceau)
                masque = somme > 0.3;
        }
    }
    const bool contour = !masque.empty();
    if (!contour)
        masque = demande.clone();
    if (cv::countNonZero(masque) < tr.area() * 0.04)
        return refus("petit element");
    cv::resize(masque, masque, cv::Size(L, H), 0, 0, cv::INTER_LINEAR);
    masque = masque > 127;
    const int bord = std::max(3, int(std::lround(20 * k)));
    if (contour) {
        const int c = 2 * bord + 1;
        cv::morphologyEx(masque, masque, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(c, c)));
        masque = elargir(masque, bord);
    }
    if (cv::countNonZero(masque) > L * H * 0.85)
        return refus("rien autour de l'element");

    {   // sans contour, ou contour trompé : l'image de l'élément change-t-elle entre le début et la fin du plan ?
        const size_t nt = bons.size(), q = std::max<size_t>(3, nt / 4);
        auto milieuDe = [&](size_t a) { // médiane de q images, en petit
            std::vector<cv::Mat> p(q);
            for (size_t i = 0; i < q; ++i)
                cv::resize(bons[a + i], p[i], tr, 0, 0, cv::INTER_AREA);
            cv::Mat r(tr, CV_8UC3);
            std::vector<uint8_t> t(q);
            for (int y = 0; y < tr.height; ++y)
                for (int x = 0; x < tr.width; ++x)
                    for (int c = 0; c < 3; ++c) {
                        for (size_t i = 0; i < q; ++i)
                            t[i] = p[i].at<cv::Vec3b>(y, x)[c];
                        std::nth_element(t.begin(), t.begin() + t.size() / 2, t.end());
                        r.at<cv::Vec3b>(y, x)[c] = t[t.size() / 2];
                    }
            r.convertTo(r, CV_32FC3);
            return r;
        };
        const cv::Mat a = milieuDe(0), b = milieuDe(nt - q);
        cv::Mat dedans;
        cv::resize(masque, dedans, tr, 0, 0, cv::INTER_NEAREST);
        const cv::Mat autre = ecartMax(a, b) > 40;
        const double change = double(cv::countNonZero(autre & dedans)) / std::max(1, cv::countNonZero(dedans));
        // dans un grand cadre, un voilier qui avance doucement change peu l'ensemble, mais beaucoup sa propre place
        const double sien = reconnu.empty() || cv::countNonZero(reconnu) < 50 ? 0.0 : double(cv::countNonZero(autre & reconnu)) / cv::countNonZero(reconnu);
        std::printf("plaque : element change sur %.1f %% de sa surface, %.1f %% de ce qui est reconnu\n", 100 * change, 100 * sien);
        if (change > 0.05 || sien > 0.03)
            return refus("l'element change ou se deplace");
    }

    // ---------- médiane des images témoins, et ce qui y varie d'habitude
    cv::Mat fond(H, L, CV_8UC3), varie(H, L, CV_32F);
    const int nb = int(bons.size());
    cv::parallel_for_(cv::Range(0, H), [&](const cv::Range &lignes) {
        std::vector<uint8_t> t(static_cast<size_t>(nb));
        for (int y = lignes.start; y < lignes.end; ++y)
            for (int x = 0; x < L; ++x) {
                float pire = 0;
                for (int c = 0; c < 3; ++c) {
                    for (int i = 0; i < nb; ++i)
                        t[size_t(i)] = bons[size_t(i)].at<cv::Vec3b>(y, x)[c];
                    std::nth_element(t.begin(), t.begin() + nb / 2, t.end());
                    const int m = t[size_t(nb / 2)];
                    fond.at<cv::Vec3b>(y, x)[c] = uint8_t(m);
                    for (uint8_t &z : t)
                        z = uint8_t(std::abs(int(z) - m));
                    std::nth_element(t.begin(), t.begin() + nb / 2, t.end());
                    pire = std::max(pire, float(t[size_t(nb / 2)]));
                }
                varie.at<float>(y, x) = pire;
            }
    });
    varie = flou(varie, 8 * k);
    {   // décor vivant juste à côté (mer, feuillage, fumée) : une image fixe se verrait
        const double vie = cv::mean(varie, elargir(masque, int(60 * k)) & ~elargir(masque, 3))[0];
        std::printf("plaque : decor autour, variation %.1f\n", vie);
        if (vie > 7)
            return refus("le decor autour bouge");
    }

    // Autour de l'élément, là où le décor est uni (ciel, mur, eau calme) : 1 ; ailleurs (arbres, façades) : 0. Dans ces parties,
    // le raccord peut être large et doux ; ailleurs il reste serré, pour ne rien changer au vrai décor.
    cv::Mat calme, fondNet; // fondNet : la médiane sans ses traits fins dans le décor uni
    {
        cv::Mat q;
        fond.convertTo(q, CV_32FC3);
        q = prolonger(q, masque == 0);
        calme = uni(q, k);
        cielSeul(q, calme, cv::boundingRect(masque), k);
        // le halo clair que la prise de vue laisse autour d'un élément sombre part avec lui
        masque |= elargir(masque, int(24 * k)) & (calme > 0.6);
        // passages étroits (sous une voûte, entre deux branches) : le halo y éclaircit tout le ciel, redessinés aussi
        const cv::Rect bm = cv::boundingRect(masque);
        cv::Mat x;
        cv::resize(masque, x, tr, 0, 0, cv::INTER_NEAREST);
        const int c = 2 * int(0.13 * std::min(bm.width, bm.height) / f) + 1;
        cv::copyMakeBorder(x, x, c, c, c, c, cv::BORDER_CONSTANT, 0);
        cv::morphologyEx(x, x, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(c, c)));
        cv::resize(x(cv::Rect(cv::Point(c, c), tr)), x, cv::Size(L, H), 0, 0, cv::INTER_LINEAR);
        masque |= (x > 127) & (calme > 0.6);
    }
    // traits coupés par l'élément : retirés de l'image à redessiner, prolongés plus loin dans chaque image
    std::vector<Trait> traits = chercherTraits(bons, bonsNumeros, masque, calme, k);
    bons.clear();
    {
        cv::Mat x, net;
        fond.convertTo(x, CV_32FC3);
        cv::Mat q = prolonger(x, masque == 0);
        net = sansTraits(q, k);
        cv::Mat part = calme.clone();
        part.setTo(0, masque);
        const cv::Mat p3 = trois(part);
        x = p3.mul(net) + (cv::Scalar::all(1) - p3).mul(x);
        x.convertTo(fondNet, CV_8UC3);
    }

    // ---------- 3) l'image redessinée sans l'élément, une seule fois
    const cv::Rect boite = cv::boundingRect(masque), toutes(0, 0, L, H);
    const int marge = std::max(boite.width, boite.height) / 2;
    const cv::Rect vue = toutes & cv::Rect(boite.x - marge, boite.y - marge, boite.width + 2 * marge, boite.height + 2 * marge);
    const double e = std::min(1.5, std::sqrt(1344.0 * 768.0 / vue.area())); // taille où Flux travaille le mieux
    const cv::Size tf(std::max(64, int(std::lround(vue.width * e / 16)) * 16), std::max(64, int(std::lround(vue.height * e / 16)) * 16));
    cv::Mat petite, trou;
    cv::resize(fondNet(vue), petite, tf, 0, 0, e < 1 ? cv::INTER_AREA : cv::INTER_CUBIC);
    cv::resize(masque(vue), trou, tf, 0, 0, cv::INTER_LINEAR);
    trou = trou > 60;
    std::printf("progression 36\n");
    std::fflush(stdout);
    cv::Mat redessinee;
    try {
        Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
        Lama lama;
        bool carte = false;
        lama.s = session(env, argv[4], carte);
        Ort::AllocatorWithDefaultOptions a;
        lama.image = lama.s->GetInputNameAllocated(0, a).get();
        lama.masque = lama.s->GetInputNameAllocated(1, a).get();
        lama.sortie = lama.s->GetOutputNameAllocated(0, a).get();
        const cv::Mat r = lama.remplir(petite, trou, 3);
        redessinee = petite.clone();
        r.copyTo(redessinee, elargir(trou, 3));
        diag("1-mediane", petite);
        diag("2-lama", redessinee);
    } catch (const Ort::Exception &x) {
        std::printf("plaque : %s\n", x.what());
        return refus("LaMa indisponible");
    }
    std::printf("progression 40\n");
    std::fflush(stdout);
    if (flux.actif()) {
        flux.force = FORCE_PLAQUE;
        flux.entiere = true;
        const cv::Mat r = affinage::affiner(flux, redessinee, trou, uint64_t(premiere) * 7919 + uint64_t(boite.x) + 23);
        affinage::liberer();
        if (r.empty())
            std::printf("plaque : le moteur IA n'a pas repondu, LaMa seul\n");
        else
            redessinee = r;
        diag("3-flux", redessinee);
    }
    std::printf("progression 60\n");
    std::fflush(stdout);
    cv::Mat B, P;
    fond.convertTo(B, CV_32FC3);
    fondNet.convertTo(P, CV_32FC3);
    const cv::Mat Bn = P.clone();
    {
        cv::Mat r;
        cv::resize(redessinee, r, vue.size(), 0, 0, cv::INTER_LANCZOS4);
        r.convertTo(r, CV_32FC3);
        // Flux rend toute l'image un peu plus sombre ou plus claire : écart mesuré autour, prolongé dedans
        // (pas trop près du trou : une ligne ou un objet coupé au bord y donnerait un écart qui n'est pas de la lumière, et
        // teinterait tout le dedans)
        cv::Mat ecart = Bn(vue) - r;
        const cv::Mat connu = (elargir(masque, int(12 * k) + 4)(vue) == 0) & (ecartMax(Bn(vue), r) < 30);
        r += flou(prolonger(ecart, connu), 6 * k);
        diag("9-avant-raccord", r);
        raccorder(r, Bn(vue), masque(vue), k);
        teinteDuSol(r, Bn(vue), masque(vue), calme(vue), k);
        r.copyTo(P(vue), masque(vue));
    }
    diag("8-calme", cv::Mat(calme(vue) * 255));
    diag("4-decor", P(vue));
    cv::Mat M; // part du décor redessiné (bord fondu)
    cv::erode(masque, M, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(2 * (bord / 5) + 1, 2 * (bord / 5) + 1)));
    M.convertTo(M, CV_32F, 1.0 / 255);
    M = flou(M, 4 * k);
    {   // dans le décor uni : raccord très progressif ; sinon une traînée d'avion ou
        // un nuage qui avance s'arrêterait net à l'ancien bord de l'élément
        cv::Mat x = elargir(masque, int(70 * k));
        x.convertTo(x, CV_32F, 1.0 / 255);
        M = cv::max(M, flou(x, 35 * k).mul(calme));
        // trace du contour dans le décor uni : adoucie
        cv::Mat bande = elargir(masque, int(14 * k)) & ~cv::Mat(masque & (elargir(masque == 0, int(14 * k)) == 0));
        bande.convertTo(bande, CV_32F, 1.0 / 255);
        const cv::Mat b3 = trois(flou(bande, 7 * k).mul(calme));
        P = b3.mul(flou(P, 14 * k)) + (cv::Scalar::all(1) - b3).mul(P);
    }
    cv::Mat ciel = uni(P, k);
    cielSeul(P, ciel, boite, k);
    const cv::Mat dehors = 1.0 - flou(cv::Mat_<float>(elargir(masque, int(24 * k)) / 255), 11 * k); // un trait passe derrière les arbres
    if (std::getenv("PIXANE_DIAG_PLAQUE"))
        diag("7-traits", cv::Mat(P + dessinerTraits(traits, (premiere + derniere) / 2.0, P.size(), 0.55 * boite.width, k).mul(trois(ciel)))(vue));
    diag("5-pose", P(vue));
    diag("6-part", cv::Mat(M(vue) * 255));

    // ---------- 4) toutes les images, dans la partie autour de l'élément
    const int m4 = int(170 * k);
    const cv::Rect C = toutes & cv::Rect(boite.x - m4, boite.y - m4, boite.width + 2 * m4, boite.height + 2 * m4);
    const cv::Rect Cr = cv::Rect(int(C.x / f), int(C.y / f), int(C.width / f), int(C.height / f)) & cv::Rect(cv::Point(), tr);
    const cv::Mat modele = grisPetit(fond, tr)(Cr).clone();
    const std::filesystem::path sortie = argv[5], partiel = sortie.wstring() + L".part";
    EcrivainTexte ecr;
    if (!ecr.ouvrir(partiel, uint32_t(L), uint32_t(H), ips, premiere, derniere - premiere + 1))
        return 1;
    // place du décor dans chaque image, et place des traits à prolonger
    std::vector<cv::Mat> versImage, mesurees;
    {
        Calages calages(modele);
        ProfilsTraits profils;
        profils.preparer(traits, k);
        cv::Mat W = cv::Mat::eye(2, 3, CV_32F);
        const auto entiere = [&](const cv::Mat &w) { // de la partie réduite à l'image entière
            cv::Mat A = cv::Mat::eye(3, 3, CV_64F), T = cv::Mat::eye(3, 3, CV_64F);
            w.convertTo(A(cv::Rect(0, 0, 3, 2)), CV_64F);
            T.at<double>(0, 2) = Cr.x;
            T.at<double>(1, 2) = Cr.y;
            A = T * A * T.inv();
            return agrandie(cv::Mat(A(cv::Rect(0, 0, 3, 2))), f);
        };
        v.aller(std::max(0.0, double(premiere) / ips - 1.0));
        while (v.suivante(image, n) && n <= derniere) {
            if (n < premiere)
                continue;
            const cv::Mat petit = grisPetit(image, tr)(Cr).clone();
            cv::Mat essai = W.clone();
            if (recaler(modele, petit, essai) && deplacement(essai, tr) < tr.width * 0.03)
                W = essai;
            calages.ajouter(petit, W);
            mesurees.push_back(entiere(W));
            if (!traits.empty()) {
                cv::Mat g;
                cv::cvtColor(image, g, cv::COLOR_BGR2GRAY);
                profils.ajouter(traits, g, mesurees.back(), n, k);
            }
        }
        for (const cv::Mat &w : calages.assurer(12))
            versImage.push_back(entiere(w));
        suivreTraits(traits, profils, bonsNumeros, premiere, k, mesurees, versImage);
    }
    cv::RNG hasard(1);
    double grain = -1;
    int dernier = 60;
    size_t rang = 0;
    v.aller(std::max(0.0, double(premiere) / ips - 1.0));
    while (rang < versImage.size() && v.suivante(image, n) && n <= derniere) {
        if (n < premiere)
            continue;
        cv::Mat G = versImage[rang++].clone();
        G.at<double>(0, 2) -= C.x;
        G.at<double>(1, 2) -= C.y;
        auto place = [&](const cv::Mat &x) {
            cv::Mat r;
            cv::warpAffine(x, r, G, C.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
            return r;
        };
        cv::Mat F;
        image(C).convertTo(F, CV_32FC3);
        const cv::Mat Bk = place(B), Pk = place(P), mk = place(M), trouK = place(masque) > 0, ck = place(calme);
        // ce qui change plus que d'habitude : quelque chose passe
        const cv::Mat ecart = ecartMax(F, Bk), vk = place(varie);
        const cv::Mat dVrai = flou(ecart, 5 * k) - 2.0 * vk;
        // dans le décor uni à côté de l'élément, un trait fin (traînée d'avion) n'est pas un objet qui passe
        cv::Mat d;
        {
            const int c = 2 * int(14 * k) + 1;
            cv::Mat gros;
            cv::morphologyEx(ecart, gros, cv::MORPH_OPEN, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(c, c)));
            gros = flou(gros, 5 * k) - 2.0 * vk;
            cv::Mat part = ck.clone();
            part.setTo(0, trouK);
            part = flou(part, 6 * k).mul(1.0 - pente(flou(gros, 25 * k), 2, 7)); // tout près d'un véhicule : ses reflets fins sont à lui
            d = part.mul(gros) + (1.0 - part).mul(dVrai);
        }
        // lumière et nuages du moment, pris autour et prolongés dedans
        const cv::Mat connu = (elargir(trouK, 3) == 0) & (dVrai < 14);
        cv::Mat dedans = Pk + flou(prolonger(F - Pk, connu), 12 * k);
        if (cv::countNonZero(ck > 0.5) > 0) {
            // traits fins de cette image à côté de l'élément, et leur prolongement calculé dedans
            const cv::Mat vrais = (F - sansTraits(prolonger(F, trouK == 0), k)).mul(trois(ck.mul(place(dehors))));
            dedans += cv::max(vrais, 0.0);
            if (!traits.empty())
                dedans += place(dessinerTraits(traits, n, P.size(), 0.55 * boite.width, k).mul(trois(ciel.mul(1.0 - dehors))));
        }
        if (grain < 0) { // grain du plan : détail fin de l'écart avec la médiane, là où rien ne bouge
            cv::Mat x = F - Bk;
            x -= flou(x, 1.5);
            cv::Scalar mo, ec;
            cv::meanStdDev(x, mo, ec, connu);
            grain = std::clamp((ec[0] + ec[1] + ec[2]) / 3.0, 0.0, 8.0);
        }
        cv::Mat bruit(F.size(), CV_32FC3);
        hasard.fill(bruit, cv::RNG::NORMAL, cv::Scalar::all(0), cv::Scalar::all(std::max(0.01, grain)));
        dedans += bruit;
        // ce qui passe devant : présence p, transparence t (relief de l'élément retrouvé dans l'image)
        const cv::Mat p = flou(pente(d, 9, 24), 3 * k);
        if (cv::countNonZero((p > 0.05) & trouK) > 0) {
            cv::Mat gF, gB;
            cv::cvtColor(F, gF, cv::COLOR_BGR2GRAY);
            cv::cvtColor(Bk, gB, cv::COLOR_BGR2GRAY);
            const cv::Mat hF = gF - flou(gF, 5 * k), hB = gB - flou(gB, 5 * k);
            const cv::Mat vb = flou(hB.mul(hB), 11 * k), sur = pente(vb, 4, 20);
            cv::Mat t, x;
            cv::divide(flou(hF.mul(hB), 11 * k), vb + 1.0, t);
            t = cv::max(cv::min(t, 1.0), 0.0);
            const cv::Mat a0 = flou(pente(d, 14, 44), 3 * k), ss = flou(sur, 11 * k);
            cv::divide(flou(t.mul(sur), 11 * k) + 1e-3 * (1.0 - a0), ss + 1e-3, t);
            x = 1.0 - a0;
            x.copyTo(t, sur <= 0.02);
            t = cv::max(cv::min(flou(t, 3 * k), 1.0), 0.0);
            // Ce qui passe, seul (image moins la part de l'élément). Là où l'élément se voyait au travers, l'objet est flou de
            // mouvement : tout détail fin qui reste est une trace de l'élément (sculptures, arêtes), donc retiré.
            // (compté par rapport au ton moyen de l'endroit : un changement de t dans un ciel uni ne doit rien dessiner)
            const cv::Mat t3 = trois(t), ton = flou(Bk, 30 * k);
            cv::Mat objet = F - t3.mul(Bk - ton);
            cv::Mat pres;
            elargir(trouK, int(10 * k)).convertTo(pres, CV_32F, 1.0 / 255);
            const cv::Mat trace = trois(flou(pente(t, 0.08, 0.3), 4 * k).mul(pente(flou(vb, 6 * k), 1, 6)).mul(flou(pres, 5 * k)));
            objet = trace.mul(flou(objet, 9 * k)) + (cv::Scalar::all(1) - trace).mul(objet);
            const cv::Mat devant = objet + t3.mul(Pk - ton), p3 = trois(p);
            dedans = p3.mul(devant) + (cv::Scalar::all(1) - p3).mul(dedans);
        }
        cv::Mat bgr, alpha, rgba;
        dedans.convertTo(bgr, CV_8UC3);
        mk.convertTo(alpha, CV_8U, 255);
        const cv::Rect r = cv::boundingRect(alpha);
        if (r.area() > 0) {
            std::vector<cv::Mat> c;
            cv::split(bgr(r), c);
            cv::merge(std::vector<cv::Mat>{c[2], c[1], c[0], alpha(r)}, rgba);
            if (!ecr.ajouter(n, r + C.tl(), rgba))
                return 1;
        }
        const int pc = std::clamp(60 + int(39.0 * (n - premiere) / std::max(1, derniere - premiere)), 60, 99);
        if (pc != dernier) {
            dernier = pc;
            std::printf("progression %d\n", pc);
            std::fflush(stdout);
        }
    }
    std::error_code ec;
    if (!ecr.finir()) {
        std::filesystem::remove(partiel, ec);
        return 1;
    }
    std::filesystem::remove(sortie, ec);
    std::filesystem::rename(partiel, sortie, ec);
    if (ec)
        return 1;
    std::printf("plaque oui : une seule image redessinee, posee sur tout le plan\n");
    return 0;
}

} // namespace plaque
