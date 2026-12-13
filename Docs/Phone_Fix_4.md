# Phone Fix 4: natural wrist (pose fitted to the arm)

C++ changes (already in the repo, build first):
- `UHorrorPhoneComponent` fits the Use / Torch pose to the right arm every frame:
  1. **Max Reach** (0.88): if the wrist is further from the shoulder (`upperarm_r`) than 88% of the arm's length, the phone slides towards the camera along the view ray. It stays at the same place on the screen and looks a bit bigger. **Min Pull Ratio** (0.7) limits the slide.
  2. **Max Wrist Bend** (30°): the forearm is computed like the Two Bone IK will place it. If the hand would bend more than this from the forearm, the phone tilts with the hand (about the wrist).
  3. **Elbow Target Offset** (0, 35, -45), the IK joint target, moved here from the anim instance.
- `UHorrorPlayerAnimInstance`: the property `PhoneElbowOffset` is gone. The elbow target now comes from the phone component (`PhoneElbowTarget` variable, unchanged name).
- `Horror.Phone.Debug 1` prints a second line: shoulder in camera space, arm length, reach %, pulled-to %, wrist bend before the fix.

## Steps

1. Build the project in Rider (Development Editor) and open the editor.
2. `ABP_HorrorPlayer`: compile. If anything used `PhoneElbowOffset`, it shows an error now: remove that use (the joint target pin must stay connected to `PhoneElbowTarget`). In **PhoneHandIK** (Two Bone IK) check: **Allow Stretching** off, **Maintain Effector Rel Rot** off, Joint Target Location Space = World Space. Compile, save.
3. `BP_MainHorrorPlayerController` → component **Phone**: no overrides in the categories **Poses** and **Hand** (reset any yellow arrow). Compile, save.
4. PIE in `Lvl_StalkerTest`. Console: `Horror.Phone.Debug 1`.
   - TAB (UI open), stand still: copy both yellow lines.
   - Flashlight on, TAB to Torch mode, stand still: copy both lines again.
   - Look at the hand in first person and in third person (F8 / eject or a second camera), as in the earlier screenshots.
5. Report: the 4 yellow lines (2 per mode), whether the wrist still looks bent, and whether the phone is readable (not tilted too much, not too big). Do not tune the values yourself.

If the phone tilts too much, the next knob is **Elbow Target Offset** (elbow lower / more outwards), not Max Wrist Bend. I'll change it in C++ after your numbers.
