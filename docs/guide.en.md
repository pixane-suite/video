# Pixane Video guide

*Version 0.4.0 — first skeleton, under development.*

## The window

- **MEDIA** (left): imported files, with a thumbnail.
- **Monitor** (centre): the edit's picture, the time (hours:minutes:seconds:frame) and the playback buttons.
- **PROPERTIES** (right): information about the chosen media (duration, picture size, frame rate, codecs).
- **TIMELINE** (bottom): track **V1** (video, with the file's sound) and track **A1** (sound, for music later).

Each panel can be hidden or shown again from the **View** menu.

## Importing media

- **File > Import media…** (Ctrl+I), the **Import…** button, or drag files from Explorer onto the MEDIA panel.
- Video: MP4, MKV, MOV, AVI, WebM, MTS, MPEG, WMV…; sound: MP3, WAV, FLAC, M4A/AAC, Ogg, Opus, WMA, AIFF, AC3…;
  pictures: JPG, PNG, BMP, TIFF, WebP.
- You can also open a file with Pixane Video (right-click > Open with): it goes into MEDIA.

## Putting media on the timeline

- **Double-click** the thumbnail, the **On the timeline** button, or right-click > **Put on the timeline**.
- The media goes to the end of track V1. A still picture lasts 5 seconds.
- The **first video clip** sets the edit's picture size and frame rate (shown at the bottom right).

## Playing and moving around

| Action | Key |
|---|---|
| Play / pause | Space |
| Previous / next frame | ← / → |
| Start / end of the edit | Home / End |
| Zoom the timeline in / out | Ctrl + wheel, Ctrl++ / Ctrl+- |
| Show the whole edit | Ctrl+0 |

Clicking or dragging on the timeline moves the playhead.

## Editing: split, move, trim

- **Choose a clip**: click it (it gets darker, with a thick border).
- **Split** at the playhead: **Ctrl+K** or **S**, or the scissors button. The clip under the playhead is split into
  two independent pieces.
- **Move**: drag the clip. At its new place it **overwrites** what was there (the clip it covers is shortened or
  split). Its original place is shown dotted while dragging.
- **Trim**: move the mouse near an edge of the clip (the cursor becomes ↔), then drag. You cannot go past the start
  or the end of the file, nor onto the neighbouring clip.
- **Snapping** (magnet button, **N** key): while dragging, edges snap to the start of the edit, the playhead and the
  edges of other clips (a dotted line shows the mark reached).
- **Delete** the chosen clip: **Del** (leaves a gap); **Shift+Del**: delete and close the gap (the following clips
  move back).
- **Undo / Redo**: **Ctrl+Z** / **Ctrl+Y** (or Ctrl+Shift+Z). The Edit menu says what will be undone.

## Export

- **File → Export…** (**Ctrl+M**) or the **Export…** button in the toolbar.
- Choose a **preset**:
  - **YouTube**: MP4, high quality H.264, AAC sound 320 kb/s (also for Vimeo, Facebook);
  - **Instagram / TikTok (vertical)**: upright MP4 1080 × 1920 (Reels, TikTok, Shorts); a landscape edit gets black
    bars;
  - **Family (small file)**: H.265 MP4, file about half the size;
  - **Archive (very high quality)**: MKV, very high quality H.265, lossless FLAC sound (large file);
  - **Open web (WebM)**: VP9 and Opus, open format for websites;
  - **AV1 (MKV)**: very good compression, slower to encode.
- Choose the **picture size** (same as the edit, 4K, 1440p, 1080p or 720p), the file **name** and **folder** (the
  folder is remembered for next time).
- **Add to export queue**: the export runs in the background, in the **EXPORTS** panel (progress, time left). You
  can keep editing meanwhile: the edit is exported as it was when you clicked. Several exports run one after the
  other.
- In the panel: the **folder** button shows the finished file in Explorer; the **cross** cancels an export (the
  unfinished file is deleted) or removes a finished line.
- With an **NVIDIA graphics card**, H.264 and H.265 are encoded by the card (very fast). Without one, H.264 is
  encoded by the processor (OpenH264) and H.265 is replaced by H.264.
- The "x264 / x265" encoders are not included (GPL licence, not compatible with the Pixane Licence).

## Interface and icon size

- **View → Interface size**: from 75 % (very compact) to 200 %. Everything changes together (text, icons, buttons,
  panels), on top of the Windows scaling. Useful on a small screen (85 % or 75 %) or a very large one (125 %,
  150 %…). The change applies at the **next start**: Pixane Video offers to restart right away (the current edit
  cannot be saved yet: it would be lost).
- **View → Tool icon size**: small, normal, large or very large; right away.

## Theme

**View > Theme**: like Windows, light or dark; the sun / moon button switches between the two. The accent colour is
the Windows one.


## Language

**View > Language**: like Windows (French if Windows is in French, English otherwise), Français or English. The new
language is used the next time Pixane Video starts.
