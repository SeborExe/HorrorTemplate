# Menu focus highlight + phone camera performance — editor setup

Work through MCP tools. Don't change C++. Don't touch Config files (nothing in this pass needs Project Settings).
Don't start or close the editor. If something doesn't match, stop and report.

Two independent parts: **A** gives keyboard / gamepad focus the same look as the mouse hover in the menus
(audit UIX-2). **B** is C++ only (audit CAM-1); the editor part is a check and a measurement.

## What the C++ gives you

- `UHorrorMenuItemWidget` (`HorrorMenus.h`, abstract, parent for one focusable menu element):
  - Highlighted while it holds keyboard / gamepad focus (itself or any child, e.g. its Button or Slider) **or** the
    mouse is over it. Blueprint event **Highlight Changed (bNowHighlighted)** fires on every change and once after
    Construct with the starting state. Pure **Is Highlighted**.
  - **Focus On Hover** (class default, on): the mouse moves the focus to this element, so only one element is lit and
    the arrows / d-pad go on from the last pointed one. It focuses the **Desired Focus Widget** if one is set, else
    the widget itself when **Is Focusable** is on, else nothing (Slate would otherwise give the focus to the whole
    menu screen).
  - **Play Focus Sound** (on): when the focus arrives with the arrows / d-pad it plays the menu Hover sound. Focus set
    by a graph (screen opened) or by the mouse plays nothing, so the existing mouse hover sound in the Blueprint stays.
- `UHorrorPhoneCameraComponent` (on the controller as `PhoneCamera`): the scene capture no longer renders every
  frame while the camera view is up. The viewfinder is the player's own view (unchanged); the capture renders
  **View Warmup Frames** (2 since Dec 19 2026, was 8) when the view comes up, **Photo Warmup Frames** (8 since Dec 19 2026, was 4) after the shutter,
  then the shot is read. After a pause it starts its history fresh (camera cut, so exposure and anti-aliasing settle
  at once). **Viewfinder Capture Interval** (0) = extra captures while aiming (N = every Nth frame, 1 = the old
  every-frame behaviour). New category **Camera|Performance**.
- Console: `Horror.Phone.CaptureInterval` (-1 = the component value, 0 = only for the shot, 1 = every frame like
  before) for before / after measurements in one session.

## A. Menu focus highlight

### A1. Look first (report, change nothing yet)

For `/Game/UI/Menu/WBP_MenuButton`, `WBP_SettingSlider`, `WBP_SettingToggle`, `WBP_SettingChoice` report:

- parent class, **Is Focusable**, **Desired Focus Widget**;
- the inner Button / Slider / CheckBox names, and how focus reaches them today (Desired Focus Widget, an
  **On Focus Received** override, or the `FocusButton` / `FocusControl` function);
- what the Button's **On Hovered** / **On Unhovered** do in `WBP_MenuButton` (expected: brighter text + "> " in
  front, the Hover menu sound) and how `SetLabel` / `Label` build the text;
- any Blueprint variable or function already named `IsHighlighted`, `HighlightChanged`, `bFocusOnHover` or
  `bPlayFocusSound` (a clash would break the reparent: stop and report).

### A2. WBP_MenuButton

1. Reparent to **HorrorMenuItemWidget** (Class Settings → Parent Class). Compile and check that `Label`, `Clicked`,
   `SetLabel` and the click wiring survived.
2. Class defaults: **Is Focusable** = on, **Desired Focus Widget** = the inner Button. If focus was forwarded by an
   **On Focus Received** override, leave it (both send the focus to the same Button).
3. Move the hover look into **Event Highlight Changed**:
   - make one function `ApplyLook(Highlighted)`: Highlighted = the current hover look (brighter text, "> " + Label),
     not = the current normal look (Label only);
   - Event Highlight Changed → `ApplyLook(bNowHighlighted)`;
   - remove only the **look** changes from On Hovered / On Unhovered. Keep the **Play Menu Sound (Hover)** call on
     On Hovered. Delete On Unhovered if it becomes empty;
   - if `SetLabel` writes the text itself, end it with `ApplyLook(Is Highlighted)` so a relabel keeps the "> ".
4. Compile, save.

### A3. Settings rows (WBP_SettingSlider, WBP_SettingToggle, WBP_SettingChoice)

For each:

1. Reparent to **HorrorMenuItemWidget**; compile; check that its dispatchers (`ValueChanged` / `Toggled` / `Changed`)
   and functions (`SetValue`, `SetChecked`, `SetOptions`, `SetIndex`, `FocusControl`, ...) survived.
2. **Desired Focus Widget** = the control `FocusControl` focuses (the Slider, the CheckBox, the Choice's focus
   target). Leave **Is Focusable** as it is.
3. **Event Highlight Changed** → the row's label text: highlighted = the same bright colour as the menu button's hover
   text, not = its current colour. No "> " on rows. Nothing else changes (no new widgets).
4. Compile, save.

### A4. Check in PIE (Lvl_MainMenu)

- Arrow keys / d-pad move between Continue / New Game / Settings / Quit: exactly one button looks hovered, and the
  Hover sound plays on each step. Opening the menu plays no sound.
- Mouse over a button: it lights up, the previously lit one goes plain; arrows continue from it.
- Settings: Tab / arrows through rows light their labels; sliders still change with left / right.
- Report whether Slate also draws a dashed focus rectangle around the focused control. **Don't change Render Focus
  Rule** (it is in DefaultEngine.ini): only report it.

## B. Phone camera (check + measure, no changes)

1. `BP_MainHorrorPlayerController` → `PhoneCamera` → **Camera|Performance**: Photo Warmup Frames 8, View Warmup
   Frames 2, Viewfinder Capture Interval 0 (C++ defaults; report if the Blueprint overrides any).
2. PIE on `Lvl_StalkerTest`: phone up (TAB) → Camera app → wait for the camera view → take 2 photos (one Photo mode,
   one Flash), then one right after entering the view. Open Gallery: the photos show the scene (not black, not
   clearly darker than before). The log has no `Phone camera: the photo could not be read.`
3. Measurement (same spot, same direction, camera view up, still for ~5 s each), `stat unit`:
   - `Horror.Phone.CaptureInterval 1` (old behaviour): note Frame / Game / Draw / GPU;
   - `Horror.Phone.CaptureInterval -1` (new): note the same.
   - Also with the phone stowed, as the baseline.

## Report

- A1 findings, what was reparented, the Desired Focus Widget of each, any clash or missing function.
- A4 results, dashed focus rectangle yes / no.
- B: overrides found, photo check, the three `stat unit` readings.

## Test (the user, in PIE)

1. Main menu with keyboard only, then with a gamepad: the focused button looks like the hovered one, step sound on
   each move. Mouse and keyboard mixed: never two lit buttons.
2. Pause menu (Esc) and Settings: the same; Back / Esc still close as before.
3. Phone camera: aim around for a while; frame time like with the phone stowed (`stat unit`). Shutter: the photo comes
   a moment later (about 0.07 s); compare a few photos with the viewfinder, in a dark room and with Flash and Night.
4. If photos look worse than before (darker, noisy): raise **Photo Warmup Frames** (e.g. 8) or set **Viewfinder
   Capture Interval** to 3 on `PhoneCamera`, and tell me which helped.
