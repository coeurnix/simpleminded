"""Cut the second Simpleminded gameplay film from one voiced -smreel capture with coverage angles. Run from the project root.

    python SourceArt/Jam/Reel/film2.py [--out PATH] [--proof t ...] [--audio] [--timeline] [--music PATH] [--sheet]

The capture (Saved/Reels/<run>) holds the player's screen as JPEGs named by milliseconds, Game.wav (the game's master
bus) and, in one folder per security camera, a clean 1600x900 recording of the best other angle on Fud (-smreel
coverage). Every line is placed by the log. Shots are either the real full screen, a crop that keeps clear of the
HUD, or a coverage angle colour-matched to the player's view; cuts are padded on the sound, time jumps cross-dissolve,
room changes use a CCTV signal glitch. Needs numpy, scipy, opencv and FFmpeg with libass and libx264.
"""
from pathlib import Path
from datetime import datetime
import bisect, json, re, subprocess as sp, sys
import numpy as np, cv2
from scipy.io import wavfile

RUN = Path("Saved/Reels/20261214_082728")
LOG = Path("Saved/Logs/Reel3.log")
REEL = Path("SourceArt/Jam/Reel")
WORK = Path("Saved/ReelEdit")
def arg(name, default):
    return next((sys.argv[i + 1] for i, a in enumerate(sys.argv) if a == name), default)
OUT = Path(arg("--out", "Saved/ReelEdit/v2/iter.mp4"))
OUT.parent.mkdir(parents=True, exist_ok=True)
FPS, SR, W, H = 24, 48000, 1920, 1080
LAG = -1.07          # Game.wav time = capture time + LAG (six Overseer lines, ncc 0.96-1.00)
FF = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"]
MUSIC = arg("--music", str(WORK / "score2.wav"))
MUSIC_DB = float(arg("--music-db", 4))

def load(path, filters="anull"):
    pcm = sp.check_output(FF + ["-i", str(path), "-af", filters, "-ar", str(SR), "-ac", "2", "-f", "f32le", "-"])
    return np.frombuffer(pcm, np.float32).reshape(-1, 2).copy()
def db(x): return 10 ** (x / 20)
def dur(path): return float(sp.check_output(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(path)]))

# ── What happened, from the log ────────────────────────────────────────────────
sys.path.insert(0, str(REEL))
from caller_voice import LINES
def said(name): return re.sub(r"\s+", " ", re.sub(r"\[[^\]]*\]", "", LINES[name])).strip()
callers, heard, fud, shown = [], [], [], []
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
    if (k := re.match(r"\[SUB\] YOU: (.*)", msg)): shown.append((s, k[1]))
    if (k := re.match(r"\[SUB\] FUD: (.*)", msg)):
        if cur and k[1].startswith(cur[2]): cur[1], cur[2] = s, k[1]
        else:
            cur = [s, s, k[1]]; fud.append(cur)
for c in callers:
    c.append(dur(REEL / "Voice" / (c[0] + ".wav")))
    c.append(next(h for h in heard if h[0] > c[1])[1])
CALL = {c[0]: c for c in callers}
lines = [("YOU", c[1] + 0.1, c[1] + c[2], next((x for t, x in shown if t > c[1]), said(c[0])), None) for c in callers]
lines += [("FUD", a - 0.05, b + 0.25, text, None) for a, b, text in fud]
lines = [(w, a + 1.3, b, "I trust you.", h) if t == "Okay. I trust you." else (w, a, b, t, h) for w, a, b, t, h in lines]
lines.sort(key=lambda l: l[1])

# ── The cut ───────────────────────────────────────────────────────────────────
# G: the player's screen (zoom 1 = the whole real screen with its HUD). V: a coverage camera. C: a cinematic page.
# a, b: capture clock. z0 -> z1: (zoom, centre x, centre y), eased; hold: fraction of the shot before the move starts.
# audio: capture time the sound starts at (a still picture can carry a later line). fill: (seconds into the shot,
# capture time) - from there the sound comes from elsewhere (room tone instead of an Overseer hint).
# xf: cross-dissolve from the previous shot (seconds, overlapping). tr="static": a camera-switch glitch into the shot.
# plate: capture time of a frame without the game's own subtitles; that patch is laid over them (full screen only).
def G(a, b, z0=(1, .5, .5), z1=None, **kw): return dict(src="game", a=a, b=b, z0=z0, z1=z1 or z0, **kw)
def V(cam, a, b, z0=(1, .5, .5), z1=None, **kw): return dict(src=cam, a=a, b=b, z0=z0, z1=z1 or z0, **kw)
def C(page, a, b, z0=(1, .5, .5), z1=None, **kw): return dict(src=page, a=a, b=b, z0=z0, z1=z1 or z0, **kw)
SHOTS = [
    # Cold open: you ask, he pushes back, you reassure him, he decides. One unbroken exchange.
    G(274.0, 284.0, (2.05, .42, .46), (2.25, .42, .46), tag="cold"),
    V("s4_cam2", 283.75, 289.5, (2.0, .44, .45), (2.1, .44, .45), xf=0.25),
    # Premise over the game's own intro art.
    C("Intro", 0.25, 2.2, (1.0, .5, .5), (1.1, .5, .45), tr="static", tag="open"),
    C("Intro", 11.5, 13.8, (1.05, .5, .5), (1.14, .5, .45), xf=0.35),
    C("Intro", 44.2, 46.5, (1.0, .5, .5), (1.12, .45, .62), xf=0.35),
    C("Intro", 19.5, 22.3, (1.0, .5, .5), (1.1, .6, .45), xf=0.35, tag="deal"),
    C("Intro", 24.5, 26.8, (1.02, .5, .5), (1.1, .55, .45), xf=0.35),
    # Title on the real Fud asleep on the break-room couch.
    G(3.2, 5.6, (2.25, .56, .47), (2.0, .56, .47), xf=0.5, audio=9.0, tag="title"),
    # The call: the real game, the player's voice going in, Fud's live answer coming out.
    G(18.0, 28.3, (1, .5, .5), (1.95, .27, .44), hold=0.75, plate=11.0, tr="static", tag="hook"),
    # The code is only on the cameras.
    G(74.4, 80.8, (1, .5, .5), (2.7, .52, .47), hold=0.28, audio=78.4, tr="static", plate=74.0, tag="board"),
    G(92.4, 97.5, audio=85.8, tag="keypad"),
    # Keep him hidden.
    G(175.2, 179.2, plate=165.3, tr="static", tag="hide"),
    V("s3_cam2", 179.7, 183.3, (1.15, .5, .55), (1.3, .6, .5)),
    V("s3_cam2", 216.4, 219.9, (1.3, .6, .5), (1.4, .64, .48), xf=0.6, tag="grubb"),
    V("s3_cam2", 229.0, 232.6, (1.4, .64, .48), (1.25, .62, .5), xf=0.6, tag="drop"),
    # Be his eyes: the lights are out and only you can see.
    G(241.5, 246.4, plate=241.0, tr="static", tag="dark"),
    V("s3_cam2", 247.9, 254.0, (1.05, .5, .5), (1.15, .55, .5)),
    V("s3_cam2", 258.8, 262.4, (1.15, .62, .5), (1.3, .72, .5), xf=0.5),
    # The trust pays off: he throws the breaker.
    G(295.3, 298.1, tr="static", tag="lights"),
    # Last step: you tell him to turn the sprinkler wheel; he does, and reports in.
    G(363.0, 366.8, (2.0, .3, .47), (2.15, .29, .47), audio=349.9, xf=0.5, tag="wheel"),
    V("s4_cam2", 372.2, 377.9, (1.25, .45, .45), (1.4, .45, .45), xf=0.4, tag="done"),
    # The game's own ending, only a glimpse.
    C("Ending_Win", 9.4, 12.6, (1.05, .5, .5), (1.0, .5, .5), tr="static", tag="win"),
    dict(src="card", a=0, b=8.0, z0=None, z1=None, xf=0.5, tag="card"),
]
for s in SHOTS: s.setdefault("xf", 0.0)
def length(s): return round((s["b"] - s["a"]) * FPS) / FPS
starts, t = [], 0.0
for s in SHOTS:
    t -= s["xf"]; starts.append(t); t += length(s)
TOTAL = t
def tagged(tag): return starts[[s.get("tag") for s in SHOTS].index(tag)]
def out_time(src_t, video=False):
    """Output time where a capture-clock moment is heard (or seen), if it is in the film."""
    for s, at in zip(SHOTS, starts):
        if s["src"] in ("card",) or s["src"] in CINE: continue
        a = s["a"] if video else s.get("audio", s["a"])
        if s.get("fill") and not video and src_t >= a + s["fill"][0]: continue
        if a <= src_t < a + length(s): return at + src_t - a
CINE = {"Intro", "Ending_Win"}
CINE_LAST = {}
print(f"{len(SHOTS)} shots, {TOTAL:.1f} s")
if "--timeline" in sys.argv:
    for s_, at in zip(SHOTS, starts): print(f"{at:7.2f} {length(s_):5.2f} {s_['src']:10} {s_['a']:7.2f} {s_.get('tag') or ''}")
    sys.exit()

# ── Pictures ──────────────────────────────────────────────────────────────────
def feed(name):
    d = RUN if name == "game" else RUN / name
    return d, sorted(int(p.stem) for p in d.glob("*.jpg") if p.stem.isdigit())
FEEDS = {}
def frame_path(name, t):
    if name not in FEEDS: FEEDS[name] = feed(name)
    d, fs = FEEDS[name]
    i = bisect.bisect_left(fs, t * 1000)
    k = min(fs[max(i - 1, 0):i + 1], key=lambda f: abs(f - t * 1000))
    return d / f"{k:08}.jpg"
def ease(x): return x * x * (3 - 2 * x)
HUD_TOP, HUD_RIGHT, HUD_PANEL, SUBS_TOP = 0.168, 0.815, 0.345, 0.745
def clean(z, cx, cy):
    """A crop of the player's screen never slices the HUD: it sits below the camera label, left of the timer
    panel and above the game's subtitles, or it is the whole screen."""
    hh = .5 / z
    z = max(z, 1 / (SUBS_TOP - HUD_TOP)); hw = hh = .5 / z
    cy = min(max(cy, HUD_TOP + hh), SUBS_TOP - hh)
    if cy - hh < HUD_PANEL: cx = min(cx, HUD_RIGHT - hw)
    return z, min(max(cx, hw), 1 - hw), cy
def crop(img, z, cx, cy):
    h, w = img.shape[:2]
    cw, ch = w / z, h / z
    x0 = min(max(cx * w - cw / 2, 0), w - cw); y0 = min(max(cy * h - ch / 2, 0), h - ch)
    m = np.float32([[W / cw, 0, -x0 * W / cw], [0, H / ch, -y0 * H / ch]])
    return cv2.warpAffine(img, m, (W, H), flags=cv2.INTER_AREA if cw > W else cv2.INTER_LANCZOS4, borderMode=cv2.BORDER_REPLICATE)

# Coverage cameras render without the player's camera grade: match each one to the player's view of the same room.
GRADE_FILE = WORK / "grade2.json"
def grade_for(cam):
    grades = json.loads(GRADE_FILE.read_text()) if GRADE_FILE.exists() else {}
    if cam in grades: return grades[cam]
    d, fs = feed(cam)
    picks = fs[len(fs) // 8::max(1, len(fs) // 10)][:8]
    A, B = [], []
    for f in picks:
        c = cv2.cvtColor(cv2.imread(str(d / f"{f:08}.jpg")), cv2.COLOR_BGR2LAB).reshape(-1, 3)
        g = cv2.imread(str(frame_path("game", f / 1000)))
        h, w = g.shape[:2]
        g = cv2.cvtColor(g[int(h * .17):int(h * .74), int(w * .03):int(w * .8)], cv2.COLOR_BGR2LAB).reshape(-1, 3)
        A.append(c[::7]); B.append(g[::7])
    A, B = np.concatenate(A).astype(np.float32), np.concatenate(B).astype(np.float32)
    grades[cam] = [A.mean(0).tolist(), A.std(0).tolist(), B.mean(0).tolist(), B.std(0).tolist()]
    GRADE_FILE.write_text(json.dumps(grades))
    return grades[cam]
def regrade(img, cam):
    ma, sa, mb, sb = (np.float32(v) for v in grade_for(cam))
    lab = cv2.cvtColor(img, cv2.COLOR_BGR2LAB).astype(np.float32)
    k = np.clip(sb / np.maximum(sa, 1), 0.7, 1.4)
    lab = (lab - ma) * k + mb
    return cv2.cvtColor(np.clip(lab, 0, 255).astype(np.uint8), cv2.COLOR_LAB2BGR)
VIGNETTE = None
def vignette(img):
    global VIGNETTE
    if VIGNETTE is None:
        y, x = np.ogrid[:H, :W]; r = np.sqrt(((x - W / 2) / (W / 2)) ** 2 + ((y - H / 2) / (H / 2)) ** 2)
        VIGNETTE = np.clip(1.08 - 0.28 * r ** 2, 0.62, 1)[..., None].astype(np.float32)
    return (img.astype(np.float32) * VIGNETTE).astype(np.uint8)

# The game's subtitles (on the full screen) are covered with the same patch of the room from a frame of the same camera
# without them. Only the subtitle boxes themselves are replaced: found as wide, short regions that differ from the plate.
SUB_BAND = (0.10, 0.70, 0.90, 0.93)
PLATES = {}
def deplate(img, plate_t):
    if plate_t not in PLATES: PLATES[plate_t] = cv2.imread(str(frame_path("game", plate_t)))
    plate = PLATES[plate_t]
    h, w = img.shape[:2]
    x0, y0, x1, y1 = int(SUB_BAND[0] * w), int(SUB_BAND[1] * h), int(SUB_BAND[2] * w), int(SUB_BAND[3] * h)
    a, b = img[y0:y1, x0:x1].astype(np.int16), plate[y0:y1, x0:x1].astype(np.int16)
    diff = (np.abs(a - b).max(2) > 28).astype(np.uint8)
    diff = cv2.morphologyEx(diff, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_RECT, (61, 15)))
    n, lab, stats, _ = cv2.connectedComponentsWithStats(diff)
    mask = np.zeros((h, w), np.float32)
    for k in range(1, n):
        x, y, bw, bh, area = stats[k]
        if bw >= 0.045 * w and 0.02 * h <= bh <= 0.17 * h and area >= 0.55 * bw * bh:
            mask[y0 + y - 6:y0 + y + bh + 6, x0 + x - 8:x0 + x + bw + 8] = 1
    if not mask.any(): return img
    mask = cv2.GaussianBlur(mask, (0, 0), 3)[..., None]
    return (img * (1 - mask) + plate * mask).astype(np.uint8)

def card_frame():
    cover = cv2.imread("Itch/Simpleminded-Cover.png")
    img = np.full((H, W, 3), (16, 16, 14), np.uint8)
    ch = 1000; cw = round(cover.shape[1] * ch / cover.shape[0])
    ch = 880; cw = round(cover.shape[1] * ch / cover.shape[0])
    img[100:100 + ch, 60:60 + cw] = cv2.resize(cover, (cw, ch), interpolation=cv2.INTER_AREA)
    return img
CARD = None
def picture(s, i, n):
    global CARD
    if s["src"] == "card":
        if CARD is None: CARD = card_frame()
        return CARD
    hold = s.get("hold", 0.0)
    x = ease(min(1, max(0, (i / max(1, n - 1) - hold) / (1 - hold))))
    z, cx, cy = [s["z0"][k] + (s["z1"][k] - s["z0"][k]) * x for k in range(3)]
    t = s["a"] + (s["b"] - s["a"]) * i / n
    if s["src"] == "game":
        img = cv2.imread(str(frame_path("game", t)))
        if s["z0"][0] <= 1.001 and s["z1"][0] > 1.001:
            # The full real screen, then a dissolve in to a clean close-up (a zoom would drag HUD fragments).
            full = deplate(img, s["plate"]) if s.get("plate") is not None else img
            zc, cxc, cyc = clean(*s["z1"])
            f = i / max(1, n - 1)
            w = ease(min(1, max(0, (f - hold) * n / (0.6 * FPS))))
            close = crop(img, zc * (1 + 0.06 * max(0, f - hold) / (1 - hold)), cxc, cyc) if w > 0 else None
            if w <= 0: return crop(full, 1, .5, .5)
            return close if w >= 1 else cv2.addWeighted(crop(full, 1, .5, .5), 1 - w, close, w, 0)
        if s.get("plate") is not None and z < 1.6: img = deplate(img, s["plate"])
        if z > 1.001: z, cx, cy = clean(z, cx, cy)
        return crop(img, z, cx, cy)
    if s["src"] in CINE:
        d = WORK / "cine" / s["src"]
        if s["src"] not in CINE_LAST: CINE_LAST[s["src"]] = max(int(q.stem) for q in d.glob("*.jpg"))
        img = cv2.imread(str(d / f"{min(round(t * FPS), CINE_LAST[s['src']])}.jpg"))
        return crop(img, z, cx, cy)
    img = cv2.imread(str(frame_path(s["src"], t)))
    return vignette(crop(regrade(img, s["src"]), z, cx, cy))

RNG = np.random.default_rng(7)
def glitch(img, k):
    """Frame k (0..5) of a security-camera signal switching over: torn rows, snow, roll; strongest first."""
    a = [0.75, 0.55, 0.35, 0.2, 0.1, 0.04][k]
    out = img.copy()
    rows = RNG.integers(0, H, 14)
    for r in rows:
        h = int(RNG.integers(6, 40)); dx = int(RNG.normal(0, 90 * a))
        out[r:r + h] = np.roll(out[r:r + h], dx, axis=1)
    roll = int(a * RNG.integers(-60, 60)); out = np.roll(out, roll, axis=0)
    snow = RNG.integers(0, 255, (H // 3, W // 3), np.uint8)
    snow = cv2.resize(snow, (W, H), interpolation=cv2.INTER_NEAREST)[..., None]
    gray = cv2.cvtColor(out, cv2.COLOR_BGR2GRAY)[..., None]
    out = (out * (1 - 0.6 * a) + gray * 0.6 * a * 0.9).astype(np.float32)
    out = out * (1 - 0.55 * a) + snow * 0.55 * a
    return np.clip(out, 0, 255).astype(np.uint8)

def frame_at(t):
    """The picture at output time t: one shot, or two while they dissolve."""
    act = [(k, s, at) for k, (s, at) in enumerate(zip(SHOTS, starts)) if at - 1e-6 <= t < at + length(s)]
    imgs = []
    for k, s, at in act:
        n = round(length(s) * FPS); i = min(n - 1, round((t - at) * FPS))
        img = picture(s, i, n)
        if s.get("tr") == "static" and i < 6: img = glitch(img, i)
        nxt = SHOTS[k + 1] if k + 1 < len(SHOTS) else None
        if nxt and nxt.get("tr") == "static" and n - i <= 2: img = glitch(img, 4 - (n - i))
        imgs.append((s, at, img))
    if len(imgs) == 1: return imgs[0][2]
    (s0, a0, i0), (s1, a1, i1) = imgs[0], imgs[-1]
    w = ease((t - a1) / max(s1["xf"], 1e-3))
    return cv2.addWeighted(i0, 1 - w, i1, w, 0)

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
Style: Cap,Barlow,60,&H00FFFFFF,&H00FFFFFF,&H28100C0A,&H28100C0A,-1,0,0,0,100,100,0,0,3,14,0,2,200,200,118,1
Style: Chip,Barlow Condensed Medium,50,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,0,0,0,0,100,100,1,0,1,0,0,7,0,0,0,1
Style: Big,Creepster,160,&H00E9F6FF,&H00FFFFFF,&H00101030,&H80000000,0,0,0,0,100,100,4,0,1,6,6,5,0,0,0,1
Style: Mono,VT323,46,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,0,0,0,0,100,100,1,0,1,2,0,5,0,0,0,1
[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text"""]
srt = []
def ev(a, b, style, text, layer=1): ass.append(f"Dialogue: {layer},{stamp(a)},{stamp(b)},{style},,0,0,0,,{text}")
def box(a, b, x, y, w, h, colour, alpha="00", extra=""):
    ev(a, b, "Chip", rf"{{\an7\pos({x},{y})\p1\bord0\shad0\c&H{colour}&\alpha&H{alpha}&{extra}}}m 0 0 l {w} 0 {w} {h} 0 {h}", 0)
COLOUR = {"YOU": "5CD3FF", "FUD": "9BF0B8"}      # BGR: gold, mint
def caption(a, b, who, text, heard=None):
    a, b = max(a, 0), min(b, TOTAL)
    if b - a < 0.3: return
    top = rf"{{\fnVT323\fs70\c&HF0F0F0&\b0}}game heard: “{heard}”\N" if heard else ""
    ev(a, b, "Cap", rf"{{\fad(90,140)\q0}}{top}{{\fnVT323\fs52\c&H{COLOUR[who]}&\b0}}{who}  {{\fnBarlow\fs60\c&HFFFFFF&\b1}}{text}")
    srt.append((a, b, f"{who}: {text}"))
def chip(a, b, text, y=205):
    """A feature note, top centre, under the game's own camera label."""
    width = int(len(text) * 27) + 80
    x = 960 - width // 2
    box(a, b, x, y, width, 88, "100C0A", "20", r"\fad(150,200)")
    box(a, b, x, y, 8, 88, "5CD3FF", "00", r"\fad(150,200)")
    ev(a, b, "Chip", rf"{{\an7\pos({x + 38},{y + 12})\fad(150,200)\fs60}}{text}", 2)
def slam(a, text, d=1.6, y=470, size=160):
    ev(a, a + d, "Big", rf"{{\pos(960,{y})\fs{size}\fad(0,250)\t(0,120,\fscx112\fscy112)\t(120,260,\fscx100\fscy100)}}{text}", 3)

for who, a, b, text, hrd in lines:
    oa = next((out_time(t) for t in np.arange(a, b, 0.05) if out_time(t) is not None), None)
    if oa is None: continue
    ob = max((out_time(t) for t in np.arange(a, b, 0.05) if out_time(t) is not None))
    if out_time(a + 0.1) is None and ob - oa < 1.0: continue
    caption(oa, ob + 0.45, who, text, hrd if who == "YOU" else None)
t_open = tagged("open") + 0.35
NARR = [("open", t_open), ("deal", t_open + dur(REEL / "Voice" / "open_tight.wav") + 0.3)]
for name, at in NARR:
    caption(at, at + dur(REEL / "Voice" / f"{name}_tight.wav"), "YOU", said(name))

title = tagged("title") + 0.3
ev(title, title + 2.9, "Big", r"{\pos(960,265)\fs200\fad(0,300)\t(0,160,\fscx108\fscy108)\t(160,400,\fscx100\fscy100)}SIMPLEMINDED", 3)
ev(title + 0.45, title + 2.9, "Mono", r"{\pos(960,395)\fs62\fsp6\fad(200,300)\c&H5CD3FF&}YOUR VOICE IS HIS ONLY WAY OUT", 3)
chip(0.3, 3.9, "You play by talking. Out loud.")
reply = out_time(fud[1][0] + 0.1)
chip(reply, min(reply + 3.4, tagged("board") - 0.1), "Every reply is generated live by local AI.")
slam(tagged("board") + 0.25, "READ THE CAMERAS.", 1.5)
slam((tagged("hide") + 0.15), "KEEP HIM HIDDEN.", 1.6)
slam(tagged("dark") + 0.2, "BE HIS EYES.", 1.6)
drop = tagged("drop")
chip(drop + 0.6, drop + 3.3, "Grubb's gone. And he dropped his radio...")
refuse = out_time(278.0)
chip(refuse, refuse + 3.8, "Unscripted. He can say no.")
card = tagged("card")
for k, (txt, y) in enumerate([
        (r"{\fnCreepster\fs92\c&HE9F6FF&}TALK HIM OUT.", 230),
        (r"{\fnCreepster\fs92\c&HE9F6FF&}GET OUT OF HELL.", 340),
        (r"{\fnVT323\fs80\fsp3\c&H5CD3FF&}FREE ON ITCH.IO", 500),
        (r"{\fnVT323\fs52\fsp2}WINDOWS · PLAY BY VOICE", 580),
        (r"{\fnBarlow\fs56\b1\c&HFFFFFF&}Made with Tryll Engine", 715),
        (r"{\fnVT323\fs38\fsp2\c&HB0B0B0&}TRYLL AI COMPANION JAM · BY COEURNIX", 785)]):
    ev(card + 0.4 + 0.22 * k, TOTAL, "Chip", rf"{{\an5\pos(1510,{y})\fad(200,0)}}{txt}", 3)
ev(card + 1.4, TOTAL, "Chip", r"{\an5\pos(1510,935)\fad(300,0)\fnBarlow\fs52\c&HF0F0F0&}Edited from one real playthrough.\NPlayer voice recorded; the game hears it.", 3)

(WORK / "film2.ass").write_text("\n".join(ass) + "\n", encoding="utf-8-sig")
with open(OUT.with_suffix(".en.srt"), "w", encoding="utf8") as f:
    for n, (a, b, text) in enumerate(sorted(srt), 1):
        st = lambda t: f"{int(t // 3600):02}:{int(t // 60 % 60):02}:{int(t % 60):02},{round(t % 1 * 1000) % 1000:03}"
        f.write(f"{n}\n{st(a)} --> {st(b)}\n{text}\n\n")

# ── Sound ─────────────────────────────────────────────────────────────────────
N = round(TOTAL * SR) + SR
dialog = np.zeros((N, 2), np.float32)
fx = np.zeros((N, 2), np.float32)
music_bed = np.zeros((N, 2), np.float32)
game = load(RUN / "Game.wav")
src = np.zeros((round(420 * SR), 2), np.float32)
off = round(-LAG * SR)
src[off:off + len(game)] = game[:len(src) - off]
def at_src(t): return round(t * SR)
def rebuild(a, b, line_path, tone):
    """Capture a..b holds an Overseer hint over Fud: rebuild it from room tone and the same line from the game's TTS."""
    v = load(line_path)[:, 0].astype(np.float64)
    # Find the line in the capture and its colour (the room and the bus) with a short FIR.
    seg = src[at_src(a):at_src(b), 0].astype(np.float64)
    c = np.correlate(seg[::4], v[::4], "valid"); k = int(np.argmax(np.abs(c))) * 4
    best = max(range(k - 8, k + 9), key=lambda j: abs(np.dot(seg[j:j + len(v)], v)))
    i = at_src(a) + best
    taps = 48
    tn = src[at_src(tone[0]):at_src(tone[1])]
    fill = np.concatenate([tn] * int(np.ceil((b - a) / (tone[1] - tone[0]) + 1)))[:at_src(b) - at_src(a)]
    for ch in range(2):
        y = src[i - taps:i + len(v), ch].astype(np.float64)
        X = np.stack([np.concatenate([np.zeros(j), v[:len(v) - j]]) for j in range(taps)], 1)
        h = np.linalg.lstsq(X, y[taps:], rcond=None)[0]
        line = np.convolve(v, h)[:len(v)]
        new = fill[:, ch].astype(np.float64).copy()
        new[i - at_src(a):i - at_src(a) + len(v)] += line
        ramp = int(0.08 * SR); old = src[at_src(a):at_src(b), ch].astype(np.float64)
        wgt = np.ones(len(new)); wgt[:ramp] = np.linspace(0, 1, ramp); wgt[-ramp:] = np.linspace(1, 0, ramp)
        src[at_src(a):at_src(b), ch] = (old * (1 - wgt) + new * wgt).astype(np.float32)
rebuild(265.2, 274.0, REEL / "Voice" / "fud_scared.wav", (274.0, 277.0))
def tone_over(a, b, tone):
    """Replace capture a..b with room tone from tone (a, b), with short crossfades."""
    n = at_src(b) - at_src(a); t = src[at_src(tone[0]):at_src(tone[0]) + n].copy()
    r = int(0.04 * SR); w = np.ones(n, np.float32); w[:r] = np.linspace(0, 1, r); w[-r:] = np.linspace(1, 0, r)
    src[at_src(a):at_src(b)] = src[at_src(a):at_src(b)] * (1 - w[:, None]) + t * w[:, None]
tone_over(287.0, 288.37, (286.2, 287.0)); tone_over(287.8, 288.37, (286.3, 286.87))
tone_over(372.5, 372.81, (372.15, 372.46))
tone_over(352.6, 353.7, (358.0, 359.1))
def squeeze(a, b, at):
    """Take a..b (a pause inside a line) out, and give the time back with room tone at a later quiet moment."""
    i, n, j = at_src(a), at_src(b) - at_src(a), at_src(at)
    r = int(0.04 * SR); w = np.linspace(0, 1, r)[:, None]
    head = src[i - r:i].copy()
    src[i:j - n] = src[i + n:j].copy()
    src[i - r:i] = head * (1 - w) + src[i:i + r] * w
    src[j - n:j] = src[j:j + n]
squeeze(278.95, 279.09, 282.2)
# Fud is quieter in some rooms (his voice is placed in the level): even every line out towards the median.
levels = [np.sqrt(np.mean(src[at_src(a):at_src(b)] ** 2)) for a, b, _ in fud]
ref = float(np.median(levels))
for (a, b, _), r in zip(fud, levels):
    g = float(np.clip(ref / max(r, 1e-6), db(-3), db(4.5)))
    if abs(20 * np.log10(g)) < 1: continue
    i0, i1, ramp = at_src(a - 0.15), at_src(b + 0.35), int(0.12 * SR)
    env_g = np.full(i1 - i0, g, np.float32)
    env_g[:ramp] = np.linspace(1, g, ramp); env_g[-ramp:] = np.linspace(g, 1, ramp)
    src[i0:i1] *= env_g[:, None]
    print(f"level {a:6.1f} {20 * np.log10(g):+.1f} dB")
fud_rms = np.sqrt(np.mean(np.concatenate([src[at_src(a):at_src(b)] for a, b, _ in fud]) ** 2))
voice_gain = None
def caller_take(name):
    global voice_gain
    v = load(REEL / "Voice" / f"{name}.wav", "highpass=f=90,acompressor=threshold=-20dB:ratio=2.5:attack=8:release=120:makeup=2")
    if voice_gain is None:
        voice_gain = fud_rms * db(1.5) / np.sqrt(np.mean(v[np.abs(v[:, 0]) > 0.01] ** 2))
    return v * voice_gain
for name, t, *_ in callers:
    v = caller_take(name) * db({"shutter": 3.0}.get(name, 0.0)); i = at_src(t)
    src[i:i + len(v)] += v
def put(track, t, x, gain=0.0):
    i = round(t * SR)
    if i < 0: x, i = x[-i:], 0
    x = x[:max(0, len(track) - i)]
    track[i:i + len(x)] += x * db(gain)
def fades(x, a, b):
    x = x.copy(); na, nb = max(1, int(a * SR)), max(1, int(b * SR))
    x[:na] *= np.sin(np.linspace(0, np.pi / 2, na))[:, None]; x[-nb:] *= np.cos(np.linspace(0, np.pi / 2, nb))[:, None]; return x
PAD = 0.06
win_mix = load("SourceArt/Audio/Cinematics/Ending_Win_Mix.wav")
for k, (s, at) in enumerate(zip(SHOTS, starts)):
    L = length(s)
    nxt = SHOTS[k + 1]["xf"] if k + 1 < len(SHOTS) else 0
    fi, fo = max(PAD, s["xf"]), max(PAD, nxt)
    if s["src"] in CINE or s["src"] == "card":
        if s["src"] == "Ending_Win":
            seg = win_mix[round(s["a"] * SR):round((s["a"] + L + 3.0) * SR)]
            put(music_bed, at, fades(seg, fi, 3.4), -10.5)
        continue
    a = s.get("audio", s["a"])
    pa = PAD if s["xf"] == 0 else 0
    pb = PAD if nxt == 0 else 0
    seg = src[at_src(a - pa):at_src(a + L + pb)].copy()
    if s.get("fill"):
        r, t2 = s["fill"]; j = int((r + pa) * SR); ramp = int(0.15 * SR)
        rest = src[at_src(t2):at_src(t2) + len(seg) - j + ramp]
        w = np.linspace(0, 1, ramp)[:, None]
        seg[j - ramp:j] = seg[j - ramp:j] * (1 - w) + rest[:ramp] * w
        seg[j:] = rest[ramp:ramp + len(seg) - j]
    put(dialog, at - pa, fades(seg, fi if pa == 0 else PAD, fo if pb == 0 else PAD))
for name, at in NARR:
    put(dialog, at, caller_take(name + "_tight"))
put(dialog, tagged("done") - 0.4, fades(src[at_src(358.0):at_src(359.3)], 0.3, 0.8))
# Glue: the camera-switch blip on every glitch, stings on the slams, the latch on the title, the hang-up on the card.
cam = load("SourceArt/Audio/SFX/SFX_CamSwitch.wav")
for s, at in zip(SHOTS, starts):
    if s.get("tr") == "static": put(fx, at - 0.05, cam, -8)
sting = fades(load("SourceArt/Audio/Music/STG_TimeWarning.wav")[:int(2.2 * SR)], 0.01, 0.9)
for tag in ("board", "dark"): put(fx, tagged(tag) + 0.2, sting, -21)
put(fx, (tagged("hide") + 0.15), sting, -21)
put(fx, title + 0.3, load("SourceArt/Audio/SFX/SFX_Latch.wav"), -2)
put(fx, card, load("SourceArt/Audio/SFX/SFX_PhoneHangup.wav"), -8)
if Path(MUSIC).exists():
    score = load(MUSIC, "acompressor=threshold=-34dB:ratio=3:attack=40:release=500:knee=6")
    score *= fud_rms * db(MUSIC_DB) / np.sqrt(np.mean(score[:round(tagged("win") * SR)] ** 2))
    put(music_bed, 0, score[:N])
def smooth(x, k):
    c = np.cumsum(np.concatenate([np.zeros(k // 2 + 1), x, np.zeros(k)]))
    return (c[k:k + len(x)] - c[:len(x)]) / k
env = np.sqrt(np.maximum(smooth(np.mean(dialog ** 2, axis=1), 2400), 0))
speaking = smooth((env > fud_rms * 0.4).astype(np.float32), int(0.35 * SR)) > 0.02
gain = np.where(speaking, db(-9), 1.0).astype(np.float32)
alpha_down, alpha_up = 1 / (0.08 * SR), 1 / (0.5 * SR)
g = np.empty_like(gain); cur = 1.0
for i in range(0, len(gain), 64):
    target = gain[i]; cur += (target - cur) * min(1, 64 * (alpha_down if target < cur else alpha_up)); g[i:i + 64] = cur
card_dip = np.ones(len(g), np.float32); k0 = round((tagged("card") + 0.5) * SR); ramp = SR
card_dip[k0:k0 + ramp] = np.linspace(1, db(-1.5), ramp)[:len(card_dip[k0:k0 + ramp])]; card_dip[k0 + ramp:] = db(-1.5)
mix = (dialog + fx + music_bed * (g * card_dip)[:, None])[:round(TOTAL * SR)]
wavfile.write(WORK / "mix2.wav", SR, mix.astype(np.float32))
if "--audio" in sys.argv: sys.exit()

# ── Render ────────────────────────────────────────────────────────────────────
vf = "ass=Saved/ReelEdit/film2.ass:fontsdir=Content/Fonts,fade=in:d=0.2,fade=out:st=%.2f:d=1.4" % (TOTAL - 1.4)
if "--proof" in sys.argv:
    probes = [float(x) for x in sys.argv[sys.argv.index("--proof") + 1:] if re.match(r"^[\d.]+$", x)] or list(np.arange(1, TOTAL, 4))
    tiles = []
    for p in probes:
        cv2.imwrite(str(WORK / "proof.png"), frame_at(p))
        sp.run(FF + ["-i", WORK / "proof.png", "-vf", f"setpts=PTS+{p}/TB," + vf.split(",fade")[0] + ",scale=640:360",
                     "-frames:v", "1", WORK / "proof_t.png"], check=True)
        im = cv2.imread(str(WORK / "proof_t.png")); cv2.putText(im, f"{p:.1f}", (8, 30), cv2.FONT_HERSHEY_SIMPLEX, .9, (0, 0, 255), 2)
        tiles.append(im)
    while len(tiles) % 4: tiles.append(np.zeros_like(tiles[0]))
    cv2.imwrite(str(WORK / "proof2.jpg"), np.vstack([np.hstack(tiles[i:i + 4]) for i in range(0, len(tiles), 4)]))
    sys.exit()
enc = sp.Popen(FF + ["-f", "rawvideo", "-pix_fmt", "bgr24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-", "-i", WORK / "mix2.wav",
                     "-vf", vf, "-c:v", "libx264", "-preset", "slow", "-crf", "17", "-pix_fmt", "yuv420p", "-profile:v", "high",
                     "-af", "loudnorm=I=-14:TP=-1.0:LRA=11,afade=t=out:st=%.2f:d=2.2" % (TOTAL - 2.2), "-c:a", "aac", "-b:a", "256k", "-ar", "48000",
                     "-movflags", "+faststart", "-shortest", str(OUT)], stdin=sp.PIPE)
for f in range(round(TOTAL * FPS)):
    enc.stdin.write(frame_at(f / FPS).tobytes())
enc.stdin.close(); enc.wait()
print("wrote", OUT, f"{TOTAL:.1f} s")
