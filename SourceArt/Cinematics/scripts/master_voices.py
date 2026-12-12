"""Process the approved takes. FFmpeg handles gain and resampling. No pitch changes."""
import subprocess as sp
import wave
from pathlib import Path

root = Path(__file__).resolve().parents[1]
output = root.parent / "Audio" / "VO"
voice = root.parents[1] / "Content" / "Voices" / "fud"
output.mkdir(exist_ok=True)


def process(src, dest, loudness, extra=""):
    filters = f"highpass=f=64,loudnorm=I={loudness}:LRA=10:TP=-3{extra}"
    sp.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(src), "-af", filters,
            "-ar", "24000", "-ac", "1", "-c:a", "pcm_s16le", str(dest)], check=True)
    with wave.open(str(dest)) as wav:
        assert (wav.getnchannels(), wav.getframerate(), wav.getsampwidth()) == (1, 24000, 2)
        return wav.getnframes()/24000


for name in ("excited", "frightened", "nervous", "sleepy"):
    # Slightly longer breaths at the end help Pocket TTS find the sentence boundary.
    length = process(root / "audio/retakes" / (name+".wav"), voice / (name+".wav"),
                     -23 if name != "sleepy" else -25, ",apad=whole_dur=10.25")
    assert 10 <= length <= 20
for file in sorted((root / "audio/overseer").glob("*.wav")):
    if file.name.startswith(("Hint_", "Time_")):
        process(file, output / ("VO_"+file.name), -19)
