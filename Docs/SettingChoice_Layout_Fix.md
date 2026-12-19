# Settings choice row — value text overlaps the arrows (layout fix)

Work through MCP tools. Don't change C++. Don't touch Config files. Don't start or close the editor.
If something doesn't match, stop and report.

Problem (user's PIE screenshot, Picture tab): in the **Window mode** row the value "Windowed fullscreen" is wider than
the space between the `<` and `>` arrows of `WBP_SettingChoice`, so it runs into both arrows. The other choice rows
(Quality "Low", Resolution "1024 x 768", Frame limit "Unlimited") fit. The slider rows above use a wider control
area (slider + value text start about 85 px further left than the `<`).

## What the C++ gives you

Nothing new: layout only. `WBP_SettingChoice` is parented to `HorrorMenuItemWidget` since the menu focus pass
(`Docs/MenuCamPolish_Setup.md`); keep that, its Desired Focus Widget and Highlight Changed graph as they are.

## Steps

1. **Look first (report):** in `/Game/UI/Menu/WBP_SettingChoice` list the hierarchy of the control part (the box
   that holds the `<` button, the value TextBlock and the `>` button): panel types, Size Box / slot sizes (Auto /
   Fill / fixed), the value TextBlock's font size, justification, Clipping and Overflow Policy. Also note how
   `WBP_SettingSlider` sizes its control part (width of slider + value text), so both row types can line up.
2. **Wider value slot:** make the choice control part the same total width as the slider control part (so `<` starts
   where the slider starts and `>` ends where the slider's value text ends). Inside it: `<` button Auto, value text
   slot **Fill** with horizontal padding **12 px** on both sides, `>` button Auto. Keep the value text centred.
3. **Safety for long values:** on the value TextBlock set **Clipping = Clip To Bounds** and **Overflow Policy =
   Ellipsis**, so any future long option is cut with "…" instead of running into the arrows.
4. Don't change the option texts in `WBP_Settings` (the game text stays "Windowed fullscreen"). If after step 2
   "Windowed fullscreen" still doesn't fit at the current font size, lower the value text font size by 2 pt for
   **all** choice rows (not only this one) and report the sizes.
5. Compile and save `WBP_SettingChoice` (and `WBP_SettingSlider` only if you had to touch it to line them up).

## Check in PIE (Lvl_MainMenu → Settings → Picture)

- Window mode: cycle through Fullscreen / Windowed fullscreen / Windowed: every value has clear space to both arrows.
- Quality, Resolution, Frame limit still centred; arrows of all choice rows line up in one column; sliders line up
  with them.
- Keyboard / gamepad: the highlighted row still lights its label; left / right still change the value.

## Report

Hierarchy found, what was changed (widths, padding, font size if any), PIE result.

## Test (the user, in PIE)

Settings → Picture: "Windowed fullscreen" sits between the arrows without touching them; the other rows look as before.
