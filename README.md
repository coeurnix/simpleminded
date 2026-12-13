# Simpleminded

Save Fud and you get out of Hell. You have thirty minutes before Mr. Grubb burns Sugarbelle Candy Co. for the insurance money.

Fud slipped away from a factory tour, ate a pile of stale candy and slept through closing. The doors lock from outside. He has no idea what's coming. Use the security cameras and phones to guide him to the control room. Get the fire alarm and sprinklers working so firefighters can rescue him.

Made with [Tryll Engine](https://tryllengine.com/) for the [AI Companion Jam](https://itch.io/jam/tryll-engine).

## Play on Windows

Extract the whole Windows folder to a writable location. Keep the folders together and run `Simpleminded.exe`. Check the five local services under **Audio & Tryll setup**. The microphone test is optional. You can finish the entire game by typing.

| Control | What it does |
|---|---|
| C | Call this room, or hang up. Let the phone ring while Fud walks to it. |
| Hold Space | Talk while connected. Release to send. Hold to skip during a film. |
| Enter | Type to Fud, then press Enter again to send. |
| 1, 2, 3 or Tab | Switch cameras in the current room. |
| Right-drag or WASD | Pan the camera. |
| Mouse wheel | Zoom in to read small signs. |
| H | Review the Overseer's hint. |
| Esc | Pause, review the call log, adjust volume or save and leave. |

Try asking Fud what he can see. Give one instruction at a time. He often puts the receiver down to do something and returns to report what happened. Call the next room when he goes through a door. The phone and your patience are both part of the puzzle. In the candy kitchen Mr. Grubb makes his rounds with a flashlight: get Fud hidden and keep the line quiet until he leaves. Then the lights go out, and you steer Fud through the dark over Grubb's walkie-talkie one step at a time, while your cameras see in infrared.

## How the companion works

Tryll runs the conversation locally. Parakeet transcribes a push-to-talk utterance. Typed input enters the same workflow. A MiniLM intent classifier compares the request with a room-specific knowledge base. Qwen uses Fud's character, the current scene and his experiences to answer. An action-specific grammar keeps promises consistent with his willingness to act. For numbers and lever colours he reads the instruction back before moving. Unreal checks the puzzle state and sends the result to Tryll. Pocket TTS speaks in Fud's voice and the game reveals captions as he speaks.

Fud can remember an encouraging caller across room changes. His relationship with you changes whether he needs reassurance in the control room. The latest calls are available in the pause menu for the current session. Development logs can contain dialogue and transcripts. Treat those logs as private.

## Build from source

Use Unreal Engine 5.8 for Win64, Visual Studio C++ tools, Git LFS and the Tryll Client 0.11.0 plugin installed in `Plugins/TryllClient`, including its pinned server. Fetch the LFS objects before opening the project. The project does not distribute the plugin or model weights in git.

1. Put `Qwen3.5-9B-abliterated-Q4_K_M.gguf` from [Abiray](https://huggingface.co/Abiray/Qwen3.5-9B-abliterated-GGUF) in `TryllStorage/LocalModels/qwen35-9b-abliterated/`. The project catalogue is `Tryll/simpleminded-models.json`.
2. Use Tryll Model Manager to install the four support models named in `Config/DefaultGame.ini`. Keep the project storage directory at `TryllStorage`.
3. Build the `SimplemindedEditor` target in Development, then open `Simpleminded.uproject`. The startup map is `/Game/Maps/L_MainMenu`.
4. For a local Windows build, close the game, editor and server, set `UE_ROOT` to the UE installation directory, and run `python Tools/package.py` with Python 3.11 or later. This prepares all six intent indexes for Tryll's build-time bake, stages the Production manifest, and verifies the files under `Saved/StagedBuilds/Windows`, including that both maps were cooked. Add `--web-zip` for `Saved/Simpleminded-Windows-Web.zip` (1.55 GiB). Its Windows .NET Framework launcher downloads Qwen from the pinned Hugging Face revision in `Tools/FirstRun.cs`, verifies SHA-256 and then starts Unreal. The Tryll production server itself cannot fetch missing models. Use `--zip` to write `Saved/Simpleminded-Windows.zip` (about 6.8 GiB, most of it the bundled Qwen3.5 9B); players unzip it anywhere and run `Simpleminded/Simpleminded.exe`. `python Tools/package.py --validate --zip` re-checks and re-zips an existing stage. The server uses llama.cpp's Vulkan backend, so the build runs on NVIDIA, AMD and Intel GPUs and skips the 1.4 GB CUDA payload. That output includes local model weights. Keep it out of source control.

The script book is `Content/Script/fud_script.json`. After editing, run the editor executable with the full project path and `/Game/Maps/L_Factory -game -windowed -smbench -unattended`. Read the `[BENCH]` rows in `Saved/Logs/Simpleminded.log`. Add `-smtrust` for the encouraging caller. Use `-smtest -smrescue` for a scripted rescue, `-smtour` for camera checks and `-smpreview -smwalk` for route checks, and `-smphases` (add `-smphasefail` for the caught, steam and wrong-door paths) for Grubb's rounds and the blackout. On a packaged build, add `-smviamenu` so the test enters the factory through the menu, as a player does. These switches suppress save writes. Run one game at a time.

Run `python Tools/fud_script_job/check_runtime.py` to check the shipped dialogue against its authoring copy and detect conflicting phrases in each room. Pass a completed `-smtest -smrescue` log as the argument to verify first-ring response, previous-question recall, patrol, radio navigation and all three rescue systems.

## Credits and licences

- Game design, programming, art direction and score by Coeurnix. The project code is available under the [MIT licence](LICENSE). Third-party works retain their own terms.
- [Unreal Engine](https://www.unrealengine.com/) by Epic Games, [Tryll Engine](https://tryllengine.com/) for local inference, speech, intent classification and conversation workflows.
- Language model by [Abiray](https://huggingface.co/Abiray/Qwen3.5-9B-abliterated-GGUF), based on Qwen3.5 9B. Intent embeddings use [all-MiniLM-L6-v2](https://huggingface.co/sentence-transformers/all-MiniLM-L6-v2).
- [Pocket TTS](https://huggingface.co/kyutai/pocket-tts) by Kyutai and [Parakeet TDT 0.6B v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3) by NVIDIA, credited under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The game uses quantized speech models with sherpa-onnx and custom voice references for Fud. [Silero VAD](https://github.com/snakers4/silero-vad) provides voice activity detection.
- Fud uses the [Microsoft Rocketbox Avatar Library](https://github.com/microsoft/Microsoft-Rocketbox). The game uses the character and animations converted for Unreal.
- Creepster by Sideshow, VT323 by Peter Hull and Barlow by Jeremy Tribby. SIL Open Font License files are included in `Content/Fonts`.
- Environments made with Blender. Cinematic production used WanGP, Qwen Image 2.1, Wan 2.2, Qwen3-TTS and FFmpeg.
- Original music composed with Symphonizer and rendered with Orchestral Tools instruments. See [the music notes](SourceArt/Audio/Music/MUSIC.md) for scores, cue timings and loop points. The instruments and sample libraries are separate products.
