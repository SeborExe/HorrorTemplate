# UI animations (fades) — editor check

Work through MCP tools. Don't change C++. Don't touch Config files (the new settings live in Project Settings →
Game → Horror Template → **UI Fades** and work with their C++ defaults, nothing to save there). Don't start or close
the editor. If something doesn't match, stop and report.

This pass is almost all C++. The editor part only checks that the widget names the C++ looks for exist, and fixes a
name in a class default if it differs. **Don't rename widgets, don't add widget animations, don't change graphs.**

## What the C++ gives you

- `HorrorUIFade.h`: `FHorrorUIFader` (opacity fades on the core ticker, real time, works while paused),
  `FHorrorUIFadeWatch` (fades named children whenever their visibility changes between shown and Collapsed /
  Hidden), Blueprint nodes **Fade In Widget** / **Fade Out Widget** (category UI|Fade) for anything else.
- Project Settings → Horror Template → **UI Fades**: Enable UI Fades, UI Show Time 0.15, UI Hide Time 0.25,
  Menu Fade Time 0.2, Phone Page Fade Time 0.12, Phone Page Start Opacity 0.3, Dialogue Fade In Time 0.25,
  Continue Hint Blink Time 1.0, Continue Hint Min Opacity 0.25.
- `UHorrorHUDWidget` → class default **HUD|Fades → Faded Widgets** (name, show time, hide time; below 0 = the
  settings above). Defaults: `SubtitlePanel`, `WBP_PickupItemInfo` (0.1 / 0.12), `HidingHints`, `BreathBar`,
  `ControlHintText`, `PhoneBanner`, `CallBanner`, `JournalToast`, `ReadingPanel`, `JournalPanel`,
  `SceneText` (0.6 / 0.8), `GameOverPanel` (1.5 / 0). The graphs keep setting visibility as before; the C++ does the fade.
- `UHorrorPhoneWidget` → **Phone|Fades → Faded Widgets**: `NotificationBanner`, `InCallOverlay`, `TorchDim`
  (0.2 / 0.2). New callable **Play Page Transition**: the phone and its apps call it on every page change (app opened /
  closed, chat open / back, photo open / back, journal entry / page / back).
- `UHorrorMenuWidget`: every menu screen fades in when built and when **Set Visibility** shows it, and fades out
  before a hide takes effect (no input meanwhile). Class default **Fade Screen** (on). The pause menu fades out on close
  while the game already runs.
- `UHorrorDialogueWidget`: fades in when a conversation starts; an optional widget named **`ContinueHint`**
  (BindWidgetOptional, any widget type) blinks while shown.
- Missing names are skipped. At PIE start the log prints one line per widget with missing names:
  `LogHorrorTemplate: UI fades: '<widget>' has no child named <names> (skipped).`

## Steps

1. **WBP_HUD** (`/Game/UI/...`, parent `HorrorHUDWidget`): list the names of these children and compare with the
   Faded Widgets defaults above:
   - the interaction prompt / inspection hints widget inside `BottomStack` (expected instance name
     `WBP_PickupItemInfo`),
   - the scene text widget shown by **Show Scene Text** (expected `SceneText`),
   - `SubtitlePanel`, `HidingHints`, `BreathBar`, `ControlHintText`, `PhoneBanner`, `CallBanner`, `JournalToast`,
     `ReadingPanel`, `JournalPanel`, `GameOverPanel`.
   If a name differs, open WBP_HUD → Class Defaults → HUD|Fades → Faded Widgets and change that entry's
   **Widget Name** to the real name (keep its times). If a widget doesn't exist at all, leave the entry (it is skipped).
   Don't touch the other entries.
2. **WBP_HUD graphs**: check that nothing in the graphs animates **Render Opacity** of the widgets in step 1 (a
   Set Render Opacity node on them). Report any you find; don't change them.
3. **WBP_Phone** (parent `HorrorPhoneWidget`): check `NotificationBanner`, `InCallOverlay`, `TorchDim` exist. Fix a
   differing name in Class Defaults → Phone|Fades → Faded Widgets as in step 1.
4. **WBP_Dialogue** (parent `HorrorDialogueWidget`): check the continue marker is named exactly `ContinueHint`
   (CLAUDE.md says so). Compile WBP_Dialogue so the optional binding is picked up. If it has another name, report it
   (don't rename).
5. **Menus**: report the parent class of `WBP_MainMenu`, `WBP_Pause`, `WBP_Settings`, `WBP_Confirm` (all should be
   `HorrorMenuWidget` or a child of it). No change.
6. Compile and save only the widgets you changed (and WBP_Dialogue from step 4).
7. PIE in `Lvl_StalkerTest` for a few seconds, then stop. Copy every `UI fades:` log line into the report.

## Report

- Names found / fixed in WBP_HUD and WBP_Phone (old → new), `ContinueHint` status, parents of the menu screens.
- Render Opacity nodes found in step 2 (if any).
- The `UI fades:` log lines from step 7.

## Test (the user, in PIE)

- Look at and away from a door / item: the prompt fades in and out quickly, no pop.
- Monologue trigger: subtitle fades in, fades out at the end; two lines in a row don't flicker.
- Read a note (ReadingPanel), open / close the journal (J), pick up a new note (JournalToast fades out after 2.5 s).
- Hide in the wardrobe: hints and the breath bar fade.
- Fuse box: the control hint at the bottom fades.
- Phone: message banner and call banner fade (HUD and on the phone screen); opening / closing apps, a chat, a photo,
  a journal entry gives a short dim-and-settle of the screen; the torch dim fades.
- Esc: the pause menu fades in; Resume / Esc: the game moves at once while the menu fades out; Esc again quickly
  during the fade-out brings it back. Settings / Confirm inside fade too.
- Talk to the Stranger: the dialogue view fades in, the ▼ hint blinks.
- Get caught: the "They found you" panel fades in over 1.5 s on the black screen.
- Project Settings → Horror Template → UI Fades → Enable UI Fades off: everything pops as before.
