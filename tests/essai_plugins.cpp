// essai_plugins <fichier .vst3 / .clap> : décrit les effets du fichier, puis pour chacun : création, paramètres, son
// traité (niveau avant / après), état enregistré puis relu.
#include "../src/hote_son.h"

#include <cmath>
#include <cstdio>
#include <vector>

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::printf("usage : essai_plugins <fichier> [nombre max]\n");
        return 1;
    }
    std::string err;
    const auto l = hoteson::decrire(argv[1], &err);
    std::printf("%zu effet(s) %s\n", l.size(), err.c_str());
    const size_t maxi = argc > 2 ? size_t(std::atoi(argv[2])) : 3;
    int erreurs = 0;
    for (size_t k = 0; k < l.size() && k < maxi; ++k) {
        const auto &d = l[k];
        std::printf("- %s | %s | %s | %s\n", d.nom.c_str(), d.editeur.c_str(), d.categorie.c_str(), d.id.c_str());
        auto i = hoteson::Instance::creer(d.genre, d.chemin, d.id, 48000, 2, 4096, &err);
        if (!i) {
            std::printf("  ERREUR creation : %s\n", err.c_str());
            ++erreurs;
            continue;
        }
        const auto p = i->parametres();
        std::printf("  %zu parametre(s), fenetre : %s\n", p.size(), i->aFenetre() ? "oui" : "non");
        for (size_t j = 0; j < p.size() && j < 4; ++j)
            std::printf("    %s = %.3f (%s %s)\n", p[j].nom.c_str(), p[j].valeur, i->texte(p[j].id, p[j].valeur).c_str(),
                        p[j].unite.c_str());
        auto niveau = [&] {
            std::vector<float> x(2 * 2048);
            double s = 0;
            for (int bloc = 0; bloc < 10; ++bloc) {
                for (int n = 0; n < 2048; ++n)
                    x[2 * n] = x[2 * n + 1] = 0.25f * float(std::sin((bloc * 2048 + n) * 2 * 3.14159265 * 440 / 48000));
                i->traiter(x.data(), 2048, 2);
                if (bloc >= 5)
                    for (float v : x)
                        s += double(v) * v;
            }
            return std::sqrt(s / (5.0 * 2 * 2048));
        };
        const double avant = niveau();
        const std::string etat = i->etat();
        if (!p.empty()) // premier paramètre au plus bas : le son doit changer pour un gain
            i->reglerParametre(p[0].id, 0.0);
        const double apres = niveau();
        const std::string etat2 = i->etat();
        std::printf("  niveau %.4f -> %.4f (premier parametre a 0) ; etat %zu octets\n", avant, apres, etat.size());
        auto j = hoteson::Instance::creer(d.genre, d.chemin, d.id, 48000, 2, 4096, &err);
        const bool relu = j && j->chargerEtat(etat2);
        double v = -1;
        if (j && !p.empty())
            for (const auto &q : j->parametres())
                if (q.id == p[0].id)
                    v = q.valeur;
        std::printf("  etat relu : %s, premier parametre = %.3f\n", relu ? "oui" : "NON", v);
        i->reprendre();
    }
    std::printf(erreurs ? "ECHEC\n" : "FINI\n");
    return erreurs;
}
