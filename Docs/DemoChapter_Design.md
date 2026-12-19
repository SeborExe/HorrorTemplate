# Demo chapter: "House-sitting" (design)

A 10-15 minute chapter built only from the systems the template already has. It is the playable test of the whole
template: phone (SMS, call, camera, flashlight, clock), NPC, stalker (glimpses + one real hunt), fuse box minigame,
doors / bolts / keys, hiding, notes, monologue, quests with autosave, time skip, end of chapter.

User's picks (2026-12-19): house-sitting an aunt's house in the woods for one night; a new small non World Partition
map greyboxed through MCP; the stalker first only glimpsed, then one real hunt after the power cut; one ending (escape
to the car, "End of Chapter One", back to the menu).

Editor work is split into three instruction files, done in this order:

1. `Docs/DemoChapter_Map_Setup.md` - the map `Lvl_Demo_House`: greybox house, yard, shed, car, lights, NavMesh.
2. `Docs/DemoChapter_Story_Setup.md` - quest, phone contacts and conversations, the neighbour, notes, items, event triggers.
3. `Docs/DemoChapter_Stalker_Setup.md` - the watcher (glimpses), the photo figure, the stalker, its route and the hunt.

All in-game text below is final for the demo (English). Gameplay tags are native (`Story/Private/DemoChapterTags.cpp`),
so no `DefaultGameplayTags.ini` change is needed.

## 1. Cast

| Who | What | Asset |
|---|---|---|
| The player | Unnamed, house-sits for their aunt | `BP_HorrorPlayerPawn` |
| Aunt Carol | Only on the phone (SMS) | `DA_Contact_Carol`, ContactTag `Contact.Demo.Carol` |
| Unknown number | One call at 02:13 | `DA_Contact_Unknown`, ContactTag `Contact.Demo.Unknown` |
| Mr. Hale | The "neighbour". Knocks, warns about "a tall fella", leaves. The last SMS reveals nobody has lived next door for years | `BP_Demo_Hale` (child of `BP_NPC_Test`), NPCTag `NPC.Demo.Hale` |
| The watcher | The stalker seen from afar: stands, stares, gone when you look away | `BP_Demo_Watcher` (AHorrorNPC, stalker look) |
| The stalker | The real one, only in the hunt | `BP_Stalker` placed hidden |

## 2. Beats (target times)

| # | Time | Beat | Quest step | Systems |
|---|---|---|---|---|
| 1 | 0:00 | Fade in by the car at 23:40. Title "CHAPTER ONE / House-sitting". Thought line. SMS from Carol: key under the mat | Get inside | event trigger (level start), scene text, monologue, SMS |
| 2 | 0:45 | Key on the porch, unlock the front door | Get inside (autosave) | key + locked door, quest events |
| 3 | 1:30 | Carol: bolt the back door, porch light on. Reply to her | Lock up for the night (autosave) | SMS with replies, door bolt, light switch |
| 4 | 3:30 | Knock at the front door. Mr. Hale on the porch, a short talk, he walks off into the dark | Answer the door (autosave) | knock sound, NPC appear + talk + leave, dialogue actions |
| 5 | 5:00 | Carol asks for a photo of the backyard. The photo shows a figure by the trees that isn't there. Then the watcher stands at the treeline, staring; look away and it's gone | Send Carol a photo (autosave) | camera app, photo targets (Always + Only On Photo), NPC Vanish When Unseen |
| 6 | 6:30 | Go to bed. Time skip to 02:13 | Go to bed (autosave) | interactable bed, Time Skip action, phone clock |
| 7 | 7:00 | Phone rings: Unknown number. Breathing, "You left the back door open." | Answer the phone (autosave) | incoming call, call dialogue |
| 8 | 7:30 | Power goes out, the back door swings open. Phone flashlight. Note in the kitchen: breaker code. Walk to the shed, the watcher in the dark garden. Fuse box minigame | Restore the power (autosave) | Power action, Door Command, flashlight, note, fuse box minigame, watcher |
| 9 | 10:00 | Back inside, the back door slams behind you. Someone is in the house. Car keys are in Carol's bedroom. Sneak, hide in the wardrobe / under the bed | Find the car keys (autosave) | stalker route + senses, hiding spots, noise, threat music |
| 10 | 12:00 | Keys picked up: the stalker heard it and comes to check. Get out the front door to the car | Get to the car | Stalker Command Investigate, chase if seen |
| 11 | 13:00 | In the car. SMS from Carol: the reveal. Fade, "End of Chapter One", main menu | - | Lock Controls, SMS, End Chapter |

Caught by the stalker = Game Over, the newest autosave loads (start of "Find the car keys" or later).

## 3. Quest `Quest.Demo.HouseSitting` ("House-sitting")

One quest, `QD_Demo_HouseSitting` in `/Game/Demo/Quests/`, added to the project's quest database. Not auto-start: the
start trigger starts it (so other maps don't get it). Steps in order, each Success -> the next one:

| Step (StepTag) | Title (HUD) | Objectives (Single Event: event tag + context tag) | Auto save | Tags to grant on success |
|---|---|---|---|---|
| `Step.Demo.GetInside` | Get inside | `Objective.Demo.FindKey` "Find the key" - `Event.Item.PickedUp` + `Item.Key.Demo.House`; `Objective.Demo.UnlockFront` "Unlock the front door" - `Event.Interact.Unlocked` + `Object.Demo.FrontDoor` (sequential) | yes | `Fact.Demo.Inside` |
| `Step.Demo.LockUp` | Lock up for the night | `Objective.Demo.BoltBackDoor` "Bolt the back door" - `Event.Interact.Used` + `Object.Demo.BackDoorBolt`; `Objective.Demo.PorchLight` "Turn on the porch light" - `Event.Interact.Used` + `Object.Demo.PorchSwitch`; `Objective.Demo.ReplyCarol` "Text Aunt Carol back" - `Event.Phone.ConversationFinished` + `Contact.Demo.Carol` | yes | `Fact.Demo.LockedUp` |
| `Step.Demo.Neighbour` | Answer the door | `Objective.Demo.TalkHale` "See who's at the door" - `Event.NPC.Talked` + `NPC.Demo.Hale` | yes | `Fact.Demo.MetHale` |
| `Step.Demo.Photo` | Send Carol a photo | `Objective.Demo.TakePhoto` "Take a photo of the backyard" - `Event.Phone.PhotoTaken` + `Photo.Demo.Backyard` | yes | `Fact.Demo.PhotoTaken` |
| `Step.Demo.Bed` | Go to bed | `Objective.Demo.Sleep` "Get some sleep" - `Event.Interact.Used` + `Object.Demo.Bed` | yes | `Fact.Demo.Slept` |
| `Step.Demo.Call` | Answer the phone | `Objective.Demo.AnswerCall` "Answer the phone" - `Event.Phone.CallFinished` + `Contact.Demo.Unknown` | yes | `Fact.Demo.PowerOut` |
| `Step.Demo.Power` | Restore the power | `Objective.Demo.FixPower` "Fix the breakers in the shed" - `Event.Power.Restored` + `Object.Demo.FuseBox` | yes | `Fact.Demo.PowerBack` |
| `Step.Demo.Keys` | Find the car keys | `Objective.Demo.CarKeys` "Find Carol's car keys" - `Event.Item.PickedUp` + `Item.Key.Demo.Car` | yes | `Fact.Demo.HasCarKeys` |
| `Step.Demo.Escape` | Get to the car | `Objective.Demo.ReachCar` "Get to the car" - `Event.Interact.Used` + `Object.Demo.Car` | no | `Fact.Demo.Escaped` |

A hidden 10th step (no tag, title "Get to the car") waits for `Event.Phone.ConversationFinished` + `Contact.Demo.Carol`,
so the ending starts after her last text. Then Quest Completed. The quest grants nothing else.

How the level follows the quest: every step's success grants a `Fact.Demo.*` flag, and event triggers set to
**Trigger On Story Tags** wait for that flag and run their reactions / Actions. A trigger that fired is saved, a step
that ended is saved, so after an autosave the level resumes at the same beat (a trigger whose flag was granted but
that hadn't fired yet fires after the load).

## 4. Event triggers (all `AHorrorEventTrigger`, folder `Demo/Triggers` in the Outliner)

Unless noted: Trigger On Overlap off, Trigger On Story Tags on, Trigger Once on.

| Name | Required / blocked story tags | Delay | Reactions and Actions |
|---|---|---|---|
| `Trigger_Start` | none (= level start) | 0.5 | Actions: Start Quest `Quest.Demo.HouseSitting`; Show Scene Text "CHAPTER ONE\nHouse-sitting" 5 s. Monologue (Queue): "One night. Feed nobody, break nothing, go home." Phone Contact Carol + `DLG_SMS_Demo_Carol_Arrive` |
| `Trigger_Inside` | `Fact.Demo.Inside` | 2 | Phone Contact Carol + `DLG_SMS_Demo_Carol_LockUp` |
| `Trigger_Knock` | `Fact.Demo.LockedUp` | 4 | Sound `S_Door_Knock` at Focus Point (Focus Point on the front door), fear 0.15. Monologue (Queue): "Who's knocking at this hour?" Actions: NPC Command Appear At `TP_Hale_Porch` (NPC `Hale`) |
| `Trigger_HaleLeave` | `Fact.Demo.MetHale` | 0.5 | Actions: NPC Command Set Talk Enabled off (NPC `Hale`); NPC Command Leave To `TP_Hale_Leave` (NPC `Hale`, hide on arrival on) |
| `Trigger_PhotoAsk` | `Fact.Demo.MetHale` | 3 | Phone Contact Carol + `DLG_SMS_Demo_Carol_Photo` |
| `Trigger_PhotoSeen` | `Fact.Demo.PhotoTaken` | 1 | Fear 0.25. Monologue (Interrupt): "Wait. Who's that by the trees?" |
| `Trigger_WatcherTreeline` | `Fact.Demo.PhotoTaken`; Watch Rule **Only When Not Seen**, Focus Point on `TP_Watcher_Treeline` | 0 | Grants `Fact.Demo.WatcherTreeline`. Actions: NPC Command Appear At `TP_Watcher_Treeline` (NPC `Watcher`) - he appears while the spot is out of view |
| `Trigger_WatcherTreelineGone` | `Fact.Demo.WatcherTreeline`; Watch Rule **Only When Looked At**, Focus Point on `TP_Watcher_Treeline` (+120 cm up, his chest) | 1.5 | Fear 0.2. Actions: NPC Command Vanish When Unseen (NPC `Watcher`) - the player sees him stare, looks away, he's gone |
| `Trigger_Sleep` | `Fact.Demo.Slept` | 0 | Actions: Time Skip "02:13" (fade 1.5, text 3) with Blackout Actions: Set Phone Time 2:13; Teleport Player `TP_WakeUp`; NPC Command Set Present off (NPC `Watcher`, in case he was never looked at) |
| `Trigger_Call` | `Fact.Demo.Slept` | 8 | Phone Call Contact Unknown + `DLG_Call_Demo_Unknown`, Ring Time 0, Can Decline off |
| `Trigger_PowerOut` | `Fact.Demo.PowerOut` | 1.5 | Actions: Power Trip `FuseBox_Shed`; Door Command Unbolt `Door_Back` (no sound); Door Command Open To `Door_Back` 0.6, swing 2 s. Fear 0.3. Monologue (Queue): "No. No no no. I bolted that." then "Breakers... Carol said the shed." |
| `Trigger_WatcherGarden` | `Fact.Demo.PowerOut`; Watch Rule **Only When Not Seen**, Focus Point on `TP_Watcher_Garden` | 3 | Grants `Fact.Demo.WatcherGarden`. Actions: NPC Command Appear At `TP_Watcher_Garden` (NPC `Watcher`) |
| `Trigger_WatcherGardenGone` | `Fact.Demo.WatcherGarden`; Watch Rule **Only When Looked At**, Focus Point on `TP_Watcher_Garden` (+120 cm) | 1.2 | Fear 0.3. Actions: NPC Command Vanish When Unseen (NPC `Watcher`) |
| `Trigger_BackInside` | overlap box just inside the back door; Trigger On Overlap **on**, Trigger On Story Tags off; Required `Fact.Demo.PowerBack` | 0 | Door Command Slam `Door_Back` (bolt after slam off). Fear 0.4, shake Impact 0.4. Monologue (Interrupt): "...Someone's in the house." Grants `Fact.Demo.HuntStarted`. Actions: NPC Command Set Present off (NPC `Watcher`); Stalker Command Appear At `TP_Stalker_Hall` (activate after appear on); Stalker Command Follow Route `StalkerRoute_House` |
| `Trigger_KeysTaken` | `Fact.Demo.HasCarKeys` | 0.5 | Actions: Stalker Command Investigate `TP_CarolsRoom`. Monologue (If Silent): "Got them. Out. Now." |
| `Trigger_Escape` | `Fact.Demo.Escaped` | 0 | Actions: Lock Controls (movement + interaction); Stalker Command Deactivate (hide); Phone Contact Carol + `DLG_SMS_Demo_Carol_End` |
| `Trigger_End` | `Quest.Demo.HouseSitting` (quest completed) | 4 | Actions: End Chapter "END OF CHAPTER ONE" / "Thank you for playing the demo.", fade 2, hold 7, delete save on |
| `Trigger_EndFallback` | `Fact.Demo.Escaped` | 45 | The same End Chapter, for a dead phone (its chats pause) |
| `Trigger_CarKeysShow` | `Fact.Demo.PowerBack`; blocked by `Fact.Demo.HasCarKeys`; Trigger Once off | 0 | Actions: Show `Key_Car` (hidden, no collision until then) |

## 5. Phone

Contacts (`/Game/Demo/Phone/`, Primary Data Asset `UHorrorPhoneContact`, like `DA_Contact_Mom`):

- `DA_Contact_Carol`: Display Name "Aunt Carol", ContactTag `Contact.Demo.Carol`, known from the start, history:
  "Carol: Thank you SO much for doing this, sweetie" / "Me: no problem! see you sunday".
- `DA_Contact_Unknown`: Display Name "Unknown", ContactTag `Contact.Demo.Unknown`, not known (no history).

Text conversations (dialogue assets like `DLG_SMS_Test`; Carol's lines are Line nodes, "Me" replies are Option nodes):

`DLG_SMS_Demo_Carol_Arrive`
- Carol: "Are you there yet? Key's under the doormat."
- Carol: "Make yourself at home. There's lasagna in the fridge."
- Options: "Just got here. Thanks!" / "Found it, all good"

`DLG_SMS_Demo_Carol_LockUp`
- Carol: "Oh, one more thing. Please bolt the back door, the lock on it is broken."
- Carol: "And turn the porch light on. I don't like it dark out there."
- Options: "Will do" / "Why, is something wrong?" -> Carol: "No no, it's just the woods. Old habit."
- (Ends the conversation: `Event.Phone.ConversationFinished` completes "Text Aunt Carol back".)

`DLG_SMS_Demo_Carol_Photo`
- Carol: "Could you send me a pic of the backyard? The storm last week took half the fence."
- Option: "Sure, one sec" (the photo objective is separate: the quest waits for the photo itself)

`DLG_SMS_Demo_Carol_End` (arrives while the player sits in the car)
- Carol: "Hun, did anyone come by tonight?"
- Carol: "If old Mr. Hale knocks, don't open the door."
- Carol: "Nobody's lived next door since the Hales died. Some man keeps coming around."
- (No options; the chapter ends while the banners play.)

Call `DLG_Call_Demo_Unknown` (like `DLG_Call_Test`, `bFaceSpeaker` off, babble off - only text):
- Unknown: "..." (3 s)
- Unknown: "*slow breathing*"
- Unknown: "You left the back door open."
- (the line ends the call; the step completes on `Event.Phone.CallFinished`)

## 6. Neighbour `BP_Demo_Hale`

Child of `BP_NPC_Test`, name "Mr. Hale", NPCTag `NPC.Demo.Hale`, Start Present off, Attention Normal, talk on.
Dialogue `DLG_Demo_Hale` (one variant, first talk):

- Hale: "Evening. Sorry to bother you this late."
- Hale: "You Carol's niece? Or nephew. My eyes aren't what they were."
- Hale: "I saw somebody walking around the house. Tall fella. Just standing by the trees, watching."
- Options:
  - "Did you call the police?" -> Hale: "Out here? They'd come by Tuesday." -> end
  - "Probably just a hiker." -> Hale: "At midnight. Sure." -> end
- No option actions: the talk ending completes the step, the step grants `Fact.Demo.MetHale`, and `Trigger_HaleLeave`
  sends him away (a dialogue asset can't point at level actors safely, a trigger can).
- Barks: Stare Barks "Lock your doors tonight."

## 7. Notes and items

- `BP_Key` copy `BP_Demo_HouseKey`: ItemTag `Item.Key.Demo.House`, on the porch under the mat.
- `BP_Key` copy `BP_Demo_CarKeys`: ItemTag `Item.Key.Demo.Car`, on the desk in Carol's bedroom.
- Note `DA_Note_Demo_Breakers` (`BP_Note` on the fridge door, kitchen): title "Fridge note", text
  "If the power goes out AGAIN: shed, grey box, left wall. Switches: 3, 1, 4, 2. Do NOT touch the red one. - C"
  (`FuseBox_Shed` Solution Order 3, 1, 4, 2, same as `DA_Note_FuseBox`).
- Note `DA_Note_Demo_Welcome` on the kitchen table: "Lasagna: 40 min at 180. Car keys are in my room if you need to
  run to town. Thank you!! - Carol". This is how the player knows where the car keys are.

## 8. Sounds used

Existing synthetic sounds (Project Settings defaults) plus `S_Door_Knock` (new, `SourceArt/Audio/Door/S_Door_Knock.wav`,
import to `/Game/Audio/Synth/Door/`). Car engine, real voices: none yet (placeholders later).
