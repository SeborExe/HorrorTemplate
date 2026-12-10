# WBP_HUD: subtitles must not overlap the bottom hints

Task for Claude Code in Rider. The editor is open and unreal-mcp is connected.
- Work through MCP tools and never edit `.uasset` files directly.
- Don't launch or close the editor, and don't change C++ or `Config/*.ini`.
- Only `WBP_HUD` (the controller's HUD Widget Class) changes.
- If something doesn't match, stop and report.

## Problem

`SubtitlePanel` (from `Docs/Monologue_Setup.md`) sits on top of the other bottom-centre texts. In
inspection mode, "Click [E] to pickup Flashlight / Click [Esc] to put down" and the subtitle are drawn in
the same place.

## 1. Report first

List every widget anchored to the bottom (bottom-centre especially): its name, parent, anchors, offsets /
position, size, alignment and Z order. Expected ones:
- the inspection hints;
- the interaction prompt;
- `HidingHints`;
- `BreathBar`;
- the throw charge bar;
- `SubtitlePanel`.

Say which ones can be visible at the same time as a subtitle.

## 2. One bottom stack

Make a single **`BottomStack`** Vertical Box:
- anchored bottom-centre, alignment (0.5, 1);
- about 40 px above the bottom edge;
- size to content.

Move into it, top to bottom:
1. `SubtitlePanel`, always the top entry, so a subtitle sits above any hint;
2. a Spacer of 12 px;
3. the bottom hint widgets that can show together with a subtitle (the inspection hints, `HidingHints`,
   the interaction prompt if it lives at the bottom).

Keep each widget's own look (fonts, colours, background, padding) and its show / hide logic exactly as it is.
Only its parent and slot change: Vertical Box slot, horizontal alignment centre, size Auto.

Notes:
- Collapsed widgets take no space, so when no hint is shown the subtitle drops down to the bottom by itself.
  Widgets that are only *Hidden* still take space: report any that use Hidden instead of Collapsed.
  Don't change their logic, only report.
- Bars (`BreathBar`, throw charge) can stay where they are, as long as they don't sit under the stack.
  Report their positions after the change.
- `GameOverPanel` stays above everything; the stack is below it in Z order.

## 3. Check and report

- Compile and save `WBP_HUD`.
- Report the new hierarchy of `BottomStack` and any widget that still overlaps it at 1920×1080 and at
  1280×720 (from their slots and sizes).
