#include "cartes_ia.h"
#include "preferences.h"

#include "moteur_ia.h"
#include "dialogue_moteur.h"

#include "cadrage.h"
#include "icones.h"
#include "proxys.h"
#include "exportation.h"
#include "menage.h"
#include "modeles_ia.h"
#include "langue.h"
#include "dialogue_traduire.h"
#include "pages_options.h"
#include "theme.h"
#include <QCompleter>
#include <QFontComboBox>
#include <QGridLayout>
#include <QSpinBox>
#include "journal_bord.h"
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include "sous_titres.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include "puissance.h"
#include "assistant.h"
#include <QClipboard>

#include <QMessageBox>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QScrollArea>
#include <QTabWidget>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
QLabel *section(const QString &texte, QWidget *parent)
{
    auto *l = new QLabel(texte, parent);
    l->setObjectName("titre_section");
    return l;
}
} // namespace

DialoguePreferences::DialoguePreferences(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Préférences"));
    QSettings reglages;

    auto *v = new QVBoxLayout(this);
    // comme TwinPanel : les rubriques en liste à gauche, la page à droite
    QTabWidget *onglets = options::rubriques(this, v);
    auto page = [onglets](const QString &nom) { return options::page(onglets, nom); };
    auto note = [this](const QString &texte) {
        auto *n = new QLabel(texte, this);
        n->setObjectName("discret");
        n->setWordWrap(true);
        return n;
    };

    // --- affichage
    {
        QFormLayout *f = page(tr("Affichage"));
        m_langue = new QComboBox(this);
        remplirLangues(reglages.value("langue", langue::AUTO).toString());
        f->addRow(tr("Langue"), m_langue);
        f->addRow(options::depliable(tr("Traduire %1 dans une autre langue").arg(QStringLiteral("Pixane Video")),
                                     traduire::panneau(this, QStringLiteral("Pixane Video"),
                                                       [this](const QString &code) {
                                                           m_traductionChargee = true;
                                                           remplirLangues(code.isEmpty() ? m_langue->currentData().toString() : code);
                                                       }),
                                     this));

        m_theme = new QComboBox(this);
        m_theme->addItem(tr("Comme Windows"), theme::nomMode(theme::Mode::Auto));
        m_theme->addItem(tr("Clair"), theme::nomMode(theme::Mode::Clair));
        m_theme->addItem(tr("Sombre"), theme::nomMode(theme::Mode::Sombre));
        m_theme->setCurrentIndex(std::max(0, m_theme->findData(
            theme::nomMode(theme::modeDepuisNom(reglages.value("affichage/theme", "auto").toString())))));
        f->addRow(tr("Thème"), m_theme);

        // police et taille du texte, côte à côte (comme TwinPanel), appliquées tout de suite
        m_police = new QFontComboBox(this);
        m_police->setEditable(true);
        m_police->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_police->setMinimumContentsLength(12);
        m_police->setCurrentIndex(-1);
        m_police->lineEdit()->setPlaceholderText(tr("Segoe UI, celle de Pixane"));
        m_police->setEditText(theme::police());
        m_police->completer()->setFilterMode(Qt::MatchContains);
        m_police->completer()->setCompletionMode(QCompleter::PopupCompletion);
        m_tailleTexte = new QSpinBox(this);
        m_tailleTexte->setRange(9, 28);
        m_tailleTexte->setValue(theme::tailleTexte());
        auto *ligneTexte = new QGridLayout;
        auto *lp = new QLabel(tr("Police (vide : Segoe UI, celle de Pixane)"), this);
        lp->setWordWrap(true); // grand texte : passe à la ligne plutôt que de toucher « Taille »
        auto *lt = new QLabel(tr("Taille"), this);
        ligneTexte->addWidget(lp, 0, 0, Qt::AlignBottom);
        ligneTexte->addWidget(lt, 0, 1, Qt::AlignBottom);
        ligneTexte->addWidget(m_police, 1, 0);
        ligneTexte->addWidget(m_tailleTexte, 1, 1);
        ligneTexte->setColumnStretch(0, 1);
        ligneTexte->setColumnMinimumWidth(1, fontMetrics().horizontalAdvance(QLatin1Char('M')) * 8);
        f->addRow(ligneTexte);

        m_echelle = new QComboBox(this);
        for (int pc : {75, 85, 100, 115, 125, 150, 200})
            m_echelle->addItem(pc == 75    ? tr("%1 % (très compacte)").arg(pc)
                               : pc == 85  ? tr("%1 % (compacte, petits écrans)").arg(pc)
                               : pc == 100 ? tr("%1 % (normale)").arg(pc)
                                           : QStringLiteral("%1 %").arg(pc),
                               pc);
        m_echelle->setCurrentIndex(std::max(0, m_echelle->findData(reglages.value("echelle_interface", 100).toInt())));
        f->addRow(tr("Taille de l'interface (en plus de celle de Windows)"), m_echelle);

        m_icones = new QComboBox(this);
        m_icones->addItem(tr("Petites"), 18);
        m_icones->addItem(tr("Normales"), 22);
        m_icones->addItem(tr("Grandes"), 28);
        m_icones->addItem(tr("Très grandes"), 36);
        m_icones->setCurrentIndex(std::max(0, m_icones->findData(reglages.value("taille_icones", 22).toInt())));
        f->addRow(tr("Taille des icônes des outils"), m_icones);

        m_hauteur = new QComboBox(this);
        m_hauteur->addItem(tr("Petite"), 60);
        m_hauteur->addItem(tr("Moyenne"), 100);
        m_hauteur->addItem(tr("Grande"), 150);
        const int h = reglages.value("ligne_temps/hauteur", 100).toInt();
        if (m_hauteur->findData(h) < 0)
            m_hauteur->addItem(QStringLiteral("%1 %").arg(h), h);
        m_hauteur->setCurrentIndex(m_hauteur->findData(h));
        f->addRow(tr("Hauteur des pistes"), m_hauteur);
        f->addRow(QString(), note(tr("La langue et la taille de l'interface changent au prochain démarrage de Pixane "
                                     "Video ; le reste, police et taille du texte comprises, tout de suite. Ces réglages "
                                     "sont aussi dans le menu Affichage.")));
    }

    // --- aperçu
    {
        QFormLayout *f = page(tr("Aperçu"));
        m_agrandi = new QComboBox(this);
        m_agrandi->addItem(tr("Plein écran"), "plein");
        m_agrandi->addItem(tr("Dans une fenêtre à part (déplaçable, redimensionnable)"), "fenetre");
        m_agrandi->setCurrentIndex(std::max(0, m_agrandi->findData(reglages.value("apercu/agrandi", "plein").toString())));
        f->addRow(tr("Aperçu agrandi (F11)"), m_agrandi);
        m_ecran = new QComboBox(this);
        m_ecran->addItem(tr("Automatique (le 2e écran s'il y en a un)"), QString());
        const auto ecrans = QGuiApplication::screens();
        for (int i = 0; i < ecrans.size(); ++i) {
            const QRect g = ecrans[i]->geometry();
            m_ecran->addItem(tr("Écran %1 : %2 (%3 × %4)")
                                 .arg(i + 1)
                                 .arg(ecrans[i]->name())
                                 .arg(g.width() * ecrans[i]->devicePixelRatio())
                                 .arg(g.height() * ecrans[i]->devicePixelRatio()),
                             ecrans[i]->name());
        }
        m_ecran->setCurrentIndex(std::max(0, m_ecran->findData(reglages.value("apercu/ecran").toString())));
        f->addRow(tr("Écran de l'aperçu agrandi"), m_ecran);
        f->addRow(QString(), note(tr("F11 ou double-clic sur l'aperçu l'ouvre ; Échap ou F11 le referme. Espace, J, K, "
                                     "L et les flèches y marchent comme dans la fenêtre. La fenêtre à part garde sa "
                                     "place et sa taille.")));
        m_proxys = new QComboBox(this);
        m_proxys->addItem(tr("Pour les vidéos plus grandes que 1080p (4K…)"), "grandes");
        m_proxys->addItem(tr("Pour toutes les vidéos plus grandes que 540p"), "toutes");
        m_proxys->addItem(tr("Jamais"), "jamais");
        m_proxys->setCurrentIndex(std::max(0, m_proxys->findData(proxys::mode())));
        f->addRow(tr("Copies allégées"), m_proxys);
        auto *note3 = new QLabel(tr("Petites copies (540 lignes) faites en arrière-plan dans le dossier de travail, pour que "
                                    "l'aperçu reste fluide. L'exportation utilise toujours les originaux."),
                                 this);
        note3->setObjectName("discret");
        note3->setWordWrap(true);
        f->addRow(QString(), note3);
    }

    // --- montage
    {
        QFormLayout *f = page(tr("Montage"));
        m_cadrage = new QComboBox(this);
        m_cadrage->addItem(tr("Demander"), "demander");
        for (const auto &c : cadrage::choix())
            m_cadrage->addItem(c.nom, c.cle.isEmpty() ? QStringLiteral("ajuster") : c.cle);
        m_cadrage->setCurrentIndex(std::max(0, m_cadrage->findData(cadrage::reglage())));
        f->addRow(tr("Vidéo ou image d'une autre taille"), m_cadrage);
        f->addRow(QString(), note(tr("Quand on la pose sur la ligne de temps. Ajuster : toute l'image, bandes si besoin ; "
                                     "remplir : pas de bandes, bords coupés ; taille d'origine : un pixel = un pixel. Les "
                                     "clips déjà posés ne changent pas (clic droit > Taille dans le montage).")));
        m_notification = new QCheckBox(tr("Prévenir par une notification de Windows quand une exportation est finie"), this);
        m_notification->setChecked(QSettings().value("export/notification", true).toBool());
        f->addRow(tr("Exportation"), m_notification);
        m_melodie = new QCheckBox(tr("Jouer une petite mélodie quand toute la liste d'exportation est finie"), this);
        m_melodie->setChecked(QSettings().value("export/melodie", true).toBool());
        f->addRow(QString(), m_melodie);
        // file qui attend « Démarrer » quand on ajoute une exportation (chrypox, 21/12/2026)
        m_lancer = new QComboBox(this);
        m_lancer->addItem(tr("Demander s'il faut la lancer"), QStringLiteral("demander"));
        m_lancer->addItem(tr("La lancer tout de suite"), QStringLiteral("toujours"));
        m_lancer->addItem(tr("Attendre « Démarrer »"), QStringLiteral("jamais"));
        m_lancer->setCurrentIndex(std::max(0, m_lancer->findData(QSettings().value("export/lancer", "demander").toString())));
        f->addRow(tr("Exportation ajoutée, file à l'arrêt"), m_lancer);
        // lignes finies gardées après la fermeture (chrypox, 21/12/2026)
        m_garderFinies = new QCheckBox(tr("Garder les exportations finies dans la liste après la fermeture, pendant"), this);
        m_garderFinies->setChecked(FileExport::garderFinies());
        m_joursFinies = new QSpinBox(this);
        m_joursFinies->setRange(1, 365);
        m_joursFinies->setSuffix(tr(" jours"));
        m_joursFinies->setValue(FileExport::joursFinies());
        m_joursFinies->setEnabled(m_garderFinies->isChecked());
        connect(m_garderFinies, &QCheckBox::toggled, m_joursFinies, &QWidget::setEnabled);
        auto *ligneFinies = new QHBoxLayout;
        ligneFinies->addWidget(m_garderFinies);
        ligneFinies->addWidget(m_joursFinies);
        ligneFinies->addStretch(1);
        f->addRow(QString(), ligneFinies);
        f->addRow(QString(), note(tr("Après un redémarrage du PC (par exemple « Éteindre l'ordinateur quand toutes les "
                                     "exportations sont finies »), elles sont encore là pour Refaire, Modifier… ou "
                                     "Modifier le montage sur la ligne de temps. Les fichiers exportés ne sont jamais "
                                     "effacés : seulement le petit montage gardé pour chaque ligne.")));
    }

    // --- dossiers
    {
        QFormLayout *f = page(tr("Dossiers"));
        f->addRow(tr("Projets"), ligneDossier(dossiers::Genre::Projets, tr("Dossier des projets")));
        f->addRow(tr("Exportations"), ligneDossier(dossiers::Genre::Exportations, tr("Dossier des exportations")));
        f->addRow(tr("Sauvegardes automatiques"),
                  ligneDossier(dossiers::Genre::Sauvegardes, tr("Dossier des sauvegardes automatiques")));
        f->addRow(tr("Dossier de travail"), ligneDossier(dossiers::Genre::Travail, tr("Dossier de travail")));
        f->addRow(tr("Plugins OpenFX"), ligneDossier(dossiers::Genre::PluginsOfx, tr("Dossier des plugins OpenFX")));
        f->addRow(QString(), note(tr("Effets d'autres éditeurs (fichiers .ofx.bundle) : posés dans ce dossier ou installés "
                                     "dans le dossier OpenFX de Windows, ils apparaissent dans Effets ajoutés > Ajouter "
                                     "un effet. Relancer Pixane Video après en avoir ajouté.")));
        f->addRow(tr("Plugins audio"), ligneDossier(dossiers::Genre::PluginsAudio, tr("Dossier des plugins audio")));
        f->addRow(QString(), note(tr("Effets de son VST3 et CLAP : posés dans ce dossier ou installés dans les dossiers "
                                     "VST3 et CLAP de Windows, ils se choisissent dans l'égaliseur de la piste (clic droit "
                                     "sur une piste audio).")));

        // place prise par le dossier de travail, et bouton pour le vider
        m_place = new QLabel(this);
        m_place->setObjectName("discret");
        m_place->setWordWrap(true);
        auto *vider = new QPushButton(icones::icone("supprimer"), tr("Vider le dossier de travail"), this);
        vider->setToolTip(tr("Effacer les fichiers refaits automatiquement (images des titres, motifs des transitions, "
                             "montages déjà exportés, copies allégées)"));
        connect(vider, &QPushButton::clicked, this, [this] {
            const QString d = dossiers::travail();
            if (QMessageBox::question(this, tr("Préférences"),
                                      tr("Vider le dossier de travail ?\n%1\n\nCes fichiers seront refaits si besoin. Les "
                                         "projets, les médias et les exportations ne sont pas touchés, et ce dont la "
                                         "file d'exportation a besoin est gardé.")
                                          .arg(QDir::toNativeSeparators(d)))
                != QMessageBox::Yes)
                return;
            emit avantVider();
            QApplication::setOverrideCursor(Qt::WaitCursor);
            dossiers::vider(d, FileExport::fichiersUtiles(dossiers::travail(QStringLiteral("exports"))));
            QApplication::restoreOverrideCursor();
            m_vide = true;
            emit travailVide();
            majPlace();
        });
        auto *ligne = new QHBoxLayout;
        ligne->addWidget(m_place, 1);
        ligne->addWidget(vider);
        f->addRow(QString(), ligne);
        auto *noteTravail = new QLabel(tr("Dossier de travail : images des titres, motifs des transitions, montages envoyés à "
                                           "l'exportation, copies allégées, vignettes, formes d'onde, calculs du "
                                           "détourage. En changeant de dossier, les anciens fichiers restent dans "
                                           "l'ancien."),
                                this);
        noteTravail->setObjectName("discret");
        noteTravail->setWordWrap(true);
        f->addRow(QString(), noteTravail);

        // ménage automatique (chrypox, 21/12/2026)
        m_menage = new QCheckBox(tr("Effacer au démarrage les fichiers qui n'ont pas servi depuis"), this);
        m_menage->setChecked(menage::actif());
        m_joursMenage = new QSpinBox(this);
        m_joursMenage->setRange(1, 365);
        m_joursMenage->setSuffix(tr(" jours"));
        m_joursMenage->setValue(menage::jours());
        m_joursMenage->setEnabled(m_menage->isChecked());
        connect(m_menage, &QCheckBox::toggled, m_joursMenage, &QWidget::setEnabled);
        auto *ligneMenage = new QHBoxLayout;
        ligneMenage->addWidget(m_menage);
        ligneMenage->addWidget(m_joursMenage);
        ligneMenage->addStretch(1);
        f->addRow(tr("Ménage automatique"), ligneMenage);
        m_limiteApercu = new QCheckBox(tr("Limiter l'aperçu calculé à"), this);
        m_limiteApercu->setChecked(menage::limiteActive());
        m_goApercu = new QSpinBox(this);
        m_goApercu->setRange(1, 2000);
        m_goApercu->setSuffix(tr(" Go"));
        m_goApercu->setValue(menage::limiteGo());
        m_goApercu->setEnabled(m_limiteApercu->isChecked());
        connect(m_limiteApercu, &QCheckBox::toggled, m_goApercu, &QWidget::setEnabled);
        auto *ligneApercu = new QHBoxLayout;
        ligneApercu->addWidget(m_limiteApercu);
        ligneApercu->addWidget(m_goApercu);
        ligneApercu->addStretch(1);
        f->addRow(QString(), ligneApercu);
        f->addRow(QString(), note(tr("Seulement l'aperçu calculé, les copies allégées, les vignettes et les formes d'onde : "
                                     "ils sont refaits si besoin. Ceux du montage ouvert ne sont jamais effacés. Les "
                                     "calculs de l'IA (texte enlevé, voix séparées, détourage) restent, car ils sont "
                                     "longs à refaire.")));
    }

    // --- sauvegarde automatique
    {
        QFormLayout *f = page(tr("Sauvegarde"));
        m_minutes = new QComboBox(this);
        m_minutes->addItem(tr("Toutes les minutes"), 1);
        for (int n : {2, 5, 10})
            m_minutes->addItem(tr("Toutes les %1 minutes").arg(n), n);
        m_minutes->addItem(tr("Jamais"), 0);
        m_minutes->setCurrentIndex(
            std::max(0, m_minutes->findData(QSettings().value("projets/sauvegarde_minutes", 1).toInt())));
        f->addRow(tr("Fréquence"), m_minutes);
        auto *note2 = new QLabel(tr("Seulement si le montage a changé. Après un arrêt anormal, Pixane Video propose de "
                                    "récupérer le montage au démarrage."),
                                 this);
        note2->setObjectName("discret");
        note2->setWordWrap(true);
        f->addRow(QString(), note2);
    }

    // --- intelligence artificielle : un modèle par fonction, téléchargé ou supprimé ici
    {
        QFormLayout *f = page(tr("Intelligence artificielle"));
        m_langueParlee = new QComboBox(this);
        for (const auto &l : soustitres::langues())
            m_langueParlee->addItem(l.nom, l.code);
        m_langueParlee->setCurrentIndex(
            std::max(0, m_langueParlee->findData(reglages.value("ia/langue_parlee", "auto").toString())));
        f->addRow(tr("Langue parlée des vidéos"), m_langueParlee);
        f->addRow(QString(), note(tr("Choix de départ pour les sous-titres automatiques (modifiable à chaque fois).")));
        m_carte = new QComboBox(this);
        const QString autoNom = cartesia::automatique();
        m_carte->addItem(autoNom.isEmpty() ? tr("Automatique") : tr("Automatique (%1)").arg(autoNom), QString());
        for (const QString &n : cartesia::noms())
            m_carte->addItem(n, n);
        m_carte->addItem(tr("Processeur seulement (plus lent)"), QStringLiteral("processeur"));
        const QString choix = cartesia::choix();
        int ic = m_carte->findData(choix);
        if (ic < 0 && !choix.isEmpty()) { // carte enlevée de l'ordinateur : gardée dans la liste, l'automatique la remplace
            m_carte->addItem(tr("%1 (absente)").arg(choix), choix);
            ic = m_carte->count() - 1;
        }
        m_carte->setCurrentIndex(std::max(0, ic));
        f->addRow(tr("Carte graphique pour l'IA"), m_carte);
        f->addRow(QString(), note(tr("Carte qui fait les calculs de l'IA (sous-titres, détourage, enlever un texte, "
                                     "suivi…). En automatique : celle qui a le plus de mémoire vidéo.")));
        // puissance : un seul choix pour toute la Suite
        m_puissance = new QComboBox(this);
        const QString minimum = tr("Minimum"), normal = tr("Normal"), maximum = tr("Maximum");
        m_puissance->addItem(tr("Automatique (ce PC → %1)").arg(puissance::conseille() == QLatin1String("minimum") ? minimum : normal),
                             QStringLiteral("auto"));
        m_puissance->addItem(minimum, QStringLiteral("minimum"));
        m_puissance->addItem(normal, QStringLiteral("normal"));
        m_puissance->addItem(maximum, QStringLiteral("maximum"));
        m_puissance->setCurrentIndex(std::max(0, m_puissance->findData(puissance::choix())));
        m_puissance->setToolTip(tr("Le même choix vaut pour Pixane Photo et Pixane Video. Il change tout de suite, même pendant un "
                                   "calcul. La mémoire vive utilisée reste presque la même."));
        f->addRow(tr("Puissance de l'IA"), m_puissance);
        auto *notePuissance = note(QString());
        auto expliquer = [this, notePuissance] {
            QString n = m_puissance->currentData().toString();
            if (n == QLatin1String("auto"))
                n = puissance::conseille();
            notePuissance->setText(
                n == QLatin1String("minimum")
                    ? tr("⚠ Les calculs prennent environ deux fois plus de temps, parfois plus. Le processeur et la carte "
                         "graphique sont limités : le PC reste utilisable, chauffe moins et fait moins de bruit.")
                : n == QLatin1String("maximum")
                    ? tr("⚠ Le plus rapide, mais les autres logiciels peuvent ramer pendant un calcul. Le PC chauffe et ses "
                         "ventilateurs s'entendent.")
                    : tr("Les calculs vont à pleine vitesse, mais laissent passer les autres logiciels d'abord."));
        };
        connect(m_puissance, &QComboBox::currentIndexChanged, this, expliquer);
        expliquer();
        f->addRow(QString(), notePuissance);
        f->addRow(tr("Sous-titres automatiques"),
                   ligneModele({modelesia::whisper()}, QStringLiteral("Whisper large-v3-turbo (OpenAI, MIT)")));
        f->addRow(tr("Détourage des personnes"), ligneModele({modelesia::modnet()}, QStringLiteral("MODNet (Apache-2.0)")));
        f->addRow(tr("Voix et musique"), ligneModele({modelesia::demucs()}, QStringLiteral("HT-Demucs (Meta, MIT)")));
        f->addRow(tr("Enlever un texte : repérage"),
                  ligneModele({modelesia::reperageTexte()}, QStringLiteral("PP-OCRv4 det (PaddleOCR, Apache-2.0)")));
        f->addRow(tr("Enlever un texte : décor inventé"), ligneModele({modelesia::lama()}, QStringLiteral("LaMa (Apache-2.0)")));
        f->addRow(tr("Suivre un élément qui bouge"), ligneModele(modelesia::suivi(), QStringLiteral("SAM 2.1 (Meta, Apache-2.0)")));
        f->addRow(tr("Agrandir une vidéo"), ligneModele({modelesia::agrandissement()}, QStringLiteral("Real-ESRGAN (BSD-3)")));
        f->addRow(tr("Ralenti fluide"), ligneModele({modelesia::ralenti()}, QStringLiteral("RIFE 4.25 (MIT)")));
        m_affinerFlux = new QCheckBox(tr("Redessiner en haute définition ce qui est inventé (Flux Fill)"), this);
        const bool comfy = !moteuria::dossierComfyUi().isEmpty();
        m_affinerFlux->setChecked(comfy && moteuria::affinageVoulu());
        m_affinerFlux->setEnabled(comfy);
        f->addRow(tr("Enlever un élément qui bouge"), m_affinerFlux);
        f->addRow(QString(),
                  note(comfy ? tr("Derrière une personne ou un objet suivi par la caméra, le décor jamais visible est inventé : "
                                  "LaMa le fait vite mais flou, Flux Fill (moteur IA de la Suite Pixane) le redessine net, "
                                  "environ 1 minute de plus par partie inventée.")
                             : tr("Demande le moteur IA de la Suite Pixane (ComfyUI et Flux Fill), pas encore installé : "
                                  "LaMa seul.")));
        m_finitionVideo = new QCheckBox(tr("Finir l'effacement avec l'IA vidéo (Wan VACE)"), this);
        const bool video = moteuria::finitionSurDisque();
        m_finitionVideo->setChecked(video && moteuria::finitionVoulue());
        m_finitionVideo->setEnabled(video);
        f->addRow(tr("Enlever un texte ou un élément"), m_finitionVideo);
        m_finitionRapide = new QCheckBox(tr("Mode rapide (environ 4 fois plus vite, mais invente parfois des objets)"), this);
        m_finitionRapide->setChecked(moteuria::finitionRapide());
        m_finitionRapide->setEnabled(video && m_finitionVideo->isChecked());
        connect(m_finitionVideo, &QCheckBox::toggled, m_finitionRapide, &QCheckBox::setEnabled);
        f->addRow(QString(), m_finitionRapide);
        f->addRow(QString(),
                  note(video ? tr("Refait la zone effacée sur toute une suite d'images : plus de rectangle flou ni de tache, "
                                  "décor stable d'une image à l'autre, grain d'origine reposé. Plus long : environ 2 minutes "
                                  "par tranche de 2 secondes.")
                             : tr("Demande les modèles vidéo du moteur IA (Wan 2.1 VACE, environ 11 Go), pas encore "
                                  "installés : « Installer le moteur IA… ».")));
        auto *installerMoteur = new QPushButton(tr("Installer le moteur IA…"), this);
        installerMoteur->setToolTip(tr("Installe le moteur IA, ou ajoute à celui qui est déjà là ce qui manque à Pixane Video"));
        connect(installerMoteur, &QPushButton::clicked, this, [this] {
            DialogueMoteur d(this);
            d.exec();
            const bool ok = !moteuria::dossierComfyUi().isEmpty();
            if (ok && !m_affinerFlux->isEnabled()) {
                m_affinerFlux->setEnabled(true);
                m_affinerFlux->setChecked(moteuria::affinageVoulu());
            }
            if (moteuria::finitionSurDisque() && !m_finitionVideo->isEnabled()) {
                m_finitionVideo->setEnabled(true);
                m_finitionVideo->setChecked(moteuria::finitionVoulue());
                m_finitionRapide->setEnabled(m_finitionVideo->isChecked());
            }
        });
        auto *ligneMoteur = new QHBoxLayout;
        ligneMoteur->addWidget(installerMoteur);
        ligneMoteur->addStretch(1);
        f->addRow(QString(), ligneMoteur);
        // pilotage par un assistant IA (protocole MCP, voir assistant.h)
        m_assistant = new QCheckBox(tr("Laisser un assistant IA piloter Pixane Video"), this);
        m_assistant->setChecked(assistant::actif());
        f->addRow(tr("Assistant IA"), m_assistant);
        f->addRow(QString(), note(tr("Claude, Codex, Gemini CLI, LM Studio ou un autre assistant compatible MCP peut alors lire le "
                                     "montage, poser et couper des clips, ajouter des titres, des transitions, des effets, "
                                     "et exporter. Seulement sur cet ordinateur, protégé par une clé. Chaque changement va "
                                     "dans l'historique (Ctrl+Z) et dans le panneau « Changements de l'assistant », où "
                                     "vous pouvez tout refuser.")));
        auto *copier = new QPushButton(tr("Copier le texte d'installation"), this);
        copier->setToolTip(tr("Texte à suivre pour brancher vous-même un assistant (Claude, Codex, Gemini CLI, LM Studio, autre)"));
        connect(copier, &QPushButton::clicked, this, [this] {
            QGuiApplication::clipboard()->setText(assistant::texteInstallation());
            QMessageBox::information(this, tr("Assistant IA"),
                                     tr("Texte copié. Collez-le dans votre assistant, ou suivez-le :") + QStringLiteral("\n\n")
                                         + assistant::texteInstallation());
        });
        // branchement en un clic : Pixane Video fait lui-même ce que dit le texte d'installation
        m_dossierClaude = new QLineEdit(QDir::toNativeSeparators(assistant::dossierClaudeCode()), this);
        m_dossierClaude->setToolTip(tr("Claude Code s'ouvre toujours dans ce dossier, quel que soit le projet ouvert : il y retrouve "
                                       "sa mémoire, ses consignes et ses conversations"));
        auto *parcourirClaude = new QPushButton(tr("Parcourir…"), this);
        connect(parcourirClaude, &QPushButton::clicked, this, [this] {
            const QString d = QFileDialog::getExistingDirectory(this, tr("Choisir un dossier"), m_dossierClaude->text());
            if (!d.isEmpty())
                m_dossierClaude->setText(QDir::toNativeSeparators(d));
        });
        auto *ligneDossier = new QHBoxLayout;
        ligneDossier->addWidget(m_dossierClaude, 1);
        ligneDossier->addWidget(parcourirClaude);
        f->addRow(tr("Dossier de Claude Code"), ligneDossier);
        auto brancher = [this](const QString &titre, assistant::Branchement (*faire)()) {
            QGuiApplication::setOverrideCursor(Qt::WaitCursor);
            const assistant::Branchement b = faire();
            QGuiApplication::restoreOverrideCursor();
            QString message = b.message;
            if (b.ok && !m_assistant->isChecked()) {
                m_assistant->setChecked(true); // sans la case, l'assistant ne pourrait rien faire
                message += QStringLiteral("\n\n")
                           + tr("La case « Laisser un assistant IA piloter Pixane Video » est cochée : cliquez OK dans "
                                "les Préférences pour la garder.");
            }
            if (b.ok)
                QMessageBox::information(this, titre, message);
            else
                QMessageBox::warning(this, titre, message);
        };
        auto *brancherCode = new QPushButton(tr("Brancher à Claude Code"), this);
        brancherCode->setToolTip(tr("Inscrit Pixane Video dans Claude Code, pour tous les dossiers (remplace un ancien "
                                    "branchement)"));
        connect(brancherCode, &QPushButton::clicked, this,
                [=] { brancher(tr("Brancher à Claude Code"), &assistant::brancherClaudeCode); });
        auto *brancherDesktop = new QPushButton(tr("Brancher à Claude Desktop"), this);
        brancherDesktop->setToolTip(tr("Ajoute Pixane Video dans la configuration de Claude Desktop (le reste est gardé)"));
        connect(brancherDesktop, &QPushButton::clicked, this,
                [=] { brancher(tr("Brancher à Claude Desktop"), &assistant::brancherClaudeDesktop); });
        auto *ligneBrancher = new QHBoxLayout;
        ligneBrancher->setSpacing(fontMetrics().height() / 2);
        ligneBrancher->addWidget(brancherCode);
        ligneBrancher->addWidget(brancherDesktop);
        ligneBrancher->addStretch(1);
        f->addRow(QString(), ligneBrancher);
        auto *ligneAutres = new QHBoxLayout;
        ligneAutres->setSpacing(fontMetrics().height() / 2);
        const struct {
            QString titre, nom;
            assistant::Branchement (*faire)();
        } autres[] = {{tr("Brancher à Codex"), QStringLiteral("Codex"), &assistant::brancherCodex},
                      {tr("Brancher à Gemini CLI"), QStringLiteral("Gemini CLI"), &assistant::brancherGemini},
                      {tr("Brancher à LM Studio"), QStringLiteral("LM Studio"), &assistant::brancherLmStudio}};
        for (const auto &a : autres) {
            auto *b = new QPushButton(a.titre, this);
            b->setToolTip(tr("Ajoute Pixane Video dans la configuration de %1 (le reste est gardé)").arg(a.nom));
            connect(b, &QPushButton::clicked, this, [=] { brancher(a.titre, a.faire); });
            ligneAutres->addWidget(b);
        }
        ligneAutres->addStretch(1);
        f->addRow(QString(), ligneAutres);
        auto *ligneAssistant = new QHBoxLayout;
        ligneAssistant->addWidget(copier);
        ligneAssistant->addStretch(1);
        f->addRow(QString(), ligneAssistant);
        auto *note4 = new QLabel(tr("Modèles rangés dans %1 et partagés par les logiciels de la Suite Pixane. Le calcul se "
                                    "fait sur cet ordinateur, par la carte graphique si possible : rien n'est envoyé sur "
                                    "Internet.")
                                     .arg(QDir::toNativeSeparators(modelesia::dossier())),
                                 this);
        note4->setObjectName("discret");
        note4->setWordWrap(true);
        f->addRow(QString(), note4);
    }
    // taille de TwinPanel (1060 × 720 en points de texte), sans dépasser l'écran ; les pages défilent
    const QFontMetrics fm = fontMetrics();
    const QScreen *s = parent ? parent->screen() : QGuiApplication::primaryScreen();
    const QRect ecran = s->availableGeometry();
    setMinimumSize(std::min(fm.horizontalAdvance(QLatin1Char('M')) * 64, ecran.width()), std::min(fm.height() * 30, ecran.height()));
    resize(std::min(fm.horizontalAdvance(QLatin1Char('M')) * 84, ecran.width() - fm.height() * 2),
           std::min(fm.height() * 44, ecran.height() - fm.height() * 3));
    options::ajusterLargeur(this, onglets);
    onglets->setCurrentIndex(std::clamp(reglages.value("preferences/onglet", 0).toInt(), 0, onglets->count() - 1));
    connect(onglets, &QTabWidget::currentChanged, this, [](int i) { QSettings().setValue("preferences/onglet", i); });

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(boutons);
    majPlace();
}

theme::Mode DialoguePreferences::modeTheme() const
{
    return theme::modeDepuisNom(m_theme->currentData().toString());
}
void DialoguePreferences::remplirLangues(const QString &choix)
{
    m_langue->clear();
    m_langue->addItem(tr("Comme Windows"), langue::AUTO);
    for (const langue::Info &l : langue::disponibles())
        m_langue->addItem(langue::libelle(l), l.code);
    m_langue->setCurrentIndex(std::max(0, m_langue->findData(choix)));
}

QString DialoguePreferences::langueChoisie() const
{
    return m_langue->currentData().toString();
}
int DialoguePreferences::echelle() const
{
    return m_echelle->currentData().toInt();
}
int DialoguePreferences::icones() const
{
    return m_icones->currentData().toInt();
}
int DialoguePreferences::hauteurPistes() const
{
    return m_hauteur->currentData().toInt();
}

QWidget *DialoguePreferences::ligneModele(const QVector<modelesia::Modele> &modeles, const QString &nom)
{
    auto *w = new QWidget(this);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto *etat = new QLabel(w);
    etat->setWordWrap(true);
    auto *bouton = new QPushButton(w);
    h->addWidget(etat, 1);
    h->addWidget(bouton);
    QVector<TelechargementModele *> telechargements;
    for (const auto &m : modeles)
        telechargements << new TelechargementModele(m, w);
    const qint64 taille = modelesia::taille(modeles);
    auto enCours = [=]() -> TelechargementModele * {
        for (auto *t : telechargements)
            if (t->enCours())
                return t;
        return nullptr;
    };
    auto suivant = [=] { // le premier fichier qui manque
        for (auto *t : telechargements)
            if (!modelesia::installe(t->modele())) {
                t->demarrer();
                return;
            }
    };
    auto maj = [=] {
        const QLocale l;
        if (enCours()) {
            bouton->setText(tr("Arrêter le téléchargement"));
        } else if (modelesia::installes(modeles)) {
            etat->setText(tr("%1 : installé (%2)").arg(nom, l.formattedDataSize(taille, 0)));
            bouton->setText(tr("Supprimer"));
        } else {
            etat->setText(tr("%1 : pas installé").arg(nom));
            bouton->setText(tr("Télécharger (%1)").arg(l.formattedDataSize(taille, 0)));
        }
    };
    connect(bouton, &QPushButton::clicked, this, [=] {
        if (auto *t = enCours()) {
            t->annuler();
        } else if (modelesia::installes(modeles)) {
            if (QMessageBox::question(this, tr("Préférences"),
                                      tr("Supprimer le modèle « %1 » ? Il pourra être retéléchargé plus tard.").arg(nom))
                == QMessageBox::Yes)
                for (const auto &m : modeles)
                    QFile::remove(modelesia::chemin(m));
        } else {
            suivant();
        }
        maj();
    });
    for (auto *t : telechargements) {
        connect(t, &TelechargementModele::progression, etat, [=](qint64 recu, qint64) {
            const QLocale l;
            qint64 fait = recu;
            for (const auto &m : modeles)
                if (m.fichier != t->modele().fichier && modelesia::installe(m))
                    fait += m.taille;
            etat->setText(tr("Téléchargement : %1 sur %2").arg(l.formattedDataSize(fait, 0), l.formattedDataSize(taille, 0)));
        });
        connect(t, &TelechargementModele::fini, this, [=](bool reussi, const QString &erreur) {
            if (reussi)
                suivant();
            maj();
            if (!reussi && !erreur.isEmpty())
                QMessageBox::warning(this, tr("Préférences"), tr("Le téléchargement a échoué :") + QStringLiteral("\n") + erreur);
        });
    }
    maj();
    return w;
}

QWidget *DialoguePreferences::ligneDossier(dossiers::Genre g, const QString &titreChoix)
{
    auto *w = new QWidget(this);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto *champ = new QLineEdit(QDir::toNativeSeparators(dossiers::dossier(g)), w);
    champ->setToolTip(tr("Dossier de base : %1").arg(QDir::toNativeSeparators(dossiers::defaut(g))));
    champ->setCursorPosition(0); // montrer le début du chemin
    m_champs.insert(int(g), champ);
    auto *parcourir = new QPushButton(tr("Parcourir…"), w);
    connect(parcourir, &QPushButton::clicked, this, [this, champ, titreChoix] {
        const QString d = QFileDialog::getExistingDirectory(this, titreChoix, champ->text());
        if (!d.isEmpty())
            champ->setText(QDir::toNativeSeparators(d)), champ->setCursorPosition(0);
    });
    auto *base = new QToolButton(w);
    base->setIcon(icones::icone("annuler"));
    base->setAutoRaise(true);
    base->setToolTip(tr("Revenir au dossier de base"));
    connect(base, &QToolButton::clicked, this,
            [champ, g] { champ->setText(QDir::toNativeSeparators(dossiers::defaut(g))); });
    h->addWidget(champ, 1);
    h->addWidget(parcourir);
    h->addWidget(base);
    return w;
}

void DialoguePreferences::majPlace()
{
    const qint64 octets = dossiers::taille(dossiers::dossier(dossiers::Genre::Travail));
    m_place->setText(tr("Place prise : %1").arg(QLocale().formattedDataSize(octets)));
}

bool DialoguePreferences::travailChange() const
{
    return m_vide
           || QDir::cleanPath(QDir::fromNativeSeparators(m_champs.value(int(dossiers::Genre::Travail))->text()))
                  != QDir::cleanPath(dossiers::dossier(dossiers::Genre::Travail));
}

bool DialoguePreferences::apparenceChangee() const
{
    return m_police->currentText().trimmed() != theme::police() || m_tailleTexte->value() != theme::tailleTexte();
}

void DialoguePreferences::appliquer()
{
    QSettings().setValue(QStringLiteral("affichage/police"), m_police->currentText().trimmed());
    QSettings().setValue(QStringLiteral("affichage/taille_texte"), m_tailleTexte->value());
    for (auto it = m_champs.cbegin(); it != m_champs.cend(); ++it) {
        const auto g = dossiers::Genre(it.key());
        const QString d = QDir::fromNativeSeparators(it.value()->text().trimmed());
        if (!d.isEmpty() && !QDir().mkpath(d)) {
            QMessageBox::warning(this, tr("Préférences"),
                                 tr("Impossible de créer le dossier :\n%1").arg(QDir::toNativeSeparators(d)));
            continue;
        }
        dossiers::regler(g, d);
    }
    dossiers::reglerPluginsOfx();
    QSettings().setValue("projets/sauvegarde_minutes", m_minutes->currentData().toInt());
    proxys::setMode(m_proxys->currentData().toString());
    cadrage::setReglage(m_cadrage->currentData().toString());
    QSettings r;
    r.setValue("apercu/agrandi", m_agrandi->currentData());
    r.setValue("apercu/ecran", m_ecran->currentData());
    r.setValue("ia/langue_parlee", m_langueParlee->currentData());
    r.setValue("ia/carte", m_carte->currentData());
    puissance::regler(m_puissance->currentData().toString());
    r.setValue("export/notification", m_notification->isChecked());
    r.setValue("export/melodie", m_melodie->isChecked());
    r.setValue("export/lancer", m_lancer->currentData());
    FileExport::reglerFinies(m_garderFinies->isChecked(), m_joursFinies->value());
    menage::regler(m_menage->isChecked(), m_joursMenage->value(), m_limiteApercu->isChecked(), m_goApercu->value());
    if (m_affinerFlux->isEnabled())
        moteuria::setAffinageVoulu(m_affinerFlux->isChecked());
    if (m_finitionVideo->isEnabled())
        moteuria::setFinitionVoulue(m_finitionVideo->isChecked());
    moteuria::setFinitionRapide(m_finitionRapide->isChecked());
    assistant::setActif(m_assistant->isChecked());
    assistant::setDossierClaudeCode(m_dossierClaude->text());
    cartesia::appliquer();
}
