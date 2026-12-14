# Phone step 3: Camera and Gallery apps — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already built.
- Work through MCP tools. Never edit `.uasset` files directly, don't change C++.
- Don't launch or close the editor. Don't touch `Config/*.ini` (no new gameplay tags: leave Photo Tag empty).
- Level changes only in `Lvl_StalkerTest`. All in-game text in English.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers in `Source/HorrorTemplate/Phone/Public/`)

- **`UHorrorPhoneCameraComponent`** (`HorrorPhoneCameraComponent.h`) — already on the player controller as
  **`PhoneCamera`** (saved with it: the photos as JPEG).
  - While the Camera app is open and the phone has come close to the eyes, the **camera view** starts:
    - the pawn, what it carries and the phone are hidden from the player's view (lights keep shining);
    - a camera modifier adds the filter and the zoom (FOV);
    - **View Widget Class** (`WBP_CameraView`) is added to the viewport and the HUD is hidden;
    - mouse look works, slower when zoomed.
  - Filter properties: Film Grain, Vignette, Fringe, Saturation, optional **Filter Material** (post process
    material, scalar `Night` 0 / 1). Night: grey + green tint with gain x4 (Night Gain; no exposure bias, see Camera_Fix_1.md), more grain, battery drain 0.4 %/s.
  - Zoom Levels 1 / 1.5 / 2 / 3. Flash: the phone LED × 8 for 0.12 s, 1 % battery, an AI noise "PhoneFlash".
  - Photos: 480 × 270, JPEG 85, Max Photos 30. Sounds (optional): Shutter, Zoom, Mode, Error.
- **`UHorrorCameraViewWidget`** (`HorrorCameraViewWidget.h`, parent of `WBP_CameraView`):
  - events **View Shown**, **Settings Changed (Mode, Zoom)**, **Photo Taken (Photo, Count, MaxCount)**,
    **Photo Failed (Reason)**;
  - pure **Get Battery Percent**, **Get Clock Text**, **Get Camera Component**.
- **`UHorrorPhotoTargetComponent`** (`HorrorPhotoTargetComponent.h`, scene component): put it on the spot that must be
  in the shot. Photo Tag, Story Tags To Grant, **Visibility**, Max Distance 1500, Frame Margin 0.1, Require Line Of
  Sight, Target Enabled, event **On Photographed**.
  - Visibility **Always** = a normal object;
  - **Through Camera** = only in the viewfinder and on photos;
  - **Only On Photo** = only on the photos.
- Apps (`HorrorPhoneCameraApps.h`):
  - **Phone App: Camera** (AppId `Camera`). Wheel / up / down = zoom, left / right = mode (Photo → Flash → Night),
    LMB / E = shutter, RMB = home.
  - **Phone App: Gallery** (AppId `Gallery`). A grid, newest first; LMB / E opens one photo; arrows = previous /
    next; LMB / E = "Delete photo?", again = delete; RMB = cancel / back.
- `UHorrorPhoneWidget` new events: **Gallery Show Grid (Photos, SelectedIndex, Columns)**, **Gallery Selection
  Changed (SelectedIndex)**, **Gallery Show Photo (Photo, Time, Index, Count)**, **Gallery Delete Prompt (bShow)**.
- Quest event `Event.Phone.PhotoTaken` (context: the target's Photo Tag).

## 1. Icons (`SourceArt/Phone/` in the repo root)

Import **`T_App_Camera.png`** and **`T_App_Gallery.png`** into `/Game/Blueprints/Item/Phone/Textures/`.
Use the same settings as the other app icons: UI group, UserInterface2D, no mips, sRGB.

## 2. Optional filter material `/Game/UI/Phone/M_PhoneCameraFilter`

- Material Domain **Post Process**, Blendable Location **After Tonemapping**.
- Scalar parameter **`Night`** (0).
- Effect, a cheap phone sensor:
  - sample `SceneTexture:PostProcessInput0` at UVs snapped to a 960 × 540 grid (slightly blocky);
  - add a faint moving horizontal band of noise (strength 0.03);
  - when `Night` = 1, add a soft green glow (+0.04 on G).
- If the material tools can't build it, skip this step and leave Filter Material empty (the built-in filter works
  on its own). Report which way you went.

## 3. Camera UI `/Game/UI/Phone/WBP_CameraView` (parent **HorrorCameraViewWidget**)

Full screen, see-through in the middle. Canvas Panel:
- **Frame**: four white L-shaped corner brackets (2 px, 60 px long, 40 px from the edges). A small centre focus
  square, 60 × 60, white 2 px, alpha 0.5.
- Top left: **`ModeText`** (22, white, shadow), e.g. "PHOTO" / "FLASH" / "NIGHT", with a small red dot before it.
- Top right: **`ClockText`** and **`BatteryText`** (20, white).
- Bottom centre:
  - **`ZoomText`** (20), e.g. "1.0x";
  - under it **`HintText`** (16, grey 0.8): "LMB: Photo   Left / Right: Mode   Wheel: Zoom   RMB: Back".
- Bottom right: **`ThumbBox`** (Collapsed until the first photo):
  - Image **`ThumbImage`** 192 × 108 with a white 2 px border;
  - **`CountText`** (16) under it, e.g. "3 / 30".
- Centre: **`FailText`** (28, red 1 / 0.3 / 0.25, Collapsed).
- **`ShutterFlash`**: a full screen white Image, render opacity 0, not hit-testable.
- **`FadeOverlay`**: a full screen black Image, opacity 0.

Events:
- **View Shown**: `FadeOverlay` opacity from 1 to 0 over 0.2 s (an animation, or a timeline in the widget).
- **Settings Changed (Mode, Zoom)**:
  - ModeText = PHOTO / FLASH / NIGHT;
  - ZoomText = Zoom with 1 decimal + "x";
  - the frame and texts tint green (0.6, 1, 0.6) in Night, else white.
- **Photo Taken (Photo, Count, MaxCount)**:
  - `ShutterFlash` opacity 0.9 → 0 over 0.25 s;
  - `ThumbImage` = Photo (Set Brush From Texture), `ThumbBox` Visible;
  - CountText = Count + " / " + MaxCount.
- **Photo Failed (Reason)**: FailText = Reason, Visible, hidden again after 1.5 s (timer handle).
- **Event Tick**: ClockText = Get Clock Text; BatteryText = round(Get Battery Percent) + "%", red when ≤ 15.

## 4. Phone screen `/Game/UI/Phone/WBP_Phone` and a thumbnail widget

- New **`/Game/UI/Phone/WBP_GalleryThumb`**, about 160 × 90 + padding 4:
  - variable **`Photo`** (Texture2D, Expose on Spawn);
  - Image **`ThumbImage`** 152 × 86 (a grey placeholder when Photo is null);
  - function **`SetSelected(bSelected)`**: white outline 3 px when selected, none otherwise.
- In `WBP_Phone`, next to `MessagesPage`, add these, Collapsed by default:
  - **`CameraPage`**: black; centred `T_App_Camera` 120 × 120 and "Camera" (24). Seen only while the phone comes up.
  - **`GalleryPage`** (black 0.9) → WidgetSwitcher **`GallerySwitcher`**:
    - 0 **`GalleryGridView`**:
      - title "Gallery" (30, padding 20);
      - ScrollBox **`GalleryScroll`** → UniformGridPanel **`GalleryGrid`** (slot padding 6);
      - **`NoPhotosText`** "No photos" (20, grey, centred, Collapsed).
    - 1 **`GalleryPhotoView`**:
      - Image **`GalleryPhoto`** 520 × 292, centred vertically;
      - under it **`GalleryTimeText`** (18) and **`GalleryIndexText`** (18, right), e.g. "3 / 12";
      - **`DeletePrompt`** (Collapsed), a dark rounded box over the photo: "Delete photo?" (24) and
        "LMB / E: Delete   RMB: Cancel" (16).
- Variable `GalleryThumbs` (array of `WBP_GalleryThumb`).
- Events:
  - **App Opened**: AppId `Camera` → `HomePanel` Collapsed, `CameraPage` Visible. AppId `Gallery` →
    `HomePanel` Collapsed, `GalleryPage` Visible.
  - **App Closed**: also Collapse `CameraPage` and `GalleryPage`.
  - **Gallery Show Grid (Photos, SelectedIndex, Columns)**:
    - `GallerySwitcher` index 0;
    - clear `GalleryGrid` and `GalleryThumbs`;
    - for each photo, a `WBP_GalleryThumb` at Row = i / Columns, Column = i % Columns;
    - `NoPhotosText` Visible when empty;
    - select SelectedIndex;
    - HintText = "Arrows: Move   LMB / E: Open   RMB: Back".
  - **Gallery Selection Changed**: SetSelected on all thumbs; `GalleryScroll` → Scroll Widget Into View.
  - **Gallery Show Photo (Photo, Time, Index, Count)**:
    - `GallerySwitcher` index 1;
    - `GalleryPhoto` = Photo;
    - `GalleryTimeText` = Time;
    - `GalleryIndexText` = (Index + 1) + " / " + Count;
    - HintText = "Left / Right: Browse   LMB / E: Delete   RMB: Back".
  - **Gallery Delete Prompt (bShow)**: `DeletePrompt` Visible / Collapsed.

Compile and save.

## 5. Player controller `BP_MainHorrorPlayerController`

- **PhoneCamera** component:
  - View Widget Class = `WBP_CameraView`;
  - Filter Material = `M_PhoneCameraFilter` if step 2 made it;
  - sounds: use short existing UI sounds if the project has any, else leave them empty (report).
- **Phone** → **Apps**: append, keeping Flashlight and Messages first:
  - **Phone App: Camera** — Icon `T_App_Camera`;
  - **Phone App: Gallery** — Icon `T_App_Gallery`.

## 6. Test targets in `Lvl_StalkerTest` (folder `/Game/Blueprints/Test/`)

- **`BP_PhotoTest_Marks`** (Actor):
  - a 100 × 100 plane on the floor with a dark red unlit material (a "stain"), no collision;
  - a **HorrorPhotoTarget** in its middle, Visibility Always;
  - On Photographed → Print String "Photo: stain" (3 s).
  - Place it about 6 m from the Player Start, in the light.
- **`BP_PhotoTest_Figure`** (Actor):
  - a Skeletal Mesh `SKM_Manny_Simple` (single node `MM_Idle`, like `BP_TestTalker`), collision **NoCollision**;
  - a **HorrorPhotoTarget** at chest height (Z 130 above the feet), Visibility **Only On Photo**;
  - On Photographed → Print String "Photo: figure" (3 s).
  - Place it in a dim corner about 10 m away, facing the room.
- **`BP_PhotoTest_Symbol`** (Actor):
  - a 120 × 120 plane on a wall with an emissive red material (draw a simple circle with a cross if you can,
    else plain emissive), no collision;
  - a **HorrorPhotoTarget**, Visibility **Through Camera**;
  - On Photographed → Print String "Photo: symbol".
- Save the level.

## 7. Test in PIE (report each)

1. Home screen: Flashlight, Messages, Camera, Gallery icons (the real icons).
2. Open Camera:
   - the phone comes to the eyes, then the camera view fades in;
   - the arms and phone are gone, the HUD is hidden, the filter is visible;
   - mouse look turns the view; WASD walks slowly.
3. Wheel / up / down: zoom 1x → 3x, smooth, and look gets slower. Left / right: PHOTO → FLASH → NIGHT. NIGHT
   makes a dark corner visible in green, and the battery % drops visibly faster.
4. LMB:
   - the shutter flash happens and the thumbnail appears;
   - "Photo: stain" prints when the stain is in the frame, and nothing prints when it is out of the frame or
     behind a wall;
   - FLASH lights the shot (check the thumbnail).
5. `BP_PhotoTest_Symbol` is invisible to the eyes but visible in the viewfinder. `BP_PhotoTest_Figure` is invisible
   in both, but appears on the photo (thumbnail / gallery) and prints "Photo: figure".
6. RMB: back to the home screen, the normal view and HUD return, and the arms hold the phone again.
7. Gallery:
   - the newest photo is first;
   - LMB / E opens it big with its time and "1 / N", and left / right browse;
   - LMB / E then LMB / E deletes; RMB cancels.
8. Save, then load: the photos are still in the Gallery. Take 30 photos: the 31st shows "Storage full".
9. TAB while in the camera view (light off): the phone goes away cleanly, with no hidden arms or HUD left behind.

## 8. Report

- Assets created / changed (paths), the filter material (made or skipped), the widget trees, the test results, the
  frame rate in the camera view compared to normal (`stat fps`), anything that didn't match these instructions.
