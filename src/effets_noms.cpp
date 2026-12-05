#include "effets_noms.h"

QStringList EffetsNoms::categories()
{
    return {"lumiere", "flou", "deformation", "style", "retro"};
}

QString EffetsNoms::categorie(const QString &id)
{
    if (id == "lumiere") return tr("Lumière");
    if (id == "flou") return tr("Flou");
    if (id == "deformation") return tr("Déformation");
    if (id == "style") return tr("Style");
    if (id == "retro") return tr("Rétro");
    if (id == "son") return tr("Son");
    return id;
}

QString EffetsNoms::effet(const QString &id)
{
    if (id == "lueur") return tr("Lueur");
    if (id == "diffusion") return tr("Diffusion douce");
    if (id == "fuite") return tr("Fuite de lumière");
    if (id == "rayons") return tr("Rayons de lumière");
    if (id == "halo") return tr("Halo d'objectif");
    if (id == "flou_direction") return tr("Flou de mouvement");
    if (id == "flou_radial") return tr("Flou radial (zoom)");
    if (id == "flou_tournant") return tr("Flou tournant");
    if (id == "tilt_shift") return tr("Effet maquette (tilt-shift)");
    if (id == "vague") return tr("Vagues");
    if (id == "ondulation") return tr("Ondulation (goutte d'eau)");
    if (id == "tourbillon") return tr("Tourbillon");
    if (id == "fisheye") return tr("Objectif fisheye");
    if (id == "miroir") return tr("Miroir");
    if (id == "kaleidoscope") return tr("Kaléidoscope");
    if (id == "tremblement") return tr("Caméra qui tremble");
    if (id == "chaleur") return tr("Air chaud (mirage)");
    if (id == "pixeliser") return tr("Pixeliser");
    if (id == "demi_teinte") return tr("Demi-teinte (points)");
    if (id == "bd") return tr("Bande dessinée");
    if (id == "crayon") return tr("Dessin au crayon");
    if (id == "posteriser") return tr("Postériser");
    if (id == "relief") return tr("Relief");
    if (id == "contours_neon") return tr("Contours néon");
    if (id == "peinture") return tr("Peinture à l'huile");
    if (id == "vhs") return tr("Cassette VHS");
    if (id == "vieux_film") return tr("Vieux film");
    if (id == "crt") return tr("Vieil écran de télé");
    if (id == "decalage_rvb") return tr("Couleurs décalées (RVB)");
    if (id == "duotone") return tr("Duotone");
    if (id == "noir_blanc") return tr("Noir et blanc argentique");
    if (id == "son_echo") return tr("Écho");
    if (id == "son_salle") return tr("Salle (réverbération)");
    if (id == "son_telephone") return tr("Téléphone");
    if (id == "son_radio") return tr("Vieille radio");
    if (id == "son_graves") return tr("Graves");
    if (id == "son_aigus") return tr("Aigus");
    if (id == "son_infrabasses") return tr("Basses profondes");
    if (id == "son_clarte") return tr("Clarté (brillance)");
    if (id == "son_sifflantes") return tr("Moins de sifflantes");
    if (id == "son_compresseur") return tr("Compresseur");
    if (id == "son_stereo") return tr("Stéréo élargie");
    if (id == "son_chorus") return tr("Chorus");
    if (id == "son_flanger") return tr("Flanger");
    if (id == "son_phaser") return tr("Phaser");
    if (id == "son_tremolo") return tr("Trémolo");
    if (id == "son_vibrato") return tr("Vibrato");
    if (id == "son_tourne") return tr("Son qui tourne (gauche-droite)");
    if (id == "son_abime") return tr("Son abîmé (bits)");
    return id;
}

QString EffetsNoms::description(const QString &id)
{
    if (id == "lueur") return tr("Les parties claires rayonnent autour d'elles.");
    if (id == "diffusion") return tr("Image douce et lumineuse, comme un rêve.");
    if (id == "fuite") return tr("Taches de lumière colorée qui glissent sur les bords, comme une pellicule voilée.");
    if (id == "rayons") return tr("Rayons qui partent des parties claires, depuis un point choisi.");
    if (id == "halo") return tr("Lumière vive et reflets de l'objectif sur une ligne à travers l'image.");
    if (id == "flou_direction") return tr("Traînée dans une direction, comme un mouvement rapide.");
    if (id == "flou_radial") return tr("Flou qui part d'un point, comme un zoom pendant la prise de vue.");
    if (id == "flou_tournant") return tr("Flou qui tourne autour d'un point.");
    if (id == "tilt_shift") return tr("Une bande nette, le reste flou : la scène ressemble à une maquette.");
    if (id == "vague") return tr("L'image ondule, comme vue à travers l'eau.");
    if (id == "ondulation") return tr("Cercles qui partent d'un point, comme une goutte dans l'eau.");
    if (id == "tourbillon") return tr("L'image tourne en spirale autour d'un point.");
    if (id == "fisheye") return tr("Image bombée (ou creusée), comme un objectif très grand angle.");
    if (id == "miroir") return tr("Une moitié de l'image reflétée sur l'autre.");
    if (id == "kaleidoscope") return tr("L'image répétée en étoile, comme dans un kaléidoscope.");
    if (id == "tremblement") return tr("La caméra bouge comme tenue à la main, ou secouée.");
    if (id == "chaleur") return tr("L'image tremble comme au-dessus d'une route chaude.");
    if (id == "pixeliser") return tr("Gros carrés de couleur.");
    if (id == "demi_teinte") return tr("Points d'imprimerie, comme dans un vieux journal ou un comics.");
    if (id == "bd") return tr("Aplats de couleur et traits noirs.");
    if (id == "crayon") return tr("Dessin au crayon sur papier blanc.");
    if (id == "posteriser") return tr("Peu de couleurs, en aplats, comme une affiche.");
    if (id == "relief") return tr("L'image semble gravée dans du métal.");
    if (id == "contours_neon") return tr("Les contours brillent comme des tubes néon.");
    if (id == "peinture") return tr("Touches de pinceau, comme une peinture à l'huile.");
    if (id == "vhs") return tr("Image de vieille cassette vidéo : couleurs qui bavent, lignes, bande qui saute.");
    if (id == "vieux_film") return tr("Pellicule ancienne : sépia, rayures, poussières, image qui scintille.");
    if (id == "crt") return tr("Écran de télévision ancien : lignes, bords arrondis, petits points de couleur.");
    if (id == "decalage_rvb") return tr("Le rouge et le bleu se séparent de l'image.");
    if (id == "duotone") return tr("Deux couleurs seulement : une pour les ombres, une pour les lumières.");
    if (id == "noir_blanc") return tr("Noir et blanc contrasté, avec le filtre de couleur des photographes.");
    if (id == "son_echo") return tr("Le son se répète, de plus en plus faible, comme en montagne.");
    if (id == "son_salle") return tr("Le son résonne comme dans une pièce, une salle ou une église.");
    if (id == "son_telephone") return tr("Voix au téléphone : sans graves ni aigus.");
    if (id == "son_radio") return tr("Son de vieux poste de radio, étroit et un peu grésillant.");
    if (id == "son_graves") return tr("Monte ou baisse les sons graves (en décibels).");
    if (id == "son_aigus") return tr("Monte ou baisse les sons aigus (en décibels).");
    if (id == "son_infrabasses") return tr("Renforce les basses les plus profondes (musique, explosions).");
    if (id == "son_clarte") return tr("Ajoute de la brillance : la voix ou la musique paraît plus nette.");
    if (id == "son_sifflantes") return tr("Adoucit les « s » et « ch » trop sifflants d'une voix.");
    if (id == "son_compresseur") return tr("Rapproche les passages forts et faibles : le son est plus régulier.");
    if (id == "son_stereo") return tr("Écarte la gauche et la droite : le son paraît plus large.");
    if (id == "son_chorus") return tr("Le son semble joué par plusieurs à la fois.");
    if (id == "son_flanger") return tr("Effet de souffle qui balaie le son, comme un avion qui passe.");
    if (id == "son_phaser") return tr("Le son ondule doucement, effet des années 70.");
    if (id == "son_tremolo") return tr("Le volume monte et descend régulièrement.");
    if (id == "son_vibrato") return tr("La hauteur du son oscille légèrement.");
    if (id == "son_tourne") return tr("Le son passe d'un côté à l'autre, de gauche à droite.");
    if (id == "son_abime") return tr("Son de vieux jeu vidéo ou d'enregistrement abîmé.");
    return {};
}

QString EffetsNoms::reglage(const QString &cle)
{
    if (cle == "seuil") return tr("Seuil");
    if (cle == "rayon") return tr("Rayon");
    if (cle == "intensite") return tr("Intensité");
    if (cle == "force") return tr("Force");
    if (cle == "teinte") return tr("Teinte");
    if (cle == "vitesse") return tr("Vitesse");
    if (cle == "taille") return tr("Taille");
    if (cle == "x") return tr("Position X");
    if (cle == "y") return tr("Position Y");
    if (cle == "longueur") return tr("Longueur");
    if (cle == "angle") return tr("Angle");
    if (cle == "position") return tr("Position");
    if (cle == "largeur") return tr("Largeur");
    if (cle == "flou") return tr("Flou");
    if (cle == "saturation") return tr("Saturation");
    if (cle == "amplitude") return tr("Amplitude");
    if (cle == "mode") return tr("Mode");
    if (cle == "segments") return tr("Segments");
    if (cle == "rotation") return tr("Rotation");
    if (cle == "couleurs") return tr("Couleurs");
    if (cle == "niveaux") return tr("Niveaux");
    if (cle == "traits") return tr("Traits");
    if (cle == "fond") return tr("Image d'origine");
    if (cle == "pinceau") return tr("Pinceau");
    if (cle == "sepia") return tr("Sépia");
    if (cle == "lignes") return tr("Lignes");
    if (cle == "courbure") return tr("Courbure");
    if (cle == "masque") return tr("Points de couleur");
    if (cle == "decalage") return tr("Décalage");
    if (cle == "ombres") return tr("Ombres");
    if (cle == "lumieres") return tr("Lumières");
    if (cle == "contraste") return tr("Contraste");
    if (cle == "filtre") return tr("Filtre");
    if (cle == "delai") return tr("Délai (ms)");
    if (cle == "gain") return tr("Gain (dB)");
    if (cle == "profondeur") return tr("Profondeur");
    if (cle == "rapport") return tr("Rapport");
    if (cle == "bits") return tr("Bits");
    return cle;
}

QStringList EffetsNoms::choix(const QString &effet, const QString &cle)
{
    if (effet == "miroir" && cle == "mode")
        return {tr("Gauche sur droite"), tr("Droite sur gauche"), tr("Haut sur bas"), tr("Quatre coins")};
    if (cle == "couleurs")
        return {tr("Noir et blanc"), tr("En couleurs")};
    if (effet == "noir_blanc" && cle == "filtre")
        return {tr("Aucun"), tr("Rouge (ciel sombre)"), tr("Jaune"), tr("Vert"), tr("Bleu")};
    return {};
}
