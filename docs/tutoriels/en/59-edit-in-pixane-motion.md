# 59. Editing a clip in Pixane Motion

**Goal:** add an animated title or effects from Pixane Motion to a clip, without exporting it or putting it back by hand.

**You need:** a video clip on the timeline, and Pixane Motion installed.
**Time:** about 5 minutes.

## Step 1: send the clip

- Save the project: the Pixane Motion file will be stored next to it.
- Right-click the clip > **Edit in Pixane Motion**.
- Pixane Motion opens with the right part of the video. There is nothing to set.

![Edit in Pixane Motion, in the clip's menu](images/59-1.webp)

## Step 2: work in Pixane Motion

- The two yellow markers, **Clip start** and **Clip end**, show what the edit uses. There is one more second on each side, for
  transitions.
- Add whatever you want: here, the text “At sea”.
- Save: **Ctrl+S**.

![The clip in Pixane Motion, with a title](images/59-2.webp)

## Step 3: come back to the edit

- Go back to the Pixane Video window: it asks whether the clip should be updated.
- Choose **Update**, and wait for the render to finish.

![The question when you come back](images/59-3.webp)

- The result takes the place of the clip, at the same position. The clip's sound and effects have not moved.

## Step 4: change your mind

Select the clip, then look at the top of **PROPERTIES**:

- **Edit in Pixane Motion** (**1**): open the same project again.
- **Update from Pixane Motion** (**2**): render again.
- **Back to the original clip** (**3**): put the starting video back; it was never changed.

![The three buttons of the clip](images/59-4.webp)

## If it does not work

- **HDR video, changed speed, frozen image, cutout**: refused for now, a message says so. For the speed: set it back to 100%, edit the
  clip, then change it when it comes back.
- **A sound added in Pixane Motion does not come back**: put it on an audio track of the edit.
- **The clip is not updated after making it longer**: it goes past the animation; make the composition longer in Pixane Motion too.

---

*Video: Efrem Efre, on [Pexels](https://www.pexels.com).*
