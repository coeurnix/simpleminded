# Simpleminded | Music

Stereo PCM, 48 kHz, 24 bit. All cues use 3/4. Durations include releases. Levels are integrated LUFS and sample peak dBFS.

The first four notes of the vibraphone on pickup come back in the menu and the rescue. Listen for the clarinet in the spaces between calls. The demon leans from A to B-flat, slips back through G-sharp and drops to E. Fud skips F-A-G-A up to C. The call chime borrows his opening and the wrong answer sends it sliding downhill.

Loop each marked WAV from frame zero to the exclusive end below without extra fades or silence. Each dominant leads back into D minor. Both level tracks share a 24-bar (60-second) harmonic cycle. Start them together or seek the incoming cue to elapsed music time modulo its duration. Try a linear crossfade over one bar (2.5 seconds) to limit buildup from shared parts.

| Score | Master | Seconds | Loop end | Key | BPM | LUFS | Peak | Use |
|---|---|---:|---|---|---:|---:|---:|---|
| [MUS_Menu.jsonc](MUS_Menu.jsonc) | [MUS_Menu.wav](MUS_Menu.wav) | 120.000 | 5760000 | D minor | 72 | -24.0 | -9.2 | Contract waltz, Fud at 1:00 |
| [MUS_Level_Calm.jsonc](MUS_Level_Calm.jsonc) | [MUS_Level_Calm.wav](MUS_Level_Calm.wav) | 180.000 | 8640000 | D minor | 72 | -32.0 | -13.3 | Night watch under speech |
| [MUS_Level_Urgent.jsonc](MUS_Level_Urgent.jsonc) | [MUS_Level_Urgent.wav](MUS_Level_Urgent.wav) | 120.000 | 5760000 | D minor | 72 | -30.0 | -12.2 | Final five minutes, double subdivision |
| [MUS_Intro.jsonc](MUS_Intro.jsonc) | [MUS_Intro.wav](MUS_Intro.wav) | 103.950 | Once | D minor | 72 | -22.3 | -2.0 | Iron line, visitor, bargain, sleeping Fud, question |
| [MUS_Win.jsonc](MUS_Win.jsonc) | [MUS_Win.wav](MUS_Win.wav) | 89.600 | Once | F major | 75 | -20.0 | -4.5 | Sprinklers, rescue, stairs and whiteout |
| [MUS_Lose.jsonc](MUS_Lose.jsonc) | [MUS_Lose.wav](MUS_Lose.wav) | 60.250 | Once | D minor | 64 | -20.0 | -6.5 | Fire, sentence and a last laugh |
| [STG_StageClear.jsonc](STG_StageClear.jsonc) | [STG_StageClear.wav](STG_StageClear.wav) | 4.160 | Once | F major | 125 | -21.0 | -7.6 | Fud fanfare for a completed stage |
| [STG_Wrong.jsonc](STG_Wrong.jsonc) | [STG_Wrong.wav](STG_Wrong.wav) | 5.429 | Once | D minor | 105 | -22.0 | -9.9 | Deflated bassoon for a mistake |
| [STG_TimeWarning.jsonc](STG_TimeWarning.jsonc) | [STG_TimeWarning.wav](STG_TimeWarning.wav) | 4.368 | Once | D minor | 76 | -22.0 | -10.5 | Low bell and minor-major seventh for countdown |
| [STG_CallConnected.jsonc](STG_CallConnected.jsonc) | [STG_CallConnected.wav](STG_CallConnected.wav) | 3.225 | Once | F major | 144 | -25.0 | -12.6 | Hopeful call pickup |

## Rebuilding

Run python compose.py followed by python master.py in this directory. The composer writes JSONC scores and runs Symphonizer. Each short-name .log contains sketch analysis, checks and render reports in order. The final report describes the last raw mix. Mastering uses NumPy and FFmpeg for level matching, folds reverb tails across loop boundaries and fades the victory release. A direct CLI render includes extra tail and different gain.
