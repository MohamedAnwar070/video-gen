# video-gen

Turn a written script into a finished vertical video for YouTube Shorts, Instagram Reels or TikTok, on your own Windows PC.

You write the words. The tool records a voice, draws the pictures, adds sound and captions, and checks the finished file. It pauses three times so you can approve the voice, the pictures and the draft before the long final render.

After setup everything runs on your computer, with no account, API key or fee per video.

<p>
  <img src="docs/lens.webp" width="260" alt="A flame inside rings of glass, with captions, from the lighthouse film">
  <img src="docs/beam.webp" width="260" alt="A lighthouse beam crossing the sea towards a sailing boat">
</p>

These clips are from *The Flame That Reached the Horizon*, a 45 second film made with this project. [Watch it](episodes/the-flame-that-reached-the-horizon/output/the-flame-that-reached-the-horizon.mp4) or [see the files it was made from](episodes/the-flame-that-reached-the-horizon).

## Before you start

- **The pictures are C++ code.** Every new film starts with a sample lantern scene. To show anything else, someone has to write the scenes: you, or an AI coding assistant. The project includes instructions for [Claude Code](https://claude.com/claude-code), a separate product that needs its own account.
- It has only been tested on Windows 11.
- The narration is in English.
- You need about 4 GB of free disk space. The final render uses every processor core. The 8 second example below took about 6 minutes on a PC with 8 processor threads. Longer or more detailed films take longer.

## Set up

1. Download the project. With [Git](https://git-scm.com/download/win):

   ```powershell
   git clone https://github.com/MohamedAnwar070/video-gen.git
   cd video-gen
   ```

2. In PowerShell, in that folder, run:

   ```powershell
   ./setup
   ```

   This installs [FFmpeg](https://ffmpeg.org), a C++ compiler, Python 3.12 if you have neither 3.11 nor 3.12, and the voice files. It skips anything you already have, so it is safe to run again.

3. Setup ends by testing each tool. You should see `Everything works.` To repeat that test later, run `./film doctor`.

## Make your first video

The example script makes an 8 second video of a lantern, using the sample scene. You don't write any code.

```powershell
./film new "My First Video" examples/lantern.txt
```

Now run the seven steps. When one stops for approval, open the file it names. If you are happy with it, run the `ok` line.

| Step | Run | What happens |
|---|---|---|
| 1 | `./film script my-first-video` | Checks that the words fit the time |
| 2 | `./film voice my-first-video` | Records the voice. Listen to it |
| | `./film ok my-first-video voice` | Approves the voice |
| 3 | `./film stills my-first-video` | Draws one picture for each shot. Look at them |
| | `./film ok my-first-video stills` | Approves the pictures |
| 4 | `./film draft my-first-video` | Makes a small version of the whole video. Watch it |
| | `./film ok my-first-video draft` | Approves the draft |
| 5 | `./film render my-first-video` | Draws every frame at full quality |
| 6 | `./film finish my-first-video` | Makes the video, captions and cover |
| 7 | `./film check my-first-video` | Checks the finished file |

Step 7 prints `READY TO UPLOAD`. It also reminds you to write `upload.md`, an optional file for your title and description. The example has a plain soft tone behind the voice, because each film's sound effects and music are written for it. Your files are in `episodes/my-first-video/output`:

- the video, 1080 x 1920, as an MP4
- the captions, as an SRT file
- `cover.jpg`

If you lose your place, run `./film status my-first-video`. You can stop a render with Ctrl+C and run the same command later to continue.

## Make your own

Write a plain text file. Put what we see in square brackets and what we hear on the next line:

```text
[A small flame in a dark room]
This tiny flame is about to save a boat.

[A boat sails towards hidden rocks]
Out there, a fisherman is heading for rocks he can't see.
```

Allow about 2 to 2.5 spoken words per second. A 45 second video holds 90 to 110 words.

Then choose how to make the pictures:

- **With Claude Code.** Open this folder in it and type `Make a video from this script`, then paste your script. It writes the scenes, runs the steps above and asks for your approval.
- **By hand.** Run `./film new`, then edit `source/film.cpp` in your film's folder. For sound, add `source/bed.py`, using [the lighthouse film's](episodes/the-flame-that-reached-the-horizon/source/bed.py) as an example. [Writing the picture](.claude/skills/script-to-video/references/writing-the-picture.md) explains how a scene works.

To change the wording, timing, voice or cover, edit `film.json` in the film's folder and run `./film status` to see which steps to repeat. [How to make a video](HOW-TO-MAKE-A-VIDEO.md) lists the settings.

## If something goes wrong

| Problem | Fix |
|---|---|
| `Run ./setup first` | Run `./setup` in the project folder |
| A tool is missing or not working | Run `./setup` again, then `./film doctor` |
| `./film` is not recognized | Open PowerShell in the project folder, the one that contains `film.cmd` |
| A step says `STOPPED` | Read the line after it, which says what to fix, then run the step again |
| The render is slow | Leave it running, or stop with Ctrl+C and continue later |

## What the checks cover

Step 7 checks the file's size, length, picture and sound format, loudness, black gaps, frozen pictures, and that speech recognition hears the words you wrote. It cannot judge whether the video is good or its facts are true. Watch it with sound before you upload.

The voice is computer generated. Some platforms ask you to say so when you upload.

## What is in this repository

| Folder | Contents |
|---|---|
| [episodes](episodes) | One folder for each film |
| [examples](examples) | The script for your first video |
| [.claude/skills/script-to-video](.claude/skills/script-to-video) | The `./film` tool, sample scene and instructions for Claude |
| [.claude/skills/code-to-video-cpp](.claude/skills/code-to-video-cpp) | A library of 3D looks by petergpt, with example clips and code |
| [.claude/skills/cinematic-ai-film](.claude/skills/cinematic-ai-film) | A separate way to make photoreal films, by Deser. It uses paid services and `./film` does not need it |
| [studio](studio) | An earlier film project made with Remotion. `./setup` also keeps the voice files here |

## Credits and licences

- [cpp-3d-styles](https://github.com/petergpt/cpp-3d-styles) by petergpt, MIT. The sample scene and lighthouse film use its base code
- [Kokoro](https://huggingface.co/hexgrad/Kokoro-82M) voice model, Apache 2.0, run with [kokoro-onnx](https://github.com/thewh1teagle/kokoro-onnx), MIT
- [faster-whisper](https://github.com/SYSTRAN/faster-whisper) for checking the narration, MIT
- [Cinematic AI film skill](https://dsrx.vercel.app/r/cinematic-ai-film-skill) by Deser. The copy in this project is Deser's work
- [grill-me and grilling](https://github.com/mattpocock/skills) skills by Matt Pocock
- [Remotion skill](https://github.com/remotion-dev/skills) by the Remotion team
- [Inter](https://rsms.me/inter/) typeface, SIL Open Font License

The work listed above belongs to its creators. This project's own code has no licence yet. Ask the owner before you reuse it.
