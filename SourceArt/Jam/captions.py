"""Optional English captions for the jam film, including the off-camera player."""
from pathlib import Path
from textwrap import fill
cues = [
(.33,2.68,"OVERSEER: Four hundred and twelve years in Hell."),
(2.81,5.80,"OVERSEER: Want out? Save Fud, and you're free."),
(6.23,10.46,"OVERSEER: In thirty minutes, the owner will burn the factory for insurance money."),
(10.55,12.47,"OVERSEER: Fud has no idea."),
(13.06,16.12,"OVERSEER: Watch the cameras. Call each room."),
(16.30,19.72,"[Telephone ringing]"),
(20.55,25.30,"FUD: Hi, I'm Fud from the tour group. Did the bus leave without me?"),
(25.43,26.45,"CALLER: Do you work here?"),
(26.56,30.15,"FUD: No, I'm just here for the tour. I think they left without me."),
(30.29,31.50,"CALLER: What did I just ask you?"),
(31.60,34.12,"FUD: You said, “Do you work here?”"),
(34.27,35.53,"CALLER: Go through the pink door."),
(35.65,37.69,"FUD: I see it. I'll go through."),
(39.05,41.52,"[Footsteps]"),
(44.52,47.12,"OVERSEER: Switch to camera two."),
(47.18,50.10,"OVERSEER: Read the code on the whiteboard and tell Fud what to enter on the keypad."),
(52.93,54.12,"FUD: Hello? Fud here."),
(54.20,57.10,"CALLER: Enter the code. Four, seven, one, nine."),
(57.22,61.79,"FUD: Four, seven, one, nine. I'll punch that in by the door."),
(64.48,66.22,"[Keypad beeps]"),
(69.02,72.08,"FUD: Green light and a click! That door's unlocked."),
(72.18,73.44,"CALLER: Go through the kitchen door."),
(73.60,76.58,"FUD: I'll try going through the kitchen door."),
(82.40,83.56,"CALLER: Pull the blue lever."),
(83.75,87.36,"FUD: The blue one? I'll give that lever a tug."),
(92.23,94.53,"[Metal shutter opens]"),
(95.35,100.15,"OVERSEER: Grubb's coming. Tell Fud to hide now. Stay off the phone until Grubb leaves."),
(101.10,103.8,"FUD: I can hear his keys. Where should I hide?"),
(103.84,104.94,"CALLER: Hide behind the kettle!"),
(104.96,107.49,"FUD: I'll get down behind something."),
(113.98,115.87,"[Heavy footsteps]"),
(117.02,120.45,"OVERSEER: Fud has a radio. You can see in the dark. He can't."),
(120.55,123.84,"OVERSEER: Tell him to go to the shutter and guide him through."),
(125.19,129.86,"FUD: I've got his radio. The lights went out. Can you guide me through the shutter?"),
(130.02,131.14,"CALLER: Go through the shutter."),
(131.21,133.60,"FUD: Through the doorway, careful now."),
(137.57,138.99,"CALLER: Turn on the main breaker."),
(139.02,144.09,"FUD: I'd get in big trouble flipping Mr. Grubb's breaker. Are you sure it's allowed?"),
(145.04,146.44,"CALLER: You won't get in trouble."),
(146.54,148.93,"FUD: Okay. I trust you."),
(155.65,157.90,"[Breaker clicks. Power comes on.]"),
(163.05,164.06,"[Receiver hangs up]"),
]
def stamp(t):
    m = round(1000*t)
    return f"00:{m//60000:02}:{m//1000%60:02},{m%1000:03}"
out = Path("Itch/Simpleminded-Gameplay.en.srt")
out.write_text("".join(f"{i}\n{stamp(a)} --> {stamp(b)}\n{fill(text,45)}\n\n" for i,(a,b,text) in enumerate(cues,1)).rstrip()+"\n",encoding="utf8")
