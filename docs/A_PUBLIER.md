# À publier — changements depuis la dernière publication

Carnet tenu à chaque modification (même méthode que Pixane Photo) : on ne publie que quand Christophe le dit, après
plusieurs modifications. Ce jour-là, tout ce qui est listé ici sert à écrire le README, les notes de version, etc. ;
puis le carnet est vidé (en gardant la « Dernière publication » à jour).

**Dernière publication : 0.25.0** (15/12/2026, pré-version « non finie », signée : pixane-maj.json + .sig).
Les installateurs gardent le numéro 0.25.0 jusqu'à la prochaine publication.

## Nouveautés

- **Piloter Pixane Video par un assistant IA** (Préférences > IA, décoché par défaut) : un assistant compatible MCP
  (Claude Code, Claude Desktop…) lit le montage et le modifie avec 25 outils (importer, poser, couper, rogner, déplacer,
  titres, transitions, fondus, volume, vitesse, effets, marqueurs, image du montage, exportation, sous-titres…). Serveur
  local seulement (127.0.0.1, jeton), relais `pixane-mcp.exe` ; chaque changement dans Annuler et dans le panneau
  « Changements de l'assistant » (Garder / Tout refuser). EN : *Controlling Pixane Video with an AI assistant*.
- **Journal de fonctionnement et « Signaler un bug »** (Aide > Journal de fonctionnement…) : journal toujours actif,
  gardé 60 jours et 50 Mo, sans rien de personnel (chemins, adresses, noms remplacés) ; fenêtre avec erreurs en rouge,
  parties, période, recherche, suivi en direct ; mode dépannage jusqu'à la fermeture (commandes, blocages, mémoire,
  fichiers traités) ; fiche de bug préparée et page « New issue » de GitHub ouverte (rien n'est envoyé tout seul).
  Plus de fichiers .dmp. EN : *Activity log and “Report a bug”*.
- **Traduire Pixane Video dans une autre langue** (Préférences > Affichage > Traduire Pixane Video dans une autre langue, partie qui se déplie) :
  classeur Excel à remplir (français, anglais, traduction ; reprise d'une langue commencée), chargé pour l'essayer sur
  son PC, textes abîmés écartés ; les langues livrées s'ajoutent d'elles-mêmes à la liste avec leur part traduite, texte
  absent en anglais ; aidants dans « À propos » et le README. EN : *Translating Pixane Video into another language*.
- **Préférences à la façon de TwinPanel** : rubriques en liste à gauche, page à droite (titre, libellés au-dessus
  des champs), « Traduire Pixane Video dans une autre langue » qui se déplie dans Affichage ; **police** et **taille du
  texte** réglables (9 à 28 points), appliquées tout de suite dans toutes les fenêtres.

## Corrections

## Le jour de la publication

- [ ] Numéro de version (`CMakeLists.txt` et ligne en tête des guides) selon la règle A.B.C.
- [ ] `python outils/readme.py` (guide recopié dans les README), « Ce que Pixane Video sait faire » à jour.
- [ ] FEUILLE_DE_ROUTE : « Dernière version publiée » ; Issue « Feuille de route » sur GitHub.
- [ ] **Signature** : après l'installateur, `signer-version.cmd` (dans D:\clone adobe premier, choix 1 = Video) puis joindre
      `pixane-maj.json` et `pixane-maj.json.sig` (publication\installateur) à la release, avec l'installateur.
- [ ] **Traductions** (le même jour que la version qui contient le bouton) : Issue épinglée « Help translate Pixane
      Video into your language » (étiquettes help wanted et translation), lien dans les notes de la version, sujet
      « translation » sur le dépôt ; ligne dans la feuille de route. Weblate / Crowdin : gratuits seulement pour les
      licences « open source » au sens strict (pas la Licence Pixane) : ne pas compter dessus.
- [ ] Installateur, push, release GitHub (pré-version tant que 0.x ; notes « ## Nouveautés » / « ## Corrections »
      puis anglais, sans pied « Generated with Claude Code ») ; page de l'organisation ; ligne au JOURNAL ; puis vider
      ce carnet.
