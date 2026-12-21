// Grain vivant (21/12/2026) : une zone refaite qui reste figée alors que le décor autour scintille (grain vidéo,
// poussière et rayures de pellicule, neige) se voit en mouvement comme une « fenêtre » immobile. Mesuré sur House On A
// Hill : la zone changeait 3 fois moins d'une image à l'autre que le décor à côté.
// Pour chaque image refaite : le détail fin de la zone (image moins son flou) est comparé, d'une image à l'autre, à celui
// du décor juste à côté. Là où il est trop calme, il est remplacé par le détail fin de LA MÊME image pris juste à côté
// (hors de la zone et du texte), comme le grain d'origine. Là où le vrai décor bouge déjà comme autour, rien ne change.
// Seule la différence est ajoutée aux pixels refaits (pas de décalage de lumière).

namespace grain {

// détail fin (BGR, CV_32FC3) : image moins son flou
static cv::Mat fin(const cv::Mat &bgr32, double sigma)
{
    cv::Mat f;
    cv::GaussianBlur(bgr32, f, cv::Size(0, 0), sigma);
    return bgr32 - f;
}

// moyenne de |a - b| (3 canaux) là où m
static double ecartMoyen(const cv::Mat &a, const cv::Mat &b, const cv::Mat &m)
{
    if (cv::countNonZero(m) == 0)
        return 0;
    cv::Mat d;
    cv::absdiff(a, b, d);
    const cv::Scalar s = cv::mean(d, m);
    return (s[0] + s[1] + s[2]) / 3.0;
}

// Refait le fichier « sortie » avec un grain vivant ; couches d'avant déjà dans v. false : rien à faire ou impossible
// (le fichier reste tel quel).
static bool animer(Lecteur &v, const std::filesystem::path &sortie)
{
    CoucheLue c;
    if (!c.ouvrir(sortie))
        return false;
    int a = -1, b = -1;
    for (int i = 0; i < int(c.table.size()); ++i)
        if (c.table[size_t(i)].second > 16) {
            if (a < 0)
                a = c.premiere + i;
            b = c.premiere + i;
        }
    if (a < 0 || b - a < 2)
        return false;
    const double k = std::max(0.5, v.L / 1920.0);
    const double sigma = 2.0 * k;
    const std::filesystem::path tmp = sortie.wstring() + L".grain";
    EcrivainTexte e;
    if (!e.ouvrir(tmp, uint32_t(c.L), uint32_t(c.H), v.ips, c.premiere, int(c.table.size())))
        return false;
    v.aller(std::max(0, a - 2) / v.ips);
    cv::Mat bgr, precFinR, precFinO;
    cv::Rect precC;
    double qLisse = -1; // vie de la zone par rapport au décor, moyenne glissante
    cv::Rect sourceC;
    cv::Mat sourceZone, sourceInterdit;
    std::vector<std::pair<int, int>> source; // pixel de la zone -> pixel d'où vient son grain (indices dans la région)
    int n = 0, refaites = 0, animees = 0;
    while (v.suivante(bgr, n) && n <= b) {
        if (n < a)
            continue;
        cv::Rect r;
        cv::Mat rgba;
        if (!c.piece(n, r, rgba)) {
            precFinR.release();
            continue;
        }
        ++refaites;
        // travail dans la région autour de la pièce seulement (de quoi prendre le grain à côté)
        const int portee = int(std::max(r.width, r.height) * 0.6 + 60 * k);
        const cv::Rect tout(0, 0, bgr.cols, bgr.rows);
        const cv::Rect C = tout & cv::Rect(r.x - portee, r.y - portee, r.width + 2 * portee, r.height + 2 * portee);
        const cv::Rect rc = r - C.tl(); // la pièce dans la région
        cv::Mat res = bgr(C).clone();
        {
            cv::Mat entiere = bgr.clone(); // la pièce posée (appliquer() travaille sur l'image entière)
            c.appliquer(n, entiere);
            entiere(C).copyTo(res);
        }
        cv::Mat o32, r32;
        bgr(C).convertTo(o32, CV_32FC3);
        res.convertTo(r32, CV_32FC3);
        cv::Mat alpha, zone = cv::Mat::zeros(C.size(), CV_8U);
        cv::extractChannel(rgba, alpha, 3);
        cv::Mat(alpha > 200).copyTo(zone(rc));
        const cv::Mat finO = fin(o32, sigma), finR = fin(r32, sigma);
        // décor juste à côté : un anneau autour de la zone, hors de toute la pièce (texte d'origine compris)
        cv::Mat interdit = cv::Mat::zeros(C.size(), CV_8U), anneau;
        cv::Mat(alpha > 0).copyTo(interdit(rc));
        const int e1 = 2 * int(std::lround(10 * k)) + 1, e2 = 2 * int(std::lround(70 * k)) + 1;
        cv::dilate(interdit, interdit, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(e1, e1)));
        cv::dilate(interdit, anneau, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(e2, e2)));
        anneau &= ~interdit;
        double poids = 0;
        if (!precFinR.empty() && precFinR.size() == finR.size() && precC == C && cv::countNonZero(anneau) > 200) {
            // vie de la zone et vie du décor d'une image à l'autre (détail fin seulement : le mouvement de la caméra
            // déplace aussi le détail, il compte des deux côtés)
            const double dedans = ecartMoyen(finR, precFinR, zone), autour = ecartMoyen(finO, precFinO, anneau);
            if (autour > 0.08) { // le scintillement d'une pellicule est faible (0,4 niveau en moyenne)
                const double q = std::min(2.0, dedans / autour);
                qLisse = qLisse < 0 ? q : 0.85 * qLisse + 0.15 * q; // décision lissée : pas de grain qui va et vient
            }
            if (qLisse >= 0)
                poids = std::clamp((0.75 - qLisse) / 0.45, 0.0, 1.0);
        }
        precC = C;
        precFinR = finR;
        precFinO = finO;
        cv::Mat nouveau = rgba.clone();
        if (poids > 0.05) {
            // grain de la même image pris juste à côté (le plus près possible, hors de la pièce) ; d'où le prendre ne
            // change pas tant que la zone ne change pas (titre fixe) : calculé une fois
            if (!(C == sourceC && sourceZone.size() == zone.size() && cv::countNonZero(zone != sourceZone) == 0
                  && cv::countNonZero(interdit != sourceInterdit) == 0)) {
                sourceC = C;
                sourceZone = zone.clone();
                sourceInterdit = interdit.clone();
                source.clear();
                cv::Mat pris = cv::Mat::zeros(C.size(), CV_8U);
                const cv::Mat libre = interdit == 0;
                const cv::Rect toutC(0, 0, C.width, C.height);
                for (int dist = int(20 * k); dist <= portee && cv::countNonZero(zone & (pris == 0)) > 0; dist += int(17 * k) + 1)
                    for (const cv::Point d : {cv::Point(0, -dist), cv::Point(0, dist), cv::Point(dist, 0), cv::Point(-dist, 0)}) {
                        const cv::Rect ici = toutC & (toutC - d);
                        if (ici.empty())
                            continue;
                        const cv::Mat bon = libre(ici + d) & zone(ici) & (pris(ici) == 0);
                        for (int y = 0; y < ici.height; ++y) {
                            const uint8_t *q = bon.ptr<uint8_t>(y);
                            for (int x = 0; x < ici.width; ++x)
                                if (q[x]) {
                                    const int ix = (ici.y + y) * C.width + ici.x + x;
                                    source.emplace_back(ix, ix + d.y * C.width + d.x);
                                }
                        }
                        pris(ici).setTo(255, bon);
                    }
            }
            cv::Mat pose = cv::Mat::zeros(C.size(), CV_32FC3), pris = cv::Mat::zeros(C.size(), CV_8U);
            {
                const cv::Vec3f *de = finO.ptr<cv::Vec3f>();
                cv::Vec3f *vers = pose.ptr<cv::Vec3f>();
                uint8_t *pp = pris.ptr<uint8_t>();
                for (const auto &[ici, la] : source) {
                    vers[ici] = de[la];
                    pp[ici] = 255;
                }
            }
            cv::min(pose, cv::Scalar::all(30), pose);
            cv::max(pose, cv::Scalar::all(-30), pose);
            // résultat : la zone sans son détail figé, avec le grain vivant, selon le poids
            cv::Mat nv = r32 + (pose - finR) * poids, nv8;
            nv.convertTo(nv8, CV_8UC3);
            const cv::Mat m = pris & zone;
            // pixels de la pièce (RGBA, ordre R G B) : ceux de la zone changent seulement
            for (int y = 0; y < r.height; ++y) {
                const uint8_t *src = nv8.ptr<uint8_t>(rc.y + y) + 3 * rc.x, *mm = m.ptr<uint8_t>(rc.y + y) + rc.x;
                uint8_t *d = nouveau.ptr<uint8_t>(y);
                for (int x = 0; x < r.width; ++x, src += 3, d += 4)
                    if (mm[x]) {
                        d[0] = src[2];
                        d[1] = src[1];
                        d[2] = src[0];
                    }
            }
            ++animees;
        }
        if (!e.ajouter(n, r, nouveau))
            return false;
    }
    if (!e.finir() || animees == 0) {
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        return false;
    }
    c.f.close();
    std::error_code ec;
    std::filesystem::rename(tmp, sortie, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    std::printf("grain %d images sur %d\n", animees, refaites);
    std::fflush(stdout);
    return true;
}

} // namespace grain
