// Traduction des sous-titres : voir ia_traduction.h. Les textes arrivent un par ligne (UTF-8) ; un texte vide reste vide.
#include "ia_traduction.h"

#include <onnxruntime_cxx_api.h>
#include <sentencepiece_processor.h>

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string lireFichier(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::ostringstream o;
    o << f.rdbuf();
    return o.str();
}

void ajouterUtf8(std::string &s, unsigned c)
{
    if (c < 0x80) {
        s += char(c);
    } else if (c < 0x800) {
        s += char(0xC0 | (c >> 6));
        s += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        s += char(0xE0 | (c >> 12));
        s += char(0x80 | ((c >> 6) & 0x3F));
        s += char(0x80 | (c & 0x3F));
    } else {
        s += char(0xF0 | (c >> 18));
        s += char(0x80 | ((c >> 12) & 0x3F));
        s += char(0x80 | ((c >> 6) & 0x3F));
        s += char(0x80 | (c & 0x3F));
    }
}

// vocab.json : un seul objet { "morceau": numéro, … }
std::unordered_map<std::string, int64_t> lireVocabulaire(const std::string &t)
{
    std::unordered_map<std::string, int64_t> v;
    size_t i = t.find('{');
    if (i == std::string::npos)
        return v;
    ++i;
    while (i < t.size()) {
        while (i < t.size() && t[i] != '"' && t[i] != '}')
            ++i;
        if (i >= t.size() || t[i] == '}')
            break;
        ++i;
        std::string cle;
        while (i < t.size() && t[i] != '"') {
            if (t[i] == '\\' && i + 1 < t.size()) {
                const char e = t[++i];
                if (e == 'u' && i + 4 < t.size()) {
                    unsigned c = std::stoul(t.substr(i + 1, 4), nullptr, 16);
                    i += 4;
                    if (c >= 0xD800 && c < 0xDC00 && i + 6 < t.size() && t[i + 1] == '\\' && t[i + 2] == 'u') {
                        const unsigned bas = std::stoul(t.substr(i + 3, 4), nullptr, 16);
                        c = 0x10000 + ((c - 0xD800) << 10) + (bas - 0xDC00);
                        i += 6;
                    }
                    ajouterUtf8(cle, c);
                } else {
                    cle += e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e == 'b' ? '\b' : e == 'f' ? '\f' : e;
                }
            } else {
                cle += t[i];
            }
            ++i;
        }
        ++i;
        while (i < t.size() && t[i] != ':')
            ++i;
        ++i;
        size_t fin = i;
        while (fin < t.size() && t[fin] != ',' && t[fin] != '}')
            ++fin;
        v[cle] = std::stoll(t.substr(i, fin - i));
        i = fin;
    }
    return v;
}

int64_t nombreConfig(const std::string &config, const char *cle, int64_t defaut)
{
    std::smatch m;
    if (std::regex_search(config, m, std::regex(std::string("\"") + cle + "\"\\s*:\\s*(-?\\d+)")))
        return std::stoll(m[1].str());
    return defaut;
}

struct Modele {
    std::unique_ptr<Ort::Session> encodeur, decodeur;
    sentencepiece::SentencePieceProcessor source, cible;
    std::unordered_map<std::string, int64_t> vocab;
    std::vector<std::string> morceaux; // numéro -> morceau
    int64_t debut = 0, fin = 0, vide = 0, inconnu = 0;
    std::vector<std::string> entreesEnc, sortiesEnc, entreesDec, sortiesDec;
};

std::vector<std::string> noms(Ort::Session &s, bool entrees)
{
    Ort::AllocatorWithDefaultOptions a;
    std::vector<std::string> r;
    const size_t n = entrees ? s.GetInputCount() : s.GetOutputCount();
    for (size_t i = 0; i < n; ++i)
        r.push_back((entrees ? s.GetInputNameAllocated(i, a) : s.GetOutputNameAllocated(i, a)).get());
    return r;
}

bool charger(Ort::Env &env, const fs::path &d, Modele &m, std::string &erreur)
{
    Ort::SessionOptions o;
    o.SetIntraOpNumThreads(std::max(1u, std::thread::hardware_concurrency() / 2));
    o.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    try {
        m.encodeur = std::make_unique<Ort::Session>(env, (d / "encoder_model_quantized.onnx").wstring().c_str(), o);
        m.decodeur = std::make_unique<Ort::Session>(env, (d / "decoder_model_quantized.onnx").wstring().c_str(), o);
    } catch (const Ort::Exception &e) {
        erreur = e.what();
        return false;
    }
    if (!m.source.Load((d / "source.spm").string()).ok() || !m.cible.Load((d / "target.spm").string()).ok()) {
        erreur = "source.spm / target.spm";
        return false;
    }
    m.vocab = lireVocabulaire(lireFichier(d / "vocab.json"));
    if (m.vocab.empty()) {
        erreur = "vocab.json";
        return false;
    }
    int64_t max = 0;
    for (const auto &[k, v] : m.vocab)
        max = std::max(max, v);
    m.morceaux.assign(size_t(max + 1), std::string());
    for (const auto &[k, v] : m.vocab)
        m.morceaux[size_t(v)] = k;
    const std::string config = lireFichier(d / "config.json");
    m.vide = nombreConfig(config, "pad_token_id", max);
    m.debut = nombreConfig(config, "decoder_start_token_id", m.vide);
    m.fin = nombreConfig(config, "eos_token_id", 0);
    m.inconnu = m.vocab.count("<unk>") ? m.vocab["<unk>"] : 1;
    m.entreesEnc = noms(*m.encodeur, true);
    m.sortiesEnc = noms(*m.encodeur, false);
    m.entreesDec = noms(*m.decodeur, true);
    m.sortiesDec = noms(*m.decodeur, false);
    return true;
}

// Traduit une phrase (recherche gloutonne : le morceau le plus probable à chaque pas).
std::string traduirePhrase(Modele &m, const std::string &texte)
{
    std::vector<std::string> pieces;
    m.source.Encode(texte, &pieces);
    std::vector<int64_t> ids;
    for (const std::string &p : pieces) {
        auto it = m.vocab.find(p);
        ids.push_back(it != m.vocab.end() ? it->second : m.inconnu);
    }
    if (ids.size() > 500)
        ids.resize(500);
    ids.push_back(m.fin);
    const int64_t n = int64_t(ids.size());
    std::vector<int64_t> masque(size_t(n), 1);
    Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    const std::array<int64_t, 2> forme{1, n};

    // encodeur
    std::vector<Ort::Value> entrees;
    std::vector<const char *> nomsEntrees;
    for (const std::string &nom : m.entreesEnc) {
        nomsEntrees.push_back(nom.c_str());
        int64_t *donnees = nom.find("mask") != std::string::npos ? masque.data() : ids.data();
        entrees.push_back(Ort::Value::CreateTensor<int64_t>(mem, donnees, size_t(n), forme.data(), 2));
    }
    const char *sortieEnc = m.sortiesEnc[0].c_str();
    std::vector<Ort::Value> etat = m.encodeur->Run(Ort::RunOptions{nullptr}, nomsEntrees.data(), entrees.data(),
                                                   entrees.size(), &sortieEnc, 1);
    auto infoEtat = etat[0].GetTensorTypeAndShapeInfo();
    const std::vector<int64_t> formeEtat = infoEtat.GetShape();
    const float *pEtat = etat[0].GetTensorData<float>();
    std::vector<float> copieEtat(pEtat, pEtat + infoEtat.GetElementCount());

    // décodeur, morceau par morceau
    std::vector<int64_t> sortie{m.debut};
    const int maxi = int(std::min<int64_t>(512, n * 3 + 10));
    for (int pas = 0; pas < maxi; ++pas) {
        const std::array<int64_t, 2> formeSortie{1, int64_t(sortie.size())};
        std::vector<Ort::Value> e;
        std::vector<const char *> ne;
        for (const std::string &nom : m.entreesDec) {
            ne.push_back(nom.c_str());
            if (nom.find("hidden") != std::string::npos)
                e.push_back(Ort::Value::CreateTensor<float>(mem, copieEtat.data(), copieEtat.size(), formeEtat.data(),
                                                            formeEtat.size()));
            else if (nom.find("mask") != std::string::npos)
                e.push_back(Ort::Value::CreateTensor<int64_t>(mem, masque.data(), masque.size(), forme.data(), 2));
            else
                e.push_back(Ort::Value::CreateTensor<int64_t>(mem, sortie.data(), sortie.size(), formeSortie.data(), 2));
        }
        const char *nomLogits = m.sortiesDec[0].c_str();
        std::vector<Ort::Value> r = m.decodeur->Run(Ort::RunOptions{nullptr}, ne.data(), e.data(), e.size(), &nomLogits, 1);
        const std::vector<int64_t> fl = r[0].GetTensorTypeAndShapeInfo().GetShape(); // [1, t, vocab]
        const int64_t v = fl.back();
        const float *l = r[0].GetTensorData<float>() + (int64_t(sortie.size()) - 1) * v;
        int64_t meilleur = 0;
        float score = -1e30f;
        for (int64_t k = 0; k < v; ++k)
            if (k != m.vide && l[k] > score) {
                score = l[k];
                meilleur = k;
            }
        if (meilleur == m.fin)
            break;
        sortie.push_back(meilleur);
        // garde-fou : le même morceau répété sans fin
        if (sortie.size() > 8 && std::all_of(sortie.end() - 6, sortie.end(), [&](int64_t x) { return x == meilleur; }))
            break;
    }
    std::vector<std::string> mots;
    for (size_t i = 1; i < sortie.size(); ++i) {
        const int64_t id = sortie[i];
        if (id >= 0 && id < int64_t(m.morceaux.size()) && id != m.inconnu && id != m.vide && id != m.fin)
            mots.push_back(m.morceaux[size_t(id)]);
    }
    std::string texteSortie;
    m.cible.Decode(mots, &texteSortie);
    return texteSortie;
}

// Une ligne peut contenir plusieurs phrases : traduites une par une (meilleure qualité, temps plus court).
std::string traduireLigne(Modele &m, const std::string &ligne)
{
    std::string resultat, phrase;
    auto finir = [&] {
        size_t a = phrase.find_first_not_of(' '), b = phrase.find_last_not_of(' ');
        if (a != std::string::npos) {
            if (!resultat.empty())
                resultat += ' ';
            resultat += traduirePhrase(m, phrase.substr(a, b - a + 1));
        }
        phrase.clear();
    };
    for (size_t i = 0; i < ligne.size(); ++i) {
        phrase += ligne[i];
        const char c = ligne[i];
        if ((c == '.' || c == '!' || c == '?') && (i + 1 == ligne.size() || ligne[i + 1] == ' ') && phrase.size() > 12)
            finir();
    }
    finir();
    return resultat;
}

} // namespace

int traduire(int argc, wchar_t **argv)
{
    if (argc < 5) {
        std::fprintf(stderr, "Usage : pixane-ia traduire <entree.txt> <sortie.txt> <dossier modele> [dossier modele 2]\n");
        return 1;
    }
    const fs::path entree = argv[2], sortie = argv[3];
    std::vector<fs::path> dossiers{argv[4]};
    if (argc > 5)
        dossiers.push_back(argv[5]);
    std::vector<std::string> lignes;
    {
        std::istringstream f(lireFichier(entree));
        std::string l;
        while (std::getline(f, l)) {
            if (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (lignes.empty() && l.size() >= 3 && l.compare(0, 3, "\xEF\xBB\xBF") == 0)
                l.erase(0, 3);
            lignes.push_back(l);
        }
    }
    Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "pixane");
    std::vector<std::unique_ptr<Modele>> modeles;
    for (const fs::path &d : dossiers) {
        auto m = std::make_unique<Modele>();
        std::string erreur;
        if (!charger(env, d, *m, erreur)) {
            std::printf("erreur modele %s\n", erreur.c_str());
            return 2;
        }
        modeles.push_back(std::move(m));
    }
    const size_t total = lignes.size() * modeles.size();
    size_t fait = 0;
    std::printf("progression 0 %zu\n", total);
    for (auto &m : modeles)
        for (std::string &l : lignes) {
            try {
                l = l.empty() ? l : traduireLigne(*m, l);
            } catch (const std::exception &e) {
                std::printf("erreur calcul %s\n", e.what());
                return 3;
            }
            std::printf("progression %zu %zu\n", ++fait, total);
        }
    std::ofstream f(sortie, std::ios::binary | std::ios::trunc);
    for (const std::string &l : lignes)
        f << l << '\n';
    if (!f) {
        std::printf("erreur sortie\n");
        return 4;
    }
    std::printf("fini\n");
    return 0;
}
