"""Write the film's score (Saved/ReelEdit/score.jsonc) so every section starts on the cut it scores, then render it.

    python SourceArt/Jam/Reel/score.py [--render]

Sections are whole bars; each one gets the tempo that makes its bars fill the picture exactly. The themes are
the game's own: Fud skips F-A-G-A up to C, the demon leans A to B-flat and slips back through G-sharp to E.
"""
import json, re, shutil, subprocess as sp, sys
from pathlib import Path

tl = sp.check_output([sys.executable, "SourceArt/Jam/Reel/film.py", "--timeline"], text=True).splitlines()[1:]
at = {}
for row in tl:
    p = row.split()
    if len(p) == 5: at[p[4]] = float(p[0])
shots = [(float(r.split()[0]), r.split()[2], float(r.split()[3])) for r in tl]
# Lights on: capture 297.75 s, inside the shot that starts at 296.40.
lights = next(t for t, src, a in shots if src == "game" and abs(a - 296.40) < 0.01) + (297.75 - 296.40)
# (first bar, bars, start s, end s)
SECTIONS = [("Cold open", 1, 4, 0.0, at["title"]),
            ("Title and first call", 5, 15, at["title"], at["eyes"]),
            ("Be his eyes", 20, 11, at["eyes"], at["hide"]),
            ("Keep him hidden", 31, 6, at["hide"], at["hide"] + (shots[[s[2] for s in shots].index(242.85)][0] - at["hide"])),
            ("Blackout", 37, 4, shots[[s[2] for s in shots].index(242.85)][0], at["trust"]),
            ("Earn his trust", 41, 4, at["trust"], lights),
            ("Lights", 45, 4, lights, at["win"])]
tempo = []
for name, bar, n, a, b in SECTIONS:
    bpm = round(n * 4 * 60 / (b - a), 3)
    tempo.append({"at": f"{bar}:1", "bpm": bpm})
    print(f"{name:22} bars {bar:2}-{bar + n - 1:2}  {a:7.2f}-{b:7.2f}  {bpm} bpm")

harmony = " | ".join([
    "Dm:4", "Bb/D:4", "Gm/D:4", "A7:4",                                                     # 1-4
    "Dm:4", "Dm:4", "Dm:4", "Bb:4", "Gm:4", "A7:4", "Dm:4", "Bb:4", "Gm:4", "A7:4",          # 5-14
    "Dm:4", "Bb:4", "Gm:4", "A7:4", "A7:4",                                                 # 15-19
    "Dm:4", "Dm:4", "Bb:4", "C:4", "Dm:4", "Dm:4", "Bb:4", "Gm:4", "Eb:4", "A7:4", "A7:4",   # 20-30
    "Dm:4", "Dm:4", "Dm:4", "Dm:4", "Dm:4", "Dm:4",                                         # 31-36
    "Dm:4", "Bb:4", "Gm:4", "A7:4",                                                         # 37-40
    "Dm:4", "Bb:4", "Gm7:4", "C7:4",                                                        # 41-44
    "F:4", "Dm:4", "Bb:4", "C7:4", "F:4"])                                                  # 45-49

def T(name, inst, events, **kw): return dict(name=name, instrument=inst, events=events, **kw)
HITS = ["5:1", "20:1", "31:1", "45:1", "49:1"]
tracks = [
    T("Basses", "basses_a4", [
        {"at": "1:1", "notes": "D2:4 | D2:4 | D2:4 | A1:4", "art": "sustains"},
        {"dynamics": [["1:1", 50], ["4:1", 65], ["4:4.5", 100], ["5:1", 70]]},
        {"at": "5:1", "notes": "D2:q^ r:q r:h", "art": "spiccato", "vel": 120},
        {"at": "7:1", "to": "20:1", "accompany": "walking", "low": "D2", "high": "D3", "art": "pizzicato", "vel": 82},
        {"at": "20:1", "notes": "D2:q^", "art": "spiccato", "vel": 118},
        {"at": "20:2", "to": "31:1", "accompany": "pulse", "rate": "e", "low": "D2", "high": "D3", "art": "spiccato", "vel": 78},
        {"at": "31:1", "notes": "D2:q^", "art": "spiccato", "vel": 122},
        {"at": "31:2", "notes": "D2:3 | D2:4 | D2:4 | D2:4 | D2:4 | D2:4", "art": "sustains"},
        {"dynamics": [["31:2", 45], ["36:4", 60], ["37:1", 40]]},
        {"at": "37:1", "to": "41:1", "accompany": "bass", "low": "D2", "high": "A2", "art": "sustains"},
        {"at": "41:1", "to": "45:1", "accompany": "bass", "low": "C2", "high": "Bb2", "art": "sustains"},
        {"dynamics": [["41:1", 55], ["44:1", 70], ["44:4.5", 100]]},
        {"at": "45:1", "to": "49:1", "accompany": "bass", "low": "F1", "high": "C3", "art": "sustains"},
        {"dynamics": [["45:1", 105], ["48:1", 115]]},
        {"at": "49:1", "notes": "F1:4", "art": "sustains"}]),
    T("Celli", "celli_a5", [
        {"at": "1:1", "notes": "D3:4 | D3:4 | D3:4 | C#3:4", "art": "tremolo"},
        {"dynamics": [["1:1", 50], ["3:1", 60], ["4:4.5", 105], ["5:1", 70]]},
        {"at": "5:1", "notes": "[D3,A3]:q^ r:q r:h", "art": "spiccato", "vel": 118},
        {"double": "Basses", "at": "7:1", "to": "20:1", "transpose": 12, "art": "pizzicato", "vel": 70},
        {"at": "20:1", "to": "31:1", "accompany": "pulse", "rate": "e", "low": "D3", "high": "D4", "art": "spiccato", "vel": 76},
        {"at": "31:1", "notes": "[D3,A3]:q^", "art": "spiccato", "vel": 120},
        {"at": "31:2", "notes": "D3:3 | Eb3:4 | D3:4 | Eb3:4 | D3:4 | C#3:4", "art": "tremolo"},
        {"dynamics": [["31:2", 35], ["36:1", 55], ["37:1", 40]]},
        {"at": "37:1", "to": "41:1", "accompany": "pad", "voices": 1, "low": "D3", "high": "A3", "art": "sustains"},
        {"at": "41:1", "notes": "D4:2 C4:2 | Bb3:2 A3:2 | G3:2 Bb3:2 | C4:2 E4:2", "art": "sustains", "legato": True},
        {"dynamics": [["41:1", 60], ["43:1", 80], ["44:4", 100]]},
        {"at": "45:1", "to": "49:1", "accompany": "bass", "low": "F2", "high": "C4", "art": "sustains"},
        {"at": "49:1", "notes": "[F2,C3]:4", "art": "sustains"},
        {"dynamics": [["45:1", 110], ["49:1", 115]]}]),
    T("Violas", "violas_a5", [
        {"at": "3:1", "notes": "F4:4 | E4:4", "art": "tremolo"},
        {"dynamics": [["3:1", 30], ["4:4.5", 100]]},
        {"at": "5:1", "notes": "[F4,A4]:q^ r:q r:h", "art": "spiccato", "vel": 115},
        {"at": "11:1", "to": "20:1", "accompany": "repeated", "rate": "e", "voices": 2, "low": "D4", "high": "A4", "art": "pizzicato", "vel": 58},
        {"at": "20:1", "to": "31:1", "accompany": "arpeggio", "rate": "e", "style": "updown", "low": "A3", "high": "F5", "art": "spiccato", "vel": 72},
        {"at": "31:2", "notes": "A4:3 | Bb4:4 | A4:4 | Bb4:4 | A4:4 | G#4:4", "art": "tremolo"},
        {"dynamics": [["31:2", 30], ["36:1", 55], ["37:1", 35]]},
        {"at": "37:1", "to": "49:1", "accompany": "pad", "voices": 2, "low": "D4", "high": "A4", "art": "sustains"},
        {"dynamics": [["37:1", 40], ["41:1", 55], ["44:4", 85], ["45:1", 100]]},
        {"at": "49:1", "notes": "[F4,A4]:4", "art": "sustains"}]),
    T("Violins I", "violins_a8", [
        {"at": "3:1", "notes": "A5:4 | A5:4", "art": "tremolo"},
        {"dynamics": [["3:1", 25], ["4:4.5", 95]]},
        {"at": "5:1", "notes": "[D5,A5]:q^ r:q r:h", "art": "spiccato", "vel": 112},
        {"at": "24:1", "notes": "D5:4 | F5:4 | F5:2 G5:2 | Bb5:4 | Bb5:2 A5:2 | A5:4 | A5:4", "art": "sustains", "legato": True},
        {"dynamics": [["24:1", 55], ["29:1", 90], ["30:4.5", 118]]},
        {"at": "31:1", "notes": "[D5,A5]:q^", "art": "spiccato", "vel": 118},
        {"at": "31:2", "notes": "A5:3 | Bb5:4 | A5:4 | Bb5:4 | A5:4 | G#5:4", "art": "tremolo"},
        {"dynamics": [["31:2", 20], ["36:1", 40], ["37:1", 20]]},
        {"at": "37:1", "notes": "D6:4 | D6:4 | Bb5:4 | A5:2 C#6:2", "art": "sustains"},
        {"dynamics": [["37:1", 30], ["40:1", 45], ["41:1", 40]]},
        {"at": "43:1", "notes": "Bb5:2 A5:2 | G5:2 Bb5:1 C6:1", "art": "sustains", "legato": True, "shape": [55, 80, 95]},
        {"at": "45:1", "notes": "F5:q> A5:q G5:q A5:q | C6:h. A5:q | D6:q C6:q Bb5:q A5:q | G5:h C6:h", "art": "sustains", "legato": True, "lead": True, "shape": [105, 120, 112]},
        {"at": "49:1", "notes": "[A5,F6]:4", "art": "sustains"},
        {"dynamics": [["49:1", 118]]}]),
    T("Violins II", "violins_a8", [
        {"at": "5:1", "notes": "[F4,D5]:q^ r:q r:h", "art": "spiccato", "vel": 110},
        {"at": "20:1", "to": "31:1", "accompany": "pulse", "rate": "e", "low": "D5", "high": "A5", "art": "spiccato", "vel": 64},
        {"at": "41:1", "to": "45:1", "accompany": "pad", "voices": 2, "low": "F4", "high": "D5", "art": "sustains"},
        {"dynamics": [["41:1", 45], ["44:4", 85]]},
        {"at": "45:1", "to": "49:1", "accompany": "repeated", "rate": "e", "voices": 2, "low": "C5", "high": "A5", "art": "spiccato", "vel": 92},
        {"at": "49:1", "notes": "[C5,A5]:4", "art": "sustains"},
        {"dynamics": [["49:1", 115]]}], pan=-0.3),
    T("Clarinet", "solo_clarinet", [
        {"at": "7:1", "notes": "F4:e' A4:e' G4:e' A4:e' C5:q' r:q", "vel": 96},
        {"at": "11:1", "notes": "F4:e' A4:e' G4:e' A4:e' C5:e' D5:e' C5:q'", "vel": 98},
        {"at": "15:1", "notes": "F4:e' A4:e' G4:e' A4:e' C5:q' r:e A4:e' | Bb4:q' A4:q' G4:q' r:q", "vel": 100},
        {"at": "41:1", "notes": "F4:q A4:q G4:q A4:q | C5:h. r:e A4:e | G4:h F4:q G4:q | E4:h. r:q", "art": "sustains_leg", "legato": True, "lead": True, "shape": [60, 92, 70]}],
      volume_db=4),
    T("Bassoon", "solo_bassoon", [
        {"at": "8:1", "notes": "D3:e' r:e A2:e' r:e Bb2:e' A2:e' G2:q'", "vel": 92},
        {"at": "12:1", "notes": "D3:e' r:e A2:e' r:e Bb2:e' C3:e' D3:q'", "vel": 92},
        {"at": "16:1", "notes": "Bb2:e' r:e F2:e' r:e G2:e' A2:e' Bb2:e' C#3:e'", "vel": 95}], volume_db=3),
    T("Horns", "french_horns_a4", [
        {"at": "3:1", "notes": "[D3,A3]:4 | [C#3,E3,A3]:4", "art": "sustains"},
        {"dynamics": [["3:1", 25], ["4:4.5", 90], ["5:1", 60]]},
        {"at": "5:1", "notes": "[D3,F3,A3]:q^ r:q r:h", "art": "staccato_short", "vel": 118},
        {"at": "20:1", "notes": "[D3,A3]:q^", "art": "staccato_short", "vel": 108},
        {"at": "24:1", "notes": "D4:4 | E4:4 | F4:2 G4:2 | A4:4 | Bb4:4 | A4:4 | A4:4", "art": "sustains", "legato": True},
        {"dynamics": [["24:1", 35], ["28:1", 65], ["30:4.5", 100], ["31:1", 50]]},
        {"at": "31:1", "notes": "[D3,A3]:q^", "art": "staccato_short", "vel": 115},
        {"at": "44:1", "notes": "[C4,E4]:4", "art": "sustains"},
        {"dynamics": [["44:1", 35], ["44:4.5", 80], ["45:1", 85]]},
        {"at": "45:1", "notes": "F4:q> A4:q G4:q A4:q | C5:h. A4:q | D5:q C5:q Bb4:q A4:q | G4:h C5:h", "art": "sustains", "legato": True},
        {"dynamics": [["45:1", 85], ["47:1", 98], ["48:4", 105]]},
        {"at": "49:1", "notes": "[F3,C4,A4]:4", "art": "sustains"}], volume_db=-2),
    T("Trumpets", "trumpets_a3", [
        {"at": "5:1", "notes": "[D4,A4]:q^", "art": "staccato_short", "vel": 105},
        {"at": "47:1", "notes": "r:h F4:q G4:q | A4:h C5:h", "art": "sustains"},
        {"dynamics": [["47:1", 70], ["48:4", 100]]},
        {"at": "49:1", "notes": "[C5,F5]:4", "art": "sustains"},
        {"dynamics": [["49:1", 100]]}], volume_db=-4),
    T("Low brass", "trombones_a3", [
        {"at": "5:1", "notes": "[D2,A2,D3]:q^", "art": "staccato_short", "vel": 118},
        {"at": "20:1", "notes": "[D2,A2]:q^", "art": "staccato_short", "vel": 105},
        {"at": "29:1", "notes": "[A2,E3]:4 | [A2,C#3,E3]:4", "art": "sustains"},
        {"dynamics": [["29:1", 30], ["30:4.5", 105], ["31:1", 40]]},
        {"at": "31:1", "notes": "[D2,A2]:q^", "art": "staccato_short", "vel": 120},
        {"at": "45:1", "notes": "[F2,C3]:q^", "art": "staccato_short", "vel": 110},
        {"at": "48:1", "notes": "[C3,E3,Bb3]:4", "art": "sustains"},
        {"dynamics": [["48:1", 45], ["48:4.5", 95]]},
        {"at": "49:1", "notes": "[F2,C3,F3]:4", "art": "sustains"}], volume_db=-3),
    T("Timpani", "timpani", [
        {"at": "4:1", "notes": "A2:s A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2", "shape": [35, 110]},
        {"at": "5:1", "notes": "D2:q", "vel": 125},
        {"at": "20:1", "notes": "D2:q", "vel": 118},
        {"at": "29:1", "notes": "A2:e A2 A2 A2 A2 A2 A2 A2 | A2:s A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2", "shape": [45, 115]},
        {"at": "31:1", "notes": "D2:q", "vel": 124},
        {"at": "32:1", "notes": "D2:e. D2:s r:q D2:e. D2:s r:q", "vel": 58, "repeat": 5, "every": 4},
        {"at": "44:3", "notes": "C3:s C3 C3 C3 C3 C3 C3 C3", "shape": [40, 105]},
        {"at": "45:1", "notes": "F2:q", "vel": 120},
        {"at": "48:3", "notes": "C3:s C3 C3 C3 C3 C3 C3 C3", "shape": [60, 115]},
        {"at": "49:1", "notes": "F2:q", "vel": 125}]),
    T("Drums", "drums", [{"at": h, "notes": "kick:q", "vel": 118} for h in HITS] +
        [{"at": "37:1", "notes": "kick:q", "vel": 70}]),
    T("Metals", "unpitched_metals", [
        {"at": "1:1", "notes": "tam_tam_low:w", "vel": 70},
        {"at": "5:1", "notes": "crash:w", "vel": 105},
        {"at": "20:1", "notes": "sus_cymbal:w", "vel": 90},
        {"at": "31:1", "notes": "tam_tam:w", "vel": 100},
        {"at": "45:1", "notes": "crash:w", "vel": 112},
        {"at": "49:1", "notes": "crash:w", "vel": 118}]),
    T("Bells", "tubular_bells", [
        {"at": "1:1", "notes": "D4:h r:h | r:w | D4:h r:h", "vel": 80},
        {"at": "45:1", "notes": "F4:w", "vel": 85},
        {"at": "49:1", "notes": "F4:w", "vel": 95}], volume_db=8),
    T("Glockenspiel", "glockenspiel", [
        {"at": "6:1", "notes": "F5:e A5:e G5:e A5:e C6:q r:q", "vel": 80},
        {"at": "45:1", "notes": "F6:e A6 G6 A6 C7:q r:q", "vel": 100}], volume_db=10),
    T("Vibraphone", "vibraphone", [
        {"at": "37:1", "arpeggio": "Dm:4 Bb:4 Gm:4 A7:4", "low": "D4", "count": 3, "rate": "e", "style": "updown", "sustain": True, "vel": 60}],
      volume_db=4),
    T("Harp", "harp", [
        {"at": "41:1", "arpeggio": "Dm:4 Bb:4 Gm7:4 C7:4", "low": "D3", "count": 4, "rate": "e", "style": "up", "sustain": True, "vel": 75}],
      volume_db=6),
    T("String pad", "string_ensemble", [
        {"at": "1:1", "notes": "[D3,A3]:4 | [D3,Bb3]:4 | [D3,Bb3]:4 | [C#3,A3]:4", "art": "sustains"},
        {"at": "7:1", "to": "20:1", "accompany": "pad", "voices": 3, "low": "D3", "high": "D4", "art": "sustains"},
        {"at": "31:2", "notes": "[D3,A3]:3 | [Eb3,A3]:4 | [D3,A3]:4 | [Eb3,Bb3]:4 | [D3,A3]:4 | [C#3,G#3]:4", "art": "sustains"},
        {"dynamics": [["1:1", 50], ["4:4", 80], ["5:1", 45], ["7:1", 45], ["19:1", 60], ["20:1", 0], ["31:2", 52], ["36:4", 70], ["37:1", 0]]}],
      volume_db=-2),
    T("Male choir", "male_choir", [
        {"at": "1:1", "notes": "[D3,A3]:4 | [D3,Bb3]:4 | [D3,Bb3]:4 | [C#3,A3]:4", "art": "sustains_ooh"},
        {"dynamics": [["1:1", 40], ["4:4", 95]]},
        {"at": "37:1", "notes": "[D3,A3]:4 | [D3,Bb3]:4 | [D3,Bb3]:4 | [C#3,A3]:4", "art": "sustains_ooh"},
        {"dynamics": [["37:1", 35], ["40:4", 50]]},
        {"at": "45:1", "to": "49:1", "accompany": "pad", "voices": 2, "low": "C3", "high": "D4", "art": "sustains_ah"},
        {"at": "49:1", "notes": "[F3,C4]:4", "art": "sustains_ah"},
        {"dynamics": [["45:1", 95], ["49:1", 115]]}]),
    T("Female choir", "female_choir", [
        {"at": "3:1", "notes": "[F4,A4]:4 | [E4,A4]:4", "art": "sustains_ooh"},
        {"dynamics": [["3:1", 40], ["4:4", 100]]},
        {"at": "45:1", "to": "49:1", "accompany": "pad", "voices": 2, "low": "A4", "high": "F5", "art": "sustains_ah"},
        {"at": "49:1", "notes": "[A4,F5]:4", "art": "sustains_ah"},
        {"dynamics": [["45:1", 95], ["49:1", 118]]}]),
]
score = {"title": "Simpleminded - gameplay film", "composer": "Coeurnix", "key": [{"bar": 1, "key": "D minor"}, {"bar": 45, "key": "F major"}],
         "meter": "4/4", "tempo": tempo, "harmony": harmony,
         "sections": [{"name": n, "at": f"{b}:1"} for n, b, *_ in SECTIONS],
         "mix": {"reverb": "hall", "normalize_db": -1.0, "tail": 4.0, "dynamic_range": 0.65}, "humanize": "natural", "seed": 7, "tracks": tracks}
out = Path("Saved/ReelEdit/score.jsonc")
out.write_text(json.dumps(score, indent=1), encoding="utf8")
print("wrote", out)
if "--render" in sys.argv:
    sp.run([shutil.which("symphonizer"), str(out), "--report", "--review", "--no-midi"], check=True)
