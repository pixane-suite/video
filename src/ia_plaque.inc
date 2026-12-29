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

// Couleurs du dedans raccordées à celles du bord : LaMa teinte parfois toute la zone (brun sur une piste rouge). Seuls les
// petits écarts comptent (une teinte) : là où un autre décor touche le bord (herbe, ligne, bande noire), rien n'est mesuré.
static void raccorder(cv::Mat &r, const cv::Mat &vrai, const cv::Mat &trou, double k)
{
    const cv::Mat t = elargir(trou, int(3 * k) + 1), hors = t == 0;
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
    for (size_t i = 0; i < temoins.size(); ++i) {
        cv::Mat W = cv::Mat::eye(2, 3, CV_32F);
        if (i != milieu && (!recaler(reference, grisPetit(temoins[i], tr), W) || deplacement(W, tr) > tr.width * 0.02))
            continue;
        cv::Mat x;
        cv::warpAffine(temoins[i], x, agrandie(W, f), cv::Size(L, H), cv::INTER_LINEAR | cv::WARP_INVERSE_MAP, cv::BORDER_REPLICATE);
        bons.push_back(x);
        bonsNumeros.push_back(numeros[i]);
    }
    if (bons.size() < temoins.size() * 3 / 4)
        return refus("la camera bouge");
    temoins.clear();
    std::printf("progression 12\n");
    std::fflush(stdout);

    // ---------- 2) contour de l'élément
    cv::Mat masque;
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
        const double change = double(cv::countNonZero((ecartMax(a, b) > 40) & dedans)) / std::max(1, cv::countNonZero(dedans));
        std::printf("plaque : element change sur %.1f %% de sa surface\n", 100 * change);
        if (change > 0.05)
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
    bons.clear();
    varie = flou(varie, 8 * k);
    {   // décor vivant juste à côté (mer, feuillage, fumée) : une image fixe se verrait
        const double vie = cv::mean(varie, elargir(masque, int(60 * k)) & ~elargir(masque, 3))[0];
        std::printf("plaque : decor autour, variation %.1f\n", vie);
        if (vie > 7)
            return refus("le decor autour bouge");
    }

    // ---------- 3) l'image redessinée sans l'élément, une seule fois
    const cv::Rect boite = cv::boundingRect(masque), toutes(0, 0, L, H);
    const int marge = std::max(boite.width, boite.height) / 2;
    const cv::Rect vue = toutes & cv::Rect(boite.x - marge, boite.y - marge, boite.width + 2 * marge, boite.height + 2 * marge);
    const double e = std::min(1.5, std::sqrt(1344.0 * 768.0 / vue.area())); // taille où Flux travaille le mieux
    const cv::Size tf(std::max(64, int(std::lround(vue.width * e / 16)) * 16), std::max(64, int(std::lround(vue.height * e / 16)) * 16));
    cv::Mat petite, trou;
    cv::resize(fond(vue), petite, tf, 0, 0, e < 1 ? cv::INTER_AREA : cv::INTER_CUBIC);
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
    P = B.clone();
    {
        cv::Mat r;
        cv::resize(redessinee, r, vue.size(), 0, 0, cv::INTER_LANCZOS4);
        r.convertTo(r, CV_32FC3);
        // Flux rend toute l'image un peu plus sombre ou plus claire : écart mesuré autour, prolongé dedans
        // (pas trop près du trou : une ligne ou un objet coupé au bord y donnerait un écart qui n'est pas de la lumière, et
        // teinterait tout le dedans)
        cv::Mat ecart = B(vue) - r;
        const cv::Mat connu = (elargir(masque, int(12 * k) + 4)(vue) == 0) & (ecartMax(B(vue), r) < 30);
        r += flou(prolonger(ecart, connu), 6 * k);
        raccorder(r, B(vue), masque(vue), k);
        r.copyTo(P(vue), masque(vue));
    }
    diag("4-decor", P(vue));
    cv::Mat M; // part du décor redessiné (bord fondu)
    cv::erode(masque, M, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(2 * (bord / 5) + 1, 2 * (bord / 5) + 1)));
    M.convertTo(M, CV_32F, 1.0 / 255);
    M = flou(M, 4 * k);

    // ---------- 4) toutes les images, dans la partie autour de l'élément
    const int m4 = int(60 * k);
    const cv::Rect C = toutes & cv::Rect(boite.x - m4, boite.y - m4, boite.width + 2 * m4, boite.height + 2 * m4);
    const cv::Rect Cr = cv::Rect(int(C.x / f), int(C.y / f), int(C.width / f), int(C.height / f)) & cv::Rect(cv::Point(), tr);
    const cv::Mat modele = grisPetit(fond, tr)(Cr).clone();
    const std::filesystem::path sortie = argv[5], partiel = sortie.wstring() + L".part";
    EcrivainTexte ecr;
    if (!ecr.ouvrir(partiel, uint32_t(L), uint32_t(H), ips, premiere, derniere - premiere + 1))
        return 1;
    cv::Mat W = cv::Mat::eye(2, 3, CV_32F);
    cv::RNG hasard(1);
    double grain = -1;
    int dernier = 60;
    v.aller(std::max(0.0, double(premiere) / ips - 1.0));
    while (v.suivante(image, n) && n <= derniere) {
        if (n < premiere)
            continue;
        cv::Mat essai = W.clone();
        if (recaler(modele, grisPetit(image, tr)(Cr), essai) && deplacement(essai, tr) < tr.width * 0.03)
            W = essai;
        // de la partie réduite à l'image entière, puis à la partie C de l'image
        cv::Mat A = cv::Mat::eye(3, 3, CV_64F), T = cv::Mat::eye(3, 3, CV_64F);
        W.convertTo(A(cv::Rect(0, 0, 3, 2)), CV_64F);
        T.at<double>(0, 2) = Cr.x;
        T.at<double>(1, 2) = Cr.y;
        A = T * A * T.inv();
        cv::Mat G = agrandie(cv::Mat(A(cv::Rect(0, 0, 3, 2))), f);
        G.at<double>(0, 2) -= C.x;
        G.at<double>(1, 2) -= C.y;
        auto place = [&](const cv::Mat &x) {
            cv::Mat r;
            cv::warpAffine(x, r, G, C.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
            return r;
        };
        cv::Mat F;
        image(C).convertTo(F, CV_32FC3);
        const cv::Mat Bk = place(B), Pk = place(P), mk = place(M), trouK = place(masque) > 0;
        // ce qui change plus que d'habitude : quelque chose passe
        cv::Mat d = flou(ecartMax(F, Bk), 5 * k) - 2.0 * place(varie);
        // lumière et nuages du moment, pris autour et prolongés dedans
        const cv::Mat connu = (elargir(trouK, 3) == 0) & (d < 14);
        cv::Mat dedans = Pk + prolonger(F - Pk, connu);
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
            const cv::Mat devant = F + trois(t).mul(Pk - Bk), p3 = trois(p);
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
