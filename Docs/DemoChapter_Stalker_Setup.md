# Demo chapter, part 3: the watcher, the photo figure and the stalker (editor setup)

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
**Parts 1 and 2 (`Docs/DemoChapter_Map_Setup.md`, `Docs/DemoChapter_Story_Setup.md`) must be done first.**
- Work through MCP tools (Python through MCP is fine). Don't change C++.
- `Config/*.ini`: don't touch. Don't launch or close the editor. Level changes only in `Lvl_Demo_House`.
- If something doesn't match, stop and report.

Design: `Docs/DemoChapter_Design.md` §2 (beats 5, 8-10) and §4 (triggers). The stalker is only glimpsed until the
power comes back; then one real hunt inside the house while the player looks for the car keys.

## What the C++ gives you

- Everything listed in part 2 (Trigger On Story Tags, Actions, the story actions).
- **Glimpses use an NPC, not the stalker**: `AHorrorNPC` with Attention **Stare** turns to the player and stares;
  NPC Command **Vanish When Unseen** makes it disappear the next moment the player doesn't see it. Event triggers with
  **Watch Rule** (Only When Not Seen / Only When Looked At, tested at the trigger's **Focus Point**) decide when it
  appears and when it starts waiting to vanish. Story flags `Fact.Demo.WatcherTreeline` / `Fact.Demo.WatcherGarden`
  link the appear trigger to the vanish trigger, so the vanish never starts before the watcher is there.
- `UHorrorPhotoTargetComponent` with Visibility **Only On Photo**: the owner is invisible to the eyes and in the
  viewfinder, but on the photo.
- `AStalkerCharacter` commands through the **Stalker Command** action (Appear At = a Target Point on the floor, the
  capsule is lifted by the action; Follow Route; Investigate; Deactivate with Hide). Senses, chase, hiding spot checks,
  catch → Game Over → newest autosave are the stalker's own, as in `Lvl_StalkerTest`.

## 1. The watcher (`/Game/Demo/Blueprints/BP_Demo_Watcher`, child of `BP_NPC_Test`)

- Look like the stalker: same mesh material as `BP_Stalker` (`M_Stalker`), mesh scale 1.08 like `BP_Stalker`.
- NPC Name empty, NPC Tag empty, **Start Present off**, **Attention Stare**, Stare Turns Body on, **Talk Enabled off**,
  Notice / Stare Barks empty, Dialogues empty, Opens Doors off, Unseen Delay 0.3.
- If the NPC's notice / stare only works within Notice Distance, set **Notice Distance 4000** so it stares from the
  treeline (check the header comments; report what you set).
- Place **`Watcher`** at `TP_Watcher_Treeline` (hidden at start).

## 2. The figure on the photo (`/Game/Demo/Blueprints/BP_Demo_PhotoFigure`, parent Actor)

- Skeletal Mesh component: `SKM_Manny_Simple`, material `M_Stalker`, Animation Mode = Use Animation Asset `MM_Idle`
  (or the idle `BP_NPC_Test` uses), relative Z -88 / yaw -90 / scale 1.08 like `BP_Stalker`, collision **NoCollision**,
  Cast Shadow off.
- **Horror Photo Target**: Photo Tag empty, Visibility **Only On Photo**, Max Distance 3000, Require Line Of Sight on,
  Strip Hidden Lighting on.
- Place **`PhotoFigure`** at (520, 2780, 0), yaw 270 (facing the house), between the fence gap and the trees, so a
  photo of `PhotoSpot_Backyard` from the back step has him in it.

## 3. The stalker

- Place **`Stalker`** (`BP_Stalker`) far away in the dark: (-3800, -3800, 0) (outside the NavMesh is fine; it waits).
  **Start Active off**, Start Route empty, Intelligence **Normal** (the difficulty shifts it), Affected By Difficulty on.
- **`StalkerRoute_House`** (`AStalkerRoute`, folder `Demo/AI`) at (0, 0, 10). Waypoints are relative to the actor, so
  these are world X / Y with Z 0. Mode **Random**, ReverseChance 0.2, RandomPauseChance 0.3:

| # | Location (relative) | Wait | Look Around | Where |
|---|---|---|---|---|
| 0 | (300, 250, 0) | 2 | on | living room |
| 1 | (700, 150, 0) | 0 | off | hall, front door |
| 2 | (1100, 250, 0) | 3 | on | kitchen |
| 3 | (700, 550, 0) | 0 | off | hall middle |
| 4 | (300, 800, 0) | 3 | on | guest room |
| 5 | (700, 900, 0) | 1 | off | hall, back door |
| 6 | (1050, 700, 0) | 3 | on | Carol's room |

- If Mode Random can't be used with these points (check `EStalkerRouteMode`), use Loop and report.

## 4. Hiding spots in the house (folder `Demo/Hiding`)

- **`Wardrobe_Carol`** (`BP_Wardrobe`, front = +Y): against the south wall of Carol's room (the wall at Y 450), facing
  north into the room, centred around X 1050. Its back touches the wall; nothing blocks its exit point.
- **`Bed_Carol`** (`BP_Bed`, long side +Y): along the east part of Carol's room, centre about (1250, 700, 10). Its
  exit side must be free and on the NavMesh.
- **`Wardrobe_Guest`** (`BP_Wardrobe`): guest room, against the wall at Y 550 facing north (+Y), centred around X 450,
  clear of `SleepBed` and `TP_WakeUp`.
- Rebuild navigation; check the exit points are on the NavMesh (as in `Docs/Hiding_Setup.md`).

## 5. Event triggers (folder `Demo/Triggers`)

Defaults as in part 2 (Trigger On Overlap off, Trigger On Story Tags on, once). Here the **actor location matters**
for the watch rule triggers: place them **at their target point** and set **Focus Point relative (0, 0, 120)** (his
chest). Values from Design §4:

| Label | Location | Required tags | Watch Rule | Delay | Grants | Reactions / Actions |
|---|---|---|---|---|---|---|
| `Trigger_WatcherTreeline` | `TP_Watcher_Treeline` | `Fact.Demo.PhotoTaken` | Only When Not Seen | 0 | `Fact.Demo.WatcherTreeline` | NPC Command Appear At (NPC `Watcher`, Target `TP_Watcher_Treeline`) |
| `Trigger_WatcherTreelineGone` | `TP_Watcher_Treeline` | `Fact.Demo.WatcherTreeline` | Only When Looked At (angle 15) | 1.5 | - | Fear 0.2; NPC Command Vanish When Unseen (NPC `Watcher`) |
| `Trigger_WatcherGarden` | `TP_Watcher_Garden` | `Fact.Demo.PowerOut` | Only When Not Seen | 3 | `Fact.Demo.WatcherGarden` | NPC Command Appear At (NPC `Watcher`, Target `TP_Watcher_Garden`) |
| `Trigger_WatcherGardenGone` | `TP_Watcher_Garden` | `Fact.Demo.WatcherGarden` | Only When Looked At (angle 15) | 1.2 | - | Fear 0.3; NPC Command Vanish When Unseen (NPC `Watcher`) |
| `Trigger_BackInside` | just inside the back door, (700, 930, 100), box 90 × 60 × 100; **Trigger On Overlap on, Trigger On Story Tags off** | `Fact.Demo.PowerBack` | Always | 0 | `Fact.Demo.HuntStarted` | Door Command Slam (`Door_Back`); Fear 0.4; Camera Shake = the project's Impact shake class (see `HorrorCameraShakes.h`), scale 0.4; Monologue (Interrupt) "...Someone's in the house."; Actions: NPC Command Set Present off (`Watcher`); Stalker Command Appear At (`Stalker`, Target `TP_Stalker_Living`, Activate After Appear on); Stalker Command Follow Route (`Stalker`, Target `StalkerRoute_House`, Start At Nearest on) |
| `Trigger_KeysTaken` | anywhere | `Fact.Demo.HasCarKeys` | Always | 0.5 | - | Monologue (If Silent) "Got them. Out. Now."; Actions: Stalker Command Investigate (`Stalker`, Target `TP_CarolsRoom`) |

Add to the part 2 triggers:
- `Trigger_Sleep` → Time Skip → **Blackout Actions**: append NPC Command Set Present off (NPC `Watcher`, Enable off).
- `Trigger_Escape` → Actions: append Stalker Command Deactivate (`Stalker`, Hide on).

Check: the Focus Point of the watch rule triggers is the only point they test (they have no meshes), and the
trigger boxes of these story triggers don't matter (overlap off).

## 6. Report

Assets and actors created, the route as placed, the hiding spots' final transforms, the triggers with their action
descriptions, the Notice Distance decision, anything that differs and why.

## Test (the user, in PIE)

`Horror.Stalker.Debug 1` shows the stalker's state and route.
1. After the backyard photo: open the Gallery, the photo shows a dark figure by the trees that isn't there with the
   eyes. Turn away from the treeline and back: a figure stands there, staring. Look at it for a moment, look away,
   look back: gone.
2. After the power cut, on the way to the shed: the figure stands in the garden between the trees (it appears where
   you aren't looking). Look at it, look away: gone.
3. Power back, enter through the back door: it slams, the thought line, the stalker walks the house (threat music when
   it searches near you). Sneak to Carol's room, hide in the wardrobe or under the bed when it comes.
4. Take the car keys: it comes to Carol's room to check. Get out the front door to the car. If it sees you: chase,
   catch = Game Over → you load by the fuse box right after the power came back (the autosave of "Restore the power");
   walking back in replays the slam and the stalker's entrance. With the keys already taken you load with the keys.
5. Car door: it doesn't follow you any more; the chapter ends.
