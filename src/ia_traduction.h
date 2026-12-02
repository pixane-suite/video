// Traduction de textes (sous-titres) : pixane-ia traduire <entrée.json> <sortie.json> <dossier modèle> [dossier 2]
// Modèles Opus-MT (université d'Helsinki, Apache-2.0 / CC-BY-4.0), version ONNX quantifiée (dépôts Xenova), une paire
// de langues par dossier (encoder_model_quantized.onnx, decoder_model_quantized.onnx, source.spm, target.spm,
// vocab.json, config.json). Deux dossiers : traduction en deux temps (par l'anglais). Découpe en morceaux par
// sentencepiece (Google, Apache-2.0). Calcul sur le processeur (ONNX Runtime).
// Entrée : {"textes": ["…", …]} ; sortie : {"textes": ["…", …]} ; lignes « progression i n » pendant le calcul.
#pragma once

int traduire(int argc, wchar_t **argv);
