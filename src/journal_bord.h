// Journal de fonctionnement de la Suite Pixane (même fichier dans Pixane Video et Pixane Motion ; journal_bord.py de
// Pixane Photo suit les mêmes règles). Un fichier par logiciel et par jour dans %LOCALAPPDATA%\Pixane\logs (essais :
// logs\essais), gardé 60 jours et 50 Mo au plus : les plus anciens jours partent seuls.
// L'essentiel est toujours noté (démarrage, fermeture, mises à jour, messages d'erreur, plantages) ; le détail technique
// seulement en mode dépannage (case de la fenêtre du journal), qui s'arrête à la fermeture du logiciel.
// Rien de personnel, même dans le fichier : chaque ligne passe par un filtre (chemins, adresses, noms entre guillemets,
// nom de l'utilisateur et du PC remplacés par <chemin>, <adresse>, <nom>). Rien n'est envoyé nulle part.
// Sans Qt : utilisable aussi par les programmes à part (exportation, IA).
#pragma once

#include <cstdarg>
#include <string>

namespace jb {

// Sorte de ligne. Dans le fichier : Info, Error ou Detail (Attention est écrit en Info, Plantage en Error).
enum class Niveau { Detail, Info, Attention, Erreur, Plantage };

// Partie du programme d'où vient une ligne (nom écrit dans le fichier : ne jamais renommer).
enum class Partie { Programme, Projet, Exportation, IA, Assistant, MisesAJour, Medias, Defaut };

// À appeler au tout début de main() : ouvre le fichier du jour, efface les anciens, écrit la première ligne (version,
// système, langue) et installe la capture des plantages. « logiciel » : nom court du fichier (ex. « Pixane Video »,
// « pixane-export ») ; « partie » : partie des lignes écrites sans partie précise.
// Les programmes à part lancés en mode dépannage notent aussi le détail (variable PIXANE_DEPANNAGE).
void demarrer(const wchar_t *logiciel, const char *version, Partie partie = Partie::Programme);
void arreter();                                 // fin normale (écrit « fermeture »)

void ecrire(Niveau n, const char *format, ...); // texte UTF-8, comme printf
void ecrireV(Niveau n, const char *format, va_list args);
void ecrire(Partie p, Niveau n, const char *format, ...);
void ecrireV(Partie p, Niveau n, const char *format, va_list args);
#define JB_INFO(...) ::jb::ecrire(::jb::Niveau::Info, __VA_ARGS__)
#define JB_ATTENTION(...) ::jb::ecrire(::jb::Niveau::Attention, __VA_ARGS__)
#define JB_ERREUR(...) ::jb::ecrire(::jb::Niveau::Erreur, __VA_ARGS__)
#define JB_DETAIL(...) do { if (::jb::detail()) ::jb::ecrire(::jb::Niveau::Detail, __VA_ARGS__); } while (0)

// Mode dépannage : le détail technique est noté aussi. Jamais enregistré (repart éteint au démarrage du logiciel) ;
// transmis aux programmes lancés ensuite (exportation, IA) par la variable PIXANE_DEPANNAGE.
bool detail();
void detail(bool oui);

// Écrit la pile d'appels de chaque fil (fenêtre figée, attente trop longue).
void ecrirePiles(const char *raison);

std::wstring dossier();                          // dossier des journaux
std::wstring fichier();                          // journal du jour de ce logiciel

// Filtre « rien de personnel » (texte UTF-8) : chemins → <chemin> ; adresses web, e-mail, IPv4, IPv6 → <adresse> ;
// texte entre guillemets et noms de fichiers entre apostrophes → <nom> ; noms protégés → <nom>.
std::string filtrer(const std::string &texte);
void proteger(const std::string &mot);           // nom à ne jamais écrire (3 caractères au moins)
// Repère anonyme et stable : « projet #3fa2 » (empreinte SHA-256 de l'identifiant : impossible de retrouver le nom).
std::string pseudonyme(const char *sorte, const std::string &identite);

// Ligne du fichier : « 2026-12-16 10:22:33.123<tab>Programme<tab>Info<tab>texte ».
const char *nomPartie(Partie p);
constexpr int JOURS_GARDES = 60;
constexpr long long TAILLE_MAX = 50LL * 1024 * 1024;

// Pour les rapports : système (« Windows 11 (version 26300) »), cartes graphiques, mémoire du PC.
std::string texteSysteme();
std::string cartesGraphiques();
double memoireGo();

// Mesure une durée : écrite si elle dépasse « seuilMs » (ou toujours, avec seuilMs = 0).
class Chrono
{
public:
    Chrono(const char *quoi, int seuilMs = 0);
    ~Chrono();

private:
    std::string m_quoi;
    int m_seuil;
    unsigned long long m_debut;
};

} // namespace jb
