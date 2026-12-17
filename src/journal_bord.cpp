#include "journal_bord.h"

#include <windows.h>
#include <dbghelp.h>
#include <bcrypt.h>
#include <dxgi.h>
#include <io.h>
#include <tlhelp32.h>

#include <csignal>
#include <cstdio>
#include <cstring>
#include <eh.h>
#include <algorithm>
#include <atomic>
#include <cwchar>
#include <cwctype>
#include <exception>
#include <mutex>
#include <vector>

#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "user32.lib")

namespace jb {

namespace {

CRITICAL_SECTION g_verrou;
bool g_pret = false;
FILE *g_f = nullptr;
std::wstring g_dossier, g_fichier, g_logiciel;
std::string g_version;
int g_jour = -1;
DWORD g_filPrincipal = 0;
Partie g_partie = Partie::Programme;
std::atomic<bool> g_detail{false};
bool g_detailCoupe = false;
// même message répété : écrit une fois, puis le nombre de répétitions
std::string g_dernier;
int g_repetitions = 0;

std::string utf8(const std::wstring &w)
{
    if (w.empty())
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring large(const std::string &s)
{
    if (s.empty())
        return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

// ---------------------------------------------------------------- filtre « rien de personnel »
// Mêmes règles que le journal de TwinPanel : mieux vaut trop enlever que pas assez.
CRITICAL_SECTION g_verrouMots;
std::once_flag g_motsPrets;
std::vector<std::wstring> g_mots;

void preparerMots()
{
    std::call_once(g_motsPrets, [] { InitializeCriticalSection(&g_verrouMots); });
}

bool mot(wchar_t c) // \w
{
    return c == L'_' || IsCharAlphaNumericW(c);
}
bool dans(wchar_t c, const wchar_t *liste)
{
    return c && std::wcschr(liste, c);
}
bool hexa(wchar_t c)
{
    return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
}
bool lettreAscii(wchar_t c)
{
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
}

const wchar_t *const CHEMIN = L"<chemin>";
const wchar_t *const ADRESSE = L"<adresse>";
const wchar_t *const NOM = L"<nom>";

// Un chemin non entouré de guillemets s'arrête au texte ; sa ponctuation finale (« . », « ) »…) est gardée.
std::wstring ponctuationFinale(const std::wstring &m)
{
    size_t i = m.size();
    while (i > 0 && dans(m[i - 1], L".,;): "))
        --i;
    return m.substr(i);
}

// Texte entre guillemets qui contient un séparateur de chemin : tout le contenu est un chemin.
std::wstring entreGuillemetsChemin(const std::wstring &s)
{
    const wchar_t *ouvre = L"\u00AB\"'\u2018\u201C", *ferme = L"\u00BB\"'\u2019\u201D";
    const wchar_t *guillemets = L"\u00AB\u00BB\"'\u2018\u2019\u201C\u201D\r\n";
    std::wstring r;
    size_t i = 0;
    while (i < s.size()) {
        if (dans(s[i], ouvre)) {
            size_t j = i + 1;
            bool barre = false;
            while (j < s.size() && !dans(s[j], guillemets)) {
                barre |= s[j] == L'\\' || s[j] == L'/';
                ++j;
            }
            if (j < s.size() && dans(s[j], ferme) && barre) {
                r += s[i];
                r += CHEMIN;
                r += s[j];
                i = j + 1;
                continue;
            }
            r.append(s, i, j - i);
            i = j;
            continue;
        }
        r += s[i++];
    }
    return r;
}

// Tout autre texte entre guillemets « », “ ” ou " " : un nom choisi par l'utilisateur (fichier, projet, titre…).
std::wstring entreGuillemetsNom(const std::wstring &s)
{
    const wchar_t *exclus = L"\u00AB\u00BB\u201C\u201D\"\r\n";
    std::wstring r;
    size_t i = 0;
    while (i < s.size()) {
        const wchar_t c = s[i];
        if (c == L'\u00AB' || c == L'\u201C' || c == L'"') {
            size_t j = i + 1;
            while (j < s.size() && !dans(s[j], exclus) && j - i <= 301)
                ++j;
            const bool bonneFin = j < s.size() && (c == L'\u00AB' ? s[j] == L'\u00BB' : c == L'\u201C' ? s[j] == L'\u201D' || s[j] == L'"' || s[j] == L'\u00BB'
                                                                                         : s[j] == L'"' || s[j] == L'\u201D' || s[j] == L'\u00BB');
            std::wstring dedans = s.substr(i + 1, j - i - 1);
            const size_t a = dedans.find_first_not_of(L" \u00A0"), b = dedans.find_last_not_of(L" \u00A0");
            const std::wstring net = a == std::wstring::npos ? L"" : dedans.substr(a, b - a + 1);
            if (bonneFin && !dedans.empty() && dedans.size() <= 300 && net != CHEMIN) {
                r += c;
                r += NOM;
                r += s[j];
                i = j + 1;
                continue;
            }
        }
        r += s[i++];
    }
    return r;
}

// Nom de fichier entre apostrophes, comme dans les messages d'erreur du système ('photo.jpg').
std::wstring entreApostrophes(const std::wstring &s)
{
    std::wstring r;
    size_t i = 0;
    while (i < s.size()) {
        r += s[i];
        if (s[i] == L'\'' || s[i] == L'\u2018') {
            size_t j = i + 1;
            while (j < s.size() && !dans(s[j], L"'\u2018\u2019\r\n\\/"))
                ++j;
            if (j < s.size() && (s[j] == L'\'' || s[j] == L'\u2019') && j - i - 1 >= 3 && j - i - 1 <= 211) {
                const std::wstring d = s.substr(i + 1, j - i - 1);
                const size_t point = d.rfind(L'.');
                bool ext = point != std::wstring::npos && point >= 1 && d.size() - point - 1 >= 1 && d.size() - point - 1 <= 10;
                for (size_t k = point + 1; ext && k < d.size(); ++k)
                    ext = (d[k] >= L'0' && d[k] <= L'9') || lettreAscii(d[k]);
                if (ext) {
                    r += NOM;
                    i = j;
                    continue;
                }
            }
        }
        ++i;
    }
    return r;
}

std::wstring adressesWeb(const std::wstring &s)
{
    std::wstring r;
    size_t i = 0;
    for (;;) {
        const size_t p = s.find(L"://", i);
        if (p == std::wstring::npos)
            break;
        size_t k = p;
        while (k > i && ((s[k - 1] < 128 && std::iswalnum(s[k - 1])) || dans(s[k - 1], L"+.-")))
            --k;
        while (k < p && !(lettreAscii(s[k]) && (k == 0 || !mot(s[k - 1]))))
            ++k;
        if (k == p) {
            r.append(s, i, p + 3 - i);
            i = p + 3;
            continue;
        }
        size_t f = p + 3;
        while (f < s.size() && !std::iswspace(s[f]) && !dans(s[f], L"'\"\u00AB\u00BB<>"))
            ++f;
        r.append(s, i, k - i);
        r += ADRESSE;
        i = f;
    }
    r.append(s, i, std::wstring::npos);
    return r;
}

std::wstring courriels(const std::wstring &s)
{
    std::wstring r;
    size_t i = 0;
    for (;;) {
        const size_t p = s.find(L'@', i);
        if (p == std::wstring::npos)
            break;
        size_t k = p;
        while (k > i && (mot(s[k - 1]) || dans(s[k - 1], L".+-")))
            --k;
        while (k < p && !mot(s[k]))
            ++k;
        size_t f = p + 1, etiquettes = 0, fin = p + 1;
        for (;;) {
            size_t d = f;
            while (d < s.size() && (mot(s[d]) || s[d] == L'-'))
                ++d;
            if (d == f)
                break;
            ++etiquettes;
            fin = d;
            if (d < s.size() && s[d] == L'.' && d + 1 < s.size() && (mot(s[d + 1]) || s[d + 1] == L'-'))
                f = d + 1;
            else
                break;
        }
        if (k == p || etiquettes < 2) {
            r.append(s, i, p + 1 - i);
            i = p + 1;
            continue;
        }
        r.append(s, i, k - i);
        r += ADRESSE;
        i = fin;
    }
    r.append(s, i, std::wstring::npos);
    return r;
}

std::wstring cheminsWindows(const std::wstring &s)
{
    const wchar_t *stop = L"\t\r\n'\"\u00AB\u00BB<>|?*";
    std::wstring r;
    size_t i = 0;
    while (i < s.size()) {
        size_t f = 0;
        // \\serveur\partage…
        if (s[i] == L'\\' && i + 1 < s.size() && s[i + 1] == L'\\') {
            size_t j = i + 2;
            while (j < s.size() && s[j] != L'\\' && !std::iswspace(s[j]) && !dans(s[j], L"'\"\u00AB\u00BB"))
                ++j;
            if (j > i + 2 && j < s.size() && s[j] == L'\\')
                f = j + 1;
        } else if (lettreAscii(s[i]) && i + 2 < s.size() && s[i + 1] == L':' && (s[i + 2] == L'\\' || s[i + 2] == L'/') &&
                   (i == 0 || !mot(s[i - 1]))) {
            f = i + 3;
        }
        if (f) {
            while (f < s.size() && !dans(s[f], stop))
                ++f;
            r += CHEMIN;
            r += ponctuationFinale(s.substr(i, f - i));
            i = f;
            continue;
        }
        r += s[i++];
    }
    return r;
}

std::wstring cheminsUnix(const std::wstring &s)
{
    auto partie = [](wchar_t c) { return c && !std::iswspace(c) && !dans(c, L"'\"\u00AB\u00BB<>|/"); };
    std::wstring r;
    size_t i = 0;
    while (i < s.size()) {
        if ((s[i] == L'/' || s[i] == L'~') && (i == 0 || !(mot(s[i - 1]) || dans(s[i - 1], L":./~-<")))) {
            size_t j = i + 1;
            if (s[i] == L'~' && j < s.size() && s[j] == L'/')
                ++j;
            const size_t debut = j;
            while (j < s.size() && partie(s[j]))
                ++j;
            if (j > debut) {
                while (j < s.size() && s[j] == L'/') {
                    ++j;
                    while (j < s.size() && partie(s[j]))
                        ++j;
                }
                r += CHEMIN;
                i = j;
                continue;
            }
        }
        r += s[i++];
    }
    return r;
}

// IPv6 : au moins cinq groupes, ou une forme abrégée avec « :: » (une heure « 10:00:00 » n'en a que trois).
bool ipv6(const std::wstring &t)
{
    const size_t double_ = t.find(L"::");
    if (double_ != std::wstring::npos && t.find(L"::", double_ + 1) != std::wstring::npos)
        return false;
    int groupes = 0;
    size_t i = 0;
    while (i < t.size()) {
        if (t[i] == L':') {
            ++i;
            continue;
        }
        size_t j = i;
        while (j < t.size() && hexa(t[j]))
            ++j;
        if (j - i > 4)
            return false;
        ++groupes;
        i = j;
    }
    if (double_ == std::wstring::npos) {
        if (t.front() == L':' || t.back() == L':')
            return false;
        return groupes >= 5 && groupes <= 8;
    }
    return groupes <= 7;
}

std::wstring adressesIp(const std::wstring &s)
{
    std::wstring r;
    size_t i = 0;
    while (i < s.size()) {
        const wchar_t avant = i ? s[i - 1] : 0;
        if ((hexa(s[i]) || s[i] == L':') && !(avant && (mot(avant) || avant == L':' || avant == L'.'))) {
            // IPv4 : quatre nombres de 0 à 255
            size_t j = i;
            int nombres = 0;
            bool bon = true;
            while (bon) {
                size_t d = j;
                while (d < s.size() && s[d] >= L'0' && s[d] <= L'9' && d - j < 4)
                    ++d;
                if (d == j || d - j > 3 || std::stoi(s.substr(j, d - j)) > 255) {
                    bon = false;
                    break;
                }
                ++nombres;
                j = d;
                if (nombres == 4 || j >= s.size() || s[j] != L'.')
                    break;
                ++j;
            }
            if (bon && nombres == 4 && !(j < s.size() && ((s[j] >= L'0' && s[j] <= L'9') || s[j] == L'.'))) {
                r += ADRESSE;
                i = j;
                continue;
            }
            // IPv6
            j = i;
            while (j < s.size() && (hexa(s[j]) || s[j] == L':'))
                ++j;
            size_t fin = j;
            if (fin < s.size() && s[fin] == L'%') {
                size_t z = fin + 1;
                while (z < s.size() && mot(s[z]))
                    ++z;
                if (z > fin + 1)
                    fin = z;
            }
            if (j - i >= 2 && s.find(L':', i) < j && ipv6(s.substr(i, j - i)) && !(fin < s.size() && (mot(s[fin]) || s[fin] == L':'))) {
                r += ADRESSE;
                i = fin;
                continue;
            }
        }
        r += s[i++];
    }
    return r;
}

std::wstring motsProteges(std::wstring s)
{
    preparerMots();
    EnterCriticalSection(&g_verrouMots);
    const std::vector<std::wstring> mots = g_mots;
    LeaveCriticalSection(&g_verrouMots);
    for (const std::wstring &m : mots) {
        size_t i = 0;
        for (;;) {
            if (i + m.size() > s.size())
                break;
            if (CompareStringOrdinal(s.c_str() + i, int(m.size()), m.c_str(), int(m.size()), TRUE) == CSTR_EQUAL &&
                (i == 0 || !mot(s[i - 1])) && (i + m.size() >= s.size() || !mot(s[i + m.size()]))) {
                s.replace(i, m.size(), NOM);
                i += std::wcslen(NOM);
            } else {
                ++i;
            }
        }
    }
    return s;
}

std::wstring filtrerLarge(std::wstring t)
{
    t = entreGuillemetsChemin(t);
    t = entreGuillemetsNom(t);
    t = entreApostrophes(t);
    t = adressesWeb(t);
    t = courriels(t);
    t = cheminsWindows(t);
    t = cheminsUnix(t);
    t = adressesIp(t);
    return motsProteges(std::move(t));
}

const char *nomNiveau(Niveau n)
{
    switch (n) {
    case Niveau::Detail: return "Detail";
    case Niveau::Info:
    case Niveau::Attention: return "Info";
    case Niveau::Erreur:
    case Niveau::Plantage: return "Error";
    }
    return "Info";
}

// Une ligne par entrée : les retours à la ligne deviennent « ⏎ », les tabulations des espaces.
std::string surUneLigne(const std::string &t)
{
    std::string r;
    r.reserve(t.size());
    for (size_t i = 0; i < t.size(); ++i) {
        const char c = t[i];
        if (c == '\r' && i + 1 < t.size() && t[i + 1] == '\n')
            continue;
        if (c == '\n' || c == '\r')
            r += " \xE2\x8F\x8E ";
        else if (c == '\t')
            r += ' ';
        else
            r += c;
    }
    while (!r.empty() && r.back() == ' ')
        r.pop_back();
    size_t d = 0;
    while (d < r.size() && r[d] == ' ')
        ++d;
    return r.substr(d);
}

// Jour d'un journal d'après son nom (« …-2026-12-16.log ») : AAAAMMJJ, 0 si le nom ne suit pas cette forme.
int jourDuNom(const std::wstring &nom)
{
    if (nom.size() < 15 || nom.compare(nom.size() - 4, 4, L".log") != 0)
        return 0;
    const std::wstring d = nom.substr(nom.size() - 14, 10);
    if (d[4] != L'-' || d[7] != L'-')
        return 0;
    for (int k : {0, 1, 2, 3, 5, 6, 8, 9})
        if (d[k] < L'0' || d[k] > L'9')
            return 0;
    return std::stoi(d.substr(0, 4)) * 10000 + std::stoi(d.substr(5, 2)) * 100 + std::stoi(d.substr(8, 2));
}

int jourDe(const SYSTEMTIME &t)
{
    return t.wYear * 10000 + t.wMonth * 100 + t.wDay;
}

// Plus de 60 jours, ou plus de 50 Mo en tout : les plus anciens jours partent (jamais celui d'aujourd'hui).
// Aussi les anciens fichiers de plantage (.dmp) des versions précédentes : ils pouvaient contenir de la mémoire.
void nettoyer(const SYSTEMTIME &maintenant)
{
    FILETIME ft;
    SystemTimeToFileTime(&maintenant, &ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart -= ULONGLONG(JOURS_GARDES - 1) * 24 * 3600 * 10000000ULL;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME limiteT;
    FileTimeToSystemTime(&ft, &limiteT);
    const int limite = jourDe(limiteT), aujourdhui = jourDe(maintenant);
    struct F {
        int jour;
        long long taille;
        std::wstring chemin;
    };
    std::vector<F> fichiers;
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW((g_dossier + L"\\*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        const std::wstring nom = d.cFileName, chemin = g_dossier + L"\\" + nom;
        if (nom.size() > 4 && _wcsicmp(nom.c_str() + nom.size() - 4, L".dmp") == 0) {
            DeleteFileW(chemin.c_str());
            continue;
        }
        const int jour = jourDuNom(nom);
        if (!jour)
            continue;
        if (jour < limite) {
            DeleteFileW(chemin.c_str());
            continue;
        }
        fichiers.push_back({jour, (long long)(ULONGLONG(d.nFileSizeHigh) << 32 | d.nFileSizeLow), chemin});
    } while (FindNextFileW(h, &d));
    FindClose(h);
    long long total = 0;
    for (const F &f : fichiers)
        total += f.taille;
    std::sort(fichiers.begin(), fichiers.end(), [](const F &a, const F &b) { return a.jour < b.jour; });
    for (const F &f : fichiers) {
        if (total <= TAILLE_MAX || f.jour >= aujourdhui)
            break;
        if (DeleteFileW(f.chemin.c_str()))
            total -= f.taille;
    }
}

void ouvrirFichierDuJour(const SYSTEMTIME &t)
{
    if (g_f)
        std::fclose(g_f);
    nettoyer(t);
    wchar_t nom[64];
    swprintf_s(nom, L"-%04d-%02d-%02d.log", t.wYear, t.wMonth, t.wDay);
    g_fichier = g_dossier + L"\\" + g_logiciel + nom;
    g_f = _wfsopen(g_fichier.c_str(), L"ab", _SH_DENYNO);   // lisible pendant que le logiciel écrit
    g_jour = t.wDay;
    g_detailCoupe = false;
}

void ecrireLigne(Partie p, Niveau n, const char *texte)
{
    if (!g_pret)
        return;
    if (n == Niveau::Detail && !g_detail)
        return;
    std::string message = surUneLigne(utf8(filtrerLarge(large(texte))));
    if (n == Niveau::Attention)
        message = "attention : " + message;
    if (p == Partie::Defaut)
        p = g_partie;
    EnterCriticalSection(&g_verrou);
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (t.wDay != g_jour)
        ouvrirFichierDuJour(t);
    if (g_f && n == Niveau::Detail && (g_detailCoupe || _filelengthi64(_fileno(g_f)) > TAILLE_MAX / 2)) {
        // Un seul jour ne prend jamais tout : au-delà de la moitié de la limite, le détail s'arrête pour la journée.
        if (g_detailCoupe) {
            LeaveCriticalSection(&g_verrou);
            return;
        }
        g_detailCoupe = true;
        n = Niveau::Info;
        message = "Taille limite atteinte : le détail technique n'est plus noté aujourd'hui.";
    }
    if (g_f) {
        char heure[40];
        std::snprintf(heure, sizeof heure, "%04d-%02d-%02d %02d:%02d:%02d.%03d", t.wYear, t.wMonth, t.wDay, t.wHour,
                      t.wMinute, t.wSecond, t.wMilliseconds);
        const std::string cle = std::string(nomPartie(p)) + nomNiveau(n) + message;
        if (n != Niveau::Plantage && g_dernier == cle && g_repetitions < 100000) {
            ++g_repetitions;
        } else {
            if (g_repetitions > 0)
                std::fprintf(g_f, "%s\t%s\tInfo\t(message précédent répété %d fois)\r\n", heure, nomPartie(p), g_repetitions);
            g_repetitions = 0;
            g_dernier = cle;
            std::fprintf(g_f, "%s\t%s\t%s\t%s\r\n", heure, nomPartie(p), nomNiveau(n), message.c_str());
            std::fflush(g_f);
        }
    }
    LeaveCriticalSection(&g_verrou);
}

// ---------------------------------------------------------------- piles d'appels
// Déroulement sans aucune allocation (le fil lu est suspendu : il peut tenir le verrou de la mémoire).
int derouler(CONTEXT ctx, DWORD64 *adresses, int max)
{
    int n = 0;
    __try {
        while (n < max && ctx.Rip >= 0x10000) {
            adresses[n++] = ctx.Rip;
            DWORD64 base = 0;
            PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(ctx.Rip, &base, nullptr);
            if (!f) {                               // fonction feuille : l'adresse de retour est en haut de la pile
                ctx.Rip = *reinterpret_cast<DWORD64 *>(ctx.Rsp);
                ctx.Rsp += 8;
            } else {
                PVOID donnees = nullptr;
                DWORD64 cadre = 0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, ctx.Rip, f, &ctx, &donnees, &cadre, nullptr);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return n;
}

CRITICAL_SECTION g_verrouSymboles;
bool g_symboles = false;

std::string nomAdresse(DWORD64 a)
{
    EnterCriticalSection(&g_verrouSymboles);
    if (!g_symboles) {
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS |
                      SYMOPT_NO_PROMPTS);
        SymInitialize(GetCurrentProcess(), nullptr, TRUE);
        g_symboles = true;
    }
    char module[MAX_PATH] = "?";
    DWORD64 baseModule = 0;
    HMODULE h = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(a), &h)) {
        GetModuleFileNameA(h, module, MAX_PATH);
        baseModule = reinterpret_cast<DWORD64>(h);
    }
    const char *court = std::strrchr(module, '\\');
    court = court ? court + 1 : module;
    alignas(SYMBOL_INFO) char tampon[sizeof(SYMBOL_INFO) + 512] = {};
    auto *s = reinterpret_cast<SYMBOL_INFO *>(tampon);
    s->SizeOfStruct = sizeof(SYMBOL_INFO);
    s->MaxNameLen = 500;
    DWORD64 dep = 0;
    char ligne[900];
    if (SymFromAddr(GetCurrentProcess(), a, &dep, s)) {
        IMAGEHLP_LINE64 l = {};
        l.SizeOfStruct = sizeof l;
        DWORD col = 0;
        if (SymGetLineFromAddr64(GetCurrentProcess(), a, &col, &l)) {
            const char *f = std::strrchr(l.FileName, '\\');
            std::snprintf(ligne, sizeof ligne, "%s!%s+0x%llx (%s:%lu)", court, s->Name, dep, f ? f + 1 : l.FileName,
                          l.LineNumber);
        } else {
            std::snprintf(ligne, sizeof ligne, "%s!%s+0x%llx  [%s+0x%llx]", court, s->Name, dep, court, a - baseModule);
        }
    } else {
        std::snprintf(ligne, sizeof ligne, "%s+0x%llx", court, a - baseModule);
    }
    LeaveCriticalSection(&g_verrouSymboles);
    return ligne;
}

std::string nomFil(HANDLE fil)
{
    using Fn = HRESULT(WINAPI *)(HANDLE, PWSTR *);
    static const auto f = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetThreadDescription"));
    std::string nom;
    PWSTR d = nullptr;
    if (f && SUCCEEDED(f(fil, &d)) && d) {
        nom = utf8(d);
        LocalFree(d);
    }
    return nom;
}

void ecrirePile(DWORD tid, const std::string &nom, const DWORD64 *a, int n, const char *entete)
{
    std::string t = std::string(entete) + " fil " + std::to_string(tid);
    if (!nom.empty())
        t += " [" + nom + "]";
    for (int i = 0; i < n; ++i)
        t += "\n" + std::to_string(i) + "  " + nomAdresse(a[i]);
    ecrireLigne(Partie::Programme, Niveau::Plantage, t.c_str());
}

// ---------------------------------------------------------------- plantages
volatile LONG g_plante = 0;

LONG WINAPI surPlantage(EXCEPTION_POINTERS *e)
{
    if (InterlockedExchange(&g_plante, 1))
        return EXCEPTION_CONTINUE_SEARCH;
    const DWORD code = e->ExceptionRecord->ExceptionCode;
    const char *quoi = code == EXCEPTION_ACCESS_VIOLATION ? "accès mémoire interdit"
                       : code == EXCEPTION_STACK_OVERFLOW ? "pile pleine"
                       : code == EXCEPTION_INT_DIVIDE_BY_ZERO ? "division par zéro"
                       : code == 0xE06D7363 ? "exception C++ non attrapée"
                       : code == STATUS_HEAP_CORRUPTION ? "mémoire abîmée"
                                                        : "exception";
    ecrire(Niveau::Plantage, "PLANTAGE : %s (code %08lX) à %s", quoi, code,
           nomAdresse(reinterpret_cast<DWORD64>(e->ExceptionRecord->ExceptionAddress)).c_str());
    DWORD64 a[48];
    const int n = derouler(*e->ContextRecord, a, 48);
    ecrirePile(GetCurrentThreadId(), nomFil(GetCurrentThread()), a, n, "pile du fil qui a planté :");
    ecrirePiles("plantage");
    return EXCEPTION_CONTINUE_SEARCH;
}

void surFinBrutale(const char *quoi)
{
    if (InterlockedExchange(&g_plante, 1))
        return;
    ecrire(Niveau::Plantage, "PLANTAGE : %s", quoi);
    CONTEXT ctx;
    RtlCaptureContext(&ctx);
    DWORD64 a[48];
    const int n = derouler(ctx, a, 48);
    ecrirePile(GetCurrentThreadId(), nomFil(GetCurrentThread()), a, n, "pile :");
    ecrirePiles("fin brutale");
}

void surTerminate()
{
    std::string quoi = "exception C++ non attrapée";
    if (std::exception_ptr ep = std::current_exception()) {
        try {
            std::rethrow_exception(ep);
        } catch (const std::exception &x) {
            quoi += std::string(" : ") + x.what();
        } catch (...) {
        }
    }
    surFinBrutale(quoi.c_str());
    std::abort();
}

void surAbort(int)
{
    surFinBrutale("arrêt demandé (abort)");
}

void surPurecall()
{
    surFinBrutale("appel d'une fonction virtuelle pure");
    std::abort();
}

void surParametre(const wchar_t *, const wchar_t *, const wchar_t *, unsigned, uintptr_t)
{
    surFinBrutale("paramètre invalide donné à la bibliothèque C");
    std::abort();
}

// ---------------------------------------------------------------- le PC
std::string systeme()
{
    using RtlGetVersionFn = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
    if (auto f = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"))) {
        RTL_OSVERSIONINFOW v = {sizeof v};
        f(&v);
        char t[96];
        std::snprintf(t, sizeof t, "Windows %s (version %lu), x64",
                      v.dwMajorVersion == 10 && v.dwBuildNumber >= 22000 ? "11" : v.dwMajorVersion == 10 ? "10" : "?",
                      v.dwBuildNumber);
        return t;
    }
    return "Windows";
}

std::string langueWindows()
{
    wchar_t l[LOCALE_NAME_MAX_LENGTH] = {};
    GetUserDefaultLocaleName(l, LOCALE_NAME_MAX_LENGTH);
    std::string r = utf8(l);
    return r.substr(0, r.find('-'));
}

// Programme installé (désinstalleur à côté) ou compilé / copié ailleurs.
const char *installation()
{
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring d = exe;
    d = d.substr(0, d.find_last_of(L'\\'));
    return GetFileAttributesW((d + L"\\unins000.exe").c_str()) != INVALID_FILE_ATTRIBUTES ? "installé" : "compilé ou copié";
}

void ecrirePC()
{
    ecrire(Partie::Programme, Niveau::Info, "Démarrage de %s %s (%s, %s, langue %s)", utf8(g_logiciel).c_str(),
           g_version.c_str(), systeme().c_str(), installation(), langueWindows().c_str());
    if (g_partie != Partie::Programme)    // programmes à part : le PC est déjà décrit par le logiciel
        return;
    wchar_t cpu[256] = {};
    DWORD taille = sizeof cpu;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString",
                 RRF_RT_REG_SZ, nullptr, cpu, &taille);
    MEMORYSTATUSEX m = {sizeof m};
    GlobalMemoryStatusEx(&m);
    ecrire(Niveau::Info, "processeur : %s, %lu cœurs logiques ; mémoire : %.1f Go (%.1f Go libres) ; carte graphique : %s",
           utf8(cpu).c_str(), GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), m.ullTotalPhys / 1073741824.0,
           m.ullAvailPhys / 1073741824.0, cartesGraphiques().c_str());
}

} // namespace

void demarrer(const wchar_t *logiciel, const char *version, Partie partie)
{
    if (g_pret)
        return;
    InitializeCriticalSection(&g_verrou);
    InitializeCriticalSection(&g_verrouSymboles);
    preparerMots();
    g_logiciel = logiciel;
    g_partie = partie == Partie::Defaut ? Partie::Programme : partie;
    g_filPrincipal = GetCurrentThreadId();
    g_version = version ? version : "";
    wchar_t valeur[256] = {};
    g_detail = GetEnvironmentVariableW(L"PIXANE_DEPANNAGE", valeur, 8) && valeur[0] == L'1';
    // nom de l'utilisateur et du PC : jamais écrits
    for (const wchar_t *v : {L"USERNAME", L"COMPUTERNAME", L"USERDOMAIN"})
        if (GetEnvironmentVariableW(v, valeur, 256))
            proteger(utf8(valeur));
    wchar_t base[MAX_PATH] = {};
    if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH))
        return;
    g_dossier = std::wstring(base) + L"\\Pixane";
    CreateDirectoryW(g_dossier.c_str(), nullptr);
    g_dossier += L"\\logs";
    CreateDirectoryW(g_dossier.c_str(), nullptr);
    wchar_t essai[8] = {};
    if (GetEnvironmentVariableW(L"PIXANE_REGLAGES", essai, 8)) {   // essais : à part
        g_dossier += L"\\essais";
        CreateDirectoryW(g_dossier.c_str(), nullptr);
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    ouvrirFichierDuJour(t);
    g_pret = g_f != nullptr;
    SetUnhandledExceptionFilter(surPlantage);
    std::set_terminate(surTerminate);
    std::signal(SIGABRT, surAbort);
    _set_purecall_handler(surPurecall);
    _set_invalid_parameter_handler(surParametre);
    ecrirePC();
}

void arreter()
{
    ecrire(Partie::Programme, Niveau::Info, "Fermeture de %s", utf8(g_logiciel).c_str());
}

bool detail()
{
    return g_detail;
}

void detail(bool oui)
{
    g_detail = oui;
    SetEnvironmentVariableW(L"PIXANE_DEPANNAGE", oui ? L"1" : nullptr);   // pour les programmes lancés ensuite
    _wputenv_s(L"PIXANE_DEPANNAGE", oui ? L"1" : L"");
}

void ecrireV(Partie p, Niveau n, const char *format, va_list args)
{
    if (!g_pret || (n == Niveau::Detail && !g_detail))
        return;
    char tampon[8192];
    std::vsnprintf(tampon, sizeof tampon, format, args);
    ecrireLigne(p, n, tampon);
}

void ecrireV(Niveau n, const char *format, va_list args)
{
    ecrireV(Partie::Defaut, n, format, args);
}

void ecrire(Niveau n, const char *format, ...)
{
    va_list a;
    va_start(a, format);
    ecrireV(Partie::Defaut, n, format, a);
    va_end(a);
}

void ecrire(Partie p, Niveau n, const char *format, ...)
{
    va_list a;
    va_start(a, format);
    ecrireV(p, n, format, a);
    va_end(a);
}

const char *nomPartie(Partie p)
{
    switch (p) {
    case Partie::Programme: return "Program";
    case Partie::Projet: return "Project";
    case Partie::Exportation: return "Export";
    case Partie::IA: return "AI";
    case Partie::Assistant: return "Assistant";
    case Partie::MisesAJour: return "Update";
    case Partie::Medias: return "Media";
    case Partie::Defaut: break;
    }
    return "Program";
}

std::string filtrer(const std::string &texte)
{
    return utf8(filtrerLarge(large(texte)));
}

void proteger(const std::string &m)
{
    std::wstring w = large(m);
    while (!w.empty() && std::iswspace(w.back()))
        w.pop_back();
    while (!w.empty() && std::iswspace(w.front()))
        w.erase(0, 1);
    if (w.size() < 3)
        return;
    preparerMots();
    EnterCriticalSection(&g_verrouMots);
    if (std::find(g_mots.begin(), g_mots.end(), w) == g_mots.end()) {
        g_mots.push_back(w);
        std::sort(g_mots.begin(), g_mots.end(), [](const std::wstring &a, const std::wstring &b) { return a.size() > b.size(); });
    }
    LeaveCriticalSection(&g_verrouMots);
}

std::string pseudonyme(const char *sorte, const std::string &identite)
{
    unsigned char h[32] = {};
    BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char *>(identite.data())),
               ULONG(identite.size()), h, 32);
    char t[16];
    std::snprintf(t, sizeof t, "%02x%02x", h[0], h[1]);
    return std::string(sorte) + " #" + t;
}

std::string texteSysteme()
{
    return systeme();
}

std::string cartesGraphiques()
{
    std::string r;
    IDXGIFactory1 *fabrique = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&fabrique)))) {
        IDXGIAdapter1 *carte = nullptr;
        for (UINT i = 0; fabrique->EnumAdapters1(i, &carte) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 d;
            if (SUCCEEDED(carte->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
                char t[64];
                std::snprintf(t, sizeof t, " (%.1f Go)", d.DedicatedVideoMemory / 1073741824.0);
                r += (r.empty() ? "" : " ; ") + utf8(d.Description) + t;
            }
            carte->Release();
        }
        fabrique->Release();
    }
    return r.empty() ? "?" : r;
}

double memoireGo()
{
    MEMORYSTATUSEX m = {sizeof m};
    GlobalMemoryStatusEx(&m);
    return m.ullTotalPhys / 1073741824.0;
}

void ecrirePiles(const char *raison)
{
    if (!g_pret)
        return;
    ecrire(Niveau::Plantage, "piles de tous les fils (%s) :", raison);
    struct Fil {
        DWORD tid;
        std::string nom;
        DWORD64 a[40];
        int n = 0;
    };
    std::vector<DWORD> tids;
    HANDLE instantane = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te = {sizeof te};
    for (BOOL ok = Thread32First(instantane, &te); ok; ok = Thread32Next(instantane, &te))
        if (te.th32OwnerProcessID == GetCurrentProcessId() && te.th32ThreadID != GetCurrentThreadId())
            tids.push_back(te.th32ThreadID);
    CloseHandle(instantane);
    std::vector<Fil> fils(tids.size());                 // mémoire prise AVANT de suspendre les fils
    for (size_t i = 0; i < tids.size(); ++i) {
        Fil &f = fils[i];
        f.tid = tids[i];
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, FALSE, f.tid);
        if (!h)
            continue;
        if (SuspendThread(h) != DWORD(-1)) {
            CONTEXT ctx = {};
            ctx.ContextFlags = CONTEXT_FULL;
            if (GetThreadContext(h, &ctx))
                f.n = derouler(ctx, f.a, 40);
            ResumeThread(h);
        }
        f.nom = nomFil(h);
        CloseHandle(h);
    }
    // fils qui attendent sans lien avec Pixane (pool de Qt, Windows, réseau) : comptés, pas détaillés ; le fil
    // principal et tout fil qui passe par Pixane, MLT ou FFmpeg sont toujours écrits
    int calmes = 0;
    for (const Fil &f : fils) {
        bool nous = f.tid == g_filPrincipal || f.n == 0;
        for (int i = 0; i < f.n && !nous; ++i) {
            const std::string m = nomAdresse(f.a[i]);
            for (const char *module : {"Pixane", "pixane", "mlt", "av", "sw", "onnx", "whisper", "ggml", "lame", "dav1d", "rtaudio"})
                if (m.rfind(module, 0) == 0)
                    nous = true;
        }
        if (!nous) {
            ++calmes;
            continue;
        }
        ecrirePile(f.tid, f.nom, f.a, f.n, "-");
    }
    if (calmes)
        ecrire(Niveau::Plantage, "(%d autres fils, sans lien avec Pixane : non détaillés)", calmes);
}

std::wstring dossier()
{
    return g_dossier;
}

std::wstring fichier()
{
    return g_fichier;
}

Chrono::Chrono(const char *quoi, int seuilMs) : m_quoi(quoi), m_seuil(seuilMs), m_debut(GetTickCount64()) {}

Chrono::~Chrono()
{
    const unsigned long long ms = GetTickCount64() - m_debut;
    if (m_seuil == 0)
        ecrire(Niveau::Info, "%s : %.2f s", m_quoi.c_str(), ms / 1000.0);
    else if (ms > unsigned(m_seuil))
        ecrire(Niveau::Attention, "%s : %.2f s (long)", m_quoi.c_str(), ms / 1000.0);
}

} // namespace jb
