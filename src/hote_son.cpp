#include "hote_son.h"

#include <algorithm>
#include <cstring>
#include <sstream>

namespace hoteson {

std::vector<Description> decrire(const std::string &chemin, std::string *erreur)
{
    std::string ext = chemin.size() > 5 ? chemin.substr(chemin.size() - 5) : std::string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (ext == ".clap")
        return decrireClap(chemin, erreur);
    return decrireVst3(chemin, erreur);
}

std::unique_ptr<Instance> Instance::creer(const std::string &genre, const std::string &chemin, const std::string &id,
                                          double frequence, int canaux, int blocMax, std::string *erreur)
{
    if (genre == "clap")
        return creerClap(chemin, id, frequence, canaux, blocMax, erreur);
    if (genre == "vst3")
        return creerVst3(chemin, id, frequence, canaux, blocMax, erreur);
    if (erreur)
        *erreur = "genre inconnu";
    return nullptr;
}

static const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64(const std::string &o)
{
    std::string s;
    s.reserve((o.size() + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < o.size(); i += 3) {
        const uint32_t v = (uint32_t(uint8_t(o[i])) << 16) | (uint32_t(uint8_t(o[i + 1])) << 8) | uint8_t(o[i + 2]);
        s += ALPHABET[v >> 18];
        s += ALPHABET[(v >> 12) & 63];
        s += ALPHABET[(v >> 6) & 63];
        s += ALPHABET[v & 63];
    }
    if (i < o.size()) {
        uint32_t v = uint32_t(uint8_t(o[i])) << 16;
        if (i + 1 < o.size())
            v |= uint32_t(uint8_t(o[i + 1])) << 8;
        s += ALPHABET[v >> 18];
        s += ALPHABET[(v >> 12) & 63];
        s += i + 1 < o.size() ? ALPHABET[(v >> 6) & 63] : '=';
        s += '=';
    }
    return s;
}

std::string debase64(const std::string &t)
{
    std::string o;
    uint32_t v = 0;
    int n = 0;
    for (char c : t) {
        const char *p = c ? std::strchr(ALPHABET, c) : nullptr;
        if (!p)
            continue; // '=', espaces, retours à la ligne
        v = (v << 6) | uint32_t(p - ALPHABET);
        if (++n == 4) {
            o += char(v >> 16);
            o += char((v >> 8) & 255);
            o += char(v & 255);
            v = 0;
            n = 0;
        }
    }
    if (n == 3) {
        o += char(v >> 10);
        o += char((v >> 2) & 255);
    } else if (n == 2) {
        o += char(v >> 4);
    }
    return o;
}

std::string ecrireListe(const std::vector<Element> &l)
{
    std::string s;
    for (const Element &e : l)
        s += e.genre + '\t' + e.chemin + '\t' + e.id + '\t' + base64(e.etat) + '\n';
    return s;
}

std::vector<Element> lireListe(const std::string &texte)
{
    std::vector<Element> l;
    std::istringstream in(texte);
    std::string ligne;
    while (std::getline(in, ligne)) {
        std::vector<std::string> c;
        size_t debut = 0;
        for (size_t i = 0; i <= ligne.size(); ++i)
            if (i == ligne.size() || ligne[i] == '\t') {
                c.push_back(ligne.substr(debut, i - debut));
                debut = i + 1;
            }
        if (c.size() >= 3 && !c[0].empty())
            l.push_back({c[0], c[1], c[2], c.size() > 3 ? debase64(c[3]) : std::string()});
    }
    return l;
}

} // namespace hoteson
