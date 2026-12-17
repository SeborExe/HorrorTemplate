# Fuse box switch minigame: editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++.
- `Config/*.ini`: don't touch (no new gameplay tags either).
- Don't launch or close the editor. Level changes only in `Lvl_StalkerTest`.
- If something doesn't match, stop and report.

## What the C++ gives you (read `Power/Public/FuseBox.h` first)

- `AFuseBox` has a **switch minigame**, off by default (`Fuse Box|Minigame` in the Details panel):
  - **Use Switch Minigame**: E on the box with the power out (after the fuse check) starts the minigame instead
    of restoring the power.
  - **Switches** are StaticMesh components of the Blueprint named `Switch1`, `Switch2`, ... (`Switch Name Prefix`
    + their number; `Switch_1` works too). The number is the switch's label. Their **editor rotation = down**;
    up = that rotation turned `Switch Flip Angle` (40) around `Switch Flip Axis` (local Y). C++ makes them Movable.
  - **Solution Order**: switch numbers in the order they must go up (e.g. 3, 1, 4, 2). Empty = 1, 2, 3, ...
    Switches not in the list are decoys.
  - New C++ components: **MinigameCamera** (child of FuseBoxMesh; its editor transform is the view, default 40 cm
    along +X looking back at the box, FOV 70) and **MinigameLight** (spot light on the camera, Movable, hidden
    outside the minigame; attenuation 250, cones 20 / 40; intensity is still the engine default).
  - In the minigame: the view blends to MinigameCamera, the player's body and held items are hidden, movement /
    phone / journal / zoom / crouch / drop are off. The mouse turns the camera up to `Minigame Yaw Limit` 20 /
    `Minigame Pitch Limit` 15. The switch nearest the screen centre (within `Switch Aim Tolerance` 6°) gets the
    interaction outline (Custom Depth). **LMB or E** flips it up, **Esc** steps back (no pause, no penalty;
    flipped switches and an inserted fuse stay).
  - Wrong switch: `Mistake Sound`, noise for AI (`Mistake Noise Loudness` 0.7, tag `FuseBox`), fear 0.1, after
    0.4 s every switch snaps down (`Switch Reset Sound`), flipping locked for 1 s.
  - Right order: `Solved Sound`, after 0.5 s Restore Power, after 1.5 s the view returns.
  - HUD scene text shows `Minigame Hint Text` ("[LMB] Flip switch    [Esc] Step back") while at the box.
  - Saved: `bMinigameSolved`, `bFuseInserted`. A box that starts powered shows its switches up. Trip Power
    knocks them down again (`Repeat Minigame After Outage`, default on).
  - BP events: Minigame Started, Minigame Ended (bWasSolved), Switch Flipped (number, up), Switch Aimed (number),
    Minigame Mistake (number), Minigame Solved. Callable: Start Minigame, Exit Minigame, Flip Switch,
    Reset Switches; queries Is Minigame Active / Solved, Get Minigame Progress, Get Aimed Switch, Get Switch Count.
- Wrong setups fall back to the old behaviour: no `Switch*` components → E restores the power directly (and a
  warning in the log).

## 1. Find the fuse box

1. Find every Blueprint whose parent class is `FuseBox` and every placed `AFuseBox` actor in `Lvl_StalkerTest`.
   Report them (asset paths, actor names, location, their `Circuits`, `Required Item Tag`, mesh on `LidMesh`).
2. Use that Blueprint (call it `BP_FuseBox` below). If there is none, create `/Game/Blueprints/InteractablePlace/BP_FuseBox`
   (parent `FuseBox`), FuseBoxMesh = `SM_FuseBox_Body`, LidMesh = `SM_FuseBox_Door` (look them up, they were imported
   from `SourceArt/Power/`), Circuits = `Power.House`, and place one in `Lvl_StalkerTest` on a wall of the room with
   the `BP_Lamp` lamps. If there is none and no lamp either, stop and report.
3. Measure FuseBoxMesh's bounds (local) and report the size and which local axis the box's front (the lid side)
   faces. Everything below uses that front direction.

## 2. Switches in `BP_FuseBox`

1. Add 4 **StaticMesh** components, children of `FuseBoxMesh`, named exactly `Switch1`, `Switch2`, `Switch3`,
   `Switch4`.
   - Mesh `/Engine/BasicShapes/Cube`, scale (0.02, 0.03, 0.07) → a lever of about 2 × 3 × 7 cm, long along Z.
     Material: any dark grey / black one that exists (report which).
   - Inside the box, behind the lid, in one horizontal row, left to right `Switch1` .. `Switch4` (as seen from the
     front), evenly spaced across about 60 % of the box width, vertically centred, 1–2 cm behind the front plane so
     the closed lid doesn't cut them.
   - Mobility **Movable**. Collision: NoCollision (they only need to be seen).
   - Rotation: tilt each lever "down" by 20° around its local Y (so its top leans towards the floor / front).
     With `Switch Flip Angle` 40 the up pose is then 20° the other way. If tilting around Y doesn't make it lean
     down for this box orientation, use the rotation that does and report it (the PIE test will show the direction;
     a wrong direction is fixed with a negative `Switch Flip Angle`).
2. Add 4 **TextRender** components (children of FuseBoxMesh) `Label1` .. `Label4` with the text `1` .. `4`,
   world size 2.5, white, horizontally centred, 3 cm above each switch, facing out of the front, Collision none,
   Cast Shadow off. The numbers must be readable from the MinigameCamera view.
3. **MinigameCamera**: move it 35–40 cm in front of the switch row's centre (along the front direction), looking
   straight at the row's centre, no roll, FOV 70. Check through the camera preview that all 4 switches and labels
   are in view with some margin.
4. **MinigameLight**: Intensity Units **Candelas**, Intensity **8**, Attenuation 250, Inner / Outer cone 20 / 40,
   Cast Shadows on, light colour slightly warm (255, 235, 200). Leave it hidden (C++ turns it on).
5. Class Defaults (`Fuse Box|Minigame`): **Use Switch Minigame** on, **Solution Order** = `3, 1, 4, 2`.
   Sounds: if the project has fitting sounds (click / switch, spark / buzz, clunk) set `Switch Flip Sound`,
   `Mistake Sound`, `Switch Reset Sound`, `Solved Sound`; otherwise leave them empty and report it.
   Leave the other values at their C++ defaults.
6. Compile and save. Report the component list with relative transforms.

The placed instance in `Lvl_StalkerTest` must not override these values (reset to default if it does), except
`Required Item Tag` / `Circuits` that were set there before.

## 3. Hint note

1. Create `/Game/Blueprints/Item/Notes/DA_Note_FuseBox` (class `NoteData`, like `DA_Note_Example`):
   - Title: `Breaker panel`
   - One page:
     ```
     If the power goes again, DON'T flip them all at once.
     The old panel only takes them in this order:

     3 - 1 - 4 - 2

     Wrong order and it sparks. Loud.
     ```
2. Place a `BP_Note` in `Lvl_StalkerTest` about 2 m from the fuse box (on a table / shelf / the floor next to
   the wall), Note Data = `DA_Note_FuseBox`. Save the level.

## 4. Outage to test with

Check that `Lvl_StalkerTest` still has a way to cut the power of this box (an event trigger calling Trip Power,
from the earlier power test). Report what it is. If there is none, set the placed box's **Powered** = false (it
starts with the power out). Save.

## Report

Assets created / changed (paths), the component transforms, the switch tilt that was used, sounds used or missing,
how the outage is triggered.

## Test (the user, in PIE)

1. Cut the power (or start with it out). Read the note (3-1-4-2). Open the lid, E (insert a fuse if needed) →
   the view blends to the switches, a light comes on, hint text at the top, the body / phone are gone.
2. Mouse: the camera turns a little, the switch under the screen centre gets the outline.
3. Flip a wrong switch → spark sound, a bit of fear, every switch snaps down after a moment, flipping blocked
   ~1 s. With the stalker near (`Horror.Noise.Debug 1`): the noise sphere, the stalker comes to check.
4. Esc in the middle → back in the body, facing the box as before, controls work, no pause menu. E again → straight
   back to the switches (no second fuse needed), the switches already up are still up.
5. 3, 1, 4, 2 → power back (lamps), the view returns by itself. The box prompt now says Close (lid).
6. Save (autosave step) and load: power on, switches up. Trip Power again → switches down, the minigame runs again.
