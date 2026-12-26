# 53. Working with other programs

**Goal:** continue an edit in another program, and know which files Pixane Video accepts.

**You need:** an edit. **Time:** about 5 minutes.

## Step 1: send the edit

- **File > Export to another application (XML)…** (**1**), then choose where to save the file.

![The File menu](images/53-1.webp)

- If there are titles, effects or slow motion, a question appears:
  - **Render** turns them into videos, in a folder next to the XML file: the picture stays right, but the text can no longer
    be changed;
  - **Without these items** leaves them out.
- In the other program, import the **.xml** file: Premiere Pro (**File > Import**) or DaVinci Resolve
  (**File > Import > Timeline**).

You can still change: the cuts, the tracks, the fades, the size and place of the picture, the volume and the markers.

> The XML file **refers to** your videos, it does not contain them: leave them where they are.

## Step 2: receive an edit

- In the other program, export as **Final Cut Pro XML** or **EDL**.
- In Pixane Video: **File > Import an edit (Premiere: XML, EDL)…** (**2**). Tutorial 28 gives the details.

## Step 3: other files

| File | In Pixane Video |
|---|---|
| Video, sound or picture, with or without transparency | yes |
| Photoshop picture (.psd) | yes, as a single picture |
| Lottie animation (.json), LUT (.cube), subtitles (.srt) | yes |
| OpenFX effects, VST3 and CLAP audio plugins | most of them |
| .prproj and .aep projects, .mogrt templates, .aex plugins | no |

When a file does not work, a message says why and what to do instead.

![The message for an After Effects project](images/53-2.webp)

The full list is in **Help > Pixane Video guide**, "Files from other programs".

## If it does not work

- **The other program cannot find the videos**: they were moved or renamed.
- **An .mkv or .webm video is refused** elsewhere: convert it to MP4 or MOV first.
- **Before buying an effect or a template**: look for **OpenFX**, **LUT .cube**, **Lottie** or **video** in its
  compatibility.

---

*Videos: Los Muertos Crew, Efrem Efre and Serg Alesenko, on [Pexels](https://www.pexels.com). Adobe, After Effects,
Photoshop and Premiere Pro are trademarks of Adobe; DaVinci Resolve is a trademark of Blackmagic Design.*
