# Phone — fix 2: natural wrist (hand rotation from finger / palm directions)

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++.

## What changed in C++

- The hand no longer copies the Grip's rotation. `UHorrorPlayerAnimInstance` reads the `hand_r` bone's own axes
  from the arms mesh reference pose (`middle_01_r`, `index_01_r`, `pinky_01_r`) and turns the phone's
  **`HandFingerDirection`** (default (0, -0.7, 0.7): fingers up and to the left edge) and **`HandPalmDirection`**
  (default (-1, 0, 0): palm against the back) into the `hand_r` rotation. Both are in the Grip's space
  (`BP_Phone` → Class Defaults → Phone | Hand).
- `Grip` default location is now **(3, 4, -5)** (wrist lower right behind the phone), rotation (0, 0, 0).

## 1. Reset the Grip

`BP_Phone` → `Grip`: set Location (3, 4, -5) and Rotation (0, 0, 0) (or reset both to the parent default).
Report what it was before.

## 2. Check the arms skeleton

Report whether the first person arms mesh's skeleton has the bones `hand_r`, `middle_01_r`, `index_01_r`,
`pinky_01_r` (if any is missing the code falls back to the Grip rotation).

## 3. Test in PIE (report; the user judges the look)

- Tab: the palm is on the back of the phone, fingers towards the upper left edge, wrist straight.
- If the palm faces away from the phone (back of the hand on the phone), set `HandPalmDirection` to (1, 0, 0).
- Small corrections: move `Grip` a few cm, or change `HandFingerDirection` (e.g. (0, -1, 0.3) = fingers more to
  the left). Report the final values.
