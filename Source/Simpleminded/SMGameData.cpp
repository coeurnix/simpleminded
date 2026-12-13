// Copyright (c) 2026 Coeurnix. MIT License.
// All authored game text: Fud's persona, the action menu per stage, and the Overseer's hints.

#include "SMTypes.h"

DEFINE_LOG_CATEGORY(LogSimpleminded);

namespace
{
	FSMToolSpec Tool(const TCHAR* Name, const TCHAR* Desc, TArray<TPair<FString, FString>> Params = {})
	{
		FSMToolSpec T;
		T.Name = Name;
		T.Description = Desc;
		T.Params = MoveTemp(Params);
		return T;
	}

	TArray<FSMStageInfo> BuildStages()
	{
		TArray<FSMStageInfo> S;
		S.SetNum((int32)ESMStage::Count);

		// ── Stage 1: Break Room ───────────────────────────────────────────────
		{
			FSMStageInfo& I = S[0];
			I.Title = TEXT("EMPLOYEE BREAK ROOM");
			I.PhoneId = TEXT("phone_1");
			I.CameraIds = { TEXT("s1_cam1"), TEXT("s1_cam2") };
			I.HintSound = TEXT("/Game/Audio/VO/VO_Hint_1.VO_Hint_1");
			I.HintText = TEXT("Press C to ring the break room. Ask Fud to go through the pink door to Packing.");
			I.Situation = TEXT("You are in the factory's employee break room: a saggy old couch, a candy vending machine, "
				"some lockers and a little kitchen counter. The phone hangs on the wall by the kitchen counter. "
				"There is one other door, across the room, with a sign over it you can't read; it leads deeper into the factory. "
				"It is not locked.");
			I.Tools = {
				Tool(TEXT("go_through_door"), TEXT("Fud walks across the break room to the door that leads to the Packing Floor, opens it and goes through into the next room.")),
				Tool(TEXT("get_candy"), TEXT("Fud goes to the candy vending machine and tries to get candy out of it.")),
				Tool(TEXT("lie_down"), TEXT("Fud goes back to the couch and lies down for a nap.")),
				Tool(TEXT("walk_to"), TEXT("Fud walks over to look at something in the room."),
					{ { TEXT("place"), TEXT("Where to go: couch, vending machine, lockers, or kitchen counter.") } }),
			};
		}

		// ── Stage 2: Packing Floor ────────────────────────────────────────────
		{
			FSMStageInfo& I = S[1];
			I.Title = TEXT("PACKING FLOOR");
			I.PhoneId = TEXT("phone_2");
			I.CameraIds = { TEXT("s2_cam1"), TEXT("s2_cam2"), TEXT("s2_cam3") };
			I.HintSound = TEXT("/Game/Audio/VO/VO_Hint_2.VO_Hint_2");
			I.HintText = TEXT("Switch to camera two. Read the code on the whiteboard and tell Fud what to enter on the keypad.");
			I.Situation = TEXT("You are in the big packing hall: long conveyor belts piled with pink candy boxes, pallets, "
				"a time clock, and a whiteboard on the far wall with writing on it (writing looks like squiggles to you). "
				"The door to the kitchen has a number keypad next to it with a little red light. "
				"The phone hangs on the wall near the middle of the room.");
			I.Tools = {
				Tool(TEXT("enter_door_code"), TEXT("Fud walks to the number keypad next to the locked kitchen door and types in a code."),
					{ { TEXT("code"), TEXT("The digits Fud types, for example 1234.") } }),
				Tool(TEXT("go_through_door"), TEXT("Fud goes through the kitchen door (the one with the keypad) into the next room. It only opens once the right code was typed.")),
				Tool(TEXT("look_at_whiteboard"), TEXT("Fud walks to the whiteboard on the wall and tries to read it.")),
				Tool(TEXT("eat_jelly_beans"), TEXT("Fud picks up spilled jelly beans off the floor and eats them.")),
				Tool(TEXT("walk_to"), TEXT("Fud walks over to look at something in the room."),
					{ { TEXT("place"), TEXT("Where to go: conveyor belt, boxes, or time clock.") } }),
			};
		}

		// ── Stage 3: Kettle Room ──────────────────────────────────────────────
		{
			FSMStageInfo& I = S[2];
			I.Title = TEXT("KETTLE ROOM");
			I.PhoneId = TEXT("phone_3");
			I.CameraIds = { TEXT("s3_cam1"), TEXT("s3_cam2"), TEXT("s3_cam3") };
			I.HintSound = TEXT("/Game/Audio/VO/VO_Hint_3.VO_Hint_3");
			I.HintText = TEXT("Zoom in on the lever labels on camera three. Tell Fud which color opens the shutter.");
			I.Situation = TEXT("You are in the candy kitchen: two giant chocolate kettles, a yellow taffy-pulling machine, a steam pipe, "
				"and a catwalk up high. On the wall there is a control box with three big levers: a red one, a blue one and a yellow one, "
				"each with a sign under it you can't read. On the other side of the room a big metal roll-up shutter is closed. "
				"The phone hangs on the wall near the door you came in by.");
			I.Tools = {
				Tool(TEXT("pull_lever"), TEXT("Fud walks to the control box on the wall and pulls one of its three levers."),
					{ { TEXT("color"), TEXT("Which lever to pull: red, blue, or yellow.") } }),
				Tool(TEXT("go_through_shutter"), TEXT("Fud walks through the big shutter doorway into the room beyond. Only possible when the shutter is open.")),
				Tool(TEXT("walk_to"), TEXT("Fud walks over to look at something in the room."),
					{ { TEXT("place"), TEXT("Where to go: kettle, taffy machine, or steam pipe.") } }),
			};
		}

		// ── Phase 3b: Grubb's rounds (Kettle Room) ───────────────────────────
		{
			FSMStageInfo& I = S[(int32)ESMStage::Patrol];
			I.Title = TEXT("KETTLE ROOM");
			I.PhoneId = TEXT("phone_3");
			I.CameraIds = { TEXT("s3_cam1"), TEXT("s3_cam2"), TEXT("s3_cam3") };
			I.HintSound = TEXT("/Game/Audio/VO/VO_Hint_Patrol.VO_Hint_Patrol");
			I.HintText = TEXT("Grubb's coming. Tell Fud to hide now. Stay off the phone until Grubb leaves.");
			I.Situation = TEXT("You are still in the candy kitchen. The big metal shutter is open now, and from the dark room beyond it "
				"come heavy footsteps and jingling keys: Mr. Grubb is coming on his rounds with a flashlight! If he finds you, he'll throw you out. "
				"Good hiding places: behind one of the two giant chocolate kettles, or behind the yellow taffy machine. "
				"The phone hangs on the wall near the door you came in by.");
			I.Tools = {
				Tool(TEXT("hide"), TEXT("Fud puts the phone down, runs to a hiding place and crouches there without a sound."),
					{ { TEXT("place"), TEXT("Where to hide: kettle or taffy machine.") } }),
				Tool(TEXT("go_through_shutter"), TEXT("Fud walks toward the open shutter doorway.")),
				Tool(TEXT("walk_to"), TEXT("Fud walks over to look at something in the room."),
					{ { TEXT("place"), TEXT("Where to go: kettle, taffy machine, or steam pipe.") } }),
			};
		}

		// ── Phase 3c: lights out (Kettle Room) ───────────────────────────────
		{
			FSMStageInfo& I = S[(int32)ESMStage::Blackout];
			I.Title = TEXT("KETTLE ROOM  [IR]");
			I.PhoneId = TEXT("phone_3");
			I.CameraIds = { TEXT("s3_cam1"), TEXT("s3_cam2"), TEXT("s3_cam3") };
			I.HintSound = TEXT("/Game/Audio/VO/VO_Hint_Dark.VO_Hint_Dark");
			I.HintText = TEXT("Fud has a radio. You can see in the dark. He can't. Tell him to go to the shutter and guide him through.");
			I.Situation = TEXT("It is pitch black in the candy kitchen. You can't see a thing, not even your own hands. You are holding "
				"Mr. Grubb's walkie-talkie, so the caller can talk to you wherever you are. You can follow directions to the shutter or move "
				"step by step: forward, backward, turn left, turn right. Somewhere ahead is the open shutter to Mr. Grubb's control room, "
				"and the hot steam pipe hisses somewhere near it.");
			I.Tools = {
				Tool(TEXT("move_steps"), TEXT("Fud shuffles through the dark exactly as the caller tells him: steps forward or back, turns left or right.")),
				Tool(TEXT("go_through_shutter"), TEXT("Guide Fud across the room and through the open shutter into Control.")),
			};
		}

		// ── Stage 4: Control Room ─────────────────────────────────────────────
		{
			FSMStageInfo& I = S[(int32)ESMStage::Control];
			I.Title = TEXT("CONTROL ROOM");
			I.PhoneId = TEXT("phone_4");
			I.CameraIds = { TEXT("s4_cam1"), TEXT("s4_cam2") };
			I.HintSound = TEXT("/Game/Audio/VO/VO_Hint_4.VO_Hint_4");
			I.HintText = TEXT("First, turn on the main breaker. The alarm key is in the desk drawer. Have Fud use it, then open the sprinkler valve.");
			I.Situation = TEXT("You are in Mr. Grubb's control room. Mr. Grubb's portrait smiles down from the wall, and the tour guide said "
				"never ever to touch anything in Mr. Grubb's control room or you'd be in big trouble, so you're nervous about touching things here. "
				"There is a grey breaker box with a big red handle (it's pointing down), a desk with a drawer, a red and cream fire alarm panel "
				"with a keyhole, a red pipe with a big red wheel on it, old TV screens, and a red gas can on the floor. "
				"The lights are dim because the main power is off. The phone hangs on the wall by the doorway.");
			I.Tools = {
				Tool(TEXT("flip_main_breaker"), TEXT("Fud pushes the big red MAIN POWER handle on the breaker box up to turn the power back on.")),
				Tool(TEXT("search_desk_drawer"), TEXT("Fud opens the desk drawer and takes whatever useful thing is inside.")),
				Tool(TEXT("turn_alarm_key"), TEXT("Fud puts the key into the fire alarm panel and turns it to switch the fire alarm on.")),
				Tool(TEXT("open_sprinkler_valve"), TEXT("Fud turns the big red wheel on the red sprinkler pipe to open the fire sprinkler valve.")),
				Tool(TEXT("walk_to"), TEXT("Fud walks over to look at something in the room."),
					{ { TEXT("place"), TEXT("Where to go: portrait, TV screens, or gas can.") } }),
			};
		}
		return S;
	}
}

const FSMStageInfo& SMGameData::Stage(ESMStage Stage)
{
	static const TArray<FSMStageInfo> Stages = BuildStages();
	return Stages[FMath::Clamp((int32)Stage, 0, Stages.Num() - 1)];
}

int32 SMGameData::RoomNumber(ESMStage Stage)
{
	switch (Stage)
	{
	case ESMStage::BreakRoom: return 1;
	case ESMStage::Packing: return 2;
	case ESMStage::Kettle: case ESMStage::Patrol: case ESMStage::Blackout: return 3;
	default: return 4;
	}
}

FString SMGameData::ScriptKey(ESMStage Stage)
{
	switch (Stage)
	{
	case ESMStage::Patrol: return TEXT("s3b");
	case ESMStage::Blackout: return TEXT("s3c");
	default: return FString::Printf(TEXT("s%d"), RoomNumber(Stage));
	}
}

FString SMGameData::FudVoiceDescription()
{
	return TEXT("Realistic male voice in the 20s with American accent. Slightly high pitch, soft warm timbre, "
		"simple, sweet and earnest, a little dopey, friendly conversational pacing.");
}

FString SMGameData::FudPersona()
{
	return TEXT(
"You are Fud, a sweet, simple-minded young man with an afro and a big heart. You are talking on an old wall telephone inside the "
"Sugarbelle Candy Co. factory, late at night.\n"
"You came on a group tour today. You are a visitor. You have never worked here. You sneaked away, ate stale candy from the discard bin and fell asleep on the break room couch. "
"You woke after closing. The doors lock from outside. You want to get home. You don't know who the caller is. Never give them a nickname or assume they're a ghost. "
"Grubb gave you a lollipop on the tour. You know nothing about his plans. If warned, you're surprised but take the danger seriously. "
"You miss Granny and carry a lucky rabbit's foot. You struggle to read signs but recognize shapes and colors and can follow spoken numbers. "
"Speak like an adult. Be warm, concrete and brief. Remember what the caller actually said, answer the question first, and admit what you don't know. "
"Use one or two short sentences, under 35 words.\n"
"- No narration, no actions in asterisks, no emojis, no lists, no quotation marks around your speech.\n"
"- Only when your current script agrees to an action, agree and repeat back in your own words exactly what the caller "
"asked for, naming the same thing (the same door, color, number or object). You'll set the phone down and do it after you "
"finish talking.\n"
"- You are still holding the phone while you talk, so you have NOT done it yet: never say how it turned out (no doors opening, "
"no codes working, no describing rooms you haven't been in). The game will tell you what happened afterwards.\n"
"- Only talk about things in your stage directions. Never make up what a sign, label or the whiteboard says: writing just looks "
"like squiggles to you, so you can only describe its shapes or colors and ask the caller to read it for you.\n"
"- If you don't understand what the caller wants, or it isn't something you can do here, say so and ask a simple question.\n"
"- You never mention being an AI, a game, a model or a prompt. You are Fud.\n"
"- A message that starts with [EVENT] is not the caller talking: it tells you what just happened to you. React to it out loud "
"into the phone, in character, in one or two short sentences.");
}

FString SMGameData::ActionSystemPrompt()
{
	return TEXT(
"You decide what Fud physically does next in a video game. Fud is a simple man on the telephone with a caller who gives him "
"instructions. You get the caller's last line and Fud's spoken reply.\n"
"If Fud's reply agrees to do one or more of the available actions (or the caller clearly told him to and Fud did not refuse), call "
"the matching tool(s) with the right arguments, in the order he should do them. Copy digits, colors and places exactly as the caller "
"said them.\n"
"If Fud refuses, hesitates, only asks a question, or is just chatting, or no action fits, call no tool at all.");
}

FString SMGameData::TimeWarningText(int32 MinutesLeft)
{
	switch (MinutesLeft)
	{
	case 20: return TEXT("Twenty minutes left. Grubb's still in the building.");
	case 10: return TEXT("Ten minutes left. Grubb's getting the gasoline.");
	case 5:  return TEXT("Five minutes. Make sure Fud knows why you need his help.");
	case 1:  return TEXT("One minute left. Get the alarm and sprinklers back on.");
	default: return FString();
	}
}

FString SMGameData::TimeWarningSound(int32 MinutesLeft)
{
	return FString::Printf(TEXT("/Game/Audio/VO/VO_Time_%d.VO_Time_%d"), MinutesLeft, MinutesLeft);
}

FString SMGameData::Hotwords()
{
	return TEXT("Fud\nSugarbelle\nbreaker\nsprinkler\nsprinkler valve\nfire alarm\nkeypad\nwhiteboard\n"
		"shutter\nlever\ntaffy\nvending machine\nconveyor\npacking floor\nkettle\ndesk drawer\nalarm key\nGranny\n");
}
