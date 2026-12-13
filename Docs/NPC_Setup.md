# NPCs (non-hostile characters): editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++.
- `Config/*.ini`: don't touch (no new gameplay tags either).
- Don't launch or close the editor. Level changes only in `Lvl_StalkerTest`.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- `AHorrorNPC` (`AI/Public/HorrorNPC.h`, parent `Character`) is a non-hostile scripted person. Its AI controller
  (`AHorrorNPCController`) is set and possesses it automatically.
  - The C++ constructor already sets:
    - the mesh transform (Z −88, yaw −90, for the UE5 mannequin);
    - eye height, turning by the controller, the capsule blocking Visibility (so the interaction trace hits it);
    - components **Dialogue** (`UDialogueComponent`) and **Watchable** (`UWatchableComponent`).
  - It implements the **Interactable Interface** in C++: E = "Talk" (outline on the mesh while focused).
  - Settings in the Details panel under `NPC|…`: NPC Tag, NPC Name, Start (Start Route, Start Present),
    Movement, Attention, Barks, Talk (Talk Enabled, Talk Text, Dialogues), Unseen.
  - Callable: Go To, Follow Route, Stand Still, Leave To, Appear At, Set Present, Set Attention, Turn Toward,
    Turn Away From Player, Look At, Clear Script Look, Say Line, Start Talk, Set Talk Enabled,
    Vanish When Unseen, Appear When Unseen, Cancel Unseen Action; queries Get NPC State, Is Talking,
    Get Talk Count, Is Player Near, Is Seen By Player, Get Attention.
  - BP events: Arrived, Route Finished, Player Noticed, Talk Started, Talk Ended, Barked (Said Line), Vanished,
    Appeared, Door Blocked. Dispatchers: On Arrived, On Route Finished, On Talk Ended, On Vanished.
- `UHorrorNPCAnimInstance` (`AI/Public/HorrorNPCAnimInstance.h`, parent `AnimInstance`): variables
  **Look At Location** (world space), **Look At Alpha** (0..1, blends smoothly) and **Speed**.
- `AStalkerRoute` is reused for NPC routes (Waypoints with Wait Time / Look Around, Mode, randomness).
- Quest event `Event.NPC.Talked` (context: NPC Tag) after each finished talk.

## 1. Mannequin assets

Use the same ones as `BP_Stalker`: `SKM_Manny_Simple` and `ABP_Unarmed`. Report their paths.

## 2. `ABP_NPC` (head look)

1. Duplicate `ABP_Unarmed` to `/Game/Blueprints/AI/ABP_NPC`.
2. Class Settings → **Parent Class = `HorrorNPCAnimInstance`**. Compile; the locomotion must still compile.
3. AnimGraph: between the last pose and **Output Pose**, insert:
   `Local To Component` → **Look At** → `Component To Local`.
   Look At node:
   - Bone To Modify: `head`;
   - Look At Target: no bone; **Look At Location** pin ← variable `LookAtLocation` (world space);
   - **Alpha** pin ← variable `LookAtAlpha`;
   - Look At Axis: (0, 1, 0) to start with (see the test below); Use Look Up Axis off;
   - Look At Clamp 75; Interpolation Type Sinusoidal, Interpolation Time 0.2.
4. Compile and save. If the MCP tools can't edit the AnimGraph, stop this step, report it (the user will add the
   node by hand) and go on with `ABP_Unarmed` in step 4.

## 3. Dialogue `/Game/Dialogue/DLG_NPC_Again` (Miscellaneous → Dialogue)

Build it the same way `DLG_Test` was built (see CLAUDE.md, DLG_Test). Content (English), no options:

```
Start → L1  "Oh. You again."
L1 → L2     "It's getting late. You should go home."   (end)
```

Speaker Name on the lines: empty.

## 4. `BP_NPC_Test` (`/Game/Blueprints/AI/`, parent `HorrorNPC`)

- Mesh: Skeletal Mesh `SKM_Manny_Simple`, Anim Class `ABP_NPC` (or `ABP_Unarmed`, see step 2). Keep the C++
  transform; check the feet touch the capsule bottom and it faces the arrow. No material override (it must not
  look like the stalker).
- Capsule: defaults (34 / 88).
- `NPC`: NPC Name "Neighbour"; NPC Tag empty.
- `NPC|Attention`: defaults (Normal, Notice Distance 450).
- `NPC|Barks`:
  - Notice Barks: "Evening." and "Oh... hi."; Notice Bark Chance 0.7;
  - Stare Barks: "Can I help you?" and "Why are you staring at me?"; Stare Bark Time 2.5;
  - Bark Cooldown 10.
- `NPC|Talk`: Talk Enabled on, Talk Text "Talk"; **Dialogues**: one entry — Dialogue `DLG_Test`,
  First Talk Only **on**, no tags.
- **Dialogue** component: Dialogue = `DLG_NPC_Again`, Speaker Name empty (NPC Name fills it), Look At Socket `head`.
- Event Graph (tests the creepy hooks), on **Talk Ended**:
  - Get Talk Count == 2 → Set Attention (**Stare**);
  - Get Talk Count == 3 → Set Attention (**Ignore**) → Turn Away From Player → Set Talk Enabled (false) →
    **Vanish When Unseen**.

Compile and save.

## 5. Test level `Lvl_StalkerTest`

1. Place an **`AStalkerRoute`** named `NPCRoute` in a lit area away from the stalker's route (rooms B / C) and
   near the PlayerStart: 3 waypoints, Mode **PingPong**, a few metres apart, on the NavMesh. Waypoint 1:
   Wait Time 4, Look Around on.
2. Place **`BP_NPC_Test`** on waypoint 0, Start Route = `NPCRoute`, Start Present on.
3. Check with Show → Navigation that the route points are on green NavMesh. Leave `TestTalker` as it is.

Save the level.

## 6. Report

- Assets created and changed, with paths.
- Whether the Look At node went in (and the axis used), or that the user has to add it.
- How `DLG_NPC_Again` was built.
- NPC and route positions, and anything that didn't match.

## Test (the user, in PIE)

1. The Neighbour walks the route, stops at point 1 and glances around.
2. Come within ~4.5 m: it notices you (maybe "Evening."), the head turns to you, it looks away after a few
   seconds and back again. Standing to its side while it stands still: the whole body turns to you.
   - If the head turns the wrong way or tilts, change the Look At node's **Look At Axis** in `ABP_NPC`:
     try (0, 1, 0), (0, −1, 0), (1, 0, 0), (−1, 0, 0) until it looks at you.
3. Look straight at it for 2.5 s: a stare bark as a subtitle with "Neighbour".
4. E "Talk": it stops, turns to you, `DLG_Test` plays. Afterwards it walks on.
5. Talk again: `DLG_NPC_Again`. After it, it stares at you all the time (head and body).
6. Talk a third time: afterwards it turns its back, no "Talk" prompt; look away and back: it's gone.
7. Save (Horror.Save) during the route walk, Horror.Load: it continues from the saved place; after step 6 it stays
   gone after a load.
