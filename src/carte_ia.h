// Choix de la carte graphique pour l'IA (Préférences > Intelligence artificielle). Pixane Video range le choix dans la
// variable d'environnement PIXANE_CARTE, héritée par pixane-ia : nom de la carte, « processeur », ou vide (automatique
// = la carte qui a le plus de mémoire vidéo, la carte séparée plutôt que celle du processeur sur un portable).
// Sans Qt : utilisé par la fenêtre (cartes_ia.cpp) et par pixane-ia (DirectML et whisper.cpp).
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgi.h>

#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

#pragma comment(lib, "dxgi.lib")

namespace carteia {

struct Carte {
    std::wstring nom;
    int index = 0;            // place pour DirectML (ordre de DXGI)
    unsigned long long memoire = 0; // mémoire vidéo propre (octets)
};

// cartes graphiques de l'ordinateur (sans le « Microsoft Basic Render Driver »)
inline std::vector<Carte> cartes()
{
    std::vector<Carte> liste;
    IDXGIFactory1 *usine = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&usine))))
        return liste;
    IDXGIAdapter1 *a = nullptr;
    for (UINT i = 0; usine->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_ADAPTER_DESC1 d{};
        a->GetDesc1(&d);
        a->Release();
        if (!(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            liste.push_back({d.Description, int(i), d.DedicatedVideoMemory});
    }
    usine->Release();
    return liste;
}

inline std::wstring choix()
{
    wchar_t v[512] = {};
    const DWORD n = GetEnvironmentVariableW(L"PIXANE_CARTE", v, 512);
    return n > 0 && n < 512 ? std::wstring(v, n) : std::wstring();
}

inline bool processeur() { return choix() == L"processeur"; }

// carte utilisée : celle choisie si elle est là, sinon celle qui a le plus de mémoire
inline Carte utilisee()
{
    const auto l = cartes();
    if (l.empty())
        return {};
    const std::wstring c = choix();
    for (const Carte &x : l)
        if (!c.empty() && x.nom == c)
            return x;
    return *std::max_element(l.begin(), l.end(), [](const Carte &a, const Carte &b) { return a.memoire < b.memoire; });
}

inline int indexDirectML() { return utilisee().index; }

inline std::string utf8(const std::wstring &w)
{
    if (w.empty())
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

// même carte ? (noms comparés sans les majuscules ; l'un peut contenir l'autre : Vulkan et DXGI les écrivent un peu
// différemment)
inline bool memeNom(std::string a, std::string b)
{
    auto bas = [](std::string &s) {
        for (char &c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
    };
    bas(a);
    bas(b);
    return !a.empty() && !b.empty() && (a.find(b) != std::string::npos || b.find(a) != std::string::npos);
}

} // namespace carteia
