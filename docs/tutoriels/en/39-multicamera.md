# 39. Multi-camera: several cameras synced by sound

**Goal:** edit a moment filmed at the same time by several cameras or phones (concert, wedding, interview), choosing
the camera shown during playback.

**You need:** the cameras' videos in MEDIA, each with its own sound. **Time:** about 10 minutes.

## Step 1: choose the takes

- Put the playhead where the passage should start.
- **Sequence > Multi-camera (sync by sound)…**
- Tick the takes (**1**); drag them in the list to choose their number (camera 1, 2, 3…).
- **Sound kept** (**2**): the sound of the best camera. Then **Sync and place** (**3**).

![The ticked takes](images/39-1.webp)

## Step 2: the result on the timeline

- Pixane Video listens to the sound of each take and **syncs them** to within 1/100 of a second. Each camera is placed
  on its own hidden track (**2**, **3**); its sound on its own track, muted except the sound kept.
- Above, the **result track** (**1**) shows one camera at a time.

![The result track and the cameras](images/39-2.webp)

## Step 3: choose the camera during playback

- Start playback and press keys **1 to 9**: the result switches to that camera from the playhead on, until the next
  change.
- The **cameras panel** (opens by itself, or **Sequence > Cameras panel**) shows each camera at the same moment; the one
  shown is framed in red; a click chooses it.

![The cameras panel](images/39-3.webp)

You can go back and change a passage: only that passage changes. Each change can be undone (Ctrl + Z). The pieces of
the result are ordinary clips: trimming, transitions, effects…

## If it doesn't work

- **"Uncertain sync"**: a take has no sound, or a lot of noise. Check it and move it by hand on its track.
- **Keys 1 to 9 do nothing**: there must be a multi-camera in the edit, and the Pixane Video window must be active.

---

*Videos: Los Muertos Crew, Efrem Efre and Serg Alesenko, on [Pexels](https://www.pexels.com); music: "lo-fi music" by
BLESKSOUND, on [Pixabay](https://pixabay.com). The three takes were made for this tutorial with the same music shifted
in time.*
