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
//   pixane-ia controle <vidéo> <couche.texte> [<couches d'avant.texte>…] : traces restées (ia_controle.inc)
//   pixane-ia suivre <vidéo> <modèles> <sortie.masques> <t0> <t1> <seconde> <zones> : suivre un élément
//   pixane-ia materiel   : liste des moyens de calcul trouvés (carte graphique, processeur)
// Sortie standard : « materiel <nom> », « langue <code> », « progression <0-100> », puis « fini » ou « erreur … ».
// Code de retour : 0 = fini, 1 = mauvais appel, 2 = son illisible, 3 = modèle illisible, 4 = calcul impossible.

#include "journal_bord.h"
#include <windows.h>
#include "carte_ia.h"
#include "ia_texte.h"
#ifndef PIXANE_IA_LEGER // moteur livré avec Pixane Motion : seulement suivre et enlever (cible pixane_ia_motion)
#include "ia_cadrage.h"
#include "ia_ameliorer.h"
#include "ia_detourage.h"
#include "ia_separation.h"
#include "ia_traduction.h"

#include <ggml-backend.h>
#include <whisper.h>
#endif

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

#ifndef PIXANE_IA_LEGER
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

// --- découpage en sous-titres ---
// Les temps des mots viennent du calage DTW de Whisper (l'instant où chaque morceau de mot est prononcé) ; les silences
// entre deux mots sont mesurés dans le son. Un sous-titre s'arrête au silence, à la fin d'un passage de Whisper, ou
// quand la ligne est pleine.

struct Mot {
    std::string texte;
    long long repereDebut = 0, repereFin = 0; // instants DTW du premier et du dernier morceau (ms)
    long long debut = 0, fin = 0;             // temps affichés
    bool nouveauPassage = false;              // premier mot d'un passage de Whisper
};

size_t lettresDe(const std::string &utf)
{
    return size_t(std::count_if(utf.begin(), utf.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}

bool ponctuationSeule(const std::string &s)
{
    return s.find_first_not_of(" .,;:!?\"'()-") == std::string::npos;
}

std::vector<Mot> lireMots(whisper_context *ctx)
{
    std::vector<Mot> mots;
    const int n = whisper_full_n_segments(ctx);
    for (int i = 0; i < n; ++i) {
        bool passage = true;
        const long long s0 = whisper_full_get_segment_t0(ctx, i) * 10, s1 = whisper_full_get_segment_t1(ctx, i) * 10;
        Mot m;
        bool ouvert = false;
        auto finir = [&] {
            m.texte = nettoyer(m.texte.c_str());
            if (ouvert && !m.texte.empty()) {
                if (ponctuationSeule(m.texte) && !passage) // « ? », « ! » après une espace : avec le mot d'avant
                    m.repereDebut = m.repereFin = mots.back().repereFin;
                m.nouveauPassage = passage;
                passage = false;
                mots.push_back(m);
            }
            m = Mot();
            ouvert = false;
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
            if (s[0] == ' ')
                finir();
            // repère DTW, ou à défaut le temps ordinaire ; jamais loin du passage annoncé
            long long t = d.t_dtw >= 0 ? d.t_dtw * 10 : (d.t0 + d.t1) * 5;
            t = std::clamp(t, std::max(0LL, s0 - 1000), std::max(s0, s1) + 1000);
            if (!ouvert) {
                m.repereDebut = m.repereFin = t;
                ouvert = true;
            } else if (!ponctuationSeule(s)) {
                m.repereFin = std::max(m.repereFin, t);
                if (m.repereFin - m.repereDebut > 3000) // morceaux d'un même mot trop éloignés : repère faux
                    m.repereDebut = m.repereFin - 500;
            }
            m.texte += s;
        }
        finir();
    }
    // dans l'ordre
    for (size_t i = 1; i < mots.size(); ++i) {
        mots[i].repereDebut = std::max(mots[i].repereDebut, mots[i - 1].repereFin);
        mots[i].repereFin = std::max(mots[i].repereFin, mots[i].repereDebut);
    }
    return mots;
}

// Niveau du son par tranches de 10 ms.
std::vector<float> niveauxDe(const std::vector<float> &son)
{
    const size_t tranche = WHISPER_SAMPLE_RATE / 100;
    std::vector<float> v;
    v.reserve(son.size() / tranche);
    for (size_t i = 0; i + tranche <= son.size(); i += tranche) {
        double s = 0;
        for (size_t j = i; j < i + tranche; ++j)
            s += double(son[j]) * son[j];
        v.push_back(float(std::sqrt(s / tranche)));
    }
    return v;
}

// Le plus long silence entre deux instants (ms) ; le seuil suit la voix des alentours. Faux s'il n'y en a pas de 250 ms.
bool silence(const std::vector<float> &niveaux, long long a, long long b, long long &debut, long long &fin)
{
    const long long n = (long long)niveaux.size();
    const long long ia = std::clamp(a / 10, 0LL, n), ib = std::clamp(b / 10, 0LL, n);
    float crete = 0;
    for (long long i = std::max(0LL, ia - 400); i < std::min(n, ib + 400); ++i)
        crete = std::max(crete, niveaux[size_t(i)]);
    const float seuil = std::max(0.004f, crete * 0.08f);
    long long meilleur = 24, depuis = -1;
    bool trouve = false;
    for (long long i = ia; i <= ib; ++i) {
        if (i < ib && niveaux[size_t(i)] < seuil) {
            if (depuis < 0)
                depuis = i;
        } else if (depuis >= 0) {
            if (i - depuis > meilleur) {
                meilleur = i - depuis;
                debut = depuis * 10;
                fin = i * 10;
                trouve = true;
            }
            depuis = -1;
        }
    }
    return trouve;
}

void calerMots(std::vector<Mot> &mots, const std::vector<float> &niveaux)
{
    const long long duree = (long long)niveaux.size() * 10;
    for (size_t i = 0; i < mots.size(); ++i) {
        Mot &m = mots[i];
        long long sd = 0, sf = 0;
        if (i == 0) {
            m.debut = std::max(0LL, m.repereDebut - 150);
            if (silence(niveaux, 0, m.repereDebut, sd, sf) && m.repereDebut - sf < 800)
                m.debut = sf;
        }
        const bool dernier = i + 1 == mots.size();
        const long long suivant = dernier ? duree : mots[i + 1].repereDebut;
        if (silence(niveaux, m.repereFin, suivant, sd, sf)) {
            // la voix s'arrête au silence (sans courir après un bruit plus loin) et reprend à sa fin
            m.fin = std::min(sd, m.repereFin + 1500);
            if (!dernier)
                mots[i + 1].debut = std::max(sf, suivant - 800);
        } else {
            // pas de silence mesurable : les mots se suivent, ou de la musique les sépare
            const long long d = std::max(m.repereFin, suivant - 150);
            if (!dernier)
                mots[i + 1].debut = d;
            m.fin = dernier ? std::min(duree, m.repereFin + 1500) : std::min(d, m.repereFin + 1500);
        }
        m.fin = std::max(m.fin, m.debut + 40);
    }
}

struct Ligne {
    size_t premier, dernier; // mots
};

// Nombre de lignes pour les mots a à b dans cette largeur (et les lignes elles-mêmes).
int remplir(const std::vector<Mot> &mots, size_t a, size_t b, size_t largeur, std::vector<Ligne> *sortie = nullptr)
{
    int n = 1;
    size_t debut = a, longueur = 0;
    for (size_t i = a; i <= b; ++i) {
        const size_t l = lettresDe(mots[i].texte);
        if (i > debut && longueur + 1 + l > largeur && !ponctuationSeule(mots[i].texte)) {
            if (sortie)
                sortie->push_back({debut, i - 1});
            ++n;
            debut = i;
            longueur = l;
        } else {
            longueur += l + (i > debut ? 1 : 0);
        }
    }
    if (sortie)
        sortie->push_back({debut, b});
    return n;
}

// Coupe les mots en lignes : d'abord aux silences et aux passages, puis à la longueur voulue, en lignes équilibrées.
std::vector<Ligne> couperLignes(const std::vector<Mot> &mots, int lettres)
{
    const long long pause = lettres > 0 ? 700 : 2000; // « phrases entières » : seulement les longs silences
    std::vector<Ligne> lignes;
    for (size_t a = 0; a < mots.size();) {
        size_t b = a;
        while (b + 1 < mots.size() && !mots[b + 1].nouveauPassage
               && (mots[b + 1].debut - mots[b].fin < pause || ponctuationSeule(mots[b + 1].texte)))
            ++b;
        if (lettres <= 0) {
            lignes.push_back({a, b});
        } else {
            // la largeur la plus petite qui donne autant de lignes : pas de mot tout seul à la fin
            size_t largeur = size_t(lettres);
            const int n = remplir(mots, a, b, largeur);
            while (n > 1 && largeur > size_t(lettres) / 2 && remplir(mots, a, b, largeur - 1) == n)
                --largeur;
            remplir(mots, a, b, largeur, &lignes);
        }
        a = b + 1;
    }
    // inventions de Whisper dans la musique ou le silence : ponctuation seule, même ligne répétée plus vite qu'on ne
    // peut la dire (plus de 25 lettres par seconde)
    std::vector<Ligne> gardees;
    std::string avant;
    for (const Ligne &l : lignes) {
        std::string t;
        for (size_t i = l.premier; i <= l.dernier; ++i)
            t += mots[i].texte + ' ';
        const long long duree = std::max(1LL, mots[l.dernier].fin - mots[l.premier].debut);
        const bool trop = t == avant && (long long)lettresDe(t) * 1000 > 25 * duree;
        avant = t;
        if (!trop && !ponctuationSeule(t))
            gardees.push_back(l);
    }
    return gardees;
}

#endif // PIXANE_IA_LEGER

} // namespace

static int principal(int argc, wchar_t **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string commande = argc > 1 ? utf8(argv[1]) : std::string();
    if (commande == "reperer")
        return reperer(argc, argv);
    if (commande == "balayer")
        return balayerTextes(argc, argv);
    if (commande == "suivre")
        return suivreElement(argc, argv);
    if (commande == "texte")
        return enleverTexte(argc, argv);
    if (commande == "controle")
        return controlerTexte(argc, argv);
    if (commande == "grain")
        return animerGrain(argc, argv);
#ifdef PIXANE_IA_LEGER
    std::fprintf(stderr, "Usage : pixane-ia suivre | texte | reperer | controle\n");
    return 1;
}
#else
    if (commande == "cadrer")
        return cadrer(argc, argv);
    if (commande == "detourer")
        return detourer(argc, argv);
    if (commande == "separer")
        return separer(argc, argv);
    if (commande == "traduire")
        return traduire(argc, argv);
    if (commande == "ameliorer")
        return ameliorer(argc, argv);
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
    cp.use_gpu = !carteia::processeur();
    { // carte choisie dans les Préférences : sa place parmi les cartes de whisper.cpp (Vulkan)
        const std::string voulue = carteia::utf8(carteia::utilisee().nom);
        int n = 0;
        for (size_t i = 0; i < ggml_backend_dev_count(); ++i) {
            ggml_backend_dev_t d = ggml_backend_dev_get(i);
            const auto t = ggml_backend_dev_type(d);
            if (t != GGML_BACKEND_DEVICE_TYPE_GPU && t != GGML_BACKEND_DEVICE_TYPE_IGPU)
                continue;
            if (carteia::memeNom(ggml_backend_dev_description(d), voulue)) {
                cp.gpu_device = n;
                std::printf("materiel choisi %s\n", ggml_backend_dev_description(d));
                break;
            }
            ++n;
        }
    }
    cp.flash_attn = true;
    cp.dtw_token_timestamps = true; // calage des mots (demande whisper-pixane.patch avec flash_attn)
    cp.dtw_aheads_preset = WHISPER_AHEADS_LARGE_V3_TURBO;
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
    p.token_timestamps = true; // temps de chaque mot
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
    const std::vector<float> niveaux = niveauxDe(echantillons);
    std::vector<Mot> mots = lireMots(ctx);
    calerMots(mots, niveaux);
    const std::vector<Ligne> lignes = couperLignes(mots, lettres);
    bool premier = true;
    for (size_t k = 0; k < lignes.size(); ++k) {
        const Ligne &l = lignes[k];
        // un peu de marge autour de la voix, et le temps de lire, sans mordre sur le suivant
        const long long debut = std::max(0LL, mots[l.premier].debut - 60);
        const long long suivant = k + 1 < lignes.size() ? std::max(0LL, mots[lignes[k + 1].premier].debut - 60)
                                                        : (long long)niveaux.size() * 10;
        long long fin = std::max(mots[l.dernier].fin + 250, debut + 800);
        fin = std::max(std::min(fin, suivant), debut + 100);
        std::string phrase, liste;
        for (size_t i = l.premier; i <= l.dernier; ++i) {
            phrase += (phrase.empty() ? "" : " ") + mots[i].texte;
            liste += std::string(liste.empty() ? "" : ", ") + "[" + std::to_string(mots[i].debut) + ", "
                     + std::to_string(mots[i].fin) + ", " + json(mots[i].texte) + "]";
        }
        texte += std::string(premier ? "\n" : ",\n") + "    {\"debut\": " + std::to_string(debut) + ", \"fin\": "
                 + std::to_string(fin) + ", \"texte\": " + json(phrase) + ", \"mots\": [" + liste + "]}";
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
#endif // PIXANE_IA_LEGER

// journal de bord : commande, durée et résultat (plantage : pile d'appels)
int wmain(int argc, wchar_t **argv)
{
    jb::demarrer(L"pixane-ia", PIXANE_VERSION, jb::Partie::IA);
    // chaque argument filtré à part : un chemin devient <chemin> sans emporter les options qui suivent
    std::string u;
    for (int i = 1; i < argc && u.size() < 3000; ++i) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, nullptr, 0, nullptr, nullptr);
        std::string a(size_t(n > 0 ? n : 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, a.data(), n, nullptr, nullptr);
        a.resize(std::strlen(a.c_str()));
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
