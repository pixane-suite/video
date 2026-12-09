// Journal de bord de la Suite Pixane (même fichier dans Pixane Video et Pixane Motion) : ce que fait le logiciel, ses
// avertissements et ses erreurs, et en cas de plantage ou de fenêtre figée, où en était chaque fil d'exécution.
// Un fichier par logiciel et par jour dans %LOCALAPPDATA%\Pixane\logs (essais : logs\essais), gardé 14 jours.
// Rien n'est envoyé nulle part. Sans Qt : utilisable aussi par les programmes à part (exportation, IA).
#pragma once

#include <cstdarg>
#include <string>

namespace jb {

enum class Niveau { Detail, Info, Attention, Erreur, Plantage };

// À appeler au tout début de main() : ouvre le fichier du jour, efface les anciens, écrit le PC utilisé et installe la
// capture des plantages. « logiciel » : nom court du fichier (ex. « Pixane Video », « pixane-export »).
void demarrer(const wchar_t *logiciel, const char *version);
void arreter();                                 // fin normale (écrit « fermeture »)

void ecrire(Niveau n, const char *format, ...); // texte UTF-8, comme printf
void ecrireV(Niveau n, const char *format, va_list args);
#define JB_INFO(...) ::jb::ecrire(::jb::Niveau::Info, __VA_ARGS__)
#define JB_ATTENTION(...) ::jb::ecrire(::jb::Niveau::Attention, __VA_ARGS__)
#define JB_ERREUR(...) ::jb::ecrire(::jb::Niveau::Erreur, __VA_ARGS__)

// Écrit la pile d'appels de chaque fil (fenêtre figée, attente trop longue).
void ecrirePiles(const char *raison);

std::wstring dossier();                          // dossier des journaux
std::wstring fichier();                          // journal du jour de ce logiciel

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
