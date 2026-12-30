// Lien avec MLT : le montage (une « tractor » avec ses pistes), la lecture et l'aperçu.
// Le montage est tenu ici sous forme de listes (pistes, clips, transitions) ; les pistes MLT sont reconstruites à
// chaque modification, ce qui rend Annuler / Rétablir simple et sûr.
//
// Pistes : autant de pistes vidéo (V1, V2…) et audio (A1, A2…) qu'on veut. Une vidéo avec du son donne deux clips
// liés : l'image sur une piste vidéo, le son sur une piste audio (« Délier » les sépare).
// Pistes MLT : 0 = fond noir, puis les pistes vidéo (V1 en dessous), puis les pistes audio. Les pistes vidéo sont
// superposées au fond par la transition « affine » (gère la transparence), le son des pistes audio est additionné.
#pragma once
#include "controle_pistes.h"

#include "couleurs_calcul.h"
#include "sous_titres.h"
#include "texte_efface.h"
#include "hdr.h"
#include "pistes_son.h"
#include "titres.h"

#include <QColor>
#include <QHash>
#include <QSet>
#include <QJsonObject>
#include <QMap>
#include <QImage>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QString>

#include <cmath>
#include <QVector>

#include <QStringList>

#include <memory>
#include <vector>
#include <unordered_map>

namespace Mlt {
class Consumer;
class Event;
class Filter;
class Playlist;
class Producer;
class Profile;
class Tractor;
class Transition;
} // namespace Mlt

// Ce que l'on sait d'un fichier après l'avoir ouvert.
struct InfosMedia {
    bool valide = false;
    QString chemin;
    QString nom;
    QString genre;        // "video", "image" ou "son"
    int duree = 0;        // en images
    double ips = 0;       // images par seconde du fichier
    int largeur = 0, hauteur = 0;
    QString codecVideo, codecAudio;
    QVector<pistesson::Piste> sons; // pistes de son du fichier
    QString lumiere;           // « pq » (HDR10), « hlg », vide = normale
    int bits = 0;              // profondeur de l'image (0 = inconnue)
    bool transparence = false; // vidéo avec une couche de transparence (ProRes 4444, WebM VP9 alpha…)
    QImage vignette;
};

// Une piste de la ligne de temps.
// Égaliseur (5 bandes : 80 Hz, 250 Hz, 1 kHz, 4 kHz, 12 kHz ; gains en dB, ±12) et compresseur (0 non, 1 léger,
// 2 moyen, 3 fort) d'une piste audio.
// Plugin audio (VST3 ou CLAP) posé sur une piste, après l'égaliseur et le compresseur ; « etat » : ses réglages
// (octets donnés par le plugin, gardés dans le projet).
struct PluginSon {
    QString genre, chemin, id, nom;
    QByteArray etat;
    bool actif = true;
    bool operator==(const PluginSon &o) const = default;
};

struct SonPiste {
    double bandes[5] = {0, 0, 0, 0, 0};
    int compresseur = 0;
    QVector<PluginSon> plugins;
    bool sansEgaliseur() const
    {
        for (double b : bandes)
            if (std::abs(b) > 0.05)
                return false;
        return compresseur == 0;
    }
    bool neutre() const { return sansEgaliseur() && plugins.isEmpty(); }
    bool operator==(const SonPiste &o) const = default;
};

struct PisteInfo {
    int id = 0;            // identifiant stable
    bool video = true;     // piste vidéo (V…) ou audio (A…)
    QString nom;           // V1, V2… / A1, A2…
    bool masquee = false;  // piste vidéo cachée
    bool muette = false;   // piste audio coupée
    bool verrouillee = false; // piste verrouillée : ses clips ne peuvent pas être modifiés
    SonPiste son;          // égaliseur et compresseur (pistes audio)
    int angle = 0;         // multicaméra : 0 piste ordinaire, -1 piste du résultat, 1, 2… caméra n°
    bool operator==(const PisteInfo &p) const
    {
        return id == p.id && video == p.video && masquee == p.masquee && muette == p.muette && son == p.son
               && angle == p.angle && verrouillee == p.verrouillee;
    }
};

// Fondu d'ouverture ou de fermeture d'un clip.
struct Fondu {
    int duree = 0;                         // en images (0 = pas de fondu)
    QString genre = QStringLiteral("noir"); // noir, blanc, transparent (image seulement)
    bool son = true;                       // image : le son lié suit le fondu
    int courbe = 0; // son : 0 linéaire (gain constant), 1 puissance constante (doux), 2 exponentiel, 3 fin douce
    static constexpr int DOUCE = 3;
    // options de la fin douce (fermeture d'un clip de son ; comptées depuis la fin du clip, 0 = non)
    int sansVoix = 0;   // la voix est enlevée (IA) sur les dernières images
    double relance = 0; // dB en plus, quand la musique tombe d'un coup
    int relanceA = 0;   // début de cette relance, en images avant la fin
    int resonance = 0;  // 0 à 100 : écho léger qui s'éteint
    int silence = 0;    // images de noir sans son après le clip, s'il termine le montage
    bool operator==(const Fondu &) const = default;
};

// Image clé : la valeur d'un réglage à une image du clip, et la façon d'aller vers la clé suivante.
struct Cle {
    double valeur = 0;
    // 0 = régulière, 1 = douce (part et arrive en douceur), 2 = qui accélère, 3 = qui ralentit,
    // 4 = par saut (garde la valeur jusqu'à la clé suivante)
    int forme = 1;
    bool operator==(const Cle &) const = default;
};
using Cles = QMap<int, Cle>; // image du fichier (comptée comme ClipPose::entree) -> clé

namespace cles {
double valeur(const Cles &c, int image, double sinon); // valeur à cette image (sinon : pas de clé)
// nom des images clés d'un réglage d'un effet ajouté (rang dans la pile, rang du réglage) : « pile.2.0 »
inline QString pile(int effet, int reglage) { return QStringLiteral("pile.%1.%2").arg(effet).arg(reglage); }
QStringList formes();                                  // noms des formes, dans l'ordre des numéros
}

// Effets de base d'un clip d'image (vidéo, photo, image figée).
// effet Pixane ajouté au clip (pile d'effets : lueur, VHS, tourbillon…, voir effets_image.h)
struct EffetAjoute {
    QString id;
    QVector<double> valeurs; // dans l'ordre des réglages de l'effet
    bool actif = true;
    bool operator==(const EffetAjoute &e) const = default;
};

struct Effets {
    // couleurs : -100 à 100 (saturation : 0 à 200, 100 = inchangée)
    double luminosite = 0, contraste = 0, saturation = 100, temperature = 0;
    double teinte = 0; // vert (-100) à magenta (+100)
    // étalonnage : roues des ombres, des tons moyens et des lumières ; courbes (0 luminance, 1 rouge, 2 vert,
    // 3 bleu ; vide = droite) ; LUT 3D (fichier .cube) et sa force en %
    couleurs::Roue ombres, moyens, lumieres;
    couleurs::Courbe courbes[4];
    QString lut;
    double forceLut = 100;
    // recadrage : bords retirés, en % de l'image (deviennent transparents)
    double gauche = 0, droite = 0, haut = 0, bas = 0;
    // cadre : zoom en %, décalage du centre en % de la largeur / hauteur ; « anime » = du début (zoom, x, y) à la
    // fin du clip (zoomFin, xFin, yFin) : effet « Ken Burns »
    double zoom = 100, x = 0, y = 0;
    bool anime = false;
    double zoomFin = 100, xFin = 0, yFin = 0;
    double rotation = 0; // degrés
    int miroir = 0;      // retourner : 1 = de gauche à droite, 2 = de haut en bas, 3 = les deux
    int lumieresHdr = 0; // « Convertir en HDR » d'un clip normal : lumière des blancs les plus vifs, en nits (0 = non)
    double opacite = 100; // % (0 = invisible : on voit les pistes du dessous)
    int fusion = 0;       // mode de fusion avec les pistes du dessous (0 normal ; voir modesFusion())
    // effets d'image, 0 à 100 : flou, netteté, vignette (bords sombres), grain de film, glitch
    double flou = 0, nettete = 0, vignette = 0, grain = 0, glitch = 0;
    double debruit = 0; // réduction du bruit de l'image (0 à 100) : filtre fftdnoiz de FFmpeg (LGPL), avant les autres effets
    bool style() const;
    // fond vert (ou d'une autre couleur, 0xRRGGBB) rendu transparent ; tolérance, douceur des bords, reflet retiré
    bool incruster = false;
    int couleurFond = 0x00B140;
    double tolerance = 35, douceurFond = 15, reflet = 50;
    // masque : 0 aucun, 1 rectangle, 2 ellipse ; centre et taille en % de l'image ; douceur du bord ; inverse
    int masque = 0;
    bool masqueInverse = false;
    double masqueX = 50, masqueY = 50, masqueL = 60, masqueH = 60, masqueDouceur = 10;
    bool incruste() const { return incruster || masque > 0; }
    // images clés : réglages qui changent au fil du clip (nom du réglage, voir animables -> clés)
    QMap<QString, Cles> cles;
    bool aDesCles(const QString &nom) const { return !cles.value(nom).isEmpty(); }
    double a(const QString &nom, int image) const; // valeur d'un réglage à une image du fichier
    QString cadrage;     // taille dans le montage : « » = ajustée, « remplir », « origine » (voir cadrage.h)
    bool detourer = false; // ne garder que la personne (masques calculés par l'IA, voir detourage.h)
    // textes enlevés (IA, voir texte_efface.h), une couche par texte, dans l'ordre : zones choisies (fractions de
    // l'image) ; mode 0 = les lettres, 1 = tout le bloc autour du texte, 2 = tout le rectangle
    QVector<texteefface::Couche> textes;
    QVector<EffetAjoute> pile; // effets ajoutés, appliqués dans l'ordre
    bool pileActive() const
    {
        for (const EffetAjoute &a : pile)
            if (a.actif)
                return true;
        return false;
    }
    bool couleurs() const;
    bool recadre() const;
    bool cadre() const;
    bool neutres() const
    {
        return !couleurs() && !recadre() && !cadre() && !style() && !incruste() && !detourer && textes.isEmpty() && cadrage.isEmpty()
               && miroir == 0 && lumieresHdr == 0
               && cles.isEmpty() && fusion == 0 && pile.isEmpty();
    }
    QJsonObject versJson() const;
    static Effets depuisJson(const QJsonObject &o);
    bool operator==(const Effets &e) const = default;
};

// Réglages qui acceptent des images clés : nom -> champ. Déclaré après Effets : le compilateur de Microsoft code un
// pointeur vers un champ autrement si la structure n'est pas encore complète (plantage entre deux fichiers).
const std::vector<std::pair<QString, double Effets::*>> &effetsAnimables();

// Modes de fusion, dans l'ordre des numéros (Effets::fusion) : noms affichés.
QStringList modesFusion();

// Un clip posé sur la ligne de temps (ce que la ligne de temps affiche).
// Marqueur posé sur la ligne de temps (touche M) : un repère nommé, de couleur, à une image du montage.
struct Marqueur {
    int position = 0;
    QString nom;
    int couleur = 0; // 0 à 5 (voir couleurMarqueur)
    bool operator==(const Marqueur &o) const = default;
};

// Clip modifié dans Pixane Motion : son projet .pixmot, la vidéo d'origine (jamais modifiée) et le décalage : image 0 du
// fichier calculé = image « decalage » de la vidéo d'origine. « empreinte » : contenu du projet au dernier passage.
struct LienMotion {
    QString projet, origine, empreinte;
    int decalage = 0;
    bool vide() const { return projet.isEmpty(); }
    bool operator==(const LienMotion &o) const = default;
};

struct ClipPose {
    int id = 0;           // identifiant stable (survit aux modifications)
    QString nom;
    int piste = 0;        // identifiant de la piste
    int debut = 0;        // en images, sur la ligne de temps
    int entree = 0;       // première image utilisée dans le fichier
    int sortie = 0;       // dernière image utilisée dans le fichier
    int dureeSource = 0;  // nombre d'images du fichier
    int lien = 0;         // clips liés (image et son d'un même fichier) : même numéro ; 0 = seul
    QString chemin;       // fichier (vide pour un titre)
    bool estTitre = false;
    bool estImage = false;
    bool estSon = false;  // clip de son (sur une piste audio)
    Titre titre;
    Fondu ouverture, fermeture;
    // volume d'un clip de son, en décibels : constant (volumeDb), ou suivant des points (image du fichier -> dB)
    double volumeDb = 0;
    QMap<int, double> pointsVolume;
    // vitesse : 0,5 = ralenti (deux fois plus long), 2 = accéléré ; « inverse » = marche arrière. Les images
    // « entree », « sortie », « dureeSource » sont alors comptées sur le fichier ralenti / accéléré.
    double vitesse = 1;
    bool inverse = false;
    int dureeFichier = 0; // nombre d'images du fichier à vitesse normale
    int figee = -1;       // image figée : numéro de l'image du fichier montrée tout le long (-1 = non)
    QString separation;   // clips de son : « » = son d'origine, « sans_voix » = musique seule, « voix » = voix seule
    int debruitage = 0;   // clips de son : réduction du bruit de fond (0 non, 1 légère, 2 moyenne, 3 forte)
    bool actif = true;    // désactivé : ni image ni son (il reste sur la ligne de temps, grisé)
    int couleur = 0;      // couleur sur la ligne de temps (0 = celle de son genre, voir LigneTemps::couleursClips)
    int canaux = 0;       // clips de son : 0 stéréo, 1 gauche seul (sur les deux côtés), 2 droite seul, 3 mono
    int pisteSon = 0;     // clips de son : rang de la piste du fichier (5.1, stéréo, langue…)
    ReglageCanaux mix;    // clips de son : volume de chaque canal (5.1, 7.1…)
    Effets effets;        // clips d'image
    LienMotion motion;    // clips vidéo : modifié dans Pixane Motion
    // élément fusionné (plusieurs clips d'une piste réunis) : les clips qu'il contient, à leur place sur la ligne de
    // temps (vide pour un clip ordinaire). Il n'a pas de fichier : « chemin » est vide.
    QVector<ClipPose> morceaux;
    bool fusionne() const { return !morceaux.isEmpty(); }
    QString refSon() const { return pistesson::reference(chemin, pisteSon); }
    int nombreCanaux() const { return estSon && !chemin.isEmpty() && separation.isEmpty() ? pistesson::canaux(chemin, pisteSon) : 0; }
    int duree() const { return sortie - entree + 1; }
    int fin() const { return debut + duree(); } // première image après le clip
    double volumeA(int imageSource) const;      // volume (dB) à une image du fichier
    double imageFichier(double imageSource) const; // image du fichier (vitesse normale) montrée à cette image
};

// Transition entre deux clips voisins de la même piste, toujours centrée sur la jonction.
struct TransitionPose {
    int id = 0;
    int gauche = 0, droite = 0;   // clips de part et d'autre de la coupe
    QString genre;
    int duree = 0;                // durée voulue
    bool son = false;             // fondu croisé du son (piste audio)
    int lien = 0;                 // transition jumelle (son d'une transition d'image), 0 si aucune
    // calculé
    int debut = 0;                // première image de la transition
    int dureeEffective = 0;       // limitée par la longueur des clips
    int figees = 0;               // images répétées faute d'images en plus dans les fichiers
    int piste = 0;
    int coupe = 0;                // position de la coupe
};

class Moteur : public QObject
{
    Q_OBJECT
public:
    explicit Moteur(QObject *parent = nullptr);
    ~Moteur() override;

    // À appeler une seule fois, au démarrage ; false si MLT n'a pas pu démarrer.
    static bool demarrer();
    static void arreter();

    // Ouvre un fichier pour en lire les infos et fabriquer une vignette (sans le poser sur la ligne de temps).
    InfosMedia analyser(const QString &chemin, QSize tailleVignette = QSize(160, 90));

    // --- pistes
    QVector<PisteInfo> pistes() const;                  // V1, V2… puis A1, A2…
    int ajouterPiste(bool video);                       // id de la nouvelle piste
    bool supprimerPiste(int id);                        // et ses clips ; il reste toujours V1 et A1
    bool reglerPiste(int id, bool masquee, bool muette);
    bool verrouillerPiste(int id, bool verrouillee);
    bool pisteVerrouillee(int id) const;
    bool clipVerrouille(int id) const;  // le clip ou un de ses clips liés est sur une piste verrouillée
    bool reglerSonPiste(int id, const SonPiste &son); // égaliseur et compresseur (retouches rapprochées : une étape)
    PisteInfo piste(int id) const;
    int pisteVideo(int rang) const;                     // id de V(rang+1), 0 si elle n'existe pas
    int pisteAudio(int rang) const;

    // --- montage. Chaque modification peut être annulée.
    // Pose un fichier à « position » sur la piste « piste » (vidéo ou audio) : l'image sur une piste vidéo, le son
    // sur la piste audio de même rang (clips liés). Renvoie l'id du clip posé sur « piste », 0 si illisible.
    int poser(const QString &chemin, int position, int piste, const QString &cadrage = QString());
    int ajouterALaFin(const QString &chemin, const QString &cadrage = QString());           // à la fin de V1 / A1
    // sur la piste vidéo voulue (0 : V2) si elle est libre à cet endroit, sinon la première libre au-dessus, sinon
    // une nouvelle piste en haut : un titre ne coupe jamais un clip déjà posé
    int ajouterTitre(const Titre &titre, int position, int pisteVoulue = 0);
    bool modifierTitre(int id, const Titre &titre);     // les retouches rapprochées comptent pour une seule étape
    // avec ses clips liés (et les clips « avec » : sélection multiple, déplacés du même temps et du même nombre de
    // pistes) ; écrase ce qui se trouve à la place
    bool deplacer(int id, int debut, int piste = -1, const QVector<int> &avec = {});
    // Copie du clip (et de ses clips liés) posée à « debut » sur « piste », l'original reste ; renvoie les ids des
    // copies (la première : celle du clip choisi). Alt + glisser sur la ligne de temps.
    QVector<int> dupliquer(int id, int debut, int piste = -1);
    bool rogner(int id, bool gauche, int position);     // bord gauche ou droit amené à « position » (et clips liés)
    int rognageAutorise(int id, bool gauche, int position) const; // position corrigée (source, voisins)
    bool couperA(int position, int idPrefere = 0);      // coupe le clip choisi (et ses liés), ou tous, à la position
    // --- outils de la ligne de temps
    // clips qui commencent à « position » ou après (piste 0 : toutes les pistes ; sinon cette piste), avec leurs
    // clips liés ; jamais ceux des pistes verrouillées
    QVector<int> clipsDepuis(int position, int piste = 0) const;
    // décalage possible (sans recouvrir un clip qui ne bouge pas, ni passer avant 0), puis décaler ces clips
    int decalageAutorise(const QVector<int> &ids, int delta) const;
    bool decaler(const QVector<int> &ids, int delta);
    // rogner en décalant la suite : le clip garde son début, les clips qui le suivent (ses pistes) reculent ou
    // avancent d'autant, sans laisser de trou
    bool rognerDecaler(int id, bool gauche, int position);
    // déplacer la coupe entre deux clips qui se touchent : l'un s'allonge, l'autre raccourcit d'autant
    bool deplacerCoupe(int gauche, int droite, int position);
    // glisser le contenu : le clip reste à sa place, on y voit un autre passage du fichier (delta en images)
    int glissementAutorise(int id, int delta) const;
    bool glisserContenu(int id, int delta);
    // avec ses clips liés ; refermer : les suivants reculent, toujours avec leur image ou leur son lié, sans rien
    // écraser (reste : images d'espace qui n'ont pas pu être refermées)
    bool supprimer(int id, bool refermer, int *reste = nullptr);
    bool delier(int id);                                // sépare l'image et le son
    // relie des clips (image et son, ou plusieurs clips) : ils se déplacent, se coupent et se rognent ensemble ;
    // les groupes déjà liés de ces clips sont réunis
    bool lier(const QVector<int> &ids);
    QVector<int> lies(int id) const;                    // le clip et ses clips liés
    // Fusionner des clips (et leurs liés) : sur chaque piste, ils deviennent un seul élément (espaces compris), et
    // les éléments de plusieurs pistes restent liés. Les clips d'origine sont gardés dedans : rien n'est recalculé, et
    // defusionner() les remet (avec ce qui a été coupé ou rogné depuis). Renvoie les éléments créés.
    QVector<int> fusionner(const QVector<int> &ids);
    bool defusionner(int id);
    // image du fichier d'un clip (sans ses effets) à une position du montage, réduite à « taille »
    QImage imageDuClip(int id, int position, QSize taille) const;
    bool reglerFondu(int id, bool ouverture, const Fondu &fondu);
    // volume d'un clip de son (-60 à +12 dB ; points : image du fichier -> dB, vides = volume constant)
    bool reglerVolume(int id, double db, const QMap<int, double> &points);
    // Égaliser le volume : nouveau volume (dB) de plusieurs clips de son d'un coup (les points de volume suivent) ;
    // une seule étape d'annulation.
    bool reglerVolumes(const QMap<int, double> &volumes);
    // Points de volume de plusieurs clips de son d'un coup (ducking) ; une seule étape d'annulation.
    bool reglerPointsVolumes(const QMap<int, QMap<int, double>> &points, const QString &action);
    // Vitesse d'un clip (et de ses liés) : de 0,1 (10 %) à 10 (1000 %), marche arrière ou non. Le clip garde le même
    // passage du fichier ; plus long, il s'arrête au clip suivant de sa piste.
    bool reglerVitesse(int id, double vitesse, bool inverse);
    static constexpr double VITESSE_MIN = 0.1, VITESSE_MAX = 10;
    static inline int s_delaiFusion = 2000; // ms : retouches du même objet fusionnées (les essais lents l'allongent)
    // Image figée : à partir de la position, le clip vidéo (choisi de préférence) montre une seule image, celle de
    // la position ; le son continue. Le clip est coupé à la position (sauf au tout début du clip).
    bool figerImage(int position, int idPrefere = 0);
    // Effets de base d'un clip d'image (pas un son ni un titre) ; les retouches successives = une étape d'annulation.
    bool reglerEffets(int id, const Effets &effets);
    // Pose le passage [entree, sortie] (images du fichier) d'un média à une position (import d'un montage).
    int poserMorceau(const QString &chemin, int debut, int piste, int entree, int sortie);
    // Sous-titres : titres « legende » posés sur une nouvelle piste vidéo, au-dessus des autres (une seule étape
    // d'annulation). « style » : apparence (le texte de chaque sous-titre le remplace). Renvoie l'id de la piste.
    int ajouterSousTitres(const QVector<SousTitre> &st, const Titre &style);
    // Visualiseur audio : clip posé sur une nouvelle piste vidéo, au-dessus des autres, de « debut » à « fin »
    // (images du montage). Il dessine le son qui joue (toutes les pistes audio, ou celle choisie). Renvoie son id.
    int ajouterVisualiseur(const Titre &visu, int debut, int fin);
    // Particules (à l'essai) : clip transparent posé sur une nouvelle piste vidéo, au-dessus des autres. Renvoie son id.
    int ajouterParticules(const Titre &particules, int debut, int fin);
    // Multicaméra : chaque prise sur sa piste vidéo (cachée) et sa piste audio (coupée, sauf celle du son choisi),
    // calées entre elles (departs : en 1/100 s, à partir de « position ») ; au-dessus, la piste du résultat, qui commence
    // avec la caméra du son. Une seule étape d'annulation. Renvoie l'id de la piste du résultat (0 : rien posé).
    int poserMulticam(const QStringList &fichiers, const QVector<int> &departs, int son, int position);
    int nombreAngles() const;                           // 0 : pas de multicaméra dans le montage
    int pisteAngle(int angle) const;                    // id de la piste de la caméra n° angle (1…), -1 : résultat
    int angleA(int position) const;                     // caméra montrée par le résultat à cette position (0 : aucune)
    int clipAngle(int angle, int position) const;       // clip de cette caméra à cette position (0 : aucun)
    // Le résultat montre la caméra « angle » à partir de « position », jusqu'au changement d'angle suivant.
    bool basculerAngle(int angle, int position);
    // Étendue du son du montage (du début du premier clip de son à la fin du dernier) ; false s'il n'y en a pas.
    bool etendueSon(int &debut, int &fin) const;
    // Les sous-titres du montage (titres « legende »), dans l'ordre (pour les fichiers .srt).
    QVector<SousTitre> sousTitres() const;
    // Style du premier sous-titre visible (texte vidé), sinon celui de base ; pistes qui portent des sous-titres.
    Titre styleSousTitres() const;
    // couleurs de tous les sous-titres d'une piste (0 : de toutes les pistes), en une étape : texte, contour, mots
    // déjà dits du karaoké ; nombre de sous-titres changés
    int reglerCouleursSousTitres(int piste, const QColor &texte, const QColor &contour, const QColor &chantee);
    QVector<int> pistesSousTitres() const;
    // --- marqueurs (triés par position ; un seul par image)
    static constexpr int COULEURS_MARQUEUR = 6;
    static QColor couleurMarqueur(int couleur);
    QVector<Marqueur> marqueurs() const { return m_marqueurs; }
    bool ajouterMarqueur(int position, const QString &nom = QString(), int couleur = 0);
    bool modifierMarqueur(int position, const Marqueur &nouveau); // nom, couleur, place
    bool supprimerMarqueur(int position);
    bool supprimerMarqueurs();
    // Pose plusieurs marqueurs d'un coup (un seul pas d'annulation) ; ceux qui existent déjà sont gardés.
    int ajouterMarqueurs(const QVector<Marqueur> &l, const QString &action);
    int marqueurSuivant(int position) const;   // -1 s'il n'y en a pas
    int marqueurPrecedent(int position) const; // -1 s'il n'y en a pas
    // Chapitres pour YouTube (« 0:00 Intro »…) : le premier doit être à 0:00.
    QString chapitres() const;

    // --- copier / coller (presse-papiers interne au montage)
    bool copier(int id);                 // le clip et ses clips liés
    bool peutColler() const { return !m_pressePapier.isEmpty(); }
    // Colle à « position », sur les mêmes pistes (écrase ce qui s'y trouve). Renvoie les ids des clips posés
    // (le premier : celui qui avait été choisi).
    QVector<int> coller(int position);
    // Donne au clip les effets (image) ou le volume (son) du clip copié. false si rien ne s'applique.
    bool collerEffets(int id);
    // Fichiers dont un clip est détouré (pour lancer le calcul de leurs masques).
    QStringList fichiersDetoures() const;
    // Le son du montage peut-il être recopié tel quel (un seul fichier, une seule partie, rien de modifié) ?
    struct SonCopiable {
        bool possible = false;
        QString fichier, codec;               // codec : nom FFmpeg (aac, ac3, eac3…)
        double entree = 0, duree = 0, debut = 0; // secondes : dans le fichier, longueur, dans le montage
    };
    SonCopiable sonCopiable() const;
    // HDR du montage : vide = pas encore choisi, « sdr », « pq » (HDR10) ou « hlg » ; gardé dans le projet
    QString lumiere() const { return m_lumiere; }
    bool enHdr() const { return m_lumiere == QLatin1String("pq") || m_lumiere == QLatin1String("hlg"); }
    void reglerLumiere(const QString &lumiere);
    // exporter en HDR par défaut : choisi, ou clips convertis en HDR sans avoir choisi « normal » depuis
    bool veutHdr(const hdr::Controle &c) const { return enHdr() || (c.converti && m_lumiere.isEmpty()); }
    hdr::Controle controleHdr() const; // vidéos HDR du montage, et ce qui empêche de l'exporter en HDR
    ControlePistes controlePistes() const; // pistes coupées ou masquées, vidéos sans son (avant d'exporter)
    QVector<texteefface::Travail> textesAEnlever() const; // calculs nécessaires aux clips dont un texte est enlevé
    // Voix et musique (IA) : le son du clip (ou de ses clips de son liés) joue sans la voix (« sans_voix »), la voix
    // seule (« voix ») ou d'origine (« »). Tant que la séparation n'est pas prête, le son d'origine est joué.
    bool separerSon(int id, const QString &mode);
    // Réduction du bruit de fond d'un clip de son (et de ses clips de son liés) : 0 non, 1 légère, 2 moyenne, 3 forte.
    bool reglerDebruitage(int id, int niveau);
    bool reglerActif(int id, bool actif);       // le clip et ses clips liés
    bool reglerCouleur(int id, int couleur);    // le clip et ses clips liés
    bool renommer(int id, const QString &nom);
    bool reglerCanaux(int id, int canaux);      // le son du clip (ou son son lié)
    bool reglerPisteSon(int id, int piste);     // piste de son du fichier (5.1, stéréo, langue…)
    bool reglerMix(int id, const ReglageCanaux &r); // volume de chaque canal d'un clip 5.1, 7.1…
    // Un clip par canal, chacun sur sa piste (le premier reste sur la sienne) ; renvoie les clips, vide si impossible.
    QVector<int> separerCanaux(int id);
    // Les clips de « ancien » lisent désormais « nouveau » (projet Pixane Motion recalculé) ; renvoie leur nombre.
    // « id » : seulement ce clip et ceux qui lui sont liés. Un clip qui montrait tout le fichier montre tout le nouveau,
    // sans passer sur le clip suivant.
    int remplacerFichier(const QString &ancien, const QString &nouveau, int id = 0);
    // Clip modifié dans Pixane Motion (voir LienMotion) : le lien posé sur le clip, puis l'image de tous les clips de ce projet
    // remplacée par le fichier calculé, à la même place (le son et les effets restent) ; « refuses » : clips que le
    // fichier calculé ne couvre pas en entier. Une seule étape d'annulation. revenirOrigine : la vidéo d'origine revient.
    bool lierMotion(int id, const LienMotion &lien);
    int remplacerParMotion(const QString &projet, const QString &rendu, const QString &empreinte, int *refuses = nullptr);
    bool revenirOrigine(int id);
    // Sortie son de la lecture coupée (enregistrement d'une voix off sans écho) ; rien n'est changé dans le montage.
    void couperSonLecture(bool coupe);
    QStringList sonsASeparer() const; // fichiers dont un clip attend sa séparation
    // Refait les pistes MLT (un masque de détourage vient d'être calculé).
    void actualiser();
    // Montage encore vide : sa taille et sa cadence viennent de cette vidéo (avant de calculer des positions).
    void fixerProfil(const QString &chemin);
    // Nouvelle taille d'image du montage (format vertical, carré…) ; la cadence ne change pas. Pas d'annulation : on
    // revient en redonnant l'ancienne taille.
    void changerFormat(QSize taille);
    // Réglages du montage : taille et cadence (num/den). La cadence ne change que sur un montage vide (faux sinon) ;
    // « automatique » (montage vide) : le premier clip vidéo posé décidera, comme avant.
    bool reglerMontage(QSize taille, int ipsNum, int ipsDen, bool automatique);
    bool profilFixe() const { return m_profilFixe; }
    int ipsNum() const;
    int ipsDen() const;

    // Aperçu calculé : le montage est découpé en morceaux (environ 4 s) ; un morceau « chargé » (effets, titres,
    // transitions, plusieurs couches, vitesse…) peut être calculé dans un fichier (cache_apercu.h) ; la lecture prend
    // ce fichier tant que le contenu du morceau n'a pas changé (empreinte).
    int longueurMorceau() const;                 // en images
    int nombreMorceaux() const;
    bool morceauCharge(int k) const;
    QByteArray empreinteMorceau(int k) const;    // vide si le morceau ne peut pas être calculé maintenant
    QString fichierMorceau(int k) const;         // fichier de l'aperçu calculé (qu'il existe ou non)
    QSize tailleApercuCalcule() const;           // taille des images calculées (allégée)
    QVector<bool> morceauxPrets() const { return m_prets; }
    void rafraichirApercu();                     // un morceau vient d'être calculé (ou effacé)
    void lacherApercu();                         // ne plus lire les fichiers calculés (pour les effacer)
    // Lot : les modifications faites entre les deux ne font qu'une étape d'annulation (import d'un montage).
    void commencerLot() { ++m_lot; }
    void finirLot(const QString &action);
    static constexpr double VOLUME_MIN = -60, VOLUME_MAX = 12;
    int fonduMaximum(int id) const;                     // durée de fondu possible (en images)

    // transitions
    int ajouterTransition(int gauche, int droite, const QString &genre, int duree); // id, 0 si impossible
    // transition du son (panneaux) sur un clip ou son son lié : fondu croisé si un autre son touche ce bord (id de la
    // transition), sinon fondu de fin / de début avec la forme courbe (0 gain constant, 1 puissance, 2 exponentiel, 3 fin douce) :
    // -id du clip de son ; 0 si le clip n'a pas de son
    int poserTransitionSon(int clip, int courbe, bool debut);
    // coupe entre deux clips voisins la plus proche de « position » (à moins de distanceMax images) ; piste = -1 :
    // toutes les pistes vidéo, puis audio. true si trouvée
    bool coupePres(int position, int piste, int &gauche, int &droite, int distanceMax = 1 << 30) const;
    bool modifierTransition(int id, const QString &genre, int duree);
    bool supprimerTransition(int id);
    QVector<TransitionPose> transitions() const;
    const TransitionPose *transition(int id) const;

    bool annuler();
    bool retablir();
    bool peutAnnuler() const;
    bool peutRetablir() const;
    QString texteAnnuler() const;
    QString texteRetablir() const;

    QVector<ClipPose> clips() const;                    // tous les clips
    // Un clip du fichier le plus présent dans le montage (tous ses morceaux additionnés, éléments fusionnés compris) :
    // une vidéo, sinon une image, sinon un titre de Pixane Motion, sinon un son ; chemin vide s'il n'y a pas de fichier.
    ClipPose clipPrincipal() const;
    QVector<ClipPose> clipsDeplies() const;             // tous les clips, ceux des éléments fusionnés compris (id : l'élément)
    QVector<ClipPose> clipsV1() const;                  // clips de la piste V1
    QVector<ClipPose> clipsDe(int piste) const;
    ClipPose clip(int id) const;
    int clipA(int position, int piste = -1) const;      // id du clip vidéo sous la position (du haut), 0 si aucun
    int duree() const;          // durée totale du montage, en images
    int position() const;
    double ips() const;
    QString descriptionProfil() const;
    double rapportAffichage() const; // largeur / hauteur de l'image affichée
    bool enLecture() const;
    QSizeF tailleAffichee(const QString &chemin) const; // taille d'un fichier (pixels carrés, rotation comprise)
    bool tailleDifferente(const QString &chemin) const; // autre taille que le montage (déjà fixé)
    // agrandissement par rapport à « ajuster » (1) pour ce cadrage
    double facteurCadrage(const QString &cadrage, const QString &chemin) const;
    bool reglerCadrage(int id, const QString &cadrage);
    QSize tailleImage() const;  // taille de l'image du montage (largeur × hauteur)

    // Enregistre le montage dans un fichier MLT XML (lu par pixane-export.exe pour l'exportation).
    // originaux = false : garder les copies allégées (aperçu calculé, bien plus rapide ; jamais pour exporter)
    bool enregistrerMontage(const QString &chemin, bool originaux = true);
    QImage imageDuMontage(int position); // calculée à part, à la taille du montage et avec les originaux (contrôle à 100 %)

    // --- projet (fichier .pixvid)
    // Le montage en JSON ; « dossier » : dossier du projet (chemins des fichiers aussi gardés par rapport à lui).
    QJsonObject versJson(const QString &dossier) const;
    // Remplace le montage ; les fichiers introuvables sont listés dans « manquants » (leurs clips sont retirés).
    bool depuisJson(const QJsonObject &o, const QString &dossier, QStringList *manquants = nullptr);
    void vider();                                       // montage vide (nouveau projet)
    bool modifie() const { return m_etat != m_etatEnregistre; }
    void marquerEnregistre();
    void oublierTitres(); // images des titres à refaire (dossier de travail vidé ou changé)

    // --- copies allégées (proxys) : l'aperçu lit la copie, l'exportation l'original
    void ajouterProxy(const QString &source, const QString &copie);
    void oublierProxys();                       // dossier de travail vidé ou changé
    void setProxysActifs(bool actifs);          // Affichage > Aperçu avec les copies allégées
    bool proxysActifs() const { return m_proxysActifs; }
    int nombreProxys() const { return int(m_proxys.size()); }
    void marquerNonEnregistre()
    {
        m_etatEnregistre = -1;
        emit montageChange();
    }

    double vitesseLecture() const; // 0 = pause, 1 = normale, 2, 4… ; négative = vers l'arrière

public slots:
    void lire();
    // Lecture à une vitesse (J / L) : -8 à 8 ; 0 = pause.
    void lireVitesse(double vitesse);
    void pause();
    void relancerSon();                          // sortie son de Windows changée (casque, écran…) : rouverte
    void lireOuPause();
    void fils(bool lecture); // nombre de fils de calcul de l'aperçu (plusieurs en lecture)
    void allerA(int image);
    void avancer(int images);
    // qualité de la lecture : images à 1 / diviseur de la taille du montage (1, 2, 4, 8 ou 16), jamais moins nettes que ce
    // choix : copies allégées et aperçu calculé plus petits seulement si le choix le permet. 0 = automatique (le plus fluide).
    void reglerQualiteApercu(int diviseur);
    bool copiesPourApercu() const;               // la qualité choisie permet-elle de lire les copies allégées ?
    bool qualiteAutomatique() const { return m_qualiteAuto; }

signals:
    void imagePrete(const QImage &image, int position);
    void montageChange();
    void lectureChangee(bool enLecture);
    void niveauSon(double gauche, double droite); // pendant la lecture (crête de chaque canal, 1 = maximum)
    void fichiersLiberes();                       // des fichiers retirés du montage ont été refermés
    void fichiersAbsents(const QStringList &chemins); // Ctrl+Z : clips enlevés, leur fichier n'existe plus
    void qualiteChangee(); // qualité de la lecture : l'aperçu calculé n'a plus la bonne taille
    void apercuChange(); // morceaux d'aperçu calculés (prêts ou non)

public:
    // Appelé par MLT (fil de lecture) quand une image est prête à être montrée.
    void imageDeMlt(void *trame);

private:
    struct Contenu;
    struct Clip {
        int id = 0;
        std::shared_ptr<Mlt::Producer> source;
        QString chemin;
        QString nom;
        int piste = 0;
        int debut = 0, entree = 0, sortie = 0, dureeSource = 0;
        int lien = 0;
        bool estTitre = false, estImage = false, estSon = false;
        Titre titre;
        Fondu ouverture, fermeture;
        double volumeDb = 0;
        QMap<int, double> pointsVolume;
        double vitesse = 1;
        bool inverse = false;
        int dureeFichier = 0;
        int figee = -1;
        QString separation;
        int debruitage = 0;
        bool actif = true;
        int couleur = 0;
        int canaux = 0;
        int pisteSon = 0;
        ReglageCanaux mix;
        Effets effets;
        LienMotion motion;
        std::shared_ptr<const Contenu> contenu; // élément fusionné (voir fusionner)
        int duree() const { return sortie - entree + 1; }
        int fin() const { return debut + duree(); }
    };
    struct Trans {
        int id = 0, gauche = 0, droite = 0;
        QString genre;
        int duree = 0;
        int lien = 0; // transition jumelle (son)
    };
    // Ce que contient un élément fusionné : des clips d'une même piste, placés depuis 0 (le premier à margeAvant).
    // Les marges sont les images en plus des fichiers, avant le premier et après le dernier clip : elles servent aux
    // transitions et au rognage de l'élément. Jamais modifié (partagé entre copies et historique) : on le remplace.
    struct Contenu {
        QVector<Clip> clips;
        QVector<Trans> transitions;
        int margeAvant = 0, margeApres = 0;
    };
    struct Etat {
        QVector<PisteInfo> pistes;
        QVector<Clip> clips;
        QVector<Trans> transitions;
        QVector<Marqueur> marqueurs;
        QString action;  // ce qui a été fait pour arriver à cet état (« Couper », « Déplacer »…)
        QString fusion;  // retouches successives du même objet : une seule étape
        bool assistant = false; // fait par l'assistant IA (son « undo » ne défait que ses propres changements)
    };

public:
    // Historique d'annulation complet (projet fermé puis rouvert par Ctrl+Z : ses annulations continuent)
    struct Historique {
        QVector<Etat> etats;
        int etat = 0, enregistre = 0;
    };
    Historique historique() const { return Historique{m_historique, m_etat, m_etatEnregistre}; }
    void reprendreHistorique(const Historique &h); // remet aussi le montage à l'état courant de cet historique
    // Point de restauration (assistant IA) : le montage tel qu'il est maintenant ; y revenir est une étape d'annulation
    // de plus (Ctrl+Z refait ce qui avait été refusé).
    using Instantane = Etat;
    Instantane instantane() const { return m_historique.value(m_etat); }
    void assistantAgit(bool oui) { m_assistantAgit = oui; } // les changements qui suivent sont ceux de l'assistant IA
    bool annulableParAssistant() const { return m_etat > 0 && m_historique.value(m_etat).assistant; }
    bool retablissableParAssistant() const { return m_historique.value(m_etat + 1).assistant; }
    bool restaurer(const Instantane &e, const QString &action);
    // Fichiers ouverts : Windows refuse d'effacer un fichier ouvert. Ceux du montage restent ouverts (donc protégés) ; ceux
    // qui n'y sont plus (clip supprimé, projet fermé) sont refermés, et rouverts si Ctrl+Z les ramène.
    QStringList fichiersDuMontage() const;
    void libererFichiers();
    static void refermer(Historique &h);       // projet fermé qu'on peut rouvrir : rien n'est gardé ouvert
    void refermer(Instantane &e) const;        // garde ouverts les fichiers du montage actuel
    int numeroEtat() const { return m_etat; } // change à chaque modification, annulation ou rétablissement

private:

    void demarrerSortie();
    void rafraichir();
    void construireTracteur();                   // pistes MLT selon m_pistes (si elles ont changé)
    void reconstruire();                         // pistes MLT <- m_clips, m_transitions
    void memoriser(const QString &action, const QString &fusion = QString()); // APRÈS une modification
    void nettoyerTransitions();                  // retire les transitions dont les clips ne se touchent plus
    void nommerPistes();
    QVector<TransitionPose> calculerTransitions() const;
    // remplit une piste avec ses clips (m_clips, m_transitions) ; renvoie sa longueur. « dedans » : le contenu d'un
    // élément fusionné (marges au début et à la fin, vides transparents)
    static double gainCourbe(int courbe, double t); // volume (0 à 1) d'un fondu du son, t : avancée de 0 à 1
    static bool finSansVoix(const Clip &c);         // fin douce qui enlève la voix
    std::shared_ptr<Mlt::Playlist> sonFinSansVoix(const Clip &c);
    int queueResonance(const QVector<Clip> &clips, int finClip, int piste, int silenceFin) const;
    int remplirPiste(Mlt::Playlist &liste, int piste, bool video, std::vector<std::unique_ptr<Mlt::Filter>> &filtres,
                     const Contenu *dedans = nullptr);
    std::shared_ptr<Mlt::Playlist> producteurContenu(const Clip &c); // les clips d'un élément fusionné
    // clips d'un élément fusionné, à leur place sur la ligne de temps (coupés comme lui) ; transitions entre eux
    QVector<Clip> deplier(const Clip &c, QVector<Trans> *transitions = nullptr) const;
    QVector<Clip> tousLesClips() const; // m_clips, éléments fusionnés dépliés (à toutes les profondeurs)
    int indexDe(int id) const;
    int indexPiste(int id) const;
    bool pisteVideoId(int id) const;
    int rangPiste(int id) const;                 // 0 pour V1 ou A1…
    void liberer(int piste, int debut, int fin, const QVector<int> &sauf); // écrase [debut, fin[ sur une piste
    // clips coupés en deux par liberer() : le morceau de droite (image et son) devient indépendant de celui de gauche,
    // comme au rasoir ; fait par memoriser(), quand toutes les pistes ont été libérées
    struct Coupe {
        int lien = 0, fin = 0, droite = 0; // ancien lien, début du morceau de droite, son id
    };
    QVector<Coupe> m_coupes;
    void separerCoupes();
    void trier();
    const Clip *voisin(const Clip &c, bool gauche) const;
    const Clip *voisinApres(int piste, int sauf, int debut) const; // le premier clip de la piste qui commence après
    int rognageSeul(const Clip &c, bool gauche, int position) const;
    QVector<int> membres(int id) const;          // le clip et ses liés (ids)
    std::shared_ptr<Mlt::Producer> producteurTitre(const Clip &c, int avant, int apres);
    std::shared_ptr<Mlt::Producer> producteurParticules(const Clip &c, int avant, int apres);
    std::shared_ptr<Mlt::Producer> producteurVisualiseur(const Clip &c, int avant, int apres);
    std::shared_ptr<Mlt::Producer> imageFigee(const Clip &c, int image); // une image du fichier, répétée
    std::shared_ptr<Mlt::Producer> creerSource(const Clip &c);
    using Lecteurs = QHash<QString, std::shared_ptr<Mlt::Producer>>;
    std::shared_ptr<Mlt::Producer> lecteurPartage(const Clip &c, Lecteurs &lecteurs); // un lecteur par fichier et par genre
    void rouvrirSources();                     // clips repris de l'historique : rouvre ce qui avait été refermé
    static void listerFichiers(const QVector<Clip> &clips, QSet<QString> &fichiers, bool images = true);
    static bool refermer(QVector<Clip> &clips, const QSet<QString> &garder);
    void tenirFichiers();                      // protège les vidéos et les sons du montage actuel
    QHash<QString, std::shared_ptr<class FichierTenu>> m_tenus;
    class QTimer *m_liberation = nullptr;
    void appliquerEffets(Mlt::Producer &p, const Effets &e, int debut, int duree, const QString &chemin, int entree); // filtres des effets  // lecteur selon la vitesse / l'image figée
    QHash<int, int> couper(int position, int idPrefere);         // sans mémoriser ; ancien id -> morceau de droite
    int imagesEnPlus(const Clip &c, bool avant) const; // images disponibles avant l'entrée / après la sortie
    static ClipPose versPose(const Clip &c);
    ClipPose poseComplete(const Clip &c) const; // avec les clips d'un élément fusionné
    Mlt::Producer &apercu(const Clip &c);        // la copie allégée si elle sert, sinon la source

    std::unique_ptr<Mlt::Profile> m_profil;
    QString m_lumiere;
    std::unique_ptr<Mlt::Tractor> m_tracteur;
    std::unique_ptr<Mlt::Producer> m_noir;
    std::unique_ptr<Mlt::Playlist> m_fond;
    QHash<int, std::shared_ptr<Mlt::Playlist>> m_listes;            // par piste
    QVector<int> m_structure;                                       // pistes du tracteur actuel
    std::vector<std::unique_ptr<Mlt::Transition>> m_melanges;       // superposition et son des pistes
    std::unordered_map<int, std::vector<std::unique_ptr<Mlt::Filter>>> m_filtres; // fondus posés sur les pistes
    std::unique_ptr<Mlt::Consumer> m_sortie;
    bool m_qualiteAuto = true;
    int m_qualite = 1;                     // diviseur de la taille des images de l'aperçu
    std::unique_ptr<Mlt::Profile> m_profilSortie; // profil de la sortie de l'aperçu (sa taille seule diffère)
    QSize tailleSortie() const;            // taille des images de l'aperçu (montage / m_qualite, paire)
    void appliquerTailleSortie();          // la donne à la sortie si elle a changé (arrêt et reprise)
    std::unique_ptr<Mlt::Filter> m_mesureNiveau; // niveau du son, posé sur ce qui est lu
    std::unique_ptr<Mlt::Playlist> m_lecture;    // montage + morceaux calculés (nul : le tracteur est lu)
    std::vector<std::unique_ptr<Mlt::Producer>> m_morceaux;
    QVector<bool> m_prets;
    Mlt::Producer &lecteur() const;              // ce que la sortie lit
    void majLecture(bool sans = false);
    // À l'arrêt, pleine qualité (chrypox, 06/12/2026) : originaux, pas d'aperçu calculé ; en lecture, copies
    // allégées et passages calculés (plus fluide).
    void qualiteArret(bool arret);
    bool proxysUtilises() const { return m_arret ? m_proxysActifs && m_glisse : copiesPourApercu(); }
    bool m_arret = true;
    bool m_glisse = false;            // tête de lecture déplacée à l'arrêt : copies allégées le temps du geste
    class QTimer *m_finGlisse = nullptr; // une demi-seconde sans déplacement : retour à la pleine qualité
    void basculerProxys(bool avant);
    QVector<Clip> m_montage; // pendant reconstruire() : tous les clips (m_clips est parfois le contenu d'un élément)
    int m_decalageContenu = 0; // place sur la ligne de temps du contenu en construction
    bool m_silencieux = false; // reconstruire sans émettre montageChange (rien n'a changé dans le montage)
    std::unique_ptr<Mlt::Event> m_ecoute;
    mutable QHash<QString, QSizeF> m_tailles; // voir tailleAffichee
    bool m_profilFixe = false;
    int m_position = 0;
    qint64 m_derniereFusion = 0;
    int m_pisteSonForcee = 0; // poser() : piste du son imposée (multicaméra)
    mutable QHash<QString, std::shared_ptr<Mlt::Producer>> m_lecteursImages; // imageDuClip, gardés ouverts

    QVector<PisteInfo> m_pistes; // V… puis A…
    QVector<Clip> m_clips;       // triés par piste puis début, sans chevauchement sur une même piste
    QVector<Trans> m_transitions;
    QVector<Etat> m_historique;  // m_historique[m_etat] == état actuel
    int m_etat = 0;
    bool m_assistantAgit = false;
    int m_etatEnregistre = 0;    // état de l'historique enregistré dans le projet (-1 : aucun)
    int m_prochainId = 1;
    QHash<QString, std::shared_ptr<Mlt::Producer>> m_titresPrets; // producteurs de titres déjà fabriqués
    QHash<QString, std::shared_ptr<Mlt::Producer>> m_figees;      // images figées (transitions)
    QHash<QString, std::shared_ptr<Mlt::Producer>> m_proxys;      // copies allégées, par fichier source
    // cadence du montage changée : les lecteurs gardés ouverts (proxys, sons séparés, images) ont compté leur
    // longueur en images à l'ancienne cadence ; les rouvrir (sinon l'image devient noire avant la fin du clip)
    void cadenceChangee();
    QHash<QString, QString> m_cheminsProxys;                       // fichier source -> fichier de la copie
    QHash<QString, std::shared_ptr<Mlt::Producer>> m_proxysVitesse;
    QHash<QString, std::shared_ptr<Mlt::Producer>> m_separes; // sons séparés (voix / musique), par fichier et vitesse
    QVector<Marqueur> m_marqueurs;
    QVector<Clip> m_pressePapier; // clips copiés (le premier : celui qui était choisi)
    int m_lot = 0; // > 0 : modifications groupées, mémorisées à la fin (finirLot) // copies ralenties / accélérées (« vitesse|source »)
    bool m_proxysActifs = true;
    std::vector<std::shared_ptr<Mlt::Producer>> m_vivants, m_anciens; // pistes actuelles / précédentes
};
