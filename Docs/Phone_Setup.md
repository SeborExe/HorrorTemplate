# Phone (step 1: model, TAB raise / lower, home screen, Flashlight app) — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++. The only config change allowed is Project Settings →
Game → Horror Template (step 7).

## What the C++ gives you (read the headers in `Source/HorrorTemplate/Phone/Public/`)

- **`AHorrorPhone`** (`HorrorPhone.h`, abstract, child of `AFlashlightItem`): the phone actor in the right hand.
  - Components: `Mesh` (root, from `AItemBase`), `LightComponent` (spot light = the LED, from `AFlashlightItem`),
    **`Screen`** (`UWidgetComponent`, world space, 540 × 960 px, scale 0.01174, at (-0.43, 0, 0.15), yaw 180),
    **`Grip`** (scene component: the target transform of the `hand_r` bone).
  - Mesh and Screen are made First Person primitives in BeginPlay. Never saved by itself.
- **`UHorrorPhoneComponent`** (`HorrorPhoneComponent.h`) — already on the player controller as **`Phone`**.
  It spawns the phone (class from Project Settings), attaches it to the first person camera and animates it
  procedurally between `StowedPose`, `UsePose` and `TorchPose` (relative to the camera). Modes: Stowed / Using /
  Torch. It holds the **`Apps`** list (instanced `UHorrorPhoneApp` objects; empty = one Flashlight app is added).
- **`UHorrorPhoneApp`** (`HorrorPhoneApp.h`): AppId, Display Name, Icon, Visible; events On Opened / On Closed /
  Handle Navigate / Handle Select / Handle Back. **`UHorrorPhoneApp_Flashlight`**: Select toggles the LED.
- **`UHorrorPhoneWidget`** (`HorrorPhoneWidget.h`): parent of the screen UI. BlueprintImplementableEvents:
  `ShowHome(Apps, SelectedIndex, Columns)`, `SelectionChanged(SelectedIndex)`, `AppOpened(App)`, `AppClosed(App)`,
  `FlashlightChanged(bOn)`, `BatteryChanged(Percent, bLow)`, `ClockChanged(Time)`, `ModeChanged(Mode)`.
- **`AHorrorPlayerPawn`**: new **`PhoneAction`** and **`PhoneNavigateAction`** properties.
- **`UHorrorPlayerAnimInstance`**: new **`PhoneHoldPose`**, **`PhoneElbowOffset`** (defaults) and the runtime
  variables **`PhoneIKAlpha`**, **`PhoneHandLocation`**, **`PhoneHandRotation`**, **`PhoneElbowTarget`**,
  **`bPhoneInHand`**. While the phone is out, `RightHandHoldPose` is `PhoneHoldPose` instead of the item's pose.
- **`UHorrorProjectSettings`**: new **Phone → Phone Class**.
- Console: **`Horror.Phone.Debug 1`** draws the Grip axes (long) and the `hand_r` bone axes (short).

## 1. Import the source art (`SourceArt/Phone/` in the repo root)

Destination folder: **`/Game/Blueprints/Item/Phone/`** (textures in `/Game/Blueprints/Item/Phone/Textures/`).

- **`SM_Phone.obj`** (+ `SM_Phone.mtl`): import as a static mesh named `SM_Phone`. Default Interchange settings,
  uniform scale 1, no rotation offset, no collision needed. The file is written in Unreal's frame (Z up, cm).
  - Verify the result and report the bounds. Expected: **X ≈ -0.43 … 0.55, Y ≈ ±3.66, Z ≈ ±7.1** (cm), the
    screen (black glass, material slot `Screen`) facing **-X**, power button on **+Y**, camera bump on the back (+X).
  - If the size is 100× off or the mesh lies on its side / faces another way, fix it with the import options
    (uniform scale / offset rotation) and re-import until the numbers above match. Report what you changed.
  - Material slots must be **Body, Front, Screen, Details** (4 slots). Report if the importer merged or renamed them.
- **`T_Phone_Wallpaper.png`** and **`T_App_Flashlight.png`, `T_App_Journal.png`, `T_App_Messages.png`,
  `T_App_Phone.png`**: import as textures. For all of them set Texture Group **UI**, Compression
  **UserInterface2D (RGBA)**, Mip Gen Settings **NoMipmaps**, sRGB on.

## 2. Phone materials

- Create **`M_Phone`** (Opaque, Default Lit) with parameters `BaseColor` (vector), `Metallic`, `Roughness`,
  `Specular` (scalars, default 0.5).
- Create 4 instances and assign them to the slots of `SM_Phone`:
  - `MI_Phone_Body` — BaseColor (0.035, 0.04, 0.045), Metallic 0, Roughness 0.45
  - `MI_Phone_Front` — BaseColor (0.01, 0.01, 0.012), Metallic 0, Roughness 0.08, Specular 0.7 (black glass)
  - `MI_Phone_Screen` — BaseColor (0, 0, 0), Metallic 0, Roughness 0.05, Specular 0.7 (screen off)
  - `MI_Phone_Details` — BaseColor (0.55, 0.57, 0.6), Metallic 1, Roughness 0.3 (chrome rim, buttons, camera)
- Delete the materials the OBJ import may have created, if nothing else uses them.

## 3. App icon widget: `/Game/UI/Phone/WBP_PhoneAppIcon` (parent UserWidget)

About 150 × 170:
- `SizeBox` 150 × 170 → `Border` **`Highlight`** (rounded look is optional; Brush tint white with alpha 0,
  padding 8) → `VerticalBox`:
  - `Image` **`IconImage`** 110 × 110, centred;
  - `TextBlock` **`NameText`**, size 18, white, centred, with a soft shadow.
- Variable **`App`** (`HorrorPhoneApp` object reference, Instance Editable, Expose on Spawn).
- Function **`SetSelected(bSelected)`**: `Highlight` Brush Color alpha 0.28 when selected, else 0.
- Event Construct: `NameText` = App → Get Display Name; `IconImage` = App → Get Icon → Load Asset Blocking →
  cast to Texture2D → Set Brush From Texture (skip when the icon is empty).

## 4. Screen UI: `/Game/UI/Phone/WBP_Phone` (parent **HorrorPhoneWidget**)

Design size **540 × 960** (Fill Screen off, Desired on Screen = Custom 540 × 960). All text in English.
- Root `Overlay` (fill):
  - `Image` **`Wallpaper`** = `T_Phone_Wallpaper`, fill.
  - `VerticalBox` (fill):
    - **Status bar** (height 48, black 35 % background): `TextBlock` **`ClockText`** left (size 22, white);
      spacer; `Image` **`TorchIcon`** 24 × 24 = `T_App_Flashlight`, Collapsed by default; `TextBlock`
      **`BatteryText`** right (size 20, white), e.g. "100%".
    - **`HomePanel`** (fill, padding 30 / 60 / 30 / 0): `UniformGridPanel` **`AppGrid`** (slot padding 12).
    - **`FlashlightPage`** (fill, Collapsed by default, dark background black 80 %): centred `VerticalBox`:
      `TextBlock` "Flashlight" (size 34, white); spacer 40; `Border` **`TorchButton`** 220 × 220 (circle look via
      a round brush or a plain square, tint grey 0.25 when off / white when on) with `Image` = `T_App_Flashlight`
      inside; spacer 30; `TextBlock` **`TorchStateText`** "OFF" (size 28).
    - **Hint bar** (height 64, black 50 %): `TextBlock` **`HintText`** (size 16, grey 0.8, centred):
      "Arrows / Wheel: Move   LMB / E: Open   RMB: Back   TAB: Close".
  - `Image` **`TorchDim`** (fill, black, alpha 0.75, Collapsed): dims the screen while the phone is a flashlight.
- Variable `IconWidgets` (array of `WBP_PhoneAppIcon`).
- Events (override the parent's events):
  - **Show Home**: Clear Children of `AppGrid`, clear `IconWidgets`; for each app (index i) Create Widget
    `WBP_PhoneAppIcon` (App = element), add it to `AppGrid` at Row = i / Columns, Column = i % Columns, add to
    `IconWidgets`; then select `SelectedIndex` (SetSelected true on that icon, false on the others).
  - **Selection Changed**: SetSelected(true) on `IconWidgets[SelectedIndex]`, false on the others.
  - **App Opened**: if App → Get App Id == `Flashlight`: `HomePanel` Collapsed, `FlashlightPage` Visible,
    `HintText` = "LMB / E: Toggle   RMB: Back   TAB: Close".
  - **App Closed**: `FlashlightPage` Collapsed, `HomePanel` Visible, `HintText` back to the home hint.
  - **Flashlight Changed (bOn)**: `TorchStateText` = "ON" / "OFF"; `TorchButton` tint white / grey 0.25;
    `TorchIcon` Visible / Collapsed.
  - **Battery Changed (Percent, bLow)**: `BatteryText` = Percent as integer + "%"; red (1, 0.25, 0.2) when bLow,
    else white.
  - **Clock Changed (Time)**: `ClockText` = Time.
  - **Mode Changed (Mode)**: `TorchDim` Visible when Mode == Torch, else Collapsed.

## 5. Phone Blueprint: `/Game/Blueprints/Item/Phone/BP_Phone` (parent **HorrorPhone**)

- `Mesh`: Static Mesh `SM_Phone` (collision stays NoCollision from C++).
- `Screen`: Widget Class **`WBP_Phone`**; keep Draw Size 540 × 960 and the C++ transform.
  If step 1 had to rotate / move the mesh, check that the widget lies exactly on the black glass (front face at
  X = -0.405) and report the transform you used.
- `LightComponent` (spot): Intensity about half of the flashlight Blueprint's beam, Outer Cone 42, Inner Cone 18,
  Attenuation Radius 1500, Light Color slightly cold white (Temperature 6500 K if used), Cast Shadows on.
  Copy any other light settings (IES, Use Inverse Squared Falloff, Units) from the flashlight Blueprint.
- `Grip`: keep the C++ default location (3, 1.5, -9) and rotation (0, 0, 0) for now; step 9 tunes it.
- Class Defaults: Item Data → Display Name "Phone"; Battery Life Seconds 600; Low Battery Threshold 15.

## 6. Input

- Create **`IA_Phone`** (Digital/bool, **no triggers**) and **`IA_PhoneNavigate`** (**Axis2D**) next to the other
  `IA_*` actions.
- In `IMC_Default`:
  - `IA_Phone` → **Tab**, no triggers / modifiers. First check that Tab is not mapped to anything else; report it.
  - `IA_PhoneNavigate` →
    - **Right** (no modifiers), **Left** (Negate);
    - **Up** (Swizzle Input Axis Values, YXZ), **Down** (Swizzle YXZ + Negate);
    - **Mouse Wheel Axis** (Negate) — wheel down = next app, wheel up = previous.
- `BP_HorrorPlayerPawn`: **Phone Action** = `IA_Phone`, **Phone Navigate Action** = `IA_PhoneNavigate`.

## 7. Project Settings

Project Settings → Game → Horror Template → **Phone → Phone Class** = `BP_Phone`.

## 8. Arms: `ABP_HorrorPlayer`

- Class Defaults: **Phone Hold Pose** = `MM_Flashlight_Hold` (curled fingers; placeholder). Leave Phone Elbow Offset
  at (0, 35, -45).
- AnimGraph: after `DefaultSlot` and before the foot IK, add (with Local → Component / Component → Local
  conversions as needed):
  1. **Two Bone IK** — IK Bone `hand_r`; Effector Location Space **World Space**, Effector Location bound to
     **`PhoneHandLocation`**; Joint Target Location Space **World Space**, Joint Target bound to
     **`PhoneElbowTarget`**; Allow Stretching off; Take Rotation from Effector Space off; Maintain Effector
     Relative Rotation off; **Alpha** bound to **`PhoneIKAlpha`**.
  2. **Transform (Modify) Bone** — Bone `hand_r`; Translation Mode Ignore; Rotation Mode **Replace Existing**,
     Rotation Space **World Space**, Rotation bound to **`PhoneHandRotation`**; Scale Ignore; **Alpha** bound to
     **`PhoneIKAlpha`**.
- Compile and save. Report the final node chain.

## 9. Grip tuning (needs PIE; do as much as you can and report)

The hand bone takes the Grip's world location and rotation exactly, so the Grip's transform in `BP_Phone`
decides how the hand looks. Its rotation depends on the `hand_r` bone axes of the arms skeleton.
- Start PIE in `Lvl_StalkerTest`, press Tab, run console `Horror.Phone.Debug 1`.
- Eject (F8), select the spawned `BP_Phone` in the Outliner and edit **Grip** live until the right hand holds the
  phone from behind / the right side: palm on the back of the phone, fingers to the left edge, thumb on the right
  edge, wrist below the phone.
- Copy the final Grip transform into `BP_Phone` and report it. If no rotation looks right, set the Transform
  (Modify) Bone's Alpha to 0 and report, so the C++ side can be adjusted.

## 10. Test in PIE (report each)

1. Tab: the phone comes up from below in the right hand within ~0.35 s; the right hand's item (if any) disappears.
2. Mouse look is locked; WASD walks slowly; Shift does not sprint; Q zoom does nothing.
3. Arrows / wheel move the highlight; LMB or E opens Flashlight; LMB / E toggles the light (LED lights the
   world); RMB / Esc goes back to the home screen.
4. Light on → Tab: the phone moves to the low flashlight pose, normal controls, screen dimmed; RMB toggles the
   light; the stalker reacts to the light like to the flashlight.
5. Tab in flashlight pose → back to the UI. Hold Tab (~0.4 s) → the phone goes away at once and the light is off.
6. Light off in the UI → Tab: the phone goes away; the previous right-hand item comes back (its light back on if
   it was on).
7. With the phone out: entering a hiding spot, inspecting an item, opening the journal (J) or talking to the NPC
   puts the phone away. G does not drop the hidden item.
8. The battery % on the screen goes down while the light is on (600 s for 100 %).
9. Save, quit, load: the battery level is kept, the phone starts stowed.

## 11. Report

- Assets created / changed, with paths; the import bounds from step 1; the input mappings; the ABP node chain;
  the tuned Grip transform; the test results; anything that didn't match these instructions.
