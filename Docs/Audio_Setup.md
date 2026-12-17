# Synthetic sounds: import and hook-up

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++.
- `Config/*.ini`: only through Project Settings → Game → **Horror Template** (it writes `DefaultGame.ini`). Nothing else.
- Don't launch or close the editor. Level changes only in `Lvl_StalkerTest` and `Lvl_MainMenu`.
- Don't assign sounds to Blueprints one by one: the C++ takes them from Project Settings (see below).
- If something doesn't match, stop and report.

## What the C++ gives you (read `Story/Public/HorrorSettings.h` first)

- **Project Settings → Game → Horror Template → Default Sounds** (subcategories Phone, Messages, Calls, Camera,
  Power, Items, Player, Menu, Scares): soft references to sounds. Every component / actor whose own sound slot is
  **empty** takes the default when it begins play (`HorrorDefaultSounds::Fill`). A sound set on a Blueprint or an
  instance still wins. An empty default = silent, as before.
- Classes that read them: `UHorrorPhoneComponent` (Raise / Stow / Navigate / Select / Back / **Buzz**),
  `UHorrorMessagesComponent`, `UHorrorPhoneCallComponent`, `UHorrorPhoneCameraComponent`, `AFuseBox`, `ALightSwitch`,
  `ULampComponent` (Flicker + **Hum**), `ALightItem` (**Turn On / Turn Off Sound**, flashlight), `AItemBase`
  (**Pickup Sound**), `UFearComponent` (Heartbeat), `AStalkerCharacter` (Jumpscare Sound), `AJumpscareActor` (Sound),
  `UHorrorMenuWidget` (Menu Hover / Click / Back).
- New behaviour:
  - Phone **Buzz**: one 0.4 s burst at the start of every buzz while the phone vibrates (incoming call).
  - Lamp **Hum**: a looping sound attached to the lamp actor while it glows; its volume follows the brightness
    (it sputters with a flicker), it stops when the lamp goes dark. `Hum Volume` (1.0) on `ULampComponent`.
  - Flashlight click when the player switches a light item (Use), not on loads / stashing / a flat battery.
  - Pickup sound (2D) when the player takes an item.
  - Menus: Escape / gamepad back on any `UHorrorMenuWidget` plays **Menu Back Sound**. New node
    **Play Menu Sound** (Hover / Click / Back) for buttons (UI sound, plays while paused).
- Threat music already had settings: `Threat Music` → Tension Music, Chase Music, Chase Sting.
- Sounds played **2D** by the C++: phone, messages, calls, camera, menu, pickup, heartbeat, jumpscare, threat music.
  Sounds played **at a location** (they need an attenuation on the asset, or they play at full volume everywhere):
  fuse box (unless the box has `Power Sounds In 2D`), light switch, lamp flicker and hum, flashlight click.

The WAV files are in the repo: `SourceArt/Audio/<Category>/S_<Category>_<Name>.wav` (44.1 kHz, 16-bit; made by
`SourceArt/Audio/gen_audio.py`). 40 files, plus 26 footsteps in `Step/` (step 7).

## 1. Import

1. Report what is in `/Game/Audio/` now (folders and assets). If `/Game/Audio/Synth/` already exists, stop and report.
2. Import every `.wav` from `<repo>/SourceArt/Audio/<Category>/` into `/Game/Audio/Synth/<Category>/` (same
   category folder names, asset name = file name without `.wav`). Use the same import route you used for the
   `SourceArt/Phone` textures (editor Python `AssetImportTask` with `automated = True`, `replace_existing = True`, or
   the MCP import tool). Report the number of Sound Wave assets created (expected 40).

## 2. Sound Wave settings

For every imported Sound Wave:
1. **Sound Class**: `SC_Music` (`/Game/Audio/Mix/`) for everything in `Music/`; `SC_Effects` for all the others.
2. **Looping** = true for the six files whose name ends in `_Loop`:
   `S_Light_Hum_Loop`, `S_Player_Heartbeat_Loop`, `S_Amb_RoomTone_Loop`, `S_Amb_Drone_Loop`, `S_Music_Tension_Loop`,
   `S_Music_Chase_Loop`. Every other one: Looping = false.
3. Attenuation: create two Sound Attenuation assets in `/Game/Audio/Synth/`:
   - `ATT_Synth_Small`: Attenuate on, Spatialize on, Attenuation Shape Sphere, Inner Radius 100, Falloff Distance
     1200, Distance Algorithm Natural Sound.
   - `ATT_Synth_Hum`: same, Inner Radius 50, Falloff Distance 500.

   Set the Sound Wave's **Attenuation Settings** (Override Attenuation off):
   - `ATT_Synth_Small`: everything in `Fuse/`, `S_Light_SwitchClick`, `S_Light_Flicker`, `S_Light_FlashlightOn`,
     `S_Light_FlashlightOff`.
   - `ATT_Synth_Hum`: `S_Light_Hum_Loop`.
   - None (2D): all the others.
4. Save all. Report any property that didn't take.

## 3. Default Sounds (Project Settings → Game → Horror Template)

Set each field (all under `Default Sounds`) to the asset in `/Game/Audio/Synth/`:

| Field | Asset |
|---|---|
| Phone Raise Sound | `Phone/S_Phone_Raise` |
| Phone Stow Sound | `Phone/S_Phone_Stow` |
| Phone Navigate Sound | `Phone/S_Phone_Navigate` |
| Phone Select Sound | `Phone/S_Phone_Select` |
| Phone Back Sound | `Phone/S_Phone_Back` |
| Phone Buzz Sound | `Phone/S_Phone_Buzz` |
| Message Notification Sound | `Msg/S_Msg_Notification` |
| Message Received Sound | `Msg/S_Msg_Received` |
| Message Sent Sound | `Msg/S_Msg_Sent` |
| Call Ring Sound | `Call/S_Call_Ring` |
| Call Answer Sound | `Call/S_Call_Answer` |
| Call Hang Up Sound | `Call/S_Call_HangUp` |
| Camera Shutter Sound | `Cam/S_Cam_Shutter` |
| Camera Zoom Sound | `Cam/S_Cam_Zoom` |
| Camera Mode Sound | `Cam/S_Cam_Mode` |
| Camera Error Sound | `Cam/S_Cam_Error` |
| Fuse Lid Open Sound | `Fuse/S_Fuse_LidOpen` |
| Fuse Lid Close Sound | `Fuse/S_Fuse_LidClose` |
| Power Down Sound | `Fuse/S_Fuse_PowerDown` |
| Power Up Sound | `Fuse/S_Fuse_PowerUp` |
| Fuse Switch Flip Sound | `Fuse/S_Fuse_SwitchFlip` |
| Fuse Mistake Sound | `Fuse/S_Fuse_Mistake` |
| Fuse Switch Reset Sound | `Fuse/S_Fuse_SwitchReset` |
| Fuse Solved Sound | `Fuse/S_Fuse_Solved` |
| Light Switch Click Sound | `Light/S_Light_SwitchClick` |
| Lamp Flicker Sound | `Light/S_Light_Flicker` |
| Lamp Hum Sound | `Light/S_Light_Hum_Loop` |
| Flashlight On Sound | `Light/S_Light_FlashlightOn` |
| Flashlight Off Sound | `Light/S_Light_FlashlightOff` |
| Item Pickup Sound | `Item/S_Item_Pickup` |
| Heartbeat Sound | `Player/S_Player_Heartbeat_Loop` |
| Menu Hover Sound | `UI/S_UI_Hover` |
| Menu Click Sound | `UI/S_UI_Click` |
| Menu Back Sound | `UI/S_UI_Back` |
| Jumpscare Sound | `Stalker/S_Stalker_Jumpscare` |

Under `Threat Music`, only where the field is empty (report what was there):
Tension Music = `Music/S_Music_Tension_Loop`, Chase Music = `Music/S_Music_Chase_Loop`,
Chase Sting = `Music/S_Music_ChaseSting`.

Then read the values back and report them. Check that `Config/DefaultGame.ini` got them (section
`[/Script/HorrorTemplate.HorrorProjectSettings]`).

## 4. Slots that would override the defaults

Report every Blueprint (and placed instance in `Lvl_StalkerTest`) that has one of the sound slots listed under
"What the C++ gives you" already set (e.g. to `FirstPersonTemplateWeaponFire02`). Don't change them; just list them.
In particular check `BP_MainHorrorPlayerController` (Phone, Messages, Calls, Camera components), `BP_Phone`,
`BP_HorrorPlayerPawn` (Fear component → Heartbeat Sound), `BP_FuseBox`, `BP_LightSwitch`, `BP_Lamp`, `BP_Flashlight`,
`BP_Stalker`, every `AJumpscareActor` in the level.

## 5. Menu buttons

1. Open `WBP_MenuButton`. On its button's **On Hovered** add **Play Menu Sound** (Menu Sound = Hover), on
   **On Clicked** add **Play Menu Sound** (Click), before the existing logic (keep it). If the button already
   forwards these events to the parent, add the node there.
2. Compile, save, report the graph change. Don't add Back: Escape already plays it.

## 6. Ambience

1. In `Lvl_StalkerTest`: place two **Ambient Sound** actors near the Player Start, named `Amb_RoomTone` and
   `Amb_Drone`:
   - `Amb_RoomTone`: Sound `Amb/S_Amb_RoomTone_Loop`, Volume Multiplier 1.0, Auto Activate on, no attenuation
     (Override Attenuation off - the asset has none, so it plays everywhere).
   - `Amb_Drone`: Sound `Amb/S_Amb_Drone_Loop`, Volume Multiplier 0.5, Auto Activate on, no attenuation.
2. In `Lvl_MainMenu`: one Ambient Sound `Amb_Drone` with `Amb/S_Amb_Drone_Loop`, Volume Multiplier 0.6.
3. Save both levels.

## 7. Footsteps (added later the same day - if steps 1-6 are already done, do only this step)

What the C++ gives you here: `UHeadBobComponent` (on the player pawn) has new slots **Footstep Variants**,
**Sprint Footstep Variants** (arrays: one picked at random per step, never the same twice in a row) and
**Landing Footstep Sound**, plus **Volume Variation** (0.12). A surface with its own entry in **Footstep Sounds**
still wins; **Default Footstep Sound** is now only the last resort. Empty slots take
Project Settings → Horror Template → Default Sounds → **Footsteps** (Footstep Walk Sounds, Footstep Sprint Sounds,
Footstep Landing Sound). The step sounds are synthetic stand-ins (wood and concrete), to be replaced by recordings.

1. Import every `.wav` from `<repo>/SourceArt/Audio/Step/` into `/Game/Audio/Synth/Step/` (26 files, same route as
   step 1). Sound Class `SC_Effects`, Looping false, Attenuation Settings `ATT_Synth_Small`. Save.
2. Project Settings → Horror Template → Default Sounds → Footsteps:
   - Footstep Walk Sounds = `S_Step_Wood_Walk_01` .. `_08` (8 entries)
   - Footstep Sprint Sounds = `S_Step_Wood_Run_01` .. `_06` (6 entries)
   - Footstep Landing Sound = `S_Step_Wood_Land`

   Read them back and report; check `DefaultGame.ini`.
3. Open `BP_HorrorPlayerPawn`, Head Bob component (class defaults, `Head Bob|Footsteps`). Report what is set in
   **Footstep Sounds** (map) and **Default Footstep Sound** - the user set engine test sounds there and wants them
   gone. Clear both (empty map, None), leave the three new slots empty (they take the project defaults). Compile,
   save. Also report any placed pawn instance in `Lvl_StalkerTest` that overrides these.
4. The concrete set (`S_Step_Concrete_*`) is imported but not assigned: it is for a later surface setup (a physical
   surface type + Footstep Sounds entry). Don't create surface types.
5. Version 2 of the step WAVs (same file names, new content, 0.6 s, landing 0.9 s, with a small room baked in).
   If `/Game/Audio/Synth/Step/` already holds the 26 assets, don't import again: select all 26 there and use
   **Reimport** (source files are the same paths), keep their settings, save. Report that the durations changed.

Test (the user, in PIE): walking on the floor gives wooden steps with a knock and a short room tail that vary (sometimes a quiet board creak),
sprinting gives harder steps with a scuff, a jump lands with a thump, crouched steps are quiet.

## Report

Assets created (count per folder), the attenuation assets, the Default Sounds and Threat Music values read back,
the slots from step 4, the `WBP_MenuButton` change, the ambience actors, anything that didn't match.

## Test (the user, in PIE)

- `Lvl_MainMenu`: a low drone; hovering / clicking buttons clicks softly; Esc in Settings plays the back sound.
- `Lvl_StalkerTest`: room tone + drone under everything.
- Phone: TAB raise / stow swish, scrolling ticks, select / back blips.
- Messages: notification chime + banner, received pop in the chat, sent whoosh.
- Incoming call: marimba ring every 3.5 s, the phone buzzes in the hand in step with the shake; answer / hang-up beeps.
- Camera app: shutter, zoom tick, mode blip, error buzz (e.g. no storage / LED).
- Light switch click; lamps hum quietly up close and fall silent in a power cut; flicker crackles.
- Fuse box: lid open / close, switch snaps, a mistake zaps, solved clunk + hum, power down / up.
- Flashlight (F): click on / off. Picking up an item: a soft grab.
- Fear: heartbeat fades in. Stalker: tension bed while it searches nearby, sting + chase loop in a chase,
  a jumpscare scream on the catch.
- Mix too loud / quiet: change the Sound Wave's Volume, or tell Claude which sound and it regenerates it
  (`SourceArt/Audio/gen_audio.py`, then reimport).
