# Peek / lean: check and tune `BP_Wardrobe` and `BP_Bed`

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools and never edit `.uasset` files directly.
- Don't launch or close the editor, and don't change C++ or `Config/*.ini`.
- Only the two Blueprints below change: `/Game/Blueprints/InteractablePlace/BP_Wardrobe` and `BP_Bed`.
- Placed instances in levels: only report if they override any of these values, don't change them.
- If something doesn't match, stop and report.

## What changed in C++ (read `Interaction/Public/HidingSpot.h`)

While peeking (LMB):
- The look limits blend from `YawLimit` / `PitchLimit` to `PeekYawLimit` / `PeekPitchLimit`.
- Looking to a side leans out:
  - the peek target moves sideways by up to `PeekSideShift` (cm);
  - the door on that side opens up to `PeekLookDoorAngle` more, on top of `PeekDoorAngle`.
- The camera still stops `PeekClearance` cm before anything in its way: a sphere sweep from the rest pose
  to the (shifted) PeekPoint, ignoring `SpotMesh` but not the doors.
- `PeekExposure` / `LeanExposure` decide how well the stalker sees a peeking / leaning face.

Which door is "left" or "right" is worked out automatically from the doors' bounds against the camera's
rest view.

## 1. Report the current state first

For both Blueprints, list (class defaults in the Blueprint):
- relative locations / rotations of `HideCamera`, `PeekPoint`, `ExitPoint`, `EntryPoint`, `DoorA`, `DoorB`;
- each door mesh's bounds (size, and where the pivot / hinge is relative to the leaf);
- `SpotMesh` bounds;
- `YawLimit`, `PitchLimit`, `PeekYawLimit`, `PeekPitchLimit`, `PeekSideShift`, `PeekClearance`, `PeekSpeed`,
  `PeekDoorAngle`, `PeekLookDoorAngle`, `DoorAOpenAngle`, `DoorBOpenAngle`, `PeekExposure`, `LeanExposure`;
- which of these values differ from the C++ default (overridden in the Blueprint).

## 2. `BP_Wardrobe`

Problem: peeking used to stop the camera behind an almost shut crack, so nothing was visible.

Set these values:
- **PeekPoint**:
  - X = where the two doors meet (between the hinges; CLAUDE.md says the doors meet at X 50);
  - Z = the HideCamera's Z (eye height, 160);
  - Y = 2 cm behind the inner face of the closed doors, inside the wardrobe. Work the inner face out from
    the door meshes' bounds and the doors' Y.

  The sweep keeps the camera `PeekClearance` away from the doors, so it can't poke into them.
- `PeekDoorAngle` **20** (a crack you can see through when looking straight ahead).
- `PeekLookDoorAngle` **40**. The two must stay ≤ |`DoorAOpenAngle`| (70): 20 + 40 = 60 is fine.
- `PeekYawLimit` **80**, `PeekPitchLimit` **35**.
- `PeekSideShift` **15**.
- `PeekClearance` keep **12** (it must stay above the 10 cm near clip).
- `PeekExposure` **0.35**, `LeanExposure` **0.8** (the C++ defaults; reset them if overridden).
- Don't touch `YawLimit` / `PitchLimit` (inside, not peeking), the camera, `EntryPoint`, `ExitPoint` or the
  doors' open angles.

Check the geometry and report:
- the PeekPoint is between the HideCamera and the doors, and inside `SpotMesh`'s bounds;
- shifted 15 cm to either side it is still inside the wardrobe's inner width (not in a side wall);
- the door leaves at 20° and at 60° open outwards, away from the camera, given the open angle signs and
  the hinge positions. A leaf swinging inwards would hit the camera.

## 3. `BP_Bed`

Lying under the bed: the face should reach close to the edge the player faces (the `ExitPoint` side).

Set these values:
- **PeekPoint**:
  - Y = 15 cm inside the bed's edge on the ExitPoint side (from the `SpotMesh` bounds);
  - X = the HideCamera's X;
  - Z = the HideCamera's Z (14).
- Check that the bed frame's underside is above Z 14 + 12 at that point. If the frame is lower, report it;
  the sweep ignores the bed mesh, so the camera would clip the frame visually.
- `PeekYawLimit` **70**, `PeekPitchLimit` **15** (you can hardly look up lying flat).
- `PeekSideShift` **15**.
- `PeekExposure` **0.25**, `LeanExposure` **0.55** (a face at floor level is harder to spot).
- `PeekDoorAngle` / `PeekLookDoorAngle`: leave them (no doors).
- Keep `PeekClearance` **12**. The floor is not ignored by the sweep, so the camera Z must stay ≥ 12 + 2.
  At 14 it fits. If it is lower, report it.

## 4. Compile, save, report

Compile and save both Blueprints. Report:
- the old → new value of everything you changed;
- the geometry checks from steps 2 and 3;
- any placed instance that overrides these values (don't change it);
- anything that didn't match these instructions.
