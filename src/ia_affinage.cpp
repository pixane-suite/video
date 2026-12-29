// Affinage de ce qui est inventé par Flux Fill (moteur IA de la Suite, ComfyUI) : voir ia_affinage.h.
//
// LaMa remplit une grande zone en 512 × 512 : réduite, inventée puis agrandie, elle reste floue (« aquarelle »). Flux Fill
// (modèle de Black Forest Labs, déjà installé pour Pixane Photo) la redessine à pleine définition en partant de LaMa,
// à 60 % de force (recette « Effacer » de Pixane Photo) : la forme reste celle de LaMa, le détail devient crédible
// (arbres, pavés). À 100 %, Flux invente parfois un nouveau personnage : à éviter. Essai sur « Homem de dos2 » :
// netteté 4,4 → 7,5 (vrai décor : 12,9), 40 s par image inventée. Une seule image par partie inventée : le reste de
// la vidéo la reprend par le mouvement.
//
// Échanges avec ComfyUI par WinHTTP (Windows) : envoi de l'image (le trou en transparence), envoi de la recette,
// attente, lecture du résultat. En cas d'erreur, l'image de LaMa est gardée.

#include "ia_affinage.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include <opencv2/imgproc.hpp>

#include <png.h>

#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

namespace affinage {

Adresse servi; // moteur qui a reçu un travail (à libérer à la fin)

// réponse d'une requête (corps), vide en cas d'erreur
std::string requete(const Adresse &a, const wchar_t *methode, const std::wstring &chemin, const std::string &corps,
                    const std::wstring &entetes, int *statut)
{
    std::string reponse;
    HINTERNET s = WinHttpOpen(L"Pixane Video", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s)
        return reponse;
    WinHttpSetTimeouts(s, 5000, 5000, 600000, 600000);
    HINTERNET c = WinHttpConnect(s, a.hote.c_str(), a.port, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, methode, chemin.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0) : nullptr;
    if (r && WinHttpSendRequest(r, entetes.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : entetes.c_str(), DWORD(-1L),
                                corps.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)corps.data(), DWORD(corps.size()),
                                DWORD(corps.size()), 0)
        && WinHttpReceiveResponse(r, nullptr)) {
        DWORD code = 0, t = sizeof(code);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &t, WINHTTP_NO_HEADER_INDEX);
        if (statut)
            *statut = int(code);
        DWORD n = 0;
        while (WinHttpQueryDataAvailable(r, &n) && n > 0) {
            const size_t debut = reponse.size();
            reponse.resize(debut + n);
            DWORD lu = 0;
            if (!WinHttpReadData(r, reponse.data() + debut, n, &lu))
                break;
            reponse.resize(debut + lu);
        }
    }
    if (r)
        WinHttpCloseHandle(r);
    if (c)
        WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return reponse;
}

// valeur texte qui suit "cle": dans un JSON (recherche simple, suffisante pour les réponses de ComfyUI)
std::string valeur(const std::string &json, const std::string &cle, size_t depuis)
{
    const size_t p = json.find("\"" + cle + "\"", depuis);
    if (p == std::string::npos)
        return {};
    const size_t d = json.find('"', json.find(':', p) + 1);
    if (d == std::string::npos)
        return {};
    const size_t f = json.find('"', d + 1);
    return f == std::string::npos ? std::string() : json.substr(d + 1, f - d - 1);
}

std::wstring large(const std::string &s)
{
    return std::wstring(s.begin(), s.end()); // noms ASCII seulement (fichiers et identifiants de ComfyUI)
}

// PNG par libpng (OpenCV de pixane-ia est compilé sans PNG)
static std::vector<uint8_t> versPng(const cv::Mat &bgra)
{
    png_image im{};
    im.version = PNG_IMAGE_VERSION;
    im.width = png_uint_32(bgra.cols);
    im.height = png_uint_32(bgra.rows);
    im.format = PNG_FORMAT_BGRA;
    png_alloc_size_t taille = 0;
    if (!png_image_write_to_memory(&im, nullptr, &taille, 0, bgra.data, png_int_32(bgra.step), nullptr))
        return {};
    std::vector<uint8_t> o(taille);
    if (!png_image_write_to_memory(&im, o.data(), &taille, 0, bgra.data, png_int_32(bgra.step), nullptr))
        return {};
    o.resize(taille);
    return o;
}

cv::Mat dePng(const std::string &data)
{
    png_image im{};
    im.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&im, data.data(), data.size()))
        return {};
    im.format = PNG_FORMAT_BGR;
    cv::Mat m(int(im.height), int(im.width), CV_8UC3);
    if (!png_image_finish_read(&im, nullptr, m.data, png_int_32(m.step), nullptr)) {
        png_image_free(&im);
        return {};
    }
    return m;
}

// bgr : image (zone autour du trou) déjà remplie par LaMa ; trous : 255 = inventé. Rend l'image affinée (vide si erreur).
cv::Mat affiner(const Adresse &a, const cv::Mat &bgr, const cv::Mat &trous, uint64_t graine)
{
    if (!a.actif())
        return {};
    // Flux travaille par 16 pixels : bord recopié jusqu'au multiple de 16, retiré au retour
    cv::Mat img, msk;
    const int bx = (16 - bgr.cols % 16) % 16, by = (16 - bgr.rows % 16) % 16;
    cv::copyMakeBorder(bgr, img, 0, by, 0, bx, cv::BORDER_REPLICATE);
    cv::copyMakeBorder(trous, msk, 0, by, 0, bx, cv::BORDER_REPLICATE);
    cv::Mat rgba;
    cv::cvtColor(img, rgba, cv::COLOR_BGR2BGRA);
    std::vector<cv::Mat> canaux;
    cv::split(rgba, canaux);
    canaux[3] = 255 - (msk > 0);
    cv::merge(canaux, rgba);
    const std::vector<uint8_t> png = versPng(rgba);
    if (png.empty())
        return {};

    // 1) envoi de l'image
    const std::string borne = "----PixaneVideoAffinage7d1f";
    std::string corps = "--" + borne + "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"pixane-video-affinage.png\"\r\n"
                        "Content-Type: image/png\r\n\r\n";
    corps.append(reinterpret_cast<const char *>(png.data()), png.size());
    corps += "\r\n--" + borne + "\r\nContent-Disposition: form-data; name=\"overwrite\"\r\n\r\ntrue\r\n--" + borne + "--\r\n";
    const std::string envoi = requete(a, L"POST", L"/upload/image", corps, large("Content-Type: multipart/form-data; boundary=" + borne));
    const std::string nom = valeur(envoi, "name");
    if (nom.empty())
        return {};

    // 2) recette : Flux Fill sur l'image de LaMa, seule la zone du trou recalculée (comme « Effacer » de Pixane Photo)
    char graineTxt[32];
    std::snprintf(graineTxt, sizeof graineTxt, "%llu", (unsigned long long)(graine % 1000000007ULL));
    char forceTxt[32];
    std::snprintf(forceTxt, sizeof forceTxt, "%.3f", a.force);
    const std::string chargeur = a.gguf
        ? "{\"class_type\":\"UnetLoaderGGUF\",\"inputs\":{\"unet_name\":\"" + a.modele + "\"}}"
        : "{\"class_type\":\"UNETLoader\",\"inputs\":{\"unet_name\":\"" + a.modele + "\",\"weight_dtype\":\"fp8_e4m3fn\"}}";
    const std::string recette = std::string("{\"prompt\":{")
        + "\"10\":{\"class_type\":\"LoadImage\",\"inputs\":{\"image\":\"" + nom + "\"}},"
        + "\"20\":" + chargeur + ","
        + "\"21\":{\"class_type\":\"DualCLIPLoader\",\"inputs\":{\"clip_name1\":\"clip_l.safetensors\",\"clip_name2\":\"t5xxl_fp8_e4m3fn_scaled.safetensors\",\"type\":\"flux\",\"device\":\"default\"}},"
        + "\"22\":{\"class_type\":\"VAELoader\",\"inputs\":{\"vae_name\":\"ae.safetensors\"}},"
        + "\"23\":{\"class_type\":\"DifferentialDiffusion\",\"inputs\":{\"model\":[\"20\",0],\"strength\":1.0}},"
        + "\"24\":{\"class_type\":\"CLIPTextEncode\",\"inputs\":{\"text\":\"\",\"clip\":[\"21\",0]}},"
        + "\"25\":{\"class_type\":\"FluxGuidance\",\"inputs\":{\"conditioning\":[\"24\",0],\"guidance\":30.0}},"
        + "\"26\":{\"class_type\":\"ConditioningZeroOut\",\"inputs\":{\"conditioning\":[\"24\",0]}},"
        + "\"27\":{\"class_type\":\"InpaintModelConditioning\",\"inputs\":{\"positive\":[\"25\",0],\"negative\":[\"26\",0],\"vae\":[\"22\",0],\"pixels\":[\"10\",0],\"mask\":[\"10\",1],\"noise_mask\":true}},"
        + "\"29\":{\"class_type\":\"KSampler\",\"inputs\":{\"model\":[\"23\",0],\"seed\":" + graineTxt + ",\"steps\":20,\"cfg\":1.0,\"sampler_name\":\"euler\",\"scheduler\":\"simple\",\"positive\":[\"27\",0],\"negative\":[\"27\",1],\"latent_image\":[\"27\",2],\"denoise\":" + forceTxt + "}},"
        + "\"30\":{\"class_type\":\"VAEDecode\",\"inputs\":{\"samples\":[\"29\",0],\"vae\":[\"22\",0]}},"
        + "\"31\":{\"class_type\":\"PreviewImage\",\"inputs\":{\"images\":[\"30\",0]}}"
        + "}}";
    preparer(a, 20.0); // Flux Fill + lecteurs de texte : environ 20 Go
    const std::string lance = requete(a, L"POST", L"/prompt", recette, L"Content-Type: application/json");
    servi = a;
    const std::string id = valeur(lance, "prompt_id");
    if (id.empty()) {
        std::fprintf(stderr, "affinage refusé : %.300s\n", lance.c_str());
        return {};
    }

    // 3) attente (au plus 15 min : premier chargement du modèle compris)
    std::string histoire;
    for (int i = 0; i < 1800; ++i) {
        Sleep(500);
        histoire = requete(a, L"GET", L"/history/" + large(id));
        if (histoire.find("\"" + id + "\"") != std::string::npos
            && (histoire.find("\"completed\": true") != std::string::npos || histoire.find("\"status_str\": \"error\"") != std::string::npos))
            break;
    }
    if (histoire.find("\"status_str\": \"success\"") == std::string::npos) {
        std::fprintf(stderr, "affinage en erreur : %.300s\n", histoire.c_str());
        return {};
    }
    const size_t p31 = histoire.find("\"31\"");
    const std::string fichier = valeur(histoire, "filename", p31 == std::string::npos ? 0 : p31);
    const std::string sous = valeur(histoire, "subfolder", p31 == std::string::npos ? 0 : p31);
    const std::string type = valeur(histoire, "type", p31 == std::string::npos ? 0 : p31);
    if (fichier.empty())
        return {};

    // 4) lecture du résultat
    const std::string data = requete(a, L"GET", L"/view?filename=" + large(fichier) + L"&subfolder=" + large(sous) + L"&type=" + large(type.empty() ? "temp" : type));
    if (data.empty())
        return {};
    cv::Mat res = dePng(data);
    if (res.empty())
        return {};
    if (res.size() != img.size())
        cv::resize(res, res, img.size(), 0, 0, cv::INTER_LANCZOS4);
    if (a.entiere)
        return res(cv::Rect(0, 0, bgr.cols, bgr.rows)).clone();
    cv::Mat sortie = bgr.clone();
    res(cv::Rect(0, 0, bgr.cols, bgr.rows)).copyTo(sortie, trous > 0);
    return sortie;
}

// « port|modèle|gguf ou complet|force » (donné par Pixane Video), ou PIXANE_AFFINER pour les essais
Adresse lire(const std::string &texte)
{
    Adresse a;
    std::string t = texte;
    if (t.empty())
        if (const char *e = std::getenv("PIXANE_AFFINER"))
            t = e;
    if (t.empty())
        return a;
    std::vector<std::string> p;
    size_t d = 0;
    for (size_t f; (f = t.find('|', d)) != std::string::npos; d = f + 1)
        p.push_back(t.substr(d, f - d));
    p.push_back(t.substr(d));
    a.port = (unsigned short)(std::atoi(p[0].c_str()));
    a.modele = p.size() > 1 ? p[1] : "flux1-fill-dev.safetensors";
    a.gguf = p.size() > 2 && p[2] == "gguf";
    if (p.size() > 3)
        a.force = std::clamp(std::atof(p[3].c_str()), 0.2, 0.9);
    return a;
}

// ---- moteur commun à la Suite : attendre l'autre logiciel, faire de la place (11/12/2026) ----
// Pixane Photo et Pixane Video peuvent être ouverts en même temps et envoyer chacun un gros calcul au même moteur : leurs
// gros modèles (Qwen + Flux…) seraient chargés ensemble et la mémoire vive déborderait. Avant un gros calcul : attendre
// que le moteur ait fini (file vide), puis vérifier la mémoire libre ; si elle manque, tout décharger (/free, fait par
// le moteur entre deux calculs, jamais au milieu) et faire une courte pause le temps que Windows rende la mémoire.

static double libreGo()
{
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof(m);
    if (const char *e = std::getenv("PIXANE_ESSAI_LIBRE"))
        return std::atof(e);
    return GlobalMemoryStatusEx(&m) ? double(m.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0) : 0.0;
}

// Go qui manquent (0 : assez) ; une partie des modèles va sur la carte graphique ; 3 Go gardés pour Windows
double placeManquante(double besoinGo, double carteGo, double libre)
{
    if (libre <= 0 || besoinGo <= 0)
        return 0;
    return (std::max)(0.0, (std::max)(2.0, besoinGo - 0.6 * (std::max)(carteGo, 0.0)) + 3.0 - libre);
}

// "cle": [ ... ] non vide dans la réponse de /queue
static bool listePleine(const std::string &json, const char *cle)
{
    const size_t p = json.find(std::string("\"") + cle + "\"");
    if (p == std::string::npos)
        return false;
    const size_t c = json.find('[', p);
    if (c == std::string::npos)
        return false;
    const size_t n = json.find_first_not_of(" \t\r\n", c + 1);
    return n != std::string::npos && json[n] != ']';
}

bool occupe(const Adresse &a)
{
    int statut = 0;
    const std::string q = requete(a, L"GET", L"/queue", {}, {}, &statut);
    return statut == 200 && (listePleine(q, "queue_running") || listePleine(q, "queue_pending"));
}

void preparer(const Adresse &a, double besoinGo)
{
    bool dit = false;
    while (occupe(a)) {
        if (!dit)
            std::printf("moteur occupe par un autre logiciel de la Suite : attente\n");
        dit = true;
        std::fflush(stdout);
        Sleep(1000);
    }
    static bool place = false; // une fois par travail : ensuite les modèles sont ceux de Pixane Video
    if (place)
        return;
    place = true;
    double carte = 0;
    const std::string st = requete(a, L"GET", L"/system_stats");
    const size_t v = st.find("\"vram_total\"");
    if (v != std::string::npos)
        carte = std::atof(st.c_str() + st.find(':', v) + 1) / (1024.0 * 1024.0 * 1024.0);
    if (placeManquante(besoinGo, carte, libreGo()) <= 0)
        return;
    std::printf("memoire libre insuffisante : moteur vide, pause\n");
    std::fflush(stdout);
    requete(a, L"POST", L"/free", "{\"unload_models\":true,\"free_memory\":true}", L"Content-Type: application/json");
    const ULONGLONG debut = GetTickCount64();
    double meilleur = libreGo();
    ULONGLONG depuis = debut;
    while (GetTickCount64() - debut < 20000) {
        Sleep(500);
        const double l = libreGo();
        if (placeManquante(besoinGo, carte, l) <= 0)
            break;
        if (l > meilleur + 0.2) {
            meilleur = l;
            depuis = GetTickCount64();
        } else if (GetTickCount64() - depuis > 3000) {
            break; // la mémoire ne remonte plus : petit PC, inutile d'attendre
        }
    }
}

Adresse adresse;

void liberer()
{
    // pas pendant un calcul de Pixane Photo (moteur commun) : ses modèles lui resservent ; Photo vide lui-même le
    // moteur après son dernier calcul quand la mémoire manque
    if (servi.actif() && !occupe(servi))
        requete(servi, L"POST", L"/free", "{\"unload_models\":true,\"free_memory\":true}", L"Content-Type: application/json");
    servi = {};
}

} // namespace affinage
