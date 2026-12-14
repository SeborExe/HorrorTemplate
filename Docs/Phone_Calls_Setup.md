# Phone step 4: Journal app and incoming calls — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already built.
- Work through MCP tools. Never edit `.uasset` files directly, don't change C++.
- Don't launch or close the editor. Don't touch `Config/*.ini` (no new gameplay tags).
- Level changes only in `Lvl_StalkerTest`. All in-game text in English.
- Keep no Use / Torch / Read / Call Pose overrides in `BP_MainHorrorPlayerController` (the C++ defaults are final;
  report pose problems instead).
- If something doesn't match, stop and report. If a test saves the game, use a slot other than `Slot_0`.

## What the C++ gives you (read the headers in `Source/HorrorTemplate/Phone/Public/`)

- **Journal app** — `UHorrorPhoneApp_Journal` (`HorrorPhoneJournalCallApps.h`, AppId `Journal`, Close Up):
  - the same entries as J (`UJournalComponent`); J keeps working as before;
  - list, newest first: up / down = entry, LMB / E = open, RMB = home;
  - entry: left / right (or LMB / E) = page, up / down = scroll the text, RMB = the list;
  - badge = entries not seen yet (`UJournalComponent::GetUnseenCount`); opening the app or J clears it.
- **Calls** — `UHorrorPhoneCallComponent` (`HorrorPhoneCallComponent.h`), already on the player controller as
  **`Calls`**. The call log is saved with the controller.
  - **Start Phone Call (Contact, Conversation, Ring Time 20, Can Decline)**, also **Start Phone Call For Player**
    (static), the dialogue action **Start Phone Call**, and `AHorrorEventTrigger` → Phone Call Contact / Phone Call
    Conversation / Phone Call Ring Time / Phone Call Can Decline.
  - Ringing: Ring Sound every Ring Interval (3.5 s), the HUD event **Phone Call**, and the phone buzzes in the hand.
    Raising the phone (TAB) opens the Phone app on the incoming call screen.
  - Answered: the phone goes to the ear (the phone component's new **Call Pose** and mode `Call`). After 0.7 s the
    Conversation runs in `WBP_Dialogue`: the speaker is the contact's Display Name, the voice is 2D, and the view
    doesn't turn. The call ends with the dialogue and the phone goes back to the pocket.
  - Not answered in Ring Time = missed (HUD "Missed call", red in the log, badge on the Phone icon).
  - Quest events: `Event.Phone.CallAnswered / CallMissed / CallDeclined / CallFinished` (context = ContactTag).
  - Ring Noise Loudness (0 = off): each ring is an AI noise "PhoneRing". Leave it at 0.
- **Phone app** — `UHorrorPhoneApp_Phone` (AppId `Phone`, Close Up):
  - while it rings: the incoming call screen, LMB / E = answer, RMB = decline (when allowed);
  - otherwise: the call log, newest first, up / down; showing it marks missed calls seen.
- Contacts (`UHorrorPhoneContact`): new **Call Babble Sound** and **Call Babble Pitch Range** (the contact's voice on
  calls).
- `UHorrorPhoneWidget` new events:
  - Journal: **Journal Show List (Entries, SelectedIndex)**, **Journal Selection Changed (SelectedIndex)**,
    **Journal Show Entry (Entry, Page, PageCount)**, **Journal Scroll (Direction)**;
  - Phone: **Call Show Incoming (Caller, bCanDecline)**, **Call Show Recents (Calls, SelectedIndex)**,
    **Call Selection Changed (SelectedIndex)**, **Call Screen (bInCall, Caller)**.
  - `FHorrorPhoneCallView`: Contact, Display Name, Avatar (may be null), Result (Answered / Missed / Declined),
    Time, bNew.
- **Badges Changed** is now also sent by the phone component whenever any app's badge count changes, so the home
  screen icons need nothing new.
- `UHorrorHUDWidget` new event **Phone Call (Caller, Status, bShow)**.
- `EHorrorPhoneMode` has a new value **Call**: check that **Mode Changed** in `WBP_Phone` still handles every value.

## 1. Icons

`T_App_Journal` and `T_App_Phone` should already be in `/Game/Blueprints/Item/Phone/Textures/` (phone step 1). If
they are missing, import `SourceArt/Phone/T_App_Journal.png` / `T_App_Phone.png` with the same settings as the other
icons (UI group, UserInterface2D, no mips, sRGB).

## 2. New row widgets in `/Game/UI/Phone/`

Copy the look of `WBP_PhoneContactRow` (same brushes, fonts and `SetSelected`):
- **`WBP_JournalRow`**:
  - variable `Entry` (FJournalEntry, expose on spawn);
  - shows the entry's title, and the number of pages ("3 pages") in small grey under it;
  - `SetSelected(bSelected)`.
- **`WBP_CallRow`**:
  - variable `Call` (FHorrorPhoneCallView, expose on spawn);
  - a letter circle or the Avatar, then the name and the time on the right;
  - under the name, small text: "Missed" (red when bNew, else grey-red), "Incoming" or "Declined";
  - `SetSelected(bSelected)`.

## 3. `WBP_Phone`

Add two app pages, shown from **App Opened** by AppId the same way as the other pages:
- **`JournalPage`** → **`JournalSwitcher`**:
  - `JournalListView`: `JournalListScroll` → `JournalList` (rows), and `NoEntriesText` "No entries yet";
  - `JournalEntryView`:
    - the title (bold, 26);
    - `JournalTextScroll` with the page text (22, auto wrap) and the Image under it when set;
    - `PageText` "1 / 3" at the bottom;
    - hint "< > Page   RMB Back".
  - **Journal Show List**: rebuild the rows, highlight SelectedIndex, show the list view (empty = NoEntriesText).
  - **Journal Selection Changed**: highlight and scroll it into view.
  - **Journal Show Entry**: title, `Entry.Content.Pages[Page]` (empty Pages = empty text), "Page+1 / PageCount",
    Image (load the soft ref) or collapsed; scroll to the top; show the entry view.
  - **Journal Scroll**: scroll `JournalTextScroll` by 80 px (+1 = up).
- **`PhonePage`** → **`PhoneSwitcher`**:
  - `IncomingView`:
    - a large letter circle or the Avatar;
    - the name (32);
    - "Incoming call..." (pulsing alpha in Tick is fine);
    - hints "LMB / E  Answer" in green, and "RMB  Decline" in red (collapsed when bCanDecline is false).
  - `RecentsView`: `RecentsScroll` → `RecentsList` (rows), and `NoCallsText` "No recent calls".
  - **Call Show Incoming**: fill and show the incoming view.
  - **Call Show Recents**: rebuild the rows, highlight SelectedIndex, show the recents view.
  - **Call Selection Changed**: highlight and scroll into view.
- **`InCallOverlay`**: on top of everything, Collapsed by default. It holds the name, "Call in progress" and
  `CallTimeText` "00:12". Update the timer in Tick from Get Phone Component → Get Owner → Calls → **Get Call
  Seconds** (mm:ss, integer maths: no culture decimals). **Call Screen**: bInCall → visible, else collapsed.

## 4. `WBP_HUD`

- **`CallBanner`**: like `PhoneBanner` (top centre, 70 px), with `CallerText` and `CallStatusText`.
- Event **Phone Call (Caller, Status, bShow)**:
  - bShow → set the texts, make it visible and (re)start a 5 s timer that hides it. Rings re-send it every 3.5 s,
    which keeps it up; "Missed call" disappears by itself.
  - not bShow → hide it at once and clear the timer.

## 5. `BP_MainHorrorPlayerController`

- **Phone** → **Apps**: append after the existing ones:
  - **Phone App: Journal** (Icon `T_App_Journal`);
  - **Phone App: Phone** (Icon `T_App_Phone`).
- **Calls**: leave the defaults (no sounds: the project has none; Ring Noise Loudness 0).

## 6. Test call

- **`/Game/Dialogue/DLG_Call_Test`**, built the same way as `DLG_SMS_Test`. Every line has an empty Speaker Name
  (the contact's name is used):
  - C1, Continue: "Hey sweetie, it's Mom. Are you home already?" → C2
  - C2, Choice, Text "Can you hear me?", with options:
    - "Yeah, I just got in." → C3
    - "Not yet." → C4
    - "[Stay silent]" → C5
  - C3: "Good. Lock the back door, okay? Someone's been walking around the houses." → C6
  - C4: "Hurry up then. It's getting dark." → C6
  - C5: "Hello? ...The line is so bad. I'll try again later." → end
  - C6: "Call me if anything happens. Love you." → end
- **`Lvl_StalkerTest`**: place **`Trigger_Call_Test`** (`AHorrorEventTrigger`), a box like `Trigger_SMS_Test` but
  2-3 m away from it:
  - Phone Call Contact `DA_Contact_Mom`, Phone Call Conversation `DLG_Call_Test`, Ring Time 20, Can Decline on;
  - Trigger Once off, Retrigger Cooldown 30 s.
  - Save the level.

## 7. Test in PIE (report each)

1. The home screen shows the Journal and Phone icons (real icons).
2. Journal:
   - read a `BP_Note` → the Journal icon shows a badge "1";
   - open the app → the badge goes, the list is newest first;
   - LMB opens the entry, left / right change pages, up / down scroll, RMB goes back;
   - read another note with the app closed, then press J → the badge is cleared by J too.
3. Walk into `Trigger_Call_Test` with the phone away:
   - the HUD banner "Mom / Incoming call" shows and stays up while it rings;
   - TAB → the phone comes up directly on the incoming call screen and buzzes slightly.
4. RMB → declined: the screen shows the log with "Declined". Leave and come back after the cooldown, then let it
   ring out (20 s) with the phone away → HUD "Missed call", which hides by itself, and badge "1" on the Phone icon.
   Open the Phone app → the missed call is red, then the badge goes.
5. Trigger again, TAB, LMB / E → answer:
   - the phone goes to the right ear;
   - after a moment `WBP_Dialogue` shows Mom's lines;
   - the answers work (1-3, arrows, E); the camera doesn't turn; WASD and TAB do nothing;
   - "[Stay silent]" also works;
   - at the end the phone goes back to the pocket; the log shows the call as Incoming;
   - the in call overlay timer counts while the phone is at the ear.
   - With `Horror.Phone.Debug 1` during the call, report the hand-to-target distance and a screenshot of how the arm
     looks (don't change the pose).
6. Ringing while in the Camera view (Camera app open): it switches to the incoming call screen, the camera view
   and HUD come back cleanly.
7. Ringing while talking to `BP_NPC_Test`: the phone keeps ringing; it can be answered after the talk ends.
8. Save while it rings, then load: nothing rings, and the call log is still there.

## 8. Report

- Assets created / changed (paths), widget trees, test results, and anything that didn't match these instructions.
