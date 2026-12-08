# Focus zoom (Q) — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++.

## What the C++ gives you

- `AHorrorPlayerPawn` has a new component **`FocusZoom`** (`UFocusZoomComponent`,
  `Player/Public/FocusZoomComponent.h`).
- It also has **`ZoomAction`**: hold Q and the camera FOV eases to `× ZoomFOVScale` (0.85). Releasing Q
  eases it back. Look speed scales down with the zoom.

## 1. Input

- Create Input Action **`IA_Zoom`** (Digital/bool, **no triggers**) next to the other `IA_*` actions.
- Add it to the mapping context in the player controller Blueprint's **Default Mapping Contexts**,
  mapped to **Q** with no triggers or modifiers.
- In the player pawn Blueprint (child of `HorrorPlayerPawn`) set **Zoom Action** = `IA_Zoom`.

## 2. Check (report only)

- Report the pawn camera's **Field Of View** (the zoom starts from it) and its **First Person Field Of
  View**.
- Report anything in Blueprints that sets the camera's Field Of View at runtime. It would fight the
  zoom.

## 3. Report

- The assets created and changed.
- The findings from step 2.
