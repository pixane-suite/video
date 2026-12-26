# 28. Export, and bring in a Premiere edit

**Goal:** make the final video, and know how to bring in an edit started in Adobe Premiere Pro.

**You need:** an edit. **Time:** about 10 minutes.

## Step 1: set up the export

- **File > Export…** (**Ctrl+M**) or the **Export…** button.
- Choose a **preset** (**1**): it fills in all the settings. For example **YouTube**, **Instagram / TikTok**
  (vertical), **Family** (small file) or **Sound only**.
- Type a **File name** (**2**) and choose the **Folder** (**3**).
- **Artist**, **Title** and **Year** are written into the video: VLC and File Explorer show them. Empty: not written.
  (For a finished video: **File > Artist, title and year of a video…**)
- At the bottom, the **summary** gives the file produced and an estimate of its size.
- An **orange line** points out a possible oversight: no sound, muted or hidden track, video without sound. Nothing is blocked.
- Click **Add to export queue** (**4**), then **Start** in the **EXPORTS** panel.

![The export window](images/28-1.webp)

All the settings on the right can be changed. **Save…** keeps them as a preset of your own. In the **SOUND**
part, **Final loudness** (-14 LUFS recommended) gives all your videos the same loudness, without clipping (tutorial 21).

## Step 2: follow the export

- The **EXPORTS** panel (**1**) shows the progress and the time left. You can carry on editing.
- You can add several exports: they run one after the other (tutorial 48). For a light file: tutorial 49.
- The **folder** button shows the finished file; the **square** stops the export, the
  **cross** removes the line.
- Something forgotten in the edit? The line's **settings** button, then **Change the edit on the timeline…**: fix it,
  then **Update the export**. Your current edit then comes back as it was.

![The finished export](images/28-2.webp)

## Step 3: bring in a Premiere edit

- In Premiere: **File > Export > Final Cut Pro XML** (the most complete) or **File > Export > EDL**.
- In Pixane Video: **File > Import an edit (Premiere: XML, EDL)…** (**1**) and choose that file.

![The File menu](images/28-3.webp)

- The clips are placed at the same spots, on the same tracks, with their cross dissolves. **Ctrl+Z** removes the whole
  import at once.
- **Not brought in**: effects, titles, speed changes, nor the .prproj project file.

## If it does not work

- **Files are not found during the import**: put them next to the XML or EDL file, or import them into **MEDIA**
  first.
- **Black bars in the video**: the preset does not have the same shape as the edit (for example a wide edit exported
  as vertical).
- **The file is too big**: choose **Family (small file)**, or lower the **Quality**.

---

*Video: Los Muertos Crew, on [Pexels](https://www.pexels.com). Adobe and Premiere Pro are trademarks of Adobe.*
