// Élément suivi : son décor, stable d'une image à l'autre (inclus dans ia_texte.cpp).
//
// Quand la caméra suit l'élément, le même endroit est caché très longtemps : le réinventer à chaque image fait
// fourmiller le décor. Ici :
//   1. le mouvement du décor d'une image à la suivante est mesuré point par point (flot optique DIS, OpenCV
//      Apache-2.0) et prolongé dans l'endroit caché d'après ce qui l'entoure ;
//   2. chaque point caché est suivi dans le temps, avant et après, jusqu'à une image où il est vraiment visible ;
//   3. ce qui n'est visible nulle part est inventé (LaMa) une seule fois, dans l'image où c'est le plus net (la dernière
//      si la caméra avance, la première si elle recule), et suit ensuite le mouvement du décor.
// Aux raccords entre deux sources : fondu, et lumière accordée (petite correction douce, nulle au bord du trou).
// Les images sources sont relues en pleine définition : le décor reste net, même venu de loin.

constexpr double BLOC_SUIVI = 60.0; // secondes traitées d'un coup

// Une image du bloc.
struct ImageFlot {
    cv::Rect boite;        // endroit caché et un peu autour (taille de repérage)
    cv::Mat cache;         // 8U, dans la boîte : 255 = caché
    cv::Mat vers[2];       // 16SC2 (64es de pixel), dans la boîte : mouvement vers l'image d'avant (0) et d'après (1) ; vide = coupure
    cv::Rect cadre;        // pixels gardés (pleine définition) : tout ce qui peut servir de source
    cv::Mat pixels;        // BGR
    std::vector<uint8_t> jpeg; // à la place de « pixels » quand la mémoire ne suffit pas
};

// Point caché -> source : numéro d'image et place (taille de repérage, dans toute l'image).
struct Carte {
    cv::Rect boite;
    cv::Mat image;  // 16S, -1 = inconnu
    cv::Mat place;  // 32FC2
    cv::Mat invente; // 8U : la source est un point inventé
    int lire(int x, int y, cv::Point2f &p, bool &inv) const
    {
        if (image.empty() || !boite.contains(cv::Point(x, y)))
            return -1;
        x -= boite.x;
        y -= boite.y;
        p = place.at<cv::Point2f>(y, x);
        inv = invente.at<uint8_t>(y, x) != 0;
        return image.at<int16_t>(y, x);
    }
    void creer(const cv::Rect &b)
    {
        boite = b;
        image = cv::Mat(b.size(), CV_16S, cv::Scalar(-1));
        place = cv::Mat::zeros(b.size(), CV_32FC2);
        invente = cv::Mat::zeros(b.size(), CV_8U);
    }
    void mettre(int x, int y, int im, cv::Point2f p, bool inv)
    {
        image.at<int16_t>(y - boite.y, x - boite.x) = int16_t(im);
        place.at<cv::Point2f>(y - boite.y, x - boite.x) = p;
        invente.at<uint8_t>(y - boite.y, x - boite.x) = inv ? 255 : 0;
    }
};

// Mouvement mesuré là où « bon » est vrai, prolongé ailleurs dans « zone » : d'un bord à l'autre de la ligne et de la
// colonne, surtout dans le sens le plus court. Les lignes comptent plus : le long d'une ligne, le sol est à la même
// distance, donc bouge pareil (mélanger le sol et ce qui est derrière déformerait l'horizon).
static cv::Mat prolonger(const cv::Mat &flot, const cv::Mat &bon, const cv::Rect &zone)
{
    cv::Mat v = flot(zone).clone();
    const cv::Mat ici = bon(zone);
    const int L = zone.width, H = zone.height;
    struct Bord {
        cv::Vec2f v{0, 0};
        float d = -1; // distance au bord (-1 : pas de bord)
    };
    std::vector<Bord> bords(size_t(L) * size_t(H) * 4);
    // moyenne glissante des derniers points mesurés en arrivant au trou, sur toute la largeur de l'image
    auto parcourir = [&](int cote, cv::Point depart, cv::Point pas, int longueur) {
        Bord b;
        for (int i = 0; i < longueur; ++i) {
            const cv::Point p = depart + pas * i;
            if (bon.at<uint8_t>(p)) {
                const cv::Vec2f m = flot.at<cv::Vec2f>(p);
                b.v = b.d < 0 ? m : b.v + (m - b.v) * 0.12f;
                b.d = 0;
            } else if (b.d >= 0) {
                b.d += 1;
                if (zone.contains(p))
                    bords[(size_t(p.y - zone.y) * size_t(L) + size_t(p.x - zone.x)) * 4 + size_t(cote)] = b;
            }
        }
    };
    for (int y = zone.y; y < zone.br().y; ++y) {
        parcourir(0, {0, y}, {1, 0}, flot.cols);
        parcourir(1, {flot.cols - 1, y}, {-1, 0}, flot.cols);
    }
    for (int x = zone.x; x < zone.br().x; ++x) {
        parcourir(2, {x, 0}, {0, 1}, flot.rows);
        parcourir(3, {x, flot.rows - 1}, {0, -1}, flot.rows);
    }
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < L; ++x) {
            if (ici.at<uint8_t>(y, x))
                continue;
            const Bord *b = &bords[(size_t(y) * size_t(L) + size_t(x)) * 4];
            cv::Vec2f somme(0, 0);
            float total = 0;
            for (int s = 0; s < 4; s += 2) { // ligne, colonne
                const Bord &p = b[s], &q = b[s + 1];
                cv::Vec2f m;
                float large;
                if (p.d > 0 && q.d > 0) {
                    m = (p.v * q.d + q.v * p.d) * (1 / (p.d + q.d));
                    large = p.d + q.d;
                } else if (p.d > 0 || q.d > 0) {
                    const Bord &o = p.d > 0 ? p : q;
                    m = o.v;
                    large = 3 * o.d;
                } else {
                    continue;
                }
                const float poids = (s == 0 ? 8.f : 1.f) / (large * large * large);
                somme += m * poids;
                total += poids;
            }
            v.at<cv::Vec2f>(y, x) = total > 0 ? somme * (1 / total) : cv::Vec2f(0, 0);
        }
    const cv::Mat trou = ici == 0;
    for (int i = 0; i < 4; ++i) { // lignes voisines accordées
        cv::Mat b;
        cv::GaussianBlur(v, b, cv::Size(0, 0), 1.5);
        b.copyTo(v, trou);
    }
    return v;
}

// Refait les images b0 à b1 (parmi w0 à w1, images de « base » + indice). progres : 0 à 1. Renvoie 0, ou un code d'erreur
// (message déjà écrit).
static int remplirParFlot(Lecteur &v, Lama &lama, EcrivainTexte &ecr, const Masques &etendus, const Masques &interdits, int base,
                          int w0, int w1, int b0, int b1, const std::function<void(double)> &progres)
{
    const int L = v.L, H = v.H, l = interdits.l, h = interdits.h, n = w1 - w0 + 1;
    const double f = double(L) / l;
    const cv::Rect tout(0, 0, l, h), toutG(0, 0, L, H);
    const cv::Mat noyau9 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(9, 9));
    std::vector<ImageFlot> im(static_cast<size_t>(n));

    auto boiteDe = [&](int i, int marge) { // endroit caché de l'image i
        if (i < 0 || i >= n || interdits.vide(w0 + i))
            return cv::Rect();
        cv::Rect r = cv::boundingRect(interdits.lire(w0 + i));
        if (r.area() > 0)
            r = cv::Rect(r.x - marge, r.y - marge, r.width + 2 * marge, r.height + 2 * marge) & tout;
        return r;
    };

    if (std::getenv("PIXANE_DIAG"))
        std::fprintf(stderr, "flot debut %lld\n", (long long)GetTickCount64());
    // ---------- 1) mouvement du décor, pixels gardés
    auto dis = cv::DISOpticalFlow::create(cv::DISOpticalFlow::PRESET_MEDIUM);
    cv::Mat image, gris, grisAvant, pleineAvant, cacheAvant;
    double memoire = 0, divergence = 0;
    int numero = -1, mesures = 0;
    float grandAvant = 0; // plus grand mouvement vers l'image d'avant
    const size_t budget = size_t(2) << 30;
    auto garder = [&](int i, const cv::Mat &pleine, float grand) { // pixels de i atteints depuis i - 1 et i + 1
        cv::Rect r = boiteDe(i - 1, 0) | boiteDe(i, 0) | boiteDe(i + 1, 0);
        if (r.area() == 0)
            return;
        const int m = int(std::ceil(std::min(grand, 120.f))) + 14;
        r = cv::Rect(r.x - m, r.y - m, r.width + 2 * m, r.height + 2 * m) & tout;
        const cv::Rect g = cv::Rect(cv::Point(int(r.x * f), int(r.y * f)),
                                    cv::Point(int(std::ceil(r.br().x * f)), int(std::ceil(r.br().y * f)))) & toutG;
        im[size_t(i)].cadre = g;
        memoire += 3.0 * g.area();
        if (memoire < double(budget))
            im[size_t(i)].pixels = pleine(g).clone();
        else
            cv::imencode(".jpg", pleine(g), im[size_t(i)].jpeg, {cv::IMWRITE_JPEG_QUALITY, 98});
    };
    auto ajouterImage = [&](int i, const cv::Mat &pleine) { // dans l'ordre
        cv::Mat petite;
        cv::resize(pleine, petite, cv::Size(l, h), 0, 0, cv::INTER_AREA);
        cv::cvtColor(petite, gris, cv::COLOR_BGR2GRAY);
        ImageFlot &x = im[size_t(i)];
        const cv::Mat cache = interdits.lire(w0 + i);
        x.boite = boiteDe(i, 1);
        if (x.boite.area() > 0)
            x.cache = cache(x.boite).clone();
        float grand = 0;
        if (i > 0 && (x.boite.area() > 0 || im[size_t(i - 1)].boite.area() > 0)) {
            cv::Mat a, r; // avant -> i, i -> avant
            dis->calc(grisAvant, gris, a);
            dis->calc(gris, grisAvant, r);
            auto coherent = [&](const cv::Mat &p, const cv::Mat &q) {
                cv::Mat carte(p.size(), CV_32FC2), retour, bon(p.size(), CV_8U);
                for (int yy = 0; yy < p.rows; ++yy)
                    for (int xx = 0; xx < p.cols; ++xx)
                        carte.at<cv::Vec2f>(yy, xx) = cv::Vec2f(float(xx), float(yy)) + p.at<cv::Vec2f>(yy, xx);
                cv::remap(q, retour, carte, cv::noArray(), cv::INTER_LINEAR, cv::BORDER_CONSTANT, cv::Scalar(1e4, 1e4));
                for (int yy = 0; yy < p.rows; ++yy)
                    for (int xx = 0; xx < p.cols; ++xx) {
                        const cv::Vec2f d = p.at<cv::Vec2f>(yy, xx) + retour.at<cv::Vec2f>(yy, xx);
                        bon.at<uint8_t>(yy, xx) = d[0] * d[0] + d[1] * d[1] < 1.f ? 255 : 0;
                    }
                return bon;
            };
            cv::Mat dA, dI;
            cv::dilate(cacheAvant, dA, noyau9);
            cv::dilate(cache, dI, noyau9);
            cv::Mat bonA = coherent(a, r), bonR = coherent(r, a);
            const int visibles = cv::countNonZero(dA == 0);
            bonA.setTo(0, dA);
            bonR.setTo(0, dI);
            if (cv::countNonZero(bonA) > std::max(200, visibles / 8)) { // sinon : coupure, rien n'est suivi
                auto mettre = [&](ImageFlot &y, int cote, const cv::Mat &flot, const cv::Mat &bon) {
                    if (y.boite.area() == 0)
                        return;
                    const cv::Mat p = prolonger(flot, bon, y.boite);
                    double g = 0;
                    cv::minMaxLoc(cv::abs(p.reshape(1)), nullptr, &g);
                    grand = std::max(grand, float(g));
                    p.convertTo(y.vers[cote], CV_16S, 64);
                };
                mettre(im[size_t(i - 1)], 1, a, bonA);
                mettre(x, 0, r, bonR);
                // la caméra avance (le décor s'écarte) ou recule ?
                double sx = 0, sy = 0, sxx = 0, sxy = 0;
                int k = 0;
                for (int yy = 0; yy < h; yy += 8)
                    for (int xx = 0; xx < l; xx += 8)
                        if (bonA.at<uint8_t>(yy, xx)) {
                            const cv::Vec2f d = a.at<cv::Vec2f>(yy, xx);
                            sx += xx, sy += d[0], sxx += double(xx) * xx, sxy += double(xx) * d[0], ++k;
                        }
                const double det = k * sxx - sx * sx;
                if (k > 50 && det > 0) {
                    divergence += (k * sxy - sx * sy) / det;
                    ++mesures;
                }
            }
        }
        if (i > 0)
            garder(i - 1, pleineAvant, std::max(grand, grandAvant));
        grandAvant = grand;
        cv::swap(gris, grisAvant);
        pleineAvant = pleine.clone();
        cacheAvant = cache;
        progres(0.5 * (i + 1) / n);
    };
    v.aller(double(base + w0) / v.ips - 1.0);
    int attendu = 0;
    cv::Mat derniereImage;
    while (attendu < n && v.suivante(image, numero)) {
        const int i = numero - base - w0;
        if (i < 0) {
            image.copyTo(derniereImage);
            continue;
        }
        while (attendu < std::min(i, n)) // images manquantes : la précédente
            ajouterImage(attendu++, derniereImage.empty() ? image : derniereImage);
        if (attendu < n)
            ajouterImage(attendu++, image);
        image.copyTo(derniereImage);
    }
    while (attendu < n && !derniereImage.empty())
        ajouterImage(attendu++, derniereImage);
    if (attendu < n) {
        std::printf("erreur video\n");
        return 2;
    }
    garder(n - 1, pleineAvant, grandAvant);
    pleineAvant.release();

    if (std::getenv("PIXANE_DIAG"))
        std::fprintf(stderr, "flot fini %lld\n", (long long)GetTickCount64());

    // ---------- 2) chaque point caché suivi d'image en image
    const int sens = mesures > 0 && divergence / mesures < 0 ? -1 : 1; // 1 : la caméra avance, de la fin vers le début
    auto cacheA = [&](int i, int x, int y) {
        const ImageFlot &q = im[size_t(i)];
        return q.boite.contains(cv::Point(x, y)) && q.cache.at<uint8_t>(y - q.boite.y, x - q.boite.x) != 0;
    };
    // Trajectoire de chaque point caché de t dans un sens, jusqu'à la première image où il est visible (« longueur »
    // images au plus). Arrêtée avant (bord de l'image, coupure, fin) : la dernière image atteinte, avec « inventé ».
    auto suivre = [&](int t, int pas, int longueur, bool garderArretees) {
        const ImageFlot &q = im[size_t(t)];
        Carte c;
        if (q.boite.area() == 0)
            return c;
        c.creer(q.boite);
        cv::parallel_for_(cv::Range(q.boite.y, q.boite.br().y), [&](const cv::Range &lignes) {
            for (int y = lignes.start; y < lignes.end; ++y)
                for (int x = q.boite.x; x < q.boite.br().x; ++x) {
                    if (!q.cache.at<uint8_t>(y - q.boite.y, x - q.boite.x))
                        continue;
                    float px = float(x), py = float(y);
                    int u = t;
                    bool vu = false;
                    for (int k = 0; k < longueur; ++k) {
                        const ImageFlot &a = im[size_t(u)];
                        const cv::Mat &flot = a.vers[pas > 0];
                        if (u + pas < 0 || u + pas >= n || flot.empty())
                            break;
                        // mouvement au point exact (px, py), entre quatre cellules
                        const float gx = std::clamp(px - a.boite.x, 0.f, float(a.boite.width - 1));
                        const float gy = std::clamp(py - a.boite.y, 0.f, float(a.boite.height - 1));
                        const int x0 = std::min(int(gx), std::max(0, a.boite.width - 2)), y0 = std::min(int(gy), std::max(0, a.boite.height - 2));
                        const int x1 = std::min(x0 + 1, a.boite.width - 1), y1 = std::min(y0 + 1, a.boite.height - 1);
                        const float ax = gx - x0, ay = gy - y0;
                        const cv::Vec2s *l0 = flot.ptr<cv::Vec2s>(y0), *l1 = flot.ptr<cv::Vec2s>(y1);
                        float d[2];
                        for (int i = 0; i < 2; ++i)
                            d[i] = ((l0[x0][i] * (1 - ax) + l0[x1][i] * ax) * (1 - ay) + (l1[x0][i] * (1 - ax) + l1[x1][i] * ax) * ay) / 64.f;
                        const float nx = px + d[0], ny = py + d[1];
                        if (nx < 1 || ny < 1 || nx >= l - 2 || ny >= h - 2)
                            break;
                        px = nx;
                        py = ny;
                        u += pas;
                        if (!cacheA(u, cvRound(px), cvRound(py))) {
                            vu = true;
                            break;
                        }
                    }
                    if (vu || (garderArretees && u != t))
                        c.mettre(x, y, u, cv::Point2f(px, py), !vu);
                }
        });
        return c;
    };

    // pixels d'une image source (JPEG : quelques-unes gardées ouvertes)
    std::map<int, cv::Mat> ouvertes;
    auto pixels = [&](int i) -> const cv::Mat & {
        ImageFlot &q = im[size_t(i)];
        if (!q.pixels.empty() || q.jpeg.empty())
            return q.pixels;
        auto it = ouvertes.find(i);
        if (it == ouvertes.end()) {
            if (ouvertes.size() > 150)
                ouvertes.clear();
            it = ouvertes.emplace(i, cv::imdecode(q.jpeg, cv::IMREAD_COLOR)).first;
        }
        return it->second;
    };
    const int portee = int(std::lround(PORTEE * v.ips));
    cv::Mat corrAvant; // correction de lumière de l'image précédente
    cv::Rect boiteCorr;
    std::set<int> inventees; // images dont une partie a été inventée (déjà nettoyées)
    const int cote = std::max(512, int(std::lround(512 * L / 1920.0))); // carré montré à LaMa

    // ---------- 3) les images, l'une après l'autre ; ce qui manque est inventé une fois
    for (int k = 0; k < n; ++k) {
        const int t = sens > 0 ? n - 1 - k : k;
        ImageFlot &q = im[size_t(t)];
        progres(0.5 + 0.5 * k / n);
        if (q.boite.area() == 0 || q.cadre.area() == 0)
            continue;
        Carte c = suivre(t, sens, n, true);
        const cv::Mat ici = pixels(t); // image telle qu'elle est
        const Carte autre = suivre(t, -sens, portee, false);
        std::vector<cv::Point> manquants;
        for (int y = q.boite.y; y < q.boite.br().y; ++y)
            for (int x = q.boite.x; x < q.boite.br().x; ++x) {
                if (!q.cache.at<uint8_t>(y - q.boite.y, x - q.boite.x))
                    continue;
                cv::Point2f pc, pa;
                bool ic = false, ia = false;
                const int sc = c.lire(x, y, pc, ic), sa = autre.lire(x, y, pa, ia);
                // l'image réelle la plus proche ; l'autre côté du temps n'est pas pris de trop loin
                if (sa >= 0 && std::abs(sa - t) < portee && (sc < 0 || ic || std::abs(sa - t) < std::abs(sc - t)))
                    c.mettre(x, y, sa, pa, false);
                else if (sc < 0)
                    manquants.emplace_back(x, y);
            }
        cv::Mat trou; // cellules à inventer (taille de repérage, toute l'image)
        if (!manquants.empty()) {
            trou = cv::Mat::zeros(h, l, CV_8U);
            for (const cv::Point &p : manquants)
                trou.at<uint8_t>(p) = 255;
            cv::Mat gros;
            cv::morphologyEx(trou, gros, cv::MORPH_OPEN, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5)));
            if (cv::countNonZero(gros) < 60) {
                // petits restes : la source des points voisins, prolongée
                for (int tour = 0; tour < 40 && !manquants.empty(); ++tour) {
                    std::vector<cv::Point> encore;
                    std::vector<std::tuple<cv::Point, int, cv::Point2f, bool>> trouves;
                    for (const cv::Point &p : manquants) {
                        bool fait = false;
                        for (const cv::Point d : {cv::Point(-1, 0), cv::Point(1, 0), cv::Point(0, -1), cv::Point(0, 1)}) {
                            const cv::Point o = p + d;
                            if (!tout.contains(o))
                                continue;
                            cv::Point2f s;
                            bool inv = false;
                            int si = c.lire(o.x, o.y, s, inv);
                            if (si < 0 && !cacheA(t, o.x, o.y)) // à côté, l'image elle-même
                                si = t, s = o;
                            if (si < 0)
                                continue;
                            trouves.emplace_back(p, si, si == t ? s : s - cv::Point2f(d), inv);
                            fait = true;
                            break;
                        }
                        if (!fait)
                            encore.push_back(p);
                    }
                    for (const auto &[p, si, s, inv] : trouves)
                        c.mettre(p.x, p.y, si, s, inv);
                    manquants = std::move(encore);
                }
                trou.release();
            }
        }

        // image refaite : chaque pixel caché pris à sa source, en pleine définition
        cv::Mat refait = pixels(t).clone();
        const cv::Rect zoneG = cv::Rect(cv::Point(int(q.boite.x * f), int(q.boite.y * f)),
                                        cv::Point(int(std::ceil(q.boite.br().x * f)), int(std::ceil(q.boite.br().y * f)))) & q.cadre;
        // deux cellules voisines qui ne viennent pas du même endroit : raccord
        auto lireCellule = [&](int x, int y, cv::Point2f &s) {
            bool inv = false;
            if (x < 0 || y < 0 || x >= l || y >= h)
                return -1;
            if (cacheA(t, x, y))
                return c.lire(x, y, s, inv);
            s = cv::Point2f(float(x), float(y));
            return t;
        };
        auto raccord = [&](int sa, const cv::Point2f &a, int sb, const cv::Point2f &b, int dx, int dy) {
            if (std::abs(sa - sb) > 3)
                return true;
            const float ex = std::abs(b.x - a.x - dx), ey = std::abs(b.y - a.y - dy);
            return sa == sb ? ex > 1.5f || ey > 1.5f : ex > 6 || ey > 6;
        };
        // pixel propre d'une source : pas l'élément lui-même ni son halo
        auto propre = [&](int si, const cv::Point2f &o) {
            return inventees.count(si) > 0 || !cacheA(si, cvRound(o.x), cvRound(o.y));
        };
        // couleur moyenne autour d'un point d'une source (taille de repérage)
        auto couleur = [&](int si, cv::Point2f s, cv::Vec3f &v3) {
            if (!propre(si, s))
                return false;
            const cv::Mat &m = si == t ? ici : pixels(si);
            const cv::Rect &cd = im[size_t(si)].cadre;
            const int cx = int((s.x + 0.5) * f) - cd.x, cy = int((s.y + 0.5) * f) - cd.y, r = std::max(1, int(f));
            if (m.empty() || cx < r || cy < r || cx >= m.cols - r || cy >= m.rows - r)
                return false;
            cv::Vec3f somme(0, 0, 0);
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i)
                    somme += cv::Vec3f(m.at<cv::Vec3b>(cy + j * r, cx + i * r));
            v3 = somme * (1 / 9.f);
            return true;
        };
        // ---- lumière : correction douce qui efface les sauts aux raccords
        const int bl = q.boite.width, bh = q.boite.height;
        cv::Mat corr = cv::Mat::zeros(q.boite.size(), CV_32FC3);
        {
            // départ : la correction de l'image voisine
            const cv::Rect commun = q.boite & boiteCorr;
            if (commun.area() > 0)
                corrAvant(commun - boiteCorr.tl()).copyTo(corr(commun - q.boite.tl()));
            std::vector<cv::Vec3f> saut[2]; // vers la droite, vers le bas : différence voulue corr(voisin) - corr(ici)
            std::vector<uint8_t> lien[2], libre(size_t(bl) * size_t(bh), 0);
            for (int k2 = 0; k2 < 2; ++k2) {
                saut[k2].assign(libre.size(), cv::Vec3f(0, 0, 0));
                lien[k2].assign(libre.size(), 0);
            }
            for (int y = 0; y < bh; ++y)
                for (int x = 0; x < bl; ++x) {
                    const int X = x + q.boite.x, Y = y + q.boite.y;
                    cv::Point2f a;
                    const int sa = lireCellule(X, Y, a);
                    const size_t i = size_t(y) * size_t(bl) + size_t(x);
                    libre[i] = sa >= 0 && cacheA(t, X, Y);
                    if (!libre[i])
                        corr.at<cv::Vec3f>(y, x) = cv::Vec3f(0, 0, 0);
                    for (int k2 = 0; k2 < 2; ++k2) {
                        const int dx = k2 == 0, dy = k2 == 1;
                        if (x + dx >= bl || y + dy >= bh || sa < 0)
                            continue;
                        cv::Point2f b;
                        const int sb = lireCellule(X + dx, Y + dy, b);
                        if (sb < 0)
                            continue;
                        lien[k2][i] = 1;
                        if (!raccord(sa, a, sb, b, dx, dy))
                            continue;
                        cv::Vec3f aa, ab, ba, bb;
                        const cv::Point2f d(static_cast<float>(dx), static_cast<float>(dy));
                        cv::Vec3f j(0, 0, 0);
                        float nb = 0;
                        if (couleur(sa, a, aa) && couleur(sb, b - d, ba))
                            j += ba - aa, nb += 1;
                        if (couleur(sa, a + d, ab) && couleur(sb, b, bb))
                            j += bb - ab, nb += 1;
                        if (nb > 0) {
                            j *= -1 / nb;
                            const float m = std::max({std::abs(j[0]), std::abs(j[1]), std::abs(j[2])});
                            if (m > 14) // plutôt un dessin différent qu'une lumière différente
                                j *= 14 / m;
                            saut[k2][i] = j;
                        }
                    }
                }
            for (int tour = 0; tour < 40; ++tour)
                for (int y = 0; y < bh; ++y) {
                    cv::Vec3f *ligne = corr.ptr<cv::Vec3f>(y);
                    for (int x = 0; x < bl; ++x) {
                        const size_t i = size_t(y) * size_t(bl) + size_t(x);
                        if (!libre[i])
                            continue;
                        cv::Vec3f somme(0, 0, 0);
                        float nb = 0;
                        if (lien[0][i])
                            somme += ligne[x + 1] - saut[0][i], nb += 1;
                        if (x > 0 && lien[0][i - 1])
                            somme += ligne[x - 1] + saut[0][i - 1], nb += 1;
                        if (lien[1][i])
                            somme += corr.at<cv::Vec3f>(y + 1, x) - saut[1][i], nb += 1;
                        if (y > 0 && lien[1][i - size_t(bl)])
                            somme += corr.at<cv::Vec3f>(y - 1, x) + saut[1][i - size_t(bl)], nb += 1;
                        if (nb > 0)
                            ligne[x] += (somme * (1 / (nb + 0.03f)) - ligne[x]) * 1.5f; // 0,03 : reste près des raccords
                    }
                }
            corr = cv::max(cv::min(corr, 45.0), -45.0);
            corrAvant = corr.clone();
            boiteCorr = q.boite;
        }
        // ---- chaque pixel : sa source, et celle d'en face tout près d'un raccord
        struct Prise {
            std::vector<cv::Point> ou;
            std::vector<cv::Point2f> de;
            std::vector<float> poids;
        };
        std::map<int, Prise> parSource;
        constexpr int FONDU = 4; // cellules
        for (int Y = zoneG.y; Y < zoneG.br().y; ++Y)
            for (int X = zoneG.x; X < zoneG.br().x; ++X) {
                const double gx = (X + 0.5) / f - 0.5, gy = (Y + 0.5) / f - 0.5;
                const int cx = std::clamp(int(std::lround(gx)), 0, l - 1), cy = std::clamp(int(std::lround(gy)), 0, h - 1);
                cv::Point2f s;
                bool inv = false;
                const int si = cacheA(t, cx, cy) ? c.lire(cx, cy, s, inv) : -1;
                if (si < 0)
                    continue;
                // place exacte : mélange des cellules voisines qui ont la même source (et qui se suivent)
                const int x0 = int(std::floor(gx)), y0 = int(std::floor(gy));
                double px = 0, py = 0, pt = 0;
                for (int j = 0; j < 2; ++j)
                    for (int i = 0; i < 2; ++i) {
                        const double poids = (i ? gx - x0 : 1 - gx + x0) * (j ? gy - y0 : 1 - gy + y0);
                        cv::Point2f o;
                        bool oi = false;
                        if (poids <= 0 || c.lire(x0 + i, y0 + j, o, oi) != si || std::abs(o.x - s.x) > 2.5f || std::abs(o.y - s.y) > 2.5f)
                            continue;
                        px += poids * (o.x + gx - (x0 + i));
                        py += poids * (o.y + gy - (y0 + j));
                        pt += poids;
                    }
                if (pt < 0.05) {
                    px = s.x + gx - cx;
                    py = s.y + gy - cy;
                    pt = 1;
                }
                auto prendre = [&](int source, double qx, double qy, float poids) {
                    Prise &pr = parSource[source];
                    pr.ou.emplace_back(X - q.cadre.x, Y - q.cadre.y);
                    pr.de.emplace_back(float((qx + 0.5) * f - 0.5), float((qy + 0.5) * f - 0.5));
                    pr.poids.push_back(poids);
                };
                prendre(si, px / pt, py / pt, 1);
                for (const cv::Point d : {cv::Point(-1, 0), cv::Point(1, 0), cv::Point(0, -1), cv::Point(0, 1)}) {
                    cv::Point2f a = s;
                    int sa = si;
                    for (int k2 = 1; k2 <= FONDU; ++k2) {
                        cv::Point2f b;
                        const int sb = lireCellule(cx + d.x * k2, cy + d.y * k2, b);
                        if (sb < 0)
                            break;
                        if (raccord(sa, a, sb, b, d.x, d.y)) {
                            const double bord = std::abs((d.x ? gx - cx : gy - cy) * (d.x + d.y) * -1 + k2 - 0.5);
                            const float poids = float(std::max(0.0, 1 - bord / FONDU));
                            const cv::Point2f o(float(b.x + gx - (cx + d.x * k2)), float(b.y + gy - (cy + d.y * k2)));
                            if (poids > 0.02f && sb != t && propre(sb, o))
                                prendre(sb, o.x, o.y, poids);
                            break;
                        }
                        a = b;
                        sa = sb;
                    }
                }
            }
        cv::Mat somme = cv::Mat::zeros(refait.size(), CV_32FC4);
        for (auto &[si, p] : parSource) {
            const cv::Mat &src = pixels(si);
            if (src.empty())
                continue;
            const cv::Point2f o(float(im[size_t(si)].cadre.x), float(im[size_t(si)].cadre.y));
            for (cv::Point2f &z : p.de)
                z -= o;
            for (size_t a = 0; a < p.de.size(); a += 30000) { // remap : moins de 32768 de large
                const int m = int(std::min<size_t>(30000, p.de.size() - a));
                cv::Mat r;
                cv::remap(src, r, cv::Mat(1, m, CV_32FC2, p.de.data() + a), cv::noArray(), cv::INTER_CUBIC, cv::BORDER_REPLICATE);
                for (int i = 0; i < m; ++i) {
                    const cv::Vec3b &w = r.at<cv::Vec3b>(0, i);
                    const float k2 = p.poids[a + size_t(i)];
                    somme.at<cv::Vec4f>(p.ou[a + size_t(i)]) += cv::Vec4f(w[0] * k2, w[1] * k2, w[2] * k2, k2);
                }
            }
        }
        {
            cv::Mat corrG;
            cv::resize(corr, corrG, zoneG.size(), 0, 0, cv::INTER_LINEAR);
            const cv::Point o = zoneG.tl() - q.cadre.tl();
            for (int y = 0; y < zoneG.height; ++y)
                for (int x = 0; x < zoneG.width; ++x) {
                    const cv::Vec4f &w = somme.at<cv::Vec4f>(y + o.y, x + o.x);
                    if (w[3] <= 0)
                        continue;
                    const cv::Vec3f &d = corrG.at<cv::Vec3f>(y, x);
                    cv::Vec3b &z = refait.at<cv::Vec3b>(y + o.y, x + o.x);
                    for (int i = 0; i < 3; ++i)
                        z[i] = cv::saturate_cast<uint8_t>(w[i] / w[3] + d[i]);
                }
        }

        if (!trou.empty()) { // visible nulle part : inventé, en voyant tout ce qui l'entoure
            cv::Mat pleine;
            v.aller(double(base + w0 + t) / v.ips - 1.0);
            while (v.suivante(image, numero) && numero - base - w0 <= t)
                image.copyTo(pleine);
            if (pleine.empty()) {
                std::printf("erreur video\n");
                return 2;
            }
            refait.copyTo(pleine(q.cadre));
            cv::Mat trouG;
            cv::resize(trou, trouG, cv::Size(L, H), 0, 0, cv::INTER_NEAREST);
            try {
                // de haut en bas (ou de gauche à droite), par carrés ; chacun voit ce qui est déjà inventé
                for (const cv::Rect &r0 : petitesParties(trou, f)) {
                    const cv::Rect r = cv::Rect(int(r0.x * f), int(r0.y * f), int(r0.width * f) + 1, int(r0.height * f) + 1) & toutG;
                    const int ct = std::max(cote, int(1.6 * std::max(r.width, r.height)));
                    const int gx = std::clamp(r.x + r.width / 2 - ct / 2, 0, std::max(0, L - ct));
                    const int gy = std::clamp(r.y + r.height / 2 - ct / 2, 0, std::max(0, H - ct));
                    const cv::Rect g = cv::Rect(gx, gy, ct, ct) & toutG;
                    cv::Mat invente = lama.remplir(pleine(g), trouG(g));
                    if (!std::getenv("PIXANE_SANS_DETAIL")) // LaMa réduit : le petit détail repris de la vraie image
                        invente = detailReel(pleine(g), trouG(g), invente, std::max(g.width, g.height) / 512.0);
                    if (!affinage::adresse.actif())
                        if (const char *e = std::getenv("PIXANE_AFFINER"))
                            affinage::adresse = affinage::lire(e);
                    // redessiné à pleine définition par Flux Fill (petite partie : LaMa n'a rien réduit, déjà net)
                    if (affinage::adresse.actif() && std::max(g.width, g.height) > 600) {
                        cv::Mat fond = pleine(g).clone();
                        invente.copyTo(fond, trouG(g));
                        const cv::Mat a = affinage::affiner(affinage::adresse, fond, trouG(g), uint64_t(base + w0 + t) * 7919 + r.x);
                        if (!a.empty())
                            invente = a;
                        else
                            std::fprintf(stderr, "affinage impossible : LaMa gardé\n");
                    }
                    {   // même teinte que ce qui entoure : moyenne juste dehors (vrai) moins juste dedans (inventé), prolongée
                        const cv::Mat dans = trouG(g) > 0;
                        cv::Mat large, etroit;
                        cv::dilate(dans, large, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(33, 33)));
                        cv::erode(dans, etroit, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(33, 33)));
                        const double sigma = std::max(12.0, ct / 40.0);
                        auto moyenne = [&](const cv::Mat &de, const cv::Mat &ou, cv::Mat &confiance) {
                            cv::Mat num, w, w3;
                            de.convertTo(num, CV_32FC3);
                            ou.convertTo(w, CV_32F, 1.0 / 255);
                            cv::merge(std::vector<cv::Mat>{w, w, w}, w3);
                            cv::multiply(num, w3, num);
                            cv::resize(num, num, cv::Size(), 0.25, 0.25, cv::INTER_AREA);
                            cv::resize(w3, confiance, cv::Size(), 0.25, 0.25, cv::INTER_AREA);
                            cv::GaussianBlur(num, num, cv::Size(0, 0), sigma / 4);
                            cv::GaussianBlur(confiance, confiance, cv::Size(0, 0), sigma / 4);
                            cv::Mat m;
                            cv::divide(num, cv::max(confiance, 1e-4), m);
                            return m;
                        };
                        cv::Mat c1, c2;
                        const cv::Mat dehorsM = moyenne(pleine(g), large & ~dans, c1);
                        const cv::Mat dedansM = moyenne(invente, dans & ~etroit, c2);
                        // l'écart ne vaut que près du bord : diffusé ensuite, pondéré par ce qu'on y voit
                        cv::Mat poids = cv::min(c1, c2), num;
                        cv::Mat ecart = cv::max(cv::min(dehorsM - dedansM, 12.0), -12.0);
                        cv::multiply(ecart, poids, num);
                        cv::GaussianBlur(num, num, cv::Size(0, 0), sigma / 4);
                        cv::GaussianBlur(poids, poids, cv::Size(0, 0), sigma / 4);
                        cv::divide(num, cv::max(poids, 0.005), num);
                        cv::resize(num, num, invente.size(), 0, 0, cv::INTER_LINEAR);
                        cv::add(invente, num, invente, cv::noArray(), CV_8UC3);
                    }
                    invente(r - g.tl()).copyTo(pleine(r), trouG(r));
                    trouG(r).setTo(0);
                }
            } catch (const Ort::Exception &e) {
                std::printf("erreur calcul %s\n", e.what());
                return 4;
            }
            pleine(q.cadre).copyTo(refait);
            for (const cv::Point &p : manquants)
                c.mettre(p.x, p.y, t, p, true);
            // cette image, avec ce qui est inventé, sert de source aux suivantes
            inventees.insert(t);
            q.pixels = refait.clone();
            q.jpeg.clear();
            ouvertes.erase(t);
            if (std::getenv("PIXANE_DIAG"))
                std::fprintf(stderr, "invente %d : %d points\n", base + w0 + t, int(manquants.size()));
        }

        // ---- recollé avec un bord adouci
        if (w0 + t < b0 || w0 + t > b1 || etendus.vide(w0 + t))
            continue;
        cv::Mat m, alpha, a8;
        cv::resize(etendus.lire(w0 + t), m, cv::Size(L, H), 0, 0, cv::INTER_LINEAR);
        m = m(q.cadre) > 127;
        cv::dilate(m, alpha, noyau9);
        alpha.convertTo(alpha, CV_32F, 1.0 / 255);
        cv::GaussianBlur(alpha, alpha, cv::Size(0, 0), 3);
        alpha = cv::min(alpha * 1.5, 1.0);
        alpha.convertTo(a8, CV_8U, 255);
        const cv::Rect r = cv::boundingRect(a8);
        if (r.area() == 0)
            continue;
        cv::Mat rgba;
        cv::cvtColor(refait(r), rgba, cv::COLOR_BGR2RGBA);
        std::vector<cv::Mat> canaux;
        cv::split(rgba, canaux);
        canaux[3] = a8(r).clone();
        for (int i = 0; i < 3; ++i)
            canaux[size_t(i)].setTo(0, canaux[3] == 0);
        cv::merge(canaux, rgba);
        if (!ecr.ajouter(base + w0 + t, cv::Rect(r.x + q.cadre.x, r.y + q.cadre.y, r.width, r.height), rgba)) {
            std::printf("erreur ecriture\n");
            return 4;
        }
    }
    return 0;
}
