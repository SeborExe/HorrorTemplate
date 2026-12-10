# Settings widget fix: values saved as zeros

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++ or `Config/*.ini`.
- Don't launch or close the editor.

## The bug (first PIE test, Dec 10 2026)

`WBP_Settings` saved this into the user's GameUserSettings.ini:

```
Settings=(FieldOfView=0,CameraShake=0,bHeadBob=False,MasterVolume=0,MusicVolume=0,EffectsVolume=0,
          VoiceVolume=0,bSubtitles=False,SubtitleScale=0,Brightness=0,VhsStrength=0)
```

- Every field except MouseSensitivity / bInvertY / bToggleCrouch came out as 0 / false.
- On the next open, the settings showed FOV 0 and every slider at 0 %.
- New Game showed nothing, because the FOV was 0.

So somewhere a `Horror Settings Data` struct reaches **Set Settings** with most fields empty. Suspects:
- `ApplyFromControls` reads rows that are not filled yet: rows in collapsed tabs, rows whose Min / Max are set
  after `SetValue`, or a `GetValue` that returns 0 before its slider exists;
- a **Make Horror Settings Data** node with unconnected pins;
- `ApplyFromControls` / `CloseSettings` running before `Open` / `FillControls` have run, e.g. from Construct,
  a tab switch, or a row's `ValueChanged` firing while `FillControls` sets it.

The C++ now protects the game:
- values are clamped (FOV 60..120, subtitle size 0.5..2, brightness 0.5..1.5);
- a warning goes to the Output Log: "Set Settings: values out of range were clamped";
- the old broken save is dropped once (a settings version check).

Zero volumes and switched-off options are still valid values, though, so the widget itself must be fixed.

## 1. Find it

Read `WBP_Settings` (event graph and functions `Open`, `FillControls`, `ApplyFromControls`, `ResetToDefaults`,
`CloseSettings`, `ShowTab`), the three row widgets and the Settings parts of `WBP_MainMenu` / `WBP_Pause`.
List every node that calls **Set Settings** or **Save Settings**, or writes the `Working` variable, and say
where each one runs from. Say which of the suspects above it is (or what else).

## 2. Fix it: rules

- `Working` is the only source of truth:
  - **Open**: `Working = Get Settings`, then `FillControls(Working)`.
  - **Reset**: `Working = Get Default Settings`, then `FillControls`, then Set Settings.
- A row change updates **only its own field**: `Set Members in HorrorSettingsData` on `Working` with just that one
  pin exposed, then `Set Settings(Working, bSave = false)`. No `Make Horror Settings Data` anywhere.
  No rebuilding the whole struct from all rows. If `ApplyFromControls` does that, remove it or make it unused.
- Guard: a bool `bFilling` - true during `FillControls`; row handlers return at once while it is true.
- A row's `SetValue` must work before and after its Construct: store the value in a variable and apply it to the
  slider in Construct too, with Min / Max set before the value.
- Slider ranges = the real values:
  - Mouse sensitivity 0.1..3 (×1.00);
  - FOV 60..120 (deg);
  - Camera shake, Volumes and VHS 0..1 (shown ×100 %);
  - Subtitle size 0.5..2 (shown ×100 %);
  - Brightness 0.5..1.5 (shown ×100 %).
- `CloseSettings` = Save Settings + `Closed` only (no struct building).
- Compile and save every changed widget. List them.

## 3. Check (in PIE, report what you see)

1. Play `Lvl_MainMenu` → Settings, and check the defaults:
   - Controls: sensitivity ×1.00, FOV 90 deg, camera shake 100 %, head bob on.
   - Audio: all volumes 100 %, subtitles on, subtitle size 100 %.
   - Picture: brightness 100 %, VHS 100 %.
   - Output Log has one "Horror settings: saved version 0, expected 2 - using the defaults" warning (the
     old file is dropped).
2. Set FOV 100 and Music 50 %. Back, stop, play again → Settings shows FOV 100 and Music 50 %. Others unchanged.
3. Switch tabs, open / close Settings several times without touching anything → nothing changes. No
   "values out of range were clamped" warning in the Output Log at any point.
4. Reset to defaults → the defaults from step 1.
5. New Game → the game is visible (FOV 90).
