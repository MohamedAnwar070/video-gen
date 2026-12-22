"""Produce the episode's local neural voice track, sound edit and caption cues."""
import json
import math
import os
import asyncio
from pathlib import Path
import subprocess

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

root = Path(__file__).resolve().parent
assets = root / "public/ocean"
os.environ.setdefault("HF_HOME", str(root / ".voice-cache/hf"))
rate = 24000
lines = [
    ("send", "sister", "Happy birthday, Anna!"),
    ("send", "narrator", "She hits send in Chennai."),
    ("map", "narrator", "Her brother is in Singapore. There's an ocean between them."),
    ("map", "narrator", "So how does her voice get across?"),
    ("radio", "narrator", "Her phone turns the recording into data."),
    ("radio", "narrator", "The first hop is wireless."),
    ("shore", "narrator", "From there, cables on land can take the data to a landing station on the coast."),
    ("dive", "narrator", "From here, follow the cable down."),
    ("dive", "narrator", "It runs along the seabed."),
    ("fiber", "narrator", "Look inside. Those tiny strands? They're glass."),
    ("fiber", "narrator", "Light carries the data for her voice through the glass."),
    ("arrival", "narrator", "One real cable links Chennai and Singapore."),
    ("arrival", "narrator", "On the far shore, the data joins networks on land again."),
    ("receive", "narrator", "Her brother presses play."),
    ("receive", "replay", "Happy birthday, Anna!"),
]
direction = {
    "Happy birthday, Anna!": "[joyful] Happy birthday, Anna!",
    "So how does her voice get across?": "[contemplative] So... how does her voice get (((across)))?",
    "From here, follow the cable down.": "[contemplative] From here... follow the cable down.",
    "Look inside. Those tiny strands? They're glass.": "[surprised] Look inside. Those tiny strands? They're (((glass))).",
    "Her brother presses play.": "[contemplative] Her brother presses play.",
}

async def generate_edge_takes():
    import edge_tts
    limit = asyncio.Semaphore(2)

    async def generate(index, scene, role, caption):
        settings = {
            "send": ("-5%", "+8Hz"), "map": ("-10%", "+2Hz"),
            "dive": ("-13%", "-6Hz"), "fiber": ("-6%", "+4Hz"),
            "receive": ("-16%", "-4Hz"),
        }
        pace, pitch = settings.get(scene, ("-3%", "+0Hz"))
        speaker = "en-IN-PrabhatNeural"
        if role == "sister":
            speaker, pace, pitch = "en-IN-NeerjaNeural", "-4%", "+13Hz"
        text = caption.replace("So how", "So… how").replace("From here, follow", "From here… follow")
        take = root / ".voice-cache" / f"ocean-{index:02}.mp3"
        async with limit:
            for attempt in range(4):
                try:
                    voice = speaker if attempt < 2 or role == "sister" else "en-GB-RyanNeural"
                    await edge_tts.Communicate(text, voice, rate=pace, pitch=pitch).save(str(take))
                    break
                except edge_tts.exceptions.EdgeTTSException:
                    if attempt == 3:
                        raise
                    await asyncio.sleep(1 + attempt)
        result = subprocess.check_output([
            "ffmpeg", "-v", "error", "-i", str(take), "-ac", "1", "-ar", str(rate),
            "-f", "f32le", "pipe:1",
        ])
        return np.frombuffer(result, dtype="<f4")

    return await asyncio.gather(*(
        generate(index, scene, role, caption)
        for index, (scene, role, caption) in enumerate(lines) if role != "replay"
    ))

if os.environ.get("OCEAN_VOICE_ENGINE") == "edge":
    takes = iter(asyncio.run(generate_edge_takes()))
else:
    from kitten_tts_cpp import KittenTTS

    model = KittenTTS(str(root / ".voice-cache/kitten"), decoder="student_w4", threads=4)
    assert model.sample_rate == rate
    takes = (
        model.generate(direction.get(caption, caption), voice="Kiki" if role == "sister" else "Hugo",
                       preset="expressive", max_new_tokens=340)
        for _, role, caption in lines if role != "replay"
    )

def silence(seconds):
    return np.zeros(round(rate * seconds), dtype=np.float32)

chunks = [silence(0.22)]
cues = []
offset = len(chunks[0])
for index, (scene, role, caption) in enumerate(lines):
    if role == "replay":
        voice = sosfilt(butter(3, [430, 3900], fs=rate, btype="bandpass", output="sos"), birthday) * 0.94
    else:
        voice = np.asarray(next(takes), dtype=np.float32).reshape(-1)
        audible = np.flatnonzero(np.abs(voice) > 0.008)
        voice = voice[max(0, audible[0] - 480):audible[-1] + 961]
        print(f"{index+1:02}: {len(voice)/rate:.2f}s {caption}", flush=True)
        if role == "sister":
            birthday = voice.copy()
    cues.append(dict(scene=scene, text=caption, start=offset/rate, end=(offset+len(voice))/rate))
    gap = silence(0.58 if caption in direction else 0.22)
    chunks.extend((voice, gap))
    offset += len(voice) + len(gap)

track = np.concatenate([*chunks, silence(1.25)])
# An original, low-level two-note bed fades out under the last line.
t = np.arange(len(track)) / rate
bed = (np.sin(2*np.pi*110*t) + 0.42*np.sin(2*np.pi*164.81*t)) * 0.008
track = track + bed * np.minimum(1, t/2) * np.clip((cues[-1]["start"]-t)/1.4, 0, 1)
for at, hz in [(cues[1]["start"]-0.13, 880), (cues[-1]["start"]-0.18, 660)]:
    j = round(rate*at)
    time = np.arange(round(rate*0.1))/rate
    track[j:j+len(time)] += 0.065*np.sin(2*np.pi*hz*time)*np.exp(-40*time)
sf.write(assets/"mix.wav", 0.88*track/max(0.1, np.max(np.abs(track))), rate)
timing = dict(frames=math.ceil(len(track)/rate*24), cues=cues)
(root/"src/ocean-timing.json").write_text(json.dumps(timing, indent=2), encoding="utf-8")
print(f"Final mix {len(track)/rate:.2f} seconds", flush=True)
