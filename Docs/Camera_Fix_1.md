# Camera Fix 1 (after the first camera test)

C++ changes (build first):

- **Dark photos:** scene captures turn Lumen GI and reflections off by default, so rooms lit by bounce light came
  out dark or black. `PhoneCamera` now turns Lumen on for the photo capture (**Photo Lumen**, on by default).
  New **Photo Brightness** (1.0) scales only the saved photos, for fine tuning.
- **Night warning:** Night no longer uses an exposure bias (it pushed the view out of Lumen's cached pre-exposure
  range). It brightens with **Night Gain** (4.0) on top of Night Tint. **Night Exposure Bias** now defaults to 0.
- **Red room:** a photo target with Visibility ThroughCamera / OnlyOnPhoto now strips its owner's meshes of
  "Affect Dynamic Indirect Lighting" and "Cast Shadow" (**Strip Hidden Lighting**, on by default), so an emissive
  sign no longer tints the room through Lumen. Restored if Visibility goes back to Always.

## Steps in the editor

1. Open the player controller Blueprint that has the `PhoneCamera` component. In its details, if **Night Exposure
   Bias** is overridden (not the default 0), reset it to default. Leave **Night Gain**, **Photo Lumen** and
   **Photo Brightness** at their defaults.
2. Do not lower the emission of the test symbol (the C++ fix covers it). If you already lowered it, put it back.
3. Do not change anything else.

## Test (use a save slot other than Slot_0 if the test saves)

1. Dark corner, mode PHOTO, no flash: the photo in the Gallery should be about as bright as the viewfinder.
   If it is clearly darker or brighter, try **Photo Brightness** 1.3 / 0.8 on `PhoneCamera` and report the value
   that matches (do not keep the change without reporting it).
2. Mode NIGHT: no Lumen warning about r.EyeAdaptation.CachedLightingPreExposure; picture bright and green.
3. The red ThroughCamera symbol: the room is no longer red in the camera view, and the symbol casts no shadow.
4. Gallery hand: run `Horror.Phone.Debug 1` in the console, open the Gallery (once right after starting the game,
   once after using the Camera) and take a screenshot each time. Report whether the arm is visible at all and
   whether it is the same as in Messages.

Write the results in your report. Do not edit C++.
