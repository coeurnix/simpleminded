# Web cinematics (anime-style SVG): contract

The MP4 cinematics were removed. Each cinematic is now an HTML page with SVG animation. The game shows it full-screen in an in-engine web view (Unreal WebBrowser / CEF 128, Chromium 128), with the game's own captions and soundtrack on top.

## Files

| Cinematic | Page (shipped as loose files) | Soundtrack (UE asset) | Length |
|---|---|---|---|
| Intro | `Content/Cinematics/Intro/index.html` | `/Game/Audio/Cinematics/Intro_Mix` | 50 s |
| Win ending | `Content/Cinematics/Ending_Win/index.html` | `/Game/Audio/Cinematics/Ending_Win_Mix` | 37 s |
| Lose ending | `Content/Cinematics/Ending_Lose/index.html` | `/Game/Audio/Cinematics/Ending_Lose_Mix` | 30 s |

- Everything a page needs (SVG, CSS, JS, images and fonts) lives in its own folder and loads by **relative path** over `file://`. Nothing may load from the network.
- The soundtrack sources are `SourceArt/Audio/Cinematics/<Name>_Mix.wav` (48 kHz stereo). They hold the score, Foley and Overseer voice. The current mixes come from the old MP4 cut (`SourceArt/Cinematics/scripts/edit.py`). To change one, replace the WAV and run `Tools/ue/import_cinematic_audio.py` in the headless editor.
- `Content/Cinematics/Intro/index.html` is currently a placeholder of rising embers. Replace it.

## Timing and handshake

1. The game opens the page. When it finishes loading, the game starts the soundtrack and calls `window.smStart()` in the same frame. Define `smStart`, and start your timeline from it, not from page load. A page that never loads is started anyway after 8 s.
2. Keep the picture in sync with the soundtrack. Its timing is fixed: see the subtitle times below and the cut list in `scripts/edit.py`.
3. The cinematic ends when the soundtrack ends. A page may end it early by setting `document.title = "sm:done"`.
4. The player can hold SPACE, ENTER, ESC or the mouse button to skip. The page never receives input.

## What the game draws, and what the page must not

- **Captions:** the game draws them in its own font, timed to the soundtrack (`IntroLines` / `EndingLines` in `Source/Simpleminded/SMPlayerController.cpp`). **The page must not draw subtitles or dialogue text.** Signage that belongs to the world is fine.
- **Audio:** the game plays the soundtrack. **The page must stay silent.** It has no audio elements, and autoplay is not guaranteed.
- **Skip hint:** the game draws "Hold SPACE to skip" bottom-right. Keep that corner free of important action.
- **Safe area:** captions sit in the bottom 200 px of a 1080-px-tall frame. Keep faces and key action above that.

## Rendering

- Design at 1920×1080 and scale with `viewBox="0 0 1920 1080"` plus `preserveAspectRatio="xMidYMid slice"`. The window may be any 16:9-ish size.
- Target 60 fps. The browser view renders at up to 60 fps. Prefer CSS and Web Animations transforms and opacity, or one `requestAnimationFrame` timeline. Avoid heavy SVG filters on large areas, such as a full-screen `feTurbulence` every frame.
- Body background `#000`. No scrollbars (`overflow: hidden`).

## Story beats (match the soundtrack and captions)

**Intro (50 s):** Hell: a proud soul has emptied and refilled a glass of water for 412 years. The Overseer, a demon, arrives.
- 11 s: "Well, well. Pouring and emptying, pouring and emptying. Four hundred and twelve years of it."
- 19 s: "Upstairs has reviewed your file. Prideful. Cruel to the slower among you. But not... altogether rotten."
- 28 s: "So: one good deed. Save a simple man named Fud. He's locked in a candy factory, and in thirty minutes the owner burns it down for the insurance."
- 40 s: "You get cameras. And a telephone. Make him turn the alarm and the sprinklers back on... if you can get him to listen."
- The snap at the end takes us to the CCTV booth. The game cuts to the live CCTV view of the break room, where Fud sleeps on the couch.

**Win (37 s):** at 12:12 AM Mr. Grubb strikes a match (0.5 s). The alarm wails and the sprinklers roar (9 s). Firemen carry Fud out in a blanket, and he waves at everyone (17 s). The Overseer says "Well. You actually listened to someone. How very unlike you." (25 s) and "A deal is a deal, darling. Turn around." (32 s). The game then plays the in-engine stairway-to-heaven ascent.

**Lose (30 s):** Grubb strikes the match (0.5 s). The Sugarbelle Candy Co. burns until dawn (9 s). The Overseer says "Tsk. All you had to do was talk to him like he mattered." (17 s), then "One thousand more years of timeout. Pick up your glass." (24 s).

## Characters

Use these references:
- **Fud:** the Rocketbox avatar in-game, a gentle adult man in a work jacket.
- **The Overseer:** `SourceArt/Cinematics/keyframes_final`.
- **Mr. Grubb:** the founder portrait in the control room.
- **Locations:** the Sugarbelle factory and its signage in `SourceArt/Env`.

Use an anime style that is clean and limited-palette, with hell in reds and oranges and the factory in the CCTV pastel greens and pinks.

## Testing

- Open a page in Chrome: call `smStart()` from the console and play the WAV next to it.
- In game, run the intro preview. It starts from the menu, plays the intro over the loaded factory, takes screenshots at 3, 13, 21, 33 and 44 s into `Saved/Screenshots/intro_*.png`, then exits:
  ```
  UnrealEditor.exe <uproject> /Game/Maps/L_MainMenu -game -windowed -resx=1600 -resy=900 -smpreview -smintro
  ```
- Endings: `/Game/Maps/L_Factory -game -smpreview -smwin` (or `-smloss`). Screenshots go to `win_*.png` and `loss_*.png`.
