# Hiding spots — Entry Point (camera flight waypoint)

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++.

## What changed

The camera no longer blends straight from the player's head to the hiding camera. That straight line cut
through the bed. `AHidingSpot` now flies its `HideCamera` from the player's view through a new component
**`EntryPoint`** (only its location is used) to the rest pose. Leaving goes the same way back.
`EntryPoint` at the actor's origin (0, 0, 0) means a straight flight.

## Steps

1. **`BP_Bed`** (`/Game/Blueprints/InteractablePlace/BP_Bed`). The long side faces +Y, the camera is at
   (0, 0, 14) and the exit is at (0, 133.5, 0).
   - Set **EntryPoint** relative location = **(0, 75, 22)**: about 20 cm outside the blanket, below the
     blanket's lower edge (36 cm).
   - Check with the mesh bounds that both legs of the flight are clear:
     - from about 165 cm above the ExitPoint to EntryPoint;
     - from EntryPoint to HideCamera, which must pass under the frame (frame bottom ≈ 30 cm).
   - Adjust if not, and report.
2. **`BP_Wardrobe`**. The front faces +Y, the camera is at (50, -25, 160) and the exit is at (50, 72, 0).
   - Set **EntryPoint** = **(50, 35, 160)**, in front of the doors at eye height. The doors are open while
     the camera passes through the middle.
3. Compile and save both, then report the values you set.
