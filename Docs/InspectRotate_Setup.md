# Inspect rotate on LMB drag — editor setup

Work through MCP tools. Don't change C++. Don't touch Config files (only Project Settings → Game → Horror Template,
and nothing is needed there). Don't start or close the editor. If something doesn't match, stop and report.

The rotation itself is all C++. The editor part only checks the LMB input and adds a rotate hint to the inspection
hints in the HUD. **Don't rename widgets, don't change other graphs.**

## What the C++ gives you

- `UInteractionComponent` (on the player pawn, component `Interaction`):
  - an inspected item turns **only while LMB is held**: hold LMB and move the mouse. Without LMB the mouse does
    nothing (the camera stays locked during inspection, as before).
  - new property **Interaction → Require Drag To Rotate** (on by default; off = the old behaviour, any mouse move
    turns the item).
  - `SetInspectDragging(bool)` (BlueprintCallable) and `IsInspectDragging()` (BlueprintPure) - the pawn calls the
    setter from LMB pressed / released. The drag is cleared when inspection starts / ends, on pickup and when
    reading starts.
  - `InspectRotationSpeed` (1.0) and the mouse sensitivity from the settings still scale the rotation.
- `AHorrorPlayerPawn`: `UseLeftAction` (LMB) **Started** while inspecting → `SetInspectDragging(true)` (no hand item
  use); **Completed / Canceled** → `SetInspectDragging(false)`. While reading a note LMB still turns pages.

## Steps

1. **Input check.** Open the pawn Blueprint used by the game (parent `HorrorPlayerPawn`) and note the input action
   set in **Use Left Action**. Open that input action and its mapping in `IMC_Default`:
   - it must be mapped to **Left Mouse Button**;
   - there must be **no Pressed / Released / Tap trigger** on the action or on the mapping (no trigger, or `Down`,
     is fine). A Pressed trigger would end the drag one frame after it starts. The wardrobe peek uses the same
     hold, so it is most likely already right. If a trigger is there, **stop and report** (don't change it).
2. **Rotate hint.** In `WBP_HUD` find the inspection hints (the `WBP_PickupItemInfo` widget inside `BottomStack`,
   filled from **Inspection Changed (bInspecting, Item, bCanPickUp)**). Find where the hint text for inspecting is
   built (e.g. "[E] Pick up", "[Esc] Put back").
   - Add **`Hold [LMB] Rotate`** to it, in the same style and order as the existing hints, shown in both cases
     (`bCanPickUp` true or false). Example result: `[E] Pick up   Hold [LMB] Rotate   [Esc] Put back`.
   - Keep notes working: `ApplyNoteInspectHint` adds "Click [E] to read" after the inspection hints - leave it, the
     rotate hint just stays in the list before it.
   - If the hints are not plain text you can extend (e.g. icons per key), add one more entry the same way the others
     are added. If you can't find where they are built, **stop and report** what you see.
3. Compile and save the changed Blueprints.

## Report

- The input action name, its LMB mapping and triggers (or "none").
- Where the hint text lives and the final text (both `bCanPickUp` cases).

## Test (the user, in PIE)

- Pick up / look at an item (E): moving the mouse alone does nothing, the item and camera stay still.
- Hold LMB and move the mouse: the item turns; release LMB: it stops at once.
- Holding LMB while it flies up to the camera: it starts turning once it arrives, no jump.
- E picks it up, Esc puts it back as before; LMB during inspection doesn't toggle the flashlight.
- A note: hold LMB to turn it, E to read; while reading LMB / RMB turn pages and nothing rotates.
- The HUD shows `Hold [LMB] Rotate` during inspection.
- Optional: on the pawn's `Interaction` component untick **Require Drag To Rotate** → the old free rotation is back.
