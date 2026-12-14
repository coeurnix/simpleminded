"""Score voice takes without listening: Parakeet transcript (the game's own recognizer), word errors
against the script, speech length, median pitch and peak. Run from the project root with a Python
that has sherpa-onnx, librosa and numpy:  python SourceArt/Jam/Reel/judge.py Takes/*.wav [--pick]

--pick copies the best take of each line to Voice/NAME.wav and a 16 kHz mono copy to Voice/NAME.16k.wav
for the game's recorded caller.
"""
from pathlib import Path
import re, subprocess, sys
import numpy as np
import librosa, sherpa_onnx

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from caller_voice import LINES

model = next(Path("TryllStorage/models").glob("*parakeet*/**/encoder.int8.onnx")).parent
asr = sherpa_onnx.OfflineRecognizer.from_transducer(
    **{p: str(model / f"{p}.int8.onnx") for p in ("encoder", "decoder", "joiner")},
    tokens=str(model / "tokens.txt"), num_threads=6, feature_dim=128, model_type="nemo_transducer")
NUM = {"0": "zero", "1": "one", "2": "two", "3": "three", "4": "four", "5": "five", "6": "six", "7": "seven", "8": "eight", "9": "nine"}

def words(text):
    text = re.sub(r"\[[^\]]*\]|<[^>]*>", " ", text.lower())
    text = re.sub(r"\d", lambda m: " " + NUM[m[0]] + " ", text)
    return re.findall(r"[a-z']+", text)

def wer(ref, hyp):
    d = np.arange(len(hyp) + 1)
    for r in ref:
        prev, d[0] = d.copy(), d[0] + 1
        for j, h in enumerate(hyp, 1):
            d[j] = min(prev[j] + 1, d[j - 1] + 1, prev[j - 1] + (r != h))
    return d[-1] / max(1, len(ref))

def load(path, sr):
    pcm = subprocess.check_output(["ffmpeg", "-loglevel", "error", "-i", str(path), "-ac", "1", "-ar", str(sr), "-f", "f32le", "-"])
    return np.frombuffer(pcm, np.float32).copy()

def judge(path):
    x = load(path, 16000)
    s = asr.create_stream(); s.accept_waveform(16000, x); asr.decode_stream(s)
    text = s.result.text.strip()
    name = path.stem.rsplit("_", 1)[0]
    err = wer(words(LINES[name]), words(text)) if name in LINES else float("nan")
    voiced = librosa.effects.split(x, top_db=38)
    speech = (voiced[-1][1] - voiced[0][0]) / 16000 if len(voiced) else 0
    f0, ok, _ = librosa.pyin(x, fmin=60, fmax=320, sr=16000, frame_length=1024)
    pitch = float(np.nanmedian(f0[ok])) if ok.any() else 0
    return dict(path=path, name=name, text=text, err=err, speech=speech, pitch=pitch, peak=float(np.abs(x).max()), x=x, voiced=voiced)

if __name__ == "__main__":
    files = [Path(a) for a in sys.argv[1:] if not a.startswith("--")]
    rows = [judge(p) for p in files]
    for r in rows:
        print(f"{r['path'].stem:14} err={r['err']:.2f} speech={r['speech']:5.2f}s f0={r['pitch']:5.0f}Hz peak={r['peak']:.2f} | {r['text']}")
    if "--pick" in sys.argv:
        voice = here / "Voice"
        for name in sorted({r["name"] for r in rows}):
            # Exact words first, then the same man as the reference (about 92 Hz), then the tighter read.
            score = lambda r: 10 * r["err"] + 3 * abs(np.log2(max(r["pitch"], 40) / 92)) + 0.05 * r["speech"]
            takes = sorted((r for r in rows if r["name"] == name), key=score)
            best = takes[0]
            print("pick", best["path"].name, f"err={best['err']:.2f}")
            # Trim to the speech with a short lead-in and tail, as a held talk key would capture it.
            a, b = best["voiced"][0][0], best["voiced"][-1][1]
            src = best["path"]
            start, end = max(0, a / 16000 - 0.12), b / 16000 + 0.30
            subprocess.check_call(["ffmpeg", "-loglevel", "error", "-y", "-i", str(src), "-ss", f"{start:.3f}", "-to", f"{end:.3f}",
                                   "-af", "afade=in:d=0.02", str(voice / f"{name}.wav")])
            subprocess.check_call(["ffmpeg", "-loglevel", "error", "-y", "-i", str(voice / f"{name}.wav"), "-ac", "1", "-ar", "16000",
                                   "-c:a", "pcm_s16le", str(voice / f"{name}.16k.wav")])
