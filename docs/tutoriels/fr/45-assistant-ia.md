# 45. Faire le montage avec un assistant IA

**But :** demander des changements avec des phrases (« mets un fondu entre les deux vidéos ») et garder la main sur le
résultat.

**Il faut :** un assistant IA installé sur l'ordinateur : Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio, ou un
autre assistant compatible MCP. La plupart demandent un compte. **Durée :** environ 10 minutes.

## Étape 1 : brancher l'assistant

- **Édition > Préférences…**, rubrique **Intelligence artificielle**, tout en bas.
- Cliquer sur le bouton de son assistant : Claude (**1**), ou Codex, Gemini CLI, LM Studio (**2**).
- Cliquer sur **OK**, puis fermer l'assistant et le relancer. C'est à faire une seule fois.

![Les boutons Brancher dans les Préférences](images/45-1.webp)

Pour un autre assistant (Cursor, VS Code avec Copilot…) : **Copier le texte d'installation** (**3**) et le suivre.

> Avec Claude Code, il y a plus simple : **IA > Ouvrir Claude Code (piloter Pixane Video)**, déjà branché.

## Étape 2 : demander

- Laisser Pixane Video ouvert, avec le montage.
- Écrire dans l'assistant ce que l'on veut, par exemple : « Mets un fondu enchaîné entre les deux vidéos, ajoute le titre
  Vacances 2026 en jaune pendant 3 secondes, et termine par un fondu au noir. »

La pastille **Assistant IA**, en bas de la fenêtre, est verte quand l'assistant est connecté.

## Étape 3 : garder ou refuser

![Les changements faits par l'assistant](images/45-2.webp)

- Chaque changement s'ajoute dans le panneau **Changements de l'assistant** (**1**).
- **Garder** les accepte tous.
- **Tout refuser** remet le montage comme il était avant le premier changement.
- **Ctrl + Z** annule seulement le dernier.

## Ce qu'il peut faire

Lire le montage, importer et poser des médias, couper, rogner, déplacer, supprimer, ajouter titres, transitions, fondus et
marqueurs, régler volume, vitesse et couleurs, et préparer une exportation. Pour les sous-titres automatiques et **Enlever un
texte**, il ouvre la fenêtre : c'est vous qui lancez le calcul.

## Si ça ne marche pas

- **L'assistant ne voit pas Pixane Video** : vérifier que Pixane Video est ouvert et que **Laisser un assistant IA piloter
  Pixane Video** est coché, puis relancer l'assistant.
- **LM Studio ne fait rien** : activer `pixane-video` dans les outils de la conversation, avec un modèle qui sait utiliser
  des outils.
- **L'assistant se trompe** : **Tout refuser**, puis redemander avec plus de détails (le moment, la durée, la couleur).

Pixane Video n'envoie rien sur Internet ; ce que vous écrivez à l'assistant suit les règles de cet assistant.

---

*Vidéos : Los Muertos Crew et Efrem Efre, sur [Pexels](https://www.pexels.com).*
