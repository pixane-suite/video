// Forme exacte des lettres d'un titre immobile (inclus dans ia_texte.cpp).
// Le repérage ne donne qu'un rectangle par ligne : tout refaire dedans, c'est inventer aussi le décor visible entre les
// lettres. Un titre ne bouge pas alors que le décor change : la moyenne de ses images montre les lettres (et leur ombre)
// nettes sur un fond lisse. On mesure aussi, image par image, l'opacité du titre : pendant un fondu il est refait tant
// qu'il se voit, et une image où il n'est pas là n'est jamais touchée (et peut servir de décor).

struct LettresFines {
    bool ok = false;
    cv::Mat forme; // lettres, ombre et bords (taille du cadre, 255 / 0)
    cv::Mat coeur; // points sûrs des lettres
    cv::Mat moyenne, fond;
};

// M : moyenne des images (cadre, CV_32FC3) ; boite : rectangles du texte (cadre)
static LettresFines lettresFines(const cv::Mat &moyenne, const cv::Mat &boite, double echelle)
{
    LettresFines r;
    r.moyenne = moyenne;
    cv::Mat large;
    const int e5 = std::max(3, int(std::lround(5 * echelle))) | 1;
    cv::dilate(boite, large, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(e5, e5)));
    r.fond = prolonger(moyenne, large == 0);
    cv::Mat d;
    cv::absdiff(moyenne, r.fond, d);
    std::vector<cv::Mat> c;
    cv::split(d, c);
    const cv::Mat ecart = cv::max(cv::max(c[0], c[1]), c[2]);
    cv::Mat lab, stats, centres;
    const int n = cv::connectedComponentsWithStats(boite, lab, stats, centres, 8, CV_32S);
    cv::Mat coeur = cv::Mat::zeros(boite.size(), CV_8U), forme = coeur.clone(), presTout = coeur.clone();
    cv::Mat seuils(boite.size(), CV_32F, cv::Scalar(1e9f));
    cv::Mat entiers = coeur.clone(); // lignes prises en rectangle
    int bonnes = 0;
    for (int i = 1; i < n; ++i) { // ligne par ligne : chacune a sa couleur et sa taille
        const cv::Rect b(stats.at<int>(i, cv::CC_STAT_LEFT), stats.at<int>(i, cv::CC_STAT_TOP), stats.at<int>(i, cv::CC_STAT_WIDTH),
                         stats.at<int>(i, cv::CC_STAT_HEIGHT));
        std::vector<float> v;
        for (int y = b.y; y < b.y + b.height; y += 2)
            for (int x = b.x; x < b.x + b.width; x += 2)
                if (lab.at<int>(y, x) == i)
                    v.push_back(ecart.at<float>(y, x));
        if (v.size() < 50) { // miette du repérage : prise en entier
            entiers.setTo(255, lab == i);
            continue;
        }
        auto p = v.begin() + std::ptrdiff_t(double(v.size() - 1) * 0.97);
        std::nth_element(v.begin(), p, v.end());
        const float pic = *p;
        if (std::getenv("PIXANE_DIAG"))
            std::fprintf(stderr, "fin : ligne %d,%d %dx%d contraste %.0f\n", b.x, b.y, b.width, b.height, pic);
        if (pic < 18) { // lettres trop peu différentes du fond : le rectangle entier, plus sûr
            entiers.setTo(255, lab == i);
            continue;
        }
        ++bonnes;
        const int rayon = std::clamp(int(0.16 * b.height), 3, 50);
        // l'ombre et le halo débordent un peu du rectangle
        const cv::Rect g = cv::Rect(b.x - rayon, b.y - rayon, b.width + 2 * rayon, b.height + 2 * rayon)
                           & cv::Rect(0, 0, boite.cols, boite.rows);
        cv::Mat surG = cv::Mat::zeros(g.size(), CV_8U);
        // contraste mesuré tronçon par tronçon : un titre blanc peut passer d'un fond sombre à un fond presque blanc
        cv::Mat seuil(b.size(), CV_32F, cv::Scalar(0.4f * pic));
        const int troncons = std::max(1, int(std::lround(b.width / (2.5 * b.height))));
        for (int k = 0; troncons > 1 && k < troncons; ++k) {
            const int x0 = b.width * k / troncons, x1 = b.width * (k + 1) / troncons;
            std::vector<float> w;
            for (int y = 0; y < b.height; y += 2)
                for (int x = x0; x < x1; x += 2)
                    if (lab.at<int>(b.y + y, b.x + x) == i)
                        w.push_back(ecart.at<float>(b.y + y, b.x + x));
            if (w.size() < 50)
                continue;
            auto q = w.begin() + std::ptrdiff_t(double(w.size() - 1) * 0.95);
            std::nth_element(w.begin(), q, w.end());
            if (*q < 0.5f * pic) {
                const cv::Rect t(x0, 0, x1 - x0, b.height);
                if (*q < 14) // lettres presque invisibles ici : tronçon entier
                    entiers(b)(t).setTo(255, lab(b)(t) == i);
                else
                    seuil(t).setTo(0.4f * *q);
            }
        }
        cv::Mat((ecart(b) > seuil) & (lab(b) == i)).copyTo(surG(b - g.tl()));
        const cv::Mat pres = elargir(surG, rayon);
        coeur(g) |= surG;
        presTout(g) |= pres;
        seuils(g).setTo(std::max(8.f, 0.08f * pic), pres);
    }
    if (bonnes == 0)
        return r;
    presTout |= entiers;
    // deuxième passe : le fond est repris tout près des lettres (entre les mots aussi), l'écart ne montre plus qu'elles
    r.fond = prolonger(moyenne, presTout == 0);
    cv::absdiff(moyenne, r.fond, d);
    cv::split(d, c);
    forme = (cv::max(cv::max(c[0], c[1]), c[2]) > seuils) | coeur | entiers;
    const int e3 = 2 * std::max(2, int(std::lround(5 * echelle))) + 1; // bord flou des lettres (compression, vidéo agrandie)
    cv::morphologyEx(forme, forme, cv::MORPH_CLOSE, cv::Mat::ones(3, 3, CV_8U));
    cv::dilate(forme, forme, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(e3, e3)));
    { // miettes de décor coincées entre les lettres : au milieu d'un décor refait, elles feraient des points
        const int kf = 2 * std::max(2, int(std::lround(8 * echelle))) + 1;
        cv::Mat bords;
        cv::copyMakeBorder(forme, bords, kf, kf, kf, kf, cv::BORDER_CONSTANT, cv::Scalar(0));
        cv::morphologyEx(bords, bords, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(kf, kf)));
        forme = bords(cv::Rect(kf, kf, forme.cols, forme.rows)).clone();
        cv::Mat libre = forme == 0, l2, st, ce;
        const int nl = cv::connectedComponentsWithStats(libre, l2, st, ce, 4, CV_32S);
        const double petite = std::pow(24 * echelle, 2);
        for (int i = 1; i < nl; ++i)
            if (st.at<int>(i, cv::CC_STAT_AREA) < petite)
                forme.setTo(255, l2 == i);
    }
    if (const char *dos = std::getenv("PIXANE_DIAG_FORME")) {
        static int num = 0;
        const std::string n0 = std::string(dos) + "/forme" + std::to_string(num++);
        cv::imwrite(n0 + "-moyenne.jpg", moyenne);
        cv::imwrite(n0 + "-lettres.jpg", forme);
        cv::imwrite(n0 + "-boite.jpg", boite);
    }
    if (cv::countNonZero(forme & large) > 0.88 * cv::countNonZero(large)) // rien gagné sur le rectangle
        return r;
    r.coeur = coeur;
    r.forme = forme;
    r.ok = true;
    return r;
}

// Titres de la fenêtre [w0, w1] d'un bloc. « cible » : ce qu'il faut refaire dans chaque image (vide : rien) ; « cache » :
// ce qui ne peut pas servir de décor (taille de repérage). connu[i] = false : image laissée à l'ancienne façon.
struct FenetreFine {
    int w0 = 0;
    std::vector<char> connu;
    std::vector<cv::Mat> cible, cache;
};

static FenetreFine fenetreFine(const Masques &stables, const Masques &interdits, const Masques &ailleurs,
                               const std::vector<int> &plan, int w0, int w1,
                               int prolonge, const cv::Rect &cadre, double f,
                               const std::function<cv::Mat(int)> &pleine)
{
    FenetreFine r;
    r.w0 = w0;
    const size_t nb = size_t(w1 - w0 + 1);
    r.connu.assign(nb, 0);
    r.cible.resize(nb);
    r.cache.resize(nb);
    const bool diag = std::getenv("PIXANE_DIAG") != nullptr;
    // suites d'images où le même texte est repéré
    struct Suite {
        int a, b;
        bool ok = false, absorbee = false;
        cv::Mat zone;  // rectangles élargis (taille de repérage)
        cv::Mat forme; // cadre
        cv::Mat petite; // forme, taille de repérage
        std::vector<char> present; // de a - marge à b + marge
        int debut = 0;
    };
    std::vector<Suite> suites;
    cv::Mat prec;
    for (int i = w0; i <= w1; ++i) {
        if (stables.vide(i)) {
            prec.release();
            continue;
        }
        const cv::Mat m = stables.lire(i);
        bool suite = !prec.empty() && plan[i] == plan[i - 1];
        if (suite)
            suite = cv::countNonZero(m & prec) > 0.5 * cv::countNonZero(m | prec);
        if (suite)
            suites.back().b = i;
        else
            suites.push_back({i, i});
        prec = m;
    }
    const int marge = prolonge + 10;
    const double q = cadre.width * double(cadre.height) > 1.5e6 ? 0.5 : 1; // grande image : forme calculée à la moitié
    const cv::Size tq(std::max(4, int(cadre.width * q)), std::max(4, int(cadre.height * q)));
    const cv::Size tp(std::max(4, int(cadre.width / f)), std::max(4, int(cadre.height / f)));
    auto lire = [&](int i, const cv::Size &t) {
        const cv::Mat p = pleine(i);
        cv::Mat x;
        if (p.empty())
            return x;
        cv::resize(p(cadre), x, t, 0, 0, cv::INTER_AREA);
        x.convertTo(x, CV_32FC3);
        return x;
    };
    for (Suite &s : suites) {
        cv::Mat reunion = cv::Mat::zeros(stables.h, stables.l, CV_8U);
        for (int i = s.a; i <= s.b; ++i)
            reunion |= stables.lire(i);
        cv::dilate(reunion, s.zone, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(23, 23)));
        s.debut = s.a - marge;
        s.present.assign(size_t(s.b - s.a + 1 + 2 * marge), 0);
        const int duree = s.b - s.a + 1;
        if (duree < 8)
            continue;
        cv::Mat boite;
        {
            cv::Mat g;
            cv::resize(reunion, g, cv::Size(int(stables.l * f), int(stables.h * f)), 0, 0, cv::INTER_LINEAR);
            const cv::Rect c = cadre & cv::Rect(0, 0, g.cols, g.rows);
            boite = cv::Mat::zeros(cadre.size(), CV_8U);
            g(c).copyTo(boite(c - cadre.tl()));
            cv::resize(boite, boite, tq, 0, 0, cv::INTER_LINEAR);
            boite = boite > 127;
        }
        // cinq moments du titre, quelques images chacun : mêmes lettres partout = titre immobile
        const int parMoment = std::clamp(duree / 8, 1, 5);
        std::vector<cv::Mat> moments;
        cv::Mat somme;
        for (int k = 0; k < 5; ++k) {
            const int milieu = s.a + int((0.14 + 0.18 * k) * duree);
            cv::Mat sm;
            int n = 0;
            for (int j = 0; j < parMoment; ++j) {
                const int i = std::clamp(milieu + (j - parMoment / 2) * std::max(1, std::min(3, duree / 40)), s.a, s.b);
                const cv::Mat x = lire(i, tq);
                if (x.empty())
                    continue;
                if (sm.empty())
                    sm = x.clone();
                else
                    sm += x;
                ++n;
            }
            if (sm.empty())
                break;
            sm /= double(n);
            moments.push_back(sm);
            if (somme.empty())
                somme = sm.clone();
            else
                somme += sm;
        }
        if (moments.size() < 5)
            continue;
        somme /= 5.0;
        const double echelle = q * stables.l * f / 1920.0;
        const LettresFines lf = lettresFines(somme, boite, echelle);
        if (!lf.ok) {
            if (diag)
                std::fprintf(stderr, "fin : suite %d-%d gardee en rectangle\n", s.a, s.b);
            continue;
        }
        // mesure de l'opacité du titre dans une image réduite : ce que donnent les lettres par rapport au fond autour
        cv::Mat connu, poids, modele;
        {
            cv::Mat fm, cm;
            cv::dilate(lf.forme, fm, cv::Mat::ones(5, 5, CV_8U));
            cv::resize(fm, fm, tp, 0, 0, cv::INTER_AREA);
            connu = fm == 0;
            cv::resize(lf.coeur, cm, tp, 0, 0, cv::INTER_AREA);
            cm.convertTo(poids, CV_32F, 1.0 / 255);
            cv::threshold(poids, poids, 0.35, 0, cv::THRESH_TOZERO);
        }
        if (cv::countNonZero(connu) < 50 || cv::sum(poids)[0] < 10)
            continue;
        auto contraste = [&](const cv::Mat &x) { return cv::Mat(x - prolonger(x, connu)); };
        {
            cv::Mat m;
            cv::resize(somme, m, tp, 0, 0, cv::INTER_AREA);
            modele = contraste(m);
        }
        auto produit = [&](const cv::Mat &x) {
            double t = 0;
            for (int y = 0; y < x.rows; ++y) {
                const cv::Vec3f *p = x.ptr<cv::Vec3f>(y), *o = modele.ptr<cv::Vec3f>(y);
                const float *w = poids.ptr<float>(y);
                for (int k = 0; k < x.cols; ++k)
                    if (w[k] > 0)
                        t += w[k] * (p[k][0] * o[k][0] + p[k][1] * o[k][1] + p[k][2] * o[k][2]);
            }
            return t;
        };
        const double norme = produit(modele);
        if (norme <= 0)
            continue;
        bool immobile = true;
        for (const cv::Mat &m : moments) { // chaque moment doit montrer les mêmes lettres, au même endroit
            cv::Mat p;
            cv::resize(m, p, tp, 0, 0, cv::INTER_AREA);
            const cv::Mat k = contraste(p);
            const double o = produit(k) / norme;
            // part des lettres de ce moment expliquée par le modèle (1 : tout à fait les mêmes)
            double nk = 0;
            for (int y = 0; y < k.rows; ++y)
                for (int x = 0; x < k.cols; ++x)
                    if (poids.at<float>(y, x) > 0) {
                        const cv::Vec3f &c = k.at<cv::Vec3f>(y, x);
                        nk += poids.at<float>(y, x) * (c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
                    }
            const double pareil = nk > 0 ? o * std::sqrt(norme / nk) : 0;
            if (diag)
                std::fprintf(stderr, "fin : suite %d-%d opacite %.2f ressemblance %.2f\n", s.a, s.b, o, pareil);
            immobile = immobile && pareil > 0.8 && o > 0.15;
        }
        if (!immobile)
            continue;
        s.ok = true;
        cv::resize(lf.forme, s.forme, cadre.size(), 0, 0, cv::INTER_LINEAR);
        s.forme = s.forme > 60;
        {
            cv::Mat p, g = cv::Mat::zeros(stables.h, stables.l, CV_8U);
            cv::resize(s.forme, p, tp, 0, 0, cv::INTER_AREA);
            p = p > 0;
            const cv::Rect c = cv::Rect(int(cadre.x / f), int(cadre.y / f), tp.width, tp.height) & cv::Rect(0, 0, g.cols, g.rows);
            p(cv::Rect(0, 0, c.width, c.height)).copyTo(g(c));
            cv::dilate(g, s.petite, cv::Mat::ones(3, 3, CV_8U));
        }
        auto opacite = [&](int i) {
            const cv::Mat x = lire(i, tp);
            return x.empty() ? 0.0 : produit(contraste(x)) / norme;
        };
        auto marquer = [&](int i) { s.present[size_t(i - s.debut)] = 1; };
        for (int i = s.a; i <= s.b; ++i)
            marquer(i);
        for (int sens : {-1, 1}) { // de part et d'autre : tant que le titre se voit encore un peu
            int dernier = sens < 0 ? s.a : s.b;
            std::vector<double> o;
            for (int i = dernier + sens, k = 0; k < marge && i >= w0 && i <= w1 && plan[i] == plan[s.a]; ++k, i += sens) {
                o.push_back(opacite(i));
                if (diag)
                    std::fprintf(stderr, "fin : image %d opacite %.3f\n", i, o.back());
            }
            // le décor seul peut ressembler un peu aux lettres (fenêtres, enseigne) : valeur stable une fois le titre parti
            double repos = 0;
            if (o.size() >= 14) {
                const auto [mi, ma] = std::minmax_element(o.end() - 8, o.end());
                if (*ma - *mi < 0.02 && *ma < 0.2)
                    repos = std::max(0.0, *ma);
            }
            for (int k = 0, rates = 0; k < int(o.size()) && rates < 3; ++k) {
                if (o[size_t(k)] > repos + 0.03) {
                    rates = 0;
                    dernier = (sens < 0 ? s.a : s.b) + sens * (k + 1);
                } else {
                    ++rates;
                }
            }
            int fin = std::clamp(dernier + sens, w0, w1); // une image de plus : à peine visible
            if (plan[fin] != plan[s.a])
                fin = dernier;
            for (int i = sens < 0 ? s.a : s.b; i != fin + sens; i += sens)
                marquer(i);
        }
        if (diag)
            std::fprintf(stderr, "fin : suite %d-%d lettres exactes, %d %% du rectangle\n", s.a, s.b,
                         int(100.0 * cv::countNonZero(lf.forme) / std::max(1, cv::countNonZero(boite))));
    }
    // même titre de part et d'autre d'un changement de plan ou de lumière : ce qui est mal vu d'un côté l'est de l'autre
    for (size_t k = 1; k < suites.size(); ++k) {
        Suite &x = suites[k - 1], &y = suites[k];
        if (!x.ok || !y.ok || y.a - x.b > 4)
            continue;
        const double commun = cv::countNonZero(x.petite & y.petite);
        const double nx = cv::countNonZero(x.petite), ny = cv::countNonZero(y.petite);
        if (commun < 0.6 * std::min(nx, ny) || std::min(nx, ny) < 0.45 * std::max(nx, ny)) // autre titre au même endroit
            continue;
        x.forme = y.forme = x.forme | y.forme;
        x.petite = y.petite = x.petite | y.petite;
        x.zone = y.zone = x.zone | y.zone;
    }
    // courts passages repérés à part (début d'un fondu) : c'est le même titre, déjà mesuré par son voisin
    for (Suite &s : suites) {
        if (s.ok)
            continue;
        for (const Suite &o : suites)
            if (o.ok && plan[o.a] == plan[s.a] && s.a - o.b <= marge && o.a - s.b <= marge) {
                cv::Mat dehors = cv::Mat::zeros(stables.h, stables.l, CV_8U);
                for (int i = s.a; i <= s.b; ++i)
                    dehors |= stables.lire(i);
                const int total = cv::countNonZero(dehors);
                dehors.setTo(0, o.zone);
                if (cv::countNonZero(dehors) < 0.1 * total)
                    s.absorbee = true;
            }
        if (diag)
            std::fprintf(stderr, "fin : suite %d-%d %s\n", s.a, s.b, s.absorbee ? "meme titre que sa voisine" : "en rectangle");
    }
    suites.erase(std::remove_if(suites.begin(), suites.end(), [](const Suite &s) { return s.absorbee; }), suites.end());
    const cv::Mat k13 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(13, 13));
    for (int i = w0; i <= w1; ++i) {
        bool tous = true, un = false;
        for (const Suite &s : suites)
            if (i >= s.a - marge && i <= s.b + marge && plan[i] == plan[s.a]) {
                un = true;
                tous = tous && s.ok;
            }
        if (!un || !tous)
            continue;
        const size_t k = size_t(i - w0);
        r.connu[k] = 1;
        cv::Mat cache = interdits.lire(i), cible;
        for (const Suite &s : suites)
            if (i >= s.a - marge && i <= s.b + marge && plan[i] == plan[s.a])
                cache.setTo(0, s.zone);
        for (const Suite &s : suites)
            if (i >= s.a - marge && i <= s.b + marge && plan[i] == plan[s.a] && s.present[size_t(i - s.debut)]) {
                cache |= s.petite;
                if (cible.empty())
                    cible = s.forme.clone();
                else
                    cible |= s.forme;
            }
        if (!ailleurs.vide(i)) {
            cv::Mat x;
            cv::dilate(ailleurs.lire(i), x, k13);
            cache |= x;
        }
        r.cache[k] = cache;
        r.cible[k] = cible;
    }
    return r;
}
