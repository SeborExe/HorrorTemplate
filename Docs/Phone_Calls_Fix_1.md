# Phone Calls Fix 1: one queue for phone banners

Fixes from the step 4 test: the "New message from X", "Incoming call" and "Missed call" banners were drawn on top of
each other, and walking into a repeatable trigger again restarted a text conversation that was still running.

## What changed in C++ (already in the code, build first)

- **`UHorrorHUDWidget`** now owns one queue for phone banners. Only one banner is on screen at a time, and the next one
  shows after a short gap.
  - A message banner stays **Phone Banner Time** (4 s). A newer message from the same contact only replaces the text
    of the shown or waiting banner, so it does not queue another one.
  - **"Incoming call"** goes first and stays while it rings. A banner it pushes away waits for its turn again.
  - **"Missed call"** is queued like a message (**Missed Call Banner Time**, 4 s).
  - Class Defaults → **HUD | Phone**: Phone Banner Time 4, Missed Call Banner Time 4, Phone Banner Gap 0.35,
    Max Queued Phone Banners 4. The defaults are fine.
  - New Blueprint event **Hide Phone Notification**. The C++ queue now decides how long both banners stay, so the
    widget must not run its own hide timers.
- **`UHorrorMessagesComponent`** and **`UHorrorPhoneCallComponent`** send their banners through the queue.
- **`AHorrorEventTrigger`**: new option **Phone Conversation Restarts** (Reactions, off by default). Off: a conversation
  still running with the Phone Contact is left alone when the trigger fires again.

## 1. `WBP_HUD`

- Event **Phone Notification (Title, Text)**: keep setting `PhoneBannerTitle` / `PhoneBannerText` and making
  `PhoneBanner` Visible. **Remove the 4 s timer**: the clear / set timer nodes that use `PhoneBannerTimer`. Delete
  the `PhoneBannerTimer` variable if nothing else uses it.
- Add event **Hide Phone Notification** (right click → Add Event → Hide Phone Notification) → call the existing
  custom event `HidePhoneBanner` (`PhoneBanner` → Collapsed).
- Event **Phone Call (Caller, Status, bShow)**: bShow → set `CallerText` / `CallStatusText`, `CallBanner` Visible,
  **no timer** (remove the nodes that use `CallBannerTimer`, delete the variable). Not bShow → `HideCallBanner`.
- `PhoneBanner` and `CallBanner` may stay in the same spot: the queue never shows both.
- Compile and save.

## 2. Level

- Nothing to change. Note: `Trigger_Call_Test` is repeatable on purpose (Trigger Once off, cooldown 30 s) for the
  tests below. A trigger in a real level should keep **Trigger Once** on.

## 3. Test (PIE, `Lvl_StalkerTest`)

1. Phone away. Walk into `Trigger_SMS_Test`, and when "New message from Jake" is up walk into `Trigger_Call_Test`:
   - the message banner goes away at once and "Mom / Incoming call" takes its place;
   - let it ring out: "Missed call" shows for about 4 s, then the message banner comes back for 4 s;
   - at no moment are two banners drawn on top of each other.
2. While Jake writes several messages in a row with the phone away: one banner, its text changes to the newest
   message, the time starts again.
3. Temporarily set `Trigger_SMS_Test` to Trigger Once off, Retrigger Cooldown 5 s. Walk in, wait for the first
   message, leave and walk in again after 5 s: the chat goes on and does **not** start over (no repeated first
   message). Set Trigger Once back on afterwards (or don't save the level).
4. Phone out with the UI open while a call comes: no HUD banner, the phone shows the call (as before).
5. Pause (Esc) while a banner is up: it stays until the game goes on.
