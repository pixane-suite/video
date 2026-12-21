// Contrôle automatique d'un effacement (21/12/2026, d'après les essais de la session « montage » des 18 et 19/12) :
// cherche ce qui reste du texte sur CHAQUE image refaite, et le texte encore visible juste avant ou juste après la partie
// traitée (fondu d'entrée ou de sortie pas couvert).
//
// Mesure d'une image : écart entre les lettres et leur bord (lumière, rouge, bleu), moins le même écart pour la même
// forme déplacée ailleurs dans l'image (témoins). On en tire la PART du titre d'origine retrouvée dans l'image (projection
// sur la « signature » du titre : 1 = tout le titre, 0 = rien), et sa force par rapport au bruit du décor. Forme des
// lettres : là où l'effacement a changé l'image (moyenne sur la partie) ; élément qui bouge : zone refaite de chaque image.
// Test « contours immobiles » sur toute la partie : dans un plan qui bouge, un contour qui reste en place à l'endroit des
// lettres est une trace (le plus sensible) ; comparé aux témoins (1 = normal, plus de 1,5 = trace).
//
// Résultat : fichier <sortie>.controle (texte), lu par Pixane Video :
//   « PXCONTROLE01 », « ips <x> », « partie <première image> <dernière> »,
//   « fixe <avant> <après> » (rapport au témoin ; avant = vidéo d'origine),
//   « image <n> <part avant> <force avant> <part après> <force après> » pour chaque image refaite,
//   « bord <n> <part> <force> » pour les images juste avant / après (vidéo d'origine, montrée telle quelle),
//   « revoir <n1> <n2> <part max> » : images où il reste une trace ; « oubli <n1> <n2> <part max> » : texte encore
//   visible hors de la partie ; « immobile <rapport> » : contour des lettres resté en place ; « grain <n> <écart> » et
//   « lisse <n1> <n2> <écart> » / « taches <n1> <n2> <écart> » : zone refaite plus lisse ou plus tachée que le décor
//   (écart en sigmas des témoins, au moins 3 images de suite). Numéros : images du fichier (temps = n / ips).

namespace controle {

constexpr double PART_TRACE = 0.08;  // part du titre restée au-delà de laquelle c'est une trace
constexpr double FORCE_TRACE = 2.5;  // et nettement au-dessus du bruit du décor (sigmas)
constexpr double SEUIL_PLAQUE = 3.0; // zone refaite plus lisse ou plus tachée que le décor (sigmas des témoins)

struct Forme {
    std::vector<int> dedans, bord; // indices des pixels (image réduite de moitié)
};

// intérieur et bord de la forme m (CV_8U, 255 = lettres), puis les mêmes déplacés (témoins : la même forme posée sur le
// décor voisin) ; indices dans une image l × h. « pas » : hauteur des lettres (pixels).
static std::vector<Forme> formes(const cv::Mat &m, double pas)
{
    cv::Mat dIn, dOut, inv = 255 - m;
    cv::distanceTransform(m, dIn, cv::DIST_L2, 3);
    cv::distanceTransform(inv, dOut, cv::DIST_L2, 3);
    std::vector<cv::Point> in, out;
    for (int y = 0; y < m.rows; ++y) {
        const float *a = dIn.ptr<float>(y), *o = dOut.ptr<float>(y);
        for (int x = 0; x < m.cols; ++x) {
            if (a[x] > 1.0f)
                in.emplace_back(x, y);
            else if (o[x] > 2.0f && o[x] < 9.0f)
                out.emplace_back(x, y);
        }
    }
    std::vector<Forme> r;
    if (in.size() < 20 || out.size() < 20)
        return r;
    pas = std::clamp(pas, 8.0, 160.0);
    std::vector<cv::Point> dec{{0, 0}};
    for (double fy : {-1.0, 0.0, 1.0})
        for (double fx : {-0.9, -0.45, 0.45, 0.9})
            dec.emplace_back(int(std::lround(fx * pas)), int(std::lround(fy * pas)));
    dec.emplace_back(0, int(std::lround(-1.8 * pas)));
    dec.emplace_back(0, int(std::lround(1.8 * pas)));
    for (const cv::Point &d : dec) {
        Forme f;
        size_t horsIn = 0, horsOut = 0;
        for (const cv::Point &p : in) {
            const int x = p.x + d.x, y = p.y + d.y;
            if (x < 0 || y < 0 || x >= m.cols || y >= m.rows) {
                ++horsIn;
                continue;
            }
            f.dedans.push_back(y * m.cols + x);
        }
        for (const cv::Point &p : out) {
            const int x = p.x + d.x, y = p.y + d.y;
            if (x < 0 || y < 0 || x >= m.cols || y >= m.rows) {
                ++horsOut;
                continue;
            }
            f.bord.push_back(y * m.cols + x);
        }
        // un témoin à moitié hors de l'image ne dit rien
        if (r.empty() || (horsIn * 10 < in.size() * 4 && horsOut * 10 < out.size() * 4))
            r.push_back(std::move(f));
    }
    return r;
}

// hauteur typique des lettres d'une forme : médiane de la hauteur de ses morceaux
static double hauteurLettres(const cv::Mat &m)
{
    cv::Mat etiquettes, stats, centres;
    const int n = cv::connectedComponentsWithStats(m, etiquettes, stats, centres, 8);
    std::vector<int> h;
    for (int i = 1; i < n; ++i)
        if (stats.at<int>(i, cv::CC_STAT_AREA) >= 12)
            h.push_back(stats.at<int>(i, cv::CC_STAT_HEIGHT));
    if (h.empty())
        return 20;
    std::nth_element(h.begin(), h.begin() + long(h.size() / 2), h.end());
    return h[h.size() / 2];
}

// image BGR réduite de moitié -> lumière, rouge, bleu (comme les essais : rouge et bleu par rapport au vert)
static void canaux(const cv::Mat &bgr, std::array<cv::Mat, 3> &c)
{
    cv::Mat p, f;
    cv::resize(bgr, p, cv::Size(), 0.5, 0.5, cv::INTER_AREA);
    p.convertTo(f, CV_32F);
    std::vector<cv::Mat> v;
    cv::split(f, v);
    c[0] = (v[0] + v[1] + v[2]) / 3.0;
    c[1] = v[2] - v[1];
    c[2] = v[0] - v[1];
}

// Signature d'une image : écart lettres / bord (lumière, rouge, bleu) à l'endroit refait, moins celui des témoins
// (médiane), et bruit de cet écart (dispersion des témoins, sans les deux plus écartés : un témoin posé sur une lampe ou
// un écran ne doit pas tout écraser).
struct Signature {
    std::array<double, 3> d{0, 0, 0}, bruit{1.5, 1.5, 1.5};
    bool ok = false;
};

static Signature signature(const std::array<cv::Mat, 3> &c, const std::vector<Forme> &f)
{
    Signature r;
    if (f.size() < 4)
        return r;
    for (int k = 0; k < 3; ++k) {
        const float *p = c[size_t(k)].ptr<float>();
        std::vector<double> e;
        for (const Forme &x : f) {
            if (x.dedans.empty() || x.bord.empty()) {
                e.push_back(std::numeric_limits<double>::quiet_NaN());
                continue;
            }
            double a = 0, b = 0;
            for (int i : x.dedans)
                a += p[i];
            for (int i : x.bord)
                b += p[i];
            e.push_back(a / double(x.dedans.size()) - b / double(x.bord.size()));
        }
        std::vector<double> t;
        for (size_t i = 1; i < e.size(); ++i)
            if (!std::isnan(e[i]))
                t.push_back(e[i]);
        if (t.size() < 3 || std::isnan(e[0]))
            return r;
        std::vector<double> s = t;
        std::nth_element(s.begin(), s.begin() + long(s.size() / 2), s.end());
        const double med = s[s.size() / 2];
        std::vector<double> ecarts;
        for (double v : t)
            ecarts.push_back(std::abs(v - med));
        std::sort(ecarts.begin(), ecarts.end());
        r.d[size_t(k)] = e[0] - med;
        r.bruit[size_t(k)] = std::max(1.5, ecarts[ecarts.size() - std::min<size_t>(3, ecarts.size())]);
    }
    r.ok = true;
    return r;
}

// Part du titre « t » (signature du texte d'origine) qu'on retrouve dans « x » (1 = tout le titre, 0 = rien), et sa force
// par rapport au bruit du décor (sigmas ; une vraie trace : plus de 2,5).
static std::pair<double, double> part(const Signature &x, const std::array<double, 3> &t)
{
    double tt = 0, xt = 0, bb = 0;
    for (int k = 0; k < 3; ++k) {
        tt += t[size_t(k)] * t[size_t(k)];
        xt += x.d[size_t(k)] * t[size_t(k)];
    }
    if (!x.ok || tt < 1e-6)
        return {0, 0};
    const double n = std::sqrt(tt);
    for (int k = 0; k < 3; ++k)
        bb += (t[size_t(k)] / n) * (t[size_t(k)] / n) * x.bruit[size_t(k)] * x.bruit[size_t(k)];
    return {xt / tt, (xt / n) / std::sqrt(bb)};
}

static double norme(const std::array<double, 3> &v)
{
    return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

// Zone refaite trop lisse (flou) ou tachée (plaques) par rapport au décor qui l'entoure : détail fin (laplacien) et
// taches moyennes (flou 2 moins flou 10) dans la zone, rapportés à son bord, comparés aux mêmes rapports pour la même
// forme déplacée (témoins). Rend l'écart le plus fort en « sigmas » des témoins, avec son sens (négatif : trop lisse).
static double plaque(const cv::Mat &lumiere, const cv::Mat &z)
{
    const std::vector<Forme> f = formes(z, std::max(12.0, hauteurLettres(z) * 0.6));
    if (f.size() < 5)
        return 0;
    cv::Mat hf, a, b, mf;
    cv::Laplacian(lumiere, hf, CV_32F, 1);
    hf = cv::abs(hf);
    cv::GaussianBlur(lumiere, a, cv::Size(0, 0), 2);
    cv::GaussianBlur(lumiere, b, cv::Size(0, 0), 10);
    mf = cv::abs(a - b);
    double pire = 0;
    for (const cv::Mat *m : {&hf, &mf}) {
        const float *p = m->ptr<float>();
        std::vector<double> r;
        for (const Forme &x : f) {
            if (x.dedans.empty() || x.bord.empty()) {
                r.push_back(std::numeric_limits<double>::quiet_NaN());
                continue;
            }
            double s1 = 0, s2 = 0;
            for (int i : x.dedans)
                s1 += p[i];
            for (int i : x.bord)
                s2 += p[i];
            r.push_back((s1 / double(x.dedans.size()) + 0.3) / (s2 / double(x.bord.size()) + 0.3));
        }
        std::vector<double> t;
        for (size_t i = 1; i < r.size(); ++i)
            if (!std::isnan(r[i]))
                t.push_back(std::log(r[i]));
        if (t.size() < 4 || std::isnan(r[0]))
            continue;
        std::vector<double> u = t;
        std::nth_element(u.begin(), u.begin() + long(u.size() / 2), u.end());
        const double med = u[u.size() / 2];
        std::vector<double> e;
        for (double v : t)
            e.push_back(std::abs(v - med));
        std::sort(e.begin(), e.end());
        const double disp = std::max(0.12, e[e.size() - std::min<size_t>(3, e.size())]); // au moins 12 %
        const double x = (std::log(r[0]) - med) / disp;
        // trop lisse : seulement le détail fin ; tachée : seulement les taches moyennes
        const double garde = m == &hf ? std::min(0.0, x) : std::max(0.0, x);
        if (std::abs(garde) > std::abs(pire))
            pire = garde;
    }
    return pire;
}

// zone refaite d'une image, réduite de moitié (vide : rien de refait) ; sert pour un élément qui bouge
static cv::Mat zone(CoucheLue &c, int n, cv::Size petite)
{
    cv::Rect r;
    cv::Mat rgba;
    if (!c.piece(n, r, rgba))
        return {};
    cv::Mat m(c.H, c.L, CV_8U, cv::Scalar(0)), a;
    cv::extractChannel(rgba, a, 3);
    cv::Mat(a > 127).copyTo(m(r));
    cv::Mat p;
    cv::resize(m, p, petite, 0, 0, cv::INTER_AREA);
    return p > 127;
}

// gradient de lumière (échelle log : une trace dans le noir compte autant), ajouté à « somme »
static void ajouterGradient(const cv::Mat &lumiere, cv::Mat &somme)
{
    cv::Mat lg, gx, gy, g;
    cv::log(lumiere + 6.0, lg);
    cv::Sobel(lg, gx, CV_32F, 1, 0, 1);
    cv::Sobel(lg, gy, CV_32F, 0, 1, 1);
    gx = cv::abs(gx);
    gy = cv::abs(gy);
    cv::max(gx, gy, g);
    if (somme.empty())
        somme = cv::Mat::zeros(g.size(), CV_32F);
    somme += g;
}

// contour de la zone (bande de 3 pixels), au même endroit puis déplacé : rapport au témoin moyen
static double fixe(const cv::Mat &somme, const cv::Mat &m)
{
    if (somme.empty() || m.empty() || cv::countNonZero(m) < 20)
        return 0;
    cv::Mat grand, petit, bande;
    cv::dilate(m, grand, cv::Mat(), {-1, -1}, 1);
    cv::erode(m, petit, cv::Mat(), {-1, -1}, 1);
    bande = grand & ~petit;
    const std::vector<Forme> f = formes(bande, hauteurLettres(m));
    if (f.size() < 4)
        return 0;
    const float *p = somme.ptr<float>();
    auto moyenne = [&](const std::vector<int> &ix) {
        double s = 0;
        for (int i : ix)
            s += p[i];
        return ix.empty() ? 0.0 : s / double(ix.size());
    };
    // « dedans » de la bande = la bande elle-même (distance > 1 dans une bande de 3 px : son milieu)
    double t = 0;
    int n = 0;
    for (size_t i = 1; i < f.size(); ++i)
        if (!f[i].dedans.empty()) {
            t += moyenne(f[i].dedans);
            ++n;
        }
    return n && t > 0 ? moyenne(f[0].dedans) / (t / n) : 0;
}

// Contrôle de la couche « sortie » ; couches d'avant déjà dans v. Écrit <sortie>.controle ; renvoie false si impossible.
static bool controler(Lecteur &v, const std::filesystem::path &sortie)
{
    CoucheLue c;
    if (!c.ouvrir(sortie))
        return false;
    int a = -1, b = -1;
    cv::Rect uni;
    double aireMax = 0;
    int pieces = 0;
    for (int i = 0; i < int(c.table.size()); ++i) {
        if (c.table[size_t(i)].second <= 16)
            continue;
        if (a < 0)
            a = c.premiere + i;
        b = c.premiere + i;
    }
    // rien de refait (aucun texte trouvé) : contrôle vide, pour que Pixane Video sache qu'il est fait
    auto vide = [&] {
        std::ofstream f(sortie.wstring() + L".controle", std::ios::trunc);
        f << "PXCONTROLE01\nips " << v.ips << "\nvide\n";
        return bool(f);
    };
    if (a < 0)
        return vide();
    for (int n = a; n <= b; n += std::max(1, (b - a) / 40)) {
        cv::Rect r;
        cv::Mat rgba;
        if (!c.piece(n, r, rgba))
            continue;
        uni = pieces ? (uni | r) : r;
        aireMax = std::max(aireMax, double(r.area()));
        ++pieces;
    }
    if (!pieces)
        return vide();
    // élément qui bouge (suivi) : la zone refaite se déplace ; forme de chaque image. Sinon : une seule forme des lettres
    // (la zone d'un titre fixe grandit et rapetisse avec ses fondus, mais reste à la même place).
    const bool bouge = uni.area() > 1.6 * aireMax;
    const int marge = std::max(3, int(std::lround(v.ips * 0.5)));
    const cv::Size petite(std::max(2, v.L / 2), std::max(2, v.H / 2));
    std::array<cv::Mat, 3> ca, cr;
    cv::Mat bgr;
    int n = 0;

    // 1) forme des lettres : là où l'effacement change vraiment l'image (moyenne sur toute la partie)
    cv::Mat changement;
    int vus = 0;
    if (!bouge) {
        v.aller(std::max(0, a - 2) / v.ips);
        while (v.suivante(bgr, n) && n <= b) {
            if (n < a)
                continue;
            cv::Mat apres = bgr.clone();
            c.appliquer(n, apres);
            cv::Mat d, g, p;
            cv::absdiff(bgr, apres, d);
            cv::cvtColor(d, g, cv::COLOR_BGR2GRAY);
            cv::resize(g, p, petite, 0, 0, cv::INTER_AREA);
            p.convertTo(p, CV_32F);
            if (changement.empty())
                changement = cv::Mat::zeros(p.size(), CV_32F);
            changement += p;
            ++vus;
        }
    }
    cv::Mat lettres;
    if (vus) {
        cv::Mat m8;
        cv::Mat(changement / vus).convertTo(m8, CV_8U);
        double seuil = cv::threshold(m8, lettres, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
        if (seuil < 6)
            cv::threshold(m8, lettres, 6, 255, cv::THRESH_BINARY);
        cv::morphologyEx(lettres, lettres, cv::MORPH_OPEN, cv::Mat());
        if (cv::countNonZero(lettres) < 30)
            lettres.release();
    }
    if (const char *img = std::getenv("PIXANE_CONTROLE_IMAGE"); img && !lettres.empty()) // essais : forme trouvée
        cv::imwrite(img, lettres);
    const double pas = lettres.empty() ? 20 : hauteurLettres(lettres);
    const std::vector<Forme> formeFixe = lettres.empty() ? std::vector<Forme>() : formes(lettres, pas);

    // 2) signature de chaque image (refaite : avant / après ; juste avant et après la partie : la vidéo telle quelle)
    std::map<int, std::pair<Signature, Signature>> sig;
    std::map<int, double> plaques; // zone refaite : trop lisse (< 0) ou tachée (> 0), en sigmas des témoins
    std::map<int, Signature> sigBords;
    cv::Mat sommeAvant, sommeApres;
    v.aller(std::max(0, a - marge - 2) / v.ips);
    while (v.suivante(bgr, n) && n <= b + marge) {
        if (n < a - marge)
            continue;
        canaux(bgr, ca);
        if (n < a || n > b) {
            if (!formeFixe.empty())
                sigBords[n] = signature(ca, formeFixe);
            continue;
        }
        std::vector<Forme> parImage;
        if (formeFixe.empty()) {
            const cv::Mat m = zone(c, n, petite);
            if (m.empty() || cv::countNonZero(m) < 20)
                continue;
            parImage = formes(m, hauteurLettres(m));
        }
        const std::vector<Forme> &f = formeFixe.empty() ? parImage : formeFixe;
        cv::Mat apres = bgr.clone();
        c.appliquer(n, apres);
        canaux(apres, cr);
        sig[n] = {signature(ca, f), signature(cr, f)};
        if (const cv::Mat z = zone(c, n, petite); !z.empty() && cv::countNonZero(z) >= 40) {
            cv::Mat zi;
            cv::erode(z, zi, cv::Mat(), {-1, -1}, 2); // bord fondu de la zone : pas compté
            if (cv::countNonZero(zi) >= 40)
                plaques[n] = plaque(cr[0], zi);
        }
        if (!bouge) {
            ajouterGradient(ca[0], sommeAvant);
            ajouterGradient(cr[0], sommeApres);
        }
    }
    if (sig.empty())
        return vide();

    // signature du titre : moyenne des images où il est le plus net (la moitié la plus forte)
    std::vector<std::pair<double, int>> forces;
    for (const auto &[k, x] : sig)
        if (x.first.ok)
            forces.emplace_back(norme(x.first.d), k);
    std::sort(forces.rbegin(), forces.rend());
    std::array<double, 3> titre{0, 0, 0};
    const size_t moitie = std::max<size_t>(1, forces.size() / 2);
    for (size_t i = 0; i < moitie && i < forces.size(); ++i)
        for (int k = 0; k < 3; ++k)
            titre[size_t(k)] += sig[forces[i].second].first.d[size_t(k)] / double(moitie);

    std::map<int, std::array<double, 4>> notes; // image -> part avant, force avant, part après, force après
    for (const auto &[k, x] : sig) {
        // direction du titre sur cette image (s'il y est bien visible), sinon celle de tout le passage
        const bool net = x.first.ok && part(x.first, x.first.d).second > 4;
        const std::array<double, 3> &t = net ? x.first.d : titre;
        const auto o = part(x.first, titre), r = part(x.second, t);
        notes[k] = {o.first, o.second, net ? r.first : part(x.second, titre).first, r.second};
    }
    std::map<int, std::pair<double, double>> bords;
    for (const auto &[k, x] : sigBords)
        bords[k] = part(x, titre);

    std::ofstream f(sortie.wstring() + L".controle", std::ios::trunc);
    f << "PXCONTROLE01\nips " << v.ips << "\npartie " << a << ' ' << b << '\n';
    double fixeAvant = 0, fixeApres = 0;
    if (!lettres.empty()) {
        fixeAvant = fixe(sommeAvant, lettres);
        fixeApres = fixe(sommeApres, lettres);
        f << "fixe " << fixeAvant << ' ' << fixeApres << '\n';
    }
    for (const auto &[k, x] : notes)
        f << "image " << k << ' ' << x[0] << ' ' << x[1] << ' ' << x[2] << ' ' << x[3] << '\n';
    for (const auto &[k, x] : bords)
        f << "bord " << k << ' ' << x.first << ' ' << x.second << '\n';
    for (const auto &[k, x] : plaques)
        f << "grain " << k << ' ' << x << '\n';
    auto groupes = [&](const char *mot, const std::vector<std::pair<int, double>> &l) {
        for (size_t i = 0; i < l.size();) {
            size_t j = i;
            double pire = l[i].second;
            while (j + 1 < l.size() && l[j + 1].first <= l[j].first + 2)
                pire = std::max(pire, l[++j].second);
            f << mot << ' ' << l[i].first << ' ' << l[j].first << ' ' << pire << '\n';
            std::printf("controle %s %d %d %.2f\n", mot, l[i].first, l[j].first, pire);
            i = j + 1;
        }
    };
    // une trace : une part nette du titre (plus de PART_TRACE) bien au-dessus du bruit du décor ; « revoir » et « oubli »
    // donnent la part restée (0,15 = titre visible à 15 %)
    std::vector<std::pair<int, double>> revoir, oubli;
    // (titre faible devant un décor chargé : une part nette suffit avec une force moindre)
    auto trace = [](double part, double force) { return (part > PART_TRACE && force > FORCE_TRACE) || (part > 0.2 && force > 1.5); };
    for (const auto &[k, x] : notes)
        if (trace(x[2], x[3]))
            revoir.emplace_back(k, x[2]);
    // texte resté hors de la partie : seulement les images collées à elle (un fondu pas couvert la prolonge)
    for (int sens : {-1, 1}) {
        int k = sens < 0 ? a - 1 : b + 1, trou = 0;
        while (bords.count(k) && trou < 2) {
            if (trace(bords[k].first, bords[k].second)) {
                oubli.emplace_back(k, bords[k].first);
                trou = 0;
            } else {
                ++trou;
            }
            k += sens;
        }
    }
    std::sort(oubli.begin(), oubli.end());
    // contour des lettres resté en place sur toute la partie (le décor bouge, pas lui) : « immobile <rapport> »
    if (fixeApres > 1.5 && fixeAvant > 1.8 && fixeApres > 0.25 * fixeAvant) {
        f << "immobile " << fixeApres << '\n';
        std::printf("controle immobile %.2f\n", fixeApres);
    }
    // zone plus lisse ou plus tachée que le décor, au moins 3 images de suite : « lisse » / « taches »
    std::vector<std::pair<int, double>> lisse, taches;
    for (const auto &[k, x] : plaques) {
        if (x < -SEUIL_PLAQUE)
            lisse.emplace_back(k, -x);
        if (x > SEUIL_PLAQUE)
            taches.emplace_back(k, x);
    }
    auto suites = [](std::vector<std::pair<int, double>> &l) { // garde les suites d'au moins 3 images
        std::vector<std::pair<int, double>> r;
        for (size_t i = 0; i < l.size();) {
            size_t j = i;
            while (j + 1 < l.size() && l[j + 1].first <= l[j].first + 2)
                ++j;
            if (l[j].first - l[i].first >= 2)
                r.insert(r.end(), l.begin() + long(i), l.begin() + long(j) + 1);
            i = j + 1;
        }
        l = r;
    };
    suites(lisse);
    suites(taches);
    groupes("lisse", lisse);
    groupes("taches", taches);
    groupes("revoir", revoir);
    groupes("oubli", oubli);
    std::fflush(stdout);
    return bool(f);
}

} // namespace controle
