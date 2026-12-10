# 38. Equaliser, compressor and plugins of a track

**Goal:** make a voice clearer and more even, or fix the sound of a whole track (bass, treble, sibilance), plus sound
effects from other publishers (VST3, CLAP).

**You need:** a sound clip (voice, music) on an audio track. **Time:** about 10 minutes.

## Step 1: open the track settings

- **Right-click the audio track header** (A1, A2…) > **Equaliser, compressor and plugins of track A1…**
- The settings apply to **all clips on the track** and can be heard right away during playback.

## Step 2: equaliser and compressor

- **Preset** (**1**): Clearer voice, Warmer voice, Less rumble (wind, footsteps, hum), More bass, Brighter music, Less
  hissing (s, sh), Radio, telephone.
- Or the five sliders (**2**) from −12 to +12 dB: **Bass** (80 Hz), **Low mids** (250 Hz), **Mids** (1 kHz),
  **Presence** (4 kHz), **Treble** (12 kHz). A click on a slider's name puts it back to 0 dB.
- **Compressor** (**3**): Light, Medium or Strong. It brings loud and quiet passages closer together: a voice is heard
  better and more evenly.

![The track's equaliser and compressor](images/38-1.webp)

A limiter prevents clipping when the sound is raised. **Reset all to flat** sets the equaliser and compressor back to
zero; **Cancel** restores the previous settings.

## Step 3: plugins (optional)

- **Add…** (**4**): the **VST3** or **CLAP** sound plugins installed on the computer (reverb, denoiser, de-esser, voice
  effects…). Only effects are offered, not instruments.
- **Adjust…** (or double-click) opens the plugin's window. Sound goes through the plugins from top to bottom (**Move
  up** / **Move down**); the box turns a plugin off without removing it.

After installing more plugins: **Search the installed plugins again**. They are also used when exporting. Plugins are
not shipped with Pixane Video: each keeps its publisher's licence.

## If it doesn't work

- **The menu says "(set)"**: the track already has an equaliser, compressor or plugins.
- **A plugin doesn't show up**: check it is in `C:\Program Files\Common Files\VST3` (or `…\CLAP`) or in the **Audio
  plugins** folder in Preferences, then **Search the installed plugins again**.
- **Trying a new plugin**: save your project first; a plugin that crashes during playback can close Pixane Video.

---

*Voice: freesound_community, on [Pixabay](https://pixabay.com).*
