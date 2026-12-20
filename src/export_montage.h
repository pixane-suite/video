// Exporte le montage en Final Cut Pro XML (« xmeml »), lu par d'autres logiciels de montage (Adobe Premiere Pro, DaVinci
// Resolve…). L'inverse de import_montage.
// Gardés modifiables : clips, coupes, pistes, fondus enchaînés, fondus d'ouverture et de fermeture, opacité, zoom, taille
// dans l'image, volume et ses points, marqueurs. Le reste (titres, effets, vitesse, éléments fusionnés…) est calculé en
// vidéos ProRes (transparentes au-dessus de la première piste) et en sons WAV, rangés à côté du fichier .xml.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

class Moteur;

namespace exportmontage {

// Un passage d'une piste à calculer.
struct Element {
    QString fichier;        // .mov ou .wav à écrire
    QJsonObject montage;    // le montage réduit à ce passage
    int debut = 0, fin = 0; // images, fin comprise
    bool son = false, transparent = false;
};

struct Plan {
    QByteArray xml;
    QVector<Element> elements;
    qint64 octets = 0;       // place demandée par les éléments, au plus
    int clips = 0;           // clips gardés modifiables
    int ecartes = 0;         // laissés de côté (sans calcul : titres, vitesse… ; pistes masquées)
    int sansEffets = 0;      // sans calcul : clips passés sans leurs effets
    int fusions = 0;         // modes de fusion : à remettre dans l'autre logiciel
    QStringList peuLus;      // fichiers que beaucoup de logiciels ne lisent pas (.mkv, .webm…)
};

// « calculer » faux : rien n'est calculé, les titres sont laissés de côté et les clips passent sans leurs effets.
Plan preparer(const Moteur &m, const QString &fichierXml, bool calculer = true);

// Calcule un élément ; avance(0 à 1, ou -1 : rien de nouveau) est appelé souvent, faux = arrêter (le fichier commencé est
// effacé, « erreur » reste vide).
bool calculer(const Element &e, const std::function<bool(double)> &avance, QString *erreur = nullptr);

} // namespace exportmontage
