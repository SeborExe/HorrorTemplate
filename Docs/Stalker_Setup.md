# Stalker (AI) — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++ or `Config/*.ini`. If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- `AStalkerCharacter` (`AI/Public/StalkerCharacter.h`, parent `Character`) is the enemy. Its AI controller
  (`AStalkerAIController`) is set and possesses it automatically (placed or spawned).
  - The C++ constructor already sets:
    - the mesh transform (Z −88, yaw −90, for the UE5 mannequin);
    - eye height;
    - turning by the controller.
  - Settings are in the Details panel under `Stalker|…`: Start, Movement, Sight, Hearing, Search,
    Hiding Spots, Catch, Sound.
  - BP events (for animations and sounds later, nothing needed now):
    - `State Changed`;
    - `Inspecting Hiding Spot`;
    - `Caught Player`;
    - `Door Blocked`;
    - `Heard Noise`.
- `AStalkerRoute` (`AI/Public/StalkerRoute.h`) is a level actor with `Waypoints`. Each waypoint has:
  - a Location, a diamond widget in the viewport, relative to the actor;
  - `WaitTime`;
  - `bLookAround`.

  Its `Mode` is Loop / PingPong / Once.
- `UHorrorGameFlowLibrary::GameOver` (`Story/Public/HorrorGameFlow.h`) fades to black, calls the HUD event
  **Game Over (Message)** (`UI/Public/HorrorHUDWidget.h`), then loads the newest save or restarts the level.
- The stalker needs a NavMesh. Door leaves no longer cut it (`ADoorActor::DoorMesh` doesn't affect
  navigation), because the stalker opens doors itself.

## 1. Mannequin assets

Find a UE5 third-person mannequin in the project:
- skeletal mesh `SKM_Manny` or `SKM_Quinn` (or `SK_Mannequin`);
- its locomotion Animation Blueprint (e.g. `ABP_Unarmed` / `ABP_Manny`) whose idle/walk/run blend is
  driven by the character's velocity.

Report what you found and where.
- If only first-person arms exist, stop. Ask the user to add the **Third Person** feature pack
  (Content Browser → Add → Add Feature or Content Pack → Third Person). Don't do it yourself.

## 2. Material `M_Stalker`

In `/Game/Blueprints/AI/`, create the material `M_Stalker`:
- Base Color near black (0.015, 0.014, 0.013);
- Roughness 0.9;
- Specular 0.2.

A dark, matte figure that reads as a silhouette in the dark.

## 3. `BP_Stalker` (parent `StalkerCharacter`)

In `/Game/Blueprints/AI/`, create `BP_Stalker` with parent `StalkerCharacter`.

- Mesh:
  - Skeletal Mesh = the mannequin from step 1;
  - Anim Class = its locomotion ABP;
  - every material slot overridden with `M_Stalker`.
  - Keep the C++ transform (Z −88, yaw −90). Check that the feet touch the bottom of the capsule and that
    it faces the capsule's forward arrow; if not, fix the mesh's relative Z / yaw and report the values.
- Scale the mesh to 1.08 (a bit taller than the player); raise the Z offset accordingly if the feet sink.
- Capsule: keep the defaults (radius 34, half height 88) unless the scaled mesh sticks out a lot. Report
  them.
- Leave every `Stalker|…` setting at its C++ default, except:
  - `Jumpscare Sound`: if the project already has a scream / sting sound (search for "scream",
    "jumpscare", "sting"), set it and report which; otherwise leave it empty.
  - `Game Over Text`: "They found you".
- Character Movement: don't change anything (Max Walk Speed is set by the AI every move).

## 4. HUD: Game Over (the controller's HUD Widget Class, `WBP_HUD`)

- Add `GameOverPanel`, a full-screen overlay (Collapsed by default) on top of everything else:
  - a centred `TextBlock` `GameOverText`, large (about 48), off-white, letter spacing a bit wider;
  - under it, a smaller grey text "Loading the last save…".
- **Event Game Over (Message)**:
  - set `GameOverText` to Message;
  - make `GameOverPanel` visible;
  - play a 1.5 s fade-in widget animation of the panel's opacity, 0 → 1 (create it).
- The screen behind is already faded to black by the camera fade; the panel has no background.

## 5. Test level (ask the user first)

Before touching the level, ask the user. Then:

1. **NavMeshBoundsVolume**:
   - Place one over the whole playable area: floors included, with some height.
   - Rebuild navigation.
   - Check with Show → Navigation that doorways are green (walkable) and the floor under hiding spots'
     ExitPoints is covered.
   - Report anything that isn't covered.
2. **`AStalkerRoute`**:
   - Place one with 4 waypoints making a loop through two rooms, passing a door.
   - One point gets `WaitTime` 3 and `bLookAround`.
3. **`BP_Stalker`**:
   - Place it on the first waypoint, far from the PlayerStart (at least two rooms away).
   - Set `Start Route` = that route.
   - Keep `bStartActive` on.

## 6. Report

- Assets created and changed, with paths.
- Mannequin, ABP, mesh offsets and capsule size used.
- The jumpscare sound chosen (or none).
- The NavMesh coverage check and anything that didn't match these instructions.
