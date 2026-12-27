// Icônes des commandes des menus (barre d'outils personnalisable) : une par commande, d'après son identifiant
// (DialogueBarre::nommer). « =nom » renvoie à une icône de dessins(). Grille 24 × 24, trait 1,8 ;
// stroke="A" / fill="A" = couleur d'accent, fill="C" = couleur du trait. Inclus par icones.cpp.

#define CADRE R"(<rect x="3.5" y="5.5" width="17" height="13" rx="1.5"/>)"
#define ECRAN R"(<rect x="3" y="4.5" width="18" height="15" rx="1.5"/>)"
#define MARQUEUR R"(<path d="M6.5 3.5h11v10L12 19l-5.5-5.5z"/>)"
#define MICRO R"(<rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5.5 11a6.5 6.5 0 0 0 13 0M12 17.5V21M9 21h6"/>)"
#define PUCE R"(<rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9.5 3v3M14.5 3v3M9.5 18v3M14.5 18v3M3 9.5h3M3 14.5h3M18 9.5h3M18 14.5h3"/>)"
#define DOC R"(<path d="M13 3.5H6.5A1.5 1.5 0 0 0 5 5v14a1.5 1.5 0 0 0 1.5 1.5h11A1.5 1.5 0 0 0 19 19V9.5z"/><path d="M13 3.5v6h6"/>)"
#define FLECHES_TOUR R"(<path d="M20 12a8 8 0 0 1-14 5.3M4 12a8 8 0 0 1 14-5.3"/><path stroke="A" d="M18 3v3.7h-3.7M6 21v-3.7h3.7"/>)"
#define TEXTE_DANS(t, taille) "<text x=\"12\" y=\"15.6\" font-family=\"Segoe UI, Arial\" font-weight=\"bold\" font-size=\"" taille "\" text-anchor=\"middle\" stroke=\"none\" fill=\"A\">" t "</text>"
#define TAILLE_UI(t) R"(<rect x="2.5" y="5" width="19" height="14" rx="2"/>)" TEXTE_DANS(t, "8.5")
#define T_ECRAN(x) R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/>)" x
#define TRANS(x) CADRE x

const QHash<QString, QString> &commandes()
{
    static const QHash<QString, QString> d = {
        // Fichier
        {"Fichier/Nouveau projet", DOC R"(<path stroke="A" d="M12 12.5v5M9.5 15h5"/>)"},
        {"Fichier/Ouvrir un projet…", "=ouvrir"},
        {"Fichier/Fermer le projet", DOC R"(<path stroke="A" d="M10 13l4 4M14 13l-4 4"/>)"},
        {"Fichier/Enregistrer", "=enregistrer"},
        {"Fichier/Enregistrer sous…", R"(<path d="M12.5 20.5h-7A1.5 1.5 0 0 1 4 19V5a1.5 1.5 0 0 1 1.5-1.5h10l4 4v4"/><path d="M7.5 3.5V8h6.5V3.5M7 20.5v-6h4"/><path stroke="A" d="M14 20.5l.6-2.6 4.6-4.6 2 2-4.6 4.6z"/>)"},
        {"Fichier/Importer des médias…", "=importer"},
        {"Fichier/Artiste, titre et année d'une vidéo…", DOC R"(<path stroke="A" d="M9 13h6M9 16h6M9 19h3"/>)"},
        {"Fichier/Importer un montage (Premiere : XML, EDL)…", DOC R"(<path stroke="A" d="M8.5 13h4M10 16h5.5M8.5 19h3"/>)"},
        {"Fichier/Rassembler le projet…", R"(<path d="M12 3 20 7.5v9L12 21l-8-4.5v-9z"/><path d="M4 7.5l8 4.5 8-4.5"/><path stroke="A" d="M12 12v9"/>)"},
        {"Fichier/Packs Pixane…", R"(<path d="M4.5 8.5h15V19a1.5 1.5 0 0 1-1.5 1.5H6A1.5 1.5 0 0 1 4.5 19z"/><rect x="3" y="4.5" width="18" height="4" rx="1"/><path stroke="A" d="M10 12.5h4"/>)"},
        {"Fichier/Exporter…", "=exporter"},
        {"Fichier/Ajouter un 5.1 à des vidéos finies…", R"(<rect x="8.5" y="8.5" width="7" height="7" rx="1.5"/><path stroke="A" d="M4 4.5v4M12 3v2.5M20 4.5v4M4 15.5v4M20 15.5v4M12 18.5V21"/>)"},
        {"Fichier/Quitter", R"(<path d="M13.5 4.5H6A1.5 1.5 0 0 0 4.5 6v12A1.5 1.5 0 0 0 6 19.5h7.5"/><path stroke="A" d="M10 12h10.5M17 8.5l3.5 3.5-3.5 3.5"/>)"},
        // Édition
        {"Édition/Annuler", "=annuler"},
        {"Édition/Rétablir", "=retablir"},
        {"Édition/Couper à la tête de lecture", "=rasoir"},
        {"Édition/Copier", R"(<rect x="8.5" y="8.5" width="11.5" height="11.5" rx="1.5"/><path d="M15.5 8.5V5.5A1.5 1.5 0 0 0 14 4H5.5A1.5 1.5 0 0 0 4 5.5V14a1.5 1.5 0 0 0 1.5 1.5h3"/>)"},
        {"Édition/Coller", R"(<path d="M8.5 5h-2A1.5 1.5 0 0 0 5 6.5v13A1.5 1.5 0 0 0 6.5 21h11a1.5 1.5 0 0 0 1.5-1.5v-13A1.5 1.5 0 0 0 17.5 5h-2"/><rect x="8.5" y="3" width="7" height="4" rx="1"/><path stroke="A" d="M9 12h6M9 16h4"/>)"},
        {"Édition/Coller les effets", R"(<path d="M8.5 5h-2A1.5 1.5 0 0 0 5 6.5v13A1.5 1.5 0 0 0 6.5 21h11a1.5 1.5 0 0 0 1.5-1.5v-13A1.5 1.5 0 0 0 17.5 5h-2"/><rect x="8.5" y="3" width="7" height="4" rx="1"/><path stroke="A" d="M12 10.5l1.1 2.4 2.4 1.1-2.4 1.1-1.1 2.4-1.1-2.4-2.4-1.1 2.4-1.1z"/>)"},
        {"Édition/Supprimer le clip", "=supprimer"},
        {"Édition/Supprimer et refermer l'espace", R"(<rect x="3" y="7.5" width="5" height="9" rx="1"/><rect x="16" y="7.5" width="5" height="9" rx="1"/><path stroke="A" d="M14 12H9.5M11.5 10l-2 2 2 2"/>)"},
        {"Édition/Magnétisme", "=aimant"},
        {"Édition/Préférences…", "=reglages"},
        // Montage
        {"Montage/Ajouter un titre", "=titre"},
        {"Montage/Ajouter un titre/Titre centré", T_ECRAN(R"(<path stroke="A" d="M7.5 12h9"/>)")},
        {"Montage/Ajouter un titre/Titre et sous-titre", T_ECRAN(R"(<path stroke="A" d="M7 10h10"/><path d="M9 14h6"/>)")},
        {"Montage/Ajouter un titre/Bandeau (nom, lieu)", T_ECRAN(R"(<path stroke="A" d="M6.5 14.5h8"/><path d="M6.5 17h5"/>)")},
        {"Montage/Ajouter un titre/Bandeau artiste et titre (logo)", T_ECRAN(R"(<circle stroke="A" cx="8" cy="15" r="2"/><path stroke="A" d="M11.5 14h5"/><path d="M11.5 16.5h3"/>)")},
        {"Montage/Ajouter un titre/Texte encadré", T_ECRAN(R"(<rect stroke="A" x="7" y="9" width="10" height="6" rx="1"/><path d="M9.5 12h5"/>)")},
        {"Montage/Ajouter un titre/Machine à écrire", T_ECRAN(R"(<path d="M7 12h6"/><path stroke="A" d="M15.5 9.5v5"/>)")},
        {"Montage/Ajouter un titre/Générique qui défile", T_ECRAN(R"(<path d="M7 10h6M7 13h6M7 16h4"/><path stroke="A" d="M16.5 16.5v-8M14.5 10.5l2-2 2 2"/>)")},
        {"Montage/Ajouter un titre/Texte défilant (bandeau)", T_ECRAN(R"(<path d="M3.5 14.5h17"/><path stroke="A" d="M15 17h-8M9 15.5 7 17l2 1.5"/>)")},
        {"Montage/Ajouter un titre/Sous-titre (paroles)", T_ECRAN(R"(<path stroke="A" d="M7 15.5h7M7 12.5h4"/><path d="M16.5 15.5v-5l2-.5"/>)")},
        {"Montage/Modèles de titres…", R"(<rect x="3.5" y="4" width="7" height="7" rx="1.5"/><rect x="13.5" y="4" width="7" height="7" rx="1.5"/><rect x="3.5" y="13" width="7" height="7" rx="1.5"/><rect x="13.5" y="13" width="7" height="7" rx="1.5"/><path stroke="A" d="M15.5 15.5h3M17 15.5v3"/>)"},
        {"Montage/Titres de Pixane Motion…", R"(<path stroke="A" d="M10 7h9M14.5 7v10.5"/><path d="M3 9h4M4 12.5h5M3 16h4"/>)"},
        {"Montage/Ajouter une transition", "=transition"},
        {"Montage/Ajouter une piste vidéo", R"(<rect x="3" y="5" width="12" height="5.5" rx="1"/><rect x="3" y="13.5" width="12" height="5.5" rx="1"/><path stroke="A" d="M19 9v6M16 12h6"/>)"},
        {"Montage/Ajouter une piste audio", R"(<path d="M3 12h1M5.5 9v6M8 6.5v11M10.5 9.5v5M13 8v8"/><path stroke="A" d="M19 9v6M16 12h6"/>)"},
        {"Montage/Délier l'image et le son", R"(<path d="M9.5 14.5l-2 2a3 3 0 0 1-4.2-4.2l2-2M14.5 9.5l2-2a3 3 0 0 1 4.2 4.2l-2 2"/><path stroke="A" d="M8.5 3.5v2.5M3.5 8.5H6M15.5 20.5V18M20.5 15.5H18"/>)"},
        {"Montage/Lier les clips choisis", R"(<path d="M10 13.5a3.5 3.5 0 0 0 5 0l3-3a3.5 3.5 0 0 0-5-5l-1 1"/><path stroke="A" d="M14 10.5a3.5 3.5 0 0 0-5 0l-3 3a3.5 3.5 0 0 0 5 5l1-1"/>)"},
        {"Montage/Fusionner les clips choisis", R"(<rect x="3" y="8" width="18" height="8" rx="1.5"/><path stroke="A" d="M6 12h4M8.5 10.5L10 12l-1.5 1.5M18 12h-4M15.5 10.5L14 12l1.5 1.5"/>)"},
        {"Montage/Défusionner", R"(<rect x="3" y="8" width="7" height="8" rx="1.5"/><rect x="14" y="8" width="7" height="8" rx="1.5"/><path stroke="A" d="M12 4.5v3M12 10.5v3M12 16.5v3"/>)"},
        {"Montage/Figer l'image", T_ECRAN(R"(<path stroke="A" d="M12 8v8M8.5 10l7 4M15.5 10l-7 4"/>)")},
        {"Montage/Calculer l'aperçu des passages chargés", R"(<rect x="3" y="9" width="18" height="6.5" rx="1"/><path d="M3 19.5h18"/><path stroke="A" d="M3 5.5h10"/><path d="M15.5 5.5h5.5"/>)"},
        {"Montage/Effacer l'aperçu calculé", R"(<rect x="3" y="9" width="18" height="6.5" rx="1"/><path d="M3 19.5h18M3 5.5h7"/><path stroke="A" d="M14 3.5l4 4M18 3.5l-4 4"/>)"},
        {"Montage/Capturer l'écran ou la webcam…", R"(<rect x="3" y="4.5" width="18" height="12.5" rx="1.5"/><path d="M8 20.5h8M12 17v3.5"/><circle stroke="A" fill="A" cx="12" cy="10.75" r="2.5"/>)"},
        {"Montage/Ajouter des particules (essai)", R"(<circle cx="6" cy="6" r="1"/><circle cx="18" cy="5" r="1"/><circle cx="5" cy="15" r="1"/><circle cx="19" cy="14" r="1"/><circle cx="9" cy="19.5" r="1"/><circle cx="16" cy="19.5" r="1"/><path stroke="A" d="M12 8.5l1.2 2.6 2.6 1.2-2.6 1.2-1.2 2.6-1.2-2.6-2.6-1.2 2.6-1.2z"/>)"},
        {"Montage/Multicaméra (caler par le son)…", R"(<rect x="2.5" y="4" width="10" height="7.5" rx="1.5"/><path d="M12.5 6.5l3.5-1.8v6l-3.5-1.8"/><rect stroke="A" x="8" y="12.5" width="10" height="7.5" rx="1.5"/><path stroke="A" d="M18 15l3.5-1.8v6L18 17.5"/>)"},
        {"Montage/Panneau des caméras", R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/><path d="M12 4.5v15M3.5 12h17"/><path stroke="A" d="M6 7.5h3.5v2H6z"/>)"},
        {"Montage/Réglages du montage…", T_ECRAN(R"(<path d="M7 9h10M7 15h10"/><path stroke="A" d="M10 7.5v3M14 13.5v3"/>)")},
        {"Montage/Format du montage et recadrage automatique…", R"(<rect x="2.5" y="7" width="19" height="10" rx="1.5"/><rect stroke="A" x="9" y="3" width="6" height="18" rx="1.2"/>)"},
        {"IA/Format du montage et recadrage automatique…", "=Montage/Format du montage et recadrage automatique…"},
        {"Montage/Enregistrer une voix off…", MICRO R"(<circle stroke="A" fill="A" cx="19" cy="5" r="1.6"/>)"},
        {"Montage/Baisser la musique sous la voix…", R"(<path d="M3 12h1M6 7.5v9M9 5v14"/><path stroke="A" d="M12.5 10.5v3M15.5 11v2M18.5 10.5v3M21 12h.01"/>)"},
        {"Montage/Égaliser le volume…", R"(<path d="M5 8v8M9.5 8v8M14 8v8M18.5 8v8"/><path stroke="A" d="M3 5h18M3 19h18"/>)"},
        {"Montage/Ajouter un visualiseur audio", R"(<path d="M4 20v-4M8 20V10M12 20V5M16 20v-8M20 20v-5"/><path stroke="A" d="M3 22h18"/>)"},
        {"Montage/Image clé précédente", R"(<path stroke="A" d="M14.5 7.5 19 12l-4.5 4.5L10 12z"/><path d="M7 8 3 12l4 4"/>)"},
        {"Montage/Image clé suivante", R"(<path stroke="A" d="M9.5 7.5 14 12l-4.5 4.5L5 12z"/><path d="M17 8l4 4-4 4"/>)"},
        // transitions sur la coupe la plus proche
        {"Montage/Transition sur la coupe la plus proche/Fondu enchaîné", R"(<rect x="3" y="4" width="12" height="10" rx="1.5"/><rect stroke="A" x="9" y="10" width="12" height="10" rx="1.5"/>)"},
        {"Montage/Transition sur la coupe la plus proche/Passage par le noir", TRANS(R"(<path d="M12 5.5v13"/><rect stroke="none" fill="C" x="12" y="5.5" width="8.5" height="13" rx="1"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Passage par le blanc", TRANS(R"(<path d="M12 5.5v13"/><circle stroke="A" cx="16.3" cy="12" r="2"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Volet vers la droite", TRANS(R"(<path stroke="A" d="M11 5.5v13M13.5 12h4.5M16 10l2 2-2 2"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Volet vers la gauche", TRANS(R"(<path stroke="A" d="M13 5.5v13M10.5 12H6M8 10l-2 2 2 2"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Volet vers le bas", TRANS(R"(<path stroke="A" d="M3.5 10h17M12 12v5M10 15l2 2 2-2"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Volet vers le haut", TRANS(R"(<path stroke="A" d="M3.5 14h17M12 12V7M10 9l2-2 2 2"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Volet en diagonale", TRANS(R"(<path stroke="A" d="M7 18.5 15 5.5"/><path d="M14.5 15.5l3-3M15 12.5h2.5V15"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Cercle", TRANS(R"(<circle stroke="A" cx="12" cy="12" r="3.8"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Losange", TRANS(R"(<path stroke="A" d="M12 7.5l4.5 4.5-4.5 4.5L7.5 12z"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Portes", TRANS(R"(<path stroke="A" d="M9.5 5.5v13M14.5 5.5v13M8 12H5.5M6.5 11l-1 1 1 1M16 12h2.5M17.5 11l1 1-1 1"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Horloge", TRANS(R"(<path stroke="A" d="M12 12V7.5M12 12l3.5 2.5"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Stores", TRANS(R"(<path stroke="A" d="M3.5 9h17M3.5 12.5h17M3.5 16h17"/>)")},
        {"Montage/Transition sur la coupe la plus proche/Glissement vers la gauche", R"(<rect x="9" y="5.5" width="12" height="13" rx="1.5"/><rect stroke="A" x="3" y="5.5" width="8" height="13" rx="1.5"/><path stroke="A" d="M16.5 12H13M14.5 10.5 13 12l1.5 1.5"/>)"},
        {"Montage/Transition sur la coupe la plus proche/Glissement vers la droite", R"(<rect x="3" y="5.5" width="12" height="13" rx="1.5"/><rect stroke="A" x="13" y="5.5" width="8" height="13" rx="1.5"/><path stroke="A" d="M7.5 12H11M9.5 10.5 11 12l-1.5 1.5"/>)"},
        {"Montage/Transition sur la coupe la plus proche/Glissement vers le haut", R"(<rect x="3.5" y="3" width="17" height="12" rx="1.5"/><rect stroke="A" x="3.5" y="13" width="17" height="8" rx="1.5"/><path stroke="A" d="M12 11V7.5M10.5 9 12 7.5 13.5 9"/>)"},
        {"Montage/Transition sur la coupe la plus proche/Zoom", TRANS(R"(<rect stroke="A" x="9" y="9.5" width="6" height="5" rx="1"/><path d="M5.5 7.5l2.5 2M18.5 7.5l-2.5 2M5.5 16.5l2.5-2M18.5 16.5l-2.5-2"/>)")},
        // marqueurs
        {"Montage/Marqueurs/Ajouter un marqueur", MARQUEUR R"(<path stroke="A" d="M12 6.5v6M9 9.5h6"/>)"},
        {"Montage/Marqueurs/Marqueur suivant", R"(<path d="M3.5 4h8v7.5l-4 4-4-4z"/><path stroke="A" d="M14 12h7M18.5 9.5 21 12l-2.5 2.5"/>)"},
        {"Montage/Marqueurs/Marqueur précédent", R"(<path d="M12.5 4h8v7.5l-4 4-4-4z"/><path stroke="A" d="M10 12H3M5.5 9.5 3 12l2.5 2.5"/>)"},
        {"Montage/Marqueurs/Marqueurs sur le rythme de la musique…", R"(<path d="M3.5 3.5h6v6l-3 3-3-3zM14.5 3.5h6v6l-3 3-3-3z"/><path stroke="A" d="M10 21v-5.5l6-1.5v5.5"/><circle stroke="A" cx="8.5" cy="21" r="1.5"/><circle stroke="A" cx="14.5" cy="19.5" r="1.5"/>)"},
        {"Montage/Marqueurs/Copier les chapitres pour YouTube", R"(<path d="M10 6.5h10M10 12h10M10 17.5h10"/><path stroke="A" d="M4 4.5v4l3-2zM4 10v4l3-2zM4 15.5v4l3-2z"/>)"},
        {"Montage/Marqueurs/Supprimer tous les marqueurs", MARQUEUR R"(<path stroke="A" d="M9.5 7l5 5M14.5 7l-5 5"/>)"},
        // Sous-titres
        {"Sous-titres/Sous-titres automatiques…", ECRAN R"(<path d="M7 13.5h6M15.5 13.5h1.5M7 16.5h3M12.5 16.5h4.5"/><path stroke="A" d="M16 6.5l.8 1.7 1.7.8-1.7.8-.8 1.7-.8-1.7-1.7-.8 1.7-.8z"/>)"},
        {"Sous-titres/Traduire les sous-titres…", R"(<path d="M3.5 16.5 7 7l3.5 9.5M4.8 13h4.4"/><path stroke="A" d="M13 8.5h8M17 7v1.5c0 4-2 6.5-4 7.5M15.5 12c1 2 2.5 3.5 5 4.5"/>)"},
        {"Sous-titres/Rechercher dans ce qui est dit…", R"(<path d="M11 15H8.5l-3.5 3v-3H4a1.5 1.5 0 0 1-1.5-1.5v-8A1.5 1.5 0 0 1 4 4h11.5A1.5 1.5 0 0 1 17 5.5V8"/><circle stroke="A" cx="16" cy="14.5" r="3.5"/><path stroke="A" d="M18.5 17 21 19.5"/>)"},
        {"Sous-titres/Importer des sous-titres (.srt)…", R"(<rect x="3" y="10" width="18" height="10.5" rx="1.5"/><path d="M6.5 16.5h5M14 16.5h3.5"/><path stroke="A" d="M12 2.5V8M9.5 5.5 12 8l2.5-2.5"/>)"},
        {"Sous-titres/Exporter les sous-titres (.srt)…", R"(<rect x="3" y="10" width="18" height="10.5" rx="1.5"/><path d="M6.5 16.5h5M14 16.5h3.5"/><path stroke="A" d="M12 8V2.5M9.5 5 12 2.5 14.5 5"/>)"},
        {"Sous-titres/Couleurs des sous-titres…", R"(<path d="M12 3.5a8.5 8.5 0 0 0 0 17c1.2 0 1.8-.8 1.5-1.8-.4-1.3.4-2.7 1.9-2.7H18a2.5 2.5 0 0 0 2.5-2.5A8.5 8.5 0 0 0 12 3.5z"/><path stroke="A" d="M7.5 11h.01M10 7.5h.01M14.5 7.5h.01"/>)"},
        // Lecture
        {"Lecture/Lecture / pause", R"(<path stroke="A" d="M4.5 6v12l8-6z"/><path d="M15.5 6v12M19.5 6v12"/>)"},
        {"Lecture/Lire en arrière (J)", R"(<path stroke="A" d="M17 5.5v13L6.5 12z"/>)"},
        {"Lecture/Arrêter (K)", R"(<rect stroke="A" x="6.5" y="6.5" width="11" height="11" rx="1.5"/>)"},
        {"Lecture/Lire en avant, plus vite à chaque appui (L)", R"(<path stroke="A" d="M3.5 6v12l8-6zM12.5 6v12l8-6z"/>)"},
        {"Lecture/Aperçu agrandi", R"(<path d="M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"/><path stroke="A" d="M4 4l5 5M20 4l-5 5M4 20l5-5M20 20l-5-5"/>)"},
        {"Lecture/Image précédente", "=image_prec"},
        {"Lecture/Image suivante", "=image_suiv"},
        {"Lecture/Aller au début", "=debut"},
        {"Lecture/Aller à la fin", "=fin"},
        // Affichage
        {"Affichage/Aperçu avec les copies allégées", R"(<rect x="3" y="6" width="12.5" height="12" rx="1.5"/><path d="M6.5 6v12"/><path stroke="A" d="M20.5 4 17.5 10h3.5L18 16"/>)"},
        {"Affichage/Zoom avant sur la ligne de temps", "=zoom_plus"},
        {"Affichage/Zoom arrière sur la ligne de temps", "=zoom_moins"},
        {"Affichage/Voir tout le montage", "=ajuster"},
        {"Affichage/Personnaliser la barre d'outils…", R"(<rect x="3" y="4" width="18" height="6" rx="1.5"/><path d="M6.5 7h.01M10 7h.01M13.5 7h.01"/><path stroke="A" d="M8 20.5l.8-3.3 7-7 2.5 2.5-7 7z"/>)"},
        {"Affichage/Histogramme et vectorscope", R"(<path d="M3.5 20.5h17"/><path stroke="A" d="M3.5 20 7 13l3 3 3.5-9 3.5 6 3.5 7"/>)"},
        {"Affichage/Thème/Comme Windows", R"(<circle cx="12" cy="12" r="8"/><path stroke="none" fill="A" d="M12 4a8 8 0 0 1 0 16z"/>)"},
        {"Affichage/Thème/Clair", "=soleil"},
        {"Affichage/Thème/Sombre", "=lune"},
        {"Affichage/Hauteur des pistes/Petite", R"(<path d="M3.5 6h17M3.5 18h17"/><rect stroke="A" x="3.5" y="10.5" width="17" height="3" rx="1"/>)"},
        {"Affichage/Hauteur des pistes/Moyenne", R"(<path d="M3.5 4.5h17M3.5 19.5h17"/><rect stroke="A" x="3.5" y="8.5" width="17" height="7" rx="1"/>)"},
        {"Affichage/Hauteur des pistes/Grande", R"(<path d="M3.5 3h17M3.5 21h17"/><rect stroke="A" x="3.5" y="6" width="17" height="12" rx="1.2"/>)"},
        {"Affichage/Langue/Comme Windows", R"(<circle cx="12" cy="12" r="8.5"/><path d="M3.5 12h17M12 3.5c-2.5 2.5-3.5 5.5-3.5 8.5s1 6 3.5 8.5c2.5-2.5 3.5-5.5 3.5-8.5s-1-6-3.5-8.5"/>)"},
        {"Affichage/Langue/Français", R"(<rect x="2.5" y="5" width="19" height="14" rx="2"/>)" TEXTE_DANS("FR", "8.5")},
        {"Affichage/Langue/English", R"(<rect x="2.5" y="5" width="19" height="14" rx="2"/>)" TEXTE_DANS("EN", "8.5")},
        {"Affichage/Taille de l'interface/75 % (très compacte)", TAILLE_UI("75")},
        {"Affichage/Taille de l'interface/85 % (compacte, petits écrans)", TAILLE_UI("85")},
        {"Affichage/Taille de l'interface/100 % (normale)", TAILLE_UI("100")},
        {"Affichage/Taille de l'interface/115 %", TAILLE_UI("115")},
        {"Affichage/Taille de l'interface/125 %", TAILLE_UI("125")},
        {"Affichage/Taille de l'interface/150 %", TAILLE_UI("150")},
        {"Affichage/Taille de l'interface/200 %", TAILLE_UI("200")},
        {"Affichage/Taille des icônes des outils/Petites", R"(<rect stroke="A" x="9" y="9" width="6" height="6" rx="1"/>)"},
        {"Affichage/Taille des icônes des outils/Normales", R"(<rect stroke="A" x="7.5" y="7.5" width="9" height="9" rx="1.5"/>)"},
        {"Affichage/Taille des icônes des outils/Grandes", R"(<rect stroke="A" x="5.5" y="5.5" width="13" height="13" rx="2"/>)"},
        {"Affichage/Taille des icônes des outils/Très grandes", R"(<rect stroke="A" x="3.5" y="3.5" width="17" height="17" rx="2.5"/>)"},
        // IA
        {"IA/Enlever un texte (IA)…", R"(<path d="M4 6.5V4.5h12v2M10 4.5V18"/><path stroke="A" d="M14.5 14.5l5.5 5.5M20 14.5l-5.5 5.5"/>)"},
        {"IA/Enlever un élément (IA)…", R"(<path d="M9.5 3.5 16 7v7l-6.5 3.5L3 14V7z"/><path d="M3 7l6.5 3.5L16 7M9.5 10.5v7"/><path stroke="A" d="M15.5 15.5l5 5M20.5 15.5l-5 5"/>)"},
        {"IA/Remettre l'image d'origine (textes et éléments)", T_ECRAN(R"(<path stroke="A" d="M10 9 7.5 11.5 10 14"/><path stroke="A" d="M7.5 11.5h6a2.5 2.5 0 0 1 0 5H12"/>)")},
        {"IA/Détourer la personne (IA)", R"(<circle cx="12" cy="8.5" r="3.5"/><path d="M5.5 20.5a6.5 6.5 0 0 1 13 0"/><rect stroke="A" x="2.5" y="2.5" width="19" height="19" rx="2" stroke-dasharray="2.5 2.5"/>)"},
        {"IA/Enlever la voix (garder la musique)", MICRO R"(<path stroke="A" d="M3.5 3.5l17 17"/>)"},
        {"IA/Garder seulement la voix", MICRO R"(<path stroke="A" d="M2.5 9v4M21.5 9v4"/>)"},
        {"IA/Son d'origine", "=son"},
        {"IA/Installer le moteur IA…", PUCE R"(<path stroke="A" d="M12 9v6M9.5 12.5 12 15l2.5-2.5"/>)"},
        {"IA/Réglages de l'IA…", PUCE TEXTE_DANS("IA", "7")},
        // Aide
        {"Aide/Guide de Pixane Video", R"(<path d="M4 5.5A1.5 1.5 0 0 1 5.5 4H11v16H5.5A1.5 1.5 0 0 1 4 18.5zM13 4h5.5A1.5 1.5 0 0 1 20 5.5v13a1.5 1.5 0 0 1-1.5 1.5H13z"/><path stroke="A" d="M15.5 8.5h2M15.5 12h2"/>)"},
        {"Aide/Tutoriels", R"(<rect x="3" y="4.5" width="18" height="12.5" rx="1.5"/><path d="M8 20.5h8"/><path stroke="A" d="M10.5 8v5.5l4.5-2.75z"/>)"},
        {"Aide/Raccourcis", R"(<rect x="2.5" y="6" width="19" height="12" rx="1.5"/><path d="M6 9.5h.01M9.5 9.5h.01M13 9.5h.01M16.5 9.5h.01M6 13h.01M18 13h.01"/><path stroke="A" d="M8.5 14.5h7"/>)"},
        {"Aide/Rechercher une mise à jour…", FLECHES_TOUR},
        {"Aide/Vérifier les mises à jour au démarrage", FLECHES_TOUR R"(<path d="M9 12l2 2 4-4"/>)"},
        {"Aide/Ouvrir le dossier des journaux", R"(<path d="M3.5 18.5V6a1.5 1.5 0 0 1 1.5-1.5h4l2 2.5h8A1.5 1.5 0 0 1 20.5 8.5v10A1.5 1.5 0 0 1 19 20H5a1.5 1.5 0 0 1-1.5-1.5z"/><path stroke="A" d="M8 12h8M8 15.5h5"/>)"},
        {"Aide/À propos de Pixane Video", "=info"},
    };
    return d;
}

#undef CADRE
#undef ECRAN
#undef MARQUEUR
#undef MICRO
#undef PUCE
#undef DOC
#undef FLECHES_TOUR
#undef TEXTE_DANS
#undef TAILLE_UI
#undef T_ECRAN
#undef TRANS
