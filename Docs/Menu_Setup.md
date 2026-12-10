# Main menu, pause and settings: editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools and never edit `.uasset` / `.umap` files directly.
- Don't launch or close the editor, and don't change C++.
- `Config/*.ini`: only the **Project Settings → Game → Horror Template** page (it writes `DefaultGame.ini`;
  the user approved that). Anything else in Project Settings (Audio, Maps & Modes) → step 10, ask first.
- Level changes only in the new `/Game/Maps/Lvl_MainMenu`. Don't touch `Lvl_StalkerTest` / `Lvl_FirstPerson`.
- If something doesn't match, stop and report.
- UI text in English (the game's language so far). Style: plain, dark, a bit worn - Fears to Fathom, not glossy.

## What the C++ gives you (read the headers first)

- `Story/Public/HorrorSettings.h`:
  - `FHorrorSettingsData` (BP struct "Horror Settings Data"): MouseSensitivity 0.1..3, bInvertY, bToggleCrouch,
    FieldOfView 60..120, CameraShake 0..1, bHeadBob, Master / Music / Effects / VoiceVolume 0..1, bSubtitles,
    SubtitleScale 0.5..2, Brightness 0.5..1.5, VhsStrength 0..1. Defaults = the struct's defaults.
  - `UHorrorProjectSettings` = Project Settings → Game → **Horror Template**: MainMenuMap, NewGameMap, GameSlot,
    SettingsSoundMix, Master / Music / Effects / VoiceSoundClass, HorrorParameters (MPC), VhsStrengthParameter.
  - `UHorrorSettingsSubsystem` (Game Instance subsystem; BP: "Get HorrorSettingsSubsystem"):
    Get Settings, **Set Settings (NewSettings, bSave)** (applies at once), Get Default Settings, Save Settings,
    Apply Now, event dispatcher On Settings Changed. Saved in the user's GameUserSettings.ini.
- `UI/Public/HorrorMenus.h`:
  - `UHorrorMenuWidget` (abstract `UserWidget` parent for every menu screen): focusable; Escape / gamepad B /
    Start call the overridable event **Back**.
  - `AHorrorMenuPlayerController`: `MenuWidgetClass`, `MenuCameraTag` "MenuCamera". On BeginPlay: applies the
    settings, views through the Camera Actor tagged MenuCamera, shows the menu widget, UI-only input + cursor.
  - `AHorrorMenuGameMode`: uses that controller, no pawn.
- `Story/Public/HorrorGameFlow.h` (`UHorrorGameFlowLibrary`, category Game Flow|Menu): **Start New Game**
  (deletes every save, opens NewGameMap), **Continue Game** (newest save), **Has Saved Game** (pure),
  **Return To Main Menu**, **Quit Game**.
- `AHorrorMainPlayerController`: `PauseMenuClass`, `PauseMenuZOrder` 50; **Open Pause Menu**, **Close Pause Menu**,
  Toggle Pause Menu, Is Pause Menu Open, Get Pause Menu. The pawn's Esc opens it (after closing the journal /
  inspection); while paused the game is frozen and the menu has UI-only input.
- `UHorrorHUDWidget`: new event **Settings Changed (Settings)** - at the start and after every change.

## 1. Sound classes and the mix (`/Game/Audio/Mix/`)

- Sound Classes: `SC_Master`; `SC_Music`, `SC_Effects`, `SC_Voice` with Parent Class = `SC_Master`.
- Sound Class Mix `SCM_Settings`: no adjusters (the C++ adds them), leave the rest default.
- Give the existing sound assets a class (Sound Wave / Sound Cue / MetaSound Source → Sound Class):
  - voices / monologue lines → `SC_Voice`;
  - music, ambience beds, the chase sting → `SC_Music`;
  - everything else (steps, doors, items, breath, stalker) → `SC_Effects`.
  List in the report which assets you changed. Don't change attenuation or volumes.

## 2. VHS strength (`/Game/Blueprints/Materials/`)

- `MPC_Horror`: add scalar **`VhsStrength`**, default **1**. Don't touch `Fear` or the other params.
- `M_PP_VHS`: at the very end, before Emissive Color:
  `Lerp(A = SceneTexture:PostProcessInput0 Color (the clean picture), B = the current final colour,
  Alpha = CollectionParameter MPC_Horror.VhsStrength)`. So 1 = today's look, 0 = clean.
  Keep the fear effects working at 1. If the graph can't be edited through MCP, stop and report.
- The built-in VHS settings on the Post Process Volume (grain, fringe...) stay as they are.

## 3. Project Settings → Game → Horror Template

| Field | Value |
|---|---|
| Main Menu Map | `/Game/Maps/Lvl_MainMenu` (set after step 6 creates it) |
| New Game Map | `/Game/Maps/Lvl_StalkerTest` (for now - the real first map later) |
| Game Slot | `Slot_0` (default; same as the controller's Default Save Slot) |
| Settings Sound Mix | `SCM_Settings` |
| Master / Music / Effects / Voice Sound Class | `SC_Master` / `SC_Music` / `SC_Effects` / `SC_Voice` |
| Horror Parameters | `MPC_Horror` |
| Vhs Strength Parameter | `VhsStrength` |

## 4. Shared widgets (`/Game/UI/Menu/`)

- **`WBP_MenuButton`** (plain `UserWidget`): a Button with a Text (exposed `Label` variable, Instance Editable),
  transparent background, off-white text ~26 pt, hover = brighter text + a small "> " in front, a short click
  sound (any UI click you find, class `SC_Effects`; skip if none). Event dispatcher `Clicked`.
  Make the Button the focus target (gamepad / keyboard navigation).
- **`WBP_Confirm`** (parent **HorrorMenuWidget**): dark panel over a 60 % black overlay, `MessageText`,
  buttons Yes / No (`WBP_MenuButton`). Dispatchers `Confirmed`, `Cancelled`. Function `Ask(Message)`: set the text,
  make it visible, focus No. Yes → collapse, call Confirmed. No → collapse, call Cancelled.
  **Event Back** → same as No.

## 5. `WBP_Settings` (parent **HorrorMenuWidget**)

Layout: title "SETTINGS", three tab buttons, a WidgetSwitcher with three pages, a bottom row with
"Reset to defaults" and "Back". Every option row = label left, control right (Slider with a value text, or a
CheckBox, or left / right arrows for a list).

- Variable `Working` (Horror Settings Data). **On Visibility to Visible** (or a function `Open` called by the parent):
  `Working = Get HorrorSettingsSubsystem → Get Settings`, then fill every control from `Working`.
- Every control changes its field in `Working`, then **Set Settings (Working, bSave = false)** - so the change
  is seen / heard at once.
- **Controls & camera** tab: Mouse sensitivity (0.1..3, shows ×1.00), Invert Y, Toggle crouch,
  Field of view (60..120, shows the degrees), Camera shake (0..100 %), Head bob.
- **Audio & subtitles** tab: Master, Music, Effects, Voice (0..100 %), Subtitles on / off, Subtitle size
  (50..200 %).
- **Picture** tab:
  - Horror Settings: Brightness (50..150 %), VHS filter (0..100 %).
  - Engine options through **Get Game User Settings**: Quality (Low / Medium / High / Epic → Set Overall
    Scalability Level 0..3), Window mode (Fullscreen / Windowed Fullscreen / Windowed → Set Fullscreen Mode),
    Resolution (list from Get Supported Fullscreen Resolutions → Set Screen Resolution), VSync (Set VSync
    Enabled), Frame limit (30 / 60 / 120 / 144 / Unlimited = 0 → Set Frame Rate Limit). Read the current values
    on open. These need an **Apply** button on this tab: Apply Settings (bCheckForCommandLineOverrides false).
- **Reset to defaults**: `Working = Get Default Settings`, Set Settings (Working, false), refill the controls.
  Engine options are not reset.
- **Back** button and **Event Back**: Get HorrorSettingsSubsystem → **Save Settings**, then call dispatcher
  `Closed` (the parent hides this widget).
- Keyboard / gamepad: the first control of the open tab gets focus on open.

## 6. Main menu map `/Game/Maps/Lvl_MainMenu`

- New empty level. A small dark room in the project's style: floor, 3 walls, ceiling, a bed or a desk with a
  chair, a window (dark outside), one dim warm lamp (Point Light, low intensity, small radius) - mostly darkness.
  Reuse meshes already in the project; engine cubes are fine for walls.
- A **Camera Actor** with tag **`MenuCamera`**: low, slightly tilted, looking at the lamp corner, FOV ~75.
- An unbound **Post Process Volume** with the same VHS setup as `Lvl_FirstPerson` (blendable `MI_PP_VHS`, same
  built-in grain / fringe / vignette / grading values; no outline needed). Exposure fixed (Min = Max), so the
  room doesn't brighten.
- Optional: a quiet room tone (Ambient Sound, class `SC_Music`, auto activate).
- Blueprints in `/Game/Blueprints/Menu/`:
  - `BP_MenuPlayerController` (parent `HorrorMenuPlayerController`): Menu Widget Class = `WBP_MainMenu`.
  - `GM_MainMenu` (parent `HorrorMenuGameMode`): Player Controller Class = `BP_MenuPlayerController`.
- World Settings → GameMode Override = `GM_MainMenu`. Save the level.

## 7. `WBP_MainMenu` (parent **HorrorMenuWidget**)

- Left side, vertically centred, ~120 px from the left edge: the game title (big, off-white, slightly
  transparent; placeholder "HORROR TEMPLATE"), then `WBP_MenuButton`s: **Continue**, **New Game**, **Settings**,
  **Quit**. Bottom-left: small grey version text "v0.1".
- Children: `WBP_Settings` (Collapsed), `WBP_Confirm` (Collapsed), over everything.
- **Event Construct**: Continue visible only if **Has Saved Game**; focus the first visible button.
- Continue → **Continue Game**.
- New Game → if Has Saved Game: Confirm.Ask("Start a new game? Your current progress will be lost.") and on
  Confirmed → **Start New Game**; otherwise Start New Game at once.
- Settings → hide the buttons, show `WBP_Settings` (Open + focus); on its `Closed` → collapse it, show the
  buttons, focus Settings.
- Quit → **Quit Game**.
- **Event Back**: if Settings or Confirm is open, they handle it themselves; otherwise do nothing.

## 8. `WBP_Pause` (parent **HorrorMenuWidget**)

- Full-screen black 55 % overlay, "PAUSED" title, buttons: **Resume**, **Settings**, **Main Menu**, **Quit**.
  Children `WBP_Settings` and `WBP_Confirm` as in the main menu.
- Resume → Get Owning Player → cast to `HorrorMainPlayerController` → **Close Pause Menu**.
- Main Menu → Confirm.Ask("Return to the main menu? Progress since the last autosave will be lost.") →
  Confirmed → **Return To Main Menu**.
- Quit → Confirm.Ask("Quit the game? Progress since the last autosave will be lost.") → Confirmed → **Quit Game**.
- **Event Back** → Close Pause Menu (Settings / Confirm handle their own Back first).
- Keyboard / gamepad: set Resume as the widget's **Desired Focus Widget**, so it gets focus each time the
  controller shows the menu.

## 9. Game wiring

- `BP_MainHorrorPlayerController`: **Pause Menu Class = `WBP_Pause`**.
- `WBP_HUD` → **Event Settings Changed (Settings)**: subtitle font size = 22 × Subtitle Scale for
  `SubtitleText` and 15 × Subtitle Scale for `SubtitleSpeaker` (Get Font → Set Size → Set Font).
  Make it a function `ApplySubtitleScale(Scale)`.
- Compile and save everything.

## 10. Ask the user first (other Config files)

Ask in chat before each; skip it if they say no:
- Project Settings → **Maps & Modes** → Game Default Map = `Lvl_MainMenu` (writes `DefaultEngine.ini`;
  Editor Startup Map stays).
- Project Settings → **Audio** → Default Sound Class = `SC_Effects` (sounds without a class follow the
  Effects volume; writes `DefaultEngine.ini`).

## 11. Report

List: created assets, the sound assets that got a class, what was done in `M_PP_VHS`, the step 10 answers,
and anything you couldn't do (e.g. widget animations - MCP can't create them; say where a hand-made fade would go).

## Test (the user, in PIE)

1. In the editor: Editor Preferences → Keyboard Shortcuts → Play World → **Stop**: change Escape to
   Shift+Escape, otherwise Esc ends PIE instead of opening the pause menu.
2. Play `Lvl_MainMenu`: the room through the VHS filter, menu on top, cursor visible. Settings: every slider
   works at once (sound, brightness, VHS; FOV is seen in the game). Stop, play again: the settings are kept.
3. New Game → `Lvl_StalkerTest`. Esc → pause (the stalker freezes), Settings in pause, Resume.
4. Reach an autosave (a quest step with bAutoSave), Main Menu → Continue loads it.
5. Esc while inspecting an item puts it back (no pause); Esc in a wardrobe now pauses (E gets out).
