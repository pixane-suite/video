// pixane-ia separer : sépare la voix et la musique d'un son avec HT-Demucs (Meta, licence MIT ; version ONNX où le
// calcul du spectre est dans le modèle), par ONNX Runtime (MIT) sur le processeur.
//
// Usage : pixane-ia separer <son.wav> <modèle.onnx> <voix.wav> <musique.wav> [autres.wav]
//   autres.wav : les instruments sans la batterie ni la basse (pour créer un 5.1, voir surround.h).
//   son.wav : PCM 16 bits stéréo à 44 100 Hz (le logiciel le prépare) ; voix.wav : la voix seule ;
//   musique.wav : tout sauf la voix (le son de départ moins la voix : rien d'autre n'est perdu).
// Sortie standard : « materiel … », « progression <0-100> », puis « fini » ou « erreur … ».
//
// Le modèle travaille par morceaux de 7,8 s (343 980 échantillons), qui se chevauchent d'un quart et sont fondus
// l'un dans l'autre ; sortie : 4 sons (batterie, basse, autres, voix).

#include "ia_separation.h"

#include <onnxruntime_cxx_api.h>

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr int FREQUENCE = 44100;
constexpr int N = 343980;            // longueur d'un morceau
constexpr int CHEVAUCHEMENT = N / 4;
constexpr int PAS = N - CHEVAUCHEMENT;
constexpr int AUTRES = 2;
constexpr int VOIX = 3;              // ordre des sons : batterie, basse, autres, voix

// WAV PCM 16 bits stéréo 44 100 Hz -> deux canaux en flottants.
bool lireWav(const std::filesystem::path &chemin, std::vector<float> &g, std::vector<float> &d)
{
    std::ifstream f(chemin, std::ios::binary);
    char entete[12];
    if (!f.read(entete, 12) || std::memcmp(entete, "RIFF", 4) || std::memcmp(entete + 8, "WAVE", 4))
        return false;
    uint16_t format = 0, canaux = 0, bits = 0;
    uint32_t frequence = 0;
    for (;;) {
        char id[4];
        uint32_t taille = 0;
        if (!f.read(id, 4) || !f.read(reinterpret_cast<char *>(&taille), 4))
            return false;
        if (!std::memcmp(id, "fmt ", 4)) {
            std::vector<char> b(taille);
            f.read(b.data(), taille);
            std::memcpy(&format, b.data(), 2);
            std::memcpy(&canaux, b.data() + 2, 2);
            std::memcpy(&frequence, b.data() + 4, 4);
            std::memcpy(&bits, b.data() + 14, 2);
        } else if (!std::memcmp(id, "data", 4)) {
            if (format != 1 || bits != 16 || canaux < 1 || canaux > 2 || frequence != FREQUENCE)
                return false;
            std::vector<int16_t> s(taille / 2);
            f.read(reinterpret_cast<char *>(s.data()), std::streamsize(s.size() * 2));
            s.resize(size_t(f.gcount() / 2));
            const size_t n = s.size() / canaux;
            g.resize(n);
            d.resize(n);
            for (size_t i = 0; i < n; ++i) {
                g[i] = s[i * canaux] / 32768.0f;
                d[i] = s[i * canaux + canaux - 1] / 32768.0f;
            }
            return n > 0;
        } else {
            f.seekg(taille + (taille & 1), std::ios::cur);
        }
    }
}

bool ecrireWav(const std::filesystem::path &chemin, const std::vector<float> &g, const std::vector<float> &d)
{
    const auto part = std::filesystem::path(chemin).concat(L".part");
    {
        std::ofstream f(part, std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        const uint32_t donnees = uint32_t(g.size() * 4), riff = 36 + donnees, fmt = 16, freq = FREQUENCE,
                       octets = FREQUENCE * 4;
        const uint16_t pcm = 1, canaux = 2, bloc = 4, bits = 16;
        f.write("RIFF", 4);
        f.write(reinterpret_cast<const char *>(&riff), 4);
        f.write("WAVEfmt ", 8);
        f.write(reinterpret_cast<const char *>(&fmt), 4);
        f.write(reinterpret_cast<const char *>(&pcm), 2);
        f.write(reinterpret_cast<const char *>(&canaux), 2);
        f.write(reinterpret_cast<const char *>(&freq), 4);
        f.write(reinterpret_cast<const char *>(&octets), 4);
        f.write(reinterpret_cast<const char *>(&bloc), 2);
        f.write(reinterpret_cast<const char *>(&bits), 2);
        f.write("data", 4);
        f.write(reinterpret_cast<const char *>(&donnees), 4);
        std::vector<int16_t> s(g.size() * 2);
        for (size_t i = 0; i < g.size(); ++i) {
            s[2 * i] = int16_t(std::lround(std::clamp(g[i], -1.0f, 1.0f) * 32767));
            s[2 * i + 1] = int16_t(std::lround(std::clamp(d[i], -1.0f, 1.0f) * 32767));
        }
        f.write(reinterpret_cast<const char *>(s.data()), std::streamsize(s.size() * 2));
        if (!f)
            return false;
    }
    std::error_code ec;
    std::filesystem::rename(part, chemin, ec);
    return !ec;
}

} // namespace

int separer(int argc, wchar_t **argv)
{
    if (argc < 6) {
        std::fprintf(stderr, "Usage : pixane-ia separer <son.wav> <modele.onnx> <voix.wav> <musique.wav>\n");
        return 1;
    }
    std::vector<float> g, d;
    if (!lireWav(argv[2], g, d)) {
        std::printf("erreur son\n");
        return 2;
    }

    // par le processeur : sur la carte (DirectML), ce modèle demande plus de mémoire qu'une carte de 8 Go n'en a,
    // et sans regrouper les calculs il est bien plus lent que le processeur (essais du 17/11/2026)
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    std::unique_ptr<Ort::Session> session;
    try {
        Ort::SessionOptions cpu;
        cpu.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        session = std::make_unique<Ort::Session>(env, std::filesystem::path(argv[3]).wstring().c_str(), cpu);
    } catch (const Ort::Exception &e) {
        std::printf("erreur modele %s\n", e.what());
        return 3;
    }
    std::printf("materiel processeur\n");

    Ort::AllocatorWithDefaultOptions alloc;
    const std::string nomEntree = session->GetInputNameAllocated(0, alloc).get();
    const std::string nomSortie = session->GetOutputNameAllocated(0, alloc).get();
    const char *entrees[] = {nomEntree.c_str()};
    const char *sorties[] = {nomSortie.c_str()};
    Ort::MemoryInfo memoire = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    const size_t total = g.size();
    std::vector<float> fenetre(N, 1.0f);
    for (int i = 0; i < CHEVAUCHEMENT; ++i) {
        // fondu entre deux morceaux (jamais tout à fait nul : le début et la fin du son restent)
        const float a = float(i + 1) / (CHEVAUCHEMENT + 1);
        fenetre[i] = a;
        fenetre[N - 1 - i] = a;
    }
    std::vector<float> vg(total, 0.0f), vd(total, 0.0f), poids(total, 0.0f);
    const bool avecAutres = argc > 6;
    std::vector<float> ag(avecAutres ? total : 0), ad(avecAutres ? total : 0);
    std::vector<float> morceau(size_t(2) * N);
    const int64_t forme[3] = {1, 2, N};
    const size_t nMorceaux = std::max<size_t>(1, (total + PAS - 1) / PAS);
    for (size_t m = 0; m < nMorceaux; ++m) {
        const size_t debut = m * PAS;
        if (debut >= total)
            break;
        const size_t lon = std::min<size_t>(N, total - debut);
        std::fill(morceau.begin(), morceau.end(), 0.0f);
        std::copy_n(g.begin() + long(debut), lon, morceau.begin());
        std::copy_n(d.begin() + long(debut), lon, morceau.begin() + N);
        Ort::Value x = Ort::Value::CreateTensor<float>(memoire, morceau.data(), morceau.size(), forme, 3);
        std::vector<Ort::Value> y;
        try {
            y = session->Run(Ort::RunOptions{nullptr}, entrees, &x, 1, sorties, 1);
        } catch (const Ort::Exception &e) {
            std::printf("erreur calcul %s\n", e.what());
            return 4;
        }
        const float *s = y[0].GetTensorData<float>(); // (1, 4, 2, N)
        const float *voixG = s + size_t(VOIX) * 2 * N, *voixD = voixG + N;
        for (size_t i = 0; i < lon; ++i) {
            const float w = fenetre[i];
            vg[debut + i] += voixG[i] * w;
            vd[debut + i] += voixD[i] * w;
            poids[debut + i] += w;
        }
        if (avecAutres) {
            const float *x2 = s + size_t(AUTRES) * 2 * N;
            for (size_t i = 0; i < lon; ++i) {
                ag[debut + i] += x2[i] * fenetre[i];
                ad[debut + i] += x2[N + i] * fenetre[i];
            }
        }
        std::printf("progression %d\n", int((m + 1) * 99 / nMorceaux));
    }
    std::vector<float> mg(total), md(total);
    for (size_t i = 0; i < total; ++i) {
        const float p = std::max(poids[i], 1e-6f);
        vg[i] /= p;
        vd[i] /= p;
        mg[i] = g[i] - vg[i];
        md[i] = d[i] - vd[i];
        if (avecAutres) {
            ag[i] /= p;
            ad[i] /= p;
        }
    }
    if (!ecrireWav(argv[4], vg, vd) || !ecrireWav(argv[5], mg, md)
        || (avecAutres && !ecrireWav(argv[6], ag, ad))) {
        std::printf("erreur ecriture\n");
        return 4;
    }
    std::printf("progression 100\nfini\n");
    return 0;
}
