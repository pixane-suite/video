// pixane-ia.exe : fonctions d'intelligence artificielle de Pixane Video, lancées dans un processus séparé (si le
// calcul plante ou manque de mémoire, le logiciel ne plante pas).
//
// Sous-titres automatiques : reconnaissance de la parole par whisper.cpp (licence MIT) et un modèle Whisper
// (licence MIT), calculée par la carte graphique (Vulkan) ou, à défaut, par le processeur.
//
// Usage :
//   pixane-ia transcrire <son.wav> <modèle.bin> <langue|auto> <sortie.json> [traduire] [lettres=N]
//     son.wav : PCM 16 bits (le logiciel le prépare en 16 000 Hz mono) ; langue : code ISO (fr, en, de…) ou auto ;
//     traduire : le texte est donné en anglais (pas avec le modèle « turbo », qui ne sait pas traduire) ; lettres : longueur maximale d'une ligne de sous-titre.
//   pixane-ia detourer <vidéo> <modèle.onnx> <sortie.masque> [processeur] : masque de la personne (ia_detourage.cpp)
//   pixane-ia separer <son.wav> <modèle.onnx> <voix.wav> <musique.wav> : voix / musique (ia_separation.cpp)
//   pixane-ia reperer <vidéo> <seconde> <det.onnx> <image.jpg> : textes trouvés sur une image (ia_texte.cpp)
//   pixane-ia texte <vidéo> <det.onnx> <lama.onnx> <sortie.texte> <t0> <t1> <mode> <zones> : enlever un texte
//   pixane-ia suivre <vidéo> <modèles> <sortie.masques> <t0> <t1> <seconde> <zones> : suivre un élément
//   pixane-ia materiel   : liste des moyens de calcul trouvés (carte graphique, processeur)
// Sortie standard : « materiel <nom> », « langue <code> », « progression <0-100> », puis « fini » ou « erreur … ».
// Code de retour : 0 = fini, 1 = mauvais appel, 2 = son illisible, 3 = modèle illisible, 4 = calcul impossible.

#include "ia_detourage.h"
#include "ia_separation.h"
#include "ia_texte.h"

#include <ggml-backend.h>
#include <whisper.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

std::string utf8(const wchar_t *texte)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, texte, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, texte, -1, s.data(), n, nullptr, nullptr);
    return s;
}

// Lit un fichier WAV PCM 16 bits et le rend en 16 000 Hz mono, valeurs de -1 à 1.
bool lireWav(const std::filesystem::path &chemin, std::vector<float> &son)
{
    std::ifstream f(chemin, std::ios::binary);
    if (!f)
        return false;
    char entete[12];
    if (!f.read(entete, 12) || std::memcmp(entete, "RIFF", 4) != 0 || std::memcmp(entete + 8, "WAVE", 4) != 0)
        return false;
    int canaux = 0, frequence = 0, bits = 0;
    std::vector<int16_t> donnees;
    while (f) {
        char id[4];
        uint32_t taille = 0;
        if (!f.read(id, 4) || !f.read(reinterpret_cast<char *>(&taille), 4))
            break;
        if (std::memcmp(id, "fmt ", 4) == 0) {
            std::vector<char> fmt(taille);
            f.read(fmt.data(), taille);
            if (taille < 16)
                return false;
            uint16_t format, c, b;
            uint32_t fr;
            std::memcpy(&format, fmt.data(), 2);
            std::memcpy(&c, fmt.data() + 2, 2);
            std::memcpy(&fr, fmt.data() + 4, 4);
            std::memcpy(&b, fmt.data() + 14, 2);
            if (format != 1 && format != 0xFFFE)
                return false;
            canaux = c;
            frequence = int(fr);
            bits = b;
        } else if (std::memcmp(id, "data", 4) == 0) {
            if (bits != 16 || canaux <= 0)
                return false;
            // taille parfois inconnue (0xFFFFFFFF) quand le fichier est écrit en flux : lire jusqu'au bout
            std::vector<char> octets;
            if (taille == 0xFFFFFFFFu || taille == 0) {
                octets.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
            } else {
                octets.resize(taille);
                f.read(octets.data(), taille);
                octets.resize(size_t(f.gcount()));
            }
            donnees.resize(octets.size() / 2);
            std::memcpy(donnees.data(), octets.data(), donnees.size() * 2);
            break;
        } else {
            f.seekg(taille + (taille & 1), std::ios::cur);
        }
    }
    if (donnees.empty() || frequence <= 0)
        return false;
    const size_t n = donnees.size() / size_t(canaux);
    std::vector<float> mono(n);
    for (size_t i = 0; i < n; ++i) {
        float s = 0;
        for (int c = 0; c < canaux; ++c)
            s += donnees[i * canaux + c];
        mono[i] = s / (32768.0f * canaux);
    }
    if (frequence == WHISPER_SAMPLE_RATE) {
        son = std::move(mono);
        return true;
    }
    // rééchantillonnage linéaire (le logiciel envoie déjà du 16 kHz ; ceci sert aux autres fichiers)
    const double rapport = double(frequence) / WHISPER_SAMPLE_RATE;
    son.resize(size_t(n / rapport));
    for (size_t i = 0; i < son.size(); ++i) {
        const double p = i * rapport;
        const size_t a = size_t(p);
        const size_t b = std::min(a + 1, n - 1);
        son[i] = float(mono[a] + (mono[b] - mono[a]) * (p - a));
    }
    return true;
}

std::string json(const std::string &texte)
{
    std::string s = "\"";
    for (unsigned char ch : texte) {
        switch (ch) {
        case '"': s += "\\\""; break;
        case '\\': s += "\\\\"; break;
        case '\n': s += "\\n"; break;
        case '\r': break;
        case '\t': s += ' '; break;
        default:
            if (ch < 0x20) {
                char tmp[8];
                std::snprintf(tmp, sizeof tmp, "\\u%04x", ch);
                s += tmp;
            } else {
                s += char(ch);
            }
        }
    }
    return s + "\"";
}

std::string nettoyer(const char *texte)
{
    std::string s = texte ? texte : "";
    const auto debut = s.find_first_not_of(" \t\r\n");
    const auto fin = s.find_last_not_of(" \t\r\n");
    return debut == std::string::npos ? std::string() : s.substr(debut, fin - debut + 1);
}

void chargerMoteurs()
{
    // les moteurs de calcul (ggml-vulkan.dll, ggml-cpu-*.dll) sont à côté du programme
    wchar_t chemin[MAX_PATH];
    GetModuleFileNameW(nullptr, chemin, MAX_PATH);
    const std::string dossier = utf8(std::filesystem::path(chemin).parent_path().wstring().c_str());
    ggml_backend_load_all_from_path(dossier.c_str());
}

void listerMateriel()
{
    for (size_t i = 0; i < ggml_backend_dev_count(); ++i) {
        ggml_backend_dev_t d = ggml_backend_dev_get(i);
        const char *genre = ggml_backend_dev_type(d) == GGML_BACKEND_DEVICE_TYPE_CPU ? "processeur" : "carte";
        std::printf("materiel %s %s\n", genre, ggml_backend_dev_description(d));
    }
}

void taire(ggml_log_level, const char *, void *) {}

// Whisper donne des temps peu précis (souvent à la seconde) : le début et la fin de chaque sous-titre sont resserrés
// sur la voix, mesurée par tranches de 10 ms (niveau au-dessus d'un seuil tiré de la crête du passage).
void resserrer(const std::vector<float> &son, long long &debutMs, long long &finMs)
{
    const size_t tranche = WHISPER_SAMPLE_RATE / 100;
    const size_t a = std::min(son.size(), size_t(std::max(0LL, debutMs)) * WHISPER_SAMPLE_RATE / 1000);
    const size_t b = std::min(son.size(), size_t(std::max(0LL, finMs)) * WHISPER_SAMPLE_RATE / 1000);
    if (b <= a + tranche)
        return;
    std::vector<float> niveaux;
    float crete = 0;
    for (size_t i = a; i + tranche <= b; i += tranche) {
        double s = 0;
        for (size_t j = i; j < i + tranche; ++j)
            s += double(son[j]) * son[j];
        niveaux.push_back(float(std::sqrt(s / tranche)));
        crete = std::max(crete, niveaux.back());
    }
    const float seuil = std::max(0.004f, crete * 0.08f);
    size_t premier = 0, dernier = niveaux.size();
    while (premier < niveaux.size() && niveaux[premier] < seuil)
        ++premier;
    while (dernier > premier && niveaux[dernier - 1] < seuil)
        --dernier;
    if (premier >= dernier)
        return;
    const long long nouveauDebut = debutMs + std::max(0LL, (long long)premier * 10 - 100);
    const long long nouvelleFin = std::min(finMs, debutMs + (long long)dernier * 10 + 250);
    if (nouvelleFin - nouveauDebut >= 300) {
        debutMs = nouveauDebut;
        finMs = nouvelleFin;
    }
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string commande = argc > 1 ? utf8(argv[1]) : std::string();
    if (commande == "detourer")
        return detourer(argc, argv);
    if (commande == "separer")
        return separer(argc, argv);
    if (commande == "reperer")
        return reperer(argc, argv);
    if (commande == "suivre")
        return suivreElement(argc, argv);
    if (commande == "texte")
        return enleverTexte(argc, argv);
    whisper_log_set(taire, nullptr);
    chargerMoteurs();

    if (commande == "materiel") {
        listerMateriel();
        std::printf("fini\n");
        return 0;
    }
    if (commande != "transcrire" || argc < 6) {
        std::fprintf(stderr, "Usage : pixane-ia transcrire <son.wav> <modele.bin> <langue|auto> <sortie.json> "
                             "[traduire] [lettres=N]\n        pixane-ia materiel\n");
        return 1;
    }
    const std::filesystem::path son = argv[2];
    const std::filesystem::path modele = argv[3];
    std::string langue = utf8(argv[4]);
    const std::filesystem::path sortie = argv[5];
    bool traduire = false;
    int lettres = 42;
    for (int i = 6; i < argc; ++i) {
        const std::string a = utf8(argv[i]);
        if (a == "traduire")
            traduire = true;
        else if (a.rfind("lettres=", 0) == 0)
            lettres = std::clamp(std::atoi(a.c_str() + 8), 0, 200);
    }

    std::vector<float> echantillons;
    if (!lireWav(son, echantillons)) {
        std::printf("erreur son\n");
        return 2;
    }
    listerMateriel();

    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = true;
    cp.flash_attn = true;
    // lecture du modèle par nous (chemin en UTF-16 : dossiers avec accents)
    std::ifstream fm(modele, std::ios::binary);
    whisper_model_loader lecteur{};
    lecteur.context = &fm;
    lecteur.read = [](void *c, void *sortie, size_t n) -> size_t {
        auto &f = *static_cast<std::ifstream *>(c);
        f.read(static_cast<char *>(sortie), std::streamsize(n));
        return size_t(f.gcount());
    };
    lecteur.eof = [](void *c) -> bool { return static_cast<std::ifstream *>(c)->eof(); };
    lecteur.close = [](void *c) { static_cast<std::ifstream *>(c)->close(); };
    whisper_context *ctx = fm ? whisper_init_with_params(&lecteur, cp) : nullptr;
    if (!ctx) {
        std::printf("erreur modele\n");
        return 3;
    }

    whisper_full_params p = whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH);
    p.n_threads = int(std::clamp(std::thread::hardware_concurrency(), 1u, 8u));
    p.print_progress = false;
    p.print_realtime = false;
    p.print_special = false;
    p.print_timestamps = false;
    p.translate = traduire;
    p.language = langue.empty() ? "auto" : langue.c_str();
    p.detect_language = false;
    p.beam_search.beam_size = 5;
    p.token_timestamps = true; // temps de chaque mot : coupures plus justes
    if (lettres > 0) {
        // sous-titres courts, coupés entre deux mots
        p.max_len = lettres;
        p.split_on_word = true;
    }
    p.suppress_nst = true; // pas de « [Musique] », « (rires) »…
    int dernier = -1;
    p.progress_callback = [](whisper_context *, whisper_state *, int progression, void *u) {
        int &d = *static_cast<int *>(u);
        if (progression != d) {
            d = progression;
            std::printf("progression %d\n", progression);
        }
    };
    p.progress_callback_user_data = &dernier;

    if (whisper_full(ctx, p, echantillons.data(), int(echantillons.size())) != 0) {
        std::printf("erreur calcul\n");
        whisper_free(ctx);
        return 4;
    }
    const char *trouvee = whisper_lang_str(whisper_full_lang_id(ctx));
    std::printf("langue %s\n", trouvee ? trouvee : "?");

    std::string texte = "{\n  \"langue\": " + json(trouvee ? trouvee : "") + ",\n  \"traduit\": "
                        + (traduire ? "true" : "false") + ",\n  \"segments\": [";
    const int n = whisper_full_n_segments(ctx);
    bool premier = true;
    for (int i = 0; i < n; ++i) {
        const std::string t = nettoyer(whisper_full_get_segment_text(ctx, i));
        if (t.empty())
            continue;
        // temps en centièmes de seconde -> millisecondes
        long long debut = whisper_full_get_segment_t0(ctx, i) * 10;
        long long fin = whisper_full_get_segment_t1(ctx, i) * 10;
        resserrer(echantillons, debut, fin);
        // temps de chaque mot (karaoké) : un mot commence à chaque morceau qui débute par une espace ; la
        // ponctuation reste collée au mot d'avant
        std::string mots;
        {
            std::string mot;
            long long md = -1, mf = 0;
            auto finir = [&] {
                const std::string m = nettoyer(mot.c_str());
                if (!m.empty() && md >= 0)
                    mots += std::string(mots.empty() ? "" : ", ") + "[" + std::to_string(md) + ", "
                            + std::to_string(std::max(mf, md + 40)) + ", " + json(m) + "]";
                mot.clear();
                md = -1;
            };
            const int nt = whisper_full_n_tokens(ctx, i);
            for (int j = 0; j < nt; ++j) {
                const whisper_token_data d = whisper_full_get_token_data(ctx, i, j);
                if (d.id >= whisper_token_eot(ctx))
                    continue; // marques spéciales
                const char *x = whisper_full_get_token_text(ctx, i, j);
                const std::string s = x ? x : "";
                if (s.empty())
                    continue;
                if (s[0] == ' ' && !nettoyer(mot.c_str()).empty())
                    finir();
                if (md < 0 && !nettoyer(s.c_str()).empty())
                    md = d.t0 * 10;
                mot += s;
                mf = d.t1 * 10;
            }
            finir();
        }
        texte += std::string(premier ? "\n" : ",\n") + "    {\"debut\": " + std::to_string(debut)
                 + ", \"fin\": " + std::to_string(std::max(fin, debut + 100)) + ", \"texte\": " + json(t)
                 + ", \"mots\": [" + mots + "]}";
        premier = false;
    }
    texte += "\n  ]\n}\n";
    whisper_free(ctx);

    std::ofstream f(sortie, std::ios::binary);
    if (!f || !f.write(texte.data(), std::streamsize(texte.size()))) {
        std::printf("erreur ecriture\n");
        return 4;
    }
    std::printf("progression 100\nfini\n");
    return 0;
}
