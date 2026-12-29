// Traits droits coupés par un élément enlevé (traînées d'avion, fils, câbles ; 29/12/2026) : l'image redessinée est la même pour
// tout le plan, eux avancent. Ils en sont donc retirés, puis prolongés par calcul dans chaque image : place, direction,
// épaisseur et couleur mesurées au bord sur les images témoins, lissées sur tout le plan (rien ne tremble). Un trait qui
// ressort de l'autre côté est relié ; sinon il continue tout droit et se dissipe. Inclus par ia_plaque.inc.

struct Trait {
    std::vector<double> t;          // images où il a été vu
    std::vector<cv::Point2d> q;     // point où il entre dans l'élément
    std::vector<double> angle;      // direction, vers l'intérieur
    std::vector<cv::Vec3d> couleur; // clarté ajoutée au ciel, au milieu du trait
    std::vector<double> sigma;      // demi-épaisseur
    double q0[4] = {0, 0, 0, 0};    // droite ajustée : x = q0 + q1 t, y = q2 + q3 t
    double a0 = 0, s0 = 2;
    int autre = -1;                 // trait relié, de l'autre côté
    bool second = false;            // déjà tracé par l'autre
    int debut = 0;                  // place et clarté mesurées dans chaque image du plan, à partir de celle-ci
    std::vector<double> ecartN;     // place en travers du trait
    std::vector<cv::Vec3d> clarteN;
    size_t rang(double n) const { return size_t(std::clamp(int(std::lround(n)) - debut, 0, int(ecartN.size()) - 1)); }
    cv::Point2d droiteEn(double n) const { return {q0[0] + q0[1] * n, q0[2] + q0[3] * n}; }
    cv::Point2d travers() const { return {-std::sin(a0), std::cos(a0)}; }
    cv::Point2d place(double n) const
    {
        const cv::Point2d p = droiteEn(n), v = travers();
        return ecartN.empty() ? p : p + v * (ecartN[rang(n)] - p.dot(v));
    }
    cv::Vec3d clarte(double n) const // moyenne des mesures proches ; apparaît et disparaît en douceur
    {
        if (!clarteN.empty())
            return clarteN[rang(n)];
        cv::Vec3d c(0, 0, 0);
        double p = 0;
        const double pas = (t.back() - t.front()) / std::max<size_t>(1, t.size() - 1), large = std::max(3.0, 1.5 * pas);
        for (size_t i = 0; i < t.size(); ++i) {
            const double x = (n - t[i]) / large, w = std::exp(-0.5 * x * x) + 1e-9;
            c += couleur[i] * w;
            p += w;
        }
        const double avant = (t.front() - n) / large, apres = (n - t.back()) / large;
        return c * (1.0 / p) * std::clamp(1.6 - std::max(avant, apres), 0.0, 1.0);
    }
};

static cv::Mat sansTraits(const cv::Mat &x, double k) // l'image sans ses traits clairs et fins
{
    const int c = 2 * int(13 * k) + 1; // carré : bien plus rapide qu'un disque
    cv::Mat r;
    cv::morphologyEx(x, r, cv::MORPH_OPEN, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(c, c)));
    return r;
}

static bool droite(const std::vector<double> &t, const std::vector<double> &y, double &a, double &b) // y = a + b t
{
    double n = double(t.size()), st = 0, sy = 0, stt = 0, sty = 0;
    for (size_t i = 0; i < t.size(); ++i) {
        st += t[i];
        sy += y[i];
        stt += t[i] * t[i];
        sty += t[i] * y[i];
    }
    const double d = n * stt - st * st;
    if (std::abs(d) < 1e-9)
        return false;
    b = (n * sty - st * sy) / d;
    a = (sy - b * st) / n;
    return true;
}

static std::vector<Trait> chercherTraits(const std::vector<cv::Mat> &images, const std::vector<int> &numeros, const cv::Mat &masque,
                                         const cv::Mat &calme, double k)
{
    std::vector<Trait> pistes;
    const int L = masque.cols, H = masque.rows;
    const cv::Mat hors = masque == 0, anneau = elargir(masque, int(170 * k)) & ~elargir(masque, 3) & (calme > 0.5);
    const auto dans = [&](const cv::Point2d &p) { return p.x >= 1 && p.y >= 1 && p.x < L - 1 && p.y < H - 1; };
    struct Vu {
        cv::Point2d q;
        double angle;
        cv::Vec3d c;
        double sigma, force;
    };
    std::vector<cv::Mat> mesures; // traits fins de chaque image témoin
    for (size_t i = 0; i < images.size(); ++i) {
        cv::Mat x, gris, fin;
        images[i].convertTo(x, CV_32FC3);
        x = prolonger(x, hors);
        cv::Mat couleurs = x - sansTraits(x, k);
        cv::GaussianBlur(couleurs, couleurs, cv::Size(0, 0), std::max(0.6, 1.0 * k));
        cv::transform(couleurs, gris, cv::Matx13f(1.f / 3, 1.f / 3, 1.f / 3));
        gris.setTo(0, ~anneau);
        fin = gris > 3.5;
        const auto mesurer = [&](cv::Point2d q, cv::Point2d u, Vu &w, double autour) {
            // droite ajustée au milieu du trait, sur 130 lignes avant le bord
            std::vector<double> sv, dv;
            for (int passe = 0; passe < 2; ++passe) {
                const cv::Point2d v(-u.y, u.x);
                sv.clear();
                dv.clear();
                for (double r = 4; r < 135 * k; r += 1) {
                    double sp = 0, sd = 0;
                    for (double d = -autour; d <= autour; d += 0.5) {
                        const cv::Point2d p = q - u * r + v * d;
                        if (!dans(p))
                            continue;
                        const double z = std::max(0.f, gris.at<float>(int(p.y + 0.5), int(p.x + 0.5)) - 1.5f);
                        sp += z;
                        sd += z * d;
                    }
                    if (sp > 3) {
                        sv.push_back(-r);
                        dv.push_back(sd / sp);
                    }
                }
                double m, pente1;
                if (sv.size() < 50 * k || !droite(sv, dv, m, pente1) || std::abs(pente1) > 0.15) {
                    sv.clear();
                    break;
                }
                q += v * m;
                const double ang = std::atan2(u.y, u.x) + std::atan(pente1);
                u = {std::cos(ang), std::sin(ang)};
            }
            if (sv.empty())
                return false;
            // couleur et épaisseur, moyennes le long du trait
            const cv::Point2d v(-u.y, u.x);
            cv::Vec3d pic(0, 0, 0);
            double sp = 0, sd2 = 0;
            int combien = 0;
            for (double r = 4; r < 90 * k; r += 1) {
                if (!dans(q - u * r) || !anneau.at<uchar>(int((q - u * r).y), int((q - u * r).x)))
                    continue;
                const cv::Point2d c = q - u * r;
                pic += cv::Vec3d(couleurs.at<cv::Vec3f>(int(c.y + 0.5), int(c.x + 0.5)));
                ++combien;
                for (double d = -7 * k; d <= 7 * k; d += 0.5)
                    if (const cv::Point2d p = c + v * d; dans(p)) {
                        const double z = std::max(0.f, gris.at<float>(int(p.y + 0.5), int(p.x + 0.5)) - 1.f);
                        sp += z;
                        sd2 += z * d * d;
                    }
            }
            if (combien < 30 * k || sp <= 0)
                return false;
            pic *= 1.0 / combien;
            const double force = (pic[0] + pic[1] + pic[2]) / 3;
            if (force < 2.5)
                return false;
            w = {q, std::atan2(u.y, u.x), pic, std::clamp(std::sqrt(sd2 / sp), 1.0 * k, 4.0 * k), force};
            return true;
        };
        mesures.push_back(couleurs.clone());
        std::vector<cv::Vec4i> segments;
        cv::HoughLinesP(fin, segments, 1, CV_PI / 720, std::max(20, int(45 * k)), 65 * k, 14 * k);
        std::vector<Vu> vus;
        for (const cv::Vec4i &s : segments)
            for (int bout = 0; bout < 2; ++bout) {
                cv::Point2d a(s[0], s[1]), b(s[2], s[3]);
                if (bout)
                    std::swap(a, b);
                cv::Point2d u = (b - a) * (1.0 / std::max(1e-6, cv::norm(b - a)));
                auto entree = [&](cv::Point2d p, cv::Point2d &q) { // en avançant, où commence l'élément ?
                    for (int d = 0; d < int(60 * k) && dans(p); ++d, p += u)
                        if (masque.at<uchar>(int(p.y), int(p.x))) {
                            q = p;
                            return true;
                        }
                    return false;
                };
                cv::Point2d q;
                if (!entree(b, q))
                    continue;
                if (Vu w; mesurer(q, u, w, 6 * k) || mesurer(q, u, w, 3 * k)) // étroit : deux traits qui se rejoignent
                    vus.push_back(w);
            }
        std::sort(vus.begin(), vus.end(), [](const Vu &a, const Vu &b) { return a.force > b.force; });
        std::vector<Vu> gardes;
        for (const Vu &v : vus) {
            bool double_ = false;
            for (const Vu &g : gardes)
                double_ = double_ || cv::norm(v.q - g.q) < 7 * k;
            if (!double_)
                gardes.push_back(v);
        }
        for (const Vu &v : gardes) { // même trait que dans une image témoin d'avant ?
            Trait *meilleur = nullptr;
            double d = 14 * k;
            for (Trait &p : pistes) {
                if (p.t.back() == numeros[i] || std::abs(std::remainder(p.angle.back() - v.angle, 2 * CV_PI)) > 0.07)
                    continue;
                cv::Point2d attendu = p.q.back();
                if (p.q.size() >= 3)
                    attendu += (p.q.back() - p.q[p.q.size() - 3]) * ((numeros[i] - p.t.back()) / (p.t.back() - p.t[p.t.size() - 3]));
                if (const double e = cv::norm(attendu - v.q); e < d) {
                    d = e;
                    meilleur = &p;
                }
            }
            if (!meilleur) {
                pistes.emplace_back();
                meilleur = &pistes.back();
            }
            meilleur->t.push_back(numeros[i]);
            meilleur->q.push_back(v.q);
            meilleur->angle.push_back(v.angle);
            meilleur->couleur.push_back(v.c);
            meilleur->sigma.push_back(v.sigma);
        }
    }
    // Trait perdu en route (deux traînées qui se rejoignent, un véhicule devant) : cherché à la place prévue, le long de sa
    // direction. Sa clarté est mesurée telle quelle : s'il a vraiment disparu, elle tombe à presque rien.
    for (Trait &p : pistes) {
        if (p.t.size() < 4)
            continue;
        std::vector<double> xs, ys;
        for (const cv::Point2d &q : p.q) {
            xs.push_back(q.x);
            ys.push_back(q.y);
        }
        double x0, x1, y0, y1;
        if (!droite(p.t, xs, x0, x1) || !droite(p.t, ys, y0, y1))
            continue;
        Trait entier;
        for (size_t i = 0; i < images.size(); ++i) {
            const double t = numeros[i];
            if (const auto vu = std::find(p.t.begin(), p.t.end(), t); vu != p.t.end()) {
                const size_t j = size_t(vu - p.t.begin());
                entier.t.push_back(t);
                entier.q.push_back(p.q[j]);
                entier.angle.push_back(p.angle[j]);
                entier.couleur.push_back(p.couleur[j]);
                entier.sigma.push_back(p.sigma[j]);
                continue;
            }
            const size_t pres = size_t(std::min_element(p.t.begin(), p.t.end(), [&](double a, double b) { return std::abs(a - t) < std::abs(b - t); }) - p.t.begin());
            const cv::Point2d q = p.q[pres] + cv::Point2d(x1, y1) * (t - p.t[pres]), u(std::cos(p.angle[pres]), std::sin(p.angle[pres])), v(-u.y, u.x);
            cv::Vec3d meilleure(0, 0, 0);
            double force = 0, place = 0;
            for (double d = -7 * k; d <= 7 * k; d += 0.5) {
                cv::Vec3d c(0, 0, 0);
                int combien = 0;
                for (double r = 4; r < 90 * k; r += 1)
                    if (const cv::Point2d z = q - u * r + v * d; dans(z)) {
                        c += cv::Vec3d(mesures[i].at<cv::Vec3f>(int(z.y + 0.5), int(z.x + 0.5)));
                        ++combien;
                    }
                c *= 1.0 / std::max(1, combien);
                if (const double f = (c[0] + c[1] + c[2]) / 3; f > force) {
                    force = f;
                    meilleure = c;
                    place = d;
                }
            }
            if (force < 1.5)
                continue;
            entier.t.push_back(t);
            entier.q.push_back(q + v * place);
            entier.angle.push_back(p.angle[pres]);
            entier.couleur.push_back(meilleure);
            entier.sigma.push_back(p.sigma[pres]);
        }
        p = entier;
    }
    // le même trait trouvé deux fois : le plus visible reste
    const auto force = [](const Trait &p) {
        double f = 0;
        for (const cv::Vec3d &c : p.couleur)
            f += (c[0] + c[1] + c[2]) / 3;
        return f / double(std::max<size_t>(1, p.t.size()));
    };
    std::sort(pistes.begin(), pistes.end(), [&](const Trait &a, const Trait &b) { return a.t.size() * force(a) > b.t.size() * force(b); });
    if (std::getenv("PIXANE_DIAG_PLAQUE"))
        for (const Trait &p : pistes) {
            const auto &c = p.couleur[p.couleur.size() / 2];
            std::printf("trait %2d vues, images %3.0f a %3.0f : (%.0f, %.0f) a (%.0f, %.0f), angle %.3f, force %.1f, sigma %.1f\n", int(p.t.size()), p.t.front(),
                        p.t.back(), p.q.front().x, p.q.front().y, p.q.back().x, p.q.back().y, p.angle.front(), (c[0] + c[1] + c[2]) / 3, p.sigma.front());
        }
    std::vector<Trait> bons;
    for (Trait &p : pistes) {
        if (p.t.size() < std::max<size_t>(5, images.size() / 4)) // aperçu quelques fois : un reflet, un véhicule
            continue;
        std::vector<double> xs, ys, as = p.angle, ss = p.sigma;
        for (const cv::Point2d &q : p.q) {
            xs.push_back(q.x);
            ys.push_back(q.y);
        }
        if (!droite(p.t, xs, p.q0[0], p.q0[1]) || !droite(p.t, ys, p.q0[2], p.q0[3]))
            continue;
        double e = 0;
        for (size_t i = 0; i < p.t.size(); ++i)
            e += cv::norm(p.place(p.t[i]) - p.q[i]);
        if (e / double(p.t.size()) > 5 * k)
            continue;
        std::nth_element(as.begin(), as.begin() + as.size() / 2, as.end());
        std::nth_element(ss.begin(), ss.begin() + ss.size() / 2, ss.end());
        p.a0 = as[as.size() / 2];
        p.s0 = ss[ss.size() / 2];
        if (p.s0 > 3.75 * k && force(p) < 13) // large et pâle : le bord d'un nuage, pas un trait
            continue;
        const auto pareil = [&](const Trait &a) {
            double d = 0;
            int n = 0;
            for (size_t i = 0; i < p.t.size(); ++i)
                if (std::find(a.t.begin(), a.t.end(), p.t[i]) != a.t.end()) {
                    d += cv::norm(a.place(p.t[i]) - p.place(p.t[i]));
                    ++n;
                }
            return n > 0 && d / n < 6 * k && std::abs(std::remainder(a.a0 - p.a0, 2 * CV_PI)) < 0.12;
        };
        if (std::any_of(bons.begin(), bons.end(), pareil))
            continue;
        bons.push_back(p);
    }
    // traits qui se répondent d'un bord à l'autre
    struct Paire {
        double e;
        int a, b;
    };
    std::vector<Paire> paires;
    for (int a = 0; a < int(bons.size()); ++a)
        for (int b = a + 1; b < int(bons.size()); ++b) {
            const Trait &A = bons[size_t(a)], &B = bons[size_t(b)];
            const double n0 = std::max(A.t.front(), B.t.front()), n1 = std::min(A.t.back(), B.t.back());
            if (n1 <= n0 || std::abs(std::remainder(A.a0 - B.a0 + CV_PI, 2 * CV_PI)) > 0.09)
                continue;
            const cv::Point2d d = B.place((n0 + n1) / 2) - A.place((n0 + n1) / 2);
            const double l = cv::norm(d), sens = d.x * std::cos(A.a0) + d.y * std::sin(A.a0);
            const double ea = std::abs(d.y * std::cos(A.a0) - d.x * std::sin(A.a0)), eb = std::abs(d.y * std::cos(B.a0) - d.x * std::sin(B.a0));
            if (l < 30 * k || sens < 0.9 * l || std::max(ea, eb) > 8 * k + 0.045 * l)
                continue;
            paires.push_back({std::max(ea, eb), a, b});
        }
    std::sort(paires.begin(), paires.end(), [](const Paire &a, const Paire &b) { return a.e < b.e; });
    for (const Paire &p : paires)
        if (Trait &A = bons[size_t(p.a)], &B = bons[size_t(p.b)]; A.autre < 0 && B.autre < 0) {
            A.autre = p.b;
            B.autre = p.a;
            B.second = true;
        }
    std::printf("plaque : %d trait(s) prolonge(s), %d relie(s)\n", int(bons.size()), int(std::count_if(bons.begin(), bons.end(), [](const Trait &t) { return t.second; })));
    return bons;
}

// les traits de l'image n, à ajouter au décor ; « longueur » : distance où un trait seul se dissipe
static cv::Mat dessinerTraits(const std::vector<Trait> &traits, double n, cv::Size taille, double longueur, double k)
{
    cv::Mat r = cv::Mat::zeros(taille, CV_32FC3);
    for (const Trait &T : traits) {
        if (T.second)
            continue;
        const cv::Point2d a = T.place(n);
        cv::Point2d u(std::cos(T.a0), std::sin(T.a0)), da = u, db = u;
        double l = longueur;
        cv::Vec3d ca = T.clarte(n), cb(0, 0, 0);
        double sb = T.s0 * 1.8;
        const bool relie = T.autre >= 0;
        if (relie) {
            const Trait &B = traits[size_t(T.autre)];
            const cv::Point2d b = B.place(n);
            l = std::max(1.0, cv::norm(b - a));
            u = (b - a) * (1.0 / l);
            db = {-std::cos(B.a0), -std::sin(B.a0)};
            cb = B.clarte(n);
            sb = B.s0;
        }
        const cv::Point2d v(-u.y, u.x);
        const double pa = da.dot(v) / std::max(0.5, da.dot(u)), pb = db.dot(v) / std::max(0.5, db.dot(u)); // pentes aux deux bouts
        const int large = int(std::ceil(4 * std::max(T.s0, sb))) + 2;
        const bool couche = std::abs(u.x) > std::abs(u.y);
        for (double s = -60 * k; s <= l + (relie ? 60 * k : 0); s += 0.5) { // un peu avant le bord : fondu avec le vrai trait
            const double x = std::clamp(s / l, 0.0, 1.0);
            const double ecart = l * (pa * x * (1 - x) * (1 - x) - pb * x * x * (1 - x)); // courbe douce qui suit les deux directions
            const cv::Point2d c = s < 0 ? a + da * s : s > l ? a + u * l + db * (s - l) : a + u * s + v * ecart;
            const double sigma = T.s0 + (sb - T.s0) * x, reste = std::pow(1 - x, 1.3);
            const cv::Vec3d z = relie ? ca * (1 - x) + cb * x : ca * reste;
            const int e0 = int(std::lround(couche ? c.x : c.y));
            if (std::abs((couche ? c.x : c.y) - e0) > 0.25 * std::max(std::abs(u.x), std::abs(u.y)) + 1e-9) // une fois par colonne (ou ligne)
                continue;
            for (int d = -large; d <= large; ++d) {
                const int px = couche ? e0 : int(std::lround(c.x)) + d, py = couche ? int(std::lround(c.y)) + d : e0;
                if (px < 0 || py < 0 || px >= taille.width || py >= taille.height)
                    continue;
                const double w = ((px - c.x) * -u.y + (py - c.y) * u.x) / sigma, g = std::exp(-0.5 * w * w);
                cv::Vec3f &o = r.at<cv::Vec3f>(py, px);
                for (int i = 0; i < 3; ++i)
                    o[i] = std::max(o[i], float(z[i] * g));
            }
        }
    }
    return r;
}

// Une vidéo très compressée fige le ciel, puis le fait avancer d'un coup : un prolongement qui glisserait régulièrement serait
// le seul à bouger. Chaque trait est donc mesuré dans CHAQUE image, juste avant le bord, et son prolongement copie sa place.
struct ProfilsTraits {
    static constexpr double PAS = 0.5;
    int demi = 0;                                        // nombre de pas de chaque côté
    std::vector<double> centre;                          // place moyenne en travers, par trait
    std::vector<std::vector<std::vector<float>>> valeur; // [trait][image][pas]

    void preparer(const std::vector<Trait> &traits, double k)
    {
        double large = 0;
        for (const Trait &T : traits) {
            double a = 1e9, b = -1e9;
            for (const cv::Point2d &q : T.q) {
                a = std::min(a, q.dot(T.travers()));
                b = std::max(b, q.dot(T.travers()));
            }
            centre.push_back((a + b) / 2);
            large = std::max(large, (b - a) / 2);
        }
        demi = int((large + 40 * k) / PAS);
        valeur.resize(traits.size());
    }
    // « versImage » : place du modèle dans cette image
    void ajouter(const std::vector<Trait> &traits, const cv::Mat &gris, const cv::Mat &versImage, double n, double k)
    {
        const cv::Matx23d G(versImage.ptr<double>());
        for (size_t i = 0; i < traits.size(); ++i) {
            const Trait &T = traits[i];
            const cv::Point2d v = T.travers(), u(std::cos(T.a0), std::sin(T.a0)), l = T.droiteEn(n), q = l + v * (centre[i] - l.dot(v));
            std::vector<float> p(size_t(2 * demi + 1), 0.f), w;
            for (int d = -demi; d <= demi; ++d) {
                w.clear();
                for (double r = 5 * k; r < 75 * k; r += 2 * k) {
                    const cv::Point2d z = q - u * r + v * (d * PAS);
                    const double x = G(0, 0) * z.x + G(0, 1) * z.y + G(0, 2), y = G(1, 0) * z.x + G(1, 1) * z.y + G(1, 2);
                    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
                    if (x0 < 0 || y0 < 0 || x0 + 1 >= gris.cols || y0 + 1 >= gris.rows)
                        continue;
                    const double fx = x - x0, fy = y - y0;
                    w.push_back(float((gris.at<uchar>(y0, x0) * (1 - fx) + gris.at<uchar>(y0, x0 + 1) * fx) * (1 - fy)
                                      + (gris.at<uchar>(y0 + 1, x0) * (1 - fx) + gris.at<uchar>(y0 + 1, x0 + 1) * fx) * fy));
                }
                if (!w.empty()) { // moyenne sans les extrêmes : ni un autre trait qui croise, ni un oiseau
                    std::sort(w.begin(), w.end());
                    const size_t c = w.size() / 4;
                    double s = 0;
                    for (size_t j = c; j < w.size() - c; ++j)
                        s += w[j];
                    p[size_t(d + demi)] = float(s / double(w.size() - 2 * c));
                }
            }
            valeur[i].push_back(std::move(p));
        }
    }
};

// « mesure », « juste » : place du modèle dans chaque image, au moment de la mesure et après vérification
static void suivreTraits(std::vector<Trait> &traits, const ProfilsTraits &P, const std::vector<int> &numeros, int premiere, double k,
                         const std::vector<cv::Mat> &mesure, const std::vector<cv::Mat> &juste)
{
    constexpr double PAS = ProfilsTraits::PAS;
    for (size_t i = 0; i < traits.size(); ++i) {
        Trait &T = traits[i];
        const auto &V = P.valeur[i];
        const int N = int(V.size()), demi = int(10 * k / PAS);
        if (N < 3)
            continue;
        struct Temoin {
            int n;
            bool vu;
            double d;
            cv::Vec3d c;
        };
        std::vector<Temoin> W;
        for (int t : numeros) {
            if (t - premiere < 0 || t - premiere >= N)
                continue;
            const auto o = std::find(T.t.begin(), T.t.end(), double(t));
            const bool vu = o != T.t.end();
            const size_t j = size_t(o - T.t.begin());
            W.push_back({t - premiere, vu, (vu ? T.q[j] : T.droiteEn(t)).dot(T.travers()) - P.centre[i], vu ? T.couleur[j] : cv::Vec3d(0, 0, 0)});
        }
        if (W.size() < 2)
            continue;
        for (size_t j = 1; j + 1 < W.size(); ++j) // écart d'un seul témoin, puis retour : un véhicule passait devant
            if (const double m = std::max(std::min(W[j - 1].d, W[j + 1].d), std::min(W[j].d, std::max(W[j - 1].d, W[j + 1].d))); std::abs(W[j].d - m) > 0.8 * k)
                W[j].d = m;
        // l'image n ressemble-t-elle au témoin w, et décalée de combien ?
        const auto comparer = [&](int n, const Temoin &w, double portee, double &decale) {
            const int c = P.demi + int(std::lround(w.d / PAS)), R = int(portee / PAS);
            std::vector<double> e;
            double mieux = 1e18;
            int b = 0;
            for (int s = -R; s <= R; ++s) {
                double d1 = 0, d2 = 0;
                int m = 0;
                for (int d = -demi; d <= demi; ++d) {
                    const int x = c + d, y = x + s;
                    if (x < 0 || y < 0 || x > 2 * P.demi || y > 2 * P.demi)
                        continue;
                    const double z = V[size_t(n)][size_t(y)] - V[size_t(w.n)][size_t(x)];
                    d1 += z;
                    d2 += z * z;
                    ++m;
                }
                const double v = m > demi ? d2 / m - d1 / m * (d1 / m) + 0.003 * std::abs(s) : 1e9;
                e.push_back(v);
                if (v < mieux) {
                    mieux = v;
                    b = s;
                }
            }
            double fin = 0;
            if (const size_t j = size_t(b + R); j > 0 && j + 1 < e.size() && b != 0)
                if (const double z = e[j - 1] - 2 * e[j] + e[j + 1]; z > 1e-9)
                    fin = std::clamp(0.5 * (e[j - 1] - e[j + 1]) / z, -0.5, 0.5);
            decale = (b + fin) * PAS;
            return mieux;
        };
        std::vector<double> place(static_cast<size_t>(N), 0.0);
        std::vector<cv::Vec3d> clarte(static_cast<size_t>(N), cv::Vec3d(0, 0, 0));
        std::vector<char> bon(static_cast<size_t>(N), 0);
        for (int n = 0; n < N; ++n) {
            size_t b = 0;
            while (b < W.size() - 1 && W[b].n < n)
                ++b;
            const size_t a = b > 0 && W[b].n != n ? b - 1 : b;
            const Temoin &A = W[a], &B = W[b];
            const double portee = std::min(20 * k, std::abs(A.d - B.d) + 4 * k);
            double da = 0, db = 0;
            const double ca = comparer(n, A, portee, da) + 0.15, cb = a == b ? ca : comparer(n, B, portee, db) + 0.15;
            if (a == b)
                db = da;
            if (std::min(ca, cb) > 12 + (cv::norm(A.c) + cv::norm(B.c)) * 0.3) // quelque chose passe devant
                continue;
            const double wa = cb * cb / (ca * ca + cb * cb), wb = 1 - wa;
            clarte[size_t(n)] = A.c * wa + B.c * wb;
            const double pa = A.vu ? wa : 0, pb = B.vu ? wb : 0;
            place[size_t(n)] = pa + pb > 0.02 ? ((A.d + da) * pa + (B.d + db) * pb) / (pa + pb) : A.d;
            bon[size_t(n)] = pa + pb > 0.02 ? 2 : 1; // 1 : aucun trait à cet instant
        }
        // images sans mesure : entre les deux plus proches
        const auto combler = [&](char mini, auto &x) {
            int avant = -1;
            for (int n = 0; n <= N; ++n) {
                if (n < N && bon[size_t(n)] < mini)
                    continue;
                for (int m = avant + 1; m < n; ++m) {
                    if (avant < 0 && n >= N)
                        break;
                    const double z = avant < 0 ? 1.0 : n >= N ? 0.0 : double(m - avant) / (n - avant);
                    x[size_t(m)] = (avant < 0 ? x[size_t(n)] : x[size_t(avant)]) * (1 - z) + (n >= N ? x[size_t(avant)] : x[size_t(n)]) * z;
                }
                avant = n;
            }
        };
        for (int n = 0; n < N; ++n) {
            const cv::Matx23d A(mesure[size_t(n)].ptr<double>()), B(juste[size_t(n)].ptr<double>());
            const cv::Point2d v = T.travers(), l = T.droiteEn(n + premiere), z = l + v * (place[size_t(n)] + P.centre[i] - l.dot(v));
            const cv::Point2d e(A(0, 0) * z.x + A(0, 1) * z.y + A(0, 2) - B(0, 0) * z.x - B(0, 1) * z.y - B(0, 2),
                                A(1, 0) * z.x + A(1, 1) * z.y + A(1, 2) - B(1, 0) * z.x - B(1, 1) * z.y - B(1, 2));
            place[size_t(n)] += e.dot(v);
        }
        combler(2, place);
        combler(1, clarte);
        // médiane de 5 images, puis lissage qui garde les sauts nets
        std::vector<double> m(place);
        for (int n = 0; n < N; ++n) {
            std::vector<double> z;
            for (int j = std::max(0, n - 2); j <= std::min(N - 1, n + 2); ++j)
                z.push_back(place[size_t(j)]);
            std::nth_element(z.begin(), z.begin() + z.size() / 2, z.end());
            m[size_t(n)] = z[z.size() / 2];
        }
        T.debut = premiere;
        T.ecartN.assign(size_t(N), 0);
        T.clarteN.assign(size_t(N), cv::Vec3d(0, 0, 0));
        for (int n = 0; n < N; ++n) {
            double s = 0, p = 0;
            cv::Vec3d c(0, 0, 0);
            for (int j = std::max(0, n - 8); j <= std::min(N - 1, n + 8); ++j) {
                const double dt = (j - n) / 4.0, dd = (m[size_t(j)] - m[size_t(n)]) / (0.9 * k), dc = cv::norm(clarte[size_t(j)] - clarte[size_t(n)]) / 7.0;
                const double w = std::exp(-0.5 * (dt * dt + dd * dd + dc * dc));
                s += m[size_t(j)] * w;
                c += clarte[size_t(j)] * w;
                p += w;
            }
            T.ecartN[size_t(n)] = s / p + P.centre[i];
            T.clarteN[size_t(n)] = c * (1.0 / p);
        }
    }
}
