"""Cut the Simpleminded gameplay film from one voiced -smreel capture. Run from the project root.

    python SourceArt/Jam/Reel/film.py [--proof] [--audio] [--music PATH]

Inputs: the capture folder and log below, the caller takes in Voice/, the game's cinematic pages rendered by
cine.js into Saved/ReelEdit/cine, and the score. Every timing is read from the log; the caller's lines are
placed exactly when the game heard them. Output: Itch/Simpleminded-Gameplay.mp4 (+ .en.srt).
Needs Python with numpy, scipy and opencv, and FFmpeg with libass and libx264.
"""
from pathlib import Path
from datetime import datetime
import bisect, re, subprocess as sp, sys
import numpy as np, cv2
from scipy.io import wavfile

RUN = Path("Saved/Reels/20261213_175332")
LOG = Path("Saved/Logs/Reel2.log")
REEL = Path("SourceArt/Jam/Reel")
WORK = Path("Saved/ReelEdit")
OUT = Path("Itch/Simpleminded-Gameplay.mp4")
FPS, SR, W, H = 24, 48000, 1920, 1080
LAG = -1.91          # Game.wav time = capture time + LAG (measured on six Overseer lines, ncc 0.96-1.00)
WORK.mkdir(exist_ok=True)
FF = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"]
MUSIC_DB = float(next((sys.argv[i + 1] for i, a in enumerate(sys.argv) if a == "--music-db"), 4))
MUSIC = next((sys.argv[i + 1] for i, a in enumerate(sys.argv) if a == "--music"), str(WORK / "score.wav"))

def load(path, filters="anull"):
    pcm = sp.check_output(FF + ["-i", str(path), "-af", filters, "-ar", str(SR), "-ac", "2", "-f", "f32le", "-"])
    return np.frombuffer(pcm, np.float32).reshape(-1, 2).copy()

def db(x): return 10 ** (x / 20)

# ── What happened, from the log ────────────────────────────────────────────────
sys.path.insert(0, str(REEL))
from caller_voice import LINES
def said(name): return re.sub(r"\s+", " ", re.sub(r"\[[^\]]*\]", "", LINES[name])).strip()
callers, heard, fud, overseer = [], [], [], []
origin, cur = None, None
for line in LOG.read_text(encoding="utf8", errors="replace").splitlines():
    m = re.match(r"^\[([\d.:-]+)\].*?(?:LogSimpleminded|LogTemp): (\[.*)", line)
    if not m: continue
    t = datetime.strptime(m[1], "%Y.%m.%d-%H.%M.%S:%f"); msg = m[2].strip()
    if "Recording started" in msg: origin = t
    if origin is None: continue
    s = (t - origin).total_seconds()
    if (k := re.match(r"\[Reel\] caller (\w+) at ([\d.]+)", msg)): callers.append([k[1], float(k[2])])
    if (k := re.match(r'\[Reel\] heard "(.*)"', msg)): heard.append((s, k[1]))
    if (k := re.match(r"\[SUB\] FUD: (.*)", msg)):
        if cur and k[1].startswith(cur[2]): cur[1], cur[2] = s, k[1]
        else:
            cur = [s, s, k[1]]; fud.append(cur)
    if (k := re.match(r"\[SUB\] THE OVERSEER: (.*)", msg)): overseer.append((s, k[1]))
VO = {"Press C": "Hint_1", "Switch to camera two": "Hint_2", "Zoom in on the lever": "Hint_3", "Grubb's coming": "Hint_Patrol",
      "Five minutes": "Time_5", "Fud has a radio": "Hint_Dark", "First, turn on": "Hint_4"}
for c in callers:
    c.append(sp.check_output(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(REEL / "Voice" / (c[0] + ".wav"))]))
    c[2] = float(c[2])
    c.append(next(h for h in heard if h[0] > c[1])[1])
# Fud's line ends when its last word appears (the subtitle follows his audio); keep a breath after it.
lines = [("YOU", c[1] + 0.1, c[1] + c[2], said(c[0]), c[3]) for c in callers]
lines += [("FUD", a - 0.05, b + 0.25, text, None) for a, b, text in fud]
for s, text in overseer:
    key = next((v for k, v in VO.items() if text.startswith(k)), None)
    if key:
        d = len(load(f"SourceArt/Audio/VO/VO_{key}.wav")) / SR
        lines.append(("THE OVERSEER", s, s + d, text, None))
lines.sort(key=lambda l: l[1])

# ── The cut ───────────────────────────────────────────────────────────────────
# (source, start, end, zoom/centre at start, at end, extras). Game times are the capture clock.
# A fourth number pair "audio" lets a still shot carry a longer stretch of sound (the whiteboard).
def G(a, b, z0, z1=None, **kw): return dict(src="game", a=a, b=b, z0=z0, z1=z1 or z0, **kw)
def C(page, a, b, z0=(1, .5, .5), z1=None, **kw): return dict(src=page, a=a, b=b, z0=z0, z1=z1 or z0, **kw)
SHOTS = [
    # Cold open: the caller's own voice over the game's cinematic art.
    C("Intro", 0.25, 1.65, (1.0, .5, .5), (1.08, .5, .45), tag="open"),
    C("Intro", 11.5, 13.1, (1.05, .5, .5), (1.12, .5, .45)),
    C("Intro", 44.2, 48.75, (1.0, .5, .55), (1.18, .62, .62)),
    C("Intro", 19.6, 23.1, (1.0, .5, .5), (1.1, .6, .45), tag="deal"),
    C("Intro", 24.6, 27.1, (1.08, .45, .45), (1.0, .5, .5)),
    # Title over the real game: Fud asleep on the break-room couch. The phone starts ringing.
    G(4.6, 9.2, (2.3, .55, .47), (2.0, .55, .47), tag="title"),
    G(13.35, 19.1, (1.9, .25, .47), (2.15, .25, .45)),             # pickup: Did the bus leave without me?
    G(18.95, 24.25, (2.3, .25, .45), (2.5, .25, .44)),            # YOU: the owner's going to burn it down
    G(25.6, 30.05, (1.45, .32, .5), (1.6, .3, .48)),              # FUD (generated)
    G(31.9, 36.5, (2.5, .25, .44), (2.6, .25, .44)),              # YOU: tell me about your Granny
    G(37.8, 45.4, (1.7, .27, .47), (2.0, .25, .45)),               # FUD (generated): she's 92...
    # Be his eyes: the code is only on the camera.
    G(79.6, 82.9, (1.35, .5, .5), (2.6, .5, .49), audio=(82.0, 87.95), tag="eyes"),
    G(88.55, 93.2, (1.25, .45, .5), (1.35, .45, .52)),            # 4 7 1 9 ... I'll punch that in
    G(98.9, 101.9, (1.7, .45, .5), (2.0, .45, .48)),              # he punches 4-7-1-9 into the keypad
    G(108.35, 112.7, (1.45, .45, .5), (1.6, .45, .5)),            # Green light and a click!
    G(134.9, 136.5, (1.5, .5, .5), (1.65, .5, .52)),              # YOU: pull the blue lever (heard "hold")
    G(149.6, 154.6, (1.35, .42, .55), (1.25, .3, .48)),           # he pulls it; the shutter rises
    # Keep him hidden.
    G(173.85, 176.45, (1.0, .5, .5), tag="hide"),
    G(176.95, 180.6, (1.0, .5, .5)),           # YOU: hide behind the kettle
    G(181.4, 183.2, (1.0, .5, .5)),
    G(217.7, 221.2, (1.0, .5, .5)),          # Grubb is in the room
    G(242.85, 247.4, (1.12, .45, .5), (1.25, .5, .55)),           # radio, blackout
    G(248.95, 251.95, (1.25, .5, .55), (1.35, .52, .58)),         # YOU: I can see you. Go through the shutter.
    # Earn his trust.
    G(274.9, 276.85, (1.7, .45, .45), (1.9, .45, .44), tag="trust"),   # YOU: turn on the main breaker (after the Overseer's hint)
    G(277.9, 282.65, (2.0, .45, .44), (2.35, .45, .43)),          # FUD (generated): I'd get in big trouble...
    G(283.95, 286.7, (1.25, .47, .45), (1.3, .47, .45)),          # YOU: you won't get in trouble (camera 4-1)
    G(281.0, 283.25, (2.45, .45, .43), (2.6, .45, .43), audio=(287.75, 290.0)),  # Okay. I trust you. (he is on camera 4-2)
    G(296.4, 299.4, (1.35, .48, .4), (1.2, .48, .45)),            # lights
    G(304.55, 308.6, (1.2, .5, .5), (1.3, .5, .5)),               # Ka-chunk!
    G(373.15, 376.6, (1.0, .5, .5), tag="done"),
    # The game's own ending.
    C("Ending_Win", 9.4, 12.6, (1.05, .5, .5), (1.0, .5, .5), tag="win"),
    C("Ending_Win", 17.3, 21.0, (1.0, .5, .4), (1.12, .5, .35)),
    C("Ending_Win", 31.9, 36.4, (1.0, .5, .5), (1.12, .6, .45), tag="free"),
    dict(src="card", a=0, b=5.2, tag="card"),
]

def length(s):
    a, b = s.get("audio", (s["a"], s["b"]))
    return round((b - a) * FPS) / FPS

starts, t = [], 0.0
for s in SHOTS:
    starts.append(t); t += length(s)
TOTAL = t
def out_time(src_t):
    """Output time of a capture-clock moment, if it is in the film."""
    for s, at in zip(SHOTS, starts):
        if s["src"] != "game": continue
        a, b = s.get("audio", (s["a"], s["b"]))
        if a <= src_t < b: return at + src_t - a
def tagged(tag): return starts[[s.get("tag") for s in SHOTS].index(tag)]
print(f"{len(SHOTS)} shots, {TOTAL:.1f} s")
if "--timeline" in sys.argv:
    for s_, at in zip(SHOTS, starts): print(f"{at:7.2f} {length(s_):5.2f} {s_['src']:10} {s_['a']:7.2f} {s_.get('tag') or ''}")
    sys.exit()

# ── Pictures ──────────────────────────────────────────────────────────────────
frames = sorted(int(p.stem) for p in RUN.glob("*.jpg") if p.stem.isdigit())
def game_frame(t):
    i = bisect.bisect_left(frames, t * 1000)
    k = min(frames[max(i - 1, 0):i + 1], key=lambda f: abs(f - t * 1000))
    return RUN / f"{k:08}.jpg"
def ease(x): return x * x * (3 - 2 * x)
HUD_TOP, HUD_RIGHT, HUD_PANEL = 0.168, 0.815, 0.345   # camera label and hint; timer and pockets panel
def clean(z, cx, cy):
    """Show the game's whole HUD, or none of it: a crop never slices the camera label or the timer."""
    if z < 1.1: return 1.0, .5, .5
    z = max(z, 1.18)
    hw, hh = .5 / z, .5 / z
    cy = max(cy, HUD_TOP + hh)
    if cy - hh < HUD_PANEL: cx = min(cx, HUD_RIGHT - hw)
    return z, min(max(cx, hw), 1 - hw), min(cy, 1 - hh)
def crop(img, z, cx, cy, hud=False):
    if hud: z, cx, cy = clean(z, cx, cy)
    h, w = img.shape[:2]
    cw, ch = w / z, h / z
    x0 = min(max(cx * w - cw / 2, 0), w - cw); y0 = min(max(cy * h - ch / 2, 0), h - ch)
    # Sub-pixel crop via an affine warp keeps slow push-ins smooth.
    m = np.float32([[W / cw, 0, -x0 * W / cw], [0, H / ch, -y0 * H / ch]])
    return cv2.warpAffine(img, m, (W, H), flags=cv2.INTER_AREA if cw > W else cv2.INTER_LANCZOS4, borderMode=cv2.BORDER_REPLICATE)
def card_frame():
    cover = cv2.imread("Itch/Simpleminded-Cover.png")
    img = np.full((H, W, 3), (16, 16, 14), np.uint8)
    ch = 1000; cw = round(cover.shape[1] * ch / cover.shape[0])
    img[40:40 + ch, 60:60 + cw] = cv2.resize(cover, (cw, ch), interpolation=cv2.INTER_AREA)
    return img
CARD = None
def picture(s, i, n):
    global CARD
    x = ease(i / max(1, n - 1))
    z = [s["z0"][k] + (s["z1"][k] - s["z0"][k]) * x for k in range(3)] if s["src"] != "card" else None
    if s["src"] == "card":
        if CARD is None: CARD = card_frame()
        return CARD
    t = s["a"] + (s["b"] - s["a"]) * i / n
    if s["src"] == "game":
        return crop(cv2.imread(str(game_frame(t))), *z, hud=True)
    if True:
        path = WORK / "cine" / s["src"] / f"{round(t * FPS)}.jpg"
        img = cv2.imread(str(path))
        if img is None: raise FileNotFoundError(path)
    return crop(img, *z)

# ── Text (ASS) ────────────────────────────────────────────────────────────────
def stamp(t):
    c = max(0, round(t * 100)); return f"{c // 360000}:{c // 6000 % 60:02}:{c // 100 % 60:02}.{c % 100:02}"
ass = ["""[Script Info]
ScriptType: v4.00+
PlayResX: 1920
PlayResY: 1080
WrapStyle: 0
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Cap,Barlow,56,&H00FFFFFF,&H00FFFFFF,&H00000000,&H90000000,-1,0,0,0,100,100,0,0,1,3,2,2,180,180,64,1
Style: Who,VT323,40,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,0,0,0,0,100,100,3,0,1,2,0,2,0,0,0,1
Style: Chip,Barlow Condensed Medium,42,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,0,0,0,0,100,100,2,0,1,0,0,7,0,0,0,1
Style: Big,Creepster,150,&H00E9F6FF,&H00FFFFFF,&H00101030,&H80000000,0,0,0,0,100,100,4,0,1,6,6,5,0,0,0,1
Style: Mono,VT323,44,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,0,0,0,0,100,100,1,0,1,2,0,5,0,0,0,1
[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text"""]
srt = []
def ev(a, b, style, text, layer=1): ass.append(f"Dialogue: {layer},{stamp(a)},{stamp(b)},{style},,0,0,0,,{text}")
def box(a, b, x, y, w, h, colour, alpha="00", extra=""):
    ev(a, b, "Chip", rf"{{\an7\pos({x},{y})\p1\bord0\shad0\c&H{colour}&\alpha&H{alpha}&{extra}}}m 0 0 l {w} 0 {w} {h} 0 {h}", 0)
COLOUR = {"YOU": "5CD3FF", "FUD": "9BF0B8", "THE OVERSEER": "4A6BFF"}      # BGR: gold, mint, demon red
def caption(a, b, who, text, heard=None):
    a, b = max(a, 0), min(b, TOTAL)
    if b - a < 0.25: return
    name = "OVERSEER" if who == "THE OVERSEER" else who
    ev(a, b, "Cap", rf"{{\fad(90,120)\q0}}{{\fnVT323\fs46\c&H{COLOUR[who]}&}}{name}  {{\fnBarlow\fs56\c&HFFFFFF&}}{text}")
    srt.append((a, b, f"{name}: {text}"))
    if heard:
        ev(a + 0.35, b, "Mono", rf"{{\an2\pos(960,1074)\fad(120,120)\c&HB0B0B0&\fs34}}speech-to-text heard: “{heard}”")
def chip(a, b, lines, y=96):
    """A feature note, top centre, under the game's own camera label."""
    width = max(len(l) for l in lines) * 19 + 60
    x = 960 - width // 2
    box(a, b, x, y, width, 22 + 48 * len(lines), "100C0A", "28", r"\fad(150,200)")
    box(a, b, x, y, 6, 22 + 48 * len(lines), "5CD3FF", "00", r"\fad(150,200)")
    for k, l in enumerate(lines):
        ev(a, b, "Chip", rf"{{\an7\pos({x + 28},{y + 12 + 48 * k})\fad(150,200)}}{l}", 2)
def slam(a, text, d=1.5, y=540, size=150):
    ev(a, a + d, "Big", rf"{{\pos(960,{y})\fs{size}\fad(0,250)\t(0,120,\fscx112\fscy112)\t(120,260,\fscx100\fscy100)}}{text}", 3)

# A dark band at the bottom keeps captions readable and hides the game's own small subtitles.
for s, at in zip(SHOTS, starts):
    if s["src"] == "game":
        ev(at, at + length(s), "Chip", r"{\an7\pos(0,872)\p1\bord0\shad0\c&H000000&\alpha&H0A&}m 0 0 l 1920 0 1920 208 0 208", 0)
        ev(at, at + length(s), "Chip", r"{\an7\pos(0,826)\p1\bord0\shad0\c&H000000&\alpha&H30&}m 0 0 l 1920 0 1920 46 0 46", 0)

# Dialogue, wherever it survives the cut.
for who, a, b, text, hrd in lines:
    if text.startswith("Press C"): continue
    oa = next((out_time(t) for t in np.arange(a, b, 0.05) if out_time(t) is not None), None)
    if oa is None: continue
    ob = max((out_time(t) for t in np.arange(a, b, 0.05) if out_time(t) is not None))
    if out_time(a + 0.1) is None and ob - oa < 1.0: continue   # only its tail clips into a shot: no caption
    caption(oa, ob + 0.15, who, text, hrd if who == "YOU" else None)

# Narration in the cold open (not in the game).
NARR = [("open", tagged("open") + 0.3), ("deal", tagged("deal") + 0.15)]
for name, at in NARR:
    d = len(load(REEL / "Voice" / f"{name}.wav")) / SR
    caption(at, at + d, "YOU", said(name))

# Title, act slams and feature notes.
title = tagged("title")
ev(title + 0.15, title + 3.6, "Big", r"{\pos(960,470)\fs190\fad(0,300)\t(0,160,\fscx108\fscy108)\t(160,400,\fscx100\fscy100)}SIMPLEMINDED", 3)
ev(title + 0.6, title + 3.6, "Mono", r"{\pos(960,600)\fs52\fsp6\fad(200,300)\c&H5CD3FF&}YOUR VOICE IS HIS ONLY WAY OUT", 3)
slam(tagged("eyes") + 0.1, "BE HIS EYES.", 1.6)
slam(tagged("hide") + 0.05, "KEEP HIM HIDDEN.", 1.6)
slam(tagged("trust") + 0.05, "EARN HIS TRUST.", 1.6)
fire = out_time(callers[0][1] + 0.2)
chip(fire, fire + 4.2, ["Just talk. Tryll Engine hears you on your own PC", "(Silero VAD + Parakeet speech-to-text)."])
reply = out_time(fud[1][0] + 0.1)
chip(reply, reply + 4.2, ["Fud thinks and talks back live: a local Qwen 3.5 9B", "through Tryll Engine, voiced by Pocket TTS."])
granny = out_time(fud[2][0] + 1.0)
chip(granny, granny + 5.0, ["Unscripted: his answers are generated on the spot."])
trouble = out_time(278.4)
chip(trouble, trouble + 4.4, ["He can refuse. He remembers how you treat him."])
done = tagged("done")
chip(done + 0.2, done + 3.2, ["One real, unbroken playthrough (6:17), cut down to two minutes."], y=330)
free = tagged("free")
d2 = len(load("SourceArt/Cinematics/audio/overseer/Win_2.wav")) / SR
caption(free + 0.1, free + 0.1 + d2,   # Win_2 is in the cinematic's own mix at 32.0 s
        "THE OVERSEER", "Fud's safe. You're free. Turn around.")
card = tagged("card")
for k, (txt, style) in enumerate([
        (r"{\fnCreepster\fs96\c&HE9F6FF&}TALK HIM OUT.", ""),
        (r"{\fnCreepster\fs96\c&HE9F6FF&}GET OUT OF HELL.", ""),
        (r"{\fnBarlow\fs46\c&H5CD3FF&}Made with Tryll Engine", ""),
        (r"{\fnVT323\fs44\fsp2}FREE ON ITCH.IO  ·  WINDOWS", ""),
        (r"{\fnVT323\fs40\fsp2\c&HB0B0B0&}TRYLL AI COMPANION JAM", ""),
        (r"{\fnVT323\fs40\fsp2\c&HB0B0B0&}A GAME BY COEURNIX", "")]):
    ev(card + 0.2 + 0.25 * k, TOTAL, "Chip", rf"{{\an5\pos(1630,{[300, 410, 560, 650, 730, 790][k]})\fad(200,0)}}{txt}", 3)

(WORK / "film.ass").write_text("\n".join(ass) + "\n", encoding="utf-8-sig")
with open(OUT.with_suffix(".en.srt"), "w", encoding="utf8") as f:
    for n, (a, b, text) in enumerate(sorted(srt), 1):
        st = lambda t: f"{int(t // 3600):02}:{int(t // 60 % 60):02}:{int(t % 60):02},{round(t % 1 * 1000) % 1000:03}"
        f.write(f"{n}\n{st(a)} --> {st(b)}\n{text}\n\n")

# ── Sound ─────────────────────────────────────────────────────────────────────
N = round(TOTAL * SR) + SR
dialog = np.zeros((N, 2), np.float32)      # game bus + caller: drives the music ducking
fx = np.zeros((N, 2), np.float32)
music_bed = np.zeros((N, 2), np.float32)
game = load(RUN / "Game.wav")
src = np.zeros((round(400 * SR), 2), np.float32)
off = round(-LAG * SR)
src[off:off + len(game)] = game[:len(src) - off]
# Re-voice: Pocket TTS read the sentence-initial "Lives" as in "nine lives". The game's TTS is deterministic, so the
# line as spoken in the game (same text, same voice, -smttsfile) is removed and the same line spelled "Livz" goes in.
def revoice(old_path, new_path, game_t, taps=48):
    old, new = load(old_path)[:, 0], load(new_path)[:, 0]
    i = round((game_t - LAG) * SR)
    for ch in range(2):
        y = src[i - taps:i + len(old), ch].astype(np.float64)
        X = np.stack([np.concatenate([np.zeros(k), old[:len(old) - k]]) for k in range(taps)], 1)   # FIR: room/bus colour
        h = np.linalg.lstsq(X, y[taps:], rcond=None)[0]
        src[i:i + len(old), ch] -= (X @ h).astype(np.float32)
        src[i:i + len(new), ch] += np.convolve(new, h)[:len(new)].astype(np.float32)
revoice(REEL / "Voice" / "fud_granny_ingame.wav", REEL / "Voice" / "fud_granny_livz.wav", 35.68)
fud_rms = np.sqrt(np.mean(np.concatenate([src[round(a * SR):round(b * SR)] for a, b, _ in fud]) ** 2))
voice_gain = None
def caller_take(name):
    global voice_gain
    v = load(REEL / "Voice" / f"{name}.wav", "highpass=f=90,acompressor=threshold=-20dB:ratio=2.5:attack=8:release=120:makeup=2")
    if voice_gain is None:
        voice_gain = fud_rms * db(1.5) / np.sqrt(np.mean(v[np.abs(v[:, 0]) > 0.01] ** 2))
    return v * voice_gain
for name, t, *_ in callers:
    v = caller_take(name); i = round((t + 0.0) * SR)
    src[i:i + len(v)] += v
def put(track, t, x, gain=0.0):
    i = round(t * SR); x = x[:max(0, len(track) - i)]
    track[i:i + len(x)] += x * db(gain)
def edge(x, a=0.012, b=0.03):
    x = x.copy(); na, nb = int(a * SR), int(b * SR)
    x[:na] *= np.linspace(0, 1, na)[:, None]; x[-nb:] *= np.linspace(1, 0, nb)[:, None]; return x
win_mix = load("SourceArt/Audio/Cinematics/Ending_Win_Mix.wav")
for s, at in zip(SHOTS, starts):
    n = round(length(s) * SR)
    if s["src"] == "game":
        a = s.get("audio", (s["a"], s["b"]))[0]
        put(dialog, at, edge(src[round(a * SR):round(a * SR) + n]))
    elif s["src"] == "Ending_Win":
        put(music_bed, at, edge(win_mix[round(s["a"] * SR):round(s["a"] * SR) + n], .05, .08), 0 if s.get("tag") == "free" else -3)
for name, at in NARR:
    put(dialog, at, caller_take(name))
# Glue: camera-switch blips where the cut changes camera, a booth hum under the cold open, stings on the slams.
cam = load("SourceArt/Audio/SFX/SFX_CamSwitch.wav")
prev = None
for s, at in zip(SHOTS, starts):
    if s["src"] == "game" and prev == "game" and s.get("tag") not in (None,): put(fx, at - 0.04, cam, -14)
    prev = s["src"]
for tag in ("eyes", "hide", "trust"): put(fx, tagged(tag), load("SourceArt/Audio/Music/STG_TimeWarning.wav")[:int(2.2 * SR)], -12)
put(fx, title, load("SourceArt/Audio/SFX/SFX_Latch.wav"), -2)
put(fx, card, load("SourceArt/Audio/SFX/SFX_PhoneHangup.wav"), -6)
if Path(MUSIC).exists():
    score = load(MUSIC, "acompressor=threshold=-34dB:ratio=3:attack=40:release=500:knee=6")   # a trailer bed, not a concert hall
    score *= fud_rms * db(MUSIC_DB) / np.sqrt(np.mean(score[:round(tagged("win") * SR)] ** 2))
    end = tagged("win")
    score = score[:round(end * SR) + int(1.2 * SR)]
    fade = int(1.2 * SR); score[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
    put(music_bed, 0, score)
# Duck the music under every word.
def smooth(x, k):
    c = np.cumsum(np.concatenate([np.zeros(k // 2 + 1), x, np.zeros(k)]))
    return (c[k:k + len(x)] - c[:len(x)]) / k
env = np.sqrt(np.maximum(smooth(np.mean(dialog ** 2, axis=1), 2400), 0))
speaking = (env > fud_rms * 0.4).astype(np.float32)
speaking = smooth(speaking, int(0.35 * SR)) > 0.02
gain = np.where(speaking, db(-8), 1.0).astype(np.float32)
alpha_down, alpha_up = 1 / (0.08 * SR), 1 / (0.5 * SR)
g = np.empty_like(gain); cur = 1.0
for i in range(0, len(gain), 64):
    target = gain[i]; cur += (target - cur) * min(1, 64 * (alpha_down if target < cur else alpha_up)); g[i:i + 64] = cur
win_at = round(tagged("win") * SR); g[win_at:] = np.maximum(g[win_at:], db(-6))
mix = dialog + fx + music_bed * g[:, None]
mix = mix[:round(TOTAL * SR)]
wavfile.write(WORK / "mix.wav", SR, mix.astype(np.float32))
wavfile.write(WORK / "bed.wav", SR, (music_bed * g[:, None])[:round(TOTAL * SR)].astype(np.float32))
if "--audio" in sys.argv: sys.exit()

# ── Render ────────────────────────────────────────────────────────────────────
vf = "ass=Saved/ReelEdit/film.ass:fontsdir=Content/Fonts,fade=in:d=0.25,fade=out:st=%.2f:d=0.6" % (TOTAL - 0.6)
if "--proof" in sys.argv:
    probes = [float(x) for x in sys.argv[sys.argv.index("--proof") + 1:] if re.match(r"^[\d.]+$", x)] or list(np.arange(1, TOTAL, 6))
    for p in probes:
        k = max(i for i, st in enumerate(starts) if st <= p); s = SHOTS[k]
        n = round(length(s) * FPS); i = min(n - 1, round((p - starts[k]) * FPS))
        cv2.imwrite(str(WORK / "proof.png"), picture(s, i, n))
        sp.run(FF + ["-i", WORK / "proof.png", "-vf", f"setpts=PTS+{p}/TB," + vf.split(",fade")[0] + ",scale=960:540",
                     "-frames:v", "1", WORK / f"proof_{p:06.2f}.jpg"], check=True)
    sys.exit()
enc = sp.Popen(FF + ["-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-", "-i", WORK / "mix.wav",
                     "-vf", vf, "-c:v", "libx264", "-preset", "slow", "-crf", "16", "-pix_fmt", "yuv420p", "-profile:v", "high",
                     "-af", "loudnorm=I=-14:TP=-1.0:LRA=11", "-c:a", "aac", "-b:a", "256k", "-ar", "48000",
                     "-movflags", "+faststart", "-shortest", str(OUT)], stdin=sp.PIPE)
for s in SHOTS:
    n = round(length(s) * FPS)
    for i in range(n):
        enc.stdin.write(picture(s, i, n).tobytes())
enc.stdin.close(); enc.wait()
print("wrote", OUT, f"{TOTAL:.1f} s")
