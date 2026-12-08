# Drop / throw items — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++.

## What the C++ gives you (read the headers)

- `AHorrorPlayerPawn` (`Player/Public/HorrorPlayerPawn.h`):
  - **`DropAction`**: G with no triggers. A tap drops the item in the right hand (or the two-handed
    item), else the left. Holding longer than `DropHoldThreshold` throws it, harder the longer it is
    held.
  - Getters: **`GetThrowCharge`** (0..1 while charging, -1 otherwise) and **`DropHeldItem(Charge)`**.
- `UInventoryComponent::DropItemActor` puts the item into the world with physics.
- `AItemBase` (`Items/Public/ItemBase.h`) has `ImpactSound`, `MinImpactSpeed`, `FullImpactSpeed`, and
  the BP events `Item Dropped(bThrown)` and `Item Impact(Speed, Location)`.

## 1. Input

- Create Input Action **`IA_Drop`** (Digital/bool, **no triggers**) next to the other `IA_*` actions.
- Add it to the mapping context in the player controller Blueprint's **Default Mapping Contexts**, mapped to
  **G** with no triggers or modifiers.
- In the player pawn Blueprint (child of `HorrorPlayerPawn`) set **Drop Action** = `IA_Drop`.

## 2. Item collision check (report, don't change)

A dropped item simulates physics, so its static mesh needs **simple collision**.

- Check the meshes used by every pick-up-able item Blueprint: `BP_Key`, the flashlight Blueprint, and
  any child of `ItemUsable` or `ItemEquippable`.
- For each one, report whether the mesh has simple collision (Collision → Simple Collision in the Static
  Mesh editor) and the item Blueprint's Mesh **Collision Presets**. It should block WorldStatic /
  WorldDynamic, e.g. `PhysicsActor` or `BlockAllDynamic`.
- List what is missing and ask before adding collision (e.g. Add Box Simplified Collision) or changing
  presets.

## 3. Throw charge bar (HUD)

In the HUD widget Blueprint (the controller's **HUD Widget Class**):

- Add a thin ProgressBar **`ThrowCharge`** (about 160 × 6) just below the crosshair, Collapsed by
  default, with a dim white fill.
- Each tick (Event Tick, or a binding on Percent / Visibility):
  - Get Owning Player Pawn → cast to `HorrorPlayerPawn` → **Get Throw Charge**.
  - Value < 0 → Collapsed.
  - Otherwise make it Visible with Percent = value.
- Keep it cheap: no new widgets per tick.

## 4. Report

- The assets created and changed, with their paths.
- The item collision findings from step 2.
- Anything that didn't match these instructions.
