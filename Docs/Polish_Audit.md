# Polish Audit — HorrorTemplate (2026-12-17)

Read-only review of every system before the next feature stage. Nothing was changed in code or assets.
Sources: `CLAUDE.md`, `Docs/ROADMAP.md`, `Docs/HANDOFF.md`, every `*_Setup.md` / `*_Fix_*.md` note, and the C++ in
`HorrorTemplate/Source/HorrorTemplate/` (AI, Camera, Events, Interaction, Items, Phone, Player, Power, Story, UI).
`Content/` was not opened (project rule), so Blueprint / widget state comes from the notes in `CLAUDE.md`.

## Legend

- **Priority:** **High** = the player notices it within minutes, or it is visibly broken. **Medium** = noticeable
  on a closer look, or it makes a demo feel unfinished. **Low** = nice to have, or tech debt.
- **Effort:** **S** = up to ~1 h of C++ or one short Rider step. **M** = about half a day, or C++ plus a Rider setup.
  **L** = a day or more, or it needs new assets (models, animations, sounds).
- **Editor:** **No** = C++ only. **Rider** = a `Docs/<Name>_Setup.md` step for Claude Code in Rider.
  **Assets** = needs files the project doesn't have yet (sounds, meshes, animations).

## Summary — the five biggest levers

1. **There is no sound at all.** The project has one sound asset (the template's weapon fire). About 57 sound
   slots in C++ are empty: footsteps, doors, phone, messages, calls, camera, fuse box, hiding, stalker, music,
   heartbeat, dialogue babble. Nothing else would change the feel of the game as much. (AUD-1)
2. **No UI animation anywhere.** Subtitles, banners, the journal toast, the game-over panel, menus and phone pages
   pop in and out. MCP can't create widget animations, so a small C++ fade helper is the practical fix. (UIX-1)
3. **The hand doesn't hold the phone in close-up apps** (Messages, Gallery, Journal, Phone): only a sliver of the
   hand shows at the bottom right. It is on screen every time the phone is used. (PHN-1)
4. **Placeholders that read as "prototype":** flashlight hold pose copied from a pistol pose, no equip animation,
   cube switches in the fuse box, engine controller mesh as the key, mannequin stalker and NPC. (PLR-3, PWR-1,
   INT-5, STK-1, NPC-1)
5. **Hard cuts in the flow:** inspected items snap to the camera, level changes (New Game, Continue, back to menu)
   have no fade and a level never fades in, the outline shows through walls. (INT-1, HUD-2, INT-2)

## 1. Audio (cross-cutting)

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| AUD-1 | **Fill every empty sound slot.** Footsteps per surface (`UHeadBobComponent::FootstepSounds`, needs physical surface types), doors (open / close / creak / locked / slam / bolt), item impact, note read, hiding (enter / exit / gasp), fuse box (lid, power down / up, switch flip, mistake, reset, solved), phone (raise / stow / navigate / select / back), messages (notification / received / sent), calls (ring / answer / hang up), camera (shutter, flash), heartbeat, dialogue babble, stalker (steps, breathing, voices, chase sting, tension / chase music per `Stalker_Audio_Setup.md`), jumpscare. One Rider doc maps files to slots. Suggest one CC0 pack to start. | High | M | Rider + Assets |
| AUD-2 | **Ambience.** No room tone or ambient zones exist. Option A: level `AmbientSound` actors + Audio Volumes with reverb (editor only). Option B: a small C++ `AHorrorAmbienceZone` (crossfade between zones, quieter variant while the power is out). | Medium | S–M | Rider + Assets |
| AUD-3 | **Power-aware hum.** `ULampComponent` has no hum slot; a buzzing lamp / fridge that goes silent on `TripPower` sells the outage. Add `HumSound` (3D, looped, stops when unlit). | Medium | S | Rider + Assets |
| AUD-4 | **NPC footsteps.** `AHorrorNPC` makes no sound when walking (the stalker has `UStalkerSoundComponent`). Reuse its footstep code. | Low | S | Rider + Assets |
| AUD-5 | **Phone buzz.** Vibration is visual only (`SetVibrating`). Add a buzz sound while it vibrates (also as AI noise when ringing, which already exists as `RingNoiseLoudness`). | Low | S | Assets |
| AUD-6 | **Menu UI sounds** (hover / click / back) on `WBP_MenuButton` and settings rows. | Low | S | Rider + Assets |

## 2. UI and HUD

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| UIX-1 | **Fades for everything that pops:** subtitle, interaction prompt, journal toast, phone and call banners, game-over panel (1.5 s fade "to be added by hand"), dialogue continue hint (blink), scene text. Proposal: C++ `FadeWidget(Widget, TargetOpacity, Time)` in `UHorrorHUDWidget` (ticked by the widget, works while paused), BP just calls it; no widget animations needed. | High | M | Rider |
| UIX-2 | **Keyboard / gamepad focus highlight** in menus (`WBP_MenuButton` only reacts to hover). | Medium | S | Rider |
| HUD-1 | **Key rebinding** is missing from Settings. The engine has Enhanced Input user settings (`EnhancedInput/Public/UserSettings`; API to be checked in the 5.9 source before use). | Low | M | Rider |
| HUD-2 | **Fade on level change:** `StartNewGame`, `ContinueGame`, `ReturnToMainMenu` open the level directly, so the switch is a hard cut with a hitch (only Game Over fades out). Fade out (`USceneControlComponent::FadeOut`, audio too) and then open; fade in from black when a game level starts (after a load too). | Medium | S | No |
| HUD-3 | **Phone page transitions** in `WBP_Phone` (home ↔ app, list ↔ chat) are instant. A short slide or fade via the UIX-1 helper. | Low | M | Rider |

## 3. Player feel and items

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| PLR-1 | **Idle breathing sway.** `UHeadBobComponent` only moves the camera while walking; standing still is perfectly static. Add a slow breathing offset, stronger with fear (`UFearComponent`) and right after a sprint. | Medium | S | No |
| PLR-3 | **Hand poses:** `MM_Flashlight_Hold` is a copy of the pistol ADS pose; no equip / unequip motion (items snap into the hand); left-hand pose branch not wired in `ABP_HorrorPlayer`. Quick win: procedural lower / raise on equip in C++ (like the phone). Full fix: real hold poses. | Medium | M (proc.) / L (anims) | Rider (+ Assets) |
| INT-1 | **Inspect fly-in / fly-out.** `BeginInspect` attaches the item to the camera and sets its pose at once; put-back snaps too. Lerp from the world pose to the inspect pose over ~0.25 s, and back. | Medium | S–M | No |
| INT-2 | **Outline through walls.** `M_PP_Outline` has no depth test, so a highlighted item glows through occluders. Compare custom depth with scene depth in the material. | Medium | S | Rider |
| INT-3 | **Small items are hard to aim at.** Focus is a single line trace (250 cm). Add a thin sphere sweep (3–5 cm) as a fallback when the line misses. | Low | S | No |
| INT-4 | **Pickup feedback:** no pickup sound slot on items / inventory. Add `PickupSound` on `AItemBase`. | Low | S | Assets |
| INT-5 | **`BP_Key` uses the engine mesh `VivePreControllerMesh`.** Generate a key mesh like the other SourceArt models. | Low | S | Rider |
| DOR-1 | Door handle doesn't move on open / rattle (no handle component). | Low | S | Rider |

## 4. Power and fuse box

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| PWR-0 | **Status housekeeping:** ROADMAP still shows the minigame as 🔨 and CLAUDE.md says Fix 1-2 wait for a test. If today's "działa" covers them, tick ✅ in both. | High | S | No |
| PWR-1 | **Switches are scaled engine cubes** with TextRender labels. Generate a breaker switch + panel mesh pair in `SourceArt/Power/` (same pattern as the lamp / lid pairs). | Medium | S–M | Rider |
| PWR-2 | **Mistake has no visual.** Only sound, noise and fear. Without adding Niagara: flash `MinigameLight` (and a small Impact shake) on a mistake, dim flicker of the box light while the switches reset. | Medium | S | No |
| PWR-3 | **Random order per playthrough** (fits the "randomness is scarier" preference): generate `SolutionOrder` on first use, save it, and let the note show it through a `{Order}` token in its text. | Low | M | Rider |
| PWR-4 | Lamp burnt-out / broken / scripted states are not saved (known limit). | Low | S | No |
| PWR-5 | With `bPlayerCanCutPower` an open lid can't be closed while powered (E cuts the power). | Low | S | No |

## 5. Phone

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| PHN-1 | **Hand not holding the phone in close-up apps.** Seen after Camera Fix 1: in Gallery and Messages only a sliver of the hand shows. Likely `ReadPose` (19, 0.5, -1.5) is closer than the arm can bend, so `FitPoseToArm` / the IK give up. Investigate with `Horror.Phone.Debug 1`, then either fit the read pose to the arm (elbow target for close-up) or a dedicated close-up hold. | High | M | Rider (debug check) |
| PHN-2 | **Battery at 0 % only kills the LED.** Screen, apps, camera and calls keep working, and using the screen doesn't drain. Decide: dead phone (black screen, "battery empty", no calls) + a way to charge (charger interactable / battery pickup). Same question for the flashlight (no battery pickup exists). | Medium | M | Rider |
| PHN-3 | **Clock is fixed** ("23:47", `SetClockText`). Let it run from a start time (saved), scriptable jumps for time skips (`Time Skip` node). Message / call timestamps would follow. | Low | S | No |
| PHN-4 | On-screen debug uses `AddOnScreenDebugMessage` (behind `Horror.Phone.Debug`), against the code convention. Switch to `DrawDebugString` / log, or document the exception. | Low | S | No |
| MSG-1 | **Creepier typing:** "typing…" that stops and starts again before a message (a pause, then typing again). Per-node option. | Low | S | No |
| MSG-2 | `UHorrorMessagesComponent` ticks every frame even with no conversation running. Enable tick only while a thread is waiting / typing / sending. | Low | S | No |
| CAM-1 | **Viewfinder cost:** render thread 13–15 ms vs 8 ms, GPU 8–9 vs 6 ms (measured Dec 13). The scene capture runs every frame with Lumen. Options: capture the viewfinder every 2nd frame, or show the main view + filter and capture only on the shutter. Measure before / after (`stat unit`, `csvprofile`). | Medium | M | No |
| CAM-2 | Photos are darker than the viewfinder; `PhotoBrightness` 1.3 matched in PIE but the asset keeps 1.0. Make 1.3 the default. | Low | S | No |

Calls and the Journal app had no issues beyond sounds (AUD-1) and transitions (HUD-3).

## 6. Stalker

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| STK-1 | **Animations** (already queue item 3): mannequin with `ABP_Unarmed`; no peek into hiding spots, no pull-out, no attack. The catch is a forced look at the head + game over. Needs a model choice first. | High | L | Rider + Assets |
| STK-2 | **Audio** is coded and waiting for files (🔨, `Stalker_Audio_Setup.md`). Part of AUD-1. | High | S | Rider + Assets |
| STK-3 | **Catch sequence:** no jumpscare sound (none in the project) and the game-over panel has no fade (UIX-1). Also consider a short camera jolt + VHS fear spike at the catch moment before the fade. | Medium | S | Rider |
| STK-4 | Bolted doors don't cut the NavMesh (known limit): it walks to the door and rattles. Reads well as behaviour; keep unless it looks silly in the demo map. | Low | M | No |

## 7. NPCs

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| NPC-1 | Mannequin model, `ABP_Unarmed` locomotion, no idle variation (fidgets, look-arounds while standing). | Medium | L | Rider + Assets |
| NPC-2 | No footsteps (AUD-4), barks are text only until voices exist. | Low | S | Assets |
| NPC-3 | `BP_TestTalker` (the old `AInteractiveObject` talker) is superseded by `AHorrorNPC`; remove it from `Lvl_StalkerTest` when the test map is cleaned. | Low | S | Rider |

## 8. Dialogue, monologue, subtitles

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| DLG-1 | Typewriter is silent: no babble sound and no voice lines. Part of AUD-1. | Medium | S | Assets |
| DLG-2 | Continue hint doesn't blink, subtitles have no fade-in (UIX-1). | Low | S | Rider |

## 9. Save, performance, tech debt

| ID | Item | Priority | Effort | Editor |
|---|---|---|---|---|
| TEC-1 | Known save limits: an item being inspected is saved floating in front of the camera; `AQuestTriggerVolume`'s consumed state isn't saved. Put the inspected item back in `OnPreSave`. | Low | S | No |
| TEC-2 | `Variant_Horror/` and `Variant_Shooter/` template code is still compiled (build time, StateTree deps). Remove once nothing references it (ask first). | Low | S | Rider |

## Suggested order

1. **Feel pass (C++ only, no assets, testable at once):** PHN-1 phone hand, INT-1 inspect fly-in, PLR-1 idle
   breathing, HUD-2 fade on level change, PWR-2 mistake flash, CAM-2 photo brightness, PWR-0 status tick.
2. **UI animation pass:** UIX-1 fade helper + wiring, UIX-2 focus highlight, HUD-3 phone transitions.
3. **Audio pass:** AUD-1..6 + STK-2 + DLG-1, once a sound pack is picked (the user gathers files, Rider maps them).
4. **Placeholder art:** PWR-1 switches, INT-5 key, INT-2 outline depth test, PLR-3 procedural equip.
5. **Phone design questions:** PHN-2 dead battery / charging, PHN-3 running clock, MSG-1 typing pauses.
6. **Performance:** CAM-1 viewfinder, MSG-2 tick.
7. **Animations** (big, needs assets): STK-1, NPC-1, PLR-3 real poses — together with queue item 3.
