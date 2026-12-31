# 31. Colour grading

**Goal:** give a video a mood: bluish shadows, warm highlights, more contrast, or a ready-made "look" (LUT).

**You need:** a video or photo on the timeline. **Time:** about 10 minutes.

## Step 1: tint the shadows and highlights

- Select the clip, then, in **PROPERTIES**, open the **Colour grading** card.
- Three wheels: **Shadows**, **Midtones**, **Highlights**. Dragging the small circle towards a colour tints that part
  of the image: here the shadows towards blue (**1**) and the highlights towards orange (**2**).
- The slider under each wheel makes that part darker or lighter. **Double-click** a wheel: back to the centre.

## Step 2: the curve

- **Curve** (**3**): **Luminance**, **Red**, **Green** or **Blue**. A click adds a point; drag it. An "S" curve (low end
  a bit lower, high end a bit higher) gives more contrast.
- Right-click or double-click a point: it is removed. **Reset to straight** cancels the chosen channel.

![Wheels and curve](images/31-1.webp)

## Step 3: a LUT (optional)

- **LUT (.cube)…** (**4**): a ready-made colour table, for example a film "look" or the conversion of a video shot in a
  flat (log) profile. **LUT strength**: from 0 to 100 %.
- LUTs from installed **Pixane packs** are offered directly.

## Going further

- **Automatic white balance** (in EFFECTS): makes greys grey again when the image is too yellow or too blue.
- **View > Histogram and vectorscope**: measures the preview image (blacks on the left, whites on the right; more vivid
  colours further from the centre; dotted line = skin tones).

## If it doesn't work

- **Reset everything**: **Remove the colour grading** (wheels, curves and LUT).
- **"This file is not a readable .cube 3D LUT"**: only 3D LUTs in .cube format are read.
- **The preview stutters**: grading is computed for every frame; lower the preview quality ("Full" → "1/2").

---

*Video: Corentin Jacquemaire, on [Pexels](https://www.pexels.com).*
