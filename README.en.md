<p align="center"><img src="ressources/pixane-video-256.png" alt="Pixane Video" width="128"></p>

# Pixane Video

[Français](README.md) · **English**

Part of the **[Pixane Suite](https://github.com/pixane-suite)**: free programs that look alike and share the same AI engine. Pixane Video is the second one, after [Pixane Photo](https://github.com/pixane-suite/photo).

> [!NOTE]
> **Ready to use, and improved with each version.** Pixane Video opens, edits and exports your videos from start to finish. Features arrive, others may change, and some flaws may remain. Version **1.0.0** will be the first complete version. Keep a copy of your important files, and feel free to report what goes wrong (see below).

Free **video editing** software for Windows, with artificial intelligence that **runs entirely on your PC**. Interface in French and English. For every use: music videos and animated covers, social media videos, family and travel videos, tutorials and screen recordings.

**Who is it for?** Pixane Video is designed for people who are new to video editing, or have little experience: the tools go straight to the point, the AI does the hard work, and the help explains every setting step by step, with 59 illustrated tutorials. Pixane Video does not claim to replace programs such as Premiere Pro, DaVinci Resolve or Kdenlive, which remain the reference for advanced work: it aims to make video editing accessible to everyone.

> **No online AI.** Pixane Video never sends your videos over the Internet: subtitles, cut-out, voice and music, removed texts… everything is computed on your computer, with models installed on your disk. No account, no subscription, no watermark, no limit.
>
> **The AI in Pixane Video works on your computer, not online in the cloud.** A paid service, computing on large servers, will often be faster: a little waiting is the trade-off Pixane offers you. In return, it is free and your videos stay with you. The more powerful your computer, above all the **graphics card**, the less you wait. See [Requirements](#requirements).

## What Pixane Video can do

**Editing**
- **.pixvid** projects: recent files, autosave and recovery after a crash, collect a project (media copied next to it)
- Import videos, images and sounds (MP4, MOV, MKV, WebM, AVI, MTS, ProRes, AV1, PNG, JPEG, WebP, MP3, WAV, FLAC…), clips **with transparency** (ProRes 4444, PNG sequence, WebM VP9) and **Lottie animations** (.json)
- **Files dragged from a Windows folder** straight onto the timeline, one or several, placed one after another
- Timeline with free tracks: cut, move, trim, snapping, undo / redo, copy / paste, paste effects, linked or separate sound, thumbnails and waveforms; **mouse tools** (razor, ripple trim, rolling edit, slip…), **lockable tracks**, clip colours, full right-click menu
- **Link clips** (picture, sound…) to move, cut and trim them together; **Ctrl+Z even reopens a closed project**
- Markers, YouTube chapters, markers placed **on the beat** of the music
- **Multi-camera**: several takes synced automatically by their sound, camera chosen during playback (keys 1 to 9)
- J / K / L playback, full-screen preview or in a separate window, zoom in the preview; lightweight copies (proxies) and a **rendered preview** computed in the background for smooth playback; adjustable **preview quality** (full to 1/16)
- Horizontal, **vertical 9:16**, square or 4:5 edits, with **automatic reframing** that follows people
- Import of a **Final Cut Pro XML / EDL** edit (exported by other editing programs) and **export of the edit as Final Cut Pro XML**

**Picture**
- Colours, **colour grading** (wheels, curves, .cube LUT), histogram and vectorscope
- **Place, resize and crop with the mouse** in the preview; zoom, position, rotation, Ken Burns, **keyframes** (also on added effects)
- Effects: blur, sharpen, vignette, grain, glitch, **picture noise reduction**; **green screen**, masks; **blend modes** (Screen, Add, Multiply…)
- **31 stackable effects** with a gallery (glow, light leak, motion blur, waves, kaleidoscope, comic book, oil painting, VHS, old film…) and **OpenFX plugins** from other publishers
- Speed: slow motion, fast motion, reverse, freeze frame; **smooth slow motion ×2 / ×4 / ×8 (AI)**
- Fades and 17 transitions; **particles** (snow, rain, confetti, sparks…, trial)

**Titles**
- **Add a font** (.ttf, .otf, .ttc or the downloaded .zip); simple and animated titles, scrolling text, **end credits**, 11 letter-by-letter entrances, 25 text effects (neon, chrome, gold, glitch…)
- **Pixane Motion titles**: templates saved in Pixane Motion, placed at the playhead and adjustable with an animated preview (texts, logo, font, colours, sizes)
- **Edit in Pixane Motion**: a clip opens in Pixane Motion, then comes back to the same place; the original video is never changed
- Title templates (name and role, place and date, social media, 3D logo), **36 lower thirds**, "artist and title" banner with logo for music videos (Pixels, Vinyl, Sound wave styles)
- **Karaoke**: words light up as they are sung; **audio visualizer** (bars, circle, wave)

**Sound**
- Volume, volume points, level meter; **loudness normalization** (EBU R128); **music lowered under the voice** automatically
- Equalizer and compressor per track, **VST3 and CLAP audio plugins**; **voice-over**; background noise reduction
- **Soft ending**: finish a piece of music without a cut; **choice of the audio track** when a file has several, channels of a 5.1 / 7.1 sound adjusted one by one
- **5.1 made from stereo** when exporting, or added to finished videos without touching the picture; the original stereo stays in the file

**Artificial intelligence, on your PC**
- **Automatic subtitles** (Whisper), .srt, timing of each word; **subtitle translation** (24 languages, Opus-MT); **search in what is said**
- **Cut out a person** (no green screen)
- **Remove the voice** from a song or keep only the voice (HT-Demucs)
- **Remove a text or an object** from a video (burned-in title, logo, passer-by…), even if it moves (SAM 2.1 + LaMa); a still title is removed letter by letter, keeping the real background between the letters; **video AI** finishing (Wan 2.1 VACE) for a clean rebuilt area; **search for texts in the whole clip** and remove them in one go, compare **before / after**, prepare by day and compute later
- **Upscale ×2 / ×4** a video (Real-ESRGAN) and **smooth slow motion** with invented frames (RIFE)
- Choice of the **graphics card** that does the AI work and of the **power** it uses; the edit can still be viewed during a computation
- **Control Pixane Video with an AI assistant** (**Claude, Codex, Gemini CLI, LM Studio** connected in one click; **Cursor, VS Code with Copilot** and other MCP-compatible assistants, by hand): it reads the edit and changes it, each change can be kept or refused; **AI > Open Claude Code** opens it already connected

**Capture and export**
- Screen, webcam and microphone recording; **zoom that follows the mouse** on each click and **Markers** templates (arrow, circle, box, click) for tutorials
- **Open a photo in Pixane Photo** or send it the displayed frame of a video
- Background **export queue** with presets (YouTube, Instagram, TikTok, family…): MP4, MOV, MKV, WebM, GIF, PNG sequence, sound only; H.264, H.265, AV1, VP9, ProRes… by the graphics card (NVIDIA, Intel Quick Sync) or the processor; stereo or 5.1 sound; **final loudness** set (-14, -16 or -23 LUFS) so every video sounds equally loud
- Export queue started when you want (**Start**): **pause and resume**, **stop** the whole queue or a single export, finish the current file before stopping or quitting, **change** or **redo** a finished export, **list saved automatically** to finish it later, name already taken flagged; **logo** placed with the mouse; notification and PC shutdown at the end; finished exports kept after closing, **an export's sequence changed on the timeline**
- **Constant quality, maximum bitrate** and **2-pass compression** (VP9, AV1) for light files; muted or hidden tracks and videos without sound flagged before exporting; **automatic clean-up** of the work folder; **calculation time announced** before exporting
- **HDR10 and HLG**: an HDR video is edited and exported in true 10-bit HDR, with the file checked at the end (YouTube HDR and HDR TV presets), or in normal colours without looking dull; **Convert to HDR** gives more light to a normal video; normal video in **10-bit** (H.265, AV1, ProRes) for finer gradients

**Comfort**
- Interface in **French** and **English**, **translatable by anyone into their language** (an Excel workbook to fill in, tried right away); light or dark theme, **font and text size** of your choice, interface size from 75 % to 200 %; **PC usage** (processor, graphics card, memory) at the bottom of the window
- **Customizable toolbar**; **panel layouts** saved and brought back in one click; **activity log** with nothing personal and **Report a bug** (GitHub form prepared, nothing is sent on its own)
- Built-in guide with search (F1) and **59 illustrated step-by-step tutorials** ([first tutorial](../../wiki/Tutorial-01-first-edit))
- **Pixane packs** (.pixpack): LUTs, Lottie animations, effect videos and title templates to add, create and share
- **One-click updates**, **signed by the author** and checked before being installed

![Pixane Video: three clips, a title and music on the timeline; on the right, PROPERTIES and the changes made by an AI assistant](installateur/images/capture-en.png)

## Requirements

| | Minimum | Recommended |
|---|---|---|
| **System** | Windows 10 or 11, 64-bit | Windows 11, 64-bit |
| **Graphics card** | DirectX 12 compatible (NVIDIA, AMD or Intel) | NVIDIA RTX or recent, 8 GB of memory |
| **Memory** | 8 GB | 16 to 32 GB |
| **Disk** | 1 GB for the program, 1.2 GB more for all the AI models | SSD, with room for the lightweight copies |

Pixane Video was tested on an **RTX 3060 Ti (8 GB) with 32 GB of memory**. Without an NVIDIA card everything works; H.264 / H.265 export and the AI then use the processor or another card (slower).

## Download

**[Pixane Video for Windows](../../releases)** (64-bit installer, `Pixane-Video-Setup-<version>-64bits.exe`, about 90 MB).

The installer offers to download the AI models, each with its own box (and changeable later in the Preferences): automatic subtitles (Whisper large-v3-turbo, 574 MB, MIT), cut-out (MODNet, 26 MB, Apache-2.0), voice and music (HT-Demucs, 166 MB, MIT), remove a text (PP-OCRv4 and LaMa, 213 MB, Apache-2.0), track an object (SAM 2.1 tiny, 165 MB, Apache-2.0).

> **"Windows protected your PC" message:** Pixane Video is free and not signed, because a code-signing certificate costs money every year. Windows therefore shows this message as long as the program is not well known. Click **More info**, then **Run anyway**. Check that the file really comes from this page; its SHA-256 fingerprint is given with each version.

To request a feature or report a problem: open an ["Issue"](../../issues); for a question, the [Discussions](../../discussions). See [`CONTRIBUTING.md`](CONTRIBUTING.md).

## Behind this project (Why and how?)

After **Pixane Photo**, I wanted a free video editing program, easy to pick up, that also does the hard work with AI on the PC: subtitles, cut-out, removing a text or the voice of a song… with no subscription and without sending your videos over the Internet. Pixane Video keeps the same look as Pixane Photo, so you feel at home right away.

### Full transparency with you:

I want to be 100 % honest with everyone: **I am not a programmer and I speak no language other than French**.

> **"I am not a developer: an AI typed most of the code, I came up with the ideas. If that does not suit you, go ahead and vibe code your own!"**

To bring **Pixane Video** to life, I was helped by the artificial intelligence **Claude Code**: it supported me throughout the project, to turn my ideas into a program and to prepare the English version, so that the software is accessible to as many people as possible.

The program is shared here as it is, wholeheartedly, with the sole aim of being useful. It is entirely free, but as you can read in the Licence section below, it remains protected to make sure it is never sold.

Welcome to all future Pixane Video users!

## Help: guide, tutorials, questions

All the help is in the **[Pixane Video wiki](../../wiki/Home-English)**:

- **[59 illustrated tutorials](../../wiki/Tutorials)**, step by step;
- **Guide**: [Window and projects](../../wiki/Window-and-projects) · [Import and record](../../wiki/Import-and-record) · [Editing](../../wiki/Editing) · [Sound](../../wiki/Sound) · [Fades, transitions, speed](../../wiki/Fades-transitions-speed) · [Effects and colours](../../wiki/Effects-and-colours) · [Titles and subtitles](../../wiki/Titles-and-subtitles) · [Artificial intelligence](../../wiki/Artificial-intelligence) · [Driven by an AI assistant](../../wiki/Driven-by-an-assistant) · [Smooth preview](../../wiki/Smooth-preview) · [Exporting and exchanging](../../wiki/Exporting) · [Preferences, appearance, help](../../wiki/Preferences-and-help) · [Keyboard shortcuts](../../wiki/Shortcuts);
- **[Frequently asked questions](../../wiki/Frequently-asked-questions)**.

The same help is in the program, with a search: **Help > Pixane Video guide** and **Help > Tutorials**.

## Helpers

Thanks to the people who help Pixane Video. Everyone whose translation is added is listed here automatically.

<!-- aidants -->
*Nobody yet: would you like to translate Pixane Video into your language? See
[How do I translate Pixane Video into my language?](../../wiki/Frequently-asked-questions#how-do-i-translate-pixane-video-into-my-language)*
<!-- /aidants -->

## Development

You need Visual Studio Build Tools 2022 (C++), CMake, Qt 6.10 (msvc2022_64), vcpkg for FFmpeg (LGPL build) and the other libraries, and MLT 7.42 built without the GPL modules. Details: [`dependances/LISEZMOI.md`](dependances/LISEZMOI.md).

- `compiler.cmd`: builds `build\Pixane Video.exe` (with the DLLs copied next to it).
- `construire-installateur.cmd`: builds the installer (needs [Inno Setup 7](https://jrsoftware.org/isdl.php)).
- `build\essai_montage.exe <video>`: automatic tests (with `PIXANE_REGLAGES=<name>`, they don't touch your settings).
- `python outils\wiki.py <folder>`: builds the wiki pages from `docs`.

| Folder | Role |
|---|---|
| `src` | The program (C++ / Qt 6 / MLT / FFmpeg) |
| `ressources` | Icon, languages, title templates |
| `installateur` | Inno Setup installer |
| `docs` | Guides, tutorials, roadmap |
| `tests` | Automatic tests |

## Licence

![Pixane Licence: free, non-commercial, modifiable](ressources/licence-pixane-en.png)

Pixane Video is released under the **Pixane Licence 1.3**, shared by all the programs of the Pixane Suite — © 2026 Georges Christophe (chrypox). The full text, the only authoritative one, is in the [`LICENSE`](LICENSE) file (English translation: [`LICENSE.en.txt`](LICENSE.en.txt)). In short:

- **Free**: free use, also in companies and internally; forbidden to sell it, rent it or include it in a paid offer.
- **Sharing**: free copying and sharing, with the licence and the author's name.
- **Modifications allowed**: anyone may modify Pixane Video, publish a modified version ("fork") or reuse its code, provided they keep the author's name, state that the version is modified, and publish it under the same licence: it therefore stays free and non-commercial.
- **Fixes**: proposed through an "Issue" (ticket) or a pull request; the author includes them, crediting their author.
- **Rights of others**: an element that would not respect a licence or your rights? Write to admin@chrypox.be.

Pixane Video only uses compatible components (Qt and MLT under LGPL, FFmpeg in its LGPL build, without x264 or x265). The AI models remain under their own licence. Full list: [`installateur/licences-tierces.txt`](installateur/licences-tierces.txt) and **Help > About > Third-party components**.

**Code of conduct**: [CODE_OF_CONDUCT.md](https://github.com/pixane-suite/.github/blob/main/CODE_OF_CONDUCT.md) · **Security** (report a vulnerability): [SECURITY.md](https://github.com/pixane-suite/.github/blob/main/SECURITY.md) — shared by the whole Pixane Suite.
