# 33. Green screen and mask

**Goal:** remove a green screen (a person or logo filmed in front of a plain background) to place it over another
video, and keep only part of an image with a mask.

**You need:** a clip filmed on a green (or other plain colour) background on V2, above the new background on V1.
**Time:** about 10 minutes.

## Step 1: remove the green screen

- Select the green-screen clip (**1**), on the track **above** the new background.
- **PROPERTIES**, **Cutout and mask** card: tick **Remove the green screen (or another colour)** (**2**). The background
  colour is found by itself; **Find** (**3**) looks for it again under the playhead, and a click on the colour lets you
  choose it.
- **Tolerance**: raise it if bits of the background remain, lower it if the person becomes transparent.
- **Edge softness**: a soft transition around the person (hair). **Remove colour spill**: removes the green tint
  reflected onto edges and skin.

![The green screen removed](images/33-1.webp)

## Step 2: a mask

- Select the top clip (**1**), then **Mask** (**2**): **Rectangle** or **Ellipse**. Only the inside of the shape is
  kept; the track below shows around it.
- **Centre** and **Size** in % of the image; **Soft edge** to blend the border.
- **Invert (keep the outside)** (**3**): hides the inside instead (for example to hide something).

![An ellipse mask](images/33-2.webp)

Ideas: a circle around a face; the same person twice in the picture (two clips filmed in the same place, one
half-masked on the top track). The settings have a diamond ◇: with keyframes, the mask can follow a movement
(tutorial 30).

## If it doesn't work

- **Black shows around**: there is nothing on the track below at that point.
- **Patches of background remain**: raise the **Tolerance**, or click **Find** on a frame where the background is
  clearly visible. A badly lit background (shadows, creases) is harder to remove.
- **Remove everything**: **Remove the green screen and the mask**.

---

*Videos: Los Muertos Crew, Corentin Jacquemaire and Efrem Efre, on [Pexels](https://www.pexels.com); the logo clip on
a green background was made for this tutorial.*
