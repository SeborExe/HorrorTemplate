# Light test: set up `Lvl_StalkerTest` for darkness and the flashlight

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built
(`Events/Public/HorrorLightLevel.h`, the light settings in `AI/Public/StalkerCharacter.h`).
- Work in the editor through MCP tools and never edit `.uasset` / `.umap` files directly.
- Don't launch or close the editor, and don't change C++ or `Config/*.ini`.
- Change only `/Game/Maps/Lvl_StalkerTest`; the user asked for it. Save the level at the end.
- If something doesn't match, stop and report.

## Why

The stalker now sees worse in the dark. The light level at the player comes from the level's light
components:
- every visible point / spot / rect light in range, if a Visibility trace from the light reaches the
  player (shadows);
- every directional light, if the sky is visible from the player.

The test map has no ceiling, so the sun lights the player everywhere and darkness never counts. The map
needs a roof, a dark night, and rooms with different light.

Target layout (rooms from CLAUDE.md, all y 0..1000):
- **S** (x 0..800, PlayerStart): dim.
- **B** (x 800..1800, wardrobe): bright ceiling lamp with a switch by the doorway from S.
- **C** (x 1800..2800, the stalker's start): pitch dark.

## 1. Read the map first

List and report:
- the walls and their heights;
- all lights (class, location, Mobility, Intensity, Intensity Units, Attenuation Radius);
- the Directional Light and Sky Light settings;
- any Post Process Volume (unbound? exposure settings);
- the fog;
- where the PlayerStart, the stalker, the route, the door and the wardrobe are.

## 2. Roof

- Add a ceiling over all three rooms at the top of the walls: x 0..2800, y 0..1000, 10 cm thick, its
  bottom at the wall height (300 cm if the walls are 3 m).
- Use the same engine cube mesh as the walls.
- It must block Visibility (default collision).
- On the ceiling's mesh component set **Can Ever Affect Navigation = false**, so no NavMesh is built on
  the roof inside the NavMeshBoundsVolume.
- Close any gaps between the walls and the ceiling.

## 3. Night

- **Directional Light**: Intensity **0.05 lux** (moonlight). Keep it, don't delete it.
- **Sky Light**: Intensity **0.05**. If it is a real-time capture, keep that.
- Fog, if any: leave it.
- Exposure: don't change it. Only report the current values. Auto exposure may still make the dark
  rooms look brighter than they "are" for the stalker; we'll tune that separately.

## 4. Lights

Look for existing project assets first, and report what you use:
- a lamp Blueprint with `ULampComponent` (`Power/Public/LampComponent.h`);
- a light switch Blueprint (`ALightSwitch`).

Then set up the rooms:
- **Room B, ceiling lamp** at the room centre, about 20 cm under the ceiling:
  - Use the lamp Blueprint if there is one, else a Point Light (Movable).
  - Intensity units **Candelas**, Intensity about **80 cd** (a bright bulb), Attenuation Radius **1000**,
    Cast Shadows on.
- **Room B, light switch**: on the wall next to the doorway from S, about 120 cm up, controlling that lamp
  (its `Lamps` list). Without a switch Blueprint, skip it and report.
- **Room S, small lamp** in the corner farthest from the doorway to B, about 150 cm up (a table / floor lamp
  height): Point Light, Movable, **15 cd**, Attenuation Radius **600**.
  - The corner near the doorway to B stays dark: a place to crouch and watch.
- **Room C**: no lights at all.
- Rooms with a lamp must not be lit through the roof or walls into C (the roof from step 2 blocks it).

## 5. Flashlight

- Find the flashlight Blueprint (a child of `AFlashlightItem`, e.g. `BP_Flashlight`).
- Place one on the floor about 150 cm in front of the PlayerStart.
- If one is already placed, leave it and report its location.

## 6. Check and report

- Rebuild navigation. Check with Show → Navigation that the floor of all three rooms and the doorways is
  still green, and that there is no NavMesh on the roof.
- Save the level.
- Report:
  - everything added or changed, with the values used;
  - the assets used for the lamp, the switch and the flashlight;
  - the light and exposure settings from step 1.
