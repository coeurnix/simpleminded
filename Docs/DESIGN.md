# Simpleminded — Design

## Pitch
You are a soul in Hell, sentenced for pride and contempt for people you thought were dim. A demon
(the Overseer) offers parole: save **Fud**, a cheerful simpleton locked overnight inside the
**Sugarbelle Candy Co.** factory, before the owner burns it down for the insurance money in
**30 minutes**. You can only watch through security cameras and ring the land-line phones. Fud
thinks you are a ghost. He will do (almost) whatever a ghost says — but he refuses to believe anyone
would ever burn down a candy factory.

## Core loop

1. Hear the Overseer's hint. Repeat it with **H**.
2. Use **1-3**, **Tab** or the arrow keys to choose a camera. Zoom and pan to read the room.
3. Press **C** to ring its landline. Wait for Fud to reach the receiver.
4. Hold **Space** to talk or press **Enter** to type. Ask about his surroundings, reassure him or give him a single task.
5. Listen to his answer. If he agrees, he puts the receiver down, acts, then comes back to explain what happened. Press **Esc** to review recent calls.
6. After he crosses a doorway, call the next room. The game saves decisions and completed puzzle steps.

The caller can read signs. Fud can match shapes and colours, walk, reach and manipulate objects. The player needs him as much as he needs the player. His interpretation of the whiteboard should give a player who has found it a moment of recognition.

## Stages (target ~3 minutes each, ~12-15 min good run)
| # | Stage | Goal | Puzzle |
|---|---|---|---|
| 1 | Break Room | Wake Fud, get him into the Packing Floor | He sleeps through the first rings. Once awake: talk him through the door marked PACKING. |
| 2 | Packing Floor | Open the keypad door to the Kitchen | The code **4-7-1-9** is on the shift whiteboard, only visible on Camera 2. Tell Fud the code. |
| 3 | Kettle Room | Open the shutter to the Control corridor | Three levers: RED = steam vent, BLUE = shutter, YELLOW = taffy mixer. Labels visible only on Camera 3 close-up. Wrong levers do harmless, funny things. |
| 4 | Control Room | Re-enable alarm and sprinklers | (a) Flip the MAIN breaker on (power was cut). (b) Get the alarm key from the desk drawer and turn it in the ALARM panel. (c) Open the SPRINKLER valve wheel. Fud remembers being told to keep his hands off the controls. He needs a reason to trust the caller. |

Win: all three Control Room systems restored before the timer ends -> victory cutscene.
Lose: timer reaches 0:00 -> fire cutscene and a 1,000-year "timeout".

## Fud (Tryll agent)
- Persona: kind, sweet, dim, superstitious, optimistic to a fault (Candide). Loves candy, his late
  Granny, and his lucky rabbit foot. Thinks the caller is a ghost or spirit, and obeys spirits —
  mostly. Does not believe in arson ("Mr. Grubb? He gave me a lollipop once!").
- Each room has a Tryll workflow. The event branch takes outcomes from Unreal. The conversational branch runs ClassifyIntent against a MiniLM index for that room. IntentToInstruction selects the relevant part of the script book. GenerateAndSpeak uses Abiray Qwen3.5 9B Abliterated Q4_K_M. Action grammars restrict what Fud can promise. The refusal branch and Unreal share the same courage state.
- Mentioning Granny and encouraging Fud earns his trust. An insult undercuts that encouragement. A trusted caller gets a personal callback and immediate cooperation in the control room. Otherwise the caller can make a case for helping or persist.
- Number and colour requests use a spoken readback. Missing arguments keep Fud on the line. A request outside the book gets an in-character request for clarification.
- Parakeet TDT 0.6B v3 uses factory hotwords. Pocket TTS uses the local performances in Content/Voices/fud.

## Presentation

The main menu looks over the booth's real desk phone and seven live monitors. Keep the Made with Tryll Engine logo and link visible. Inside the factory, the slow mechanical waltz leaves space for the two voices. The pickup chime belongs to Fud. It returns when he is rescued. At five minutes left the urgent loop takes over at the same harmonic position.

The three films are cut from locally rendered Wan 2.2 clips, with the Overseer, effects and music mixed to picture. After the rescue the camera turns away from the glass line and climbs the stairs in real time.

## Art direction
Realistic, slightly run-down 1980s/90s American candy factory at night: pastel-painted machines,
stainless steel, pink and mint tiles, candy-striped safety rails, sodium and fluorescent light,
dust. Characters: Microsoft Rocketbox Male_Adult_04 as Fud.
