---
name: script-to-video
description: Turn a script or story idea into a finished, upload-ready vertical video (Shorts, Reels, TikTok) in this project, through seven checked steps with approvals - script, voice, stills, draft, render, finish, check. Use this whenever the user gives a script, narration, story or topic and wants a video, says "make a video", "new episode", "next video", "render it", "continue the film", asks what step a film is on, or wants to change the voice, captions, timing, sound or a shot in an existing film under episodes/. Use it even when they do not name the skill. Pictures are drawn in C++ with the code-to-video-cpp look library, so no paid services are needed.
---

# Script to video

The user brings words. You bring the pictures. One tool, `./film`, keeps the order, checks each step and remembers what is approved, so you and the user can both work on the same film and always know where it stands.

Run it from the project root. In Git Bash use `powershell.exe -NoProfile -Command "./film status NAME"`.

| Step | Command | What it proves |
|---|---|---|
| - | `./film new "Title" script.txt` | creates `episodes/<name>/` with a working starter scene |
| 1 | `./film script NAME` | words fit their time, shots join up, captions fit a phone |
| 2 | `./film voice NAME` | narration recorded, and speech recognition understands it |
| 3 | `./film stills NAME` | one picture per shot |
| 4 | `./film draft NAME` | the whole film, small, with voice, sound and captions |
| 5 | `./film render NAME` | full quality. Can stop and continue |
| 6 | `./film finish NAME` | MP4, captions file, cover |
| 7 | `./film check NAME` | technical checks on the exact file to upload |

`./film status NAME` shows progress, `./film next NAME` runs the next step, `./film ok NAME voice|stills|draft` records an approval.

On a new PC run `./setup` once. If a tool fails, `./film doctor` tests each one.

## How to work

1. **Shape the script.** Save the user's words in a text file: one line per spoken line, `[picture]` in brackets, optional `0-4s` times. Keep their wording. If something is unclear, false or too long, say so and suggest a change instead of quietly rewriting it. Check factual claims and collect sources, because a wrong fact in a published video is hard to take back. Then run `new` and refine `film.json` (format below).
2. **Voice before pictures.** Real line lengths decide the shot lengths, so changing them later wastes render time.
3. **Choose a look.** Use the code-to-video-cpp skill to find one or two styles for material and light. Study the technique, and design an original scene.
4. **Write `source/film.cpp`.** Read [references/writing-the-picture.md](references/writing-the-picture.md) first. Look at the stills yourself and fix problems before showing the user.
5. **Write `source/bed.py`** for effects and music. `episodes/the-flame-that-reached-the-horizon/source/bed.py` is a full example. Tie each sound to the time of the event on screen.
6. **Draft, then full render.** Run the render in the background and tell the user the estimate the tool prints.
7. **Finish.** Write `output/upload.md` with a title, description, hashtags, sources and a note that the voice is AI generated. Look at `work/final-sheet.png` before calling it ready.

## Approvals

Voice, stills and draft wait for approval because they are cheap to change and the render is not. Show the user the file and ask. If they asked you to go all the way without stopping, review each one yourself, approve it with `./film ok`, and tell them you did. You cannot hear audio, so say that the voice was checked by speech recognition and loudness only, and ask them to listen.

When something changes, `status` marks the affected steps `[redo]`. Caption, timing or sound changes do not redraw the pictures. Changes to any C++ file do.

## film.json

```json
{
  "title": "...", "seconds": 45, "fps": 24, "size": [1080, 1920],
  "voice": {"name": "bm_george", "speed": 0.95},
  "lines": [{"at": 0.35, "by": 3.95, "say": "Shown and spoken.", "spoken": "optional respelling for hard names", "phrases": ["optional", "caption splits."]}],
  "shots": [{"id": "01", "from": 0, "to": 4, "what": "what we see", "still": 2}],
  "notes": [{"from": 11, "to": 17, "text": "small label at the top"}],
  "cover": {"at": 39.6, "text": "Cover words", "y": 0.12}
}
```

Voices run offline and are Apache licensed: `bm_george` (calm British), `am_michael` (American), `bf_emma` (British), `af_heart` (American). The tool speaks English only for now.

## What makes these work

- The first two seconds show the danger or the question. No logo or greeting.
- One idea, one visual rule that never breaks. In the lighthouse film gold always means the flame.
- Show the cause before the effect. The rocks are lit before the boat turns.
- Captions sit at 72% of the height, clear of the app buttons. Keep key action out of the bottom fifth and right edge.
- End on something that connects to the first frame, so it loops.
- Avoid close faces and hands in C++. Silhouettes, light, water, glass, machines and landscapes look best.
- Make each film genuinely different. Platforms limit mass-produced, repetitive uploads.
