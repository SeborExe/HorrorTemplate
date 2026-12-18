# Phone polish: battery and clock — editor setup

Work through MCP tools. Don't change C++. Don't touch Config files, except Project Settings → Game → **Horror
Template** (step 6). Don't start or close the editor. If something doesn't match, stop and report.

## What the C++ gives you

- **Dead battery** (`UHorrorPhoneComponent`): the battery drains from the LED, the camera's Night mode / flash and now
  also the screen (**Screen Battery Drain** 0.05 %/s while the UI is up or in a call). At 0 % the phone is dead:
  the screen goes black, apps / LED / camera don't work, calls wait (`UHorrorPhoneCallComponent` rings them once the
  phone can) and messages wait (`UHorrorMessagesComponent` pauses). Raising a dead phone shows the screen's
  **Battery Empty** panel for **Dead Screen Time** 1.5 s, then the screen goes black (the widget component is hidden,
  the dark glass of `SM_Phone` shows). It wakes up at **Min Boot Battery** 2 %.
  Blueprint: **Is Battery Dead**, **Can Receive Calls**, **Is On Charger**, event **On Battery Dead Changed**.
- **Low battery**: **Low Battery Warnings** 15 / 5 → **Low Battery Sound** + the screen's popup for
  **Low Battery Popup Time** 3 s; the screen dims to **Low Battery Screen Scale** 0.75 (on `AHorrorPhone`) while low.
- `UHorrorPhoneWidget` (parent of `WBP_Phone`), new events:
  - **Show Battery Empty (bShow)** — show / hide a child named `BatteryEmptyPanel`;
  - **Show Low Battery Warning (bShow, Percent)** — show / hide a child named `LowBatteryPopup`.
  - Faded Widgets defaults now also hold `LowBatteryPopup` and `BatteryEmptyPanel` (0.15 / 0).
- **`AHorrorPhoneCharger`** (`: AInteractiveObject`, Blueprintable): E = "Charge phone" leaves the phone on it (the
  phone is not in the pocket: TAB does nothing, calls wait), E = "Take phone (64%)" takes it back. Charges
  **Charge Rate** 1 %/s, only while **Power Circuit** has power (empty = always). Components `ChargerMesh` (root),
  `PhoneMesh` (shown only while the phone is here), `StatusLight` (Charging Color orange-red, Full Color green, off
  without power). **Holds Phone** is saved; tick it on an instance to start the level with the phone charging.
  Event **Phone Changed (bPhoneHere)**, callable **Set Phone On Charger**.
- **`AHorrorBatteryPickup`** (`: AInteractiveObject`, Blueprintable): E = "Take batteries" refills the emptiest light
  item in the inventory by **Charge Amount** 100 (and the phone with **Charges Phone**), then it is used up (hidden,
  saved). With nothing to charge it refuses with the Denied Comment "I don't need these yet."
  New on `ALightItem`: **Recharge Battery (Amount)**.
- **Clock**: Project Settings → Horror Template → **Phone | Clock**: Start Hour 23, Start Minute 40, Speed 1 (clock
  minutes per real minute, 0 = only scripts), 24 Hour Clock on. Saved with the phone. Nodes on the phone component:
  **Set Phone Time (Hour, Minute)**, **Advance Phone Time (Minutes)**, **Set Clock Running**, **Get Phone Time**;
  **Set Clock Text** now takes "23:05" as a time and any other text as an override ("??:??", empty = back to the clock).
  Dialogue action **Set Phone Time** (set, or Advance by minutes). Messages, calls and photos keep taking their time
  from the clock.
- **Messages**: the contact's "typing..." sometimes stops and starts again before the message (**Typing Pause
  Chance** 0.3, **Max Typing Pauses** 1, pause 1.5–4 s) on the Messages component.
- New default sound slots (Project Settings → Horror Template → Default Sounds | Phone): **Phone Low Battery Sound**,
  **Phone Shutdown Sound**, **Phone Charger Sound**.
- Console (PIE): `Horror.Phone.SetBattery <0-100>`, `Horror.Phone.SetTime <HH:MM>`.

## Steps

### 1. `WBP_Phone` (`/Game/UI/Phone/WBP_Phone`)

Look at the existing status bar (`ClockText`, `BatteryText`) and the `NotificationBanner` for fonts and brushes, and
match them.

1. **`BatteryEmptyPanel`**: a Border, fill black (alpha 1), anchored to fill the whole screen (offsets 0), top of the Z
   order (above everything, also the status bar), Visibility **Collapsed**, not hit-testable. Inside, centred:
   - a battery outline built from Borders: a 140 × 64 Border with no fill and a 5 px outline in red
     (0.85, 0.1, 0.08), plus a 10 × 26 red Border as the tip on its right side;
   - under it a TextBlock "Battery empty" (light grey, about 26 px, centred, 24 px below the icon).
2. **`LowBatteryPopup`**: a rounded Border (copy the `NotificationBanner` brush) near the top below the status bar,
   about 460 × 120, Visibility **Collapsed**. Inside two TextBlocks: "Battery low" (white, bold) and
   **`LowBatteryText`** (light grey), e.g. "15% remaining".
3. Event graph:
   - **Event Show Battery Empty (bShow)** → `BatteryEmptyPanel` Set Visibility (bShow ? Visible : Collapsed).
   - **Event Show Low Battery Warning (bShow, Percent)** → if bShow: `LowBatteryText` Set Text = Format
     "{Percent}% remaining"; then `LowBatteryPopup` Set Visibility (bShow ? Visible : Collapsed).
   - **Battery Changed (Percent, bLow)**: if the graph doesn't colour `BatteryText` yet, make it red
     (0.9, 0.2, 0.15) while bLow and white otherwise. Leave the rest of the graph alone.
4. Class Defaults → **Phone | Fades → Faded Widgets**: make sure the list holds `NotificationBanner`, `InCallOverlay`,
   `TorchDim` (0.2 / 0.2), `LowBatteryPopup` (-1 / -1) and `BatteryEmptyPanel` (0.15 / 0). Add the missing ones.
5. Compile and save.

### 2. `BP_PhoneCharger` (new, `/Game/Blueprints/InteractablePlace/`, parent `HorrorPhoneCharger`)

- `ChargerMesh`: engine `/Engine/BasicShapes/Cube`, scale (0.04, 0.06, 0.08) (a wall plug, about 4 × 6 × 8 cm),
  a dark grey material if one exists in the project (else leave the default). Collision on (the interaction trace must hit it).
- `PhoneMesh`: `SM_Phone` (`/Game/Blueprints/Item/Phone/SM_Phone`) with its `MI_Phone_*` materials, lying flat with
  the screen up, about 10 cm in front of the plug and 4 cm lower (like on a shelf / the floor under the socket).
  Check it in the viewport: the screen glass must face up. NoCollision (already set by C++).
- `StatusLight`: at the plug's front face, Intensity Units **Candelas**, Intensity **0.5**, Attenuation Radius 40,
  Cast Shadows off. (Tune by eye: a small glow on the plug, it must not light the room.)
- Compile and save.

### 3. `BP_BatteryPickup` (new, `/Game/Blueprints/Item/`, parent `HorrorBatteryPickup`)

- `BatteryMesh`: engine `/Engine/BasicShapes/Cylinder`, scale (0.014, 0.014, 0.05) (an AA battery), lying on its side
  (roll 90). Collision on. Any dark material with some colour if available.
- Compile and save.

### 4. `Lvl_StalkerTest`

1. Read `FuseBox_B`'s **Circuits**. Place **`Charger_B`** (`BP_PhoneCharger`) low on a wall of room B, not more than
   3 m from `FuseBox_B`, **Power Circuit** = the first circuit of `FuseBox_B` (so it charges only after the fuse box
   is fixed). Make sure the player can reach and aim at it (not inside the wall).
2. Place **`Battery_Test`** (`BP_BatteryPickup`) on the floor near the player start, easy to see.
3. Save the level.

### 5. `BP_MainHorrorPlayerController`

Don't change anything. Only check: the **Phone** component has no saved override for **Clock Text** and the
**Messages** component shows the new Typing Pause values (0.3 / 1 / 1.5 / 4).

### 6. Project Settings → Game → Horror Template

- Default Sounds | Phone: **Phone Low Battery Sound** = `/Game/Audio/Synth/Phone/S_Phone_Buzz`, **Phone Shutdown
  Sound** = `/Game/Audio/Synth/Cam/S_Cam_Error`, **Phone Charger Sound** = `/Game/Audio/Synth/Light/S_Light_SwitchClick`.
- Phone | Clock: leave the defaults (23 / 40 / 1 / on).

## Report

- What was created and where, the names of the new widgets in `WBP_Phone`, the Faded Widgets list.
- `FuseBox_B`'s circuit used for `Charger_B`, and both actors' locations.
- Anything that didn't match.

## Test (the user, in PIE, `Lvl_StalkerTest`)

1. TAB: the clock shows 23:40 and goes on by a minute every real minute. `Horror.Phone.SetTime 03:13` → 03:13.
   `Horror.Phone.SetTime ??:??` → "??:??". `Horror.Phone.SetTime 23:59` → back to a running clock.
2. `Horror.Phone.SetBattery 16`, open an app and wait: at 15 % the buzz + "Battery low 15% remaining", the screen dims.
3. `Horror.Phone.SetBattery 1` with the UI open and the LED on: the phone dies (shutdown sound, Battery Empty panel,
   then black). Arrows / E do nothing, RMB / TAB put it away. TAB again: empty battery for 1.5 s, then black.
4. While dead: start a test SMS / call (trigger or `DLG_Test` option): nothing comes. `Horror.Phone.SetBattery 50`:
   the message arrives and the call rings.
5. `Charger_B` before the fuse box: "Charge phone" → the phone lies on it, TAB does nothing, no light (no power),
   prompt "Take phone (no power)". Fix the fuse box: the status light glows, the battery goes up 1 %/s, green at 100 %.
   Take it: the phone is back in the pocket.
6. Flashlight with a low battery: `Battery_Test` → refilled, the batteries disappear. With a full flashlight it says
   "I don't need these yet." Save + load: the batteries stay gone, the charger keeps the phone if it was on it.
7. Messages: the contact's "typing..." sometimes disappears and comes back before the message.
