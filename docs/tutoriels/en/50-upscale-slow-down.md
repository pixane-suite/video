# 50. Upscale or slow down a video (AI)

**Goal:** make an old or small video sharper, and get slow motion without jerks.

**You need:** a video clip on the timeline, at its normal speed (100%). **Time:** about 5 minutes, plus the calculation.

## Step 1: upscale

- First shorten the clip to the useful part: only that part is calculated.
- Select the clip (**1**), then **AI > Upscale or slow down (AI) > Upscale ×4 (AI)…** (**2**). **×2** is enough for a video that
  is already decent.
- The first time, accept the download of the model (5 MB).

![The AI menu](images/50-1.webp)

- A window shows the progress. You can **Stop** at any time.

![The calculation in progress](images/50-3.webp)

## Step 2: compare

Before, a small 320 × 180 video:

![Before](images/50-2.webp)

After, upscaled four times:

![After](images/50-4.webp)

- The result (**1**) is placed on the track above. The original (**2**) stays below, **disabled**.

![The result above the original](images/50-5.webp)

## Step 3: smooth slow motion

- Select a clip, then **AI > Upscale or slow down (AI) > Smooth slow motion ×2 (AI)…** (or **×4**, **×8**).
- The AI invents the missing pictures: the movement stays smooth. The new clip (**1**) lasts twice as long and has no sound.

![The slow motion on the track above](images/50-6.webp)

The slow motion is longer than the original: move the following clips if needed.

## If it does not work

- **You are asked to put the clip back to its normal speed**: set the speed to 100% in **PROPERTIES**.
- **Invented details look wrong** (faces, texts): try **×2**. The AI guesses what it cannot see.
- **The slow motion is distorted**: this often happens with very fast movement; choose a gentler slow motion.
- **It is very slow**: without a suitable graphics card, the processor does the work. Shorten the clip.
- **Going back to the original**: **Ctrl+Z**, or delete the new clip, then right-click the original > **Enable the clip**.

---

*Videos: Corentin Jacquemaire, Serg Alesenko and Efrem Efre, on [Pexels](https://www.pexels.com); the "old video" was made
smaller for this tutorial.*
