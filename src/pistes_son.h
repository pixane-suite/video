// Pistes de son d'un fichier (5.1, stéréo, langues…) et canaux d'un son à plus de deux canaux.
// « Référence » d'un son : le chemin du fichier, suivi du rang de la piste quand ce n'est pas la première. Les modules qui
// écoutent un fichier (formes d'onde, volume, rythme, séparation…) reçoivent cette référence.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Mlt {
class Producer;
class Profile;
class Properties;
} // namespace Mlt

namespace pistesson {

struct Piste {
    int canaux = 0;
    QString codec, langue, titre;
};

QVector<Piste> lire(Mlt::Properties &p);                   // fichier déjà ouvert par MLT
void noter(const QString &chemin, const QVector<Piste> &l); // pour ne pas rouvrir le fichier
QVector<Piste> de(const QString &chemin);                  // gardées en mémoire
int canaux(const QString &chemin, int piste);              // canaux de cette piste, 0 si inconnue
QString format(int canaux);                                // « 5.1 », « stéréo », « mono »…
QString nom(const Piste &p);                               // « 5.1 · AC3 · français »
QString resume(const QVector<Piste> &l);                   // « 5.1 + stéréo », « 2 sons » ; vide : une seule piste stéréo ou mono
QStringList nomsCanaux(int canaux, bool courts = false);   // « Avant gauche », ou « Av. G »

QString reference(const QString &chemin, int piste);
QString fichier(const QString &reference);
int piste(const QString &reference);
QString empreinte(const QString &reference);               // nom de fichier de travail
void choisir(Mlt::Producer &p, int piste);                 // la piste lue par ce lecteur (rien à faire pour la première)

} // namespace pistesson

// Réglages des canaux d'un clip (5.1, 7.1…) : volume de chacun, coupés, écoutés seuls.
struct ReglageCanaux {
    QVector<double> db;            // vide : tous à 0 dB
    quint32 muets = 0, seuls = 0;  // un bit par canal
    double volume(int canal) const { return canal < db.size() ? db[canal] : 0; }
    bool entendu(int canal) const { return !(muets >> canal & 1) && (!seuls || (seuls >> canal & 1)); }
    double gain(int canal) const;  // 0 : pas entendu
    bool neutre() const;
    bool operator==(const ReglageCanaux &o) const;
    QJsonObject versJson() const;
    static ReglageCanaux depuisJson(const QJsonObject &o);
};
