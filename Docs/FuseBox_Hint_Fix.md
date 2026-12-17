# Fuse box minigame: control hint at the bottom (fix)

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++.
- `Config/*.ini`: don't touch.
- Don't launch or close the editor.
- If something doesn't match, stop and report.

## What the C++ gives you

- `UHorrorHUDWidget` has a new BP event **Control Hint Changed (bShowHint, HintText)**: show / hide a small line of
  keys at the bottom of the screen.
- `AFuseBox` now uses it for `Minigame Hint Text` ("[LMB] Flip switch    [Esc] Step back") instead of the scene
  text (which sat in the middle of the screen over the switches). Scene text is unchanged for scenes.

## Steps

1. Find the HUD widget Blueprint whose parent is `HorrorHUDWidget` (the one set as the controller's HUD class).
   Report its path.
2. Designer: add a **TextBlock** `ControlHintText` to the root canvas:
   - anchor bottom centre, alignment (0.5, 1.0), position (0, -12), Size To Content on;
   - the same font family as the subtitle text, size 14, white with opacity 0.8, shadow offset (1, 1) black 0.6,
     justification centre;
   - visibility **Collapsed** by default, ZOrder just under the subtitles (it must not cover them; subtitles sit
     40 px up and grow upwards, so the hint stays below them).
3. Graph: implement **Event Control Hint Changed**: `ControlHintText` → Set Text (HintText), then Set Visibility
   (bShowHint ? Hit Test Invisible : Collapsed) using a Select node.
4. Compile and save. Report.

## Test (the user, in PIE)

Open the fuse box: the hint is a small line at the bottom of the screen, the switches in the middle are clear.
Esc / solving: the hint disappears. A time-skip scene text (if any test uses it) still shows in the middle.
