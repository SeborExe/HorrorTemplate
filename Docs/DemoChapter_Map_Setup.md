# Demo chapter, part 1: the map `Lvl_Demo_House` (editor setup)

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools (Python through MCP is fine). Don't change C++.
- `Config/*.ini`: don't touch. The only settings page you may change is Project Settings → Game → Horror Template
  (not needed in this part).
- Don't launch or close the editor. Don't change other maps.
- If something doesn't match, stop and report.

Read `Docs/DemoChapter_Design.md` first (what the chapter is). This part builds only the place: a one-storey house
in the woods at night, a yard with a shed, a car, the road and a dark house across it. Greybox: engine cubes and
cylinders with flat-colour materials. Story actors (triggers, NPCs, the stalker, notes, keys) come in parts 2 and 3,
but the actors they point at (doors, lamps, the fuse box, target points) are placed here, **with the exact names
below** (Outliner labels), because the triggers reference them.

## What the C++ / project gives you

- Gameplay tags of the chapter are native (`Story/Private/DemoChapterTags.cpp`): `Object.Demo.*`, `Item.Key.Demo.*`,
  `Power.Demo.House` and the rest show up in every tag picker. No ini change.
- Existing BPs used here: `BP_Door` (door leaf + frame, `ADoorActor`), `BP_Lamp` (pendant lamp with a Lamp
  component), `BP_LightSwitch`, `BP_FuseBox` (switch minigame, solution 3-1-4-2 in its class defaults), `BP_Wardrobe`,
  `BP_Bed` (hiding spots), all in `/Game/Blueprints/InteractablePlace/` (find `BP_Door` by name if it's elsewhere).
  Check that `BP_Door`'s parent is `DoorActor`; if it isn't, stop and report.
- `ADoorBolt` (C++, `: AInteractiveObject`): inside bolt for a door (`Door` = instance reference, `BoltMesh` root).
- `GM_Horror` game mode (pawn `BP_HorrorPlayerPawn`, controller `BP_MainHorrorPlayerController`).
- The post process of `Lvl_StalkerTest` (VHS material, exposure) is the look to copy.

## Conventions

- Units cm. +X east, +Y north, +Z up. The house's south-west outer corner is near the origin; the front door faces
  south (towards the road and the car), the back door faces north (backyard, shed, trees).
- **Boxes are given as min..max per axis.** For an engine cube (`/Engine/BasicShapes/Cube`, 100 cm): location =
  (min + max) / 2, scale = (max - min) / 100 per axis, rotation 0.
- Every greybox piece: Static Mesh Actor, Mobility Static, collision `BlockAll`, label as given, in an Outliner folder
  as given. Walls / floors / ceilings: **Can Ever Affect Navigation** on (default). Glass: see 2.4.
- Interior floor top is **Z 10**; walls go Z 10..290 (2.8 m).

## 1. The map and materials

1. Create a new **empty, non World Partition** level `/Game/Maps/Lvl_Demo_House` (e.g. `unreal.EditorLevelLibrary.new_level`
   or the Basic/Empty template without World Partition). Save it. World Settings → **GameMode Override = `GM_Horror`**.
2. Material `/Game/Demo/Materials/M_Demo_Greybox`: Opaque, Default Lit; Vector parameter `Color` → Base Color,
   Scalar `Roughness` (0.85) → Roughness. Instances in the same folder:
   | Instance | Color (linear) | Use |
   |---|---|---|
   | `MI_Demo_Grass` | 0.035, 0.045, 0.03 | ground |
   | `MI_Demo_Asphalt` | 0.02, 0.02, 0.022 | road |
   | `MI_Demo_Gravel` | 0.09, 0.085, 0.08 | driveway, paths |
   | `MI_Demo_Floor` | 0.16, 0.10, 0.06 | house floor, porch, back step |
   | `MI_Demo_WallIn` | 0.45, 0.42, 0.36 | interior walls (and the inner side is fine with the same) |
   | `MI_Demo_WallOut` | 0.16, 0.19, 0.22 | exterior walls, shed |
   | `MI_Demo_Ceiling` | 0.5, 0.5, 0.48 | ceilings |
   | `MI_Demo_Roof` | 0.05, 0.05, 0.055 | roofs |
   | `MI_Demo_Wood` | 0.12, 0.08, 0.05 | furniture, fence, trees, posts |
   | `MI_Demo_Car` | 0.25, 0.03, 0.03 (Roughness 0.4) | car body |
   | `MI_Demo_Dark` | 0.01, 0.01, 0.01 | wheels, neighbour house, doormat |
3. Material `/Game/Demo/Materials/M_Demo_Glass`: Translucent, Surface TranslucencyVolume, Base Color (0.05, 0.07, 0.1),
   Opacity 0.15, Roughness 0.05, Specular 1.

## 2. Greybox (folder `Demo/Greybox`, sub-folders as noted)

### 2.1 Ground and roads (`Demo/Greybox/Ground`)

| Label | X | Y | Z | Material |
|---|---|---|---|---|
| `Ground` | -4000..5000 | -4000..5000 | -20..0 | Grass |
| `Road` | -4000..5000 | -1900..-1500 | 0..1 | Asphalt |
| `Driveway` | 1450..1750 | -1500..-300 | 0..1 | Gravel |
| `Path_Front` | 850..1450 | -350..-260 | 0..1 | Gravel |

### 2.2 House shell (`Demo/Greybox/House`)

Floor, ceiling, roof, porch:

| Label | X | Y | Z | Material |
|---|---|---|---|---|
| `House_Floor` | -10..1410 | -10..1010 | 0..10 | Floor |
| `House_Ceiling` | -10..1410 | -10..1010 | 290..300 | Ceiling |
| `House_Roof` | -60..1460 | -60..1060 | 300..320 | Roof |
| `Porch_Deck` | 550..850 | -250..-10 | 0..10 | Floor |
| `Porch_Roof` | 540..860 | -260..-10 | 280..292 | Roof |
| `Porch_Post_W` | 555..565 | -255..-245 | 10..280 | Wood |
| `Porch_Post_E` | 835..845 | -255..-245 | 10..280 | Wood |
| `Back_Step` | 650..750 | 1010..1110 | 0..10 | Floor |

Exterior walls (material WallOut, thickness 20). Openings: windows have a **sill** (Z 10..100) and a **header**
(Z 220..290); doors only a header (Z 220..290).

| Label | X | Y | Z | Note |
|---|---|---|---|---|
| `Wall_S_1` | -10..150 | -10..10 | 10..290 | |
| `Wall_S_LivWin_Sill` / `_Head` | 150..450 | -10..10 | 10..100 / 220..290 | living room window |
| `Wall_S_2` | 450..650 | -10..10 | 10..290 | |
| `Wall_S_Door_Head` | 650..750 | -10..10 | 220..290 | **front door** opening 650..750 |
| `Wall_S_3` | 750..1000 | -10..10 | 10..290 | |
| `Wall_S_KitWin_Sill` / `_Head` | 1000..1250 | -10..10 | 10..100 / 220..290 | kitchen window |
| `Wall_S_4` | 1250..1410 | -10..10 | 10..290 | |
| `Wall_W_1` | -10..10 | 10..150 | 10..290 | |
| `Wall_W_LivWin_Sill` / `_Head` | -10..10 | 150..450 | 10..100 / 220..290 | living room side window |
| `Wall_W_2` | -10..10 | 450..990 | 10..290 | |
| `Wall_N_1` | -10..150 | 990..1010 | 10..290 | |
| `Wall_N_GuestWin_Sill` / `_Head` | 150..450 | 990..1010 | 10..100 / 220..290 | guest room window (looks at the backyard) |
| `Wall_N_2` | 450..650 | 990..1010 | 10..290 | |
| `Wall_N_Door_Head` | 650..750 | 990..1010 | 220..290 | **back door** opening 650..750 |
| `Wall_N_3` | 750..1410 | 990..1010 | 10..290 | |
| `Wall_E_1` | 1390..1410 | 10..650 | 10..290 | |
| `Wall_E_CarolWin_Sill` / `_Head` | 1390..1410 | 650..850 | 10..100 / 220..290 | Carol's bedroom window |
| `Wall_E_2` | 1390..1410 | 850..990 | 10..290 | |

Interior walls (material WallIn, thickness 10). Arches have a header Z 230..290, doors Z 220..290.

| Label | X | Y | Z | Note |
|---|---|---|---|---|
| `Wall_Hall_W_1` | 595..605 | 10..150 | 10..290 | |
| `Wall_Hall_W_Arch` | 595..605 | 150..350 | 230..290 | living room arch |
| `Wall_Hall_W_2` | 595..605 | 350..700 | 10..290 | |
| `Wall_Hall_W_Door` | 595..605 | 700..800 | 220..290 | guest room door |
| `Wall_Hall_W_3` | 595..605 | 800..990 | 10..290 | |
| `Wall_Hall_E_1` | 795..805 | 10..150 | 10..290 | |
| `Wall_Hall_E_Arch` | 795..805 | 150..350 | 230..290 | kitchen arch |
| `Wall_Hall_E_2` | 795..805 | 350..750 | 10..290 | |
| `Wall_Hall_E_Door` | 795..805 | 750..850 | 220..290 | Carol's room door |
| `Wall_Hall_E_3` | 795..805 | 850..990 | 10..290 | |
| `Wall_Living_Guest` | 10..595 | 545..555 | 10..290 | |
| `Wall_Kitchen_Carol` | 805..1390 | 445..455 | 10..290 | |

Rooms this gives: living room X 0..600 / Y 0..550, guest room X 0..600 / Y 550..1000, hall X 600..800 (front door
south, back door north), kitchen X 800..1400 / Y 0..450, Carol's bedroom X 800..1400 / Y 450..1000.

### 2.3 Door openings must fit `BP_Door`

Measure `BP_Door`'s bounds (frame + leaf). The openings above are 100 wide and 210 high (Z 10..220). If the door
needs another size, change the opening (move the wall pieces next to it and the header) and report the numbers you used.

### 2.4 Glass (`Demo/Greybox/Glass`)

One pane per window, 2 cm thick, in the middle of the wall, Z 100..220, material `M_Demo_Glass`:
`Glass_S_Liv` (X 150..450, Y -1..1), `Glass_S_Kit` (X 1000..1250, Y -1..1), `Glass_W_Liv` (X -1..1, Y 150..450),
`Glass_N_Guest` (X 150..450, Y 999..1001), `Glass_E_Carol` (X 1399..1401, Y 650..850).

Collision of every pane: **Custom**: Collision Enabled = Query and Physics, Object Type WorldStatic, **Block Pawn only,
Ignore Visibility and Camera** (sight checks, the stalker's eyes, photos and watch rules must see through glass).
Cast Shadow off. Can Ever Affect Navigation on.

### 2.5 Shed (`Demo/Greybox/Shed`), material WallOut, roof Roof

| Label | X | Y | Z |
|---|---|---|---|
| `Shed_Wall_S_1` | 1795..1950 | 1995..2005 | 0..250 |
| `Shed_Wall_S_Head` | 1950..2050 | 1995..2005 | 210..250 |
| `Shed_Wall_S_2` | 2050..2205 | 1995..2005 | 0..250 |
| `Shed_Wall_N` | 1795..2205 | 2295..2305 | 0..250 |
| `Shed_Wall_W` | 1795..1805 | 2005..2295 | 0..250 |
| `Shed_Wall_E` | 2195..2205 | 2005..2295 | 0..250 |
| `Shed_Roof` | 1780..2220 | 1980..2320 | 250..262 |
| `Shed_Shelf` (Wood) | 1810..1860 | 2050..2280 | 0..180 |

The shed door is an open doorway (X 1950..2050, Z 0..210), no leaf.

### 2.6 Furniture (`Demo/Greybox/Furniture`, material Wood unless noted)

| Label | X | Y | Z | Room |
|---|---|---|---|---|
| `Sofa` | 50..130 | 150..400 | 10..85 | living |
| `Coffee_Table` | 220..330 | 220..330 | 10..55 | living |
| `TV_Stand` | 500..580 | 180..380 | 10..70 | living |
| `Kitchen_Counter` | 1320..1390 | 20..300 | 10..100 | kitchen |
| `Fridge` (WallIn) | 1300..1390 | 330..440 | 10..200 | kitchen |
| `Kitchen_Table` | 950..1150 | 150..300 | 10..85 | kitchen |
| `Carol_Desk` | 1250..1390 | 920..990 | 10..85 | Carol's room |
| `Hall_Shelf` | 610..650 | 400..600 | 10..110 | hall |
| `Doormat` (Dark) | 650..750 | -90..-30 | 0..11.5 | porch |

### 2.7 Yard (`Demo/Greybox/Yard`)

| Label | X | Y | Z | Material |
|---|---|---|---|---|
| `Fence_W` | -600..300 | 2595..2605 | 0..110 | Wood |
| `Fence_E` | 1100..2600 | 2595..2605 | 0..110 | Wood |
| `Fence_Broken_1` (rotation yaw 0, pitch 70) | 450..650 | 2610..2615 | 0..110 | Wood |
| `Neighbour_House` | -600..400 | -3200..-2600 | 0..450 | Dark |
| `Neighbour_Roof` | -650..450 | -3250..-2550 | 450..470 | Roof |

The gap X 300..1100 in the back fence is "the fence the storm took" (Carol's photo request); `Fence_Broken_1` lies
in it, tilted. For a rotated box place it by eye at the given spot.

**Trees** (`Demo/Greybox/Trees`): about 45 engine Cylinders (`/Engine/BasicShapes/Cylinder`, 100 Ø × 100), scale
(0.35..0.55, same X/Y, 8..11 Z) so they stand on Z 0 (location Z = half the height), material Wood, random yaw.
Spread them with a fixed random seed, at least 250 apart, in two bands: north X -1500..3000 / Y 2750..3900, and west
X -2200..-700 / Y -1200..2600. Keep 300 cm clear around the target points `TP_Watcher_Treeline` and
`TP_Watcher_Garden` (2.10) but put 2-3 trunks just behind each, so the figure stands *between* trees.

### 2.8 Car (`Demo/Greybox/Car`)

| Label | X | Y | Z | Material |
|---|---|---|---|---|
| `Car_Body` | 1500..1680 | -1000..-550 | 35..130 | Car |
| `Car_Cabin` | 1510..1670 | -880..-650 | 130..195 | Car |
| `Car_Windshield` (M_Demo_Glass, collision like 2.4) | 1512..1668 | -652..-648 | 132..192 | |

Wheels: 4 Cylinders, rotation roll 90 (axle along X), scale (0.66, 0.66, 0.22), material Dark, centres
(1497, -930, 33), (1683, -930, 33), (1497, -620, 33), (1683, -620, 33), labels `Car_Wheel_1..4`.
The driver's door you interact with is a story actor (part 2) on the west side, X 1495..1500, Y -800..-680.

## 3. Doors, bolt, switches, lamps, fuse box (folder `Demo/Interactive`)

All Movable as the BPs define. Exact labels matter.

| Label | Class | Where | Settings |
|---|---|---|---|
| `Door_Front` | `BP_Door` | front opening (X 650..750, Y 0), opens into the house (+Y) | InteractableTag `Object.Demo.FrontDoor`, RequiredItemTag `Item.Key.Demo.House`, Consume Required Item off, Stay Unlocked on, Locked Text "Locked.", Use Item Text "Unlock" |
| `Door_Back` | `BP_Door` | back opening (X 650..750, Y 1000), opens into the house (-Y) | InteractableTag `Object.Demo.BackDoor` |
| `Bolt_Back` | `ADoorBolt` (a BP of it if the project has one, else the C++ class) | inner side of the back door, at the leaf's opening edge, Z 110 | Door = `Door_Back`, InteractableTag `Object.Demo.BackDoorBolt`. If you place the C++ class: Bolt Mesh = engine Cube scale (0.15, 0.04, 0.04), material Dark |
| `Door_Guest` | `BP_Door` | X 600, Y 700..800, opens into the guest room | |
| `Door_Carol` | `BP_Door` | X 800, Y 750..850, opens into Carol's room | |
| `Lamp_Living` | `BP_Lamp` | (300, 275, 290) | Lamp: Circuit `Power.Demo.House` |
| `Lamp_Hall` | `BP_Lamp` | (700, 500, 290) | Circuit `Power.Demo.House` |
| `Lamp_Kitchen` | `BP_Lamp` | (1100, 225, 290) | Circuit `Power.Demo.House` |
| `Lamp_Guest` | `BP_Lamp` | (300, 775, 290) | Circuit `Power.Demo.House` |
| `Lamp_Carol` | `BP_Lamp` | (1100, 725, 290) | Circuit `Power.Demo.House` |
| `Lamp_Porch` | `BP_Lamp` | (700, -135, 280) | Circuit `Power.Demo.House`; its light 40 cd, attenuation 900 |
| `Lamp_Shed` | `BP_Lamp` | (2000, 2150, 250) | Circuit `Power.Demo.House`; light 30 cd, attenuation 600 |
| `Switch_Porch` | `BP_LightSwitch` | hall side of the west hall wall, (611, 80, 130), yaw -90 (check it faces +X like `LightSwitch_B` in `Lvl_StalkerTest`) | Lamps = `Lamp_Porch`, Is On **off**, InteractableTag `Object.Demo.PorchSwitch` |
| `Switch_Guest` | `BP_LightSwitch` | guest room side of the west hall wall near the door, (589, 830, 130), yaw 90 (faces -X) | Lamps = `Lamp_Guest`, Is On on |
| `Switch_Carol` | `BP_LightSwitch` | Carol's room side of the east hall wall near the door, (811, 880, 130), yaw -90 | Lamps = `Lamp_Carol`, Is On on |
| `FuseBox_Shed` | `BP_FuseBox` | inside the shed on the north wall, front facing -Y (yaw 180, `BP_FuseBox` front is local +Y), back touching the wall's inner face (Y 2295), centre X 2000, bottom Z 90 | Circuits = `Power.Demo.House`, InteractableTag `Object.Demo.FuseBox`, Powered on; keep the class defaults (minigame, solution 3, 1, 4, 2) |

Check each lamp's light: Movable or Stationary (Lamp component needs that), intensity like `Lamp_B` in `Lvl_StalkerTest`
(80 cd, attenuation 1000) unless a value is given.

## 4. Night lighting (folder `Demo/Lighting`)

- `Moon`: Directional Light, Movable, intensity **0.08 lux**, colour (140, 160, 255), rotation pitch -40, yaw 30,
  cast shadows on.
- `Sky`: Sky Light, Movable, Real Time Capture on, intensity 0.05, Lower Hemisphere Is Black on.
- `Fog`: Exponential Height Fog, density 0.02, height falloff 0.2, inscattering colour (0.01, 0.012, 0.02),
  start distance 300.
- `PostProcess`: copy the Post Process Volume of `Lvl_StalkerTest` (Unbound, VHS blendable `MI_PP_VHS`, exposure and
  every other setting). Read its settings there, create a new unbound volume here with the same values.
- No Sky Atmosphere (the night sky stays black).

## 5. Navigation, player, points

- `NavMeshBoundsVolume`: X -1500..3000, Y -2000..3000, Z -100..400. Build paths; check in the editor's nav view that
  the house rooms, porch, yard, shed and the road are covered and doorways connect (door leaves don't cut it).
- `PlayerStart` at (1400, -800, 100), yaw 130 (looking at the porch).
- Target Points (folder `Demo/Points`, Target Point actors on the floor; yaw = where a character there faces):

| Label | Location | Yaw | Used for |
|---|---|---|---|
| `TP_Hale_Porch` | (700, -180, 10) | 90 | Mr. Hale knocks here |
| `TP_Hale_Leave` | (-100, -2500, 0) | 270 | he walks off to the dark house |
| `TP_WakeUp` | (330, 850, 10) | 0 | the player after the time skip |
| `TP_Watcher_Treeline` | (250, 2950, 0) | 270 | the watcher after the photo |
| `TP_Watcher_Garden` | (1450, 2450, 0) | 240 | the watcher in the dark garden |
| `TP_Stalker_Living` | (300, 250, 10) | 0 | the stalker appears in the house |
| `TP_CarolsRoom` | (1100, 750, 10) | 0 | the stalker checks the noise |

## 6. Check and report

1. Save the level. Play In Editor is the user's job; you may only look in the editor viewport:
   - the house is closed (no gaps at corners), doorways and arches are walkable, the roof covers everything;
   - Lit view at night: lamps light the rooms, the porch is dark (switch off), the yard is barely visible;
   - nav view: green everywhere it should be.
2. Report: every label you created, door size changes (2.3), anything you placed differently and why.

## Test (the user, in PIE)

Open `Lvl_Demo_House` and play (the story comes in part 2, so nothing happens yet):
- walk from the car to the porch; the front door says "Locked." (the key comes in part 2);
- the glass stops you but you can see through it; the yard is dark, the lamps inside are lit;
- fly around (`ToggleDebugCamera`): house, shed with the fuse box, the fence gap, trees, the dark house across the road.
