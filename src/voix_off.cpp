#include "voix_off.h"

#include "moteur.h"
#include "temps.h"

#include <QAudioSource>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QLabel>
#include <QMediaDevices>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <cstring>

DialogueVoixOff::DialogueVoixOff(Moteur *moteur, const QString &dossier, QWidget *parent)
    : QDialog(parent)
    , m_moteur(moteur)
    , m_dossier(dossier)
{
    setWindowTitle(tr("Enregistrer une voix off"));
    auto *v = new QVBoxLayout(this);
    auto *f = new QFormLayout;
    m_micros = new QComboBox(this);
    const QAudioDevice parDefaut = QMediaDevices::defaultAudioInput();
    const QString garde = QSettings().value("voix_off/micro").toString();
    for (const QAudioDevice &d : QMediaDevices::audioInputs()) {
        m_micros->addItem(d.description(), d.id());
        if (d.id() == garde.toUtf8() || (garde.isEmpty() && d.id() == parDefaut.id()))
            m_micros->setCurrentIndex(m_micros->count() - 1);
    }
    f->addRow(tr("Micro"), m_micros);
    m_niveau = new QProgressBar(this);
    m_niveau->setRange(0, 100);
    m_niveau->setTextVisible(false);
    m_niveau->setMaximumHeight(fontMetrics().height() / 2 + 4);
    m_niveau->setToolTip(tr("Niveau du micro : parlez normalement, la barre doit monter aux deux tiers sans toucher "
                            "le bout"));
    f->addRow(tr("Niveau"), m_niveau);
    v->addLayout(f);
    m_decompte = new QCheckBox(tr("Décompte de 3 secondes avant de commencer"), this);
    m_defiler = new QCheckBox(tr("Faire défiler le montage pendant l'enregistrement"), this);
    m_couper = new QCheckBox(tr("Couper le son du montage (évite que le micro l'enregistre)"), this);
    for (auto *c : {m_decompte, m_defiler, m_couper}) {
        c->setChecked(true);
        v->addWidget(c);
    }
    connect(m_defiler, &QCheckBox::toggled, m_couper, &QCheckBox::setEnabled);
    m_etat = new QLabel(this);
    m_etat->setWordWrap(true);
    m_etat->setText(tr("La voix sera posée à %1, sur une piste de son libre.")
                        .arg(temps::code(m_moteur->position(), m_moteur->ips() > 0 ? m_moteur->ips() : 25)));
    v->addWidget(m_etat);
    m_temps = new QLabel(QStringLiteral("00:00"), this);
    QFont grand = m_temps->font();
    grand.setPointSizeF(grand.pointSizeF() * 2);
    grand.setBold(true);
    m_temps->setFont(grand);
    m_temps->setAlignment(Qt::AlignCenter);
    v->addWidget(m_temps);
    m_bouton = new QPushButton(tr("●  Enregistrer"), this);
    m_bouton->setDefault(true);
    v->addWidget(m_bouton);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    v->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::rejected, this, &DialogueVoixOff::reject);
    connect(m_bouton, &QPushButton::clicked, this, &DialogueVoixOff::basculer);
    m_horloge = new QTimer(this);
    m_horloge->setInterval(200);
    connect(m_horloge, &QTimer::timeout, this, &DialogueVoixOff::majTemps);
    connect(m_micros, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue("voix_off/micro", QString::fromUtf8(m_micros->currentData().toByteArray()));
        ecouterMicro();
    });
    if (m_micros->count() == 0) {
        m_etat->setText(tr("Aucun micro trouvé. Branchez un micro (ou un casque avec micro), puis rouvrez cette "
                           "fenêtre."));
        m_bouton->setEnabled(false);
    } else {
        ecouterMicro();
    }
    setMinimumWidth(fontMetrics().averageCharWidth() * 60);
}

DialogueVoixOff::~DialogueVoixOff()
{
    if (m_enregistre)
        arreter();
    delete m_source;
}

void DialogueVoixOff::enteteWav(QIODevice &f, int frequence, int canaux, int octets, bool flottant, qint64 donnees)
{
    auto u32 = [&f](quint32 x) { f.write(reinterpret_cast<const char *>(&x), 4); };
    auto u16 = [&f](quint16 x) { f.write(reinterpret_cast<const char *>(&x), 2); };
    const quint32 taille = quint32(std::min<qint64>(donnees, 0xFFFFFFFFLL - 36));
    f.write("RIFF");
    u32(36 + taille);
    f.write("WAVEfmt ");
    u32(16);
    u16(flottant ? 3 : 1); // PCM entier ou flottant
    u16(quint16(canaux));
    u32(quint32(frequence));
    u32(quint32(frequence * canaux * octets));
    u16(quint16(canaux * octets));
    u16(quint16(octets * 8));
    f.write("data");
    u32(taille);
}

void DialogueVoixOff::ecouterMicro()
{
    if (m_enregistre)
        return;
    delete m_source;
    m_source = nullptr;
    m_flux = nullptr;
    QAudioDevice micro;
    for (const QAudioDevice &d : QMediaDevices::audioInputs())
        if (d.id() == m_micros->currentData().toByteArray())
            micro = d;
    if (micro.isNull())
        return;
    // 48 kHz, mono, 16 bits si le micro l'accepte ; sinon son format à lui
    QAudioFormat format;
    format.setSampleRate(48000);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    if (!micro.isFormatSupported(format))
        format = micro.preferredFormat();
    for (int essai = 0; essai < 2; ++essai) {
        if (essai == 1) { // refusé (certains micros sans fil) : le format préféré du micro
            delete m_source;
            m_source = nullptr;
            format = micro.preferredFormat();
        }
        m_frequence = format.sampleRate();
        m_canaux = format.channelCount();
        m_taille = format.bytesPerSample();
        m_flottant = format.sampleFormat() == QAudioFormat::Float;
        m_source = new QAudioSource(micro, format, this);
        m_source->setBufferSize(m_frequence * m_canaux * m_taille / 5); // 0,2 s
        m_flux = m_source->start();
        if (m_source->error() == QAudio::NoError && m_flux)
            break;
    }
    if (m_source->error() != QAudio::NoError) {
        m_etat->setText(tr("Ce micro ne s'ouvre pas. Vérifiez dans Windows : Paramètres > Confidentialité et sécurité > "
                           "Microphone (« Accès au microphone » et « Autoriser les applications de bureau » doivent être "
                           "activés) ; et que le micro est branché, allumé et pas pris par un autre logiciel."));
        m_bouton->setEnabled(false);
        m_flux = nullptr;
        return;
    }
    m_bouton->setEnabled(true);
    if (m_flux)
        connect(m_flux, &QIODevice::readyRead, this, &DialogueVoixOff::lireMicro);
}

void DialogueVoixOff::lireMicro()
{
    if (!m_flux)
        return;
    const QByteArray d = m_flux->readAll();
    if (d.isEmpty())
        return;
    // crête : pour la barre de niveau
    double crete = 0;
    const int n = int(d.size()) / m_taille;
    const char *p = d.constData();
    for (int i = 0; i < n; ++i, p += m_taille) {
        double x = 0;
        if (m_flottant) {
            float f;
            std::memcpy(&f, p, 4);
            x = f;
        } else if (m_taille == 2) {
            qint16 s;
            std::memcpy(&s, p, 2);
            x = s / 32768.0;
        } else if (m_taille == 4) {
            qint32 s;
            std::memcpy(&s, p, 4);
            x = s / 2147483648.0;
        } else if (m_taille == 1) {
            x = (quint8(*p) - 128) / 128.0;
        }
        crete = std::max(crete, std::abs(x));
    }
    // en décibels : -60 dB à gauche, 0 dB au bout
    const double db = crete > 1e-6 ? 20 * std::log10(crete) : -60;
    m_niveau->setValue(int(std::clamp((db + 60) / 60 * 100, 0.0, 100.0)));
    if (m_enregistre && m_wav.isOpen()) {
        m_wav.write(d);
        m_octets += d.size();
    }
}

void DialogueVoixOff::basculer()
{
    if (m_enregistre || m_attente > 0)
        arreter();
    else
        commencer();
}

void DialogueVoixOff::commencer()
{
    if (!m_source)
        return;
    m_micros->setEnabled(false);
    for (auto *c : {m_decompte, m_defiler, m_couper})
        c->setEnabled(false);
    m_bouton->setText(tr("■  Arrêter"));
    m_attente = m_decompte->isChecked() ? 3 : 0;
    m_duree.start();
    m_horloge->start();
    majTemps();
}

void DialogueVoixOff::majTemps()
{
    if (m_attente > 0) {
        const int reste = m_attente - int(m_duree.elapsed() / 1000);
        if (reste > 0) {
            m_temps->setText(QString::number(reste));
            return;
        }
        m_attente = 0;
    }
    if (!m_enregistre) { // début réel de l'enregistrement
        QDir().mkpath(m_dossier);
        m_fichier = QDir(m_dossier).filePath(tr("Voix off %1.wav").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH-mm-ss"))));
        m_wav.setFileName(m_fichier);
        if (!m_wav.open(QIODevice::WriteOnly)) {
            QMessageBox::warning(this, windowTitle(), tr("Impossible d'écrire dans %1.").arg(m_dossier));
            m_fichier.clear();
            arreter();
            return;
        }
        enteteWav(m_wav, m_frequence, m_canaux, m_taille, m_flottant, 0);
        m_octets = 0;
        if (m_flux)
            m_flux->readAll(); // ce qui a été dit pendant le décompte n'est pas gardé
        m_enregistre = true;
        m_debut = m_moteur->position();
        m_duree.start();
        m_etat->setText(tr("Enregistrement… cliquez sur Arrêter quand vous avez fini."));
        if (m_defiler->isChecked()) {
            m_moteur->couperSonLecture(m_couper->isChecked());
            m_moteur->lire();
        }
    }
    const qint64 s = m_duree.elapsed() / 1000;
    m_temps->setText(QStringLiteral("%1:%2").arg(s / 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0')));
}

void DialogueVoixOff::arreter()
{
    m_horloge->stop();
    const bool enregistrait = m_enregistre;
    m_enregistre = false;
    m_attente = 0;
    if (enregistrait) {
        if (m_defiler->isChecked())
            m_moteur->pause();
        m_moteur->couperSonLecture(false);
    }
    if (m_wav.isOpen()) {
        m_wav.seek(0);
        enteteWav(m_wav, m_frequence, m_canaux, m_taille, m_flottant, m_octets);
        m_wav.close();
    }
    if (enregistrait && m_octets > m_frequence * m_canaux * m_taille / 4) { // au moins un quart de seconde
        accept();
        return;
    }
    if (!m_fichier.isEmpty())
        QFile::remove(m_fichier);
    m_fichier.clear();
    m_bouton->setText(tr("●  Enregistrer"));
    m_temps->setText(QStringLiteral("00:00"));
    m_micros->setEnabled(true);
    for (auto *c : {m_decompte, m_defiler})
        c->setEnabled(true);
    m_couper->setEnabled(m_defiler->isChecked());
}

void DialogueVoixOff::reject()
{
    if (m_enregistre || m_attente > 0) { // fermer pendant l'enregistrement : on garde ce qui est enregistré
        arreter();
        if (result() == QDialog::Accepted)
            return;
    }
    QDialog::reject();
}
