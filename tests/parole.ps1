# Fabrique deux fichiers de parole pour les essais des sous-titres automatiques, avec les voix de Windows
# (français : Hortense, anglais : Zira). Usage : powershell -File parole.ps1 <dossier>
param([string]$dossier)
Add-Type -AssemblyName System.Speech
$format = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(44100,
    [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Stereo)
$voix = New-Object System.Speech.Synthesis.SpeechSynthesizer
$voix.SelectVoiceByHints([System.Speech.Synthesis.VoiceGender]::NotSet, [System.Speech.Synthesis.VoiceAge]::NotSet,
    0, [Globalization.CultureInfo]::GetCultureInfo("fr-FR"))
$voix.SetOutputToWaveFile((Join-Path $dossier "parole_fr.wav"), $format)
$voix.Speak("Bonjour et bienvenue. Aujourd'hui, nous allons monter une petite vidéo de vacances. " +
    "Le soleil brillait sur la plage et les enfants jouaient dans les vagues.")
$voix.SetOutputToNull()
$voix.SelectVoiceByHints([System.Speech.Synthesis.VoiceGender]::NotSet, [System.Speech.Synthesis.VoiceAge]::NotSet,
    0, [Globalization.CultureInfo]::GetCultureInfo("en-US"))
$voix.SetOutputToWaveFile((Join-Path $dossier "parole_en.wav"), $format)
$voix.Speak("Hello and welcome. Today we are going to edit a short holiday video. " +
    "The sun was shining on the beach and the children were playing in the waves.")
$voix.SetOutputToNull()
