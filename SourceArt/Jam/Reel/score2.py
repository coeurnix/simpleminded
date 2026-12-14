"""Write the second film's score (Saved/ReelEdit/score2.jsonc) so every section starts on the cut it scores, then render it.

    python SourceArt/Jam/Reel/score2.py [--render]

Sections are whole bars; each one gets the tempo that makes its bars fill the picture exactly. The themes are the
game's own: Fud skips F-A-G-A up to C, the demon leans A to B-flat and slips back through G-sharp to E. The score
stays thin under speech (the film ducks it there too) and leaves room before Fud's last question.
"""
import json, shutil, subprocess as sp, sys
from pathlib import Path

tl = sp.check_output([sys.executable, "SourceArt/Jam/Reel/film2.py", "--timeline"], text=True).splitlines()
total = float(tl[0].split()[-2])
at = {p[4]: float(p[0]) for p in (r.split() for r in tl[1:]) if len(p) == 5}
# (name, first bar, bars, start s, end s)
SECTIONS = [("Cold open", 1, 4, 0.0, at["open"]),
            ("Hell", 5, 4, at["open"], at["title"]),
            ("Title and the call", 9, 5, at["title"], at["board"]),
            ("Read the cameras", 14, 5, at["board"], at["hide"]),
            ("Keep him hidden", 19, 6, at["hide"], at["dark"]),
            ("Be his eyes", 25, 6, at["dark"], at["lights"]),
            ("Lights", 31, 5, at["lights"], at["win"]),
            ("Sprinklers", 36, 1, at["win"], at["card"]),
            ("Card", 37, 2, at["card"], total - 2.6)]
tempo = []
for name, bar, n, a, b in SECTIONS:
    bpm = round(n * 4 * 60 / (b - a), 3)
    tempo.append({"at": f"{bar}:1", "bpm": bpm})
    print(f"{name:20} bars {bar:2}-{bar + n - 1:2}  {a:6.2f}-{b:6.2f}  {bpm} bpm")

harmony = " | ".join([
    "Dm:4", "Bb/D:4", "Gm/D:4", "A7:4",                          # 1-4   cold open
    "Dm:4", "Bb:4", "E7:4", "A7:4",                              # 5-8   hell
    "Dm:4", "Dm:4", "Bb:4", "Gm:4", "A7:4",                      # 9-13  title, the call
    "Dm:4", "Bb:4", "C:4", "Dm:4", "A7:4",                       # 14-18 cameras
    "Dm:4", "Dm:4", "Dm:4", "Dm:4", "Eb:4", "A7:4",              # 19-24 hidden
    "Dm:4", "Bb:4", "Gm:4", "Eb:4", "A7:4", "A7:4",              # 25-30 dark
    "F:4", "Dm:4", "Bb:4", "Gm7:4", "C7:4",                      # 31-35 lights
    "C7:4",                                                      # 36    sprinklers
    "F:4", "Bb:2 C7:2", "F:4"])                                  # 37-39 card

def T(name, inst, events, **kw): return dict(name=name, instrument=inst, events=events, **kw)
HITS = ["5:1", "9:1", "19:1", "25:1", "31:1", "37:1"]
tracks = [
    T("Basses", "basses_a4", [
        {"at": "1:1", "notes": "D2:4 | D2:4 | D2:4 | A1:4", "art": "sustains"},
        {"dynamics": [["1:1", 40], ["3:1", 50], ["4:3", 70], ["4:4.5", 95]]},
        {"at": "5:1", "notes": "D2:4 | Bb1:4 | E2:4 | A1:4", "art": "sustains"},
        {"dynamics": [["5:1", 90], ["6:1", 70], ["8:1", 80], ["8:4.5", 105]]},
        {"at": "9:1", "notes": "D2:q^ r:q r:h", "art": "spiccato", "vel": 120},
        {"at": "10:1", "to": "14:1", "accompany": "walking", "low": "D2", "high": "D3", "art": "pizzicato", "vel": 76},
        {"at": "14:1", "to": "19:1", "accompany": "pulse", "rate": "e", "low": "D2", "high": "D3", "art": "spiccato", "vel": 72},
        {"at": "19:1", "notes": "D2:q^", "art": "spiccato", "vel": 122},
        {"at": "19:2", "notes": "D2:3 | D2:4 | D2:4 | D2:4 | Eb2:4 | A1:4", "art": "sustains"},
        {"dynamics": [["19:2", 45], ["23:1", 55], ["24:4", 75], ["25:1", 50]]},
        {"at": "25:1", "notes": "D2:q^", "art": "spiccato", "vel": 112},
        {"at": "25:2", "to": "31:1", "accompany": "pulse", "rate": "q", "low": "D2", "high": "A2", "art": "spiccato", "vel": 66},
        {"at": "31:1", "to": "35:1", "accompany": "bass", "low": "F1", "high": "C3", "art": "sustains"},
        {"dynamics": [["31:1", 85], ["32:1", 60], ["34:4", 55]]},
        {"at": "35:1", "notes": "C2:4 | C2:4", "art": "sustains"},
        {"dynamics": [["35:1", 45], ["36:1", 60], ["36:4.5", 110]]},
        {"at": "37:1", "notes": "F1:4 | Bb1:2 C2:2 | F1:4", "art": "sustains"},
        {"dynamics": [["37:1", 108], ["38:3", 114], ["39:1", 110]]}]),
    T("Celli", "celli_a5", [
        {"at": "1:1", "notes": "D3:4 | D3:4 | D3:4 | C#3:4", "art": "tremolo"},
        {"dynamics": [["1:1", 35], ["3:1", 45], ["4:4.5", 95]]},
        {"at": "5:1", "notes": "A3:2 Bb3:2 | Bb3:4 | G#3:2 E3:2 | E3:2 C#3:2", "art": "sustains", "legato": True, "lead": True, "shape": [95, 110, 90]},
        {"at": "9:1", "notes": "[D3,A3]:q^ r:q r:h", "art": "spiccato", "vel": 118},
        {"double": "Basses", "at": "10:1", "to": "14:1", "transpose": 12, "art": "pizzicato", "vel": 66},
        {"at": "14:1", "to": "19:1", "accompany": "pulse", "rate": "e", "low": "D3", "high": "D4", "art": "spiccato", "vel": 70},
        {"at": "19:1", "notes": "[D3,A3]:q^", "art": "spiccato", "vel": 120},
        {"at": "19:2", "notes": "D3:3 | Eb3:4 | D3:4 | Eb3:4 | Eb3:4 | C#3:4", "art": "tremolo"},
        {"dynamics": [["19:2", 32], ["23:1", 50], ["24:4", 75], ["25:1", 40]]},
        {"at": "25:1", "to": "31:1", "accompany": "pad", "voices": 1, "low": "D3", "high": "A3", "art": "sustains"},
        {"dynamics": [["25:1", 40], ["29:1", 55], ["30:4.5", 95]]},
        {"at": "31:1", "notes": "F3:2 A3:2 | D3:2 F3:2 | Bb2:2 D3:2 | G3:4", "art": "sustains", "legato": True},
        {"dynamics": [["31:1", 75], ["32:1", 55], ["34:4", 50]]},
        {"at": "35:1", "notes": "E3:4 | E3:4", "art": "tremolo"},
        {"dynamics": [["35:1", 30], ["36:1", 55], ["36:4.5", 110]]},
        {"at": "37:1", "to": "39:1", "accompany": "bass", "low": "F2", "high": "C4", "art": "sustains"},
        {"at": "39:1", "notes": "[F2,C3]:4", "art": "sustains"},
        {"dynamics": [["37:1", 110], ["39:1", 112]]}]),
    T("Violas", "violas_a5", [
        {"at": "3:1", "notes": "F4:4 | E4:4", "art": "tremolo"},
        {"dynamics": [["3:1", 25], ["4:4.5", 90]]},
        {"at": "5:1", "notes": "F4:4 | F4:4 | E4:4 | E4:4", "art": "tremolo"},
        {"dynamics": [["5:1", 60], ["8:4.5", 100]]},
        {"at": "9:1", "notes": "[F4,A4]:q^ r:q r:h", "art": "spiccato", "vel": 112},
        {"at": "14:1", "to": "19:1", "accompany": "arpeggio", "rate": "e", "style": "updown", "low": "A3", "high": "F5", "art": "spiccato", "vel": 64},
        {"at": "19:2", "notes": "A4:3 | Bb4:4 | A4:4 | Bb4:4 | Bb4:4 | G#4:4", "art": "tremolo"},
        {"dynamics": [["19:2", 28], ["23:1", 45], ["24:4", 70], ["25:1", 30]]},
        {"at": "25:1", "to": "31:1", "accompany": "pad", "voices": 2, "low": "D4", "high": "A4", "art": "sustains"},
        {"dynamics": [["25:1", 35], ["29:1", 55], ["30:4.5", 90]]},
        {"at": "31:1", "to": "35:1", "accompany": "pad", "voices": 2, "low": "C4", "high": "A4", "art": "sustains"},
        {"dynamics": [["31:1", 75], ["32:1", 50]]},
        {"at": "35:1", "notes": "Bb4:4 | Bb4:4", "art": "tremolo"},
        {"dynamics": [["35:1", 28], ["36:1", 55], ["36:4.5", 105]]},
        {"at": "37:1", "to": "39:1", "accompany": "repeated", "rate": "e", "voices": 2, "low": "C4", "high": "A4", "art": "spiccato", "vel": 92},
        {"at": "39:1", "notes": "[F4,A4]:4", "art": "sustains"},
        {"dynamics": [["39:1", 110]]}]),
    T("Violins I", "violins_a8", [
        {"at": "3:1", "notes": "A5:4 | A5:4", "art": "tremolo"},
        {"dynamics": [["3:1", 20], ["4:4.5", 85]]},
        {"at": "9:1", "notes": "[D5,A5]:q^ r:q r:h", "art": "spiccato", "vel": 110},
        {"at": "19:2", "notes": "A5:3 | Bb5:4 | A5:4 | Bb5:4 | Bb5:4 | G#5:4", "art": "tremolo"},
        {"dynamics": [["19:2", 18], ["23:1", 35], ["24:4", 60], ["25:1", 20]]},
        {"at": "27:1", "notes": "D5:4 | G5:4 | A5:4 | A5:2 C#6:2", "art": "sustains", "legato": True},
        {"dynamics": [["27:1", 30], ["29:1", 60], ["30:4.5", 105]]},
        {"at": "31:1", "notes": "A5:4 | F5:4 | D5:2 F5:2 | G5:4", "art": "sustains", "legato": True, "shape": [80, 70, 60]},
        {"at": "35:1", "notes": "G5:4 | G5:2 Bb5:2", "art": "sustains"},
        {"dynamics": [["35:1", 25], ["36:1", 60], ["36:4.5", 112]]},
        {"at": "37:1", "notes": "F5:q> A5:q G5:q A5:q | C6:h Bb5:q G5:q", "art": "sustains", "legato": True, "lead": True, "shape": [108, 122, 112]},
        {"at": "39:1", "notes": "[A5,F6]:4", "art": "sustains"},
        {"dynamics": [["39:1", 115]]}]),
    T("Violins II", "violins_a8", [
        {"at": "9:1", "notes": "[F4,D5]:q^ r:q r:h", "art": "spiccato", "vel": 108},
        {"at": "14:1", "to": "19:1", "accompany": "pulse", "rate": "e", "low": "D5", "high": "A5", "art": "spiccato", "vel": 58},
        {"at": "31:1", "to": "35:1", "accompany": "pad", "voices": 2, "low": "F4", "high": "D5", "art": "sustains"},
        {"dynamics": [["31:1", 70], ["32:1", 45]]},
        {"at": "37:1", "to": "39:1", "accompany": "repeated", "rate": "e", "voices": 2, "low": "C5", "high": "A5", "art": "spiccato", "vel": 90},
        {"at": "39:1", "notes": "[C5,A5]:4", "art": "sustains"},
        {"dynamics": [["39:1", 112]]}], pan=-0.3),
    T("Clarinet", "solo_clarinet", [
        {"at": "10:1", "notes": "F4:e' A4:e' G4:e' A4:e' C5:q' r:q", "vel": 94},
        {"at": "12:1", "notes": "F4:e' A4:e' G4:e' A4:e' C5:e' D5:e' C5:q'", "vel": 96},
        {"at": "16:1", "notes": "F4:e' A4:e' G4:e' A4:e' C5:q' r:e A4:e' | Bb4:q' A4:q' G4:q' r:q", "vel": 96},
        {"at": "32:1", "notes": "F4:q A4:q G4:q A4:q | C5:h. r:q", "art": "sustains_leg", "legato": True, "lead": True, "shape": [55, 80, 60]}],
      volume_db=4),
    T("Bassoon", "solo_bassoon", [
        {"at": "11:1", "notes": "D3:e' r:e A2:e' r:e Bb2:e' A2:e' G2:q'", "vel": 90},
        {"at": "15:1", "notes": "D3:e' r:e A2:e' r:e Bb2:e' C3:e' D3:q'", "vel": 90},
        {"at": "18:1", "notes": "A2:e' r:e E2:e' r:e A2:e' B2:e' C#3:q'", "vel": 92}], volume_db=3),
    T("Horns", "french_horns_a4", [
        {"at": "3:1", "notes": "[D3,A3]:4 | [C#3,E3,A3]:4", "art": "sustains"},
        {"dynamics": [["3:1", 20], ["4:4.5", 85], ["5:1", 70]]},
        {"at": "5:1", "notes": "A3:2 Bb3:2 | Bb3:4 | G#3:2 E3:2 | E3:4", "art": "sustains", "legato": True},
        {"dynamics": [["5:1", 75], ["7:1", 85], ["8:4.5", 105]]},
        {"at": "9:1", "notes": "[D3,F3,A3]:q^ r:q r:h", "art": "staccato_short", "vel": 116},
        {"at": "19:1", "notes": "[D3,A3]:q^", "art": "staccato_short", "vel": 112},
        {"at": "25:1", "notes": "[D3,A3]:q^", "art": "staccato_short", "vel": 104},
        {"at": "29:1", "notes": "[C#4,E4]:4 | [C#4,E4,G4]:4", "art": "sustains"},
        {"dynamics": [["29:1", 30], ["30:4.5", 100]]},
        {"at": "31:1", "notes": "[F3,A3,C4]:2 r:2", "art": "sustains"},
        {"dynamics": [["31:1", 90]]},
        {"at": "36:1", "notes": "[C4,E4,Bb4]:4", "art": "sustains"},
        {"dynamics": [["36:1", 40], ["36:4.5", 105]]},
        {"at": "37:1", "notes": "F4:q> A4:q G4:q A4:q | C5:h Bb4:q G4:q", "art": "sustains", "legato": True},
        {"dynamics": [["37:1", 95], ["38:4", 108]]},
        {"at": "39:1", "notes": "[F3,C4,A4]:4", "art": "sustains"}], volume_db=-2),
    T("Trumpets", "trumpets_a3", [
        {"at": "9:1", "notes": "[D4,A4]:q^", "art": "staccato_short", "vel": 100},
        {"at": "38:1", "notes": "r:h F4:q G4:q", "art": "sustains"},
        {"dynamics": [["38:1", 70], ["38:4", 100]]},
        {"at": "39:1", "notes": "[C5,F5]:4", "art": "sustains"},
        {"dynamics": [["39:1", 100]]}], volume_db=-4),
    T("Low brass", "trombones_a3", [
        {"at": "5:1", "notes": "[D2,A2]:4 | [Bb1,F2]:4 | [E2,B2]:4 | [A2,E3]:4", "art": "sustains"},
        {"dynamics": [["5:1", 85], ["6:1", 55], ["8:1", 70], ["8:4.5", 110]]},
        {"at": "9:1", "notes": "[D2,A2,D3]:q^", "art": "staccato_short", "vel": 118},
        {"at": "19:1", "notes": "[D2,A2]:q^", "art": "staccato_short", "vel": 115},
        {"at": "23:1", "notes": "[Eb2,Bb2]:4 | [A2,E3]:4", "art": "sustains"},
        {"dynamics": [["23:1", 25], ["24:4.5", 80], ["25:1", 40]]},
        {"at": "25:1", "notes": "[D2,A2]:q^", "art": "staccato_short", "vel": 108},
        {"at": "37:1", "notes": "[F2,C3]:q^", "art": "staccato_short", "vel": 110},
        {"at": "38:3", "notes": "[C3,E3,Bb3]:2", "art": "sustains"},
        {"dynamics": [["38:3", 50], ["38:4.5", 95]]},
        {"at": "39:1", "notes": "[F2,C3,F3]:4", "art": "sustains"}], volume_db=-3),
    T("Timpani", "timpani", [
        {"at": "1:1", "notes": "D2:e. D2:s r:q r:h", "vel": 45, "repeat": 3, "every": 1},
        {"at": "4:1", "notes": "A2:s A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2 A2", "shape": [30, 105]},
        {"at": "5:1", "notes": "D2:q", "vel": 122},
        {"at": "8:1", "notes": "A2:e A2 A2 A2 A2:s A2 A2 A2 A2 A2 A2 A2", "shape": [45, 112]},
        {"at": "9:1", "notes": "D2:q", "vel": 125},
        {"at": "19:1", "notes": "D2:q", "vel": 120},
        {"at": "20:1", "notes": "D2:e. D2:s r:q D2:e. D2:s r:q", "vel": 55, "repeat": 4, "every": 1},
        {"at": "24:3", "notes": "A2:s A2 A2 A2 A2 A2 A2 A2", "shape": [40, 105]},
        {"at": "25:1", "notes": "D2:q", "vel": 116},
        {"at": "30:1", "notes": "A2:e A2 A2 A2 A2:s A2 A2 A2 A2 A2 A2 A2", "shape": [45, 112]},
        {"at": "31:1", "notes": "F2:q", "vel": 118},
        {"at": "36:3", "notes": "C3:s C3 C3 C3 C3 C3 C3 C3", "shape": [50, 115]},
        {"at": "37:1", "notes": "F2:q", "vel": 122},
        {"at": "38:3", "notes": "C3:s C3 C3 C3 C3 C3 C3 C3", "shape": [60, 115]},
        {"at": "39:1", "notes": "F2:q", "vel": 125}]),
    T("Drums", "drums", [{"at": h, "notes": "kick:q", "vel": 118} for h in HITS]),
    T("Metals", "unpitched_metals", [
        {"at": "1:1", "notes": "tam_tam_low:w", "vel": 60},
        {"at": "5:1", "notes": "tam_tam:w", "vel": 100},
        {"at": "9:1", "notes": "crash:w", "vel": 108},
        {"at": "19:1", "notes": "tam_tam:w", "vel": 98},
        {"at": "25:1", "notes": "sus_cymbal:w", "vel": 90},
        {"at": "31:1", "notes": "crash:w", "vel": 100},
        {"at": "37:1", "notes": "crash:w", "vel": 115},
        {"at": "39:1", "notes": "crash:w", "vel": 112}]),
    T("Bells", "tubular_bells", [
        {"at": "5:1", "notes": "D4:h r:h | r:w | E4:h r:h", "vel": 82},
        {"at": "37:1", "notes": "F4:w", "vel": 88},
        {"at": "39:1", "notes": "F4:w", "vel": 95}], volume_db=8),
    T("Glockenspiel", "glockenspiel", [
        {"at": "9:3", "notes": "F5:e A5:e G5:e A5:e", "vel": 82},
        {"at": "10:1", "notes": "C6:q r:q r:h", "vel": 82},
        {"at": "31:1", "notes": "F6:e A6 G6 A6 C7:q r:q", "vel": 92},
        {"at": "37:1", "notes": "F6:e A6 G6 A6 C7:q r:q", "vel": 100}], volume_db=10),
    T("Vibraphone", "vibraphone", [
        {"at": "25:1", "arpeggio": "Dm:4 Bb:4 Gm:4 Eb:4", "low": "D4", "count": 4, "rate": "e", "style": "updown", "sustain": True, "vel": 58},
        {"at": "1:1", "arpeggio": "Dm:4 Bb/D:4 Gm/D:4", "low": "D4", "count": 3, "rate": "q", "style": "up", "sustain": True, "vel": 45}],
      volume_db=4),
    T("Harp", "harp", [
        {"at": "31:1", "arpeggio": "F:4 Dm:4 Bb:4 Gm7:4", "low": "F3", "count": 4, "rate": "e", "style": "up", "sustain": True, "vel": 70}],
      volume_db=6),
    T("String pad", "string_ensemble", [
        {"at": "1:1", "notes": "[D3,A3]:4 | [D3,Bb3]:4 | [D3,Bb3]:4 | [C#3,A3]:4", "art": "sustains"},
        {"at": "10:1", "to": "14:1", "accompany": "pad", "voices": 3, "low": "D3", "high": "D4", "art": "sustains"},
        {"at": "19:2", "notes": "[D3,A3]:3 | [Eb3,A3]:4 | [D3,A3]:4 | [Eb3,Bb3]:4 | [Eb3,Bb3]:4 | [C#3,G#3]:4", "art": "sustains"},
        {"at": "35:1", "notes": "[C3,G3]:4 | [C3,Bb3]:4", "art": "sustains"},
        {"dynamics": [["1:1", 40], ["4:4", 70], ["5:1", 0], ["10:1", 40], ["13:4", 50], ["14:1", 0], ["19:2", 48], ["24:4", 65], ["25:1", 0],
                      ["35:1", 30], ["36:4", 70]]}],
      volume_db=-2),
    T("Male choir", "male_choir", [
        {"at": "5:1", "notes": "[D3,A3]:4 | [D3,Bb3]:4 | [E3,G#3]:4 | [C#3,A3]:4", "art": "sustains_ooh"},
        {"dynamics": [["5:1", 70], ["8:4", 100]]},
        {"at": "37:1", "to": "39:1", "accompany": "pad", "voices": 2, "low": "C3", "high": "D4", "art": "sustains_ah"},
        {"at": "39:1", "notes": "[F3,C4]:4", "art": "sustains_ah"},
        {"dynamics": [["37:1", 95], ["39:1", 112]]}]),
    T("Female choir", "female_choir", [
        {"at": "7:1", "notes": "[G#4,B4]:4 | [A4,C#5]:4", "art": "sustains_ooh"},
        {"dynamics": [["7:1", 45], ["8:4", 95]]},
        {"at": "37:1", "to": "39:1", "accompany": "pad", "voices": 2, "low": "A4", "high": "F5", "art": "sustains_ah"},
        {"at": "39:1", "notes": "[A4,F5]:4", "art": "sustains_ah"},
        {"dynamics": [["37:1", 95], ["39:1", 115]]}]),
]
score = {"title": "Simpleminded - gameplay film (v2)", "composer": "Coeurnix",
         "key": [{"bar": 1, "key": "D minor"}, {"bar": 31, "key": "F major"}, {"bar": 32, "key": "D minor"}, {"bar": 37, "key": "F major"}],
         "meter": "4/4", "tempo": tempo, "harmony": harmony,
         "sections": [{"name": n, "at": f"{b}:1"} for n, b, *_ in SECTIONS],
         "mix": {"reverb": "hall", "normalize_db": -1.0, "tail": 4.0, "dynamic_range": 0.65}, "humanize": "natural", "seed": 7, "tracks": tracks}
out = Path("Saved/ReelEdit/score2.jsonc")
out.write_text(json.dumps(score, indent=1), encoding="utf8")
print("wrote", out)
if "--check" in sys.argv:
    sp.run([shutil.which("symphonizer"), str(out), "--check", "--review"], check=True)
if "--render" in sys.argv:
    sp.run([shutil.which("symphonizer"), str(out), "--report", "--review", "--no-midi"], check=True)
