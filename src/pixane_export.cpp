// pixane-export.exe : calcule un montage (fichier MLT XML écrit par Pixane Video) vers un fichier vidéo.
// Lancé par la file d'exportation de Pixane Video dans un processus séparé : si l'export plante, le logiciel ne
// plante pas. N'utilise que les bibliothèques MLT et FFmpeg (LGPL).
//
// Usage : pixane-export <montage.mlt> <fichier de sortie> [propriété=valeur ...]
//   les propriétés sont celles du « consumer » avformat de MLT (vcodec, acodec, vb, ab, f…).
//   copier_son=<fichier> copier_entree= copier_duree= copier_debut= (secondes) : le son de ce fichier est recopié sans
//   être réencodé (voir copie_son.h).
//   morceau_debut= morceau_fin= (images, fin comprise) : seulement ce morceau du montage (aperçu calculé).
//   sonie=<LUFS> (-14, -16, -23) : le son final est d'abord mesuré (EBU R128, libebur128, MIT), puis monté ou baissé
//   pour avoir ce volume perçu, sans que la crête dépasse -1 dB.
//   ajouter_51=simple|ia : le premier fichier est une vidéo finie ; elle est recopiée sans être réencodée, avec une piste 5.1 en
//   plus (codes 6 : déjà un 5.1, 7 : pas de son). Avec surround_arriere, surround_piste, surround_modele, acodec, ab, f, movflags.
//   surround=simple|ia surround_arriere=<0-100> surround_piste=51|20|seul surround_modele=<onnx> : 5.1 créé à partir de la
//   stéréo, et stéréo d'origine dans une autre piste (voir surround.h).
// Sortie standard : « progression <image> <total> » plusieurs fois par seconde, puis « fini » ou « erreur ».
// Code de retour : 0 = fichier écrit, 1 = mauvais appel, 2 = montage illisible, 3 = encodage impossible.

#include "journal_bord.h"
#include <windows.h>
#include "copie_transparente.h"
#include "copie_son.h"
#include "surround.h"
#include "filtres_pixane.h"

#include <Mlt.h>
#include <ebur128.h>
extern "C" {
#include <libavutil/pixfmt.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

// barre de progression : mesure du volume, première passe, encodage (parts égales)
int g_phases = 1, g_phase = 0;
void avancer(int position, int total)
{
    std::printf("progression %d %d\n", int((static_cast<long long>(g_phase) * total + position) / g_phases), total);
}

// Les arguments arrivent en UTF-16 sous Windows ; MLT attend de l'UTF-8.
std::string utf8(const wchar_t *texte)
{
#ifdef _WIN32
    const int n = WideCharToMultiByte(CP_UTF8, 0, texte, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, texte, -1, s.data(), n, nullptr, nullptr);
    return s;
#else
    return {};
#endif
}

// Volume perçu (LUFS) et crête (dB) du son du montage ; « ok » faux s'il n'y a pas de son (ou du silence).
struct Sonie {
    bool ok = false;
    double lufs = 0, crete = -100;
};

Sonie mesurerMontage(Mlt::Producer &montage, Mlt::Profile &profil, int total, int canaux, int frequence)
{
    Sonie m;
    ebur128_state *etat = ebur128_init(unsigned(canaux), unsigned(frequence), EBUR128_MODE_I | EBUR128_MODE_SAMPLE_PEAK);
    if (!etat)
        return m;
    const double ips = profil.fps() > 0 ? profil.fps() : 25;
    montage.set_speed(1);
    montage.seek(0);
    for (int i = 0; i < total; ++i) {
        std::unique_ptr<Mlt::Frame> f(montage.get_frame());
        if (!f)
            break;
        // le son seul : l'image n'est pas calculée (pas de get_image)
        mlt_audio_format format = mlt_audio_f32le; // entrelacé, comme libebur128 l'attend
        int freq = frequence, ch = canaux;
        int n = mlt_audio_calculate_frame_samples(ips, frequence, i);
        const auto *s = static_cast<const float *>(f->get_audio(format, freq, ch, n));
        if (s && n > 0 && ch == canaux && format == mlt_audio_f32le)
            ebur128_add_frames_float(etat, s, size_t(n));
        if (i % 25 == 0)
            avancer(i, total); // la mesure : sa part de la barre
    }
    double sonie = 0;
    if (ebur128_loudness_global(etat, &sonie) == EBUR128_SUCCESS && std::isfinite(sonie) && sonie > -70) {
        double crete = 0;
        for (int c = 0; c < canaux; ++c) {
            double pc = 0;
            if (ebur128_sample_peak(etat, unsigned(c), &pc) == EBUR128_SUCCESS)
                crete = std::max(crete, pc);
        }
        m.ok = true;
        m.lufs = sonie;
        m.crete = crete > 0 ? 20 * std::log10(crete) : -100;
    }
    ebur128_destroy(&etat);
    return m;
}

// Logo posé sur toute la vidéo. Le fichier est lu une seule fois, avant l'exportation ; ensuite les fils qui calculent
// les images ne font que le lire. Le filtre « watermark » de MLT partage son lecteur et ses réglages entre les fils :
// logo remplacé par un rectangle blanc, ou mal placé sur une image, au hasard.
struct LogoPose
{
    struct Taille { int largeur = 0, hauteur = 0, l = 0, h = 0; std::vector<uint8_t> pixels; };
    std::vector<uint8_t> source; // RGBA, couleurs déjà multipliées par la transparence
    int sl = 0, sh = 0;
    double x = 0, y = 0, l = 0, h = 0; // fraction de l'image
    double opacite = 1;
    bool hdr = false;
    int fondu = 0, total = 0; // images
    std::mutex verrou;
    std::vector<std::shared_ptr<const Taille>> tailles; // une par taille d'image demandée (une seule en général)

    bool charger(Mlt::Profile &profil, const std::string &fichier)
    {
        Mlt::Producer lecteur(profil, fichier.c_str());
        if (!lecteur.is_valid())
            return false;
        lecteur.seek(0); // un fichier image n'a que cette image-là
        std::unique_ptr<Mlt::Frame> image(lecteur.get_frame());
        if (!image || !image->is_valid() || image->get_int("test_image"))
            return false;
        sl = lecteur.get_int("meta.media.width");
        sh = lecteur.get_int("meta.media.height");
        if (sl < 1 || sh < 1)
            return false;
        image->set("consumer.rescale", "none"); // taille d'origine, sans bandes
        image->set("rescale_width", sl);
        image->set("rescale_height", sh);
        mlt_image_format format = mlt_image_rgba;
        const uint8_t *p = image->get_image(format, sl, sh);
        if (!p || format != mlt_image_rgba || sl < 1 || sh < 1 || image->get_int("test_image"))
            return false;
        source.assign(p, p + size_t(sl) * sh * 4);
        for (size_t i = 0; i < source.size(); i += 4)
            for (int c = 0; c < 3; ++c)
                source[i + c] = uint8_t((source[i + c] * source[i + 3] + 127) / 255);
        return true;
    }

    std::shared_ptr<const Taille> pour(int largeur, int hauteur)
    {
        const std::lock_guard<std::mutex> garde(verrou);
        for (const auto &t : tailles)
            if (t->largeur == largeur && t->hauteur == hauteur)
                return t;
        auto t = std::make_shared<Taille>();
        t->largeur = largeur;
        t->hauteur = hauteur;
        t->l = std::max(1, int(std::lround(l * largeur)));
        t->h = std::max(1, int(std::lround(h * hauteur)));
        t->pixels.resize(size_t(t->l) * t->h * 4);
        SwsContext *c = sws_getContext(sl, sh, AV_PIX_FMT_RGBA, t->l, t->h, AV_PIX_FMT_RGBA,
                                       SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT, nullptr, nullptr, nullptr);
        if (!c)
            return nullptr;
        const uint8_t *de[4] = {source.data()};
        const int pasDe[4] = {sl * 4};
        uint8_t *vers[4] = {t->pixels.data()};
        const int pasVers[4] = {t->l * 4};
        sws_scale(c, de, pasDe, 0, sh, vers, pasVers);
        sws_freeContext(c);
        tailles.push_back(t);
        return t;
    }

    double opaciteA(int position) const // apparition au début, disparition à la fin
    {
        if (fondu <= 0 || total <= 2 * fondu + 2)
            return opacite;
        const int bord = std::min(position, total - 1 - position);
        return opacite * std::clamp(double(bord) / fondu, 0.0, 1.0);
    }

    // exportation HDR : converti et posé comme un titre, seulement là où il est (le reste de l'image n'est pas touché)
    int imageHdr(mlt_frame trame, int position, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur)
    {
        *format = mlt_image_yuv420p10;
        const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
        if (erreur || !*image || *format != mlt_image_yuv420p10)
            return erreur ? erreur : 1;
        const double o = opaciteA(position);
        const auto t = o > 0 ? pour(*largeur, *hauteur) : nullptr;
        if (!t)
            return 0;
        const int x0 = int(std::lround(x * *largeur)), y0 = int(std::lround(y * *hauteur));
        const int g = std::max(0, x0) & ~1, haut = std::max(0, y0) & ~1; // cadre pair (4:2:0)
        const int d = std::min(*largeur & ~1, (x0 + t->l + 1) & ~1), bas = std::min(*hauteur & ~1, (y0 + t->h + 1) & ~1);
        if (d <= g || bas <= haut)
            return 0;
        std::vector<uint8_t> px(size_t(d - g) * (bas - haut) * 4, 0);
        for (int j = haut; j < bas; ++j)
            for (int i = g; i < d; ++i) {
                if (i < x0 || j < y0 || i >= x0 + t->l || j >= y0 + t->h)
                    continue;
                const uint8_t *s = t->pixels.data() + (size_t(j - y0) * t->l + i - x0) * 4;
                uint8_t *p = px.data() + (size_t(j - haut) * (d - g) + i - g) * 4;
                for (int c = 0; c < 3 && s[3]; ++c)
                    p[c] = uint8_t(std::min(255, (s[c] * 255 + s[3] / 2) / s[3])); // sans la transparence multipliée
                p[3] = uint8_t(std::lround(s[3] * o));
            }
        poserSurHdr(*image, *largeur, *hauteur, px.data(), d - g, bas - haut, g, haut);
        return 0;
    }

    static int image(mlt_frame trame, uint8_t **image, mlt_image_format *format, int *largeur, int *hauteur, int)
    {
        const int position = int(reinterpret_cast<intptr_t>(mlt_frame_pop_service(trame)));
        auto *self = static_cast<LogoPose *>(mlt_frame_pop_service(trame));
        if (self->hdr)
            return self->imageHdr(trame, position, image, format, largeur, hauteur);
        *format = mlt_image_rgba;
        const int erreur = mlt_frame_get_image(trame, image, format, largeur, hauteur, 1);
        if (erreur || !*image || *format != mlt_image_rgba)
            return erreur;
        const int o = int(std::lround(self->opaciteA(position) * 256));
        const auto t = o > 0 ? self->pour(*largeur, *hauteur) : nullptr;
        if (!t)
            return 0;
        const int x0 = int(std::lround(self->x * *largeur)), y0 = int(std::lround(self->y * *hauteur));
        for (int j = std::max(0, -y0); j < t->h && y0 + j < *hauteur; ++j) {
            for (int i = std::max(0, -x0); i < t->l && x0 + i < *largeur; ++i) {
                const uint8_t *s = t->pixels.data() + (size_t(j) * t->l + i) * 4;
                uint8_t *d = *image + (size_t(y0 + j) * *largeur + x0 + i) * 4;
                const int reste = 255 * 256 - s[3] * o;
                for (int c = 0; c < 3; ++c)
                    d[c] = uint8_t(std::min(255, (s[c] * o * 255 + d[c] * reste + 32640) / 65280));
                d[3] = uint8_t(std::min(255, (s[3] * o * 255 + d[3] * reste + 32640) / 65280));
            }
        }
        return 0;
    }

    static mlt_frame traiter(mlt_filter filtre, mlt_frame trame)
    {
        mlt_frame_push_service(trame, filtre->child);
        mlt_frame_push_service(trame, reinterpret_cast<void *>(intptr_t(mlt_filter_get_position(filtre, trame))));
        mlt_frame_push_get_image(trame, image);
        return trame;
    }
};

} // namespace

// Montage lu avec ses couleurs de calcul remplacées (vide : rien à changer, ou fichier pas lu). « siBt2020 » : seulement
// s'il est en BT.2020 (exportation normale d'un montage préparé par une ancienne version).
static std::string avecCouleurs(const wchar_t *fichier, const std::string &couleurs, bool siBt2020)
{
    std::ifstream f(std::filesystem::path(fichier), std::ios::binary);
    std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const size_t p = t.find("<profile"), fin = p == std::string::npos ? p : t.find('>', p);
    size_t c = fin == std::string::npos ? fin : t.find(" colorspace=\"", p);
    if (c == std::string::npos || c > fin)
        return {};
    c += 13;
    const size_t g = t.find('"', c);
    const std::string avant = t.substr(c, g - c);
    if (siBt2020 && avant != "2020")
        return {};
    return t.replace(c, g - c, couleurs);
}

// pixane-ia sépare la voix ; arrêté avec nous si l'exportation est annulée. « avance » : 0 à 100.
static bool separerParIa(const std::vector<std::wstring> &arguments, const std::function<void(int)> &avance)
{
    wchar_t ici[MAX_PATH * 4];
    GetModuleFileNameW(nullptr, ici, MAX_PATH * 4);
    std::wstring ligne = L"\"" + (std::filesystem::path(ici).parent_path() / L"pixane-ia.exe").wstring() + L"\"";
    for (const std::wstring &a : arguments)
        ligne += L" \"" + a + L"\"";
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE lit = nullptr, ecrit = nullptr;
    if (!CreatePipe(&lit, &ecrit, &sa, 0))
        return false;
    SetHandleInformation(lit, HANDLE_FLAG_INHERIT, 0);
    HANDLE travail = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limite{};
    limite.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(travail, JobObjectExtendedLimitInformation, &limite, sizeof limite);
    STARTUPINFOW s{};
    s.cb = sizeof s;
    s.dwFlags = STARTF_USESTDHANDLES;
    s.hStdOutput = ecrit;
    s.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION p{};
    const bool lance = CreateProcessW(nullptr, ligne.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                                      nullptr, nullptr, &s, &p);
    CloseHandle(ecrit);
    DWORD code = 1;
    if (lance) {
        AssignProcessToJobObject(travail, p.hProcess);
        ResumeThread(p.hThread);
        std::string texte;
        char bloc[256];
        DWORD n = 0;
        while (ReadFile(lit, bloc, sizeof bloc, &n, nullptr) && n > 0) {
            texte.append(bloc, n);
            for (size_t f; (f = texte.find('\n')) != std::string::npos; texte.erase(0, f + 1)) {
                if (texte.rfind("progression ", 0) == 0)
                    avance(std::atoi(texte.c_str() + 12));
                else if (texte.rfind("erreur", 0) == 0)
                    std::fprintf(stderr, "Separation : %s\n", texte.substr(0, f).c_str());
            }
        }
        WaitForSingleObject(p.hProcess, INFINITE);
        GetExitCodeProcess(p.hProcess, &code);
        CloseHandle(p.hThread);
        CloseHandle(p.hProcess);
    }
    CloseHandle(lit);
    CloseHandle(travail);
    return code == 0;
}

// Vidéo finie : piste 5.1 ajoutée, le reste recopié.
static int ajouter51(const std::string &video, const std::wstring &cible, const std::string &methode, int argc, wchar_t **argv)
{
    ReglagesSurround r;
    r.debit = 640;
    std::string format, movflags;
    std::wstring modele;
    for (int i = 3; i < argc; ++i) {
        const std::string a = utf8(argv[i]);
        const size_t e = a.find('=');
        const std::string cle = a.substr(0, e), v = e == std::string::npos ? "" : a.substr(e + 1);
        if (cle == "surround_arriere")
            r.arriere = std::atof(v.c_str()) / 100;
        else if (cle == "surround_piste") {
            r.stereo = v != "seul";
            r.stereoDefaut = v == "20";
        } else if (cle == "surround_modele")
            modele = std::wstring(argv[i]).substr(16);
        else if (cle == "acodec")
            r.codec = v;
        else if (cle == "ab")
            r.debit = std::atoi(v.c_str());
        else if (cle == "f")
            format = v;
        else if (cle == "movflags")
            movflags = v;
    }
    const VideoFinie infos = lireVideoFinie(video);
    if (!infos.lisible || !infos.image) {
        std::printf("erreur video\n");
        return 2;
    }
    if (infos.canaux > 2 || infos.canaux == 0) {
        std::printf("erreur son\n");
        return infos.canaux > 2 ? 6 : 7;
    }
    const std::wstring base = cible + L".5.1-";
    const std::wstring mix = base + L"mix.part", ia = base + L"ia.part", voix = base + L"voix.part", musique = base + L"musique.part",
                       autres = base + L"autres.part", partiel = cible + L".image.part";
    const double duree = std::max(1.0, infos.duree);
    const bool avecIa = methode == "ia";
    const double finIa = avecIa ? 0.7 : 0, finMix = finIa + (1 - finIa) * 0.4; // parts de la barre de progression
    auto dire = [](double x) { std::printf("progression %d 1000\n", int(std::clamp(x, 0.0, 1.0) * 1000)); };
    std::string erreur;
    double crete = 0;
    bool ok = true;
    int code = 5;
    if (avecIa) {
        erreur = "separation de la voix";
        ok = sonPourIa(video, utf8(ia.c_str()), erreur)
             && separerParIa({L"separer", ia, modele, voix, musique, autres}, [&](int p) { dire(finIa * p / 100); });
    }
    ok = ok && creerSurround(video, avecIa ? utf8(voix.c_str()) : std::string(), avecIa ? utf8(autres.c_str()) : std::string(), r.arriere,
                             utf8(mix.c_str()), crete, erreur, [&](double s) { dire(finIa + (finMix - finIa) * std::min(1.0, s / duree)); });
    if (ok) {
        code = 3;
        ok = ajouterSurround(video, utf8(mix.c_str()), crete, infos.debut, r, utf8(partiel.c_str()), format, movflags, erreur,
                             [&](double x) { dire(finMix + (1 - finMix) * x); });
    }
    std::error_code ec;
    if (ok && !MoveFileExW(partiel.c_str(), cible.c_str(), 0)) { // jamais par-dessus un fichier existant
        ok = false;
        erreur = "un fichier porte deja ce nom";
    }
    for (const std::wstring &x : {mix, ia, voix, musique, autres, partiel})
        std::filesystem::remove(std::filesystem::path(x), ec);
    if (!ok)
        std::fprintf(stderr, "5.1 : %s\n", erreur.c_str());
    std::printf(ok ? "progression 1000 1000\nfini\n" : "erreur 5.1\n");
    return ok ? 0 : code;
}

static int principal(int argc, wchar_t **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) {
        std::fprintf(stderr, "Usage : pixane-export <montage.mlt> <sortie> [propriete=valeur ...]\n");
        return 1;
    }
    const std::string montage = utf8(argv[1]);
    const std::string sortie = utf8(argv[2]);
    if (const std::string a = argc > 3 ? utf8(argv[3]) : std::string(); a.rfind("copie_transparente=", 0) == 0) {
        std::string erreur;
        const bool ok = copierTransparente(montage, sortie, std::clamp(std::atoi(a.c_str() + 19), 16, 4320), erreur);
        std::printf("%s\n", ok ? "fini" : ("erreur " + erreur).c_str());
        return ok ? 0 : 3;
    }
    if (const std::string a = argc > 3 ? utf8(argv[3]) : std::string(); a.rfind("ajouter_51=", 0) == 0)
        return ajouter51(montage, argv[2], a.substr(11), argc, argv);
    // son recopié : l'image est d'abord encodée seule, dans un fichier à côté
    std::string copier;
    MorceauSon morceau;
    int partieDebut = -1, partieFin = -1;
    double sonieVoulue = 0;
    std::string logo; // « fichier|x%/y%:l%xh% » : image posée sur toute la vidéo
    double nits = 0; // HDR : lumière la plus forte de l'écran de référence, 0 = inconnue
    bool dixBits = false; // vidéo normale gardée en 10 bits
    std::string hdr; // « pq » (HDR10) ou « hlg » : calcul et vidéo en 10 bits, BT.2020
    std::string surround, surroundModele, surroundPiste = "51"; // 5.1 créé à partir de la stéréo
    ReglagesSurround reglages51;
    int passes = 1;         // 2 : première passe d'analyse (VP9, AV1), puis l'encodage
    int logoOpacite = 100;  // %
    double logoFondu = 0;   // secondes, au début et à la fin
    for (int i = 3; i < argc; ++i) {
        const std::string arg = utf8(argv[i]);
        if (arg.rfind("copier_son=", 0) == 0)
            copier = arg.substr(11);
        else if (arg.rfind("copier_entree=", 0) == 0)
            morceau.entree = std::atof(arg.c_str() + 14);
        else if (arg.rfind("copier_duree=", 0) == 0)
            morceau.duree = std::atof(arg.c_str() + 13);
        else if (arg.rfind("copier_debut=", 0) == 0)
            morceau.debut = std::atof(arg.c_str() + 13);
        else if (arg.rfind("morceau_debut=", 0) == 0)
            partieDebut = std::atoi(arg.c_str() + 14);
        else if (arg.rfind("morceau_fin=", 0) == 0)
            partieFin = std::atoi(arg.c_str() + 12);
        else if (arg.rfind("sonie=", 0) == 0)
            sonieVoulue = std::atof(arg.c_str() + 6);
        else if (arg.rfind("logo=", 0) == 0)
            logo = arg.substr(5);
        else if (arg.rfind("logo_opacite=", 0) == 0)
            logoOpacite = std::clamp(std::atoi(arg.c_str() + 13), 0, 100);
        else if (arg.rfind("logo_fondu=", 0) == 0)
            logoFondu = std::clamp(std::atof(arg.c_str() + 11), 0.0, 10.0);
        else if (arg.rfind("surround=", 0) == 0)
            surround = arg.substr(9);
        else if (arg.rfind("surround_modele=", 0) == 0)
            surroundModele = arg.substr(16);
        else if (arg.rfind("surround_piste=", 0) == 0)
            surroundPiste = arg.substr(15);
        else if (arg.rfind("surround_arriere=", 0) == 0)
            reglages51.arriere = std::atof(arg.c_str() + 17) / 100;
        else if (arg.rfind("acodec=", 0) == 0)
            reglages51.codec = arg.substr(7);
        else if (arg.rfind("ab=", 0) == 0)
            reglages51.debit = std::atoi(arg.c_str() + 3);
        else if (arg.rfind("passes=", 0) == 0)
            passes = std::clamp(std::atoi(arg.c_str() + 7), 1, 2);
        else if (arg == "mlt_image_format=yuv420p10" || arg == "mlt_image_format=yuv444p10")
            dixBits = true;
        else if (arg.rfind("hdr=", 0) == 0)
            hdr = arg.substr(4);
        else if (arg.rfind("pixane.mastering=", 0) == 0) // écran de référence : sa lumière la plus forte est écrite en dernier
            nits = std::atof(arg.c_str() + arg.rfind(',') + 1) / 10000;
    }
    const std::wstring cible = std::wstring(argv[2]) + (copier.empty() && surround.empty() ? L"" : L".image.part");
    const std::string cibleUtf8 = utf8(cible.c_str());
    // fichiers de passage du 5.1, à côté du fichier produit et effacés à la fin (aussi par la file si on annule)
    const std::wstring base51 = std::wstring(argv[2]) + L".5.1-";
    const std::wstring son51 = base51 + L"son.part", mix51 = base51 + L"mix.part", ia51 = base51 + L"ia.part",
                       voix51 = base51 + L"voix.part", musique51 = base51 + L"musique.part", autres51 = base51 + L"autres.part";
    double crete51 = 0;

    // MLT cherche ses modules dans « lib\mlt » et ses données dans « share\mlt » à côté du programme
    _putenv_s("MLT_AVFORMAT_PRODUCER_CACHE", "200"); // comme dans le logiciel (voir moteur.cpp)
    Mlt::Repository *depot = Mlt::Factory::init(nullptr);
    if (std::getenv("PIXANE_EXPORT_DEBUG")) // essais : ce que fait MLT (tailles, conversions)
        mlt_log_set_level(MLT_LOG_DEBUG);
    if (!depot) {
        std::printf("erreur moteur\n");
        return 2;
    }
    if (!std::getenv("PIXANE_EXPORT_DEBUG")) // sinon les messages de MLT sortent tels quels
        journalMlt();
    enregistrerFiltresPixane(depot); // fondus et volume de Pixane Video

    int code = 0;
    {
        LogoPose logoPose;   // avant le montage : encore là quand ses dernières images sont rendues
        Mlt::Profile profil; // pris dans le fichier du montage (taille, cadence, proportions)
        if (!hdr.empty())
            activerHdr(true, hdr == "hlg", nits);
        else
            activerDixBits(dixBits);
        // couleurs du calcul réglées avant d'ouvrir le montage : un ralenti, par exemple, garde celles de l'ouverture
        std::string texte = avecCouleurs(argv[1], hdr.empty() ? "709" : "2020", hdr.empty());
        if (!hdr.empty()) { // transitions calculées en lumières HDR : la nôtre à la place de celles de MLT
            for (const char *service : {">luma<", ">affine<"})
                for (size_t p = 0; (p = texte.find(std::string("\"mlt_service\"") + service, p)) != std::string::npos;)
                    texte.replace(p + 13, std::strlen(service) - 1, ">pixane_passage");
        }
        Mlt::Producer complet(profil, texte.empty() ? "xml" : "xml-string", texte.empty() ? montage.c_str() : texte.c_str());
        if (!complet.is_valid() || complet.get_playtime() <= 0) {
            std::printf("erreur montage\n");
            Mlt::Factory::close();
            return 2;
        }
        // un morceau seulement : une « coupe » du montage (ses images sont numérotées depuis 0)
        std::unique_ptr<Mlt::Producer> coupe;
        if (partieDebut >= 0 && partieFin >= partieDebut)
            coupe.reset(complet.cut(partieDebut, std::min(partieFin, complet.get_playtime() - 1)));
        Mlt::Producer &montageMlt = coupe ? *coupe : complet;
        const int total = montageMlt.get_playtime();

        Mlt::Consumer encodeur(profil, "avformat", cibleUtf8.c_str());
        if (!encodeur.is_valid()) {
            std::printf("erreur encodeur\n");
            Mlt::Factory::close();
            return 3;
        }
        auto configurer = [&](Mlt::Consumer &e) {
            // calculer chaque image, ne jamais en sauter ; plusieurs images en même temps (négatif = fils sans saut)
            const unsigned coeurs = std::max(1u, std::thread::hardware_concurrency());
            int fils = int(std::clamp(coeurs / 2, 1u, 8u));
            if (const char *v = std::getenv("PIXANE_EXPORT_FILS"))
                fils = std::clamp(std::atoi(v), 1, 32);
            e.set("real_time", -fils);
            e.set("terminate_on_pause", 1);    // s'arrêter à la fin du montage
            e.set("rescale", "bicubic");
            e.set("channels", 2);
            e.set("frequency", 48000);
            e.set("pix_fmt", "yuv420p");
            if (!hdr.empty()) {
                e.set("pix_fmt", "yuv420p10le");
                e.set("mlt_image_format", "yuv420p10"); // sans lui : 8 bits avec p010le
                e.set("colorspace", 2020);
                e.set("color_primaries", "bt2020");
                e.set("color_trc", hdr == "hlg" ? "arib-std-b67" : "smpte2084");
                e.set("color_range", "tv");
            }
            for (int i = 3; i < argc; ++i) {
                const std::string arg = utf8(argv[i]);
                const auto egal = arg.find('=');
                if (egal != std::string::npos && egal > 0 && arg.rfind("copier_", 0) != 0 && arg.rfind("morceau_", 0) != 0
                    && arg.rfind("sonie=", 0) != 0 && arg.rfind("passes=", 0) != 0 && arg.rfind("hdr=", 0) != 0 && arg.rfind("surround", 0) != 0)
                    e.set(arg.substr(0, egal).c_str(), arg.substr(egal + 1).c_str());
            }
            if (!surround.empty()) { // calculé en stéréo, le 5.1 vient ensuite
                e.set("channels", 2);
                e.set("frequency", 48000);
            }
        };
        configurer(encodeur);
        if (encodeur.get_int("vn"))
            passes = 1;

        // son seul (vn=1) : sans video_off, MLT calcule quand même chaque image (aussi lent que la lecture)
        if (encodeur.get_int("vn"))
            encodeur.set("video_off", 1);

        // volume final : mesure du mélange complet, puis un gain sur tout le montage
        const bool mesure = sonieVoulue < 0 && !encodeur.get_int("an") && copier.empty();
        g_phases = 1 + (mesure ? 1 : 0) + (passes > 1 ? 1 : 0) + (surround.empty() ? 0 : 1) + (surround == "ia" ? 1 : 0);
        std::vector<std::unique_ptr<Mlt::Filter>> gains;
        if (mesure) {
            const int canaux = std::clamp(encodeur.get_int("channels"), 1, 8);
            const int frequence = encodeur.get_int("frequency") > 0 ? encodeur.get_int("frequency") : 48000;
            const Sonie m = mesurerMontage(montageMlt, profil, total, canaux, frequence);
            if (m.ok) {
                double g = sonieVoulue - m.lufs;
                g = std::clamp(std::min(g, -1.0 - m.crete), -40.0, 30.0); // la crête reste sous -1 dB
                std::fprintf(stderr, "Volume final : %.1f LUFS mesure, crete %.1f dB, gain %+.1f dB\n", m.lufs, m.crete, g);
                // pixane_volume va jusqu'à x4 (+12 dB) : plusieurs à la suite au-delà
                double reste = std::pow(10.0, g / 20);
                do {
                    const double k = std::min(reste, 4.0);
                    auto f = std::make_unique<Mlt::Filter>(profil, "pixane_volume");
                    if (!f->is_valid())
                        break;
                    f->set("gain", k);
                    montageMlt.attach(*f);
                    gains.push_back(std::move(f));
                    reste /= k;
                } while (reste > 1.0001);
            }
        }
        if (mesure)
            ++g_phase;
        // 5.1 : le mélange stéréo d'abord (sans image, rapide), puis le 5.1 ; l'image sera encodée seule
        if (!surround.empty()) {
            bool ok = false;
            {
                Mlt::Consumer s(profil, "avformat", utf8(son51.c_str()).c_str());
                if (s.is_valid()) {
                    s.set("real_time", -1);
                    s.set("terminate_on_pause", 1);
                    s.set("f", "wav");
                    s.set("acodec", "pcm_f32le");
                    s.set("channels", 2);
                    s.set("frequency", 48000);
                    s.set("vn", 1);
                    s.set("video_off", 1);
                    s.connect(montageMlt);
                    montageMlt.set_speed(1);
                    montageMlt.seek(0);
                    if (s.start() == 0) {
                        while (!s.is_stopped()) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                            avancer(montageMlt.position(), total);
                        }
                        s.stop();
                        ok = montageMlt.position() >= total - 2;
                    }
                    s.disconnect_all_producers();
                }
            }
            ++g_phase;
            std::string erreur = "mélange illisible";
            const std::string son = utf8(son51.c_str()), voix = utf8(voix51.c_str()), autres = utf8(autres51.c_str());
            if (ok && surround == "ia") {
                std::wstring modele(surroundModele.size() + 1, L'\0');
                modele.resize(size_t(MultiByteToWideChar(CP_UTF8, 0, surroundModele.c_str(), int(surroundModele.size()),
                                                         modele.data(), int(modele.size()))));
                erreur = "séparation de la voix";
                ok = sonPourIa(son, utf8(ia51.c_str()), erreur)
                     && separerParIa({L"separer", ia51, modele, voix51, musique51, autres51},
                                     [&](int p) { avancer(int(static_cast<long long>(total) * p / 100), total); });
                ++g_phase;
            }
            ok = ok && creerSurround(son, surround == "ia" ? voix : std::string(), surround == "ia" ? autres : std::string(),
                                     reglages51.arriere, utf8(mix51.c_str()), crete51, erreur);
            if (!ok) {
                std::fprintf(stderr, "5.1 : %s\n", erreur.c_str());
                std::printf("erreur 5.1\n");
                std::error_code ec;
                for (const std::wstring &x : {son51, mix51, ia51, voix51, musique51, autres51})
                    std::filesystem::remove(std::filesystem::path(x), ec);
                return 5;
            }
            encodeur.set("an", 1);
        }
        std::unique_ptr<Mlt::Filter> filigrane;
        if (const size_t barre = logo.rfind('|'); barre != std::string::npos) {
            double x = 0, y = 0, l = 0, h = 0; // « x%/y%:l%xh% »
            if (std::sscanf(logo.c_str() + barre + 1, "%lf%%/%lf%%:%lf%%x%lf%%", &x, &y, &l, &h) != 4
                || !logoPose.charger(profil, logo.substr(0, barre))) {
                std::fprintf(stderr, "Le logo n'a pas pu etre lu.\n");
                std::printf("erreur logo\n");
                return 3; // mieux qu'une vidéo entière sans son logo
            }
            logoPose.x = x / 100;
            logoPose.y = y / 100;
            logoPose.l = l / 100;
            logoPose.h = h / 100;
            logoPose.opacite = logoOpacite / 100.0;
            logoPose.fondu = int(std::lround(logoFondu * profil.fps()));
            logoPose.total = total;
            logoPose.hdr = !hdr.empty();
            mlt_filter f = mlt_filter_new();
            f->child = &logoPose;
            f->process = LogoPose::traiter;
            filigrane = std::make_unique<Mlt::Filter>(f);
            mlt_filter_close(f); // Mlt::Filter garde sa propre référence
            montageMlt.attach(*filigrane);
        }
        // 2 passes : une première lecture du montage note la difficulté de chaque image (journal de l'encodeur), puis
        // l'encodage répartit le débit (chrypox, 21/12/2026 : fichiers plus petits à qualité égale). Sans son.
        if (passes > 1) {
            const std::string journal = cibleUtf8 + ".passe";
            const std::string brouillon = cibleUtf8 + ".passe1";
            bool ok = false;
            {
                Mlt::Consumer premiere(profil, "avformat", brouillon.c_str());
                if (premiere.is_valid()) {
                    configurer(premiere);
                    premiere.set("an", 1);
                    premiere.set("pass", 1);
                    premiere.set("passlogfile", journal.c_str());
                    premiere.connect(montageMlt);
                    montageMlt.set_speed(1);
                    montageMlt.seek(0);
                    if (premiere.start() == 0) {
                        int derniere = -1;
                        while (!premiere.is_stopped()) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(200));
                            const int position = montageMlt.position();
                            if (position != derniere) {
                                avancer(position, total);
                                derniere = position;
                            }
                        }
                        premiere.stop();
                        ok = montageMlt.position() >= total - 2;
                    }
                    premiere.disconnect_all_producers();
                }
            }
            std::error_code ec;
            std::filesystem::remove(std::filesystem::u8path(brouillon), ec);
            ok = ok && std::filesystem::file_size(std::filesystem::u8path(journal), ec) > 0 && !ec;
            if (ok) {
                encodeur.set("pass", 2);
                encodeur.set("passlogfile", journal.c_str()); // effacé par MLT à la fin
            } else {
                std::fprintf(stderr, "Premiere passe ratee : encodage en une passe.\n");
                std::filesystem::remove(std::filesystem::u8path(journal), ec);
            }
            ++g_phase;
        }
        encodeur.connect(montageMlt);
        montageMlt.set_speed(1);
        montageMlt.seek(0);
        if (encodeur.start() != 0) {
            std::printf("erreur encodeur\n");
            code = 3;
        } else {
            int derniere = -1;
            while (!encodeur.is_stopped()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                const int position = montageMlt.position();
                if (position != derniere) {
                    avancer(position, total);
                    derniere = position;
                }
            }
            encodeur.stop();
            // l'encodeur s'arrête aussi s'il n'a pas pu ouvrir le codec : vérifier qu'il est allé au bout
            std::error_code ec;
            std::wstring chemin = cible;
            const auto modele = chemin.find(L"%05d"); // suite d'images : la première doit exister
            if (modele != std::wstring::npos)
                chemin.replace(modele, 4, L"00001");
            const auto taille = std::filesystem::file_size(std::filesystem::path(chemin), ec);
            if (ec || taille == 0 || montageMlt.position() < total - 2)
                code = 3;
            else
                std::printf("progression %d %d\n", total, total);
            if (encodeur.get_int("pixane.image_refusee")) // taille trop grande pour le codec ou la carte graphique
                code = 4;
            // l'encodeur de MLT continue sans le son s'il n'a pas pu l'ouvrir : ce n'est pas un export réussi
            if (code == 0 && copier.empty() && !encodeur.get_int("an") && modele == std::wstring::npos) {
                encodeur.disconnect_all_producers();
                if (!aDuSon(sortie)) {
                    std::fprintf(stderr, "Le son n'a pas pu etre encode avec ces reglages.\n");
                    code = 3;
                }
            }
        }
    }
    if (!copier.empty()) {
        std::error_code ec;
        if (code == 0) {
            std::string format, movflags, erreur;
            for (int i = 3; i < argc; ++i) {
                const std::string arg = utf8(argv[i]);
                if (arg.rfind("f=", 0) == 0)
                    format = arg.substr(2);
                else if (arg.rfind("movflags=", 0) == 0)
                    movflags = arg.substr(9);
            }
            if (!copierSon(cibleUtf8, copier, morceau, sortie, format, movflags, erreur)) {
                std::fprintf(stderr, "Copie du son : %s\n", erreur.c_str());
                code = 3;
            }
        }
        std::filesystem::remove(std::filesystem::path(cible), ec);
    }
    if (!surround.empty()) {
        std::error_code ec;
        if (code == 0) {
            std::string format, movflags, erreur;
            for (int i = 3; i < argc; ++i) {
                const std::string arg = utf8(argv[i]);
                if (arg.rfind("f=", 0) == 0)
                    format = arg.substr(2);
                else if (arg.rfind("movflags=", 0) == 0)
                    movflags = arg.substr(9);
            }
            reglages51.stereo = surroundPiste != "seul";
            reglages51.stereoDefaut = surroundPiste == "20";
            if (format == "webm")
                reglages51.codecStereo = "libopus";
            if (!assemblerSurround(cibleUtf8, utf8(mix51.c_str()), crete51, utf8(son51.c_str()), reglages51, sortie, format,
                                   movflags, erreur)) {
                std::fprintf(stderr, "5.1 : %s\n", erreur.c_str());
                code = 3;
            }
        }
        for (const std::wstring &x : {cible, son51, mix51, ia51, voix51, musique51, autres51})
            std::filesystem::remove(std::filesystem::path(x), ec);
    }
    std::printf(code == 0 ? "fini\n" : "erreur encodage\n");
    Mlt::Factory::close();
    return code;
}

// journal de bord : commande, durée et résultat (plantage : pile d'appels)
int wmain(int argc, wchar_t **argv)
{
    if (!std::getenv("PIXANE_SANS_JOURNAL")) // essai d'un encodeur au démarrage de Pixane Video : pas de journal
        jb::demarrer(L"pixane-export", PIXANE_VERSION, jb::Partie::Exportation);
    // chaque argument filtré à part : un chemin devient <chemin> sans emporter les options qui suivent
    std::string u;
    for (int i = 1; i < argc && u.size() < 3000; ++i) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, nullptr, 0, nullptr, nullptr);
        std::string a(size_t(n > 0 ? n : 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, a.data(), n, nullptr, nullptr);
        a.resize(std::strlen(a.c_str()));
        if (a.rfind("meta.attr.", 0) == 0) // artiste, titre, année : pas dans le journal
            continue;
        u += (i > 1 ? " " : "") + jb::filtrer(a);
    }
    JB_INFO("commande : %s", u.c_str());
    int code = 0;
    {
        jb::Chrono chrono("travail", 0);
        code = principal(argc, argv);
    }
    if (code != 0)
        JB_ERREUR("fin avec le code %d", code);
    jb::arreter();
    return code;
}
