# 38. Égaliseur, compresseur et plugins d'une piste

**But :** rendre une voix plus claire et plus régulière, ou corriger le son de toute une piste (graves, aigus,
sifflements), avec en plus des effets de son d'autres éditeurs (VST3, CLAP).

**Il faut :** un clip de son (voix, musique) sur une piste audio. **Durée :** environ 10 minutes.

## Étape 1 : ouvrir les réglages de la piste

- **Clic droit sur l'en-tête de la piste audio** (A1, A2…) > **Égaliseur, compresseur et plugins de la piste A1…**
- Les réglages s'appliquent à **tous les clips de la piste** et s'entendent tout de suite pendant la lecture.

## Étape 2 : égaliseur et compresseur

- **Réglage tout fait** (**1**) : Voix plus claire, Voix plus chaude, Moins de grondement (vent, pas, ronflement), Plus
  de graves, Musique plus brillante, Moins de sifflements (s, ch), Radio, téléphone.
- Ou les cinq curseurs (**2**) de −12 à +12 dB : **Graves** (80 Hz), **Bas-médiums** (250 Hz), **Médiums** (1 kHz),
  **Présence** (4 kHz), **Aigus** (12 kHz). Un clic sur le nom d'un curseur le remet à 0 dB.
- **Compresseur** (**3**) : Léger, Moyen ou Fort. Il rapproche les passages forts et faibles : une voix s'entend mieux
  et plus régulièrement.

![L'égaliseur et le compresseur de la piste](images/38-1.webp)

Un limiteur évite la saturation quand le son est monté. **Tout remettre à plat** remet l'égaliseur et le compresseur à
zéro ; **Annuler** remet les réglages d'avant.

## Étape 3 : des plugins (facultatif)

- **Ajouter…** (**4**) : les plugins de son **VST3** ou **CLAP** installés sur l'ordinateur (réverbération, débruiteur,
  de-esser, effets de voix…). Seuls les effets sont proposés, pas les instruments.
- **Régler…** (ou double clic) ouvre la fenêtre du plugin. Le son passe par les plugins de haut en bas (**Monter** /
  **Descendre**) ; la case coupe un plugin sans le retirer.

Après avoir installé d'autres plugins : **Chercher à nouveau les plugins installés**. Ils servent aussi à
l'exportation. Les plugins ne sont pas livrés avec Pixane Video : chacun garde la licence de son éditeur.

## Si ça ne marche pas

- **Le menu dit « (réglés) »** : la piste a déjà un égaliseur, un compresseur ou des plugins.
- **Un plugin n'apparaît pas** : vérifier qu'il est dans `C:\Program Files\Common Files\VST3` (ou `…\CLAP`) ou dans le
  dossier **Plugins audio** des Préférences, puis **Chercher à nouveau les plugins installés**.
- **Essayer un nouveau plugin** : enregistrez d'abord votre projet ; un plugin qui plante pendant la lecture peut fermer
  Pixane Video.

---

*Voix : freesound_community, sur [Pixabay](https://pixabay.com).*
