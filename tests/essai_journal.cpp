// Essais du journal de fonctionnement (journal_bord.*) : filtre « rien de personnel », repère anonyme, une ligne par
// entrée, 60 jours et 50 Mo, mode dépannage. Exemples neutres seulement. Usage : essai_journal.exe (0 erreur attendue)
#include "../src/journal_bord.h"

#include <windows.h>

#include <cstdio>
#include <fstream>
#include <regex>
#include <string>

namespace {
int erreurs = 0;

void egal(const std::string &obtenu, const std::string &attendu, const char *quoi)
{
    if (obtenu != attendu) {
        ++erreurs;
        std::printf("ERREUR %s\n  obtenu  : %s\n  attendu : %s\n", quoi, obtenu.c_str(), attendu.c_str());
    }
}

void filtre(const char *texte, const char *attendu)
{
    egal(jb::filtrer(texte), attendu, texte);
}

void garde(const char *texte)
{
    egal(jb::filtrer(texte), texte, texte);
}
} // namespace

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    // chemins
    filtre("Accès refusé : D:\\Photos\\Artiste Exemple\\concert.jpg", "Accès refusé : <chemin>");
    filtre("Could not find file 'C:\\Comptes\\utilisateur\\Documents\\notes secrètes.txt'.", "Could not find file '<chemin>'.");
    filtre("Dossier « /media/Artiste Exemple/2024 » introuvable", "Dossier «<chemin>» introuvable");
    filtre("No such file /home/utilisateur/films/a.mkv", "No such file <chemin>");
    filtre("Partage \\\\nas\\musique\\album inaccessible", "Partage <chemin>");
    filtre("ouvrir C:/Montages/vacances.pixvid.", "ouvrir <chemin>.");
    // adresses
    filtre("sftp://serveur-test/media/x refusé", "<adresse> refusé");
    filtre("Connexion à 192.168.0.10:22 refusée", "Connexion à <adresse>:22 refusée");
    filtre("Écrire à admin@exemple.be", "Écrire à <adresse>");
    filtre("Connexion à fe80::1c2d:3e4f:5a6b:7c8d%12 refusée", "Connexion à <adresse> refusée");
    filtre("Serveur 2001:db8:85a3:0:0:8a2e:370:7334 joint", "Serveur <adresse> joint");
    filtre("page https://exemple.org/a?b=1 ouverte", "page <adresse> ouverte");
    // noms
    filtre("Le fichier « photo vacances.jpg » existe déjà", "Le fichier «<nom>» existe déjà");
    filtre("Titre “Anniversaire 2026” ajouté", "Titre “<nom>” ajouté");
    filtre("Access to the path 'budget.xlsx' is denied.", "Access to the path '<nom>' is denied.");
    filtre("Message affiché [Exporter] : Impossible d'écrire \"Vacances en famille\"", "Message affiché [Exporter] : Impossible d'écrire \"<nom>\"");
    // rien à enlever
    garde("F5 / F6 : 3/4 copiés à 12 Mo/s, TCP/IP");
    garde("Démarrage de Pixane Video 0.25.0 (Windows 11 (version 26300), x64, installé, langue fr)");
    garde("Terminé en 10:00:00");
    garde("la fenêtre répond de nouveau, après 2.5 s sans réponse");
    garde("exportation : début (.mp4 ; vcodec=h264_nvenc acodec=aac)");
    garde("Pixane Video.exe!Fenetre::exporter+0x1f (fenetre.cpp:123)");
    garde("carte graphique : NVIDIA GeForce RTX 3060 Ti (8.0 Go), pilote 32.0.15.6094");
    garde("l'exportation de l'image a échoué");
    // noms protégés (utilisateur, PC)
    jb::proteger("Utilisateur");
    jb::proteger("PC-ESSAI");
    jb::proteger("ab");
    egal(jb::filtrer("Ouvert par utilisateur sur PC-ESSAI"), "Ouvert par <nom> sur <nom>", "mots protégés");
    egal(jb::filtrer("utilisateurs ab"), "utilisateurs ab", "mots partiels ou courts");
    // repère anonyme
    const std::string a = jb::pseudonyme("projet", "d:/montages/essai.pixvid");
    egal(a, jb::pseudonyme("projet", "d:/montages/essai.pixvid"), "repère stable");
    if (a == jb::pseudonyme("projet", "autre") || !std::regex_match(a, std::regex("^projet #[0-9a-f]{4}$"))) {
        ++erreurs;
        std::printf("ERREUR repère anonyme : %s\n", a.c_str());
    }

    // journal dans un dossier d'essai : PIXANE_REGLAGES → logs\essais
    SetEnvironmentVariableW(L"PIXANE_REGLAGES", L"essai-journal");
    SetEnvironmentVariableW(L"PIXANE_DEPANNAGE", nullptr);
    wchar_t base[MAX_PATH];
    GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    const std::wstring dossier = std::wstring(base) + L"\\Pixane\\logs\\essais";
    CreateDirectoryW((std::wstring(base) + L"\\Pixane\\logs").c_str(), nullptr);
    CreateDirectoryW(dossier.c_str(), nullptr);
    // vieux jours : 61 jours effacé, 59 gardé ; un ancien .dmp effacé
    SYSTEMTIME t;
    GetLocalTime(&t);
    auto jour = [&](int recul) {
        FILETIME ft;
        SystemTimeToFileTime(&t, &ft);
        ULARGE_INTEGER u{ft.dwLowDateTime, ft.dwHighDateTime};
        u.QuadPart -= ULONGLONG(recul) * 24 * 3600 * 10000000ULL;
        ft = {u.LowPart, u.HighPart};
        SYSTEMTIME s;
        FileTimeToSystemTime(&ft, &s);
        wchar_t n[80];
        swprintf_s(n, L"\\essai-journal-%04d-%02d-%02d.log", s.wYear, s.wMonth, s.wDay);
        return dossier + n;
    };
    for (int r : {59, 60, 200})
        std::ofstream(jour(r)) << "x\n";
    std::ofstream(dossier + L"\\ancien.dmp") << "x";
    jb::demarrer(L"essai-journal", "0.0.0");
    if (GetFileAttributesW(jour(59).c_str()) == INVALID_FILE_ATTRIBUTES || GetFileAttributesW(jour(60).c_str()) != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(jour(200).c_str()) != INVALID_FILE_ATTRIBUTES || GetFileAttributesW((dossier + L"\\ancien.dmp").c_str()) != INVALID_FILE_ATTRIBUTES) {
        ++erreurs;
        std::printf("ERREUR nettoyage : 60 jours gardés, plus vieux effacés, .dmp effacés\n");
    }
    jb::ecrire(jb::Partie::Exportation, jb::Niveau::Erreur, "échec sur C:\\Comptes\\x\\film.mp4\nligne deux");
    JB_DETAIL("détail caché");
    jb::detail(true);
    JB_DETAIL("détail noté");
    jb::detail(false);
    std::ifstream f(jb::fichier());
    std::string ligne, tout;
    int n = 0;
    while (std::getline(f, ligne)) {
        tout += ligne + "\n";
        ++n;
    }
    if (tout.find("\tExport\tError\téchec sur <chemin> ") == std::string::npos || tout.find("ligne deux") == std::string::npos) {
        ++erreurs;
        std::printf("ERREUR ligne d'erreur :\n%s\n", tout.c_str());
    }
    if (tout.find("détail caché") != std::string::npos || tout.find("\tDetail\tdétail noté") == std::string::npos) {
        ++erreurs;
        std::printf("ERREUR mode dépannage\n");
    }
    if (tout.find("\\x") != std::string::npos || tout.find("film.mp4") != std::string::npos) {
        ++erreurs;
        std::printf("ERREUR nom resté dans le fichier\n");
    }
    jb::arreter();
    std::printf("%d lignes écrites ; %d erreur(s)\n", n, erreurs);
    return erreurs ? 1 : 0;
}
