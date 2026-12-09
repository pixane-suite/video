#include "journal_bord.h"

#include <windows.h>
#include <dbghelp.h>
#include <dxgi.h>
#include <tlhelp32.h>

#include <csignal>
#include <cstdio>
#include <cstring>
#include <eh.h>
#include <algorithm>
#include <exception>
#include <vector>

#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "dxgi.lib")

namespace jb {

namespace {

CRITICAL_SECTION g_verrou;
bool g_pret = false;
FILE *g_f = nullptr;
std::wstring g_dossier, g_fichier, g_logiciel;
std::string g_version;
int g_jour = -1;
DWORD g_filPrincipal = 0;
// même message répété : écrit une fois, puis le nombre de répétitions
std::string g_dernier;
int g_repetitions = 0;
const int JOURS_GARDES = 14;
const int VIDAGES_GARDES = 6;

std::string utf8(const std::wstring &w)
{
    if (w.empty())
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

const char *nomNiveau(Niveau n)
{
    switch (n) {
    case Niveau::Detail: return "détail   ";
    case Niveau::Info: return "info     ";
    case Niveau::Attention: return "ATTENTION";
    case Niveau::Erreur: return "ERREUR   ";
    case Niveau::Plantage: return "PLANTAGE ";
    }
    return "";
}

void ouvrirFichierDuJour(const SYSTEMTIME &t)
{
    if (g_f)
        std::fclose(g_f);
    wchar_t nom[64];
    swprintf_s(nom, L"-%04d-%02d-%02d.log", t.wYear, t.wMonth, t.wDay);
    g_fichier = g_dossier + L"\\" + g_logiciel + nom;
    g_f = _wfsopen(g_fichier.c_str(), L"ab", _SH_DENYNO);   // lisible pendant que le logiciel écrit
    g_jour = t.wDay;
}

void ecrireLigne(Niveau n, const char *texte)
{
    if (!g_pret)
        return;
    EnterCriticalSection(&g_verrou);
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (t.wDay != g_jour)
        ouvrirFichierDuJour(t);
    if (g_f) {
        if (n != Niveau::Plantage && g_dernier == texte && g_repetitions < 100000) {
            ++g_repetitions;
        } else {
            if (g_repetitions > 0)
                std::fprintf(g_f, "%02d:%02d:%02d.%03d                    (message précédent répété %d fois)\r\n",
                             t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, g_repetitions);
            g_repetitions = 0;
            g_dernier = texte;
            std::fprintf(g_f, "%02d:%02d:%02d.%03d %5lu %5lu %s %s\r\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
                         GetCurrentProcessId(), GetCurrentThreadId(), nomNiveau(n), texte);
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
        t += " « " + nom + " »";
    for (int i = 0; i < n; ++i)
        t += "\r\n                       " + std::to_string(i) + "  " + nomAdresse(a[i]);
    ecrireLigne(Niveau::Plantage, t.c_str());
}

// ---------------------------------------------------------------- plantages
std::wstring nomVidage()
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t nom[64];
    swprintf_s(nom, L"-%04d%02d%02d-%02d%02d%02d.dmp", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return g_dossier + L"\\" + g_logiciel + nom;
}

void ecrireVidage(EXCEPTION_POINTERS *e)
{
    const std::wstring chemin = nomVidage();
    HANDLE f = CreateFileW(chemin.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    MINIDUMP_EXCEPTION_INFORMATION mei = {GetCurrentThreadId(), e, FALSE};
    const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f,
                                      MINIDUMP_TYPE(MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules),
                                      e ? &mei : nullptr, nullptr, nullptr);
    CloseHandle(f);
    if (ok)
        ecrire(Niveau::Plantage, "vidage pour l'analyse : %s", utf8(chemin).c_str());
}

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
    ecrireVidage(e);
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
    ecrireVidage(nullptr);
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
void ecrirePC()
{
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    ecrire(Niveau::Info, "==== démarrage de %s %s (%s)", utf8(g_logiciel).c_str(), g_version.c_str(), utf8(exe).c_str());
    using RtlGetVersionFn = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
    if (auto f = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"))) {
        RTL_OSVERSIONINFOW v = {sizeof v};
        f(&v);
        ecrire(Niveau::Info, "Windows %s (version %lu)",
               v.dwMajorVersion == 10 && v.dwBuildNumber >= 22000 ? "11" : v.dwMajorVersion == 10 ? "10" : "?",
               v.dwBuildNumber);
    }
    wchar_t cpu[256] = {};
    DWORD taille = sizeof cpu;
    RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString",
                 RRF_RT_REG_SZ, nullptr, cpu, &taille);
    MEMORYSTATUSEX m = {sizeof m};
    GlobalMemoryStatusEx(&m);
    ecrire(Niveau::Info, "processeur : %s, %lu cœurs logiques ; mémoire : %.1f Go (%.1f Go libres)", utf8(cpu).c_str(),
           GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), m.ullTotalPhys / 1073741824.0, m.ullAvailPhys / 1073741824.0);
    IDXGIFactory1 *fabrique = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&fabrique)))) {
        IDXGIAdapter1 *carte = nullptr;
        for (UINT i = 0; fabrique->EnumAdapters1(i, &carte) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 d;
            if (SUCCEEDED(carte->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                ecrire(Niveau::Info, "carte graphique : %s, %.1f Go", utf8(d.Description).c_str(),
                       d.DedicatedVideoMemory / 1073741824.0);
            carte->Release();
        }
        fabrique->Release();
    }
}

void nettoyer()
{
    FILETIME maintenant;
    GetSystemTimeAsFileTime(&maintenant);
    const ULONGLONG limite = (ULONGLONG(maintenant.dwHighDateTime) << 32 | maintenant.dwLowDateTime) -
                             ULONGLONG(JOURS_GARDES) * 24 * 3600 * 10000000ULL;
    std::vector<std::pair<ULONGLONG, std::wstring>> vidages;
    for (const wchar_t *motif : {L"\\*.log", L"\\*.dmp"}) {
        WIN32_FIND_DATAW d;
        HANDLE h = FindFirstFileW((g_dossier + motif).c_str(), &d);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            const ULONGLONG t = ULONGLONG(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime;
            const std::wstring chemin = g_dossier + L"\\" + d.cFileName;
            if (t < limite)
                DeleteFileW(chemin.c_str());
            else if (motif[3] == L'd')
                vidages.push_back({t, chemin});
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    // les vidages sont gros : seulement les plus récents
    std::sort(vidages.begin(), vidages.end());
    for (size_t i = 0; i + VIDAGES_GARDES < vidages.size(); ++i)
        DeleteFileW(vidages[i].second.c_str());
}

} // namespace

void demarrer(const wchar_t *logiciel, const char *version)
{
    if (g_pret)
        return;
    InitializeCriticalSection(&g_verrou);
    InitializeCriticalSection(&g_verrouSymboles);
    g_logiciel = logiciel;
    g_filPrincipal = GetCurrentThreadId();
    g_version = version ? version : "";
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
    nettoyer();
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
    ecrire(Niveau::Info, "==== fermeture normale");
}

void ecrireV(Niveau n, const char *format, va_list args)
{
    if (!g_pret)
        return;
    char tampon[4096];
    std::vsnprintf(tampon, sizeof tampon, format, args);
    ecrireLigne(n, tampon);
}

void ecrire(Niveau n, const char *format, ...)
{
    va_list a;
    va_start(a, format);
    ecrireV(n, format, a);
    va_end(a);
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
            for (const char *module : {"Pixane", "pixane", "mlt", "av", "sw", "onnx", "whisper", "ggml", "lame", "dav1d"})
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
