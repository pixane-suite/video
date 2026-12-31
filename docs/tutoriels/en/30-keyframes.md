# 30. Keyframes: a setting that changes during the clip

**Goal:** make a setting move during the clip, for example a zoom that slowly moves in on the boat.

**You need:** a video or photo on the timeline. **Time:** about 10 minutes.

## Step 1: set the first keyframe

- Select the clip on the timeline and put the playhead where the effect should start.
- In **PROPERTIES**, open the **Position and size** card: each setting has a small diamond ◇ on its right. Click the one for **Zoom**: it becomes
  filled ◆. This is a **keyframe**: the value is kept at that point.

## Step 2: set the second keyframe

- Move the playhead forward, then change the value: here the zoom goes to **170 %** (**2**). A new keyframe is set by
  itself; the diamond is yellow (**1**) when the setting is animated.
- Keyframes show as small yellow diamonds at the bottom of the clip (**3**).

![Two keyframes on the zoom](images/30-1.webp)

In between, the zoom glides smoothly from one value to the other: press play to see it.

## Step 3: go from one keyframe to another and choose the transition

- **◀◆** (**1**) and **◆▶** (**2**), at the top of EFFECTS (or **Alt+←** / **Alt+→**): go to the previous / next
  keyframe.
- **Transition**: how the value moves to the next keyframe: **Steady**, **Smooth**, **Speeding up**,
  **Slowing down**, **Jump** (changes all at once).

![Going from one keyframe to another](images/30-2.webp)

This works for colours, cropping, position, rotation, opacity… and also for the sliders of **added effects** (glow,
VHS, swirl…).

## If it doesn't work

- **Nothing moves**: you need at least two keyframes at different times.
- **Remove a keyframe**: put the playhead on it (◀◆ / ◆▶) and click the filled diamond.
- **Ken Burns no longer works**: zoom and position keyframes replace it.

---

*Video: Los Muertos Crew, on [Pexels](https://www.pexels.com).*
