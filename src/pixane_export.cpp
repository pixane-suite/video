// pixane-export.exe : calcule un montage (fichier MLT XML écrit par Pixane Video) vers un fichier vidéo.
// Lancé par la file d'exportation de Pixane Video dans un processus séparé : si l'export plante, le logiciel ne
// plante pas. N'utilise que la bibliothèque MLT (LGPL).
//
// Usage : pixane-export <montage.mlt> <fichier de sortie> [propriété=valeur ...]
//   les propriétés sont celles du « consumer » avformat de MLT (vcodec, acodec, vb, ab, f…).
// Sortie standard : « progression <image> <total> » plusieurs fois par seconde, puis « fini » ou « erreur ».
// Code de retour : 0 = fichier écrit, 1 = mauvais appel, 2 = montage illisible, 3 = encodage impossible.

#include "filtres_pixane.h"

#include <Mlt.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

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

} // namespace

int wmain(int argc, wchar_t **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) {
        std::fprintf(stderr, "Usage : pixane-export <montage.mlt> <sortie> [propriete=valeur ...]\n");
        return 1;
    }
    const std::string montage = utf8(argv[1]);
    const std::string sortie = utf8(argv[2]);

    // MLT cherche ses modules dans « lib\mlt » et ses données dans « share\mlt » à côté du programme
    _putenv_s("MLT_AVFORMAT_PRODUCER_CACHE", "200"); // comme dans le logiciel (voir moteur.cpp)
    Mlt::Repository *depot = Mlt::Factory::init(nullptr);
    if (!depot) {
        std::printf("erreur moteur\n");
        return 2;
    }
    enregistrerFiltresPixane(depot); // fondus et volume de Pixane Video

    int code = 0;
    {
        Mlt::Profile profil; // pris dans le fichier du montage (taille, cadence, proportions)
        Mlt::Producer montageMlt(profil, "xml", montage.c_str());
        if (!montageMlt.is_valid() || montageMlt.get_playtime() <= 0) {
            std::printf("erreur montage\n");
            Mlt::Factory::close();
            return 2;
        }
        const int total = montageMlt.get_playtime();

        Mlt::Consumer encodeur(profil, "avformat", sortie.c_str());
        if (!encodeur.is_valid()) {
            std::printf("erreur encodeur\n");
            Mlt::Factory::close();
            return 3;
        }
        encodeur.set("real_time", -1);           // calculer chaque image, ne jamais en sauter
        encodeur.set("terminate_on_pause", 1);    // s'arrêter à la fin du montage
        encodeur.set("rescale", "bicubic");
        encodeur.set("channels", 2);
        encodeur.set("frequency", 48000);
        encodeur.set("pix_fmt", "yuv420p");
        for (int i = 3; i < argc; ++i) {
            const std::string arg = utf8(argv[i]);
            const auto egal = arg.find('=');
            if (egal != std::string::npos && egal > 0)
                encodeur.set(arg.substr(0, egal).c_str(), arg.substr(egal + 1).c_str());
        }

        // son seul (vn=1) : sans video_off, MLT calcule quand même chaque image (aussi lent que la lecture)
        if (encodeur.get_int("vn"))
            encodeur.set("video_off", 1);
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
                    std::printf("progression %d %d\n", position, total);
                    derniere = position;
                }
            }
            encodeur.stop();
            // l'encodeur s'arrête aussi s'il n'a pas pu ouvrir le codec : vérifier qu'il est allé au bout
            std::error_code ec;
            std::wstring chemin = argv[2];
            const auto modele = chemin.find(L"%05d"); // suite d'images : la première doit exister
            if (modele != std::wstring::npos)
                chemin.replace(modele, 4, L"00001");
            const auto taille = std::filesystem::file_size(std::filesystem::path(chemin), ec);
            if (ec || taille == 0 || montageMlt.position() < total - 2)
                code = 3;
            else
                std::printf("progression %d %d\n", total, total);
        }
    }
    std::printf(code == 0 ? "fini\n" : "erreur encodage\n");
    Mlt::Factory::close();
    return code;
}
