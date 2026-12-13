# Phone Fix 3: hand reach and one-frame lag

C++ changes (already in the repo, build first):
- `UHorrorPhoneComponent` defaults: **Use Pose** (34, 2, -8) pitch -8, **Torch Pose** (32, 12, -15) rot (-4, -6, 0). Both are now inside the arm's reach.
- The hand IK target comes from `UHorrorPhoneComponent::GetHandTarget` (this frame's pose + the pawn's view rotation). Before, the anim read the phone actor and the camera, which are a frame old (the camera turns to the view rotation only in the camera update).
- The phone component ticks in PrePhysics, and the pawn's skeletal meshes tick after it (tick prerequisites).
- `Horror.Phone.Debug 1` now also prints `Phone: hand_r to Grip X cm` on screen.

## Steps

1. Build the project in Rider (Development Editor) and open the editor.
2. `BP_MainHorrorPlayerController` → component **Phone**: **Use Pose**, **Torch Pose** and **Stowed Pose** must have no overrides. If any of them shows the yellow "reset to default" arrow, click it. Compile, save.
3. `BP_Phone` → **Grip** stays at location (3, 4, -5), rotation (0, 0, 0). Don't change it.
4. `ABP_HorrorPlayer` → **PhoneHandIK** (Two Bone IK): leave **Allow Stretching** off. Check the order in the AnimGraph: the node that adds `HoldPoseAimRotation` to `upperarm_r` must come **before** PhoneHandIK (a rotation after the IK moves the hand off the phone). If it is after, move it before the IK, compile and save. Report which order you found.
5. PIE in `Lvl_StalkerTest`. In the console: `Horror.Phone.Debug 1`.
   - TAB (UI open), stand still, look straight ahead: read `hand_r to Grip`. Then look up / down.
   - Turn the flashlight on, TAB to Torch mode: read the value again.
   - Turn the view fast left and right in both modes: the hand should stay on the phone (no trailing).
6. Report: the distance in Use and Torch (standing still, ahead / up / down), the AnimGraph order from step 4, and how the hand looks in both modes (take screenshots if you can).

Expected: under 1 cm while standing still. If Use or Torch still shows 2 cm or more, report which one and the value. Do not tune the poses in the BP: the defaults are set in C++.
