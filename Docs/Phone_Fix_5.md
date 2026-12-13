# Phone Fix 5: phone on a hand socket (tuned by eye)

C++ changes (already in the repo, build first):
- `UHorrorPhoneComponent` → new property **Hand Socket** (default `PhoneSocket`). When the first person arms have a socket with this name, the phone rides on it while it is out, so it is always exactly in the hand. The hand is then moved and turned by the IK so the phone lands on the held pose (Use / Torch, fitted to the arm as in Fix 4).
- Without the socket, everything works as before: the phone follows the camera and the hand goes to the Grip.
- `Horror.Phone.Debug 1` without the socket shows a cyan line, "same hold as a hand_r socket: Location ... Rotation ...". That is the current hold written as socket values, a starting point.

## Part A: Claude in Rider

1. Build the project in Rider (Development Editor) and open the editor.
2. PIE in `Lvl_StalkerTest`. Console: `Horror.Phone.Debug 1`. TAB, stand still, look straight ahead. Note the cyan line (Location X Y Z, Rotation X Y Z). Stop PIE.
3. Find the skeleton of the pawn's **First Person Mesh** (the skeletal mesh set on the First Person Mesh component of the player pawn Blueprint → its Skeleton asset).
4. In that Skeleton, add a socket on bone **hand_r** named **PhoneSocket**. Set its Relative Location / Relative Rotation to the cyan values from step 2 (Rotation X = Roll, Y = Pitch, Z = Yaw). Scale 1. Save the Skeleton.
5. If the tools allow it: on PhoneSocket add the preview asset **SM_Phone**, and set the Skeleton editor's preview animation to **MM_Flashlight_Hold**. Save.
6. `BP_MainHorrorPlayerController` → component **Phone** → Hand Socket must be `PhoneSocket` (no override).
7. PIE again with `Horror.Phone.Debug 1`: the first yellow line must now say "on the hand socket". Report the yellow lines in Use and Torch mode.

If a step can't be done with the tools (socket, preview asset), say which, and the user will do it by hand.

## Part B: the user, by eye (Skeleton editor)

Open the Skeleton, select **PhoneSocket** (SM_Phone preview on it, preview animation MM_Flashlight_Hold). Move and rotate the socket until the phone sits in the hand like a real phone:
- the phone's back lies against the palm and fingers, and the screen faces away from the palm;
- the four fingers wrap the phone's left edge (as seen when looking at the screen), with the fingertips just over that edge;
- the thumb rests along the right edge or lightly over the screen's right part;
- the bottom of the phone is near the heel of the hand, not past the wrist.

Save, PIE: the phone should be in the hand in both modes. If the phone on screen sits too high, too low or too turned, that is the poses (Use / Torch Pose), not the socket: tell Claude in this thread.
