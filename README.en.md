# Pixane Video

[Français](README.md) · **English**

Part of the **[Pixane Suite](https://github.com/pixane-suite)**: free programs that look alike and share the same AI engine. Pixane Video is the second one, after [Pixane Photo](https://github.com/pixane-suite/photo).

> [!WARNING]
> **Work-in-progress version, not finished yet (0.x).** Pixane Video opens, plays, edits and exports, but some features are still missing, others may change, and there are surely still flaws. The first finished version will be numbered **1.0.0**. Keep a copy of your important files, and feel free to report what goes wrong (see below).

Free **video editing** software for Windows, with artificial intelligence that **runs entirely on your PC**. Interface in French and English. For every use: music videos and animated covers, social media videos, family and travel videos, tutorials and screen recordings.

**Who is it for?** Pixane Video is designed for people who are new to video editing, or have little experience: the tools go straight to the point, the AI does the hard work, and the help explains every setting step by step, with 46 illustrated tutorials. Pixane Video does not claim to replace programs such as Premiere Pro, DaVinci Resolve or Kdenlive, which remain the reference for advanced work: it aims to make video editing accessible to everyone.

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
- Title templates (name and role, place and date, social media, 3D logo), **36 lower thirds**, "artist and title" banner with logo for music videos (Pixels, Vinyl, Sound wave styles)
- **Karaoke**: words light up as they are sung; **audio visualizer** (bars, circle, wave)

**Sound**
- Volume, volume points, level meter; **loudness normalization** (EBU R128); **music lowered under the voice** automatically
- Equalizer and compressor per track, **VST3 and CLAP audio plugins**; **voice-over**; background noise reduction

**Artificial intelligence, on your PC**
- **Automatic subtitles** (Whisper), .srt, timing of each word; **subtitle translation** (24 languages, Opus-MT); **search in what is said**
- **Cut out a person** (no green screen)
- **Remove the voice** from a song or keep only the voice (HT-Demucs)
- **Remove a text or an object** from a video (burned-in title, logo, passer-by…), even if it moves (SAM 2.1 + LaMa); a still title is removed letter by letter, keeping the real background between the letters; **video AI** finishing (Wan 2.1 VACE) for a clean rebuilt area
- **Upscale ×2 / ×4** a video (Real-ESRGAN) and **smooth slow motion** with invented frames (RIFE)
- Choice of the **graphics card** that does the AI work and of the **power** it uses; the edit can still be viewed during a computation
- **Control Pixane Video with an AI assistant** (**Claude, Codex, Gemini CLI, LM Studio** connected in one click; **Cursor, VS Code with Copilot** and other MCP-compatible assistants, by hand): it reads the edit and changes it, each change can be kept or refused; **AI > Open Claude Code** opens it already connected

**Capture and export**
- Screen, webcam and microphone recording; **zoom that follows the mouse** on each click and **Markers** templates (arrow, circle, box, click) for tutorials
- **Open a photo in Pixane Photo** or send it the displayed frame of a video
- Background **export queue** with presets (YouTube, Instagram, TikTok, family…): MP4, MOV, MKV, WebM, GIF, PNG sequence, sound only; H.264, H.265, AV1, VP9, ProRes… by the graphics card (NVIDIA, Intel Quick Sync) or the processor; stereo or 5.1 sound; **final loudness** set (-14, -16 or -23 LUFS) so every video sounds equally loud
- Export queue started when you want (**Start**): **pause and resume**, **stop** the whole queue or a single export, finish the current file before stopping or quitting, **change** or **redo** a finished export, **list saved automatically** to finish it later, name already taken flagged; **logo** placed with the mouse; notification and PC shutdown at the end; finished exports kept after closing, **an export's sequence changed on the timeline**
- **Constant quality, maximum bitrate** and **2-pass compression** (VP9, AV1) for light files; muted or hidden tracks and videos without sound flagged before exporting; **automatic clean-up** of the work folder
- **HDR10 and HLG**: an HDR video is edited and exported in true 10-bit HDR, with the file checked at the end (YouTube HDR and TV HDR presets), or in normal colours without looking dull; **Convert to HDR** gives more light to a normal video

**Comfort**
- Interface in **French** and **English**, **translatable by anyone into their language** (an Excel workbook to fill in, tried right away); light or dark theme, **font and text size** of your choice, interface size from 75 % to 200 %; **PC usage** (processor, graphics card, memory) at the bottom of the window
- **Customizable toolbar**; **activity log** with nothing personal and **Report a bug** (GitHub form prepared, nothing is sent on its own)
- Built-in guide with search (F1) and **46 illustrated step-by-step tutorials** ([first tutorial](docs/tutoriels/en/01-first-edit.md))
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

**[Pixane Video for Windows](../../releases)** (64-bit installer, `Pixane-Video-Setup-<version>-64bits.exe`, about 77 MB). 0.x versions are marked "Pre-release": they are not finished.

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

## Guide

What follows is the full guide. It is the same text as the `docs\guide.en.md` file shipped with the program and shown in its **Help > Pixane Video guide** window (with a search; **F1** opens it on the shortcuts). The tutorials are in [`docs/tutoriels/en`](docs/tutoriels/en).

<!-- guide -->
*Version 0.33.0 — **work-in-progress version, not finished yet**: some features are missing, others may still change or have flaws.*


## The window

- **MEDIA** (left): imported files, as thumbnails (small, medium, large) or as a list (name, length, size):
  display button at the top right of the panel.
- **Monitor** (centre): the edit's picture, the time (hours:minutes:seconds:frame) and the playback buttons.
- **PC usage** (in the middle of the bottom bar): gauges for the processor (CPU), the graphics card (GPU), its memory
  (VRAM) and the PC memory (RAM), measured every second; green up to 60 %, orange up to 85 %, red above. Details in the
  tooltip; can be hidden in **View > Show PC usage**.
  Right-click > **Remove unused media** takes everything that is not on the timeline off the list (the files stay on the disk).
  Windows cannot delete or rename a video or sound while it is **in the open edit**, or while an **export** that uses it is not
  finished. Otherwise it is released at once. If you delete it and then go back with Ctrl+Z, its clip is removed and
  Pixane Video tells you.
- **PROJECT** (under MEDIA): the project file and the list of all the files it uses.
- **TRANSITIONS** (under PROJECT): the transitions, to drag onto the timeline.
- These three panels are one above the other. Click the **arrow** or the **name** of a panel to **collapse** it to its
  title or to **expand** it; the choice is kept. At first, PROJECT and TRANSITIONS are collapsed. The two buttons on the
  right detach the panel or close it.
- **Preview**: the **mouse wheel** zooms where the pointer is (up to 20 times); **drag** the enlarged image to move it. The
  percentage is shown at the top right (100%: one video pixel = one screen pixel); click it to see the whole image again.
  It works the same in the enlarged preview (F11). The export is not changed.
- **PROPERTIES** (right): information about the chosen media, or the settings of the clip, title or transition
  chosen on the timeline. A click on the title of a part (▾ VOLUME, ▾ EFFECTS…) **folds** or unfolds it; Pixane
  Video remembers it.
- **TIMELINE** (bottom): the video tracks (**V1**, **V2**…; titles go on the chosen track, otherwise V2) and the audio tracks (**A1**,
  **A2**…).

Each panel can be hidden or shown again from the **View** menu.

## Projects

- A project is a **.pixvid** file: it keeps the whole edit (tracks, clips, cuts, titles, fades, transitions), the
  MEDIA list and the playhead position. Videos, sounds and pictures are **not copied** into it: the project remembers
  where they are.
- **File > Save** (**Ctrl+S**, or the disk button); **Save as…** (**Ctrl+Shift+S**) for a copy under another name.
  Folder suggested the first time: `Documents\Pixane Video`.
- **File > Open a project…** (**Ctrl+O**, or the folder button), **Recent projects**, or double-click a .pixvid
  file. **New project** (**Ctrl+N**): an empty edit; the **Edit settings** window opens to choose its size and frame
  rate (see below). **Close project** (**Ctrl+Shift+W**): the edit, the MEDIA and the preview picture are cleared.
- **Sequence > Edit settings…**: the **frame size** and the **frame rate** (frames per second) of the edit. On the left,
  presets: HD 1080p, UHD 4K (3840 × 2160), 4K cinema (4096 × 2160), 2K, 720p, vertical 9:16, square, portrait 4:5,
  vertical 4K, each in several frame rates (23.976 to 60 fps); on the right, the description and the manual settings.
  **Automatic** (the default): the first video clip placed decides, as before. The frame rate only changes on an
  **empty** edit (positions are counted in frames); the size can change at any time (for example a video shot in
  3456 × 2160 placed in a UHD 4K 3840 × 2160 edit). If clips already placed no longer have the edit's size, a question
  follows: **fit** (the whole picture, black bars at the sides if needed), **fill** (edges cut) or **original size**;
  the choice applies to all these clips. The **Edit** line, at the top of the PROJECT panel, shows the size, frame
  rate and length of the edit; a double-click (or right-click) also opens these settings.
- The window title shows the project name; a **\*** means "modified, not saved yet". When closing, opening another
  project or starting a new one, Pixane Video offers to save.
- If the media were moved **together with** the project (same folder or a sub-folder), they are found again. A
  missing file is reported: its clips are removed (reopening without saving after putting the file back brings
  them back).
- **Automatic backup**: every minute (see Preferences) if the edit changed, in `%LOCALAPPDATA%\Pixane\Pixane Video\sauvegardes`. If
  Pixane Video closed abnormally (power cut, crash), it offers to **recover** the edit at the next start.
- **Only one Pixane Video open**: starting it again, or double-clicking a project or a media file, brings back the window
  already open (the project opens there, the media goes to MEDIA). No second window ever opens.
- **File > Collect project…** copies the project and every file it uses (clips and MEDIA panel) into a single
  folder (`<name>.pixvid` + a `Médias` subfolder). Handy to move the edit to another computer or an external
  drive, or to archive it. The original files are not touched; the collected folder can then be moved anywhere.

## Preferences

**Edit > Preferences…** (**Ctrl+,**): the sections are on the left, the chosen page on the right (the window opens
again on the last section seen).

- **Display**: language (with, below it, **Translate Pixane Video into another language**, which unfolds: see
  "Language"), theme (like Windows, light, dark), **font** and **text size** (9 to 28 points; empty font: Segoe UI, the
  Pixane one), interface size (75 to 200 %), tool icon size, track height. Language and interface size change at
  restart (Pixane Video offers to restart right away); the rest, font and text size included, changes immediately in
  every window. Font and text size change the text only; the interface size enlarges everything (text, icons,
  buttons).
- **Preview**: the **enlarged preview** (F11, double-click on the preview) in **full screen** or **in a separate
  window** (movable and resizable, it keeps its place and size from one time to the next); the **screen** where it
  opens (automatic: the second screen if there is one); the **light copies** (see below).
- **Edit**: what to do with a video or picture of another size than the edit (ask, fit, fill, original size);
  Windows notification when an export is finished, tune at the end of the queue.
- **Folders**: projects (`Documents\Pixane Video`), exports (`Videos`, or the last folder chosen when exporting),
  automatic backups and **work folder** (`%LOCALAPPDATA%\Pixane\Pixane Video\travail`). **Browse…** to choose
  another one, the arrow to go back to the default folder. The work folder holds files that are remade
  automatically (title pictures, transition patterns, light copies, thumbnails, waveforms, cutout computations…).
  Its size is shown; **Empty the work folder** frees the space without touching projects, media or exports.
  **Automatic clean-up**: at start-up, in the background, files not used for the chosen number of days (30 by
  default) are deleted, and the rendered preview can be limited to a size (in GB; the oldest go first). Only what is
  remade automatically (rendered preview, light copies, thumbnails, waveforms); those of the open sequence are never
  deleted, nor the AI computations (removed text, separated voices, cutout), which take long to redo. Both boxes can be
  unticked.
- **Backup**: automatic backup every 1, 2, 5 or 10 minutes, or never.
- **Artificial intelligence**: language spoken in videos (default choice for automatic subtitles); download or
  delete the models for automatic subtitles (548 MB), person cutout (25 MB) and voice / music separation
  (166 MB); **graphics card for AI**: on a computer with several cards (laptop with the processor's card and a
  separate card, or two cards), the one that does the AI computations (subtitles, cutout, removing a text, tracking,
  reframing). **Automatic** takes the one with the most video memory; **Processor only** helps if a card causes
  trouble (slower). The choice applies to the computations started afterwards.
  **AI power**: *Minimum* (processor and graphics card limited, about twice as slow, the computer stays usable), *Normal*
  (full speed, other programs go first) or *Maximum* (the fastest, other programs may slow down); this choice also
  applies to Pixane Photo and changes at once, even during a calculation.

## Importing media

- **File > Import media…** (Ctrl+I), the **Import…** button, or drag files from Explorer onto the MEDIA panel or straight onto
  the timeline.
- Video: MP4, MKV, MOV, AVI, WebM, MTS, MPEG, WMV…; sound: MP3, WAV, FLAC, M4A/AAC, Ogg, Opus, WMA, AIFF, AC3…;
  pictures: JPG, PNG, BMP, TIFF, WebP; **Lottie** animations (.json).
- You can also open a file with Pixane Video (right-click > Open with): it goes into MEDIA.

### Lottie animations

A Lottie animation is a small `.json` file describing shapes and their movements (animated icons, "subscribe" buttons,
confetti, lower thirds, logos…); many can be found, for example on LottieFiles, and After Effects can make them (Bodymovin
plug-in). Import it like a video and place it on a track **above** the edit: its background is **transparent** and it
stays sharp at any size (it is drawn at the size of the edit, whole and centred). The clip lasts one run of the
animation; **lengthen it** and it repeats. Move, enlarge or rotate it with the effects (zoom, position, rotation), like
a video.

Shapes, text, masks, gradients and animated paths are supported; some effects specific to After Effects (blurs,
particles, 3D) are not.

### Pixane packs

A **pack** gathers **LUTs** (.cube), **Lottie animations**, **effect videos** (sparks, smoke, dust, light leaks… with
or without transparency), pictures and **title templates** into a single **.pixpack** file to share. Pixane Video does
not ship any: everyone adds the ones they received or creates their own.

- **File > Pixane packs…**: **Add a pack…** (or drop the .pixpack / .zip file onto the window). The pack is copied into
  `%LOCALAPPDATA%\Pixane\Pixane Video\packs`; its card shows its author, its **licence** (check it before using it)
  and what it contains.
- **Animations and videos**: **Add to media** (or double-click) puts them in MEDIA.
- **LUTs**: the **LUT (.cube)…** button of colour grading: a menu offers the LUTs of each pack.
- **Title templates**: in the **Title templates** window, a category named after the pack.
- **Create a pack…**: choose a folder with your files (subfolders allowed), give a name, an author, a licence and a
  description: Pixane Video keeps the files it recognises and writes the .pixpack. A saved title template ("My
  templates") is in `%LOCALAPPDATA%\Pixane\Pixane Video\modeles`: copy its .json into the pack folder.
- **Remove** takes the pack away; clips that used its files no longer find them.

### The project files

The **PROJECT** panel shows the project file (`.pixvid`, with a star if changes are still to be saved) and, under it,
**all the files** it uses: those in MEDIA and those on the timeline.

- Each kind of file has its own **colour** (icon and Type column), as on the timeline: **video** in the accent
  colour, **sound** in green, **picture** in turquoise.
- Columns: type, number of uses on the timeline, length, picture, size, date, folder. Click a column title to **sort**
  the list; columns can be moved and widened (your choice is kept). The total is at the top.
- **Double-click** or **drag**: put the file on the timeline.
- **Right-click**: put on the timeline, **show on the timeline**, **show in Explorer**, remove from media.
- A deleted or moved file is in **red** ("not found").

### Pixane Motion projects (.pixmot)

A **Pixane Motion** project is imported like a video (**Import…** button, drag and drop, or double-click on the
file). Pixane Video asks Pixane Motion (it must be installed) to **render** the animation: a window shows the
progress, **Cancel** stops it. The result (ProRes 4444) keeps **transparency** and sound: placed on an upper track,
it shows over the other clips. The render is kept in the work folder: importing the same project again does not
redo it.

Right-click the media: **Open in Pixane Motion** to change it, then **Update from Pixane Motion** to render again
and replace the animation in every clip of the edit (new length included; Ctrl+Z undoes it).

**Pixane Motion settings (text, colours, duration)…** (right-click): if the composition **publishes values** (in
Pixane Motion, a layer's “Publish a value” button), you change its text, colours or numbers here without opening
Pixane Motion, and its **duration**: the same animated title can be reused for each video. If the project has a
protected start and end, the intro and outro keep their speed and only the middle stretches; otherwise, when longer,
it stays on its last image. **Original values** goes back to the project's own.

**Sequence > Pixane Motion titles…**: titles saved in Pixane Motion as templates (File > Save as title template for
Pixane Video), as thumbnails. A double-click opens the title's settings window, then **Add** places it at the playhead,
on a free video track above the video.

- **Animated preview**: click it to play the animation again.
- **Texts**: if the template has fields named “Artist”, “Title” or “Year”, they are filled in from the name of the video
  under the playhead (“Artist - Title (2015)”).
- **Options**, kept for next time: **logo** or picture, font, colours, sizes… depending on what the template publishes.
- **Changing a title already placed**: double-click it in the timeline, or **Change the text, colours…** in PROPERTIES.
  Only that title changes; Ctrl+Z undoes it.
- **Add a template…** takes a .pixmot file you received or downloaded; **Save a copy…** makes a single file to give away,
  pictures included; **Remove** takes it off the list. **Open the folder** shows where they are stored.

The title is rendered **at the size of the sequence** (4K, 2K, vertical, custom size...): it stays sharp, and it is rendered again
if you change the size of the sequence. In 4K this takes longer. For a title added with an older version: **Update from
Pixane Motion** (right-click in MEDIA).

The project remembers the settings: if the work folder has been emptied, the titles are rendered again when it opens
(Pixane Motion and the template must be there).

## Putting media on the timeline

- **Drag** the media from MEDIA onto the timeline: it goes on the track and at the place aimed at (its place is
  shown while dragging; it snaps to clip edges and to the playhead).
- **Drag files straight from Windows Explorer** onto the timeline: they are added to MEDIA and placed where you aim. Several
  files: one after the other, in the order of their names. A video or a picture goes on a video track, a sound on an audio
  track, even if you aim at the other one. A single **Ctrl+Z** removes everything just placed. As from MEDIA, a clip already
  at that place is covered. Your files stay where they are.
- Or: **double-click** the thumbnail, the **On the timeline** button, or right-click > **Put on the timeline**:
  the media goes to the end of track V1 (a sound: to the end of A1).
- A still picture lasts 5 seconds.
- The **first video clip** sets the edit's picture size and frame rate (shown at the bottom right).
- A video or picture **of another size** than the edit: Pixane Video asks what to do (only once if several files are
  placed together):
  - **Fit to frame**: enlarged or shrunk to be seen whole; bars if the proportions differ;
  - **Fill the frame**: no bars, the edges that stick out are cut off;
  - **Original size**: one pixel of the file = one pixel of the edit (a small video stays small, a large one sticks out).

  **Don't ask again** keeps the answer (can be changed in **Preferences > Edit**). For a clip already placed:
  **right-click > Size in the edit**, or **Size** in the properties. The file is never modified and zooming always
  starts from the original picture (a 4K video zoomed in a 1080p edit stays sharp); a video smaller than the edit is
  slightly less sharp once enlarged.

## Playing and moving around

| Action | Key |
|---|---|
| Play / pause | Space |
| Play backwards / stop / play forwards (faster with each press: 2×, 4×, 8×) | J / K / L |
| Previous / next frame (held down: faster and faster) | ← / → |
| One second back / forward | Shift+← / Shift+→ |
| Start / end of the edit | Home / End, or ↑ / ↓ |
| Zoom the timeline in / out (around the mouse) | Alt + wheel, Ctrl++ / Ctrl+- |
| Scroll the timeline (left / right) | Wheel |
| Go up / down in the tracks | Shift + wheel |
| Show the whole edit | Ctrl+0 |
| Enlarged preview: full screen or separate window (see Preferences); Esc to go back | F11, double-click on the preview |
| Zoom in the preview; move the enlarged image | Mouse wheel; drag |

Clicking or dragging on the timeline moves the playhead.
**Type a time**: click the time under the preview, type, then **Enter** (**Esc** to cancel). The parts are read from
the right (frame, seconds, minutes, hours): "1:20:05" = 1 min 20 s, frame 5; digits alone are read in pairs
("1000" = 10 s); "+2:00" or "-10": relative to the current position.

## Editing: split, move, trim

- **Choose a clip**: click it (it gets darker, with a thick border). The click also chooses its **track**: its name
  turns to the accent colour (titles you add go there, see "Titles"). A click in an empty part of a track or on its
  name chooses it too.
- **Several clips**: **Ctrl + click** or **Shift + click** adds a clip to the selection (or removes it). **Del**
  deletes them all (a single undo); dragging one of them **moves them together** (same time and track offset). A
  plain click on another clip, or in an empty place, ends the multiple selection.
- **Split** at the playhead: **Ctrl+K** or **S**, or the scissors button. The clip under the playhead is split into
  two independent pieces.
- **Move**: drag the clip. At its new place it **overwrites** what was there (the clip it covers is shortened or
  split). Its original place is shown dotted while dragging.
- **Duplicate**: **Alt + drag** the clip. A copy (with its linked picture or sound, its effects and settings) is placed
  where you drop it; the original stays in place. Hold Alt while dragging (the cursor shows a +).
- **Trim**: move the mouse near an edge of the clip (the cursor becomes ↔), then drag. You cannot go past the start
  or the end of the file, nor onto the neighbouring clip.
- **Snapping** (magnet button, **N** key): while dragging, edges snap to the start of the edit, the playhead and the
  edges of other clips (a dotted line shows the mark reached).
- **Delete** the chosen clip: **Del** (leaves a gap); **Shift+Del**: delete and close the gap (the following clips
  move back, together with their linked picture or sound; nothing is overwritten: if another clip is in the way, the
  gap is only partly closed).
- **Copy / paste**: **Ctrl+C** copies the chosen clip (with its linked picture or sound); **Ctrl+V** pastes it at the
  playhead, on the same tracks (it overwrites what is there).
- **Paste effects** (**Ctrl+Alt+V**, or right-click a clip): the chosen clip gets the effects (colours, crop, zoom,
  cutout…), volume and fades of the copied clip.
- **Undo / Redo**: **Ctrl+Z** / **Ctrl+Y** (or Ctrl+Shift+Z). The Edit menu says what will be undone.
- **Project closed by mistake**: after **Close project**, **New project** or opening another project, Ctrl+Z (when there
  is nothing left to undo) **reopens the closed project** as it was, even its unsaved changes; the following Ctrl+Z
  continue in its own history. The last 5 closed projects are kept, until Pixane Video is closed.

## The mouse tools (above the tracks)

The **Tool** bar above the tracks changes what the mouse does on the timeline (also in **Edit > Mouse tool**):

| Tool | Key | What it does |
|---|---|---|
| **Selection** | V | The usual tool: choose, move, trim clips. |
| **Razor** | R | A click cuts the clip at that spot (a red line shows where). **Shift + click**: all tracks. |
| **Trim and shift** | D | Drag an edge: the clip is trimmed and **the rest of the track moves along** by the same amount, leaving no gap (the clip keeps its start). |
| **Move a cut** | X | Drag the cut between two touching clips: one gets longer, the other shorter, nothing else moves. |
| **Slide the content** | G | Drag a clip: it stays in place and keeps its length, but shows **another part** of the file (earlier or later). |
| **Everything after** | A | Drag: **everything that starts after the click** moves at once, on all tracks (Shift: one track only); handy to make room. |
| **Text** | T | A click on the timeline places a **title** there. |

**Lock a track**: the **padlock** in the track header. A locked track is hatched; its clips can no longer be moved,
trimmed, cut or changed (you can still choose them to read their settings). A linked clip (picture and sound) is
protected as soon as one of its two tracks is locked. The lock is kept in the project.

## The right-click menu of a clip

Right-click a clip on the timeline:

- **Cut** (the clip goes to the clipboard and leaves the timeline), **Copy**, **Paste effects**, **Remove effects**
  (colours, frame, crop… reset; the size in the edit stays), **Delete (leave the gap)**, **Delete and close the gap**.
- **Open the original file** (in the Windows player), **Show in Explorer**, **Show in MEDIA**, **Rename…** (the name
  shown on the timeline; the file does not change).
- **Pixane Photo** (the photo editor of the Suite, if installed): on a photo, **Open in Pixane Photo** (also in the
  right-click menu of **MEDIA**); on a video, **Send the displayed frame to Pixane Photo**: the frame under the
  playhead, at full size, is saved as PNG in the exports folder, then opened in Pixane Photo. Once edited and saved,
  import it to place it on the timeline.
- **File information…** (also in the right-click menu of **MEDIA** and **PROJECT**): everything known about the file,
  sorted into parts. **General**: size, format, duration, overall bit rate, dates, title, artist, device that filmed
  it, software that made it. **Video**: codec, profile and level, picture size, aspect ratio, frame rate (constant or
  variable), bit rate, bit depth (8 or 10 bits), chroma subsampling (4:2:0…), range, colours and HDR, scan type,
  rotation, transparency. **Sound** (one part per track): codec, channels, sample rate, bit depth, bit rate,
  language. **Subtitles** and **chapters** if any. **Copy** puts all the text (or only the selected lines) on the
  clipboard, handy to ask for help; **Save…** makes a .txt file of it.
- **Clip enabled**: unticked, the clip stays in place but is neither seen nor heard (it is greyed out); handy to
  compare with and without. **Unlink picture and sound**. **Colour**: 8 colours to sort your clips (one colour per
  camera, per person…), or the colour of its kind.
- **Cut here**, **Speed and duration…** (speed in %, new duration shown, reverse), **Cut at the shot changes…** (the
  clip is cut at each shot change, found automatically), **Freeze frame** (the whole clip, or from here to the end of
  the clip), **Size in the edit**.
- **Sound**: **Volume…** (in dB), volume at 0 dB, **Loudness normalization…**, **Channels** (stereo, left only or right
  only on both sides, mono: useful for a microphone plugged into one side only), **Reduce background noise**, **Voice
  and music (AI)**, beat markers, audio visualizer.
- **Convert to HDR…** (standard video or photo; ticked when already done): see “Convert to HDR” below.
- **Remove a text or an object (AI)**.

### Convert to HDR

To make a standard clip benefit from an HDR screen or TV: reflections, lamps and sky get brighter.

1. Select one or more clips, then right-click > **Convert to HDR…** (or the Sequence menu).
2. Choose the **intensity**: **Soft** (small brightest spots at 400 nits), **Normal** (600) or **Strong** (1000). A standard
   white is 203 nits. **All standard videos and photos in the edit** converts everything at once.
3. In **Export**, choose **YouTube HDR** or **HDR TV**, or keep **HDR10, converted clips** on the **Light and colours** line.

Shadows and midtones stay in place, a large bright area (wall, snow) is pushed less so as not to dazzle, and skies are
worked out without creating bands. **This is not true filmed HDR**: a blown-out white gets brighter, its details do not come
back. White subtitles burned into the picture get brighter too. **The preview does not change**, nor does a **Standard (SDR)**
export: judge the result on an HDR screen. To go back: same menu, **Back to standard** (or **Remove effects**). Convert clips
before merging them into one item.

## Markers and chapters

- **M** adds a marker (small flag in the ruler) at the playhead. **Double-click** the flag to give it a name and a
  colour, or to delete it. Dragging the flag moves it (it snaps like clips); a click takes the playhead there.
- **Shift+M** / **Ctrl+Shift+M**: go to the next / previous marker. Right-click in the ruler: add a marker here,
  delete all markers.
- **Sequence > Markers > Copy chapters for YouTube** copies the "0:00 Name" list of the markers, to paste into the video
  description (YouTube turns it into chapters).
- Clip edges snap to markers: handy to line cuts up with the music.
- **Music rhythm**: right-click a sound or video clip > **Markers on the music's beat…** (or Sequence > Markers).
  Pixane Video listens to the clip's music, finds its tempo (shown at the bottom) and adds a marker on every beat,
  every other beat or once per bar (first beats of bars in red). Then just drag the clips: their edges snap to the
  beats. Works best with music that has a clear beat; a misplaced marker can be dragged or deleted.
- Thumbnails: video clips and photos show small pictures of the file when the track is tall enough (computed in the
  background the first time).

## Tracks, picture and sound

- The timeline has **video tracks** (V1, V2…, the highest one is in front) and **audio tracks** (A1, A2…, in green;
  their sounds are added together).
- A video with sound gives **two linked clips**: the picture on a video track, the sound on the audio track with the
  same number (V2 → A2). They move, trim, split and delete together.
- **Unlink** (Ctrl+L, Sequence menu or right-click on the clip): picture and sound become independent, for example
  to keep the sound of a video and put another picture over it.
- A clip **cut in two by a passage placed over it** gives two independent pieces, each with its own sound, as with the
  razor. If the passage has no sound, the original sound goes on underneath and both pieces stay linked to it.
- **Link selected clips** (Ctrl+Shift+L, Sequence menu or right-click): choose several clips with **Ctrl + click**
  (for example a video and a music, or a picture and its shifted sound), then link them: they are moved, cut, trimmed,
  copied and deleted together, keeping their offset. Ctrl+L unlinks them.
- **Select a whole track**: right-click the track (or its name), **Select all clips of track**.
- **Merge selected clips** (Ctrl+G, Sequence menu or right-click; or right-click the track, **Merge all clips of
  track**): the clips of a same track, gaps and transitions included, become **a single element**. It is moved, cut,
  trimmed, copied, and takes fades, transitions and effects as one block (for example to enlarge everything or make it all
  transparent). The linked sound is merged at the same time on its track; a clip lying between two selected clips is taken
  too. Dashed lines show the clips inside.
- **Unmerge** (Ctrl+Shift+G): the original clips come back with their settings, cut the way the element was. Effects set on
  the whole element are removed. Speed, freeze frame, background removal, removed text and voice separation are set on the
  original clips, before merging.
- A video or a picture only goes on a video track, a sound (MP3, WAV…) only on an audio track.
- **Add / delete a track**: right-click on the timeline, or **Sequence > Add a video / audio track**. At least one
  video track and one audio track always remain.
- **Eye** next to the name of a video track: hide it; **speaker** of an audio track: mute it.
- **Track height** (right-click on the timeline, or View menu): small, medium or large; or **Ctrl + wheel** to set it
  finely. With many tracks a scroll bar appears on the right (**Shift + wheel** to go up / down).

## Sound: volume, waveform, level

- Sound clips show their **waveform** (computed the first time in the background, then kept in the work folder)
  and a **yellow line: the volume**.
- **Volume of a clip**: select the sound clip, then in PROPERTIES > VOLUME use the slider or the box (from muted to
  +12 dB; **0 dB** = original volume, −6 dB = half). Or, on the timeline, **drag the yellow line** up or down.
- **Volume that changes over time** (lower the music while someone speaks, make a sound rise…):
  **Ctrl + click** on the yellow line places a point; **drag** it to set its time and level. Between two points the
  volume moves smoothly from one to the other. **Right-click** a point to remove it; right-click the clip for
  "Remove all volume points" or "Volume at 0 dB".
- With points, the PROPERTIES setting raises or lowers **the whole line** at once.
- **Level meter** to the right of the preview: during playback, two bars (left, right) show the sound level.
  Green: fine; yellow: loud; **red: too loud**, the sound may clip (lower the volume).
- Since a video and its sound are linked, the volume is set on the **sound clip** (track A).

### Sound effects: echo, room, telephone…

Choose a **sound clip**, then PROPERTIES > **ADDED EFFECTS** > **Add an effect…**: echo, room (reverb), telephone,
old radio, bass, treble, deep bass, clarity, de-esser, compressor, wider stereo, chorus, flanger, phaser, tremolo,
vibrato, auto-pan (left-right), bitcrusher. Each effect has its settings; you can add several, untick them to listen
without, change their order or remove them, like picture effects.

**Even out the volume** (same perceived loudness everywhere, EBU R128 standard):

- **Sequence > Even out the volume…**: all sounds of the audio tracks that are not muted; or right-click a clip >
  **Even out the volume…**: this clip only (and its linked sound).
- Choose the loudness wanted: **-14 LUFS** (YouTube, Instagram, TikTok, Spotify: recommended), **-16 LUFS**
  (podcasts, Apple Music) or **-23 LUFS** (television).
- Pixane Video measures the **perceived** loudness of each clip (like the ear, not just the peaks), then sets its
  volume: music that is too loud is lowered, a voice that is too quiet is raised.
- A sound is never raised to the point of **clipping**: its peak stays below -1 dB. If it cannot reach the loudness
  wanted, it is raised as much as possible (a message says so).
- The setting shows in **PROPERTIES > Volume** (volume points follow); **Undo** restores everything at once.
- For a voice and music together, even out first, then lower the music by a few dB.

**Final loudness on export** (same loudness from one video to the next):

- In **Export**, **SOUND** part, **Final loudness**: **-14 LUFS** (recommended: Internet, phone, TV), **-16 LUFS**
  (podcasts), **-23 LUFS** (broadcast TV standard, quieter) or **As is**.
- Before writing the file, Pixane Video listens to the final sound (all sounds mixed, with volumes and fades),
  measures it the way the ear does (EBU R128 standard), then raises or lowers it all at once to this loudness. The
  first half of the progress bar is this listening.
- Result: all your videos exported with the same choice sound as loud as each other, in Chrome, on a phone or on the
  TV. The sound never clips (peak below -1 dB); the differences inside the video (quiet part, loud part) remain.
- **Loudness normalization** (above) evens out the clips while editing; the **final loudness** sets the result. Both
  go well together.

**Lower the music under the voice** (ducking):

- **Sequence > Lower the music under the voice…**: choose the **voice** track (for example A1, the sound of the
  video) and the **music** track, by how much to lower (12 dB recommended: the music stays audible) and the
  **recovery** (time for the music to come back after the voice).
- Pixane Video finds the moments when the voice is heard (short silences between sentences are filled), then places
  **volume points** on the music: it goes down just before the voice and comes back gently after.
- The points are shown and can be adjusted on the timeline; **Undo** removes them all at once. The music's volume
  already set (and its points) is kept: the lowering is added to it.
- For a voice recorded with music (song, video with background sound), separate the voice first (**Voice and music
  (AI)**).

## Speed: slow motion, fast motion, reverse, freeze frame

- Select a video (or sound) clip, then in PROPERTIES > SPEED: the % box (from 10 % to 1000 %) or the buttons
  **25 %, 50 %, 100 %, 200 %, 400 %**. 50 % = slow motion (the clip lasts twice as long), 200 % = fast motion.
  **Reverse**: the passage plays backwards.
- Linked picture and sound change together. Slowed-down sound gets lower, sped-up sound higher (you can unlink it,
  then mute or lower it).
- A slowed-down clip grows up to the next clip on its track, no further: trim or move the next one to make room,
  then lengthen the slow clip by its right edge.
- On the timeline, the speed is shown before the clip name ("50 % · …", "◀" for reverse).
- **Freeze frame** (**Sequence > Freeze frame**, **Shift+F**, or right-click > "Freeze frame here"): from the
  playhead on, the clip shows a single picture, the one at that moment; the sound goes on. The frozen clip can be
  lengthened or shortened like a photo.

## Effects: colours, crop, zoom, rotation

Select a video clip or a photo, then PROPERTIES > EFFECTS (a clip with effects shows "fx" before its name):

- **Brightness, Contrast, Temperature** (warmer / cooler) from −100 to 100; **Saturation** from 0 % (black and
  white) to 200 % (vivid colours).
- **Crop**: remove the left (L), right (R), top (T), bottom (B) edges, in %; they become transparent (the track
  below shows through, or black).
- **Zoom** (100 % = normal size), **Position** X / Y (offset in % of the picture), **Rotation** in degrees. What
  goes outside the frame is transparent. The settings accept **decimal numbers** (for example 12.5 %).
- **Flip**: **left to right** (mirror) and / or **upside down**.
- **Motion (Ken Burns)**: the zoom and position above are those at the **start** of the clip; set those at the
  **end**: the picture moves smoothly from one to the other (great for bringing photos to life).
- **Opacity**: 100 % = normal, 0 % = invisible (the track below shows through).
- **Blend**: how the clip mixes with the tracks below. **Screen** or **Add**: a video of fire, sparks, smoke, snow or
  "light leaks" filmed **on a black background** is laid on without the black (put it on a track above); **Multiply**
  removes white (drawing, paper, texture); **Overlay**, **Soft light**, **Hard light**: textures and contrast;
  **Lighten**, **Darken**, **Difference**. Opacity sets the strength.
- **Blur**, **Sharpness** (stronger details), **Vignette** (darker edges), **Grain** (moving film grain), **Glitch**
  (split colours and bands that jump now and then): from 0 to 100. With keyframes, a blur can for example come in or
  go away smoothly.
- **Reduce noise** (0 to 100): removes image noise, the swarming grain of videos filmed in the evening or in a dark
  room (phone, small camera), and small compression flaws. 20 to 40 is often enough; too strong, the picture becomes
  smooth like wax. It is computed picture by picture, before the other effects.
- **Remove effects** resets everything (except the size in the edit). Successive changes to the same clip are undone in one go.

### Added effects: glow, VHS, twirl…

PROPERTIES > **ADDED EFFECTS** > **Add an effect…**: a gallery shows each effect **on the clip's picture** (search
and categories). Double-click, or **Add**. You can stack several: they apply from top to bottom (▲ ▼ to change the
order, the box before the name to switch it off for a moment, the bin to remove it). Each effect has its sliders.

- **Light**: Glow (bright areas shine), Soft diffusion, Light leak (coloured patches sliding along the edges), Light
  rays (from a chosen point), Lens flare.
- **Blur**: Motion blur (in one direction), Radial blur (zoom), Spin blur, Miniature (tilt-shift).
- **Distortion**: Waves, Ripple (water drop), Twirl, Fisheye lens (bulging or hollow), Mirror, Kaleidoscope, Camera
  shake, Heat haze (mirage).
- **Style**: Pixelate, Halftone (printing dots), Comic book, Pencil drawing, Posterize, Emboss, Neon edges, Oil
  painting.
- **Retro**: VHS tape, Old film (sepia, scratches, dust), Old TV screen, RGB split, Duotone, Film black and white
  (with the photographers' colour filter).

Moving effects (light leak, waves, VHS, old film, camera shake…) change on every frame, during playback and on
export. **Remove effects** also removes the added effects.

#### OpenFX plugins (effects from other publishers)

Pixane Video can use **OpenFX plugins**: effects sold or given by other publishers (`.ofx.bundle` files), the same as
in other editing software. To add them:

1. Install the plugin with its installer (it usually goes to `C:\Program Files\Common Files\OFX\Plugins`), or copy
   its `.ofx.bundle` folder into the **OpenFX plugins** folder chosen in **Edit > Preferences > Folders** (by default:
   `%LOCALAPPDATA%\Pixane\Plugins OpenFX`, no need to be an administrator).
2. Restart Pixane Video.
3. **Add an effect…**: plugins are in the **OpenFX plugins** category, previewed on the clip's picture. They stack
   like the other effects; their settings (sliders, boxes, lists, colours) appear under their name.

They also apply on export. If a project uses a plugin that is no longer installed, the effect stays in the list with
the message "OpenFX plugin not found": the clip is shown without it. Limits: only "filter" plugins (one input
picture) are offered; their special settings windows and on-picture drawing are not supported yet. Each plugin keeps
its publisher's licence.

### Keyframes: a setting that changes along the clip

Each EFFECTS setting (colours, crop, zoom, position, rotation, opacity, blur, sharpness, vignette, grain, glitch) has
a small diamond ◇ on its right, and so does each slider setting of the **added effects** (glow, VHS, posterize,
swirl…).

1. Put the playhead in the clip, set the value, click the diamond: it becomes filled ◆ (a **keyframe**).
2. Move the playhead, change the value: a new keyframe is added by itself.
3. Between two keyframes, the value moves from one to the other. The diamond is yellow when the setting is animated;
   keyframes show as small yellow diamonds at the bottom of the clip, on the timeline.

- **◀◆ / ◆▶** (or **Alt+←** / **Alt+→**, Sequence menu): go to the previous / next keyframe (volume points
  included).
- **Transition**: how the value goes to the next keyframe: **Steady**, **Smooth** (eases in and out), **Speeding
  up**, **Slowing down**, **Jump** (keeps the value, then changes at once).
- Clicking a filled diamond removes that keyframe; with no keyframe left, the setting becomes fixed again.
- The keyframes of an added effect follow it when it is moved up or down in the list, and go away with it when it
  is removed.
- Zoom and position keyframes replace **Motion (Ken Burns)**. They follow the frames of the file: they stay in place
  when the clip is cut or trimmed.

## Place, resize and crop with the mouse

Select a clip on the timeline (video, photo, title, lower third, particles…) and put the playhead on it: a **frame with
handles** surrounds it in the preview (not during playback).

- **Drag inside the frame**: the clip moves wherever you want (it snaps to the centre). For a title or a lower third,
  this fine-tunes its place on top of the 9 positions of the grid.
- **Drag a corner**: the clip grows or shrinks from its centre.
- **Drag the handle in the middle of an edge** (left, right, top or bottom): that edge is **cropped**, the picture stays
  in place.
- **Crop button** (on the right under the preview): the corners crop too, the removed part is shown darkened, and the
  picture can no longer be moved by mistake. Press the button again to go back to moving.
- **Right-click on the frame**: put the clip back in place (original size and position), remove the crop.

The values go to PROPERTIES > EFFECTS (Zoom, Position X / Y, Crop); Undo (Ctrl+Z) undoes a drag in one go. A clip with
an animated movement (Ken Burns, keyframes) is adjusted in PROPERTIES.

## Multi-camera (several cameras synced by sound)

A concert, a wedding, an interview filmed at the same time by several cameras or phones: import the videos into
MEDIA, put the playhead where the passage should start, then **Sequence > Multi-camera (sync by sound)…**. Tick the
takes (drag them in the list to choose their number) and the **sound kept** (the best camera's).

Pixane Video listens to the sound of each take and **syncs them with each other** to within 1/100 of a second: each
camera is placed on its own (hidden) track, its sound on its own track (muted, except the sound kept: you can turn
another one back on). Above them, the **result track** shows one camera at a time; it starts with the camera of the
sound kept.

Start playback and press keys **1 to 9**: the result switches to that camera from the playhead on, until the next
switch. The **cameras panel** (Sequence > Cameras panel, opened automatically) shows the picture of every camera at
the same moment; the camera shown has a red frame; a click chooses it. You can go back and change a passage: only that
passage changes. Each switch can be undone (Ctrl+Z). The pieces of the result are ordinary clips: you can then trim
them, add transitions or effects.

If the sync of a take is uncertain (no sound, a lot of noise), a message says so: check it and move it by hand on its
track.

## Rendered preview (smooth playback)

When a passage needs a lot of computing (effects, colour grading, titles, transitions, several videos on top of each
other, slow motion…), playback may skip frames. **Sequence > Render the preview of heavy passages** renders them in
the background (without disturbing your work): an **orange line** under the ruler shows a heavy passage still to
render, a **green line** a passage that is ready, played on its own and perfectly smooth.

It is **ticked by default**: rendering happens by itself, after the light copies, and a badge in the status bar
shows what is left. If you untick it, Pixane Video remembers. Once ticked, rendering resumes by itself after each change (a few seconds after the last edit, when playback is
stopped). Only changed passages are redone; **Undo** immediately finds what was already rendered. The rendered
preview follows the **playback quality** (see below): in **Full** it has the size of the sequence; in **Automatic** it is smaller
than the final picture and starts from the **light copies** when they
are ready, which makes it several times faster with 4K videos. Exporting always computes everything at full quality,
from the originals. **Sequence > Delete the rendered preview** frees the space (the files are in the work folder).

## Vertical or square format (auto reframe)

**Sequence > Sequence format and auto reframe…**: choose **Vertical 9:16** (TikTok, Reels, Shorts, stories),
**Square 1:1**, **Portrait 4:5** or **Landscape 16:9**. The short side of the frame is kept (for example 1080 × 1920
for a 1920 × 1080 sequence).

With **Reframe each clip on its subject (AI)**, every video and image fills the new frame and the framing **follows
the people** (without people: what moves). Like a camera operator, it stays still while they remain in the centre,
glides smoothly when they move, and jumps straight to the right place at each shot change. Each file is analysed
once (a few seconds per minute of video, on the graphics card).

The result is made of **keyframes** on the position (X or Y): you can adjust them in PROPERTIES. Titles do not
change. To go back, reopen the window and choose the previous format (the reframing keyframes are undone with
Ctrl + Z).

## Green screen and mask

**GREEN SCREEN AND MASK** section of the PROPERTIES of a video clip or an image.

**Remove the green screen (or another colour)**: the plain background filmed behind the person becomes transparent;
place the clip on a track **above** the new background (video, image, title). The background colour is found
automatically; **Find** looks for it again under the playhead, and clicking the colour lets you choose it.
**Tolerance**: raise it if bits of the background remain, lower it if the person becomes transparent. **Edge
softness**: gradual edge around the person (hair). **Remove colour spill**: removes the green tint the background
reflects on edges and skin.

**Mask** (**Rectangle** or **Ellipse**): keeps only the inside of the shape, the rest becomes transparent. **Centre**
and **Size** in % of the image, **Soft edge**, **Invert** to keep the outside. Examples: hide something, put a circle
around a face, show the same person twice (two clips filmed at the same place, the top one masked by half). With
keyframes, the mask can follow a movement.

## Track equaliser, compressor and plugins

Right-click an audio track > **Equaliser, compressor and plugins of track A…**. The settings apply to all clips of the track
and can be heard right away during playback.

- **Equaliser**: five sliders from −12 to +12 dB: **Bass** (80 Hz), **Low mids** (250 Hz), **Mids** (1 kHz),
  **Presence** (4 kHz), **Treble** (12 kHz). Clicking a slider's name puts it back to 0 dB.
- **Preset**: Clearer voice, Warmer voice, Less rumble (wind, footsteps, hum), More bass, Brighter music, Less
  hissing, Radio / telephone.
- **Compressor** (Light, Medium, Strong): brings loud and quiet passages closer; a voice is heard better and more
  evenly.

A limiter prevents clipping when the sound is raised. **Cancel** restores the previous settings; **Reset all to flat**
puts the equaliser and compressor back to zero. The menu shows “(set)” when a track has an equaliser, a compressor or
plugins.

### Audio plugins (VST3, CLAP)

Sound effects from other publishers (reverb, denoiser, de-esser, limiter, voice effects…) in **VST3** or **CLAP**
format can be placed on a track, after the equaliser and the compressor.

- **Add…**: the first time, Pixane Video searches for the plugins installed in the Windows VST3 and CLAP folders
  (`C:\Program Files\Common Files\VST3`, `…\CLAP`, and the same in `%LOCALAPPDATA%\Programs\Common`) and in the
  **Audio plugins** folder of the Preferences (Folders tab). **Search the installed plugins again** after installing
  others. Only effects are offered (not instruments).
- **Adjust…** (or double-click) opens the plugin's window; a plugin without its own window gets sliders. Changes are
  heard during playback and kept in the project.
- The sound goes through the plugins **from top to bottom** (**Move up** / **Move down**); the **box** turns a plugin
  off without removing it. Plugins are also used when exporting.
- A plugin that cannot be found (project opened on another computer) is shown and skipped: the sound goes on without
  it.
- The search and the settings windows run separately: a plugin that crashes at that moment does not close Pixane
  Video. During playback it runs inside Pixane Video: **save your project** before trying a new plugin. Plugins are
  not shipped: each keeps its publisher's licence.

## Recording the screen or the webcam

**Sequence > Record the screen or the webcam…**: for a tutorial, a game session, a presentation.

- **Screen**: the screen to record (or None), **Smoothness** 30 or 60 frames per second, **Show the mouse pointer**.
- **Zoom following the mouse at each click (tutorials)**: the mouse is noted during the recording; once the capture is
  placed, the picture smoothly zooms in a little before each click, follows the mouse, then goes back to the whole
  screen (clicks close together make a single zoom). These are zoom and position **keyframes** of the clip: change them
  in **PROPERTIES**, or untick **Zoom following the mouse at each click** in the clip's right-click menu to remove them
  (tick it to put them back). To point at a precise place, see also the **Markers** templates (arrow, circle, box,
  click) in **Sequence > Title templates…**.
- **Webcam**: the camera to record at the same time (or None).
- **Microphone**: the voice, recorded with the screen (or with the webcam if there is no screen).

**● Record**: after a 3-second countdown, Pixane Video is minimised and a small red bar stays at the top of the
screen, with the elapsed time and **■ Stop**; it does not appear in the video. When stopped, the files (MKV, H.264
picture encoded by the graphics card) are saved in Documents\Pixane Video\Captures, added to MEDIA and placed at the
playhead: the screen on a free video track, the webcam small in the bottom right corner, on the track above (zoom and
position can be changed in PROPERTIES).

If the microphone or the webcam does not open, check in Windows: Settings > Privacy & security > Microphone or
Camera.

## Voice-over and background noise

**Sequence > Record a voice-over…**: choose the **microphone** (the **Level** bar shows whether it hears you; speak
normally, it should reach two thirds), then **● Record**. By default: a 3-second **countdown**, the edit **plays**
while you speak and its **sound is muted** (so the microphone does not record it; with headphones you can leave it).
**■ Stop**: the voice (WAV file in Documents\Pixane Video\Voix off) is placed where the playhead was at the start,
on a free audio track (created if needed), and added to MEDIA.

If the microphone does not open, check in Windows: Settings > Privacy & security > Microphone.

**Reduce background noise** (PROPERTIES of an audio clip, under the volume): **A little**, **Medium** or **A lot**.
Removes hiss, hum and constant noises (fan, fridge, light wind) from a voice; “A lot” can make the voice sound a
little metallic. The noise is learned while listening: it is removed after one or two seconds of playback.

## Colour grading

In the **PROPERTIES** of a video clip or photo:

- **Tint** (in EFFECTS): towards green (−) or magenta (+), in addition to **Temperature**.
- **Automatic white balance**: looks at the picture under the playhead and sets the temperature and tint so that
  greys become grey again (photos that are too yellow, too blue, too green).
- **COLOUR GRADING**, three **wheels**: **Shadows**, **Midtones**, **Highlights**. Drag the point towards a colour
  to tint that part of the picture (for example bluish shadows and warm highlights); the slider under the wheel makes
  it darker or lighter; double-click the wheel: back to the centre.
- **Curve**: Luminance, Red, Green or Blue. Click to add a point, drag it; right-click or double-click removes it.
  An “S” curve gives more contrast; **Reset to straight** cancels the chosen channel.
- **LUT (.cube)…**: a ready-made colour table (a film “look”, or the conversion of a video shot in a flat / log
  profile). **LUT strength**: from 0 to 100 %. “Collect the project” also copies the .cube file.
- **Remove the colour grading** resets the wheels, curves and LUT.

**View > Histogram and vectorscope** opens a small window measuring the preview picture: the **histogram** (red,
green, blue and luminance: blacks on the left, whites on the right) and the **vectorscope** (the further a point is
from the centre, the more vivid the colour; the squares mark red, yellow, green, cyan, blue and magenta; the dotted
line is the skin-tone line).

## The AI menu

**The AI in Pixane Video works on your computer, not online in the cloud.** A paid service, computing on large servers, will often be faster: a little waiting is the trade-off Pixane offers you. In return, it is free and your videos stay with you. The more powerful your computer, above all the **graphics card**, the less you wait.

All the artificial intelligence features are gathered in the **AI** menu (as in Pixane Photo). They act on the
timeline's **chosen clip** (or its linked clip: the picture to remove a text, the sound for voice and music); the
lines are greyed out if the chosen clip does not fit.
- **Automatic subtitles…**, **Translate the subtitles…**, **Search what is said…**
- **Remove a text (AI)…**, **Remove an object (AI)…**, **Put back the original picture**
- **Cut out the person (AI)** (tick box), **Sequence format and auto reframe…**
- **Upscale or slow down (AI)**: **Upscale ×2 / ×4**, **Smooth slow motion ×2 / ×4 / ×8** (see below)
- **Remove the voice (keep the music)**, **Keep only the voice**, **Original sound**
- **AI settings…**: opens Preferences on the Artificial intelligence tab (graphics card, language).

These features also stay in a clip's right-click menu and in PROPERTIES.

**During a calculation** that shows a waiting window, you can still look at your edit: wheel to zoom in the preview, drag
to move the enlarged picture, scroll and zoom the timeline (wheel, Ctrl++ / Ctrl+-). Anything that changes the edit waits
until the end. Working windows have minimize / maximize / close buttons; minimizing one minimizes all of Pixane Video.

## Cutting out a person (AI)

In **PROPERTIES > EFFECTS** of a video clip or photo, tick **Cut out the person (AI)**: the person or people are
kept, the rest becomes transparent. Put the clip on a track **above** another clip (a set, a colour, another
video): that background shows around the people. With nothing below, the background is black.

- Computation happens **in the background** ("Cutout" progress at the bottom of the window), on the graphics card
  (DirectML: NVIDIA, AMD or Intel) or otherwise on the processor. Roughly 15 frames per second with a recent card.
  The edit stays usable meanwhile; the cutout appears when computation is finished.
- A file is computed only once (kept in the work folder), even if it is used in several clips. Other settings (slow
  motion, reverse, crop, zoom…) keep the cutout.
- The first time, the **MODNet** model (Apache 2.0 licence, 25 MB) is downloaded from Hugging Face (you are asked,
  or use the Preferences button, or the installer checkbox).
- Made for people (portraits, dancers, presenters). Objects and animals are not cut out.

## Upscaling or slowing down a video (AI)

**AI > Upscale or slow down (AI)**, on the chosen video clip:
- **Upscale ×2** or **×4**: the picture becomes 2 or 4 times larger, and the AI (Real-ESRGAN) redraws the details
  instead of simply enlarging the pixels. For an old video, a small phone video, or a 720p video in a 4K sequence. The
  sound is kept. Up to 8K at most.
- **Smooth slow motion ×2**, **×4** or **×8**: the video becomes 2, 4 or 8 times slower, and the AI (RIFE) invents the
  missing frames between the real ones: the movement stays smooth, without stutter (ordinary slow motion repeats
  frames). No sound (slowed sound would make no sense).

Only the **used part** of the clip is calculated. The result is a new file (**AI** folder next to the projects, in
very high quality H.265), added to **MEDIA** and placed **at the same spot on the track above**; the original is
**disabled** underneath (right-click > **Enable the clip** to get it back, or **Undo**). The clip's colours, crop and
frame are kept. A window shows the progress and the time left; **Stop** at any moment. The calculation is done on
this computer, by the graphics card (otherwise by the processor, much slower); count a few seconds to a few minutes
per second of video depending on the size. The models (Real-ESRGAN 5 MB, BSD-3; RIFE 4.25 22 MB, MIT) are
downloaded only once, on first use (also in **AI settings…**). The clip must be at its normal speed (100 %).

## Removing a text or an object (AI)

To remove a title, an artist name or a burnt-in logo from a video: right-click the clip > **Remove a text (AI)…**. A
window shows a frame of the clip, with the texts found **framed**:

- keep the frames of the texts to remove; **right-click** (or Delete) a frame to remove it (for example a shop sign
  that is part of the scene);
- draw your own rectangles with the mouse if a text is not found;
- or choose the **Brush** tool and paint over the text (free shape: rounded logo, slanted text); the **Eraser** removes
  part of the paint; the **size** is set with the slider or **Ctrl + wheel**. With **the whole rectangle**, exactly what
  is painted is removed; with **the letters only**, the AI looks for the letters inside the paint; with **the whole
  block**, each painted patch that holds text is removed entirely;
- **zoom**: the **wheel** enlarges the picture under the mouse (or **−**, **+**, **100 %**, **Whole picture**); middle
  button, or **Space** + drag, to move around in the picture;
- a frame is **moved** by dragging it and **resized** by its corners;
- **start and end**: bring the slider to the first frame of the text, **Start here**, then to the last one, **End here**
  (arrows ◀ ▶: frame by frame), or drag the ends of the **Part** strip. Only this part is rebuilt: useful when several
  texts follow one another. **Whole clip** goes back to everything. For a text that fades in or out, take the whole
  fade;
- **Remove and go to the next part**: the window comes back at the following frame, with the same frames, for the next
  text;
- if the text is not there yet on the frame shown, pick another frame with the slider, then **Find the texts on this
  frame**;
- **To remove**: **the letters only** (titles, names), **the whole block** around the text (logo with a drawing) or
  **the whole rectangle**, even without text (channel logo). For a logo (drawing, frame, white square…), choose
  **the whole rectangle**: it is the safest.

With **the letters only**, a title that does not move is removed **letter by letter**, shadow included: the scene
visible between the letters is left untouched. Pixane Video also measures when the title appears and disappears: during
a fade it is removed to the very end, and a frame where it is not there stays intact, even after a change of shot.
The video AI finishing pass is then skipped for those frames: they are already sharp, and the calculation is much
shorter. A title that moves or grows is redone as a rectangle, as before.
A title in a **strong colour** (pink, white…) is recognised by its colour: the faces and objects behind it are not
redone. On a **plain or blurred background**, the picture's own gradient and grain are carried on under the letters.

**Little by little**: after a first text, right-click > **Remove another text (AI)…** to add another one (one line,
then another…). The texts already removed **stay removed**: they are shown in grey in the window, and the new text is
computed on the already cleaned picture. **Put back the last removed text** takes back only the last one; **Put back
the original picture** takes them all back.

**Removing an object** (thing, stain, logo, passer-by…): right-click the clip > **Remove an object (AI)…**. It is the
same window, without the text search: paint the object (shadow and reflection included) or draw a rectangle around it,
then choose the **start** and the **end**.

- The object **does not move** in the picture: a single part, all the time it is there.
- The object **moves**: tick **Track the moving object (AI)**. Choose a picture where it is clearly visible and show it
  **on that single picture**: one frame per object (one around the person, **another around their shadow**: it is not
  included automatically), or a little paint on it. **See the tracking** computes and shows in red what will be
  removed; move the slider to check. If something is missing, add a frame on the same picture. Then **Remove the
  object**. Very blurred edges or a very thin shadow may leave a small trace.
- **Ropes, wires, antennas**: too thin to be tracked. Tick **Include thin parts (ropes, wires, antennas)**: everything
  inside the outline stretched around the object (like a rubber band) is removed. For a boat, a crane, a bicycle…; leave
  it unticked for a person.
- **Without tracking**, or if it fails (very blurred or very small object): work in **small parts** (half a second to two seconds). Paint the whole spot it goes through
  during this part, **End here**, then **Remove and go to the next part**: move the frame (or paint again), choose the
  end, and so on. The shorter the part, the smaller the area and the better the result. The parts of a series know
  each other: none takes the object back as background, and **Put back the last** takes them back together.
- Before the start and after the end, the spot must be **clear**: Pixane Video takes the real background there.
- With tracking, each hidden spot is followed from frame to frame until it is really visible; what never is gets made up
  **only once**, then follows the camera movement: the rebuilt background does not shimmer, even when the camera goes
  along with the person during the whole shot.
- With the **Pixane Suite AI engine** (ComfyUI with Flux Fill), this made-up background is **redrawn in high
  definition** by Flux Fill: sharp trees, cobbles and grass instead of a blurry "watercolour" look. The engine is started
  on its own, hidden, if it is not already open (be patient the first time), and takes about one more minute per
  made-up part. Setting: **Preferences > Artificial intelligence > Remove a moving object**.
- The AI engine is **the same for the whole Suite**: **AI > Install the AI engine…** (or the button of the same name in
  Preferences, or the installer's checkbox) installs it if it is not on the computer (about 30 GB with the video AI, from GitHub and
  Hugging Face, NVIDIA card needed; non-commercial FLUX.1 [dev] licence to accept). If it is already there (installed by
  Pixane Photo or ComfyUI), Pixane Video only adds what it is missing. You can stop: the installation resumes later where
  it stopped. Without this engine, LaMa works alone.
- **Pixane Photo and Pixane Video open at the same time**: since the engine is shared, Pixane Video waits for the engine
  to finish a Pixane Photo calculation before starting its own. It also checks that enough memory is free; if not, it
  first empties the engine and pauses briefly. The large models of the two programs are never loaded together and the
  computer does not run out of memory.
- **Finishing with the video AI** (text or object): with the video models of the AI engine (Wan 2.1 VACE, about 11 GB,
  ticked by default in **Install the AI engine…**), the erased area is then **redone over a whole run of frames at
  once**: no more blurrier rectangle, smudge or background jumping from one frame to the next. The original **grain**
  (TV snow, film, video noise) is taken around the area and put back inside. Count about 2 more minutes per 2 seconds.
  Setting: **Preferences > Artificial intelligence > Remove a text or an object**; the **fast mode** (about 4 times
  faster) sometimes makes up objects (letters, smudges): Pixane Video then redoes the piece in normal mode when it sees
  it, but not always. In both modes, each redone piece is **compared with the first erasing**: if the video AI has
  drawn something other than the background there (an object, a face…), that piece is rejected and the first erasing
  is kept.
- At the bottom left, the **AI engine** badge takes the colour of its state: ready (green), on standby (grey: installed,
  it starts on its own when needed), starting (blinking orange), not installed or without Flux Fill (red: a click opens
  the installation).
- A very large object, or one in front of a moving background (crowd, water), shows more after the computing.

Only what is inside the frames is removed, during the chosen part. For each spot hidden by the text, Pixane Video looks for
the **real background** in the other frames of the video (before or after, when the camera has moved or when the text
is not there), at full resolution; what is visible in no frame is **made up by the AI** from its
surroundings, small piece by small piece to stay sharp.

- The computation runs **in the background** (“Text removal” progress at the bottom of the window); the clip keeps its
  text in the meantime. Rough idea: one minute per second of text in 4K, much less in HD.
- **Stop** (link next to the progress) ends the calculation; the clip keeps its text. If the part to process lasts more
  than 10 seconds, Pixane Video warns you before starting: for a single frame, set **Start here** and **End here**.
- **Your file is not modified**: right-click > **Put back the original picture** to go back (or Undo). The result is
  stored in the work folder.
- Best result when the camera moves or when the text appears and disappears: the real background is then visible
  elsewhere. On a still shot with a text that never leaves, the background is entirely made up.
- The first time, two models (Apache 2.0 licence, 213 MB in all) are downloaded: **PP-OCRv4** to find the text and
  **LaMa** to rebuild what is hidden (question asked, or buttons in the Preferences). To track an object, the
  **SAM 2.1** model (Meta, Apache 2.0 licence, 165 MB) is also downloaded, in the same way.
- **Drop shadow and real scenery**: a title's soft shadow (grey on a light wall) is removed with it. When the hidden
  scenery shows later in the shot (the title goes away, the camera slowly drifts), Pixane Video looks for it up to a
  few seconds further, aligns it exactly and uses it instead of inventing it.
- **Living grain**: when the redone area stays still while the scenery flickers (video grain, film dust and
  scratches, TV snow), Pixane Video lays the grain of the same frame, taken just next to it, back into the area: it no
  longer shows as a still window. Where the redone scenery already moves like its surroundings, nothing changes.
- **Automatic check**: when the computation is over, Pixane Video looks at **every frame** it redid, and at those just
  before and just after the part. It measures how much of the original text can still be seen, comparing the place of
  the text with the scenery around it. If it finds something, a window says so, with the times, and **Show the place**
  takes playback there:
  - **the text is still visible just next to the part**: often the end of a fade; make the start or the end of the
    part longer and run it again;
  - **a trace of the text is still visible** from one time to another (about x %);
  - **the outline of the letters stays visible, still**, during the whole part (while the scenery moves).
  No window means nothing was found: a good sign, but still look at the result.
- Only remove texts from videos you are allowed to modify.

## Removing or keeping the voice (AI)

For a song: remove the voice (keep the music, for karaoke or background music) or keep only the voice.

- Right-click a sound clip, or a video with linked sound > **Voice and music (AI)**:
  - **Remove the voice (keep the music)**;
  - **Keep only the voice**;
  - **Original sound** (to go back; **Undo** works too).
- Pixane Video separates the voice and the music **once per file**, in the background (about a minute and a half for
  a 3 min 30 song). Progress is shown at the bottom of the window; meanwhile, the original sound plays. The result is
  kept in the work folder ("voix" subfolder): other clips of the same file are then immediate.
- The choice applies to this clip: for example, keep the voice at the start and remove it in the chorus by splitting
  the clip in two. The waveform shows the sound actually played, and the export uses the separated sound.
- The separation is very good but not perfect: a faint echo of the voice or instruments may remain.
- The first time, the **HT-Demucs** model (Meta, MIT licence, 166 MB) is downloaded from Hugging Face (asked on
  first use, or **Edit > Preferences > Artificial intelligence**, or installer box). After that, **everything is done
  on the computer**, by the processor (this model needs more memory than common graphics cards have).

## Controlling Pixane Video with an AI assistant

An AI assistant (Claude Code, Claude Desktop or another **MCP**-compatible program) can do the editing for you: "cut
the video at 12 seconds, put a crossfade, add the title Holidays 2026 in yellow for 3 seconds, then export for
YouTube".

**Which assistants?** Not only Claude: Pixane Video uses **MCP**, an open protocol.

| Assistant | Connection to Pixane Video |
|---|---|
| **Claude Code**, **Claude Desktop** (Anthropic) | in one click |
| **Codex** (OpenAI), **Gemini CLI** (Google), **LM Studio** (AI on your PC) | in one click too; set up according to their documentation, not yet tried in real use |
| **Cursor**, **VS Code** with GitHub Copilot | by hand, with **Copy the setup text**; compatible according to their documentation, not yet tried with Pixane Video |
| Any other program that accepts a local MCP server ("stdio") | by hand, in the same way |

An assistant used only in the browser (the ChatGPT website, for example) cannot connect directly: Pixane Video can only be
reached from your own computer.

For **Codex**, **Gemini CLI** and **LM Studio**: **Connect to…** buttons in the Preferences, then restart the assistant. The
rest of its configuration is kept, with a copy ending in `.avant-pixane`. In LM Studio, then turn on
`pixane-video` in the tools of the conversation, with a model that can use tools.

- **Preferences > AI**: click **Connect to Claude Code** or **Connect to Claude Desktop**. Pixane Video registers
  itself in the assistant (for all folders in Claude Code; the rest of the Claude Desktop configuration is kept, with
  a copy ending in `.avant-pixane`) and ticks **Let an AI assistant control Pixane Video** (unticked at first): click
  **OK**, then restart the assistant (Claude Desktop: quit it from the notification area too). It is done once.
- Another MCP assistant, or to do it yourself: **Copy the setup text** and follow it.
- At the bottom of the window, the **AI assistant** badge takes the colour of its state: grey (not connected), blinking
  orange (Claude Code is starting and connecting), green (**connected: Claude Code**; connection and last action times
  in the tooltip), red (problem: no free port, key refused). When the assistant is closed it turns grey again; an
  assistant left open while Pixane Video restarts reconnects at its next request.
- Even simpler: **AI > Open Claude Code (control Pixane Video)** opens Claude Code in a terminal, already connected
  (nothing to register or restart); the assistant box gets ticked. Claude Code must be installed (a Claude account is
  needed): otherwise Pixane Video offers its installation page.
- When installing Pixane Video, the box **Connect Pixane Video to the AI assistants installed on this PC** makes the
  connection with those already there (Claude, Codex, Gemini CLI, LM Studio) (otherwise nothing happens).
- Pixane Video must be open. The connection only works **on this computer** and is protected by a random key. Pixane
  Video sends nothing over the Internet; what you tell the assistant follows the rules of the assistant you chose.
- The assistant can: read the edit, import and place media, cut, trim, move, delete, add tracks, titles,
  transitions, fades and markers, set the volume, speed and colours, look at a picture of the edit, undo, and add an
  export to the queue. It can also crop, make a Ken Burns move, a green screen, a mask, apply a LUT, **cut out the
  person**, change the blend mode and the framing, hide or mute a track, delete a track, turn a clip off, change the
  edit format (vertical…), **save the project**, keep only **the voice or the music** (AI), **enlarge** or **slow down**
  a clip (AI). It can also **remove a text or an element** from a clip with Pixane Video's engine: it gives the zone
  (or lets it find the text), the start and the end, follows an element that moves, watches the progress, then checks
  the result frame by frame. For automatic subtitles, **Even out the volume**, the music under the voice, the format
  with automatic reframing, multicam, the beat, the visualizer, the voice-over and the capture, it opens the window:
  you start the calculation.
- **Its way of working**: it uses **Pixane Video's own tools first** and looks at the result. If it is still not
  clean enough, it can do better with its own means on your PC (Claude Code, for example, with ffmpeg or a small
  program), then it brings the result back into the edit as **a new video file**: it can still be undone and it
  tells you what it did. It never changes your original files.
- **Everything stays under your control**: every change goes into the history (Ctrl+Z) and into the **Assistant's
  changes** panel. **Keep** accepts them all; **Refuse all** puts the edit back as it was before the first change
  (Ctrl+Z gets them back if you change your mind).

## Titles

- **Sequence > Add a title** and choose a template, or **Ctrl+T** (centred title), or the **Add a title** button.
  The title goes at the playhead, on the **chosen track** (the last track clicked; **V2** if none). If that track is
  already used at that place, it goes on the first free track above, or on a new track at the top: a title never
  cuts a clip already placed.
- Eight templates: **centred title**, **title and subtitle**, **lower third** (name and place, bottom left),
  **artist and title lower third** (with a logo, see below),
  **boxed text**, **rolling credits** (bottom to top, for the end of the film), **typewriter** (letters appear one by
  one) and **scrolling text** (one line crossing the picture from right to left, like a news ticker; several lines
  of text are put end to end).
- **Add a font**: **File > Add a font…**, or the **+** button next to the **Font** list. Choose one or more .ttf, .otf or .ttc
  files, or the downloaded **.zip** as it is. The font is installed for your Windows account: it can be used in other
  applications too, and is removed in **Windows Settings > Personalisation > Fonts**.
- **Sequence > Title templates…**: animated titles ready to fill in. Choose a template on the left, set your
  **logo**, your **colours**, your **texts**, the font, size and position: the animation is shown right away, then **Add**.
  The logo, colours and font are kept for next time; everything can be changed later in **PROPERTIES**. Without a logo,
  the text takes its place.
  On the left, the categories open and close with a click: templates, lower-third families, then text and logo
  arrivals and effects; clicking an effect tries it in the large preview, above the settings.
  **Markers (tutorials)**: **Arrow** (with a text, "Click here"), **Attention circle** that draws itself, **Box** and
  **Click** (a dot and two waves); place them on the spot to show with the mouse in the preview (or with the position in
  **PROPERTIES**), turn the arrow with the rotation; the text may stay empty.
- For a title already placed, **PROPERTIES > See the arrivals and effects…** opens the same window with only its
  arrivals and effects: try them in the preview, then **Apply** (the window closes, the title changes).
  - **Artist and title lower third** (see below); **Name and role** (interview, introduction): the logo arrives with a spin, a
    bar rises and the plates of the name and role unroll. **Place and date** (travel, report): a bar rises, the plate
    unrolls, the place comes up from below and the date slides in. **Running time**, to choose: none, **timeline
    timecode** (hours:minutes:seconds:frames, the one of the timeline where the title is placed; it follows if you move the
    title), **stopwatch** (from the start of the title, to a tenth of a second) or **running clock** from the “Time” field
    (for example 14:30 or 14h30). The digits change without moving the rest of the title. **Social media**: your logo
    drops and bounces in a rounded plate with a line (“Follow us”) and your name or @handle; a button (“Subscribe”) appears,
    gets clicked and becomes “Subscribed ✓” (your own texts and colours). **3D logo alone**: the logo assembles in the
    middle of the picture, with a text and a small line centred underneath (optional).
  - **36 lower thirds** (title and subtitle, with an effect behind the text), sorted by **family** (list at the top of
    the window): *plates* (simple, two offset plates, bevelled, rounded, cut corner, coloured shadow), *lines* (line
    drawing itself, double line, brackets, frame drawing itself, vertical stroke, thick underline), *shapes* (slanted
    stripes, triangles, circles, hexagons, wave, brush stroke), *gradients and light* (gradient, neon frame, light sweep,
    halo, two colours, sweeping light), *styles* (TV news with a “Live” label, breaking news, wedding, kids, video games,
    cinema, 1980s retro, torn paper, ribbon, speech bubble, tag, tech screen). All colours can be changed; the text
    arrivals and effects work on them too.
  - **Logo arrival**: the template's, lying flat in 3D, spin, hanging and swinging, falling and bouncing, rolling in,
    assembled from pieces, outline drawn. **Logo effect**: particles, waves, sparks, confetti, light rays, dust cloud,
    light sweeping across the logo, or none. The effects use your colours. The exit is the arrival played backwards. The **logo outline** can be
    transparent (“Alpha channel” in the colour window: 0 = invisible, 255 = solid).
  - **Text arrival**: the template's, or letter by letter (list below). **Text effect**: on the text once in place, with its
    own **effect colour**. In templates, the effect goes to the main text.
  - **Save as my template…** keeps all these settings under a name, in the list (one per client or channel, for example).
    **Remove** takes it away; titles already placed do not change.
- Credits and scrolling text: the **speed** is set in pixels per second; when changing template, the title length
  is computed so that all the text scrolls by.
  When the text gets longer or shorter, the length follows (unless it was changed by hand, and without going over the
  next clip). Split in two, the scrolling goes on in the second piece.
- **Artist and title lower third** (music videos): when adding it, a window asks for the **artist**, the **title** and the
  **year** (optional), with a preview. If the video under the playhead is named “Artist - Title (2015)”, the fields are
  already filled in. In the **options**, kept for next time: the **logo** (PNG, SVG, JPEG, WebP, AI or PDF; a logo that is
  too large is fitted into its area, without distortion), the **colors** (first and second
  colours, title, artist) and the **font**. The animation runs by itself, with any logo, and everything leaves before the end of
  the clip (7 seconds at first; make it longer, the animation adapts). The logo is kept in the project. Use a logo with a **transparent
  background**: with a solid one (JPEG), a plate shows. Everything can be
  changed afterwards in **PROPERTIES**.
  Three **styles** to choose from, in the window that opens when adding it (animated preview: click it to play it again) then in
  PROPERTIES: **Pixels** (coloured pixels come together to form the lower third, then it leaves as pixels), **Vinyl** (the
  sleeve lands, a record slides out and spins, with the year on it; without a logo, a music note) and **Sound wave** (a point of
  light draws a wave and reveals the texts; the wave moves by itself, it does not follow the music). A dark logo is put on a light
  background. “Vinyl” stays open 3 seconds longer. **Size**: the title (with the year) and the artist are set separately, from 50 to
  200%, in all three styles; the rest of the lower third adapts. The other title templates have the same setting: **Main text
  size** and **Second text size**.
- **Sample logo**: templates with a logo show the Pixane Photo one. **Choose** puts yours, kept for next time; **Remove**
  takes it away.
- **Fonts**: all the fonts installed on the computer are offered. A font installed while Pixane Video is open appears
  in the lists right away, without restarting (a message at the bottom of the window says so).
- The chosen title is set in **PROPERTIES**: text (several lines), subtitle, font, size, bold, italic, colour,
  outline (with transparency), shadow, background (with transparency), position (grid of 9 places), **in** and **out** animation (none,
  fade, slide, zoom, zoom with bounce, from the left, right, top or bottom, or **letter by letter**), **text effect**, speed of the credits, of the scrolling
  text and of the typewriter.
- **Letter by letter**: letters rising, falling and bouncing, turning in 3D, zoom letter by letter, wave, typewriter
  (cursor), blur becoming sharp, scattered letters, random letters (decoding), word by word, outline drawn then filled. The
  exit is the same animation played backwards. Scripts whose letters join (Arabic, Hindi…) arrive as whole lines.
- **Text effect**: light sweep (every 5 seconds), pulsing glow (neon), moving gradient, underline, 3D thickness, **neon tubes** (the outline
  of the letters becomes a glowing tube that flickers on letter by letter; then one letter blinks now and then), two-colour
  neon (every other word takes the text colour), neon with a frame; and also: glitch (the picture jumps now and then), split colours, chrome, gold (with a light
  sweep), long shadow, double outline, letters cut in two then joined, sliding slices, highlighter, chalk, stencil,
  glitter, dotted letters (LED), words growing in turn, ripple, glass letters, rubber stamp, moving dotted outline, soft
  fire, 1980s retro. The colour is chosen next to it; no effect on karaoke, credits and scrolling text.
- A title is moved, trimmed, split and deleted like a clip. It can also go on track V1 (black background) by
  dragging it.
- Titles are drawn by Pixane Video and kept in the work folder (`%LOCALAPPDATA%\Pixane\Pixane Video\travail`).

## Particles (trial)

**Sequence > Add particles (trial)** places a particle clip on a new track above the edit, from the playhead to the end
(at least 10 s). In **PROPERTIES**, choose the **kind**: snow, rain, confetti, sparks, embers, dust in the light, bubbles,
twinkling stars; then the **amount**, **size**, **speed**, **wind** (to the left or right) and the two **colours** (a
new kind takes its suggested colours). The background is transparent: the video shows underneath. Lengthen, cut or move
the clip like a title; you can stack several (light snow + big snow…). Particles are computed: the preview and the
export are identical.

For realistic fire or smoke, a real effect video filmed on a black background works better, placed above with the
**Screen** blend mode (see Effects).

## Audio visualizer

Bars that move with the music, over the video or a picture (animated cover, music video):

- **Sequence > Add an audio visualizer**, or right-click a sound or video clip > **Add an audio visualizer**. It is
  placed on a **new video track, above the others**: for the length of the selected clip (following its audio
  track), or over all the sound of the edit.
- Pixane Video first listens to the sound once (a few seconds per song, in the background); the bars appear in
  the monitor when it is done. The result is kept in the work folder.
- Settings in the **PROPERTIES** panel (a small preview moves with sample music):
  - **Style**: bars, mirrored bars (on both sides of a line), circle (bars around a ring), wave (filled curve);
  - **Sound followed**: all the sound of the edit, or a single audio track (for example the music, without the
    voice);
  - **Colours**: a gradient from the left colour to the right one (violet → blue at first);
  - **Bars** (8 to 160), **Width** and **Height** (in % of the picture), **Sensitivity** (the bars rise more or
    less), **Position** in the picture (grid of 9 squares).
- It is a clip like a title: it can be moved, trimmed, split, and can have a fade in or out. It always follows the
  sound playing at the same time: if the music is moved or split, the visualizer follows.
- Bass is on the left, treble on the right (bass at the top of the circle, treble at the bottom).
- **Left or right position**: the width becomes 45% (otherwise there would be no room to move) and comes back in the
  middle; it stays adjustable. The circle keeps its size.

## Subtitles

**Automatic subtitles** (menu **Subtitles > Automatic subtitles…**): Pixane Video listens to the speech in the edit
and writes it as subtitles.

- Choose the **spoken language** (or "Detect automatically"): French, English, German, Spanish, Italian, Dutch…
  (nearly 30 languages in the list; the model knows 99).
- **Length**: two lines at most (recommended), one short line (handy for TikTok, Instagram), or whole sentences. A subtitle also ends at each
  **silence**, and lines are balanced (no word left on its own).
- **Create subtitles**: the sound of every audio track that is **not muted** is listened to. To leave out a clip's
  music, mute its track (speaker button) before starting.
- Subtitles arrive on a **new video track**, above the others. Each one is a "Subtitle (speech)" title:
  **double-click** to correct the text or change the font, colour, size; move, trim or delete them like other clips.
  **Undo** removes all the subtitles at once.
- They are **burned into** the exported video. To export without them, hide their track (eye button).
- The first time, the **Whisper large-v3-turbo** model (OpenAI, MIT licence, 548 MB) is downloaded from Hugging Face
  (button in the window, or in Preferences, or installer checkbox). After that, **everything happens on the
  computer**, nothing is sent over the Internet. Computation uses the graphics card (NVIDIA, AMD or Intel, with
  Vulkan) when possible: a few seconds per minute of speech; otherwise the processor (slower).

**.srt files**:

- **Subtitles > Export subtitles (.srt)…**: a file to upload with the video (YouTube, Vimeo…), so viewers can turn
  them on or off. Only subtitles on visible tracks are written.
- **Subtitles > Import subtitles (.srt)…**: bring in subtitles made elsewhere; they are placed on a new track, like
  automatic subtitles.
- A subtitle can also be placed by hand: **Sequence > Add a title > Subtitle (speech)**.

**Karaoke** (song lyrics): each word changes colour when it is sung.

- In **Automatic subtitles**, tick **Karaoke** before creating the subtitles: Pixane Video records the time of each
  word.
- In the same window, choose the **text colour** and the **colour of sung words** (karaoke) before creating.
- For a subtitle already placed: **PROPERTIES > Karaoke**, and the **colour of the words already sung** (yellow at
  first).
- **Subtitles > Subtitle colours…**: colour of the text, outline and sung words for **all** the subtitles at once
  (those of the chosen subtitle's track, otherwise all); a single step to undo.
- Without word times (subtitle written by hand, .srt file, or text corrected with a different number of words), the
  words are spread over the length of the subtitle, according to their length.
- The times follow the clip: it can be moved, trimmed or split.
- Tip: for a song, Whisper recognises the voice better when the music is not too loud.

### Translate the subtitles

**Subtitles > Translate the subtitles…**: choose the **subtitle language** and the wanted language (**Translate
into**), then **Translate**. The translated subtitles are placed on a **new track**, at the same times and in the same
style; the original ones are hidden if the box is ticked (their track stays: the track's eye shows them again).

- Each language pair uses an **Opus-MT** model from the University of Helsinki (about 110 MB, Apache-2.0 or
  CC-BY-4.0 licence), downloaded once from Hugging Face; after that everything happens **on this computer**.
- 24 source languages (including French, English, German, Spanish, Italian, Dutch, Polish, Russian, Ukrainian, Arabic,
  Chinese, Japanese, Korean…) and 19 target languages. Without a direct model between two languages, the translation
  goes through English (two models).
- The translation is automatic: read it again. A subtitle is corrected with a double-click.
- For a translated subtitle file (YouTube…), then export as .srt: only visible subtitles are written.

**Subtitles > Search what is said…** (**Ctrl+F**): type a word or phrase, the list shows each passage where it is
said, with its time. A click (or **Enter** for the next one) takes the playhead **to the exact word**. Accents,
capitals and punctuation do not matter ("ete" finds "été").

- The search uses the **edit's subtitles** if there are any. **Listen to the edit** listens to the speech itself
  (Whisper, like automatic subtitles, on this computer; the language is the one chosen for subtitles): the result is
  kept as long as the edit does not change, and searching is then instant.
- **Place a marker on each result**: a marker named after the searched word, on each passage found (one Undo removes
  them).
- The window stays open beside the edit while you work.

## Fades

- Each clip has a **fade in** and a **fade out**, set in **PROPERTIES**: length, from / to **black**, **white** or
  **transparency** (the track below shows through), and "sound follows the fade".
- Two more kinds: **Blur** (the picture blurs as it darkens) and **Film burn** (the picture overexposes, like
  burning film, and ends in warm white).
- For a **sound clip**, the fade **shape**: **linear** (constant gain, the volume changes steadily), **constant
  power** (more natural to the ear, no dip in the middle) or **exponential** (the sound mostly fades at the end).
- On the timeline, the chosen clip shows two **small round handles** at its top corners: drag them inwards to set the
  fade length (a diagonal ramp shows it on the clip).

## Transitions

- A transition goes on a **cut** between two clips touching each other on the same track.
- **TRANSITIONS** panel (under MEDIA; click its name to expand it): 17 transitions with a preview. **Drag** a transition onto a cut, or
  **double-click** it to put it on the cut nearest the playhead.
- The thumbnails show the transition between two photos. **Move the mouse** over one: the transition plays. They stay
  still if animation effects are turned off in Windows.
- **View > Thumbnails with my pictures**: the TRANSITIONS thumbnails use the two clips of the cut nearest the playhead,
  the EFFECTS ones use the chosen clip. Without a clip, the sample photos stay.
- **Ctrl+D** (or **Sequence > Add a transition**): cross dissolve on the nearest cut (one second, or the length chosen
  for new transitions, see below).
- Transitions: cross dissolve, dip to black, dip to white, wipes (right, left, down, up, diagonal), circle, diamond,
  doors, clock, blinds, slides (left, right, up), zoom. The sound fades from one clip to the other
  (a sound transition, in green, also goes on the audio track).
- Click the transition (hatched band on the cut) to change its kind or length in **PROPERTIES**; **Delete** removes
  it; or click the **red ×** that appears at its corner (or right-click > Remove). Dragging one of the **handles** on
  its edges makes it **longer** or **shorter** (it stays centred on the cut).
- **Type the length**: **double-click** the transition on the timeline, then type the length in seconds (“1.5”), in
  frames (“12 f” or “12 i”) or as a time (“1:12” = 1 second and 12 frames); or in **PROPERTIES > Duration**. The **For
  new transitions too** button (PROPERTIES) keeps this length for transitions added afterwards.
- The transition is always **centred on the cut** (straddling both clips). It uses **extra
  frames** from both files, on either side of the cut. If some are missing (clip used up to the end of its file),
  the last frame of the left clip or the first frame of the right clip is **repeated** (PROPERTIES says so):
  trimming the clips a little avoids it. A transition takes at most half of each clip. The length of the edit
  does not change.

### Sound transitions (ending a video smoothly)

In **TRANSITIONS** (and in EFFECTS > Sound transitions), three green thumbnails: **Sound: constant gain** (the
volume changes steadily), **Sound: constant power** (the most natural to the ear) and **Sound: exponential** (the
sound mostly fades at the end).
- Dropped on the **end** of a clip (right half): the sound **fades to silence**, ideal to finish a video or a song.
  On its **start** (left half): the sound **fades in** from silence. One second at first, adjustable in PROPERTIES
  (Length, Shape) or with the clip's round handle.
- Dropped on a video: it goes to its **linked sound**.
- If another sound clip touches that edge, it is a **crossfade** between both sounds (constant gain or constant
  power; exponential only exists for ends and starts). Click it to change its shape in PROPERTIES.
- Double-click the thumbnail: end of the chosen clip.

## EFFECTS panel

Below TRANSITIONS, the **EFFECTS** panel gathers every effect, with a preview: **Picture** (glow, VHS, blur…),
**Sound** (echo, room, telephone…) and **Fade ins and outs**. A search box and a drop-down list help you find the
right one.
- **Move the mouse** over a thumbnail: the picture shows without the effect, then with it; a fade plays. Sound effects
  keep their drawn wave.
- **Drag** an effect onto a timeline clip (the target clip gets an accent-coloured outline), or **double-click** it
  to add it to the chosen clip. Its settings open in PROPERTIES.
- A picture effect dropped on a sound (or a sound effect on a video) goes to the **linked clip** of the right kind.
- A fade dropped on the **left half** of a clip becomes its **fade in**, on the **right half** its **fade out**
  (double-click: fade out). One second long if there was none.

## Smooth preview: the lighter copies

**Playback quality** (list under the preview, next to the Crop button). The choice is remembered.

- **Automatic** (default): the smoothest. During playback the picture is lighter (540-line copies, smaller rendered preview),
  so a little blurry.
- **Full**: always sharp, at the size of the sequence, with the original videos. If the computer cannot keep up (4K, effects),
  playback **skips frames** but does not become blurry. The rendered preview takes more time and space.
- **1/2**, **1/4**, **1/8**, **1/16**: pictures 2 to 16 times smaller (in width and height), to make it lighter. The lighter
  copies are used only if they are at least as sharp as this choice (1/4 for a 4K sequence, 1/2 in 1080p).

As soon as you stop, the picture is sharp, and **export is always at full quality**.

- A **transparent** video (Pixane Motion title, ProRes 4444, WebM…) gets its own kind of lighter copy, which keeps its
  transparency. It is made first, in a few seconds.
- A 4K video is heavy to play: the preview may stutter. So Pixane Video makes, in the background, a **lighter copy**
  (540 lines, without sound) of each big imported video. As soon as it is ready, the preview plays it instead of the
  original **during playback** (in Automatic quality). **When stopped (paused), the picture is always at full quality**: the preview goes back
  to the originals and the full sequence, to judge sharpness. While you move the playhead, the lighter copies are still
  used (fast); half a second later, the picture switches to full quality. Progress is shown at the bottom of the window ("Lighter copies: 1 to do (45 %)").
- **Export always uses the originals**: the quality of the film is never reduced.
- **View > Preview with the lighter copies**: untick to see the originals in the preview (to judge sharpness, for
  example).
- **Edit > Preferences > Preview**: copies for videos larger than 1080p (default), for all videos larger than 540p,
  or never. The copies are stored in the work folder (`travail\proxys`) and are reused from one time to the next;
  **Empty the work folder** deletes them.
- The copy is made by the NVIDIA card when there is one, otherwise by the processor. Allow a few minutes for a
  4-minute 4K clip; you can keep editing meanwhile.

## Bringing in an Adobe Premiere Pro edit

- In Premiere: **File > Export > Final Cut Pro XML** (the most complete) or **File > Export > EDL**.
- In Pixane Video: **File > Import an edit (Premiere: XML, EDL)…** and pick the file. Clips are placed at the same
  times, on the same tracks (after the end of the edit already open), with their cross-fades. The files used join
  MEDIA. **Undo** (Ctrl+Z) removes the whole import at once.
- Files are looked for at their path, otherwise by name next to the imported file and in the folders of media
  already imported (useful for an EDL, which only gives clip names).
- Not brought over: effects, titles, speed changes and the Premiere project (.prproj, whose format is not
  published). A video's sound follows its picture; sound-only clips (music…) go on separate audio tracks.

## Carry on editing in another application

- **File > Export to another application (XML)…** writes the edit as **Final Cut Pro XML**, a format read by Adobe Premiere Pro
  (**File > Import**) and DaVinci Resolve (**File > Import > Timeline**).
- **Still editable**: clips, cuts and tracks, cross dissolves, fade-ins and fade-outs, opacity, zoom, size in the frame, volume and
  its points, markers.
- **The rest** (titles, effects, speed, merged items, other transitions, processed sounds) exists only in Pixane Video. It can be
  **rendered** as ProRes videos and WAV sounds, in a “… - items” folder next to the XML file; titles keep their transparency.
  These files are large: the space needed is shown before starting.
- The XML file **refers** to your videos, it does not contain them: keep them in the same place.
- Blend modes have to be set again in the other application. .mkv and .webm files are reported: many applications cannot read them.

## Export

- **File → Export…** (**Ctrl+M**) or the **Export…** button in the toolbar.
- On the left, the **presets**: one click fills in all the settings on the right. **Save…** keeps your settings
  (logo included) under a name, in the list; **Delete** removes one of your presets.
  **YouTube HDR** and **HDR TV** appear when the edit holds an HDR video or a clip converted to HDR.
  - **YouTube**: MP4, high quality H.264, AAC sound 320 kb/s (also for Vimeo, Facebook);
  - **Instagram / TikTok (vertical)**: upright MP4 1080 × 1920 (Reels, TikTok, Shorts); **Instagram (square)**:
    1080 × 1080; a landscape edit gets black bars;
  - **Family (small file)**: H.265 MP4, file about half the size;
  - **Archive (very high quality)**: MKV, very high quality H.265, lossless FLAC sound (large file);
  - **For another program (ProRes)**: MOV in Apple ProRes 422 HQ, 24-bit PCM sound, to carry on the work in another
    editing or visual effects program (very large file);
  - **Open web (WebM)**: VP9 and Opus; **AV1 (MKV)**: very good compression, slower to encode;
  - **Animated GIF** (480 pixels, no sound); **PNG image sequence** (one picture per file, in a folder);
  - **Sound only (MP3)** and **Sound only (WAV)**: the sound of the edit without the picture.
- **Like the original file** (under the presets): takes the format, video and sound codecs, bit rate, sample rate,
  channels of the video file most present in the edit; the picture size stays the edit's size (Sequence > Edit settings).
- **Light and colours** (shown when the edit holds an HDR video or a clip converted to HDR): **HDR10, like the original** (or **HLG**) keeps all the
  light and extended colours, in 10-bit, for an HDR screen or TV; **Standard (SDR)** plays everywhere: the light and
  colours of the HDR video are gently brought down to standard. **Like the original file** picks HDR when the original is HDR. HDR needs H.265 or AV1:
  the codec changes by itself. At the end the file is read back and its line in EXPORTS says “HDR10 checked”. An HDR
  video has an **HDR10** or **HLG** badge in **MEDIA** (**10-bit**: standard video with finer gradients), and Pixane Video
  asks, when the first one is placed, whether the edit switches to HDR. **Titles, banners,
  photos and standard videos** can be placed with an HDR video: they are converted when exporting (their white is 203
  nits, the advised value), with their effects, fades and transparency. **Effects, settings, fades, transitions, blend modes**,
  frozen frames and the Export window's logo are worked out in HDR too; an effect never creates more light than the
  video's reference screen (1000 nits when unknown). With some effects (old film, duotone,
  comic…), bright highlights and very vivid colours may differ a little from the preview. A text or element removed by the AI and OpenFX
  plugins work too (a colour rebuilt by the AI stays within the colours of a standard screen). HDR10 and HLG mixed together:
  everything comes out in HDR10. The preview and thumbnails show the version in standard colours.
- The window takes the settings of the last export. If the exported picture is **smaller than the edit** (a 4K edit
  exported in 1080p), a message says so, with the **Use the edit's size** button. A **fixed bit rate too low** for the
  chosen size is pointed out too, with a button to set the advised bit rate. Nothing is blocked: export anyway if you
  mean it.
- **Forgotten tracks**: before exporting, the window also points out an edit where **no sound** plays, **muted audio
  tracks** and **hidden video tracks** that hold clips (they will not be in the file), and **videos without sound** (no
  sound clip while they are shown). To fix it: **Cancel**, then the track's sound or eye button. A hidden video track
  that is not empty is asked about again when you click the button that adds the export to the queue (**Export anyway** or
  **Go back**). Empty tracks and the
  camera tracks of a multicamera edit are not pointed out.
- **File name**: the name of the video file most present in the edit is suggested (otherwise the project's name).
- **Artist**, **Title** and **Year**: three boxes written into the exported file (VLC, File Explorer and music players
  show them). They are suggested from the first file placed: what it already holds, otherwise its name when it is written
  "Artist - Title (Year)". An empty box is not written. They are kept in the project. Not possible for a GIF, an image
  sequence, or sound only in AC3, E-AC3 or DTS.
- **A finished video**: **File > Artist, title and year of a video…** (also the **Artist, title, year…** button of File
  information) writes these three boxes into a **copy**, in a few seconds: picture and sound are taken as they are,
  without loss, and the original is not changed.
- **PREVIEW** (on the right): the picture of the edit as it will be exported (black bars if the proportions change,
  logo included); the slider goes through the whole video, the buttons play the video (without sound), go to the
  start or the end, or step one frame at a time (arrow keys; **Space**: play / pause).
- **Logo** (video settings): the list offers **No logo**, your **saved logos** (by name) and **New logo…**;
  **Place, adjust…** reopens the chosen logo. The logo window opens with the picture of the edit. Choose the picture (PNG with
  a transparent background advised), then:
  - **drag** the logo to place it (a click elsewhere brings it there), make it bigger or smaller with the
    **bottom-right corner** or the **wheel**;
  - or choose a ready-made **Position** (corners, edges, centre, 3 % from the edge) and set the **Place** to the pixel
    (X, Y in the exported picture);
  - **Size** (in % of the picture width, decimals allowed), **Opacity** (in %), **Fade** (the logo fades in at the
    start and fades out at the end, in seconds).
  - It is placed over the whole exported video, at the same place whatever the export size, and kept in your
    presets.
  - **Name**: type a name then **Save** (or **OK**): the logo, with its place, size, opacity and fade, is then found in
    the list. The same name replaces the old one; **Delete** removes it from the list (the picture is not deleted).
- On the right, **all the settings**, which can be changed (the preset then becomes **Custom**):
  - **File**: name, folder (remembered for next time) and **format**: MP4, MOV, MKV, WebM, GIF, PNG sequence, or sound
    only (WAV, MP3, FLAC, M4A, Opus, AC3, E-AC3, DTS);
  - **Video**: the **codec** (only those the format accepts are offered: H.264, H.265, AV1, VP9, ProRes, FFV1, UT
    Video, Animation…), the **encoding** (automatic, NVIDIA card, Intel Quick Sync or processor), the **picture size**
    (same as the edit, 4K, 1440p, 1080p, 720p, 480p, vertical 9:16, square 1:1 or a custom size) and the **quality**:
    **constant quality** slider (recommended), **average bitrate** in Mb/s (file size known in advance: moving
    parts take a little more, the others a little less) or **constant quality, maximum bitrate** (the slider, never
    above the given bitrate: simple parts stay light, often the smallest file); the **compression** (VP9, AV1, and
    H.264 / H.265 by the NVIDIA card): **Fast**, **Better** (2 passes: the video is read once first to find the hard
    parts, which get the bitrate first; nicer at the same size, or smaller at the same quality; 2 to 4 times longer)
    or **Maximum** (even slower, small gain); for ProRes, the **variant** (Proxy, LT, 422, 422 HQ, 4444);
    *For light files*: **AV1** in "Constant quality, maximum bitrate" gives, at the same quality, about half the size
    of H.264 and encodes fast (provided your players read AV1); **VP9** in "Better" saves about 28% of space compared
    with "Fast";
  - **Sound**: the codec (AAC, MP3, Opus, AC3, E-AC3, DTS, FLAC, 16 or 24-bit PCM, or no sound), the bitrate, the
    sample rate (48 kHz for video, 44.1 kHz for music) and the channels: stereo, mono or **5.1**.
- **AC3, E-AC3 and DTS**: home cinema sound, for an amplifier or a TV (most web browsers cannot play them). AC3 and
  E-AC3: MP4, MOV, MKV or sound only. DTS: MKV or sound only, in stereo.
- **5.1** (AAC, Opus, AC3, E-AC3, FLAC, PCM): the 5.1 sounds of the edit keep their six channels (with volume, fades
  and track mixing); stereo sound stays at the front. The preview and the level meter remain stereo. Exported in
  stereo, a 5.1 sound is mixed down (the centre voice is kept).
- **Original sound, copied without loss**: offered when the sound of the edit comes from a single file and has not
  been changed (no volume, fade or speed change, nothing removed in the middle, a single sound track) and the chosen
  format accepts that sound. The sound is not re-encoded; the picture can be changed (titles, effects…).
- The **summary** at the bottom gives the file produced, the codecs, the picture size and an **estimate of the file
  size**.
- **Save…** keeps the settings as a preset of your own (**MY PRESETS** section); **Delete** removes it. The last
  settings used come back the next time.
- **Add to export queue**: the export runs in the background, in the **EXPORTS** panel (preset, frame size and rate, progress, elapsed time, time left; a coloured line on the left: accent colour while
  encoding, green once finished, red on failure). You
  can keep editing meanwhile: the edit is exported as it was when you clicked.
- **Start** (top of the panel): the queue does not start by itself, an added export waits. **Start** runs the whole
  queue; the arrow on a line starts it with that export. They then run one after the other, including those added while
  encoding. Once the queue is finished, the next export waits again.
  When an export is added to a stopped queue (the first one, or after a finished list), a question offers to **Start**
  right away or **Later**; "Do not ask again" keeps the choice, which can be changed in **Edit > Preferences > Edit >
  Export added, queue stopped** (ask, start it right away, wait for "Start").
- **Pause** (button on the line): the encoding stops where it is and frees the computer; **Resume** continues from the
  same point. **Pause all / Resume all** (top of the panel) does the same for the whole queue. A waiting export that is
  paused is skipped until it is resumed. While encoding, Pixane Video first offers **Finish this file, then pause**: the
  current file is completed and the next ones wait (**Continue the queue** changes your mind before the end).
- **Change** (settings button on the line): reopens the export window with its settings (name, folder, preset, format,
  quality, size…). Waiting: it will start with the new settings; **in progress**: it starts again from zero; **finished** or
  failed: it is redone. It is always the edit as it was when the export was added.
- **Change the edit on the timeline…** (at the bottom of the **Change** window): the edit of this export comes back on the
  timeline, even if it was never saved. Your current edit is **set aside**, then given back as it was, with its undo
  history. A bar above the preview offers **Update the export** (the line takes the changed edit and the chosen settings) or
  **Discard the changes**. Closing Pixane Video or opening another project asks the same question first. For exports added
  from this version on.
- **Redo** (round arrow on a finished, failed or cancelled line): runs the same export again, with the same edit and the
  same settings. If the file exists, Pixane Video asks before replacing it. Possible as long as the line is in the list
  (it is emptied when Pixane Video closes).
- **Name already taken**: if an export in the queue (not finished yet) already writes the same file, Pixane Video says
  so before adding: **Rename automatically** (“name (2)”), **Keep this name** or **Change the name myself**.
- **Save the queue…**: unfinished exports go into a **.pixfile** file (their edits are copied next to it, in a
  “…-montages” folder); **Open a queue…** puts them back in the queue, even days later (**Start** runs them;
  those that were paused stay paused: **Resume all** starts them).
- **The list saves itself** each time an export is added, changed, removed or finished. The bottom of the panel says where:
  in the **.pixfile** you saved or opened (it only keeps what is left to do), otherwise in an automatic file. Unfinished
  automatic lists, even after **Quit and stop everything**, are offered by **Open a queue…** (the last 10). Opening a
  queue while another one is not finished adds it to the first one, without changing the opened file.
- **Stop** (square, top of the panel): stops the whole queue. **Finish this file, then stop** lets the current file be
  completed; **Stop right now** deletes the unfinished file, which will start again from zero. Nothing is removed:
  unfinished exports stay in the list and wait for **Start**.
- **Square** on a started line: stops that export only. Pixane Video offers **Finish this file, then stop** (the next
  ones wait for **Start**) or **Stop right now** (the unfinished file is deleted, the next one begins). If it is paused,
  it asks before the work already done is lost.
- In the panel: the **folder** button shows the finished file in Explorer; the **cross** removes a line from the list
  (with a question if the export is not done yet).
- **Shut down the computer when all exports are finished** (box under the list): tick it each time. When the last
  export is finished, a window counts down one minute (**Do not shut down** stops it), then Pixane Video closes and the
  computer shuts down. An unsaved sequence is kept by the automatic backup and offered at the next start.
- **Keep finished exports in the list after closing** (Edit > Preferences > Edit > Export, 30 days by default,
  adjustable): at the next start, even after the computer was shut down, finished lines are still there (with their
  date) for **Redo**, **Edit…** or **Change the edit on the timeline…**. Only the small sequence file of each line is
  kept; exported files are never deleted. Box unticked: the list starts empty at each start.
- A **Windows notification** tells you when an export is finished (click it: the file in Explorer). When the whole
  queue is finished, a single notification says so (with the number of files) and a **short tune** plays. Turn them
  off in **Edit > Preferences > Edit > Export**.
- **The export queue is kept**: after a power cut or a crash, Pixane Video offers at the next start to **resume** the
  unfinished exports (the one in progress starts again from the beginning; finished exports are not redone). **Quit and
  resume at next start** does the same; **Quit and stop everything** drops the queue.
- **Quitting during an export**: **Finish the current file, then quit** lets that file be completed, then Pixane Video
  closes by itself; the next ones are offered at the next start. A small window shows the progress: **Do not quit** goes
  back to the edit, **Quit now** does not wait for the end. If the export fails, Pixane Video stays open and the panel
  says why.
- With a **graphics card** (NVIDIA or Intel Quick Sync), H.264 and H.265 are encoded by the card (very fast). Without
  one, H.264 is encoded by the processor (OpenH264) and H.265 is replaced by H.264.
- The "x264 / x265" encoders are not included (GPL licence, not compatible with the Pixane Licence).

## Toolbar to your liking

**View → Customize the toolbar…** (or right-click the top bar): on the left, all the menu commands; on the right,
those of the bar, in order. **Add →** (or double-click) puts the chosen command in the bar, **← Remove** takes it
away, **Move up / Move down** changes its place, **Add a separator** separates groups, **Default** brings back the
original bar. The choice is kept, even when changing language. Each command has its own icon:
the bar only shows icons, the name appears when the mouse goes over it.

## Interface and icon size

- **View → Interface size**: from 75 % (very compact) to 200 %. Everything changes together (text, icons, buttons,
  panels), on top of the Windows scaling. Useful on a small screen (85 % or 75 %) or a very large one (125 %,
  150 %…). The change applies at the **next start**: Pixane Video offers to restart right away (offering
  to save the project first).
- **View → Tool icon size**: small, normal, large or very large; right away.

## Theme

**View > Theme**: like Windows, light or dark; the sun / moon button switches between the two. The accent colour is
the Windows one.


## Language

**View > Language** (or **Preferences > Display**): like Windows, or one of the languages offered. French and English
are complete; other languages, translated by users, are added to the list on their own, with their translated share
("Nederlands — 87 %"): a text they do not have yet is shown in English. At the first start, Pixane Video uses the
language of Windows if it has it, English otherwise. The new language is used the next time Pixane Video starts. The
guide and the licence stay in French or English (English for the other languages).

### Translating Pixane Video into your language

No programming needed: **Preferences > Display > Translate Pixane Video into another language** (click this title
to unfold it)

1. Choose your language, then **Create the translation file…**: an Excel workbook (.xlsx) with three columns, Français,
   English and Translation (on a yellow background), which also opens in LibreOffice or Google Sheets. If the language
   has already been started, what is done is already in it: you complete it instead of starting from scratch.
2. Fill in the **Translation** column. Keep the markers **%1**, **%2**… as they are (they are replaced by a name, a
   number…) and the **&** that underlines a menu letter; leave the first row as it is (it keeps the language code, for
   example "(nl — Nederlands)").
3. **Load a translation to try it…**: Pixane Video reads the workbook again, leaves out damaged texts (a lost marker,
   for example: it tells you), and offers to restart. Your language is then shown with "(trial translation)", **on this
   PC only**. **Remove the trial translations** goes back to the languages supplied.
4. Send the workbook as an attachment to an **Issue** on the GitHub page of Pixane Video. It will be added in a future
   version, and you will automatically be listed among the **helpers** ("About" window and GitHub page), under the
   name or nickname you choose (never your e-mail address). A half-filled file is useful too.

Only the author adds translations to the software: the licence does not allow a modified version to be distributed
under another name.

## Help and updates

**Help** menu (as in Pixane Photo):

- **Pixane Video guide**: this guide, in its own window. Chapters are on the left; the **Search the guide** box
  (Ctrl+F) keeps the chapters that contain the word (ignoring accents) and highlights it.
- **Tutorials**: illustrated step-by-step pages, to follow in order or one by one (with the same search).
- **Shortcuts** (**F1**): the guide, opened on the list of shortcuts.
- **Check for updates…**: asks GitHub whether a newer version exists and shows what changes (new features, fixes),
  with **Download and install**: the new version is downloaded and checked (it must carry the **author's signature** of the Pixane Suite and
  the file must be intact; otherwise nothing is installed), Pixane Video asks to save your edit,
  closes, installs it without questions while keeping your settings, then reopens. For a copy that was not installed by
  the installer: **Download** opens the page of the version. Nothing else is sent.
- **Check for updates at startup**: the same check, a few seconds after startup; nothing is shown if Pixane Video
  is up to date (unchecked at first).
- **Activity log…**: what Pixane Video does, day by day (with export and AI), in `%LOCALAPPDATA%\Pixane\logs`. It is
  **always on** and records the essentials: startup and closing (version, Windows, language, processor, memory,
  graphics card), opened projects, imports, exports (duration, success or failure), updates, each error message shown
  and the errors of the video engine. If the software **crashes**, or if its window **stops responding** for 10
  seconds, it writes there what each of its threads was doing. Kept **60 days and 50 MB** at most: the oldest days go
  away on their own. **Nothing personal**, even in the file: paths, addresses (web, e-mail, IP), names between quotes,
  file names, your account name and the PC name are replaced by `<chemin>`, `<adresse>`, `<nom>`; a project is shown
  by an anonymous mark ("projet #3fa2"). **Nothing is sent** on its own.
  The window shows the lines, the most recent at the top, **errors in red** and detail in grey; boxes for each part of
  the software (program, projects, export, AI, AI assistant, updates, playback and media), **Technical detail** and
  **Errors only**; a period (today, 7, 30 or 60 days) and a search (Ctrl+F). The list follows new lines live; a chosen
  line is shown in full at the bottom. Buttons: **Report a bug…**, **Copy the lines shown**, **Open the folder**,
  **Close**.
  - **Troubleshooting mode** (box at the bottom): also records technical detail, until Pixane Video is closed: each
    command run with its key, menu or button, and the answer given to questions; each imported or exported file with
    its type, size and duration (never its name); window freezes longer than 1.5 seconds; the memory used every 5
    minutes; the messages of the video engine; when it is turned on, the environment and the saved settings. Export and
    AI started meanwhile follow it too. Over one day, detail stops at 25 MB, so the disk never fills up. Turn it on
    when a problem keeps coming back, then do again what causes it.
  - **Report a bug…**: prepares a report, in French or English depending on the language of the software: to fill in
    (summary, steps to reproduce, actual result, expected result, frequency) and already filled (environment table,
    saved settings, and the log: the lines shown, otherwise the last 30 minutes, in folding blocks). The report is
    copied to the clipboard, then GitHub's "New issue" page opens with the title and the report already in it. If it
    is too long for the page address, only the last lines of the log are in it: then paste the full report with
    Ctrl+V. Read it again and click "Create" yourself (you need a free GitHub account; an issue is visible to
    everyone): nothing is sent without you.

**Where can I see what happened?** Help > Activity log: tick **Errors only** to find a problem quickly. **I found a
bug**: turn on troubleshooting mode, do again what causes the problem, then click **Report a bug…** (or prepare a
report for the author, below, to send it another way).

- **Prepare a report for the author…**: a .zip file on the **Desktop**, with what you write (what happened, your
  opinion), the PC description (Windows, processor, memory, graphics cards and drivers, screens, installed Pixane
  programs) and the logs of the last 7 days: programs of the Suite, installers, AI engine. No video or project; your Windows
  account name and the PC name are replaced. **Nothing is sent**: open it to read it, then send it yourself (e-mail,
  messaging, or attached to an Issue on GitHub).
- **About Pixane Video**: version, author and licence, with the buttons **Licence** (full text of the Pixane
  Licence), **Third-party components** (programs and models by other authors, their role and licence) and
  **Guide**.

## Shortcuts

| Action | Key |
|---|---|
| New project / open / save | Ctrl+N / Ctrl+O / Ctrl+S |
| Save as | Ctrl+Shift+S |
| Close project | Ctrl+Shift+W |
| Import media | Ctrl+I |
| Export | Ctrl+M |
| Preferences | Ctrl+, |
| Quit | Ctrl+Q |
| Undo / redo | Ctrl+Z / Ctrl+Y (or Ctrl+Shift+Z) |
| Copy / paste the clip | Ctrl+C / Ctrl+V |
| Duplicate the clip | Alt + drag |
| Paste effects | Ctrl+Alt+V |
| Delete the clip / delete and close the gap | Del / Shift+Del |
| Add a clip to the selection (or remove it) | Ctrl + click or Shift + click |
| Type a time | click the time under the preview, then Enter |
| Split at the playhead | Ctrl+K or S |
| Add a title | Ctrl+T |
| Add a transition | Ctrl+D |
| Unlink picture and sound | Ctrl+L |
| Link selected clips | Ctrl+Shift+L |
| Merge selected clips | Ctrl+G |
| Unmerge | Ctrl+Shift+G |
| Previous / next keyframe | Alt+← / Alt+→ |
| Freeze frame | Shift+F |
| Snapping | N |
| Play / pause | Space |
| Play backwards / stop / play forwards (faster at each press) | J / K / L |
| Previous / next frame (held down: faster and faster) | ← / → |
| One second back / forward | Shift+← / Shift+→ |
| Start / end of the edit | Home / End, or ↑ / ↓ |
| Zoom in / out on the timeline (around the mouse; mouse elsewhere: the playhead) | Ctrl++ / Ctrl+-, Alt + wheel |
| Scroll the timeline (left / right) | Wheel |
| Go up / down in the tracks | Shift + wheel |
| Show the whole edit | Ctrl+0 |
| Add a marker | M |
| Next / previous marker | Shift+M / Ctrl+Shift+M |
| Enlarged preview; Esc to go back | F11, double-click on the preview |
| Zoom in the preview; move the enlarged image | Mouse wheel; drag |
| Guide, on the shortcuts | F1 |
| Search what is said (edit) | Ctrl+F |
| Search the guide (guide window) | Ctrl+F |
| Remove a text / an object: zoom | Wheel |
| Remove a text / an object: move the view | Middle button, or Space + drag |
| Remove a text / an object: brush size | Ctrl + wheel |
<!-- /guide -->

## Frequently asked questions

### Are my videos sent over the Internet?
No. The AI runs on your PC. The Internet is only used to download the AI models once, and to look for updates if you want.

### Why is this a "not finished" version?
Pixane Video is under development (0.x versions). It can already edit and export, but features will still arrive or change. The first finished version will be 1.0.0.

### I have an AMD or Intel card. Does it work?
Yes. Editing and exporting work with all cards; the AI uses DirectML or Vulkan (NVIDIA, AMD, Intel), otherwise the processor (slower).

### Why no x264 or x265?
They are under the GPL licence, which is not compatible with Pixane Video's licence. H.264 and H.265 are computed by the graphics card (NVIDIA, Intel Quick Sync) or by OpenH264.

### How do I change the language?
**View > Language** menu. Pixane Video applies it at the next start.

### How do I translate Pixane Video into my language?
**Preferences > Display > Translate … into another language** (a part that unfolds): create the translation workbook, fill in the
"Translation" column (Excel, LibreOffice or Google Sheets), load it to try it, then send it as an attachment to an
[Issue](../../issues/new). It will be added in a future version and you will be listed among the helpers. Details in the
guide, part [Translating Pixane Video into your language](#translating-pixane-video-into-your-language).

### Can I use it at work?
Yes, for free, also in companies. It is only forbidden to sell it, rent it or include it in a paid offer.

### How do I uninstall it?
Windows Settings > Apps > Pixane Video.

## Helpers

Thanks to the people who help Pixane Video. Everyone whose translation is added is listed here automatically.

<!-- aidants -->
*Nobody yet: would you like to translate Pixane Video into your language? See
[How do I translate Pixane Video into my language?](#how-do-i-translate-pixane-video-into-my-language)*
<!-- /aidants -->

## Development

You need Visual Studio Build Tools 2022 (C++), CMake, Qt 6.10 (msvc2022_64), vcpkg for FFmpeg (LGPL build) and the other libraries, and MLT 7.42 built without the GPL modules. Details: [`dependances/LISEZMOI.md`](dependances/LISEZMOI.md).

- `compiler.cmd`: builds `build\Pixane Video.exe` (with the DLLs copied next to it).
- `construire-installateur.cmd`: builds the installer (needs [Inno Setup 7](https://jrsoftware.org/isdl.php)).
- `build\essai_montage.exe <video>`: automatic tests (with `PIXANE_REGLAGES=<name>`, they don't touch your settings).
- `python outils\readme.py`: copies the guide into the READMEs.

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
