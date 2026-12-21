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

// Titre de couleur franche posé sur un plan presque immobile : la moyenne ne suffit plus, un visage ou un meuble immobile
// ressemble à une lettre. On cherche la couleur que le rectangle a et que le reste de l'image n'a pas ; sont gardés les
// points immobiles de cette couleur, leur ombre portée (la même forme, décalée, sombre) et les éclaboussures.
// « vues » : images réparties sur la durée du titre (CV_32FC3). ok = false : pas de couleur sûre, garder l'autre façon.
static LettresFines lettresCouleur(const std::vector<cv::Mat> &vues, const cv::Mat &boite, double echelle)
{
    LettresFines r;
    if (vues.size() < 7)
        return r;
    const cv::Size t = boite.size();
    const int n = int(vues.size());
    auto rond = [](double d) {
        const int k = std::max(1, int(std::lround(d))) | 1;
        return cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(k, k));
    };
    auto enLab = [](const cv::Mat &x) {
        cv::Mat l;
        cv::cvtColor(x * (1.0 / 255), l, cv::COLOR_BGR2Lab);
        return l;
    };
    auto distance = [](const cv::Mat &lab, const std::vector<cv::Vec3f> &couleurs) {
        cv::Mat d(lab.size(), CV_32F);
        cv::parallel_for_(cv::Range(0, lab.rows), [&](const cv::Range &l) {
            for (int y = l.start; y < l.end; ++y) {
                const cv::Vec3f *p = lab.ptr<cv::Vec3f>(y);
                float *q = d.ptr<float>(y);
                for (int x = 0; x < lab.cols; ++x) {
                    float m = 1e9f;
                    for (const cv::Vec3f &c : couleurs) {
                        const float a = p[x][0] - c[0], b = p[x][1] - c[1], e = p[x][2] - c[2];
                        m = std::min(m, a * a + b * b + e * e);
                    }
                    q[x] = std::sqrt(m);
                }
            }
        });
        return d;
    };
    cv::Mat med(t, CV_32FC3), dev(t, CV_32F), clair(t, CV_32F), sombres(t, CV_32F);
    cv::parallel_for_(cv::Range(0, t.height), [&](const cv::Range &l) {
        std::vector<float> v(vues.size()), e(v), m(v);
        for (int y = l.start; y < l.end; ++y)
            for (int x = 0; x < t.width; ++x) {
                cv::Vec3f c;
                for (int k = 0; k < 3; ++k) {
                    for (int i = 0; i < n; ++i)
                        v[size_t(i)] = vues[size_t(i)].ptr<cv::Vec3f>(y)[x][k];
                    std::sort(v.begin(), v.end());
                    c[k] = 0.5f * (v[size_t((n - 1) / 2)] + v[size_t(n / 2)]);
                }
                int noires = 0;
                for (int i = 0; i < n; ++i) {
                    const cv::Vec3f &q = vues[size_t(i)].ptr<cv::Vec3f>(y)[x];
                    e[size_t(i)] = std::max({std::abs(q[0] - c[0]), std::abs(q[1] - c[1]), std::abs(q[2] - c[2])});
                    m[size_t(i)] = std::max({q[0], q[1], q[2]});
                    noires += m[size_t(i)] < 45;
                }
                std::sort(e.begin(), e.end());
                std::sort(m.begin(), m.end());
                med.ptr<cv::Vec3f>(y)[x] = c;
                dev.ptr<float>(y)[x] = e[size_t(0.8 * (n - 1))];
                clair.ptr<float>(y)[x] = m[size_t(0.85 * (n - 1))];
                sombres.ptr<float>(y)[x] = float(noires) / float(n);
            }
    });
    const cv::Mat lab = enLab(med), fixe = dev < 14;
    cv::Mat large, pres;
    cv::dilate(boite, large, rond(60 * echelle));
    cv::dilate(boite, pres, rond(21 * echelle));
    const cv::Mat dehors = large == 0, dedans = boite & fixe;
    const int nbDedans = cv::countNonZero(dedans), nbBoite = std::max(1, cv::countNonZero(boite)),
              nbDehors = std::max(1, cv::countNonZero(dehors));
    if (nbDedans < 400)
        return r;
    cv::Mat points, etiq, centres;
    {
        std::vector<cv::Vec3f> liste;
        const int pas = std::max(1, nbDedans / 20000);
        int k = 0;
        for (int y = 0; y < t.height; ++y)
            for (int x = 0; x < t.width; ++x)
                if (dedans.at<uchar>(y, x) && k++ % pas == 0)
                    liste.push_back(lab.at<cv::Vec3f>(y, x));
        points = cv::Mat(liste, true).reshape(1);
    }
    cv::setRNGSeed(1); // même titre, même résultat
    cv::kmeans(points, 10, etiq, cv::TermCriteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 30, 0.3), 3,
               cv::KMEANS_PP_CENTERS, centres);
    cv::Mat lignes, stats, ce;
    const int nl = cv::connectedComponentsWithStats(boite, lignes, stats, ce, 8, CV_32S);
    std::vector<cv::Vec3f> couleurs;
    for (int i = 0; i < centres.rows; ++i) {
        const cv::Vec3f c(centres.at<float>(i, 0), centres.at<float>(i, 1), centres.at<float>(i, 2));
        const cv::Mat d = distance(lab, {c}), q = (d < 9) & fixe;
        const double din = cv::countNonZero(q & boite) / double(nbBoite), dout = cv::countNonZero(q & dehors) / double(nbDehors);
        const double net = cv::countNonZero(q & boite) / double(std::max(1, cv::countNonZero((d < 22) & dedans)));
        if (din < 0.04 || dout > 0.08 || din < 3 * dout || net < 0.5) // rare, ou présente ailleurs, ou dégradé du décor
            continue;
        int troncons = 0, avec = 0; // une couleur de titre se trouve tout au long de la ligne
        for (int k = 1; k < nl; ++k) {
            const cv::Rect b(stats.at<int>(k, cv::CC_STAT_LEFT), stats.at<int>(k, cv::CC_STAT_TOP),
                             stats.at<int>(k, cv::CC_STAT_WIDTH), stats.at<int>(k, cv::CC_STAT_HEIGHT));
            if (stats.at<int>(k, cv::CC_STAT_AREA) < 400 * echelle * echelle)
                continue;
            const int pas = std::max(8, b.height);
            for (int x = 0; x < b.width; x += pas) {
                const cv::Rect m(b.x + x, b.y, std::min(pas, b.width - x), b.height);
                ++troncons;
                avec += cv::countNonZero(q(m) & boite(m)) > 0.04 * m.area();
            }
        }
        if (avec > 0.6 * troncons)
            couleurs.push_back(c);
    }
    if (couleurs.empty())
        return r;
    cv::Mat lettres;
    {
        const cv::Mat d = distance(lab, couleurs);
        const cv::Mat p = (d < 20) & (dev < 16) & large;
        // un décor de cette couleur continue hors du rectangle, pas un titre
        if (cv::countNonZero(p & (pres == 0)) > 0.02 * cv::countNonZero(p))
            return r;
        cv::Mat l, st, c2;
        const int nb = cv::connectedComponentsWithStats(p, l, st, c2, 8, CV_32S);
        std::vector<int> surs(size_t(nb), 0);
        for (int y = 0; y < t.height; ++y)
            for (int x = 0; x < t.width; ++x)
                if (d.at<float>(y, x) < 9)
                    ++surs[size_t(l.at<int>(y, x))];
        surs[0] = 0;
        lettres = cv::Mat::zeros(t, CV_8U);
        for (int y = 0; y < t.height; ++y)
            for (int x = 0; x < t.width; ++x)
                if (surs[size_t(l.at<int>(y, x))] >= 40 * echelle * echelle)
                    lettres.at<uchar>(y, x) = 255;
    }
    if (cv::countNonZero(lettres) < 200)
        return r;
    auto decaler = [](const cv::Mat &m, int dx, int dy) {
        cv::Mat x = cv::Mat::zeros(m.size(), m.type());
        const cv::Rect c = (cv::Rect(0, 0, m.cols, m.rows) + cv::Point(dx, dy)) & cv::Rect(0, 0, m.cols, m.rows);
        m(c - cv::Point(dx, dy)).copyTo(x(c));
        return x;
    };
    // ombre portée : le décalage où la même forme tombe sur du sombre immobile, et pas du côté opposé. Sombre : presque
    // noir, ou nettement plus sombre que le décor juste autour (ombre douce sur un mur clair : Loïc Nottet, Mr/Mme)
    cv::Mat plusSombre;
    {
        cv::Mat hors, c = clair.clone(), ref, poids;
        cv::dilate(lettres, hors, rond(5 * echelle));
        c.setTo(0, hors);
        cv::Mat(hors == 0).convertTo(poids, CV_32F, 1.0 / 255);
        const double sg = 20 * echelle;
        cv::GaussianBlur(c, ref, cv::Size(0, 0), sg);
        cv::GaussianBlur(poids, poids, cv::Size(0, 0), sg);
        cv::divide(ref, cv::max(poids, 1e-3), ref);
        plusSombre = (clair < 0.72 * ref) & (ref > 70) & (hors == 0);
    }
    const cv::Mat sombre = ((clair < 45) | plusSombre) & (dev < 9);
    cv::Point ombre(0, 0);
    bool avecOmbre = false;
    {
        cv::Mat pl, ps;
        cv::resize(lettres, pl, cv::Size(), 0.5, 0.5, cv::INTER_NEAREST);
        cv::resize(sombre, ps, cv::Size(), 0.5, 0.5, cv::INTER_NEAREST);
        const int rayon = std::max(2, int(12 * echelle));
        auto part = [&](int dx, int dy, double *vus = nullptr) {
            const cv::Mat x = decaler(pl, dx, dy) & (pl == 0);
            const double a = cv::countNonZero(x), c = cv::countNonZero(x & ps);
            if (vus)
                *vus = c;
            return a < 50 ? 0.0 : c / a;
        };
        double meilleur = 0, pMeilleur = 0;
        for (int dy = -rayon; dy <= rayon; ++dy)
            for (int dx = -rayon; dx <= rayon; ++dx) {
                if (std::abs(dx) + std::abs(dy) < 2)
                    continue;
                double c = 0;
                const double q = part(dx, dy, &c);
                if (c * (q - 0.3) > meilleur) {
                    meilleur = c * (q - 0.3);
                    pMeilleur = q;
                    ombre = {dx, dy};
                }
            }
        // au bord de la recherche : tout est noir par là, ce n'est pas une ombre
        avecOmbre = std::abs(ombre.x) < rayon && std::abs(ombre.y) < rayon && pMeilleur - part(-ombre.x, -ombre.y) > 0.12
                    && (pMeilleur > 0.6 || (pMeilleur > 0.25 && pMeilleur > 3 * part(-ombre.x, -ombre.y))); // douce : d'un côté
        if (std::getenv("PIXANE_DIAG"))
            std::fprintf(stderr, "fin : ombre %d,%d part %.2f oppose %.2f rayon %d\n", ombre.x, ombre.y, pMeilleur,
                         part(-ombre.x, -ombre.y), rayon);
        ombre *= 2;
    }
    cv::Mat forme = lettres.clone();
    if (avecOmbre) {
        cv::Mat o = lettres.clone();
        for (int k = 1; k <= 24; ++k)
            o |= decaler(lettres, int(std::lround(ombre.x * 1.7 * k / 24)), int(std::lround(ombre.y * 1.7 * k / 24)));
        cv::dilate(o, o, rond(9 * echelle));
        forme |= o & ((sombres > 0.8) | plusSombre);
    }
    { // éclaboussures : petites taches immobiles, sombres ou de la couleur du titre
        cv::Mat autour, loin, noires = cv::Mat::zeros(t, CV_32F), teintes = noires.clone();
        cv::dilate(lettres, autour, rond(70 * echelle));
        cv::dilate(lettres, loin, rond(120 * echelle)); // la couleur du titre est sûre plus loin que du sombre
        const int k = std::max(3, int(47 * echelle)) | 1;
        const cv::Mat carre = cv::Mat::ones(k, k, CV_8U);
        int nb = 0;
        for (size_t i = 0; i < vues.size(); i += 2, ++nb) {
            cv::Mat x;
            if (avecOmbre) {
                std::vector<cv::Mat> c;
                cv::split(vues[i], c);
                const cv::Mat m = cv::max(cv::max(c[0], c[1]), c[2]);
                cv::morphologyEx(m, x, cv::MORPH_CLOSE, carre);
                cv::add(noires, cv::Scalar(1), noires, ((x - m) > 18) & (m < 80));
            }
            const cv::Mat semblable = cv::max(255 - 5 * distance(enLab(vues[i]), couleurs), 0);
            cv::morphologyEx(semblable, x, cv::MORPH_OPEN, carre);
            cv::add(teintes, cv::Scalar(1), teintes, (semblable - x) > 18);
        }
        forme |= (((noires > 0.4 * nb) & autour) | ((teintes > 0.4 * nb) & loin)) & (dev < 16);
    }
    cv::morphologyEx(forme, forme, cv::MORPH_CLOSE, rond(9 * echelle));
    cv::dilate(forme, forme, rond(14 * echelle)); // bord flou des lettres, et leur couleur qui bave (4:2:0)
    cv::morphologyEx(forme, forme, cv::MORPH_CLOSE, rond(7 * echelle)); // fentes entre une lettre et son ombre
    {
        cv::Mat l, st, c2; // miettes de décor enfermées entre les lettres
        const int nb = cv::connectedComponentsWithStats(forme == 0, l, st, c2, 4, CV_32S);
        for (int i = 1; i < nb; ++i)
            if (st.at<int>(i, cv::CC_STAT_AREA) < 900 * echelle * echelle)
                forme(cv::Rect(st.at<int>(i, cv::CC_STAT_LEFT), st.at<int>(i, cv::CC_STAT_TOP), st.at<int>(i, cv::CC_STAT_WIDTH),
                               st.at<int>(i, cv::CC_STAT_HEIGHT)))
                    .setTo(255, l(cv::Rect(st.at<int>(i, cv::CC_STAT_LEFT), st.at<int>(i, cv::CC_STAT_TOP),
                                           st.at<int>(i, cv::CC_STAT_WIDTH), st.at<int>(i, cv::CC_STAT_HEIGHT))) == i);
    }
    if (std::getenv("PIXANE_DIAG"))
        std::fprintf(stderr, "fin : couleur du titre trouvee (%d), ombre %d,%d %s, %.1f %% de l'image\n", int(couleurs.size()), ombre.x,
                     ombre.y, avecOmbre ? "oui" : "non", 100.0 * cv::countNonZero(forme) / double(t.area()));
    r.coeur = lettres;
    r.forme = forme;
    r.ok = true;
    return r;
}

// Fond uni ou flou (mur, ciel, noir) autour des lettres : le dégradé d'autour, prolongé dedans, est plus juste que l'IA, qui
// y met un gris ou une forme. Le grain est repris dans la même image, juste à côté. Remplit « rempli » (CV_32FC3) là où
// le fond est lisse et rend ces points ; le reste est laissé aux autres moyens. k : échelle (1 = 1920 de large).
static cv::Mat remplirLisse(const cv::Mat &a, const cv::Mat &trous, const cv::Mat &reste, cv::Mat &rempli, double k)
{
    const int red = std::max(1, int(std::lround(2 * k)));
    const cv::Size p(std::max(8, a.cols / red), std::max(8, a.rows / red));
    cv::Mat x, libre;
    a.convertTo(x, CV_32FC3);
    cv::Mat poids;
    cv::Mat(trous == 0).convertTo(poids, CV_32F, 1.0 / 255);
    auto trois = [](const cv::Mat &m) {
        cv::Mat r;
        cv::merge(std::vector<cv::Mat>(3, m), r);
        return r;
    };
    cv::Mat xp, pp;
    cv::resize(x.mul(trois(poids)), xp, p, 0, 0, cv::INTER_AREA);
    cv::resize(poids, pp, p, 0, 0, cv::INTER_AREA);
    libre = pp > 0.95;
    auto flou = [&](double s) { // moyenne des seuls points connus
        cv::Mat n, d, r;
        cv::GaussianBlur(xp, n, cv::Size(0, 0), s);
        cv::GaussianBlur(pp, d, cv::Size(0, 0), s);
        cv::divide(n, trois(cv::max(d, 1e-4)), r);
        return r;
    };
    const cv::Mat fin = flou(1.2), large = flou(5);
    cv::Mat d;
    cv::absdiff(fin, large, d);
    std::vector<cv::Mat> c;
    cv::split(d, c);
    cv::Mat ecart = cv::max(cv::max(c[0], c[1]), c[2]), ecart3;
    ecart.setTo(0, libre == 0);
    const cv::Mat rond = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(13, 13));
    cv::dilate(ecart, ecart, rond); // un bord ou un objet tout près : pas lisse
    ecart = prolonger(trois(ecart), libre);
    cv::extractChannel(ecart, ecart, 0);
    cv::dilate(ecart, ecart, rond);
    cv::Mat lisse;
    cv::resize(ecart, lisse, a.size(), 0, 0, cv::INTER_LINEAR);
    lisse = (lisse < 4) & reste;
    if (cv::countNonZero(lisse) == 0)
        return lisse;
    cv::Mat degrade = prolonger(fin, libre);
    cv::GaussianBlur(degrade, degrade, cv::Size(0, 0), 1.5);
    cv::resize(degrade, degrade, a.size(), 0, 0, cv::INTER_CUBIC);
    // grain : détails fins de la même image, pris un peu plus loin (le plus près possible, hors des lettres)
    cv::Mat base, grain, pris = cv::Mat::zeros(a.size(), CV_8U), pose = cv::Mat::zeros(a.size(), CV_32FC3);
    cv::GaussianBlur(x, base, cv::Size(0, 0), 2.0 * k);
    cv::Mat bord;
    cv::dilate(trous, bord, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(2 * int(6 * k) + 1, 2 * int(6 * k) + 1)));
    grain = x - base;
    const cv::Mat propre = bord == 0;
    for (int dist = int(30 * k); dist <= int(260 * k) && cv::countNonZero(lisse & (pris == 0)) > 0; dist += int(23 * k) + 1)
        for (const cv::Point s : {cv::Point(0, -dist), cv::Point(0, dist), cv::Point(dist, 0), cv::Point(-dist, 0)}) {
            const cv::Rect tout(0, 0, a.cols, a.rows), ici = tout & (tout - s);
            if (ici.empty())
                continue;
            const cv::Mat bon = propre(ici + s) & lisse(ici) & (pris(ici) == 0);
            grain(ici + s).copyTo(pose(ici), bon);
            pris(ici).setTo(255, bon);
        }
    // un détail net pris par erreur n'est pas du grain
    cv::min(pose, cv::Scalar::all(18), pose);
    cv::max(pose, cv::Scalar::all(-18), pose);
    cv::Mat r = degrade + pose;
    r.copyTo(rempli, lisse);
    return lisse;
}

// Lumière et teinte de ce que l'IA a inventé (« invente ») recalées sur le bord : l'écart entre les deux côtés du bord est
// mesuré, prolongé dedans et retiré. Sinon, dans le noir, les lettres restent visibles en gris.
static void raccorder(cv::Mat &image, const cv::Mat &invente, double k)
{
    const int red = std::max(1, int(std::lround(2 * k)));
    const cv::Size p(std::max(8, image.cols / red), std::max(8, image.rows / red));
    auto trois = [](const cv::Mat &m) {
        cv::Mat r;
        cv::merge(std::vector<cv::Mat>(3, m), r);
        return r;
    };
    cv::Mat x, dans, dehors;
    image.convertTo(x, CV_32FC3);
    invente.convertTo(dans, CV_32F, 1.0 / 255);
    dehors = 1.0 - dans;
    cv::Mat pDans, pDehors;
    cv::resize(dans, pDans, p, 0, 0, cv::INTER_AREA);
    pDehors = 1.0 - pDans;
    auto moyenne = [&](const cv::Mat &poids, const cv::Mat &petit, cv::Mat &part) {
        cv::Mat n, r;
        cv::resize(x.mul(trois(poids)), n, p, 0, 0, cv::INTER_AREA);
        cv::GaussianBlur(n, n, cv::Size(0, 0), 2.5);
        cv::GaussianBlur(petit, part, cv::Size(0, 0), 2.5);
        cv::divide(n, trois(cv::max(part, 1e-4)), r);
        return r;
    };
    cv::Mat sDans, sDehors;
    const cv::Mat a = moyenne(dans, pDans, sDans), b = moyenne(dehors, pDehors, sDehors);
    const cv::Mat bord = (sDans > 0.2) & (sDehors > 0.2);
    if (cv::countNonZero(bord) == 0)
        return;
    cv::Mat ecart = prolonger(cv::Mat(a - b), bord);
    cv::GaussianBlur(ecart, ecart, cv::Size(0, 0), 2);
    cv::min(ecart, cv::Scalar::all(40), ecart);
    cv::max(ecart, cv::Scalar::all(-40), ecart);
    cv::resize(ecart, ecart, image.size(), 0, 0, cv::INTER_LINEAR);
    cv::Mat r = x - ecart, r8;
    r.convertTo(r8, CV_8UC3);
    r8.copyTo(image, invente);
}

// Titres de la fenêtre [w0, w1] d'un bloc. « cible » : ce qu'il faut refaire dans chaque image (vide : rien) ; « cache » :
// ce qui ne peut pas servir de décor (taille de repérage). connu[i] = false : image laissée à l'ancienne façon.
struct FenetreFine {
    int w0 = 0;
    std::vector<char> connu, couleur; // couleur[i] : forme trouvée par la couleur du titre (lettresCouleur)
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
    r.couleur.assign(nb, 0);
    r.cible.resize(nb);
    r.cache.resize(nb);
    const bool diag = std::getenv("PIXANE_DIAG") != nullptr;
    // suites d'images où le même texte est repéré
    struct Suite {
        int a, b;
        bool ok = false, absorbee = false, couleur = false;
        cv::Mat zone;  // rectangles élargis (taille de repérage)
        cv::Mat forme; // cadre
        cv::Mat petite; // forme, taille de repérage
        cv::Mat lettres; // points sûrs des lettres, même taille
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
        if (const char *dos = std::getenv("PIXANE_DIAG_IMAGES")) {
            const std::string n0 = std::string(dos) + "/s" + std::to_string(s.a) + "-" + std::to_string(s.b);
            for (int k = 0; k < 12; ++k)
                cv::imwrite(n0 + "-i" + std::to_string(k) + ".bmp", lire(s.a + int((0.06 + 0.08 * k) * duree), tq));
            cv::imwrite(n0 + "-boite.bmp", boite);
        }
        LettresFines lf = lettresFines(somme, boite, echelle);
        const double pris = lf.ok ? cv::countNonZero(lf.forme & boite) / double(std::max(1, cv::countNonZero(boite))) : 1;
        if (diag)
            std::fprintf(stderr, "fin : suite %d-%d, %d %% du rectangle pris\n", s.a, s.b, int(100 * pris));
        if (pris > 0.35) { // beaucoup pour des lettres : du décor immobile est sans doute pris avec
            std::vector<cv::Mat> vues;
            for (int k = 0; k < 12; ++k)
                if (const cv::Mat x = lire(s.a + int((0.06 + 0.08 * k) * duree), tq); !x.empty())
                    vues.push_back(x);
            LettresFines lc = lettresCouleur(vues, boite, echelle);
            // fondu d'entrée ou de sortie : ses lettres pâles brouillent la mesure ; le début seul, puis la fin seule
            if (!lc.ok && vues.size() == 12 && duree >= 24) {
                lc = lettresCouleur({vues.begin(), vues.begin() + 7}, boite, echelle);
                if (!lc.ok)
                    lc = lettresCouleur({vues.end() - 7, vues.end()}, boite, echelle);
            }
            if (lc.ok && (!lf.ok || cv::countNonZero(lc.forme) < 1.3 * cv::countNonZero(lf.forme)))
                lf = lc, s.couleur = true;
        }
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
            cv::resize(lf.coeur, p, tp, 0, 0, cv::INTER_AREA);
            p = p > 127;
            s.lettres = cv::Mat::zeros(stables.h, stables.l, CV_8U);
            p(cv::Rect(0, 0, c.width, c.height)).copyTo(s.lettres(c));
        }
        auto opacite = [&](int i) {
            const cv::Mat x = lire(i, tp);
            return x.empty() ? 0.0 : produit(contraste(x)) / norme;
        };
        auto marquer = [&](int i) { // titre visible plus loin que la marge : hors du tableau
            if (i >= s.debut && i - s.debut < int(s.present.size()))
                s.present[size_t(i - s.debut)] = 1;
        };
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
        if (diag)
            std::fprintf(stderr, "fin : suites %d et %d, %.2f en commun\n", x.a, y.a, commun / std::max(1.0, std::min(nx, ny)));
        // formes précises (couleur) : le même titre se recouvre presque entièrement
        bool meme = commun >= (x.couleur ? 0.85 : 0.6) * std::min(nx, ny) && std::min(nx, ny) >= 0.45 * std::max(nx, ny);
        if (x.couleur != y.couleur) { // les lettres sûres de l'une doivent toutes être dans la forme de l'autre
            const Suite &bonne = x.couleur ? x : y, &autre = x.couleur ? y : x;
            const double part = cv::countNonZero(bonne.lettres & autre.petite) / std::max(1.0, double(cv::countNonZero(bonne.lettres)));
            meme = part > 0.93;
            if (diag)
                std::fprintf(stderr, "fin : %.2f des lettres en commun\n", part);
        }
        if (!meme) // autre titre au même endroit
            continue;
        if (x.couleur != y.couleur) { // l'une est précise : la même pour les deux (l'autre a pris du décor)
            const Suite &bonne = x.couleur ? x : y;
            Suite &autre = x.couleur ? y : x;
            autre.forme = bonne.forme;
            autre.petite = bonne.petite;
            autre.lettres = bonne.lettres;
            autre.couleur = true;
        } else {
            x.forme = y.forme = x.forme | y.forme;
            x.petite = y.petite = x.petite | y.petite;
        }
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
    // passage trop court pour être mesuré (flash, plan de quelques images) : le même titre, mesuré dans un plan voisin, a la
    // même forme à la même place ; vérifié sur l'image : les contours y sont, et pas à côté
    auto lettresLa = [&](int i, const Suite &o) {
        cv::Mat x = lire(i, tp), g, gx, gy, n, l, bord;
        if (x.empty())
            return 0.0;
        const cv::Rect c = cv::Rect(int(cadre.x / f), int(cadre.y / f), tp.width, tp.height) & cv::Rect(0, 0, o.lettres.cols, o.lettres.rows);
        l = cv::Mat::zeros(tp, CV_8U);
        o.lettres(c).copyTo(l(cv::Rect(0, 0, c.width, c.height)));
        cv::morphologyEx(l, bord, cv::MORPH_GRADIENT, cv::Mat::ones(3, 3, CV_8U));
        if (cv::countNonZero(bord) < 60)
            return 0.0;
        std::vector<cv::Mat> canaux;
        cv::split(x, canaux);
        n = cv::Mat::zeros(tp, CV_32F);
        for (const cv::Mat &k : canaux) {
            cv::Sobel(k, gx, CV_32F, 1, 0);
            cv::Sobel(k, gy, CV_32F, 0, 1);
            cv::magnitude(gx, gy, g);
            n = cv::max(n, g);
        }
        n = cv::min(n, 120.0); // quelques reflets très vifs ne décident pas seuls
        const double ici = cv::mean(n, bord)[0];
        double ailleursMoyen = 0;
        int nombre = 0;
        for (const auto &[dx, dy] : {std::pair{9, 0}, {-9, 0}, {0, 9}, {0, -9}, {7, 7}, {-7, -7}, {7, -7}, {-7, 7}}) {
            cv::Mat b;
            cv::warpAffine(bord, b, cv::Matx23d(1, 0, dx, 0, 1, dy), tp, cv::INTER_NEAREST);
            ailleursMoyen += cv::mean(n, b)[0];
            ++nombre;
        }
        return ici / std::max(1.0, ailleursMoyen / nombre);
    };
    std::vector<Suite> mesurees;
    for (const Suite &s : suites)
        if (s.ok && s.couleur)
            mesurees.push_back(s);
    for (Suite &s : suites) {
        if (s.ok || s.absorbee)
            continue;
        const Suite *pres = nullptr;
        auto loin = [&](const Suite &o) { return std::max(o.a - s.b, s.a - o.b); };
        for (const Suite &o : mesurees)
            if (loin(o) <= 60 && (!pres || loin(o) < loin(*pres)))
                pres = &o;
        if (!pres)
            continue;
        cv::Mat dehors = cv::Mat::zeros(stables.h, stables.l, CV_8U);
        for (int i = s.a; i <= s.b; ++i)
            dehors |= stables.lire(i);
        const int total = cv::countNonZero(dehors);
        dehors.setTo(0, pres->zone);
        const double la = std::min(lettresLa(s.a, *pres), lettresLa((s.a + s.b) / 2, *pres));
        if (diag)
            std::fprintf(stderr, "fin : suite %d-%d, lettres de %d-%d la : %.2f, dehors %.2f\n", s.a, s.b, pres->a, pres->b, la,
                         cv::countNonZero(dehors) / double(std::max(1, total)));
        if (la < 1.12 || cv::countNonZero(dehors) > 0.1 * total)
            continue;
        s.ok = s.couleur = true;
        s.forme = pres->forme;
        s.petite = pres->petite;
        s.lettres = pres->lettres;
        s.zone = s.zone | pres->zone;
        for (int i = s.a; i <= s.b; ++i)
            s.present[size_t(i - s.debut)] = 1;
        for (int sens : {-1, 1}) { // images voisines du même plan où le repérage n'a rien vu
            int pales = 0;         // et deux de plus : titre à peine visible, qui ne doit pas servir de décor aux autres
            for (int i = (sens < 0 ? s.a : s.b) + sens, k = 0; k < marge && i >= w0 && i <= w1 && plan[i] == plan[s.a]; ++k, i += sens) {
                if ((pales > 0 || lettresLa(i, *pres) < 1.12) && ++pales > 2)
                    break;
                s.present[size_t(i - s.debut)] = 1;
            }
        }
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
                r.couleur[k] = r.couleur[k] || s.couleur;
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
