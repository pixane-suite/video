# 26. Remove a moving object

**Goal:** erase from a video an object or a passer-by that moves, here a sailboat.

**You need:** a video you are allowed to change. **Time:** about 15 minutes, plus the computing.

## Step 1: open the window

- Put the playhead on a frame where the object is **easy to see**.
- **Right-click** the clip (**1**) > **Remove an object (AI)…**
- The first time, accept the download of the models.

![The clip with the sailboat](images/26-1.webp)

## Step 2: show the object

- Choose the **Rectangle** tool and draw a frame around the object. Showing it on **a single frame** is enough.
- Tick **Track the moving object (AI)** (**1**). The first time, you are offered the download of the tracking model
  (165 MB).
- A **shadow** or a **reflection** is not included by itself: draw a second frame around it on the same frame.
- Click **See the tracking** (**2**).

![The frame around the sailboat](images/26-2.webp)

## Step 3: check the tracking

- **In red**: what will be removed. Move the **Frame** slider to check from start to end.
- If something is missing, add a frame on the **same picture** as before.
- Click **Remove the object** (**1**).

![The tracked sailboat, in red](images/26-3.webp)

## Step 4: the result

- The work is done in the background: progress is shown at the bottom right.
- When it is done, the object is gone (**1**).

![The sea without the sailboat](images/26-4.webp)

A **faint trace** may remain, as here in the sky. Your file is **not changed**: **right-click** >
**Put back the original picture** to go back.

## If it does not work

- **The tracking loses the object** (very blurred or very small): do not tick tracking, and work in **short parts**
  (half a second to two seconds): paint the whole area it goes through, **End here**, then **Remove and go to the next
  part**.
- **Its shadow is left**: add a frame around the shadow.
- **The rebuilt background shows**: a very large object, or one in front of a moving background (crowd, water,
  leaves), is easier to spot.

---

*Video: Efrem Efre, on [Pexels](https://www.pexels.com).*
