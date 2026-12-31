// Finition de l'effacement par l'IA vidéo (inclus dans ia_texte.cpp, après ia_flot.inc).
//
// Le premier passage (repérage, décor pris dans les autres images, LaMa) laisse parfois une trace : rectangle plus flou,
// tache, décor qui saute d'une image à l'autre. Wan 2.1 VACE 1.3B (Alibaba, Apache 2.0), dans le moteur IA de la Suite
// (ComfyUI), refait la zone sur une suite d'images d'un coup : le décor est cohérent dans le temps.
//
// Par morceaux d'au plus 49 images (8 en commun avec le suivant, fondues), cadre autour de la zone ramené à 832 pixels
// au plus. Mode normal (20 étapes) d'origine. Mode rapide au choix (accélérateur CausVid, 6 étapes, environ 4 fois plus
// vite) : il invente parfois des objets (lettres à l'envers, tubes, taches sur Creedence) ; un contrôle refait alors le
// morceau en mode normal, mais il ne les voit pas tous.
// Le grain d'origine (neige d'une télé, pellicule, bruit vidéo) est ensuite repris autour de la zone et reposé dedans :
// l'IA rend une image trop lisse. Sans moteur, sans modèle ou en cas d'erreur, le premier passage est gardé.
//
// Essais du 06/12/2026 (D:\dev-pixane, vidéos de « video test ») : mode normal propre sur Crazy Town, Creedence, Corona,
// Cosmic Gate, Fire, Daddy Yankee ; mode rapide bon sur 3 sur 6.

namespace finition {

struct Reglage {
    affinage::Adresse a;               // port du moteur
    std::string vace, texte, vae, lora; // fichiers vus par le moteur ; lora vide : pas de mode rapide
    bool rapide = false;                // mode rapide choisi (Préférences)
    bool actif() const { return a.port != 0 && !vace.empty() && !texte.empty() && !vae.empty(); }
};

// « port|vace|encodeur de texte|vae|accélérateur|rapide ou normal » (donné par Pixane Video : « video=… »), ou
// PIXANE_VIDEO (essais)
Reglage lire(std::string t)
{
    Reglage r;
    if (t.empty())
        if (const char *e = std::getenv("PIXANE_VIDEO"))
            t = e;
    std::vector<std::string> p;
    size_t d = 0;
    for (size_t f; (f = t.find('|', d)) != std::string::npos; d = f + 1)
        p.push_back(t.substr(d, f - d));
    p.push_back(t.substr(d));
    p.resize(6);
    r.a.port = (unsigned short)std::atoi(p[0].c_str());
    r.a.modele = "vace";
    r.vace = p[1];
    r.texte = p[2];
    r.vae = p[3];
    r.lora = p[4];
    r.rapide = p[5] == "rapide" && !r.lora.empty();
    return r;
}

// ---------- vidéo sans perte (FFV1 dans un .mkv) : ce que lit le nœud LoadVideo du moteur

static bool ecrireVideo(const std::filesystem::path &chemin, const std::vector<cv::Mat> &images, double ips)
{
    if (images.empty())
        return false;
    const int W = images[0].cols, H = images[0].rows;
    AVFormatContext *fmt = nullptr;
    if (avformat_alloc_output_context2(&fmt, nullptr, "matroska", nullptr) < 0 || !fmt)
        return false;
    bool ok = false;
    AVCodecContext *c = nullptr;
    AVFrame *f = nullptr;
    AVPacket *pk = av_packet_alloc();
    do {
        const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_FFV1);
        AVStream *st = codec ? avformat_new_stream(fmt, nullptr) : nullptr;
        c = st ? avcodec_alloc_context3(codec) : nullptr;
        if (!c)
            break;
        c->width = W;
        c->height = H;
        c->pix_fmt = AV_PIX_FMT_BGR0;
        const AVRational r = av_d2q(ips > 0 ? ips : 25.0, 100000);
        c->time_base = av_inv_q(r);
        c->framerate = r;
        if (fmt->oformat->flags & AVFMT_GLOBALHEADER)
            c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        if (avcodec_open2(c, codec, nullptr) < 0 || avcodec_parameters_from_context(st->codecpar, c) < 0)
            break;
        st->time_base = c->time_base;
        if (avio_open(&fmt->pb, utf8(chemin.wstring()).c_str(), AVIO_FLAG_WRITE) < 0)
            break;
        if (avformat_write_header(fmt, nullptr) < 0)
            break;
        f = av_frame_alloc();
        f->format = c->pix_fmt;
        f->width = W;
        f->height = H;
        if (av_frame_get_buffer(f, 0) < 0)
            break;
        auto vider = [&](bool fin) {
            if (avcodec_send_frame(c, fin ? nullptr : f) < 0)
                return false;
            while (avcodec_receive_packet(c, pk) == 0) {
                av_packet_rescale_ts(pk, c->time_base, st->time_base);
                pk->stream_index = st->index;
                if (av_interleaved_write_frame(fmt, pk) < 0)
                    return false;
            }
            return true;
        };
        bool bon = true;
        for (size_t k = 0; k < images.size() && bon; ++k) {
            av_frame_make_writable(f);
            for (int y = 0; y < H; ++y) {
                const uint8_t *s = images[k].ptr<uint8_t>(y);
                uint8_t *d = f->data[0] + size_t(y) * f->linesize[0];
                for (int x = 0; x < W; ++x, s += 3, d += 4) {
                    d[0] = s[0];
                    d[1] = s[1];
                    d[2] = s[2];
                    d[3] = 255;
                }
            }
            f->pts = int64_t(k);
            bon = vider(false);
        }
        if (!bon || !vider(true))
            break;
        ok = av_write_trailer(fmt) == 0;
    } while (false);
    av_frame_free(&f);
    av_packet_free(&pk);
    avcodec_free_context(&c);
    if (fmt->pb)
        avio_closep(&fmt->pb);
    avformat_free_context(fmt);
    return ok;
}

static std::string envoyer(const Reglage &r, const std::filesystem::path &chemin, const std::string &nom)
{
    std::ifstream e(chemin, std::ios::binary);
    const std::string data((std::istreambuf_iterator<char>(e)), std::istreambuf_iterator<char>());
    if (data.empty())
        return {};
    const std::string borne = "----PixaneVideoFinition5c2e";
    std::string corps = "--" + borne + "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"" + nom
                        + "\"\r\nContent-Type: application/octet-stream\r\n\r\n";
    corps += data;
    corps += "\r\n--" + borne + "\r\nContent-Disposition: form-data; name=\"overwrite\"\r\n\r\ntrue\r\n--" + borne + "--\r\n";
    return affinage::valeur(affinage::requete(r.a, L"POST", L"/upload/image", corps,
                                              affinage::large("Content-Type: multipart/form-data; boundary=" + borne)),
                            "name");
}

static std::string echapper(const std::string &s)
{
    std::string o;
    for (char ch : s) {
        if (ch == '"' || ch == '\\')
            o += '\\';
        o += ch;
    }
    return o;
}

// durée mesurée d'une image calculée par le moteur (secondes), en mode rapide et normal : sert à faire avancer la
// barre pendant un morceau (le moteur ne dit rien avant la fin d'un morceau)
static double g_secParImage[2] = {1.5, 4.5};

// Calcul d'un morceau par le moteur : images refaites (taille pw × ph), vide en cas d'erreur.
// enCours(x) : part estimée du morceau déjà faite (0 à 0,95), appelée pendant l'attente.
static std::vector<cv::Mat> calculer(const Reglage &r, const std::string &controle, const std::string &masques, int pw, int ph,
                                     int nb, bool rapide, const std::function<void(double)> &enCours = {})
{
    char nombres[256];
    const int etapes = rapide ? 6 : 20;
    const double cfg = rapide ? 1.0 : 6.0;
    std::snprintf(nombres, sizeof nombres, "%d|%d|%d|%d|%.2f", pw, ph, nb, etapes, cfg);
    auto num = [&](int i) {
        std::string t = nombres;
        for (int k = 0; k < i; ++k)
            t = t.substr(t.find('|') + 1);
        return t.substr(0, t.find('|'));
    };
    const std::string modele = rapide ? "[\"17\",0]" : "[\"1\",0]";
    std::string g = std::string("{\"prompt\":{")
        + "\"1\":{\"class_type\":\"UNETLoader\",\"inputs\":{\"unet_name\":\"" + echapper(r.vace) + "\",\"weight_dtype\":\"default\"}},"
        + "\"2\":{\"class_type\":\"CLIPLoader\",\"inputs\":{\"clip_name\":\"" + echapper(r.texte) + "\",\"type\":\"wan\"}},"
        + "\"3\":{\"class_type\":\"VAELoader\",\"inputs\":{\"vae_name\":\"" + echapper(r.vae) + "\"}},"
        + "\"4\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"clip\":[\"2\",0],\"text\":\"clean natural background, seamless, consistent, sharp, detailed\"}},"
        + "\"5\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"clip\":[\"2\",0],\"text\":\"text, letters, words, title, caption, watermark, logo, boat, ship, sail, person, people, animal, vehicle, object, blurry, smudge, artifacts, low quality\"}},"
        + "\"6\":{\"class_type\":\"LoadVideo\",\"inputs\":{\"file\":\"" + echapper(controle) + "\"}},"
        + "\"7\":{\"class_type\":\"GetVideoComponents\",\"inputs\":{\"video\":[\"6\",0]}},"
        + "\"8\":{\"class_type\":\"LoadVideo\",\"inputs\":{\"file\":\"" + echapper(masques) + "\"}},"
        + "\"9\":{\"class_type\":\"GetVideoComponents\",\"inputs\":{\"video\":[\"8\",0]}},"
        + "\"10\":{\"class_type\":\"ImageToMask\",\"inputs\":{\"image\":[\"9\",0],\"channel\":\"red\"}},"
        + "\"11\":{\"class_type\":\"WanVaceToVideo\",\"inputs\":{\"positive\":[\"4\",0],\"negative\":[\"5\",0],\"vae\":[\"3\",0],\"width\":" + num(0)
        + ",\"height\":" + num(1) + ",\"length\":" + num(2) + ",\"batch_size\":1,\"strength\":1.0,\"control_video\":[\"7\",0],\"control_masks\":[\"10\",0]}},"
        + "\"12\":{\"class_type\":\"ModelSamplingSD3\",\"inputs\":{\"model\":" + modele + ",\"shift\":8.0}},"
        + "\"13\":{\"class_type\":\"KSampler\",\"inputs\":{\"model\":[\"12\",0],\"positive\":[\"11\",0],\"negative\":[\"11\",1],\"latent_image\":[\"11\",2],"
        + "\"seed\":1234,\"steps\":" + num(3) + ",\"cfg\":" + num(4) + ",\"sampler_name\":\"uni_pc\",\"scheduler\":\"simple\",\"denoise\":1.0}},"
        + "\"14\":{\"class_type\":\"TrimVideoLatent\",\"inputs\":{\"samples\":[\"13\",0],\"trim_amount\":[\"11\",3]}},"
        + "\"15\":{\"class_type\":\"VAEDecode\",\"inputs\":{\"samples\":[\"14\",0],\"vae\":[\"3\",0]}},"
        + "\"16\":{\"class_type\":\"PreviewImage\",\"inputs\":{\"images\":[\"15\",0]}}";
    if (rapide)
        g += ",\"17\":{\"class_type\":\"LoraLoaderModelOnly\",\"inputs\":{\"model\":[\"1\",0],\"lora_name\":\"" + echapper(r.lora)
             + "\",\"strength_model\":0.7}}";
    g += "}}";
    affinage::preparer(r.a, 14.0); // Wan VACE 1.3B + lecteur de texte umt5 : environ 14 Go
    const std::string lance = affinage::requete(r.a, L"POST", L"/prompt", g, L"Content-Type: application/json");
    affinage::servi = r.a;
    const std::string id = affinage::valeur(lance, "prompt_id");
    if (id.empty()) {
        std::printf("finition refusee %.300s\n", lance.c_str());
        return {};
    }
    // attente : au plus 40 min (premier chargement des modèles compris)
    std::string histoire;
    const ULONGLONG depart = GetTickCount64();
    const double prevu = std::max(10.0, g_secParImage[rapide ? 0 : 1] * nb);
    for (int i = 0; i < 4800; ++i) {
        Sleep(500);
        if (enCours)
            enCours(std::min(0.95, (GetTickCount64() - depart) / 1000.0 / prevu));
        histoire = affinage::requete(r.a, L"GET", L"/history/" + affinage::large(id));
        if (histoire.find("\"" + id + "\"") != std::string::npos
            && (histoire.find("\"completed\": true") != std::string::npos || histoire.find("\"status_str\": \"error\"") != std::string::npos))
            break;
    }
    if (histoire.find("\"status_str\": \"success\"") == std::string::npos) {
        std::printf("finition en erreur %.300s\n", histoire.c_str());
        return {};
    }
    // durée par image retenue pour le morceau suivant (moyenne avec l'ancienne : un premier chargement compte moins)
    g_secParImage[rapide ? 0 : 1] = 0.5 * g_secParImage[rapide ? 0 : 1] + 0.5 * (GetTickCount64() - depart) / 1000.0 / std::max(1, nb);
    struct Fichier {
        std::string nom, sous, type;
    };
    std::vector<Fichier> fichiers;
    size_t p = histoire.find("\"outputs\"");
    while (p != std::string::npos && (p = histoire.find("\"filename\"", p)) != std::string::npos) {
        Fichier f{affinage::valeur(histoire, "filename", p), affinage::valeur(histoire, "subfolder", p),
                  affinage::valeur(histoire, "type", p)};
        // les vidéos envoyées sont aussi dans la réponse (aperçu de LoadVideo) : seulement les images rendues
        if (f.nom.size() > 4 && f.nom.compare(f.nom.size() - 4, 4, ".png") == 0 && f.type != "input")
            fichiers.push_back(f);
        p += 10;
    }
    std::sort(fichiers.begin(), fichiers.end(), [](const Fichier &a, const Fichier &b) { return a.nom < b.nom; });
    std::vector<cv::Mat> res;
    for (const Fichier &f : fichiers) {
        const std::string d = affinage::requete(r.a, L"GET", L"/view?filename=" + affinage::large(f.nom) + L"&subfolder="
                                                    + affinage::large(f.sous) + L"&type=" + affinage::large(f.type.empty() ? "temp" : f.type));
        cv::Mat m = affinage::dePng(d);
        if (m.empty())
            return {};
        if (m.cols != pw || m.rows != ph)
            cv::resize(m, m, cv::Size(pw, ph), 0, 0, cv::INTER_AREA);
        res.push_back(m);
    }
    if (int(res.size()) != nb) {
        std::printf("finition : %d images au lieu de %d\n", int(res.size()), nb);
        return {};
    }
    return res;
}

// ---------- contrôle du mode rapide

// moyenne locale (rayon ~ s) des pixels où poids > 0
static cv::Mat moyenneSous(const cv::Mat &img, const cv::Mat &poids, double s)
{
    cv::Mat f, w, num, den;
    img.convertTo(f, CV_32FC3);
    poids.convertTo(w, CV_32F, 1.0 / 255);
    std::vector<cv::Mat> c;
    cv::split(f, c);
    for (cv::Mat &x : c)
        x = x.mul(w);
    cv::merge(c, num);
    cv::GaussianBlur(num, num, cv::Size(), s);
    cv::GaussianBlur(w, den, cv::Size(), s);
    cv::split(num, c);
    for (cv::Mat &x : c)
        x /= cv::max(den, 1e-3);
    cv::merge(c, num);
    return num;
}

// Écart de couleur entre les deux côtés du bord de la zone (moyennes locales) : un bord visible le fait monter.
static double ecartBord(const cv::Mat &img, const cv::Mat &zone)
{
    cv::Mat dedans = zone, dehors = 255 - zone;
    const cv::Mat a = moyenneSous(img, dedans, 4), b = moyenneSous(img, dehors, 4);
    cv::Mat bord;
    cv::Mat d1, e1;
    cv::dilate(zone, d1, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
    cv::erode(zone, e1, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));
    bord = d1 - e1;
    if (cv::countNonZero(bord) == 0)
        return 0;
    cv::Mat diff;
    cv::absdiff(a, b, diff);
    std::vector<cv::Mat> c;
    cv::split(diff, c);
    cv::Mat m = cv::max(cv::max(c[0], c[1]), c[2]);
    return cv::mean(m, bord)[0];
}

// Détail (contours) dans la zone : des lettres inventées le font monter.
static double detail(const cv::Mat &img, const cv::Mat &zone)
{
    cv::Mat g, l;
    cv::cvtColor(img, g, cv::COLOR_BGR2GRAY);
    cv::Laplacian(g, l, CV_32F, 3);
    l = cv::abs(l);
    if (cv::countNonZero(zone) == 0)
        return 0;
    return cv::mean(l, zone)[0];
}

struct Mesure {
    double bord = 0, detail = 0, couleur = 0;
};

// rendu : images recollées (cadre) ; premier : premier passage recollé ; zones : masque de la zone (cadre)
// écart moyen (0 à 255) entre le rendu de l'IA vidéo et le premier passage, dans la zone refaite : un grand écart veut
// dire que l'IA a dessiné quelque chose (souvent un nouvel objet de la forme du trou) au lieu de refaire le décor
static double ecartPremier(const std::vector<cv::Mat> &rendu, const std::vector<cv::Mat> &premier, const std::vector<cv::Mat> &zones,
                           double *tache = nullptr)
{
    double somme = 0;
    long long n = 0, loin = 0;
    for (size_t k = 0; k < rendu.size() && k < premier.size() && k < zones.size(); k += 2) {
        const int c = cv::countNonZero(zones[k]);
        if (c == 0)
            continue;
        cv::Mat a, b, d;
        cv::GaussianBlur(rendu[k], a, cv::Size(), 2); // le grain et les petits détails ne comptent pas
        cv::GaussianBlur(premier[k], b, cv::Size(), 2);
        cv::absdiff(a, b, d);
        const cv::Scalar m = cv::mean(d, zones[k]);
        somme += (m[0] + m[1] + m[2]) / 3 * c;
        n += c;
        cv::Mat gris, net;
        cv::transform(d, gris, cv::Matx13f(1 / 3.f, 1 / 3.f, 1 / 3.f));
        net = (gris > 30) & (zones[k] > 0);
        loin += cv::countNonZero(net);
    }
    if (tache)
        *tache = n ? double(loin) / double(n) : 0;
    return n ? somme / double(n) : 0;
}

static Mesure mesurer(const std::vector<cv::Mat> &rendu, const std::vector<cv::Mat> &zones)
{
    Mesure m;
    int n = 0;
    for (size_t k = 0; k < rendu.size(); k += 4) {
        if (cv::countNonZero(zones[k]) == 0)
            continue;
        cv::Mat dedans;
        cv::erode(zones[k], dedans, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(7, 7)));
        m.bord += ecartBord(rendu[k], zones[k]);
        m.detail += detail(rendu[k], dedans.empty() || cv::countNonZero(dedans) == 0 ? zones[k] : dedans);
        ++n;
    }
    if (n) {
        m.bord /= n;
        m.detail /= n;
    }
    return m;
}

// ---------- grain repris autour de la zone (neige, pellicule, bruit)

static cv::Mat hautes(const cv::Mat &x, double s)
{
    cv::Mat b;
    cv::GaussianBlur(x, b, cv::Size(), s);
    return x - b;
}

// avant : image d'origine (avec le texte), apres : image refaite ; zone : masque (255) ; graine : hasard par image
static void reposerGrain(const cv::Mat &avant, cv::Mat &apres, const cv::Mat &zoneBrute, uint64_t graine)
{
    const double SIG = 3.0;
    const int B = 32;
    cv::Mat zone;
    cv::dilate(zoneBrute, zone, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(25, 25)));
    if (cv::countNonZero(zone) == 0)
        return;
    cv::Mat loin, large, anneau;
    cv::dilate(zone, loin, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(31, 31)));
    cv::dilate(zone, large, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(241, 241)));
    anneau = large & ~loin;
    cv::Mat av, ap;
    avant.convertTo(av, CV_32FC3);
    apres.convertTo(ap, CV_32FC3);
    // seulement ce qui ressemble à la zone (même couleur moyenne : l'écran, pas le cadre de la télé)
    cv::Mat moy;
    cv::GaussianBlur(ap, moy, cv::Size(), 12);
    {
        std::vector<float> v[3];
        for (int y = 0; y < zone.rows; ++y)
            for (int x = 0; x < zone.cols; ++x)
                if (zone.at<uint8_t>(y, x)) {
                    const cv::Vec3f p = moy.at<cv::Vec3f>(y, x);
                    for (int c = 0; c < 3; ++c)
                        v[c].push_back(p[c]);
                }
        cv::Vec3f ref;
        for (int c = 0; c < 3; ++c) {
            std::nth_element(v[c].begin(), v[c].begin() + v[c].size() / 2, v[c].end());
            ref[c] = v[c][v[c].size() / 2];
        }
        for (int y = 0; y < anneau.rows; ++y)
            for (int x = 0; x < anneau.cols; ++x)
                if (anneau.at<uint8_t>(y, x)) {
                    const cv::Vec3f p = moy.at<cv::Vec3f>(y, x);
                    if (std::max({std::abs(p[0] - ref[0]), std::abs(p[1] - ref[1]), std::abs(p[2] - ref[2])}) > 18)
                        anneau.at<uint8_t>(y, x) = 0;
                }
    }
    if (cv::countNonZero(anneau) < B * B * 4)
        return;
    const cv::Mat Ha = hautes(av, SIG), Hp = hautes(ap, SIG);
    cv::Scalar mo, ea, ez;
    cv::meanStdDev(Ha, mo, ea, anneau);
    cv::meanStdDev(Hp, mo, ez, zone);
    const double grainAutour = (ea[0] + ea[1] + ea[2]) / 3, grainZone = (ez[0] + ez[1] + ez[2]) / 3;
    // grain net autour, nettement plus lisse dans la zone : sinon rien à faire
    if (grainAutour < 4.0 || grainAutour < 1.4 * grainZone)
        return;
    std::vector<cv::Point> points;
    cv::findNonZero(anneau, points);
    cv::Mat fen(B, B, CV_32F);
    for (int y = 0; y < B; ++y)
        for (int x = 0; x < B; ++x)
            fen.at<float>(y, x) = float((0.5 - 0.5 * std::cos(2 * CV_PI * (y + 0.5) / B)) * (0.5 - 0.5 * std::cos(2 * CV_PI * (x + 0.5) / B)) + 1e-3);
    cv::Mat nouveau = cv::Mat::zeros(ap.size(), CV_32FC3), poids = cv::Mat::zeros(ap.size(), CV_32F);
    const cv::Rect boite = cv::boundingRect(zone);
    uint64_t h = graine * 6364136223846793005ULL + 1442695040888963407ULL;
    auto hasard = [&h](size_t n) {
        h ^= h >> 33;
        h *= 0xff51afd7ed558ccdULL;
        h ^= h >> 33;
        return size_t(h % std::max<size_t>(1, n));
    };
    const int W = ap.cols, H = ap.rows;
    for (int by = std::max(0, boite.y - B); by < std::min(H - B, boite.br().y + 1); by += B / 2)
        for (int bx = std::max(0, boite.x - B); bx < std::min(W - B, boite.br().x + 1); bx += B / 2) {
            int sy = -1, sx = -1;
            for (int essai = 0; essai < 400; ++essai) { // un morceau entièrement dans l'anneau
                const cv::Point p = points[hasard(points.size())];
                const int y = p.y - B / 2, x = p.x - B / 2;
                if (y >= 0 && y < H - B && x >= 0 && x < W - B && cv::mean(anneau(cv::Rect(x, y, B, B)))[0] > 0.97 * 255) {
                    sy = y;
                    sx = x;
                    break;
                }
            }
            if (sy < 0)
                continue;
            std::vector<cv::Mat> c;
            cv::split(Ha(cv::Rect(sx, sy, B, B)), c);
            for (cv::Mat &x : c)
                x = x.mul(fen);
            cv::Mat morceau;
            cv::merge(c, morceau);
            nouveau(cv::Rect(bx, by, B, B)) += morceau;
            poids(cv::Rect(bx, by, B, B)) += fen;
        }
    cv::Mat m;
    zone.convertTo(m, CV_32F, 1.0 / 255);
    cv::GaussianBlur(m, m, cv::Size(), 6);
    cv::Mat res = ap.clone();
    for (int y = boite.y; y < std::min(H, boite.br().y + B); ++y)
        for (int x = boite.x; x < std::min(W, boite.br().x + B); ++x) {
            const float a = m.at<float>(y, x), w = poids.at<float>(y, x);
            if (a <= 0.001f || w <= 0.01f)
                continue;
            const cv::Vec3f g = nouveau.at<cv::Vec3f>(y, x) / w, p = ap.at<cv::Vec3f>(y, x), hp = Hp.at<cv::Vec3f>(y, x);
            res.at<cv::Vec3f>(y, x) = p * (1 - a) + (p - hp + g) * a;
        }
    res.convertTo(apres, CV_8UC3);
}

// ---------- la finition

// au-delà, le rendu de l'IA vidéo est refusé (voir ecartPremier ; réglé sur un voilier redessiné et des textes effacés)
constexpr double ECART_MAX = 24.0;
// un objet dessiné dans une partie seulement de la zone (moyenne encore basse) : part de la zone très différente
constexpr double TACHE_MAX = 0.25;

// v : vidéo (couches d'avant déjà recollées) ; premier : premier passage (.texte), réécrit si la finition réussit.
// progres(x) : 0 à 1. Rend false si rien n'a été changé (premier passage gardé).
// bonnes : images déjà refaites lettre par lettre (vrai décor gardé tout autour) ; l'IA vidéo, calculée en 832 pixels de
// large, les rendrait moins nettes pour plusieurs minutes de calcul : laissées telles quelles
bool finir(Lecteur &v, const std::filesystem::path &premier, const Reglage &r, const std::set<int> &bonnes,
           const std::function<void(double)> &progres)
{
    CoucheLue c;
    if (!r.actif() || !c.ouvrir(premier))
        return false;
    const int L = c.L, H = c.H;
    // images refaites par le premier passage
    std::vector<int> faites;
    for (int i = 0; i < int(c.table.size()); ++i)
        if (c.table[size_t(i)].second > 16)
            faites.push_back(c.premiere + i);
    if (faites.empty() || v.L != L || v.H != H)
        return false;
    std::vector<int> aFinir;
    for (int i : faites)
        if (!bonnes.count(i))
            aFinir.push_back(i);
    if (aFinir.empty())
        return false;
    // suites d'images consécutives, coupées en morceaux d'au plus NB images (RECOUVRE_T en commun)
    constexpr int NB = 49, RECOUVRE_T = 8;
    struct Morceau {
        int a, b; // images refaites a..b
    };
    std::vector<Morceau> morceaux;
    for (size_t i = 0; i < aFinir.size();) {
        size_t j = i;
        while (j + 1 < aFinir.size() && aFinir[j + 1] == aFinir[j] + 1)
            ++j;
        const int a = aFinir[i], b = aFinir[j];
        for (int d = a;; d += NB - RECOUVRE_T) {
            const int f = std::min(b, d + NB - 1);
            morceaux.push_back({d, f});
            if (f == b)
                break;
        }
        i = j + 1;
    }
    const int nbTotal = int(aFinir.size());
    const std::filesystem::path temp = std::filesystem::temp_directory_path() / L"pixane-video-finition";
    std::error_code ec;
    std::filesystem::create_directories(temp, ec);
    const std::filesystem::path fCtl = temp / L"controle.mkv", fMsk = temp / L"masques.mkv";

    // résultats : pièce RGBA par image (fondues sur les images communes à deux morceaux)
    struct Piece {
        cv::Rect r;
        cv::Mat bgr, alpha; // CV_32FC3, CV_32F (somme pondérée), poids
        cv::Mat poids;
    };
    std::map<int, Piece> pieces;
    const std::filesystem::path partiel = premier.wstring() + L".video";
    EcrivainTexte ecr;
    if (!ecr.ouvrir(partiel, uint32_t(L), uint32_t(H), c.table.empty() ? v.ips : v.ips, c.premiere, int(c.table.size())))
        return false;
    auto ecrire = [&](int numero, const Piece &p) {
        cv::Mat rgba(p.r.size(), CV_8UC4);
        for (int y = 0; y < p.r.height; ++y)
            for (int x = 0; x < p.r.width; ++x) {
                const float w = std::max(p.poids.at<float>(y, x), 1e-6f);
                const cv::Vec3f b = p.bgr.at<cv::Vec3f>(y, x) / w;
                const float a = p.alpha.at<float>(y, x) / w;
                rgba.at<cv::Vec4b>(y, x) = cv::Vec4b(cv::saturate_cast<uint8_t>(b[2]), cv::saturate_cast<uint8_t>(b[1]),
                                                     cv::saturate_cast<uint8_t>(b[0]), cv::saturate_cast<uint8_t>(a * 255));
            }
        return ecr.ajouter(numero, p.r, rgba);
    };
    // pièce du premier passage, telle quelle (morceau raté)
    auto recopier = [&](int numero) {
        cv::Rect rc;
        cv::Mat rgba;
        if (c.piece(numero, rc, rgba))
            return ecr.ajouter(numero, rc, rgba);
        return true;
    };
    int faitesTraitees = 0, rapides = 0, normaux = 0, rates = 0;
    std::set<int> ecrites;
    for (size_t mi = 0; mi < morceaux.size(); ++mi) {
        const Morceau &mo = morceaux[mi];
        // longueur 4k + 1 (VACE) : images voisines ajoutées comme contexte (rien à refaire dedans)
        int a = mo.a, b = mo.b;
        while ((b - a) % 4 != 0)
            ++b;
        // lecture des images et des zones
        std::vector<cv::Mat> images, zones, refaites;
        v.aller(double(a) / v.ips - 1.0);
        cv::Mat im;
        int numero = -1;
        while (int(images.size()) < b - a + 1 && v.suivante(im, numero)) {
            if (numero < a)
                continue;
            while (int(images.size()) < numero - a && !images.empty()) { // image manquante : la précédente
                images.push_back(images.back().clone());
                zones.push_back(cv::Mat::zeros(H, L, CV_8U));
                refaites.push_back(images.back().clone());
            }
            if (numero > b)
                break;
            cv::Mat z = cv::Mat::zeros(H, L, CV_8U), ref = im.clone();
            cv::Rect rc;
            cv::Mat rgba;
            if (numero <= mo.b && c.piece(numero, rc, rgba)) {
                std::vector<cv::Mat> ch;
                cv::split(rgba, ch);
                z(rc).setTo(255, ch[3] > 20);
                c.appliquer(numero, ref);
            }
            images.push_back(im.clone());
            zones.push_back(z);
            refaites.push_back(ref);
        }
        const int nb = int(images.size());
        if (nb < 5) { // trop court (fin de la vidéo) : premier passage gardé
            for (int n = mo.a; n <= mo.b; ++n)
                if (!ecrites.count(n) && !pieces.count(n))
                    recopier(n), ecrites.insert(n);
            continue;
        }
        const int nbv = (nb - 1) / 4 * 4 + 1;
        // cadre : zone + marge
        cv::Mat tout = cv::Mat::zeros(H, L, CV_8U);
        for (const cv::Mat &z : zones)
            tout |= z;
        const cv::Rect bz = cv::boundingRect(tout);
        if (bz.area() == 0)
            continue;
        const int mx = int(bz.width * 0.25) + 32, my = int(bz.height * 0.6) + 32;
        const cv::Rect cadre = cv::Rect(bz.x - mx, bz.y - my, bz.width + 2 * mx, bz.height + 2 * my) & cv::Rect(0, 0, L, H);
        const double k = std::min(1.0, 832.0 / std::max(cadre.width, cadre.height));
        const int pw = std::max(16, int(cadre.width * k) / 16 * 16), ph = std::max(16, int(cadre.height * k) / 16 * 16);
        const cv::Mat noyau6 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(13, 13));
        std::vector<cv::Mat> ctl, msk, zp;
        for (int i = 0; i < nbv; ++i) {
            cv::Mat z;
            cv::dilate(zones[size_t(i)](cadre), z, noyau6);
            cv::Mat zr, ir;
            cv::resize(z, zr, cv::Size(pw, ph), 0, 0, cv::INTER_LINEAR);
            zr = zr > 20;
            cv::resize(images[size_t(i)](cadre), ir, cv::Size(pw, ph), 0, 0, cv::INTER_AREA);
            ir.setTo(cv::Scalar(127, 127, 127), zr);
            ctl.push_back(ir);
            cv::Mat m3;
            cv::cvtColor(zr, m3, cv::COLOR_GRAY2BGR);
            msk.push_back(m3);
            zp.push_back(z);
        }
        std::vector<cv::Mat> res;
        const bool rapide = r.rapide;
        const std::string nomC = "pixane-video-controle.mkv", nomM = "pixane-video-masques.mkv";
        std::string sc, sm;
        if (ecrireVideo(fCtl, ctl, v.ips) && ecrireVideo(fMsk, msk, v.ips)) {
            sc = envoyer(r, fCtl, nomC);
            sm = envoyer(r, fMsk, nomM);
        }
        auto recoller = [&](const std::vector<cv::Mat> &res, std::vector<cv::Mat> &rendus, std::vector<cv::Mat> &alphas) {
            rendus.clear();
            alphas.clear();
            for (int i = 0; i < nbv; ++i) {
                cv::Mat g;
                cv::resize(res[size_t(i)], g, cadre.size(), 0, 0, cv::INTER_CUBIC);
                cv::Mat al;
                cv::dilate(zp[size_t(i)], al, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(7, 7)));
                al.convertTo(al, CV_32F, 1.0 / 255);
                cv::GaussianBlur(al, al, cv::Size(), 3);
                cv::Mat o = images[size_t(i)](cadre).clone();
                for (int y = 0; y < o.rows; ++y)
                    for (int x = 0; x < o.cols; ++x) {
                        const float w = al.at<float>(y, x);
                        if (w > 0) {
                            cv::Vec3b &d = o.at<cv::Vec3b>(y, x);
                            const cv::Vec3b s = g.at<cv::Vec3b>(y, x);
                            for (int ch = 0; ch < 3; ++ch)
                                d[ch] = cv::saturate_cast<uint8_t>(s[ch] * w + d[ch] * (1 - w));
                        }
                    }
                rendus.push_back(o);
                alphas.push_back(al);
            }
        };
        std::vector<cv::Mat> rendus, alphas;
        const double base = double(faitesTraitees) / nbTotal, part = double(mo.b - mo.a + 1) / nbTotal;
        progres(base + 0.05 * part);
        if (!sc.empty() && !sm.empty()) {
            if (rapide) {
                res = calculer(r, sc, sm, pw, ph, nbv, true, [&](double x) { progres(base + (0.05 + 0.25 * x) * part); });
                if (!res.empty()) {
                    recoller(res, rendus, alphas);
                    // contrôle : comparé au premier passage (même cadre)
                    std::vector<cv::Mat> prem, zc;
                    for (int i = 0; i < nbv; ++i) {
                        prem.push_back(refaites[size_t(i)](cadre));
                        zc.push_back(zones[size_t(i)](cadre));
                    }
                    const Mesure mr = mesurer(rendus, zc), mp = mesurer(prem, zc);
                    const bool lettres = mr.detail > 2.0 * mp.detail + 6.0;
                    const bool bord = mr.bord > 1.5 * mp.bord + 6.0;
                    std::printf("controle images %d-%d detail %.1f (premier %.1f) bord %.1f (premier %.1f)%s\n", mo.a, mo.b, mr.detail,
                                mp.detail, mr.bord, mp.bord, lettres || bord ? " : refait en mode normal" : "");
                    std::fflush(stdout);
                    if (lettres || bord)
                        res.clear();
                    else
                        ++rapides;
                }
                progres(base + 0.3 * part);
            }
            if (res.empty()) {
                {
                    const double x0 = rapide ? 0.3 : 0.05;
                    res = calculer(r, sc, sm, pw, ph, nbv, false, [&](double x) { progres(base + (x0 + (0.95 - x0) * x) * part); });
                }
                if (!res.empty()) {
                    recoller(res, rendus, alphas);
                    ++normaux;
                }
            }
        }
        if (!res.empty()) { // contrôle : l'IA vidéo ne doit pas redessiner un objet à la place du décor
            std::vector<cv::Mat> prem, zc;
            for (int i = 0; i < nbv; ++i) {
                prem.push_back(refaites[size_t(i)](cadre));
                zc.push_back(zones[size_t(i)](cadre));
            }
            double tache = 0;
            const double ecart = ecartPremier(rendus, prem, zc, &tache);
            const bool objet = ecart > ECART_MAX || tache > TACHE_MAX;
            std::printf("controle images %d-%d ecart avec le premier passage %.1f, tache %.2f%s\n", mo.a, mo.b, ecart, tache,
                        objet ? " : premier passage garde" : "");
            std::fflush(stdout);
            if (const char *j = std::getenv("PIXANE_JOURNAL_FINITION")) {
                if (FILE *f = std::fopen(j, "a")) {
                    std::fprintf(f, "images %d-%d ecart %.1f tache %.2f%s\n", mo.a, mo.b, ecart, tache, objet ? " : premier passage garde" : "");
                    std::fclose(f);
                }
            }
            if (objet)
                res.clear();
        }
        if (res.empty()) { // moteur en erreur, ou objet redessiné : premier passage gardé pour ces images
            ++rates;
            for (int n = mo.a; n <= mo.b; ++n)
                if (!ecrites.count(n) && !pieces.count(n))
                    recopier(n), ecrites.insert(n);
            faitesTraitees += mo.b - mo.a + 1;
            progres(double(faitesTraitees) / nbTotal);
            continue;
        }
        // grain repris, puis pièces (fondues avec le morceau d'avant sur les images communes)
        for (int i = 0; i < nbv; ++i) {
            const int n = a + i;
            if (n > mo.b || cv::countNonZero(zp[size_t(i)]) == 0)
                continue;
            cv::Mat rendu = rendus[size_t(i)];
            if (!std::getenv("PIXANE_SANS_GRAIN")) {
                cv::Mat grand = images[size_t(i)].clone();
                rendu.copyTo(grand(cadre));
                cv::Mat zg = cv::Mat::zeros(H, L, CV_8U);
                zp[size_t(i)].copyTo(zg(cadre));
                reposerGrain(images[size_t(i)], grand, zg, uint64_t(n) + 1);
                rendu = grand(cadre).clone();
            }
            // poids : montée sur les images communes avec le morceau suivant / précédent
            double w = 1.0;
            if (mi > 0 && morceaux[mi - 1].b >= n && morceaux[mi - 1].b - mo.a + 1 > 0)
                w = std::clamp((n - mo.a + 1.0) / (morceaux[mi - 1].b - mo.a + 2.0), 0.05, 1.0);
            if (mi + 1 < morceaux.size() && morceaux[mi + 1].a <= n && morceaux[mi + 1].a == mo.b - RECOUVRE_T + 1)
                w = std::min(w, std::clamp((mo.b - n + 1.0) / (mo.b - morceaux[mi + 1].a + 2.0), 0.05, 1.0));
            Piece &p = pieces[n];
            if (p.r.area() == 0) {
                p.r = cadre;
                p.bgr = cv::Mat::zeros(cadre.size(), CV_32FC3);
                p.alpha = cv::Mat::zeros(cadre.size(), CV_32F);
                p.poids = cv::Mat::zeros(cadre.size(), CV_32F);
            } else if (p.r != cadre) { // cadres différents : agrandi à leur union
                const cv::Rect u = p.r | cadre;
                Piece q{u, cv::Mat::zeros(u.size(), CV_32FC3), cv::Mat::zeros(u.size(), CV_32F), cv::Mat::zeros(u.size(), CV_32F)};
                const cv::Rect o(p.r.x - u.x, p.r.y - u.y, p.r.width, p.r.height);
                p.bgr.copyTo(q.bgr(o));
                p.alpha.copyTo(q.alpha(o));
                p.poids.copyTo(q.poids(o));
                // hors de l'ancien cadre : l'image d'origine, sans rien recoller
                p = q;
            }
            const cv::Rect o(cadre.x - p.r.x, cadre.y - p.r.y, cadre.width, cadre.height);
            cv::Mat f;
            rendu.convertTo(f, CV_32FC3);
            p.bgr(o) += f * w;
            p.alpha(o) += alphas[size_t(i)] * w;
            p.poids(o) += w;
        }
        // images finies (plus dans le morceau suivant) : écrites
        const int limite = mi + 1 < morceaux.size() ? morceaux[mi + 1].a : INT_MAX;
        for (auto it = pieces.begin(); it != pieces.end();) {
            if (it->first < limite) {
                // là où aucun morceau n'a mis de poids (union de cadres), pièce transparente
                cv::Mat pz = it->second.poids <= 0;
                it->second.poids.setTo(1, pz);
                if (!ecrire(it->first, it->second)) {
                    std::filesystem::remove(partiel, ec);
                    return false;
                }
                ecrites.insert(it->first);
                it = pieces.erase(it);
            } else {
                ++it;
            }
        }
        faitesTraitees += mo.b - mo.a + 1 - (limite <= mo.b ? mo.b - limite + 1 : 0);
        progres(std::min(1.0, double(faitesTraitees) / nbTotal));
    }
    for (auto &[n, p] : pieces) {
        cv::Mat pz = p.poids <= 0;
        p.poids.setTo(1, pz);
        ecrire(n, p);
        ecrites.insert(n);
    }
    // images du premier passage qu'aucun morceau n'a touchées
    for (int n : faites)
        if (!ecrites.count(n))
            recopier(n);
    std::filesystem::remove(fCtl, ec);
    std::filesystem::remove(fMsk, ec);
    affinage::liberer();
    std::printf("finition video : %d morceau(x) rapide(s), %d normal(aux), %d garde(s)\n", rapides, normaux, rates);
    if (rates == int(morceaux.size()) || !ecr.finir()) {
        std::filesystem::remove(partiel, ec);
        return false;
    }
    c.f.close(); // sinon Windows refuse de remplacer le fichier
    std::filesystem::remove(premier, ec);
    std::filesystem::rename(partiel, premier, ec);
    return !ec;
}

} // namespace finition
