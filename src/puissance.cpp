#include "puissance.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <atomic>
#include <chrono>
#include <map>
#include <thread>
#include <vector>

#include <windows.h>
#include <tlhelp32.h>

namespace {
// les mêmes valeurs que NIVEAUX dans gardien_moteur.py
constexpr DWORD PART_MINIMUM = 40;                      // % du processeur
constexpr int MARCHE_MS = 60, PAUSE_MS = 140;           // carte graphique : calcule, souffle

QString fichier()
{
    if (const QString e = qEnvironmentVariable("PIXANE_ESSAI_PUISSANCE"); !e.isEmpty()) // essais : jamais le vrai réglage
        return e;
    return QDir::fromNativeSeparators(qEnvironmentVariable("LOCALAPPDATA")) + QStringLiteral("/Pixane/moteur/puissance");
}

struct Suivi {
    HANDLE p = nullptr, travail = nullptr;
    QString niveau;                                     // déjà appliqué
    quint64 temps = 0;                                  // processeur utilisé (100 ns)
    bool actif = false;
};

quint64 tempsProcesseur(HANDLE p)
{
    FILETIME a, b, c, d;
    if (!GetProcessTimes(p, &a, &b, &c, &d))
        return 0;
    auto n = [](const FILETIME &f) { return (quint64(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return n(c) + n(d);
}

void regler(Suivi &s, const QString &niveau)
{
    if (s.niveau == niveau)
        return;
    s.niveau = niveau;
    SetPriorityClass(s.p, niveau == QLatin1String("maximum") ? NORMAL_PRIORITY_CLASS : BELOW_NORMAL_PRIORITY_CLASS);
    if (s.travail) {
        JOBOBJECT_CPU_RATE_CONTROL_INFORMATION r{};
        if (niveau == QLatin1String("minimum")) {
            r.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
            r.CpuRate = PART_MINIMUM * 100;
        }
        SetInformationJobObject(s.travail, JobObjectCpuRateControlInformation, &r, sizeof r);
    }
}

// Les pixane-ia.exe lancés par ce programme (sous-titres, détourage, effacement…), quel que soit l'endroit du code
void trouver(std::map<DWORD, Suivi> &suivis)
{
    const HANDLE inst = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (inst == INVALID_HANDLE_VALUE)
        return;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(inst, &e); ok; ok = Process32NextW(inst, &e)) {
        if (e.th32ParentProcessID != GetCurrentProcessId() || _wcsicmp(e.szExeFile, L"pixane-ia.exe") || suivis.count(e.th32ProcessID))
            continue;
        Suivi s;
        s.p = OpenProcess(PROCESS_SUSPEND_RESUME | PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE
                              | PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, e.th32ProcessID);
        if (!s.p)
            continue;
        // Pixane Video coupé pendant une pause : Windows arrête aussi le calcul (sinon il resterait en pause pour toujours)
        s.travail = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION i{};
        i.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (s.travail && (!SetInformationJobObject(s.travail, JobObjectExtendedLimitInformation, &i, sizeof i)
                          || !AssignProcessToJobObject(s.travail, s.p))) {
            CloseHandle(s.travail);
            s.travail = nullptr;
        }
        s.temps = tempsProcesseur(s.p);
        suivis.emplace(e.th32ProcessID, s);
    }
    CloseHandle(inst);
}

void surveiller()
{
    using Fonction = LONG(NTAPI *)(HANDLE);
    const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    const auto suspendre = reinterpret_cast<Fonction>(GetProcAddress(nt, "NtSuspendProcess"));
    const auto reprendre = reinterpret_cast<Fonction>(GetProcAddress(nt, "NtResumeProcess"));
    std::map<DWORD, Suivi> suivis;
    ULONGLONG controle = 0;
    QString niveau;
    for (;;) {
        const ULONGLONG t = GetTickCount64();
        if (t - controle >= 1000) {
            trouver(suivis);
            niveau = puissance::choix();
            if (niveau == QLatin1String("auto"))
                niveau = puissance::conseille();
            for (auto it = suivis.begin(); it != suivis.end();) {
                Suivi &s = it->second;
                if (WaitForSingleObject(s.p, 0) == WAIT_OBJECT_0) {
                    if (s.travail)
                        CloseHandle(s.travail);
                    CloseHandle(s.p);
                    it = suivis.erase(it);
                    continue;
                }
                regler(s, niveau);
                const quint64 n = tempsProcesseur(s.p);
                s.actif = n - s.temps > (t - controle) * 500; // plus de 5 % d'un cœur : il calcule
                s.temps = n;
                ++it;
            }
            controle = t;
        }
        bool pauses = false;
        if (niveau == QLatin1String("minimum") && suspendre && reprendre)
            for (const auto &[pid, s] : suivis)
                pauses |= s.actif && s.travail;
        if (!pauses) {
            Sleep(suivis.empty() ? 1000 : 200);
            continue;
        }
        Sleep(MARCHE_MS);
        std::vector<HANDLE> arretes;
        for (const auto &[pid, s] : suivis)
            if (s.actif && s.travail && suspendre(s.p) >= 0)
                arretes.push_back(s.p);
        Sleep(PAUSE_MS);
        for (HANDLE p : arretes)
            reprendre(p);
    }
}
} // namespace

namespace puissance {
QString choix()
{
    QFile f(fichier());
    const QString v = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
    return v == QLatin1String("minimum") || v == QLatin1String("normal") || v == QLatin1String("maximum") ? v : QStringLiteral("auto");
}

void regler(const QString &niveau)
{
    if (niveau == choix())
        return;
    QDir().mkpath(QFileInfo(fichier()).absolutePath());
    QFile f(fichier());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(niveau.toUtf8());
}

QString conseille()
{
    SYSTEM_INFO i;
    GetSystemInfo(&i);
    return i.dwNumberOfProcessors <= 4 ? QStringLiteral("minimum") : QStringLiteral("normal");
}

void demarrer()
{
    static std::atomic_bool deja = false;
    if (!deja.exchange(true))
        std::thread(surveiller).detach();
}
}
