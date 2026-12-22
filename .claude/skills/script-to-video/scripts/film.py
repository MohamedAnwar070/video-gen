#!/usr/bin/env python3
"""Turn a script into a finished vertical video, one checked step at a time.

  ./film doctor                        check that everything is installed
  ./film new "My Title" script.txt     start a film from a plain text script
  ./film status my-title               what is done, what is next
  ./film next my-title                 run the next step
  ./film script|voice|stills|draft|render|finish|check my-title    run one step
  ./film ok my-title voice|stills|draft    approve what you just watched
"""
import argparse, glob, hashlib, json, math, os, re, shutil, subprocess as sp, sys, time
from pathlib import Path

SKILL = Path(__file__).resolve().parents[1]
ROOT = SKILL.parents[2]
EPISODES = ROOT / "episodes"
CACHE = ROOT / "studio/.voice-cache"
STEPS = ["script", "voice", "stills", "draft", "render", "finish", "check"]
NEEDS_OK = {"voice", "stills", "draft"}
SR = 48000


class Stop(Exception):
    """A problem the person can fix. Printed without a traceback."""


def say(mark, text):
    print(f"  {mark} {text}", flush=True)


def good(text): say("[ok]  ", text)
def warn(text): say("[look]", text)


def run(cmd, **kw):
    r = sp.run([str(c) for c in cmd], stdin=sp.DEVNULL, capture_output=True, text=True, encoding="utf-8", errors="replace", **kw)
    if r.returncode:
        raise Stop(f"{Path(str(cmd[0])).name} failed:\n{(r.stderr or r.stdout)[-1500:]}")
    return r


def winget_tool(name, package):
    """Find a tool even in a terminal that was open before setup installed it."""
    return shutil.which(name) or next(iter(glob.glob(os.path.expandvars(
        rf"%LOCALAPPDATA%\Microsoft\WinGet\Packages\{package}*\*\bin\{name}.exe"))), None)


def clang():
    hit = winget_tool("clang++", "MartinStorsjo.LLVM-MinGW")
    if not hit:
        raise Stop("No C++ compiler found. Run ./setup")
    return hit


def find_ffmpeg():
    hit = winget_tool("ffmpeg", "Gyan.FFmpeg")
    if not hit:
        raise Stop("FFmpeg not found. Run ./setup")
    os.environ["PATH"] = str(Path(hit).parent) + os.pathsep + os.environ["PATH"]
    return hit


def cmd_doctor():
    """Try every tool for real, so a pass means the steps will run."""
    bad = 0

    def check(name, f):
        nonlocal bad
        try:
            good(f"{name}: {f()}")
        except Exception as e:
            bad += 1; warn(f"{name}: {str(e).strip().splitlines()[-1] if str(e).strip() else type(e).__name__}")

    def compile_():
        import tempfile
        with tempfile.TemporaryDirectory() as t:
            c = Path(t) / "a.cpp"; c.write_text("#include <vector>\n#include <cstdio>\nint main(){std::vector<int> v{42};printf(\"%d\",v[0]);}")
            env = dict(os.environ, PATH=str(Path(clang()).parent) + os.pathsep + os.environ["PATH"])
            run([clang(), "-std=c++20", "-static", c, "-o", Path(t) / "a.exe"], env=env)
            if run([Path(t) / "a.exe"]).stdout != "42": raise Stop("built a program that does not run")
        return "builds and runs a program"

    def speak():
        from kokoro_onnx import Kokoro
        x, r = Kokoro(str(CACHE / "kokoro.onnx"), str(CACHE / "voices.bin")).create("Ready to make a video.", voice="bm_george", lang="en-gb")
        import tempfile, soundfile as sf
        with tempfile.TemporaryDirectory() as t:
            sf.write(Path(t) / "a.wav", x, r); got = heard(Path(t) / "a.wav")
        return f'said and heard "{got}"'

    def encoders():
        find_ffmpeg(); e = run(["ffmpeg", "-hide_banner", "-encoders"]).stdout; f_ = run(["ffmpeg", "-hide_banner", "-filters"]).stdout
        if "libx264" not in e or " subtitles " not in f_: raise Stop("this FFmpeg has no H.264 or captions support. Run: winget install Gyan.FFmpeg")
        return "H.264 and captions work"
    check("FFmpeg", encoders); check("C++ compiler", compile_); check("Voice and speech check", speak)
    free = shutil.disk_usage(ROOT).free / 1e9
    (good if free > 3 else warn)(f"Disk: {free:.0f} GB free")
    if bad: raise Stop(f"{bad} thing(s) are not working. Run ./setup, then ./film doctor")
    print("Everything works. Next: ./film new \"My First Video\" examples/lantern.txt")


class Film:
    def __init__(self, name):
        p = Path(name)
        self.dir = p if (p / "film.json").is_file() else EPISODES / name
        if not (self.dir / "film.json").is_file():
            have = [q.parent.name for q in EPISODES.glob("*/film.json")]
            raise Stop(f"No film called '{name}'. Films here: {', '.join(have) or 'none yet'}")
        try:
            self.cfg = json.loads((self.dir / "film.json").read_text(encoding="utf-8"))
        except json.JSONDecodeError as e:
            raise Stop(f"film.json has a typo on line {e.lineno}: {e.msg}")
        self.src, self.work, self.out = self.dir / "source", self.dir / "work", self.dir / "output"
        self.work.mkdir(exist_ok=True)
        (self.work / ".gitignore").write_text("*\n")
        self.W, self.H = self.cfg.get("size", [1080, 1920])
        self.fps = self.cfg.get("fps", 24)
        self.sec = float(self.cfg["seconds"])
        self.frames = round(self.sec * self.fps)
        self.statefile = self.work / "state.json"
        self.state = json.loads(self.statefile.read_text()) if self.statefile.is_file() else {}

    # Every step remembers what it was made from, so a later change marks it as out of date.
    def key(self, step):
        c = self.cfg
        code = b"".join(p.read_bytes() for p in sorted(self.src.glob("*.[ch]pp")))
        words = [[l["at"], l["say"], l.get("spoken"), l.get("phrases")] for l in c["lines"]]
        shape = [c["seconds"], self.fps, self.W, self.H]
        bed = (self.src / "bed.py").read_bytes() if (self.src / "bed.py").is_file() else b""
        parts = {"script": [words, shape, c["shots"]], "voice": [words, shape, c.get("voice")],
                 "stills": [code, shape, [s.get("still") for s in c["shots"]]], "render": [code, shape]}
        parts["draft"] = [parts["voice"], code, shape, bed, c.get("notes")]
        parts["finish"] = [parts["draft"], c.get("cover"), c["title"]]
        parts["check"] = parts["finish"]
        return hashlib.sha256(repr(parts[step]).encode()).hexdigest()[:16]

    def status(self, step):
        s = self.state.get(step)
        if not s:
            return "todo"
        if s["key"] != self.key(step):
            return "changed"
        return "done" if step not in NEEDS_OK or s.get("ok") else "waiting"

    def mark(self, step, **kw):
        self.state[step] = dict(key=self.key(step), when=time.strftime("%Y-%m-%d %H:%M"), **kw)
        self.statefile.write_text(json.dumps(self.state, indent=1))

    def next(self):
        return next((s for s in STEPS if self.status(s) != "done"), None)

    def require(self, step):
        i = STEPS.index(step)
        for s in STEPS[:i]:
            st = self.status(s)
            if st == "waiting":
                raise Stop(f"'{s}' is waiting for your approval. Look at it, then run: ./film ok {self.dir.name} {s}")
            if st != "done":
                raise Stop(f"Do '{s}' first ({'it changed since last time' if st == 'changed' else 'not done yet'}). Run: ./film {s} {self.dir.name}")


# ------------------------------------------------------------------ 0 new
def slugify(t):
    return re.sub(r"[^a-z0-9]+", "-", t.lower()).strip("-")


def parse_script(text):
    """Each line is one sentence group to speak. [Brackets] describe the picture. '0-4s' in front sets the time."""
    lines, shots, t, pic = [], [], 0.4, None
    for raw in text.splitlines():
        raw = raw.strip()
        if not raw:
            continue
        m = re.match(r"^(\d+(?:\.\d+)?)\s*[-–]\s*(\d+(?:\.\d+)?)\s*s?\b[:.]?\s*", raw)
        a = b = None
        if m:
            a, b, raw = float(m[1]), float(m[2]), raw[m.end():]
        for br in re.findall(r"\[([^\]]+)\]", raw):
            pic = br.strip()
        words = re.sub(r"\[[^\]]+\]", "", raw).strip().strip('"“”').strip()
        if not words and a is None:
            continue
        start = a if a is not None else max(0.0, t - 0.4)
        need = len(words.split()) / 2.35 + 0.3 * len(re.findall(r"[.,?!;:]", words)) if words else 3.0
        end = b if b is not None else start + need + 0.8
        if words:
            lines.append({"at": round(start + 0.4, 2), "by": round(end - 0.1, 2), "say": words})
        shots.append({"id": f"{len(shots)+1:02}", "from": round(start, 2), "to": round(end, 2), "what": pic or "DESCRIBE THIS PICTURE", "still": round((start + end) / 2, 2)})
        t, pic = end + 0.4, None
    if not lines:
        raise Stop("I found no spoken lines in that script.")
    return lines, shots


def cmd_new(a):
    if not Path(a.script).is_file():
        raise Stop(f"I cannot find the script file {a.script}")
    text = Path(a.script).read_text(encoding="utf-8-sig")
    lines, shots = parse_script(text)
    d = EPISODES / slugify(a.title)
    if d.exists():
        raise Stop(f"{d} already exists. Choose another title.")
    (d / "source").mkdir(parents=True)
    cfg = {"title": a.title, "seconds": math.ceil(shots[-1]["to"]), "fps": 24, "size": [1080, 1920],
           "voice": {"name": "bm_george", "speed": 0.95}, "lines": lines, "shots": shots, "notes": [],
           "cover": {"at": shots[0]["still"], "text": a.title}}
    shots[-1]["to"] = cfg["seconds"]
    (d / "film.json").write_text(json.dumps(cfg, indent=2, ensure_ascii=False), encoding="utf-8")
    (d / "script.txt").write_text(text, encoding="utf-8")
    for p in (SKILL / "assets/starter").iterdir():
        shutil.copy(p, d / "source" / p.name)
    print(f"Created {d}")
    good(f"{len(lines)} spoken lines, {len(shots)} shots, {cfg['seconds']} seconds")
    print(f"Next: ./film script {d.name}")


# ------------------------------------------------------------------ 1 script
def phrases(line):
    if line.get("phrases"):
        return line["phrases"]
    out, cur = [], ""
    for w in line["say"].split():
        if cur and len(cur) + 1 + len(w) > 20:
            out.append(cur); cur = w
        else:
            cur = f"{cur} {w}".strip()
        if cur[-1] in ".?!" or (cur[-1] in ",;:" and len(cur) > 9):
            out.append(cur); cur = ""
    return out + ([cur] if cur else [])


def cmd_script(f):
    c, bad = f.cfg, []
    last = -1
    for i, l in enumerate(c["lines"], 1):
        if l["by"] > f.sec: bad.append(f"line {i} ends at {l['by']}s but the film is {f.sec}s long")
        if l["at"] < last: bad.append(f"line {i} starts before line {i-1} is finished")
        last = l["by"]
        n, room = len(l["say"].split()), l["by"] - l["at"]
        if n / max(.1, room) > 3.1: bad.append(f"line {i} has {n} words in {room:.1f}s. Shorten it or give it {n/2.5:.1f}s")
        wide = [p for p in phrases(l) if len(p) > 21]
        if wide: bad.append(f"line {i}: caption too wide for a phone: {wide}")
        if l.get("phrases") and re.sub(r"\W", "", "".join(l["phrases"])) != re.sub(r"\W", "", l["say"]):
            bad.append(f"line {i}: the caption phrases do not match the spoken words")
    t = 0
    for s in c["shots"]:
        if abs(s["from"] - t) > .05: bad.append(f"shot {s['id']} starts at {s['from']}s, but the one before ends at {t}s")
        if not s["from"] <= s.get("still", s["from"]) < s["to"]: bad.append(f"shot {s['id']}: the preview time is outside the shot")
        if "DESCRIBE" in s["what"]: warn(f"shot {s['id']} has no picture description yet")
        t = s["to"]
    if abs(t - f.sec) > .05: bad.append(f"the shots end at {t}s but the film is {f.sec}s")
    if c["lines"][0]["at"] > 1.2: warn("nobody speaks in the first second. Viewers decide quickly")
    if bad:
        raise Stop("Fix these in film.json:\n   - " + "\n   - ".join(bad))
    n = sum(len(l["say"].split()) for l in c["lines"])
    good(f"{f.sec:.0f}s, {len(c['shots'])} shots, {n} words. Every line fits its time")
    f.mark("script")


# ------------------------------------------------------------------ 2 voice
def norm(s):
    return re.findall(r"[a-z0-9]+", re.sub(r"(?<=\d),(?=\d)", "", s.lower().replace("'", "")))


def heard(path):
    try:
        from faster_whisper import WhisperModel
    except ImportError:
        return None
    os.environ.setdefault("HF_HUB_DISABLE_SYMLINKS_WARNING", "1")
    global _asr
    if "_asr" not in globals():
        _asr = WhisperModel("base.en", compute_type="int8", cpu_threads=2)
    return " ".join(s.text.strip() for s in _asr.transcribe(str(path))[0])


def match(want, got):
    import difflib
    return difflib.SequenceMatcher(None, norm(want), norm(got)).ratio()


def cmd_voice(f):
    import numpy as np, soundfile as sf
    from kokoro_onnx import Kokoro
    v = f.cfg.get("voice", {}); name, speed = v.get("name", "bm_george"), v.get("speed", .95)
    d = f.work / "voice"; d.mkdir(exist_ok=True)
    tts = Kokoro(str(CACHE / "kokoro.onnx"), str(CACHE / "voices.bin"))
    late, all_ = [], []
    for i, l in enumerate(f.cfg["lines"]):
        x, rate = tts.create(l.get("spoken", l["say"]), voice=name, speed=speed, lang="en-gb" if name[0] == "b" else "en-us")
        on = np.flatnonzero(np.abs(x) > .008)
        x = x[max(0, on[0] - 600):on[-1] + 1800]
        sf.write(d / f"{i}.wav", x, rate)
        room, n = l["by"] - l["at"], len(x) / rate
        got = heard(d / f"{i}.wav")
        note = "" if got is None else f'  heard: "{got}"'
        (warn if n > room or (got is not None and match(l["say"], got) < .8) else good)(f"line {i+1}: {n:.1f}s of {room:.1f}s{note}")
        if n > room: late.append(f"line {i+1} needs {n:.1f}s but has {room:.1f}s")
        all_ += [x, np.zeros(int(rate * .6))]
    sf.write(f.work / "listen-voice.wav", np.concatenate(all_), rate)
    if late:
        raise Stop("Shorten these lines or move their times in film.json:\n   - " + "\n   - ".join(late))
    f.mark("voice")
    print(f"Listen: {f.work / 'listen-voice.wav'}")


# ------------------------------------------------------------------ 3, 4 and 5 picture
def build(f):
    exe = f.work / "film.exe"; stamp = f.work / "film.key"; k = f.key("render")
    if exe.is_file() and stamp.is_file() and stamp.read_text() == k:
        return exe
    env = dict(os.environ, PATH=str(Path(clang()).parent) + os.pathsep + os.environ["PATH"])
    run([clang(), "-std=c++20", "-O3", "-march=native", "-ffast-math", "-static", f.src / "film.cpp", "-o", exe], env=env)
    stamp.write_text(k)
    return exe


def threads():
    return max(1, (os.cpu_count() or 4) - 1)


def frames_to(f, w, h, first, count, aa, args, out):
    """Pipe raw frames from the film program into ffmpeg."""
    low = getattr(sp, "BELOW_NORMAL_PRIORITY_CLASS", 0)
    p = sp.Popen([str(f.work / "film.exe"), *map(str, (w, h, first, count, aa, threads()))], stdin=sp.DEVNULL, stdout=sp.PIPE, creationflags=low)
    r = sp.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{w}x{h}", "-r", str(f.fps), "-i", "pipe:0", *map(str, args), str(out)],
               stdin=p.stdout, capture_output=True, text=True)
    p.stdout.close()
    if p.wait() or r.returncode:
        raise Stop(f"Drawing frames {first}-{first+count-1} failed. {r.stderr[-800:]}")


def cmd_stills(f):
    build(f); d = f.work / "stills"; d.mkdir(exist_ok=True)
    for p in d.glob("*.png"): p.unlink()
    w, h = f.W // 2, f.H // 2
    for i, s in enumerate(f.cfg["shots"]):
        t0 = time.time()
        frames_to(f, w, h, min(f.frames - 1, int(s.get("still", s["from"]) * f.fps)), 1, 2, ["-frames:v", 1], d / f"{i:02}.png")
        good(f"shot {s['id']} at {s.get('still', s['from'])}s ({time.time()-t0:.1f}s to draw): {s['what'][:60]}")
    n = len(f.cfg["shots"]); cols = min(5, n)
    run(["ffmpeg", "-v", "error", "-y", "-i", d / "%02d.png", "-vf", f"scale=432:-1,tile={cols}x{math.ceil(n/cols)}:padding=6", "-frames:v", 1, f.work / "stills.png"])
    f.mark("stills")
    print(f"Look: {f.work / 'stills.png'}")


SEG = ["-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", "libx264", "-colorspace", "bt709", "-color_trc", "bt709", "-color_primaries", "bt709"]


def cmd_draft(f):
    f.require("draft"); build(f)
    w = 360; h = round(w * f.H / f.W / 2) * 2
    t0 = time.time()
    # Pictures that did not change are reused, so voice and caption edits preview quickly.
    silent, stamp = f.work / "draft-silent.mp4", f.work / "draft.key"
    _, segs = segments(f)
    if sum(n for _, n, _ in segs) == f.frames:
        parts = [q for *_, q in segs]
    else:
        parts = [silent]
        if not (silent.is_file() and stamp.is_file() and stamp.read_text() == f.key("render")):
            frames_to(f, w, h, 0, f.frames, 1, SEG + ["-crf", 17, "-preset", "veryfast"], silent)
            stamp.write_text(f.key("render"))
    audio(f)
    assemble(f, parts, f.work / "draft.mp4", ["-preset", "veryfast", "-crf", 20], 540)
    f.mark("draft")
    good(f"whole film at low quality with voice, sound and captions ({time.time()-t0:.0f}s)")
    print(f"Watch: {f.work / 'draft.mp4'}")


def segments(f):
    """Finished pieces for the current picture code. Names are first-count.mp4."""
    d = f.work / "render" / f.key("render"); d.mkdir(parents=True, exist_ok=True)
    return d, sorted((int(p.stem.split("-")[0]), int(p.stem.split("-")[1]), p) for p in d.glob("[0-9]*-*.mp4"))


def cmd_render(f):
    f.require("render"); build(f)
    d, have = segments(f)
    done = set(x for a, n, _ in have for x in range(a, a + n))
    todo, cur = [], []
    cuts = {round(s["from"] * f.fps) for s in f.cfg["shots"]}
    for x in range(f.frames):
        if cur and (x in cuts or x in done or len(cur) >= 72):
            todo.append(cur); cur = []
        if x not in done: cur.append(x)
    if cur: todo.append(cur)
    left, t0, drawn = sum(map(len, todo)), time.time(), 0
    if done: good(f"{len(done)} frames already finished, keeping them")
    for s in todo:
        part = d / "part.mp4"
        frames_to(f, f.W, f.H, s[0], len(s), 2, SEG + ["-crf", 8, "-preset", "fast", "-threads", 1], part)
        part.replace(d / f"{s[0]:05}-{len(s):03}.mp4"); drawn += len(s)
        good(f"{len(done)+drawn}/{f.frames} frames, about {(time.time()-t0)/drawn*(left-drawn)/60:.0f} min left. Safe to stop and continue later")
    f.mark("render")


# ------------------------------------------------------------------ sound, captions, assembly
def audio(f):
    import numpy as np, soundfile as sf
    from scipy.signal import butter, sosfilt, fftconvolve, resample_poly
    N = int(SR * f.sec); lines = f.cfg["lines"]
    bedfile = f.work / "bed.wav"
    if (f.src / "bed.py").is_file():
        run([sys.executable, f.src / "bed.py", bedfile])
        bed = sf.read(bedfile, always_2d=True)[0][:N]
        bed = np.pad(bed, ((0, N - len(bed)), (0, 0)))
    else:
        warn("no source/bed.py, so the film has the voice and a plain soft tone only")
        t = np.arange(N) / SR
        bed = np.repeat((sum(np.sin(2*np.pi*h*t)*g for h, g in ((110, .02), (164.8, .012), (220, .007))) * np.clip(t/2, 0, 1) * np.clip((f.sec-t)/2, 0, 1))[:, None], 2, 1)
    vox, cues = np.zeros(N), []
    for i, l in enumerate(lines):
        v, r = sf.read(f.work / "voice" / f"{i}.wav")
        v = sosfilt(butter(2, 75, "high", fs=SR, output="sos"), resample_poly(v, SR, r))
        v *= .115 / np.sqrt(np.mean(v[np.abs(v) > .02] ** 2))
        k = int(.012 * SR); v[:k] *= np.linspace(0, 1, k); v[-k:] *= np.linspace(1, 0, k)
        s = int(l["at"] * SR); v = v[:N - s]; vox[s:s + len(v)] += v
        cues.append((l["at"], l["at"] + len(v) / SR))
    level = np.sqrt(np.maximum(1e-9, fftconvolve(vox**2, np.ones(4800) / 4800, "same")))
    win = np.hanning(12000); duck = 1 - .55 * np.clip(fftconvolve(np.clip(level / .06, 0, 1), win / win.sum(), "same"), 0, 1)
    warm = vox + .1 * sosfilt(butter(2, [140, 320], "band", fs=SR, output="sos"), vox)
    mix = bed * duck[:, None] + warm[:, None]
    t = np.arange(N) / SR
    mix *= (np.clip(t / .12, 0, 1) * np.clip((f.sec - t) / .25, 0, 1))[:, None]
    sf.write(f.work / "mix.wav", np.tanh(mix * 1.25) / 1.25, SR, subtype="PCM_24")

    def cut(i, a, b):  # snap caption changes to the quietest nearby moment
        ph = phrases(lines[i]); w = [len(p) + (3 if p[-1] in ".,?!" else 0) + 9 * len(re.findall(r"\d{4}", p)) for p in ph]
        c, acc = [a], 0
        for x in w[:-1]:
            acc += x; g = a + (b - a) * acc / sum(w)
            lo, hi = int(max(c[-1] + .2, g - .32) * SR), int(min(b, g + .32) * SR)
            q = np.convolve(np.abs(vox[lo:hi]), np.ones(1800) / 1800, "same")[900:-900] if hi - lo > 4000 else []
            c.append((lo + 900 + int(np.argmin(q))) / SR if len(q) else g)
        return list(zip(ph, c, c[1:] + [b + .25]))

    def st(s, ass):
        cs = round(s * (100 if ass else 1000)); u = 100 if ass else 1000
        h, m, x = cs // (3600*u), cs // (60*u) % 60, cs % (60*u)
        return f"{h}:{m:02}:{x//u:02}.{x%u:02}" if ass else f"{h:02}:{m:02}:{x//u:02},{x%u:03}"
    (f.work / "captions.srt").write_text("".join(f"{i+1}\n{st(a,0)} --> {st(b,0)}\n{lines[i]['say']}\n\n" for i, (a, b) in enumerate(cues)), encoding="utf-8")
    k = f.W / 1080; ev = ""
    for i, (a, b) in enumerate(cues):
        for p, x, y in cut(i, a, b):
            ev += f"Dialogue: 0,{st(x,1)},{st(min(y,f.sec),1)},Cap,,0,0,0,,{{\\pos({f.W*.4815:.0f},{f.H*.7214:.0f})\\fad(70,50)}}{p}\n"
    for n in f.cfg.get("notes") or []:
        ev += f"Dialogue: 0,{st(n['from'],1)},{st(n['to'],1)},Note,,0,0,0,,{{\\pos({f.W/2:.0f},{f.H*.13:.0f})\\fad(300,300)}}{n['text']}\n"
    (f.work / "captions.ass").write_text(ass_head(f, k) + ev, encoding="utf-8")


def ass_head(f, k):
    style = lambda n, size, col, o: f"Style: {n},Inter ExtraBold,{size*k:.0f},{col},&H0,&H00140A04,&H90140A04,-1,0,0,0,100,100,0,0,1,{o*k:.0f},2,5,60,60,0,1\n"
    return (f"[Script Info]\nScriptType: v4.00+\nPlayResX: {f.W}\nPlayResY: {f.H}\nWrapStyle: 0\n\n[V4+ Styles]\nFormat: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding\n"
            + style("Cap", 92, "&H00F4FAFF", 5) + style("Note", 38, "&H30E6EEF4", 2) + style("Cover", 142, "&H00F4FAFF", 7)
            + "\n[Events]\nFormat: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text\n")


def assemble(f, parts, out, quality, width=None):
    # ffmpeg filters cannot take Windows drive paths cleanly, so work with relative names.
    fonts = f.work / "fonts"; fonts.mkdir(exist_ok=True)
    shutil.copy(SKILL / "assets/fonts/Inter-ExtraBold.ttf", fonts)
    (f.work / "list.txt").write_text("".join(f"file '{Path(os.path.relpath(p, f.work)).as_posix()}'\n" for p in parts))
    m = re.search(r"I:\s+(-?[\d.]+) LUFS\s+Threshold", run(["ffmpeg", "-hide_banner", "-i", f.work / "mix.wav", "-af", "ebur128", "-f", "null", "-"]).stderr.rsplit("Summary", 1)[1])
    gain = min(14, -14 - float(m[1]))
    vf = f"scale={f.W}:{f.H}:flags=bicubic,subtitles=captions.ass:fontsdir=fonts" + (f",scale={width}:-2" if width else "") + ",format=yuv420p"
    run(["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", 0, "-i", "list.txt", "-i", "mix.wav", "-vf", vf,
         "-af", f"volume={gain:.2f}dB,alimiter=limit=0.8:attack=4:release=80:level=0:latency=1", "-c:v", "libx264", *quality, "-profile:v", "high", "-r", f.fps, "-g", f.fps * 2,
         "-colorspace", "bt709", "-color_trc", "bt709", "-color_primaries", "bt709", "-c:a", "aac", "-b:a", "256k", "-ar", SR, "-movflags", "+faststart", "-t", f.sec,
         "-metadata", f"title={f.cfg['title']}", out], cwd=f.work)


def cmd_finish(f):
    f.require("finish"); audio(f)
    _, segs = segments(f); f.out.mkdir(exist_ok=True)
    name = f.dir.name; tmp = f.work / "finished.mp4"
    assemble(f, [p for *_, p in segs], tmp, ["-preset", "medium", "-crf", 16, "-maxrate", "24M", "-bufsize", "48M"])
    os.replace(tmp, f.out / f"{name}.mp4")
    shutil.copy(f.work / "captions.srt", f.out / f"{name}.srt")
    c = f.cfg.get("cover") or {"at": f.cfg["shots"][0].get("still", 0), "text": f.cfg["title"]}
    k = f.W / 1080
    (f.work / "cover.ass").write_text(ass_head(f, k) + f"Dialogue: 0,0:00:00.00,9:00:00.00,Cover,,0,0,0,,{{\\an8\\pos({f.W/2:.0f},{f.H*c.get('y',.12):.0f})}}{c['text']}\n", encoding="utf-8")
    fr = int(c["at"] * f.fps); a, _, p = next(s for s in segs if s[0] <= fr < s[0] + s[1])
    run(["ffmpeg", "-v", "error", "-y", "-i", p, "-vf", f"select=eq(n\\,{fr-a}),subtitles=cover.ass:fontsdir=fonts", "-frames:v", 1, "-q:v", 2, f.out / "cover.jpg"], cwd=f.work)
    good("video, captions file and cover made"); f.mark("finish")
    print(f"Folder: {f.out}")


# ------------------------------------------------------------------ 7 check
def cmd_check(f):
    f.require("check"); v = f.out / f"{f.dir.name}.mp4"; bad = []

    def test(ok, text):
        (good if ok else warn)(text)
        if not ok: bad.append(text)
    s = json.loads(run(["ffprobe", "-v", "error", "-show_streams", "-show_format", "-of", "json", v]).stdout)
    pic = next(x for x in s["streams"] if x["codec_type"] == "video"); snd = [x for x in s["streams"] if x["codec_type"] == "audio"]
    test((pic["width"], pic["height"]) == (f.W, f.H), f"size {pic['width']}x{pic['height']}")
    test(int(pic["nb_frames"]) == f.frames, f"{pic['nb_frames']} frames, expected {f.frames}")
    test(bool(snd) and abs(float(snd[0]["duration"]) - f.sec) < .1, "sound runs the full length")
    test(pic["pix_fmt"] == "yuv420p" and pic["codec_name"] == "h264", "format plays everywhere (H.264)")
    log = run(["ffmpeg", "-hide_banner", "-i", v, "-vf", "blackdetect=d=0.2:pix_th=0.03,freezedetect=n=0.0004:d=1", "-af", "ebur128=peak=true", "-f", "null", "-"]).stderr
    test("black_start" not in log, "no black gaps"); test("freeze_start" not in log, "picture never freezes")
    tail = log.rsplit("Summary", 1)[1]; lufs = float(re.search(r"I:\s+(-?[\d.]+)", tail)[1]); peak = float(re.search(r"Peak:\s+(-?[\d.]+)", tail)[1])
    test(-16 <= lufs <= -12.5, f"loudness {lufs} LUFS (about -14 suits YouTube, TikTok and Reels)"); test(peak <= -.9, f"loudest peak {peak} dB, no clipping")
    want = " ".join(l["say"] for l in f.cfg["lines"]); got = heard(v)
    if got is None: warn("speech not checked. Install it with: pip install faster-whisper")
    else: test(match(want, got) > .85, f"speech recognition understood {match(want, got)*100:.0f}% of the narration in the final mix")
    n = 20; step = f.frames / n
    run(["ffmpeg", "-v", "error", "-y", "-i", v, "-vf", f"select='gte(n,selected_n*{step:.3f}+{step/2:.1f})',scale=300:-1,tile=5x4:padding=4", "-frames:v", 1, f.work / "final-sheet.png"])
    (good if (f.out / "upload.md").is_file() else warn)("upload.md with title, description and hashtags" + ("" if (f.out / "upload.md").is_file() else " is missing"))
    print(f"Look: {f.work / 'final-sheet.png'}")
    if bad: raise Stop(f"{len(bad)} thing(s) need fixing before you upload.")
    f.mark("check"); print(f"READY TO UPLOAD: {v}")


# ------------------------------------------------------------------ command line
WORDS = {"done": "[done]   ", "todo": "[ ]      ", "waiting": "[approve]", "changed": "[redo]   "}
ABOUT = dict(script="timings and captions fit", voice="narration recorded and understood", stills="one picture per shot",
             draft="whole film, low quality", render="full quality frames", finish="video, captions, cover", check="ready to upload")


def cmd_status(f):
    print(f"{f.cfg['title']} ({f.sec:.0f}s)")
    for i, s in enumerate(STEPS, 1): print(f"  {i}. {WORDS[f.status(s)]} {s:7} {ABOUT[s]}")
    n = f.next()
    if not n: print("Finished. Your video is in " + str(f.out))
    elif f.status(n) == "waiting": print(f"Next: look at it, then run: ./film ok {f.dir.name} {n}")
    else: print(f"Next: ./film {n} {f.dir.name}")


def main():
    for s in (sys.stdout, sys.stderr): s.reconfigure(encoding="utf-8", errors="replace")
    p = argparse.ArgumentParser(prog="film", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    q = p.add_subparsers(dest="cmd", required=True, metavar="step")
    q.add_parser("doctor"); a = q.add_parser("new"); a.add_argument("title"); a.add_argument("script")
    a = q.add_parser("ok"); a.add_argument("film"); a.add_argument("step", choices=sorted(NEEDS_OK))
    for s in ["status", "next", *STEPS]: q.add_parser(s).add_argument("film")
    a = p.parse_args()
    try:
        if a.cmd == "doctor": return cmd_doctor()
        if a.cmd == "new": return cmd_new(a)
        f = Film(a.film); find_ffmpeg()
        if a.cmd == "ok":
            if f.status(a.step) not in ("waiting", "done"): raise Stop(f"Run './film {a.step} {f.dir.name}' first, so you approve the newest version.")
            f.state[a.step]["ok"] = True; f.statefile.write_text(json.dumps(f.state, indent=1)); good(f"{a.step} approved"); return cmd_status(f)
        if a.cmd == "status": return cmd_status(f)
        step = f.next() if a.cmd == "next" else a.cmd
        if step is None or f.status(step) == "waiting" and a.cmd == "next": return cmd_status(f)
        print(f"Step {STEPS.index(step)+1} of 7: {step}")
        globals()[f"cmd_{step}"](f); cmd_status(f)
    except Stop as e:
        print(f"\nSTOPPED: {e}"); sys.exit(1)
    except KeyboardInterrupt:
        print("\nPaused. Run the same command to continue."); sys.exit(130)


if __name__ == "__main__":
    main()
