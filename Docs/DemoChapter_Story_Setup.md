# Demo chapter, part 2: story (editor setup)

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
**Part 1 (`Docs/DemoChapter_Map_Setup.md`) must be done first.**
- Work through MCP tools (Python through MCP is fine). Don't change C++.
- `Config/*.ini`: don't touch, except Project Settings → Game → **Horror Template** (step 11), which is allowed.
  Gameplay tags are native, don't add any in the editor.
- Don't launch or close the editor. Level changes only in `Lvl_Demo_House`. Shared BPs: only the ones named here.
- If something doesn't match, stop and report.

All texts, tags and the trigger table are in `Docs/DemoChapter_Design.md` (sections 3-7). This file says where they go.
New assets go under `/Game/Demo/` (sub-folders as given).

## What the C++ gives you (read the headers first)

- **`AHorrorEventTrigger`** (`Events/Public/HorrorEventTrigger.h`) has two new things:
  - **Trigger On Story Tags** (`bTriggerOnStoryTags`, category Event Trigger|Trigger): fires by itself as soon as
    Required Story Tags are all granted and none of Blocked By Story Tags is (no tags = when the level starts). Checks 4×
    a second, not while a save loads. The Watch Rule and Trigger Delay still apply. Turn **Trigger On Overlap off** for
    these (unless the table says otherwise).
  - **Actions** (`Actions`, category Event Trigger|Reactions): an instanced array of story actions, the same classes
    as in a dialogue Option node's Actions. They run after the built-in reactions, in order, Speaker = the trigger.
  - Also new: a fired trigger whose Trigger Delay was still running when the game saved runs its reactions after the load.
- **Story actions** (`Story/Public/StoryWorldActions.h`, all `UDialogueAction`; Python class names without the `U`):
  `DialogueAction_Power` (Trip / Restore a Fuse Box or a Circuit), `DialogueAction_StalkerCommand`,
  `DialogueAction_NPCCommand`, `DialogueAction_DoorCommand`, `DialogueAction_SetActorsVisible` ("Show / Hide Actors"),
  `DialogueAction_ShowSceneText`, `DialogueAction_TimeSkip` (with its own instanced **Blackout Actions**),
  `DialogueAction_TeleportPlayer`, `DialogueAction_LockControls`, `DialogueAction_EndChapter`. Older ones
  (`Story/Public/StoryDialogueActions.h`): Grant Story Tags, Report Quest Event, **Start Quest**, Play Monologue,
  Play Camera Shake, Start Phone Conversation, **Set Phone Time**, Start Phone Call.
  - Level actors in actions are **soft references** (`TSoftObjectPtr`). In a placed trigger pick them with the eyedropper;
    from Python set the placed actor (or its path `/Game/Maps/Lvl_Demo_House.Lvl_Demo_House:PersistentLevel.<ObjectName>`
    - the object name, not the label). An empty / wrong reference only logs a warning in PIE.
  - Creating an instanced action from Python: `unreal.new_object(unreal.DialogueAction_NPCCommand, outer=trigger_actor)`,
    set its properties, then set the trigger's `actions` array. In a dialogue asset the outer is the asset (or use the
    Option node's Actions in the graph editor as before).
- **`UHorrorGameFlowLibrary::EndChapter`** + HUD event **Chapter End (Chapter Title, Chapter Subtitle)** on
  `UHorrorHUDWidget`; the HUD fades a child named **`ChapterEndPanel`** in by itself (1.5 s). Console
  `Horror.EndChapter [keep]` for testing.
- Native tags: `Story/Private/DemoChapterTags.cpp` (Quest / Step / Objective / Fact / Object / Item.Key / Photo /
  Contact / NPC / Power `.Demo.*`).

## 1. Sound

Import `SourceArt/Audio/Door/S_Door_Knock.wav` (repo root) to `/Game/Audio/Synth/Door/S_Door_Knock` like the other
synthetic sounds (`Docs/Audio_Setup.md`: same sound class / attenuation as the other 3D world sounds; 3D, attenuation
falloff about 2500).

## 2. Phone contacts (`/Game/Demo/Phone/`, Data Asset **HorrorPhoneContact**)

Create `DA_Contact_Carol` and `DA_Contact_Unknown` as in Design §5 (Display Name, **Contact Tag**, Known From Start,
History with Time "20:15" / "20:16"). Add both to `BP_MainHorrorPlayerController` → **Messages** component →
**Contacts** (keep Mom and Jake). Check whether the **Calls** component has a contact list too; if it does, add Unknown
(and Carol) there.

## 3. Dialogues (`/Game/Demo/Dialogue/`)

Build them like `DLG_SMS_Test` / `DLG_Call_Test` / `DLG_Test` (CLAUDE.md: paste generated node text into the asset
editor). Texts in Design §5 and §6.

- `DLG_SMS_Demo_Carol_Arrive`, `DLG_SMS_Demo_Carol_LockUp`, `DLG_SMS_Demo_Carol_Photo`, `DLG_SMS_Demo_Carol_End`:
  Carol's messages = Line nodes (Speaker Name empty); the player's replies = Option nodes. "Why, is something wrong?"
  in LockUp leads to Carol's extra line, then the end. `DLG_SMS_Demo_Carol_End` has no options.
- `DLG_Call_Demo_Unknown`: three Line nodes, no options (Speaker Name empty). Write "*slow breathing*" literally.
- `DLG_Demo_Hale`: Line nodes for Hale, two Option nodes, each followed by Hale's answer line, then the end. No option
  actions (the quest step and `Trigger_HaleLeave` handle the rest).

## 4. Notes (`/Game/Demo/Notes/`, like `DA_Note_FuseBox`) and their placement

- `DA_Note_Demo_Welcome` and `DA_Note_Demo_Breakers` (texts in Design §7). Journal on (as the other notes).
- Place `BP_Note` actors (folder `Demo/Story`): `Note_Welcome` on the kitchen table (1050, 225, 86), random yaw;
  `Note_Breakers` on the kitchen counter by the fridge (1355, 280, 101). Note asset = the matching DA.

## 5. Keys (`/Game/Demo/Items/`)

- Duplicate `BP_Key` to `BP_Demo_HouseKey` (ItemTag `Item.Key.Demo.House`, display name "House key") and
  `BP_Demo_CarKeys` (ItemTag `Item.Key.Demo.Car`, display name "Car keys").
- Place `Key_House` on the porch half under the doormat, (740, -45, 12); `Key_Car` on Carol's desk (1320, 955, 86).

## 6. Two small interactables (`/Game/Demo/Blueprints/`, parent **`InteractiveObject`**)

- `BP_Demo_SleepBed`: a Static Mesh component with `SM_Bed` (the mesh of `BP_Bed`), collision BlockAll;
  InteractableTag `Object.Demo.Bed`, Interaction Text "Sleep". Place `SleepBed` in the guest room against the west
  wall, centre (130, 800, 10), long side along Y (as `BP_Bed`). It must not block the wake-up point `TP_WakeUp`.
- `BP_Demo_CarDoor`: a Static Mesh component, engine Cube scaled to 5 × 120 × 75 cm (scale 0.05, 1.2, 0.75), material
  `MI_Demo_Car`; InteractableTag `Object.Demo.Car`, Interaction Text "Drive away", **Required Item Tag
  `Item.Key.Demo.Car`**, Consume off, Locked Text "Locked. The keys must be inside.", Use Item Text "Unlock".
  Place `Car_DriverDoor` at X 1497.5, Y -740, Z 87.5 (west side of `Car_Body`).

## 7. Mr. Hale (`/Game/Demo/Blueprints/BP_Demo_Hale`, child of `BP_NPC_Test`)

- NPC Name "Mr. Hale", NPC Tag `NPC.Demo.Hale`, **Start Present off**, Attention Normal, Talk Enabled on, Talk Text
  "Talk", Dialogues = one entry with `DLG_Demo_Hale` (first talk only, no tag requirements), Stare Barks: "Lock your
  doors tonight.", Notice Barks empty. Walk Speed 110 (an old man).
- If `BP_NPC_Test` has a tint / material parameter, make him look different from the test NPC (e.g. a darker shirt
  colour). Otherwise leave it.
- Place `Hale` at `TP_Hale_Leave` (he is hidden until the knock moves him to the porch).

## 8. The backyard photo spot (`/Game/Demo/Blueprints/BP_Demo_PhotoSpot`, parent **Actor**)

- Components: Scene root, **Horror Photo Target** (`UHorrorPhotoTargetComponent`): Photo Tag `Photo.Demo.Backyard`,
  Visibility Always, Max Distance 3000, Frame Margin 0.15, Require Line Of Sight on. No mesh.
- Place `PhotoSpot_Backyard` at the fence gap, (700, 2600, 80). From the back step (700, 1100) it is 15 m away and in
  the frame when the player points the camera at the gap.

## 9. Quest (`/Game/Demo/Quests/QD_Demo_HouseSitting`, Gameplay → Quest)

- Quest Tag `Quest.Demo.HouseSitting`, Title "House-sitting", **Auto Start off**, Auto Track on, Can Be Abandoned off.
- Steps exactly as Design §3: Step Tag, Title, objectives (type **Single Event**: Event Tag + Context Tags, objective
  tag and the text), Sequential Objectives on for "Get inside", **Auto Save** as in the table, **Tags To Grant On
  Success** as in the table. Success pins chained in order, the last one → Quest Completed.
- Add it to the quest database set in Project Settings → Game → Quest System (find which `UQuestDatabase` asset that
  is; don't change the setting itself).

## 10. Event triggers (folder `Demo/Triggers`)

Place `AHorrorEventTrigger` actors (the C++ class) with the labels of Design §4. **In this part only these:**
`Trigger_Start`, `Trigger_Inside`, `Trigger_Knock`, `Trigger_HaleLeave`, `Trigger_PhotoAsk`, `Trigger_PhotoSeen`, `Trigger_Sleep`,
`Trigger_Call`, `Trigger_PowerOut`, `Trigger_Escape`, `Trigger_End`. The watcher and stalker ones come in part 3
(which also adds one action to `Trigger_Sleep` and `Trigger_Escape`).

- Defaults for all: Trigger On Overlap **off**, Trigger On Story Tags **on**, Trigger Once on, Watch Rule Always.
  Put the actors somewhere out of the way (e.g. a row at Y -400, Z 50 in front of the porch), except:
  `Trigger_Knock` at (700, -40, 0) with its **Focus Point** relative (0, 0, 150) (the knock comes from the front door).
- Required Story Tags, Trigger Delay, reactions (Sound, Fear Amount, Monologue + mode, Phone Contact + Phone
  Conversation, Phone Call Contact + Conversation + Ring Time + Can Decline) and **Actions** exactly as the table.
  Actions per trigger:
  - `Trigger_Start`: Start Quest (`Quest.Demo.HouseSitting`); Show Scene Text ("CHAPTER ONE" + new line + "House-sitting",
    Show Time 5).
  - `Trigger_Knock`: NPC Command (Appear At, NPC `Hale`, Target `TP_Hale_Porch`).
  - `Trigger_HaleLeave`: NPC Command (Set Talk Enabled, NPC `Hale`, Enable off); NPC Command (Leave To, NPC `Hale`,
    Target `TP_Hale_Leave`, Hide On Arrival on).
  - `Trigger_Sleep`: Time Skip (Skip Text "02:13", fade 1.5, text 3, Lock Controls on) with **Blackout Actions**:
    Set Phone Time (Advance off, Hour 2, Minute 13); Teleport Player (Destination `TP_WakeUp`).
  - `Trigger_PowerOut`: Power (Trip, Fuse Box `FuseBox_Shed`, Instant off); Door Command (Unbolt, `Door_Back`, Play
    Bolt Sound off); Door Command (Open To, `Door_Back`, Open Alpha 0.6, Swing Time 2).
  - `Trigger_Escape`: Lock Controls (Lock on, movement on, look off, interaction on). Reactions: Phone Contact Carol +
    `DLG_SMS_Demo_Carol_End`.
  - `Trigger_End`: End Chapter (Title "END OF CHAPTER ONE", Subtitle "Thank you for playing the demo.", Fade Time 2,
    Hold Time 7, Delete Save on).
- Two monologues in a row (`Trigger_PowerOut`): the trigger has one Monologue slot. Put the first line in the slot and
  the second as a **Play Monologue** action (Queue).
- Print every trigger's Actions descriptions (`get_description()` or `GetDescription`) in the report.

## 11. Project Settings → Game → Horror Template

**New Game Map = `Lvl_Demo_House`** (keep `Lvl_StalkerTest` for testing by opening it directly). Nothing else.

## 12. HUD: chapter end screen (`WBP_HUD`)

- Add a Canvas child **`ChapterEndPanel`** (full screen, Collapsed by default, above everything incl. `GameOverPanel`):
  VerticalBox centred → TextBlock **`ChapterEndTitle`** (font size 44, white, letter spacing 400, centred) and
  TextBlock **`ChapterEndSubtitle`** (20, grey 0.6, centred, top padding 18).
- **Event Chapter End (Chapter Title, Chapter Subtitle)**: set both texts, `ChapterEndPanel` Visible. (No animation:
  the C++ fades it in.)
- Compile, save.

## 13. Report

Every asset and actor created (path / label), the quest steps as built, each trigger with its tags, delay, reactions
and action descriptions, anything that differs from the design and why.

## Test (the user, in PIE)

Main menu → New Game (Lvl_Demo_House is now the New Game Map), or open the map and play.
1. Fade in at the car, "CHAPTER ONE / House-sitting", thought line, SMS banner from Aunt Carol. HUD task "Get inside".
2. Key under the mat → front door unlocks. Autosave. Carol asks to bolt the back door and turn on the porch light;
   reply on the phone. All three tasks tick.
3. ~4 s later a knock; Mr. Hale on the porch. Talk (E). He walks off to the dark house and disappears.
4. Carol asks for a photo. Camera app, shoot the fence gap from the back step: the task completes, the thought line
   "Wait. Who's that by the trees?" (the figure itself comes in part 3).
5. Guest room bed "Sleep" → fade, "02:13", you stand next to the bed, the phone clock shows 02:13. The phone rings
   (Unknown); answer; after the call the lights die, the back door swings open, two thought lines.
6. Phone flashlight, kitchen note, shed, fuse box minigame (3-1-4-2) → power back. Task "Find the car keys".
7. Car keys from Carol's desk → task "Get to the car" → driver door (E) → you can look but not walk, three SMS banners
   from Carol, ~7 s later fade, "END OF CHAPTER ONE", main menu; **Continue is gone** (save deleted).
8. Save / load: quit to the menu in the middle of step 5 or 6 and Continue: you are back at the last task with the
   same state (power, doors, phone clock).
