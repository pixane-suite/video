#include "multicam.h"

#include "son_calcul.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace multicam {

namespace {

// attaques : montée du son (en échelle logarithmique, pour que les sons faibles comptent aussi), moyenne retirée
std::vector<float> attaques(const QByteArray &pics)
{
    const int n = int(pics.size());
    std::vector<float> e(size_t(std::max(0, n)), 0.0f);
    float avant = 0;
    for (int i = 0; i < n; ++i) {
        const float x = std::log1p(float(uint8_t(pics[i])));
        e[size_t(i)] = i > 0 ? std::max(0.0f, x - avant) : 0.0f;
        avant = x;
    }
    double m = 0;
    for (float v : e)
        m += v;
    m /= std::max<size_t>(1, e.size());
    for (float &v : e)
        v -= float(m);
    return e;
}

} // namespace

Calage caler(const QByteArray &reference, const QByteArray &prise)
{
    Calage r;
    if (reference.size() < 200 || prise.size() < 200)
        return r;
    const std::vector<float> a = attaques(reference), b = attaques(prise);
    size_t n = 1;
    while (n < a.size() + b.size())
        n <<= 1;
    std::vector<std::complex<float>> tournants(n / 2);
    for (size_t k = 0; k < n / 2; ++k)
        tournants[k] = std::polar(1.0f, float(-2 * 3.14159265358979 * double(k) / double(n)));
    std::vector<std::complex<float>> fa(n), fb(n);
    for (size_t i = 0; i < a.size(); ++i)
        fa[i] = a[i];
    for (size_t i = 0; i < b.size(); ++i)
        fb[i] = b[i];
    son::fft(fa, tournants, false);
    son::fft(fb, tournants, false);
    for (size_t i = 0; i < n; ++i)
        fa[i] *= std::conj(fb[i]);
    son::fft(fa, tournants, true);
    // décalages possibles : la prise commence entre -taille(prise) et +taille(référence)
    auto valeur = [&](long long d) { return fa[size_t(d >= 0 ? d : (long long)n + d)].real(); };
    // un accord n'a de sens que si les deux sons se recouvrent assez (au moins 2 s)
    const long long dMin = -(long long)b.size() + 200, dMax = (long long)a.size() - 200;
    long long meilleur = 0;
    float haut = -1e30f;
    double somme = 0, somme2 = 0;
    long long compte = 0;
    for (long long d = dMin; d <= dMax; ++d) {
        const float v = valeur(d);
        somme += v;
        somme2 += double(v) * v;
        ++compte;
        if (v > haut) {
            haut = v;
            meilleur = d;
        }
    }
    if (compte < 2)
        return r;
    // le meilleur accord comparé au deuxième (loin du premier) et à la dispersion
    float second = -1e30f;
    for (long long d = dMin; d <= dMax; ++d)
        if (std::llabs(d - meilleur) > 50)
            second = std::max(second, valeur(d));
    const double moyenne = somme / double(compte);
    const double ecart = std::sqrt(std::max(1e-12, somme2 / double(compte) - moyenne * moyenne));
    r.decalage = int(meilleur);
    const double z = (haut - moyenne) / ecart, z2 = (second - moyenne) / ecart;
    r.confiance = z2 > 0 ? std::min(z, 3 * z / z2) : z; // un second pic presque aussi haut : peu sûr
    return r;
}

} // namespace multicam
