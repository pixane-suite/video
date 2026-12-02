// Enregistrer une voix off au micro pendant que le montage défile ; le fichier WAV est ensuite posé sur une piste
// de son libre, à la place de la tête de lecture.
#pragma once

#include <QAudioDevice>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>

#include <algorithm>

class Moteur;
class QAudioSource;
class QCheckBox;
class QComboBox;
class QIODevice;
class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;

class DialogueVoixOff : public QDialog
{
    Q_OBJECT
public:
    DialogueVoixOff(Moteur *moteur, const QString &dossier, QWidget *parent = nullptr);
    ~DialogueVoixOff() override;
    QString fichier() const { return m_fichier; }  // le WAV enregistré (vide si rien)
    int debut() const { return m_debut; }          // position du montage au début de l'enregistrement
    double secondes() const { return double(m_octets) / std::max(1, m_frequence * m_canaux * m_taille); }

    // Écrit l'en-tête d'un fichier WAV (PCM entier ou flottant) ; à réécrire à la fin avec la vraie taille.
    static void enteteWav(QIODevice &f, int frequence, int canaux, int octetsParEchantillon, bool flottant, qint64 donnees);

protected:
    void reject() override;

private:
    void basculer();
    void commencer();
    void arreter();
    void lireMicro();
    void ecouterMicro(); // niveau du micro choisi, même sans enregistrer
    void majTemps();

    Moteur *m_moteur;
    QString m_dossier, m_fichier;
    QComboBox *m_micros;
    QProgressBar *m_niveau;
    QCheckBox *m_decompte, *m_defiler, *m_couper;
    QPushButton *m_bouton;
    QLabel *m_etat, *m_temps;
    QAudioSource *m_source = nullptr;
    QIODevice *m_flux = nullptr;
    QFile m_wav;
    qint64 m_octets = 0;
    int m_frequence = 48000, m_canaux = 1, m_taille = 2;
    bool m_flottant = false;
    bool m_enregistre = false;
    int m_attente = 0;   // secondes du décompte restantes
    int m_debut = 0;
    QTimer *m_horloge;
    QElapsedTimer m_duree;
};
