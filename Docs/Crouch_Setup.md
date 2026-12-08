# Crouch — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++.

## What the C++ gives you (read the headers)

- `AHorrorPlayerPawn` (`Player/Public/HorrorPlayerPawn.h`) has:
  - **`CrouchAction`**: hold to crouch, or a toggle with `bToggleCrouch`;
  - **`SetCrouching(bool)`**.
- Behaviour:
  - Sprinting or jumping while crouched stands the player up.
  - Standing up under a low ceiling waits until there is room.
- The constructor sets these on Character Movement:
  - **Nav Agent → Can Crouch** = true;
  - **Crouched Half Height** = 55;
  - **Max Walk Speed Crouched** = 90.
- `UHeadBobComponent` lowers the arms mesh and the camera by `CrouchViewDrop` (60 cm) while crouched.
  Crouched steps bob less and are quieter.

## 1. Input

- Create Input Action **`IA_Crouch`** (Digital/bool, **no triggers**) next to the other `IA_*` actions.
- Add it to the mapping context in the player controller Blueprint's **Default Mapping Contexts**.
  Map it to **Left Ctrl** and also **C**, with no triggers or modifiers.
- In the player pawn Blueprint (child of `HorrorPlayerPawn`) set **Crouch Action** = `IA_Crouch`.

## 2. Check the pawn Blueprint (report, change nothing without asking)

A Blueprint can override C++ defaults. In the pawn Blueprint's **Character Movement** component, report:

- Nav Movement → Nav Agent Props → **Can Crouch**: must be true. If the Blueprint overrides it to false,
  ask before resetting it to the parent default.
- **Crouched Half Height** and **Max Walk Speed Crouched**: report the values.
- The **First Person Mesh** relative location: report it. The head bob uses it as the standing height.

## 3. Test level (optional, ask first)

If the user agrees, add a low obstacle to the current test level to crawl under: a cube about
200 × 200 × 10 cm with its bottom at 120 cm, standing on 4 thin legs.

## 4. Report

- The assets created and changed, with their paths.
- The findings from step 2.
