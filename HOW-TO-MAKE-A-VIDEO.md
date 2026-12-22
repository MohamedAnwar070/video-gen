# How to make a video

Open a terminal in this folder (in the IDE: Terminal, New Terminal). On a new PC, run `./setup` once first. `./film doctor` checks that everything is installed.

## The easy way

Tell Claude: **"Make a video from this script"** and paste your script. Claude follows the steps below and shows you the voice, pictures and draft to approve.

## Your script

A plain text file. One spoken line per line. Put what we should see in brackets. Times are optional.

    0-4s [A small flame in a dark room] This tiny flame is about to save a boat.
    4-10s [A boat sails towards hidden rocks] Out there, a fisherman is heading for rocks he can't see.

Keep to about 2 to 2.5 words per second, so 45 seconds is at most 90 to 110 words.

## The steps

| | Type this | Then |
|---|---|---|
| Start | `./film new "My Title" script.txt` | It makes a folder in `episodes` |
| 1 | `./film script my-title` | Fix anything it lists |
| 2 | `./film voice my-title` | Listen, then `./film ok my-title voice` |
| 3 | `./film stills my-title` | Look, then `./film ok my-title stills` |
| 4 | `./film draft my-title` | Watch, then `./film ok my-title draft` |
| 5 | `./film render my-title` | Wait. You can stop with Ctrl+C and run it again later |
| 6 | `./film finish my-title` | Makes the video, captions and cover |
| 7 | `./film check my-title` | Says READY TO UPLOAD |

Lost? `./film status my-title` always tells you what is next.

## What you can change yourself

Open `episodes/my-title/film.json`:

- **Words, caption splits and times:** `lines`
- **Voice:** `voice`, for example `am_michael` or `bf_emma`. Speed 0.9 is slower, 1.05 is faster
- **Cover:** `cover`. `at` is the second to use, `text` is the words

Then run `./film status my-title`. It marks what needs doing again.

**The pictures** are C++ code in `source/film.cpp`. A new film starts with a sample lantern scene, so ask Claude to write your scenes, for example: *"In shot 3, make the boat bigger and the sea calmer."*

Your finished files are in `episodes/my-title/output`.
