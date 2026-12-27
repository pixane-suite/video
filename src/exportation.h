// Exportation : préréglages (YouTube, Instagram / TikTok, famille…) et file d'exportation en arrière-plan.
// Chaque export est calculé par pixane-export.exe dans un processus séparé, un à la fois.
#pragma once

#include <QDateTime>
#include <QTimer>

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSize>
#include <QString>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <memory>
#include <vector>

class QProcess;

namespace exportation {

// Tous les réglages d'une exportation (comme la page « Rendu » des grands logiciels) : format, vidéo, son, taille.
struct Reglages {
    QString format = QStringLiteral("mp4");  // mp4 mov mkv webm gif png | wav mp3 flac m4a opus (son seul)
    QString video = QStringLiteral("h264");  // h264 h265 av1 vp9 prores ffv1 utvideo qtrle gif png
    QString materiel = QStringLiteral("auto"); // auto nvidia intel processeur
    int qualite = 75;                        // 0 (fichier léger) à 100 (qualité maximale)
    double debit = 0;                        // Mb/s ; 0 = qualité constante (curseur) ; sinon débit moyen
    bool plafond = false;                    // avec un débit : qualité constante (curseur), débit = maximum
    int compression = 0;                     // 0 rapide ; 1 meilleure (2 passes) ; 2 maximale (2 passes, réglage lent)
    int variante = 3;                        // ProRes : 0 Proxy, 1 LT, 2 422, 3 422 HQ, 4 4444
    QString son = QStringLiteral("aac");     // aac mp3 opus ac3 eac3 dts flac pcm16 pcm24 copie ; vide = pas de son
    int debitSon = 320;                      // kb/s (sons compressés)
    int frequence = 48000;
    int canaux = 2;                          // 1, 2, ou 6 (5.1)
    // avec 6 canaux : 5.1 créé à partir de la stéréo (« simple » : par calcul ; « ia » : voix séparée) ; vide = 5.1 du montage
    QString surround;
    int arriere = 60;                        // force de l'arrière, 0 à 100
    QString pistes = QStringLiteral("51");   // 51 : 5.1 par défaut puis stéréo ; 20 : stéréo par défaut puis 5.1 ; seul : 5.1
    QString lumiere;                         // vide = normale (SDR) ; pq = HDR10 ; hlg = HLG (H.265 ou AV1, 10 bits)
    bool dixBits = false;                    // H.265 ou AV1 en 10 bits sans HDR : dégradés plus fins (le HDR l'est toujours)
    int sonie = -14;                         // volume final du mélange (LUFS : -14, -16, -23) ; 0 = tel quel
    int cote = 0;                            // 0 = comme le montage ; > 0 = petit côté ; -1 vertical ; -2 carré ;
                                             // -3 = taille personnalisée
    QSize perso = QSize(1920, 1080);
    // logo posé sur toute la vidéo : fichier image, place et largeur en fraction de l'image (0..1)
    QString logo;
    double logoX = 0.82, logoY = 0.05, logoL = 0.14;
    int logoOpacite = 100;  // %
    double logoFondu = 0;   // secondes : apparition au début, disparition à la fin

    QJsonObject json() const;
    static Reglages depuis(const QJsonObject &o);
    bool operator==(const Reglages &r) const { return json() == r.json(); }
};

struct Choix {
    QString cle;
    QString nom;
};

// Formats de fichier ; pour chacun, les codecs vidéo et son possibles (le premier est conseillé).
struct Format {
    QString cle, nom, extension;
    QStringList videos; // vide = son seul
    QStringList sons;   // vide = pas de son possible
};
QVector<Format> formats();
// Réglages pris sur un fichier (format, codecs, débit, son, taille), à partir de « base » pour le reste ; « ok » faux si
// le fichier n'a pas pu être lu. tailleMontage : la taille d'origine égale à celle du montage garde « comme le montage ».
Reglages depuisFichier(const QString &chemin, const Reglages &base, QSize tailleMontage, bool *ok = nullptr);
Format format(const QString &cle);
// Mêmes réglages en HDR (« pq » ou « hlg ») : H.265 si ce PC sait le faire en 10 bits, sinon AV1. Inchangés (normaux) si
// le format ne peut pas porter le HDR, ou avec un logo (posé en 8 bits pour l'instant).
Reglages enHdr(Reglages r, const QString &lumiere);
// Vidéo normale demandée en 10 bits, et possible sur ce PC (sinon elle sort en 8 bits).
bool enDixBits(const Reglages &r);
QVector<Choix> codecsVideo();
QVector<Choix> codecsSon();
QString nomCodec(const QString &cle);
QVector<Choix> variantesProres();
bool sonCompresse(const QString &son);   // sons réglés par un débit
QVector<int> debitsSon(const QString &son, int canaux); // débits proposés (kb/s)
bool accepte51(const QString &son);
QVector<Choix> sonies();                 // volumes finals proposés (clé = « -14 »…, « 0 » = tel quel)
// Codec FFmpeg (aac, ac3…) recopiable tel quel dans ce format de fichier ?
bool copiePossible(const QString &format, const QString &codecFfmpeg);
bool sansPerte(const QString &video);    // FFV1, UT Video, Animation, PNG : pas de réglage de qualité
bool avecQualite(const QString &video);  // curseur de qualité ou débit

// Calcul utilisé pour la vidéo (« nvidia », « intel » ou « processeur ») et codec réellement produit (H.265 sans
// carte : H.264).
QString materielUtilise(const Reglages &r);
QString videoUtilisee(const Reglages &r);
bool nvencDisponible();  // la carte NVIDIA sait-elle encoder ? essai fait une fois (environ 1 s), puis retenu
bool qsvDisponible();    // Intel Quick Sync, même essai
bool h265DixBits(const QString &carte); // « nvidia » ou « intel » : H.265 10 bits (HDR), même essai
bool hdrPossible(const QString &video); // ce codec peut-il porter le HDR sur ce PC ?

// Propriétés passées à pixane-export.exe.
QStringList proprietes(const Reglages &r, QSize taille, double ips);
// Son « copie » : à ajouter aux propriétés (secondes : dans le fichier d'origine, longueur, dans le montage).
QStringList proprietesCopie(const QString &fichier, double entree, double duree, double debut);
QString resume(const Reglages &r);                       // « MP4 · H.264 (carte NVIDIA) · AAC 320 kb/s »
double tailleEstimee(const Reglages &r, QSize taille, double ips, double secondes); // octets, environ
QString extension(const Reglages &r);
bool suiteImages(const Reglages &r);                     // une image par fichier, dans un dossier

// Tailles proposées : 0 = celle du montage, sinon le petit côté de l'image.
QVector<int> tailles();
QSize tailleExport(QSize montage, double rapport, const Reglages &r);
// Image exportée nettement plus petite que le montage, alors que la taille voulue n'est pas celle d'un réseau
// (vertical, carré) ni d'un GIF : à signaler dans la fenêtre d'exportation, sans bloquer.
bool reduit(QSize montage, QSize taille, const Reglages &r);
// Débit fixe bien trop bas pour la taille (l'image serait abîmée) : débit conseillé en Mb/s, sinon 0.
double debitConseille(const Reglages &r, QSize taille, double ips);

// Préréglages fournis, puis ceux de l'utilisateur (« perso:<nom> », dans les réglages).
struct Prereglage {
    QString cle;
    QString nom;
    QString description;
    Reglages r;
    bool perso = false;
};
QVector<Prereglage> prereglages(); // ceux en HDR (r.lumiere) : seulement pour un montage qui peut sortir en HDR
QVector<Prereglage> mesPrereglages();
void enregistrerPrereglage(const QString &nom, const Reglages &r);
void supprimerPrereglage(const QString &nom);
// Durée de calcul probable (secondes), d'après les exportations déjà finies sur ce PC avec le même codec et les mêmes
// réglages ; 0 = pas encore connue. noterVitesse : à la fin de chaque exportation réussie.
double secondesEstimees(const Reglages &r, QSize taille, int images);
void noterVitesse(const Reglages &r, QSize taille, int images, qint64 ms);

Prereglage prereglage(const QString &cle); // tous confondus ; sinon le premier

// Change la taille d'image d'un montage enregistré (balise <profile> du fichier MLT).
bool adapterTaille(const QString &cheminMontage, QSize taille);
// taille, proportions, cadence et durée (images) d'un montage enregistré pour la file ; faux s'il est illisible
bool profilMontage(const QString &cheminMontage, QSize *taille, double *rapport, double *ips, int *duree);

// Fichiers cités par un montage enregistré (vidéos, sons, images des titres, titres de Pixane Motion calculés, motifs…).
QStringList fichiersCites(const QString &cheminMontage);
// Avant de calculer : tous ces fichiers doivent être là, sinon la vidéo sortirait sans eux (27/12/2026 : dossier de travail
// vidé entre la mise en file et le calcul, bandeaux de titre absents). Titres et motifs effacés : refaits d'après la copie
// du projet. Faux, avec l'explication, s'il en manque encore.
bool preparerMontage(const QString &cheminMontage, QString *erreur);

QString programme(); // chemin de pixane-export.exe
// Fichiers de passage laissés à côté du fichier produit par un calcul arrêté (image encodée seule, sons du 5.1).
void effacerPassages(const QString &fichier);
// Attache un processus lancé à Pixane Video : s'il plante ou est coupé, Windows l'arrête aussi.
void attacherAuLogiciel(qint64 pid);

} // namespace exportation

// La file d'exportation : les exports passent un par un, en arrière-plan.
class FileExport : public QObject
{
    Q_OBJECT
public:
    enum class Etat { Attente, EnCours, Fini, Erreur, Annule, EnPause };
    struct Tache {
        int id = 0;
        QString fichier;     // fichier vidéo produit
        QString montage;     // fichier MLT temporaire
        QStringList proprietes;
        QString prereglage;  // nom montré
        Etat etat = Etat::Attente;
        int image = 0, total = 0;
        qint64 debutMs = 0;  // moment du début du calcul
        qint64 dureeMs = 0;  // durée totale, une fois fini
        QString erreur;
        QString controle;    // finie en HDR : fichier relu (« HDR10 vérifié »)
        QJsonObject reglages; // réglages de la fenêtre d'exportation (pour « Modifier… »)
        bool relancer = false; // modifiée pendant le calcul : repart de zéro avec les nouveaux réglages
        bool remettre = false; // file arrêtée : son fichier commencé est effacé, elle attend de nouveau
        bool commencee = false; // en pause après avoir commencé (le processus est suspendu)
        qint64 pauseMs = 0, pauseDebut = 0; // temps passé en pause (temps écoulé et restant justes)
        qint64 finLe = 0;    // date de la fin (ms depuis 1970) : lignes finies gardées après la fermeture
    };

    explicit FileExport(QObject *parent = nullptr);
    ~FileExport() override;

    // copie du projet gardée à côté du montage d'une exportation (« Modifier le montage sur la ligne de temps ») ;
    // effacée, recopiée et rouverte avec lui
    static QString projetDe(const QString &montage) { return montage + QStringLiteral(".pixvid"); }
    int ajouter(const QString &fichier, const QString &montage, const QStringList &proprietes,
                const QString &prereglage, const QJsonObject &reglages = {});
    // nouveaux réglages d'une exportation (en attente, en cours : relancée, finie ou en échec : refaite) ; faux si son
    // montage n'existe plus
    bool modifier(int id, const QString &fichier, const QStringList &proprietes, const QString &prereglage,
                  const QJsonObject &reglages);
    bool modifiable(int id) const;
    bool refaisable(int id) const;   // finie, en échec ou annulée, et son montage est encore là
    bool refaire(int id);            // la même exportation, mêmes réglages, lancée (ou à la suite si la file calcule)
    void pauser(int id, bool pause);  // pause (le calcul est suspendu, ou l'exportation attendra) ou reprise
    void toutPauser(bool pause);
    // La file ne part pas toute seule (chrypox, 20/12/2026) : la première exportation attend « Démarrer » ; ensuite
    // elles s'enchaînent, y compris celles ajoutées entre-temps, jusqu'à ce qu'il n'y ait plus rien à faire.
    void demarrer(int premiere = 0);  // « premiere » : celle-là d'abord
    void finirPuisArreter();          // le fichier en cours est fini, puis la file attend « Démarrer »
    // Toute la file s'arrête et attend « Démarrer », rien n'est retiré : le fichier commencé est fini d'abord (« finir »),
    // sinon effacé (il repartira de zéro). Les exportations en pause attendent elles aussi « Démarrer ».
    void arreterFile(bool finir);
    int enCours() const { return m_enCours; } // celle qui calcule, ou qui est en pause après avoir commencé ; 0 : aucune
    bool attendDemarrage() const;     // rien ne calcule et des exportations attendent « Démarrer »
    bool finitPuisArrete() const;     // un fichier se finit, les suivants attendront « Démarrer »
    bool calcule() const;             // un fichier est en train d'être écrit (pas en pause)
    int enAttente() const;            // nombre d'exportations en attente
    bool enPause() const;             // au moins une exportation en pause
    QStringList fichiersEnFile() const; // fichiers des exportations pas finies (en attente, en cours, en pause)
    // File enregistrée pour la finir plus tard : liste (.pixfile) + montages recopiés à côté ; ouverte : remise dans la file
    // Ensuite le fichier est tenu à jour tout seul (ajout, modification, retrait, exportation finie).
    bool enregistrerFile(const QString &fichier, QString *erreur);
    int ouvrirFile(const QString &fichier, QString *erreur);
    // Sans fichier choisi : un fichier automatique dans ce dossier dès le premier ajout, effacé quand tout est fini
    void activerFileAuto(const QString &dossier);
    struct FileGardee {
        QString fichier;
        QDateTime quand;
        int nombre;
    };
    QVector<FileGardee> filesAuto() const; // files automatiques d'avant, pas finies, la plus récente d'abord
    static int nombreDansFile(const QString &fichier);
    QString fichierFile() const { return m_fichierFile; } // fichier tenu à jour (vide : aucun)
    bool fichierAuto() const { return estAuto(m_fichierFile); }
    QString erreurFile() const { return m_erreurFile; }   // dernière écriture ratée
    void annuler(int id);   // arrête l'export en cours ou retire une tâche en attente
    void retirer(int id);   // efface une tâche finie de la liste
    void toutArreter();     // à la fermeture du logiciel

    // Liste gardée sur le disque (chrypox, 06/12/2026) : après une coupure du PC, les exportations pas finies sont
    // proposées au démarrage suivant (celle en cours repart de zéro). Un fichier par Pixane Video ouvert
    // (liste-<pid>.json), verrouillé tant qu'il tourne : un fichier sans verrou vient d'une session interrompue.
    void activerListe(const QString &dossier);
    static QStringList listesInterrompues(const QString &dossier);
    static int nombreDansListe(const QString &fichierListe); // exportations pas finies
    static int finiesDansListe(const QString &fichierListe);  // lignes finies gardées
    // remet ses exportations dans la file (avec « pasFinies », sinon elles sont oubliées) et les lignes finies gardées ;
    // renvoie le nombre d'exportations pas finies remises
    int reprendre(const QString &fichierListe, bool pasFinies = true);
    // Lignes finies (ou en échec) gardées dans la liste après la fermeture, avec leur montage et la copie du projet
    // (Refaire, Modifier le montage), pendant un nombre de jours choisi dans les Préférences (chrypox, 21/12/2026).
    static bool garderFinies();
    static int joursFinies();
    static void reglerFinies(bool garder, int jours);
    // fichiers que les exportations gardées dans ce dossier utilisent encore (chemins en minuscules) : « Vider le dossier de
    // travail » les laisse
    static QSet<QString> fichiersUtiles(const QString &dossier);
    static void oublierListe(const QString &fichierListe); // efface la liste et ses montages
    void garderPourPlusTard(); // fermeture : arrête le calcul mais garde la liste pour le prochain démarrage

    const QVector<Tache> &taches() const { return m_taches; }
    const Tache *tache(int id) const;
    bool occupe() const;    // un export est en cours ou en attente
    QString tempsRestant(const Tache &t) const;
    qint64 ecouleMs(const Tache &t) const
    {
        if (t.etat == Etat::EnCours)
            return m_horloge.elapsed() - t.debutMs - t.pauseMs;
        if (t.etat == Etat::EnPause && t.commencee)
            return t.pauseDebut - t.debutMs - t.pauseMs;
        return t.dureeMs;
    }

signals:
    void tacheAjoutee(int id);
    void tacheChangee(int id);
    void tacheRetiree(int id);
    void fileGardeeChangee(); // fichier tenu à jour : nouveau, plus aucun, ou écriture ratée

private:
    void suivante(int premiere = 0);
    void signalerAttente(); // les lignes en attente ont changé de sens (file démarrée ou arrêtée)
    void lireSortie();
    void termine(int code);
    Tache *trouver(int id);
    void enregistrerListe();
    bool resteAFinir() const;
    bool ecrireFile(const QString &fichier, QString *erreur) const;
    bool estAuto(const QString &fichier) const;
    void attacherFile(const QString &fichier, class QLockFile *verrou);
    void adopterFile(const QString &fichier, bool libre);
    void programmerFile();
    void majFile();
    void cloreFile(); // dernière écriture, puis le fichier n'est plus touché
    void proteger(); // fichiers des exportations pas finies : tenus ouverts, Windows refuse de les effacer

    QVector<Tache> m_taches;
    QHash<int, std::vector<std::shared_ptr<class FichierTenu>>> m_proteges; // par exportation
    QProcess *m_processus = nullptr;
    int m_enCours = 0;
    bool m_preparation = false; // celle qui part : ses fichiers sont vérifiés, son calcul n'est pas encore lancé
    bool m_demarree = false; // les exportations en attente partent l'une après l'autre
    int m_prochainId = 1;
    QString m_journal;      // ce que l'encodeur a écrit (pour expliquer une erreur)
    QElapsedTimer m_horloge;
    QString m_liste;                   // liste-<pid>.json (vide : pas gardée)
    class QLockFile *m_verrou = nullptr;
    QString m_fichierFile, m_dossierAuto, m_erreurFile;
    class QLockFile *m_verrouFile = nullptr;
    QTimer m_minuterieFile;
    bool m_garder = false;             // fermeture avec « reprendre au prochain démarrage »
};
