"""Cut the three films at 24 fps and master their dialogue, music and foley.
Run after render_movies.py or pass --audio to preview the mixes by themselves.
The runtime plays the last passage of MUS_Win during the climb.
"""
from pathlib import Path
import sys
import subprocess as sp
import numpy as np
from scipy.signal import butter, sosfilt
from scipy.io.wavfile import write

root = Path(__file__).resolve().parents[1]
clips = root / "renders"
music = root.parent / "Audio/Music"
sfx = root.parent / "Audio/SFX"
out = root.parents[1] / "Content/Movies"
out.mkdir(parents=True, exist_ok=True)
clips.mkdir(exist_ok=True)
rate = 48000
rng = np.random.default_rng(412)
# Shot, duration in seconds. Keep cue points in SMPlayerController.cpp in sync.
cuts = {
    "Intro": [(1, 6), (2, 5), (3, 8), (4, 8), (5, 4), (14, 4), (7, 5), (6, 10)],
    "Win": [(7, 4), (10, 5), (11, 8), (12, 8), (13, 12)],
    "Lose": [(7, 4), (10, 5), (8, 8), (9, 7), (2, 6)],
}
voices = {"Intro": [11, 19, 28, 40], "Win": [25, 32], "Lose": [17, 24]}
ffmpeg = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y"]


def read(file, voice=False):
    fx = ["-af", "highpass=f=72,loudnorm=I=-17:LRA=9:TP=-3"] if voice else []
    command = ffmpeg+["-i", str(file), *fx, "-ar", str(rate), "-ac", "2", "-f", "f32le", "-"]
    return np.frombuffer(sp.check_output(command), "<f4").reshape(-1, 2)


def time(sec):
    return np.arange(round(sec*rate), dtype=np.float32)/rate


def noise(t, low, high):
    filter = butter(3, [low, high], fs=rate, btype="bandpass", output="sos")
    sound = sosfilt(filter, rng.normal(size=len(t)))
    return sound/np.std(sound)


def mix(film, duration):
    bed = np.zeros((duration*rate, 2), np.float32)
    level = np.ones(len(bed), np.float32)
    speech = np.zeros_like(bed)

    def lay(start, signal, gain=1, pan=0, tail=.05, attack=.01, target=bed):
        offset = round(start*rate)
        samples = signal[:len(target)-offset]
        t = time(len(samples)/rate)
        ramp = np.clip(np.minimum(t/attack, (t[-1]-t)/tail), 0, 1) * gain
        if samples.ndim == 1:
            samples = samples[:, None]
        target[offset:offset+len(t)] += samples*ramp[:, None]*[1-pan, 1+pan]

    def effect(start, name, gain):
        lay(start, read(sfx / f"SFX_{name}.wav"), gain)

    def pour(start, length, pan):
        t = time(length)
        gurgle = np.zeros_like(t)
        for pos in rng.uniform(0, length-.09, int(length*90)):
            u = time(.08)
            h = rng.uniform(430, 1840)
            offset = round(pos*rate)
            gurgle[offset:offset+len(u)] += np.sin(2*np.pi*h*u*(1+1.8*u))*np.exp(-u*75)
        flow = noise(t, 240, 3700) * (.61+.1*np.cos(24*t)) + .69*gurgle
        lay(start, flow, .039, pan, .45, .24)

    def glass(start):
        t = time(1.3)
        lay(start, sum(np.sin(t*2*np.pi*f) * np.exp(-t*d) for f, d in
                       [(1253, 5), (1261, 6), (3111, 12), (4220, 14)]), .042, .18, attack=.001)
        effect(start, "Latch", .16)

    track = read(music / f"MUS_{film}.wav")
    lay(0, track[:len(bed)], .82 if film == "Intro" else .68, tail=2.1, attack=.5)
    if film == "Intro":
        for start in (0, 9, 18):
            effect(start, "HellBooth", .26)
        pour(.44, 4.66, -.12)
        glass(5.64)
        pour(6.2, 3.72, .18)
        glass(10.4)
        effect(11.1, "Step", .68)
        effect(12.12, "Step", .75)
        effect(30.72, "Latch", .72)
        effect(30.75, "FireWhoosh", .47)
        pour(35.38, 3.89, -.21)
        effect(40, "CamSwitch", .8)
        effect(47.73, "PhoneRing", .42)
    else:
        pour(.12, 3.6, .1)
        effect(3.92, "Latch", .8)
        effect(4.2, "FireWhoosh", .95)
        t = time(6 if film == "Win" else 13.25)
        fire = noise(t, 38, 198) * (.8+.2*np.sin(4*t)) + noise(t, 1800, 8000) * (rng.random(len(t)) > .996) * 2
        lay(4.31, fire, .043, tail=1.1, attack=.8)
        if film == "Win":
            effect(9, "Steam", .72)
            t = time(8.55)
            for side in (-1, 1):
                lay(9.04, noise(t, 440, 7800), .016, side, 1.5, .2)
            for start in [9.14, 10.1, 11.06, 12.02, 12.98, 13.94, 14.90]:
                t = time(1.4)
                bell = np.sin(2*np.pi*841*t) + .61*np.sin(2*np.pi*1724*t) + .32*np.sin(2*np.pi*2094*t)
                lay(start, bell*np.exp(-t*4), .065, .24, attack=.002)
            t = time(8)
            siren = np.sin(2*np.pi*np.cumsum(772+200*np.sin(t*2*np.pi/3.5))/rate)
            lay(16, siren, .023, -.36, 4, .83)
        else:
            effect(9, "FireWhoosh", .71)
            effect(17, "HellBooth", .4)
            glass(24.13)
            pour(26.5, 3.4, .12)

    for i, start in enumerate(voices[film], 1):
        line = read(root / f"audio/overseer/{film}_{i}.wav", True)
        lay(start, line, 1.26, target=speech)
        a = int((start-.42)*rate)
        b = min(start*rate+len(line)+rate, len(level))
        t = time((b-a)/rate)
        level[a:b] = np.minimum(level[a:b], 1-.61*np.clip(np.minimum(t/.42, (t[-1]-t)), 0, 1))
    master = (bed*level[:, None] + speech)
    master[-rate:] *= np.linspace(1, 0, rate)[:, None]
    print(film, "peak", round(float(np.abs(master).max()), 3), flush=True)
    write(clips / f"{film}.wav", rate, np.rint(np.tanh(master)*31900).astype("<i2"))


def edit(film, duration):
    command = list(ffmpeg)
    graph = []
    inputs = []
    for i, (shot, sec) in enumerate(cuts[film]):
        file = clips / f"{shot:02}.mp4"
        length = float(sp.check_output(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(file)]))
        command.extend(["-i", str(file)])
        # Frame blending keeps slow movement smooth. No synthetic motion vectors
        # near fingers, eyes or typography. Fade the snap into a bright cut.
        finish = ",fade=t=out:st=3.79:d=0.2:color=0xffe2b0" if shot == 5 else ""
        if shot == 14:
            finish = ",fade=t=in:d=0.19:color=0xffe2b0"
        graph.append(f"[{i}:v]setpts=(PTS-STARTPTS)*{sec/length:.8f},framerate=24,tpad=stop_mode=clone:stop_duration=1,"
                     f"trim=end_frame={sec*24},setpts=PTS-STARTPTS,scale=1600:900:force_original_aspect_ratio=increase:"
                     f"flags=lanczos,crop=1600:900,setsar=1,format=yuv420p{finish}[v{i}]")
        inputs.append(f"[v{i}]")
    command += ["-i", str(clips / f"{film}.wav")]
    graph.append("".join(inputs)+f"concat=n={len(inputs)}:v=1:a=0,fade=in:d=0.6,fade=out:st={duration-1}:d=1[v]")
    file = out / ("Intro.mp4" if film == "Intro" else f"Ending_{film}.mp4")
    sp.run(command+["-filter_complex_threads", "4", "-filter_complex", ";".join(graph),
                    "-map", "[v]", "-map", f"{len(inputs)}:a", "-c:v", "libx264", "-preset", "fast",
                    "-threads", "8", "-crf", "16", "-profile:v", "high", "-level:v", "4.1", "-pix_fmt", "yuv420p",
                    "-c:a", "aac", "-b:a", "224k", "-movflags", "+faststart", str(file)], check=True)


for film in cuts:
    if any(name in sys.argv for name in cuts) and film not in sys.argv:
        continue
    length = sum(s for _, s in cuts[film])
    mix(film, length)
    if "--audio" not in sys.argv:
        edit(film, length)
