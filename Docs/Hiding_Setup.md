# Hiding spots — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++. If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- `AHidingSpot` (`Interaction/Public/HidingSpot.h`, parent `InteractiveObject`). Components:
  - `Root`;
  - `SpotMesh`;
  - `DoorA` / `DoorB` (optional doors that swing around their own Z);
  - `HideCamera` (the view inside, rest pose = its editor transform);
  - `PeekPoint` (camera location while LMB is held);
  - `ExitPoint` (an arrow on the floor: where the player stands and faces after leaving).

  Settings: `YawLimit`, `PitchLimit`, `EnterTime`, `ExitTime`, `PeekSpeed`, `DoorAOpenAngle`,
  `DoorBOpenAngle`, sounds, `HideText`.
- `UHidingComponent` on the pawn (`Hiding`). The HUD gets **Hidden Changed(bHidden)** and
  **Breath Changed(Breath, bHoldingBreath)** (`UI/Public/HorrorHUDWidget.h`).
- Controls inside a spot:
  - E or Esc leaves;
  - the mouse looks around within the limits;
  - LMB held peeks;
  - Space held holds the breath (it runs out after 6 s and the player gasps);
  - Q zooms.

## 0. Import (the user may have done it already)

Meshes are in `SourceArt/Hiding/`:
- `SM_Wardrobe_Body`;
- `SM_Wardrobe_DoorA` and `SM_Wardrobe_DoorB`;
- `SM_Bed`.

If they aren't in the Content Browser yet, ask the user to import them. Put them next to the other
test meshes, the same way as the door / power meshes.

## 1. `BP_Wardrobe` (parent `HidingSpot`)

Create it next to the other interactable Blueprints (where `BP_FuseBox` lives).

- `SpotMesh` = `SM_Wardrobe_Body`, at 0.
- `DoorA` = `SM_Wardrobe_DoorA`, at relative 0 (the body's origin is DoorA's hinge).
- `DoorB` = `SM_Wardrobe_DoorB`:
  - It goes on the other hinge: **1 m along the wardrobe's width**.
  - Find the axis from `SM_Wardrobe_Body`'s bounds: the axis with extent ≈ 100 cm is the width. The 60 cm
    one is the depth and the 200 cm one is the height.
  - Pick the sign so that DoorB ends up at the body's other front corner.
  - Report the location you set.
- Door swing: in the editor, rotate each door around Z temporarily. Find the sign that opens it outward,
  away from the body and not into it.
  - Set `DoorAOpenAngle` / `DoorBOpenAngle` to ±70 with those signs.
  - Put the doors back to 0 rotation.
- `HideCamera`:
  - inside the wardrobe, centred, about 25 cm behind the closed doors, 160 cm high;
  - facing the doors (towards the front);
  - FOV 90.
- `PeekPoint`: 4 cm behind the slit between the closed doors, same height.
- `ExitPoint`: on the floor, 70 cm in front of the doors, centred, with the arrow facing away from the
  wardrobe.
- `YawLimit` 50, `PitchLimit` 35. `HideText` "Hide".
- **Collision.** The doors must not block the player's capsule at ExitPoint, and the interaction trace
  (Visibility) must hit the body or the doors. Report the collision presets.

## 2. `BP_Bed` (parent `HidingSpot`)

- `SpotMesh` = `SM_Bed`.
- Leave `DoorA` / `DoorB` with no mesh.
- `HideCamera`: under the bed, centred, 14 cm above the floor, looking out towards one long side.
  The mesh is 200 cm long and 100 cm wide, so find the long sides from the bounds.
- `PeekPoint`: 30 cm closer to that long side, same height.
- `ExitPoint`: on the floor, 80 cm out from that long side, centred, with the arrow facing away from the
  bed.
- `YawLimit` 70, `PitchLimit` 12, `EnterTime` 0.9, `ExitTime` 0.8, `HideText` "Hide under the bed".

## 3. HUD (the controller's HUD Widget Class)

- **Hints panel** `HidingHints`, bottom centre, Collapsed by default:
  - text "E  Leave    LMB  Peek    Space  Hold breath    Q  Look closer".
  - **Event Hidden Changed**: show it when true, collapse it when false.
- **Breath bar** `BreathBar`: a ProgressBar of about 200 × 6 above the hints, Collapsed by default.
  - **Event Breath Changed**: Percent = Breath.
  - Visible while Breath < 0.999, otherwise Collapsed.
  - Tint it slightly red when Breath < 0.25.

## 4. Test level (ask the user first)

Offer to place one `BP_Wardrobe` against a wall and one `BP_Bed` in the current test level. Leave
room in front of each ExitPoint.

## 5. Report

- The assets created and changed, with their paths.
- The DoorB location and the door angle signs you found.
- The collision presets.
- Anything that didn't match these instructions.
