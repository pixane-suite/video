# 45. Editing with an AI assistant

**Goal:** ask for changes in plain sentences ("put a crossfade between the two videos") and stay in control of the result.

**You need:** an AI assistant installed on the computer: Claude Code, Claude Desktop, Codex, Gemini CLI, LM Studio, or
another MCP-compatible assistant. Most of them need an account. **Time:** about 10 minutes.

## Step 1: connect the assistant

- **Edit > Preferences…**, **Artificial intelligence** section, at the very bottom.
- Click the button of your assistant: Claude (**1**), or Codex, Gemini CLI, LM Studio (**2**).
- Click **OK**, then close the assistant and start it again. This is done only once.

![The Connect buttons in the Preferences](images/45-1.webp)

For another assistant (Cursor, VS Code with Copilot…): **Copy the setup text** (**3**) and follow it.

> With Claude Code there is an easier way: **AI > Open Claude Code (control Pixane Video)**, already connected.

## Step 2: ask

- Leave Pixane Video open, with your edit.
- Write what you want in the assistant, for example: "Put a crossfade between the two videos, add the title Holidays 2026 in
  yellow for 3 seconds, and end with a fade to black."

The **AI assistant** badge, at the bottom of the window, is green when the assistant is connected.

## Step 3: keep or refuse

![The changes made by the assistant](images/45-2.webp)

- Each change is added to the **Assistant's changes** panel (**1**).
- **Keep** accepts them all.
- **Refuse all** puts the edit back as it was before the first change.
- **Ctrl + Z** undoes only the last one.

## What it can do

Read the edit, import and place media, cut, trim, move, delete, add titles, transitions, fades and markers, set volume, speed
and colours, and prepare an export. For automatic subtitles and **Remove a text**, it opens the window: you start the
calculation.

## If it doesn't work

- **The assistant doesn't see Pixane Video**: check that Pixane Video is open and that **Let an AI assistant control Pixane
  Video** is ticked, then restart the assistant.
- **LM Studio does nothing**: turn on `pixane-video` in the tools of the conversation, with a model that can use tools.
- **The assistant gets it wrong**: **Refuse all**, then ask again with more detail (the moment, the length, the colour).

Pixane Video sends nothing over the Internet; what you write to the assistant follows that assistant's own rules.

---

*Videos: Los Muertos Crew and Efrem Efre, on [Pexels](https://www.pexels.com).*
