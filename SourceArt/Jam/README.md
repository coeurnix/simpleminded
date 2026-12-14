# Simpleminded jam film

The final upload files are in `Itch/`. The first run supplied the screenshots. The second supplied the film's gameplay and master audio. Both ran the actual rescue test with a local Tryll server. The caller's recorded lines are mixed in post to voice the test's text inputs.

## Capture

Use a Development Editor build with the factory map, `-game -windowed -resx=1920 -resy=1080 -smtest -smrescue -smrecord -nosplash -ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0 -AudioMixer -unattended`. Use an absolute log path. The audio setting keeps the master bus audible when another window has focus.

Wait for `[Reel] Recorded` and the game to exit. The junction between the frame clock and audio clock can vary at startup. Check the master WAV and align the Overseer's room hints before cutting. The raw JPEGs, master recording and logs stay in the ignored Saved folder. The project stores the final movie and caller recordings in LFS.

## Rebuild

Run from the project root. This edit uses the two dated raw capture folders named in `edit.py`. For a new playthrough, review stage and dialogue timings with `python Tools/qa_job/reel.py --log Saved/Logs/JamSound.log --markers` and adjust the cuts, caller cues, zoom ranges and captions accordingly.

1. The stems in `Voice/` are ready to use. To remake them, run `caller.py` using the WanGP environment and WanGP working directory. It skips existing takes. Qwen3-TTS VoiceDesign creates a reference and the Base model speaks the individual requests.
2. Run `node SourceArt/Jam/intro.js` with Edge and a Node version that supports WebSocket. This renders the actual game's SVG opening at specific times.
3. Run `python SourceArt/Jam/edit.py --sync` and check the offsets. Use `--proof` for the caption and end card proofs. The script uses Python, NumPy, SciPy, FFmpeg with libass and NVENC, and the project fonts.
4. Run `python SourceArt/Jam/edit.py` for the film, `python SourceArt/Jam/edit.py --screens` for screenshots and `python SourceArt/Jam/captions.py` for English subtitles. To revise only the soundtrack after picture lock, use `--mux`.
