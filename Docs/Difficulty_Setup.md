# Difficulty choice on New Game: editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++ or `Config/*.ini`.
- Don't launch or close the editor.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- `Story/Public/HorrorDifficulty.h`:
  - `EHorrorDifficulty` Easy / Normal / Hard.
  - `UHorrorDifficultySubsystem` (BP "Get HorrorDifficultySubsystem"): Get Difficulty, Set Difficulty,
    On Difficulty Changed, static Get Difficulty Display Name.
  - It stores the difficulty in the save (SaveKit session metadata "Difficulty") and reads it back on Continue
    and on the Game Over reload.
- `UHorrorGameFlowLibrary`:
  - **Start New Game** has a new pin **Difficulty** (default Normal).
  - New: **Get Saved Game Difficulty** (out Difficulty, returns false when there is no save).
- `AStalkerCharacter`:
  - Intelligence = the Normal level. Easy = one preset lower, Hard = one higher (clamped Super Stupid .. Genius).
  - **None (hand-set values) is not changed by the difficulty.**
  - New: `bAffectedByDifficulty` (default on), Get Effective Intelligence, Get Intelligence For Difficulty.
  - New: **Spawn Stalker** (Stalker Class, Location on the floor, Rotation, Route, bStartActive) and
    **Spawn Stalker At** (Spawn Point actor). The return value is typed as the class you pass.
  - Debug text (`Horror.Stalker.Debug 1`) now shows the effective intelligence.

## 1. `WBP_Difficulty` (`/Game/UI/Menu/`, parent **HorrorMenuWidget**)

Same style as `WBP_Confirm` / `WBP_Settings` (dark panel, off-white text).
- Title "SELECT DIFFICULTY".
- Three `WBP_MenuButton`s, each with a small grey line under it:
  - **Easy** - "It notices you later and gives up sooner."
  - **Normal** - "The intended experience."
  - **Hard** - "It sees and hears more, and searches longer."
- A **Back** button.
- Dispatchers `Chosen (Difficulty: EHorrorDifficulty)` and `Cancelled`.
- Function `Open`: make it visible and focus **Normal**. Each button → collapse it, then call Chosen with its value.
  Back button and **Event Back** → collapse it, then call Cancelled.

## 2. `WBP_MainMenu`

- Add `WBP_Difficulty` as a child (Collapsed, above the buttons, like Settings).
- New Game:
  - with a save: Confirm.Ask (as now) → Confirmed → hide the buttons, Difficulty.Open;
  - without a save: hide the buttons, Difficulty.Open.
- Difficulty.Chosen → **Start New Game (Difficulty)**. Difficulty.Cancelled → show the buttons, focus New Game.
- Continue label: on Construct, if **Get Saved Game Difficulty** is true, set the button's Label to
  "Continue (" + Get Difficulty Display Name + ")". If `WBP_MenuButton` has no way to set the label after
  construct, add a `SetLabel(Text)` function to it.

## 3. `WBP_Pause`

Add a small grey text under "PAUSED": "Difficulty: " + Get Difficulty Display Name (Get HorrorDifficultySubsystem
→ Get Difficulty). Set it on Construct and when the menu is shown.

## 4. Stalkers: check Intelligence

List `Intelligence` and `bAffectedByDifficulty` of the stalker Blueprint(s) and of every stalker placed in
`Lvl_StalkerTest`.
- If any has **None**, the difficulty does nothing for it. Ask the user whether to set **Normal** (its values are
  the C++ defaults, so hand-made changes would be overwritten). Change nothing without the answer.

Compile and save everything. Report what was created and changed.

## Test (the user, in PIE, `Horror.Stalker.Debug 1`)

1. Main menu → New Game → Easy: a Normal stalker shows `[Stupid]`. New Game → Hard: `[Smart]`.
   A Genius stalker stays `[Genius]` on Hard.
2. Reach an autosave on Hard → Main Menu: Continue shows "Continue (Hard)" → after loading, still `[Smart]`.
3. Get caught (Game Over reload) → still Hard.
4. Pause shows the difficulty.
5. Spawn: in a Level Blueprint or trigger, **Spawn Stalker At** (your stalker BP, a Target Point on the floor,
   a route) → it appears standing on the floor and walks the route. Its intelligence follows the difficulty.
