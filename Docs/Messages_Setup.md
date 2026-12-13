# Phone step 2: Messages app (contacts, chats, text conversations) — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already built.
- Work through MCP tools. Never edit `.uasset` files directly, don't change C++.
- Don't launch or close the editor. Don't touch `Config/*.ini` (no new gameplay tags: leave Contact Tag empty).
- Level changes only in `Lvl_StalkerTest`. All in-game text in English.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers in `Source/HorrorTemplate/Phone/Public/`)

- **`UHorrorPhoneContact`** (`HorrorPhoneMessageTypes.h`, Primary Data Asset): Display Name, Avatar (soft texture,
  empty = the widget draws the first letter), Contact Tag, **Known From Start**, **History** (older messages:
  Sender Contact / Player, Text, Time).
- **`UHorrorMessagesComponent`** (`HorrorMessagesComponent.h`) — already on the player controller as **`Messages`**
  (saved with it). Properties: **Contacts** (the contacts this player can have), Quest Conversations, Player Speaker
  Name ("Me"), timing (Reply Delay 1.5 s, Contact Typing Speed 12 letters/s, Min / Max Typing Time 1.2 / 7 s, Player
  Typing Speed 24, Send Pause 0.35 s), sounds (**Notification Sound**, **Received Sound**, **Sent Sound**, all 2D,
  optional), Show HUD Notification.
  - A conversation is a normal dialogue asset (`DLG_SMS_*`). A line's Text = a message from the contact; a line with
    **Speaker Name "Me"** = the player's own message (typed and sent by itself); a line with options = the replies
    under the chat. An option written in brackets, e.g. **"[Don't answer]"**, sends nothing. Option actions and tag
    conditions work as in spoken dialogues; Choice Time Limit is ignored.
  - Start: **Start Phone Conversation (Contact, Conversation)** on the component, static **Start Phone Conversation
    For Player**, the dialogue action **Start Phone Conversation**, an `AHorrorEventTrigger` (**Phone Contact** +
    **Phone Conversation** in Reactions), or Quest Conversations.
- **`UHorrorPhoneApp_Messages`** (`HorrorPhoneMessagesApp.h`, "Phone App: Messages", AppId **`Messages`**): the
  contacts list, then the chat. List: up / down = contact, LMB / E = open, RMB = home. Chat: up / down = reply (no
  replies: scroll), LMB / E = send, RMB = back to the list.
- **`UHorrorPhoneApp`**: new **Get Badge Count** (number on the app icon; Messages = all unread).
- **`UHorrorPhoneWidget`** new events: **Badges Changed**, **Message Notification (Contact, Text)**,
  **Messages Show Contacts (Contacts, SelectedIndex)**, **Messages Contact Selected (SelectedIndex)**,
  **Messages Show Chat (Contact, Messages)**, **Messages Message Added (Message)**,
  **Messages Status Changed (bContactTyping, Replies, SelectedReply, TypedText)**, **Messages Scroll (Direction)**.
  Structs: `HorrorPhoneContactView` (Contact, Display Name, Avatar, Last Message, Last Time, bLastFromPlayer,
  Unread Count, bTyping), `HorrorPhoneMessage` (Sender, Text, Time), `HorrorPhoneReplyView` (Option Index, Text,
  bLocked).
- **`UHorrorHUDWidget`**: new event **Phone Notification (Title, Text)** (a message came while the phone is away).

## 1. Contacts: `/Game/Phone/Contacts/` (Miscellaneous → Data Asset → **HorrorPhoneContact**)

- **`DA_Contact_Mom`**: Display Name "Mom", Known From Start **on**, Contact Tag empty, History:
  1. Contact, "Did you lock the back door?", Time "21:02"
  2. Player, "Yes mom", Time "21:05"
  3. Contact, "Good. Love you. Call me tomorrow.", Time "21:06"
- **`DA_Contact_Jake`**: Display Name "Jake", Known From Start **off**, no history.
- Avatars: leave empty (letter avatars).

## 2. Test conversation `/Game/Dialogue/DLG_SMS_Test` (Miscellaneous → Dialogue)

Build it the same way `DLG_Test` was built (see CLAUDE.md, DLG_Test: paste generated node text into the asset
editor). Content (English, texting style is intended):

```
Start → S1  "hey. you still up?"
S1 → S2     "i think someone is walking around your house"
   Option "What? Who?"        → S3  "idk. tall. just standing by your back door. not moving" → S5
   Option "Very funny."       → S4  "im not joking. look outside" → S5
   Option "[Don't answer]"    → S4b "hello??" → S5
S5          "Hold on, I'll check."      (Speaker Name "Me": the player's own message)
S5 → S6     "dont go outside. call me if you see anything"   (end)
```

- Speaker Name on all other lines: empty. No voices, no actions, no conditions, no Choice Time Limit.
- Report the node ids.

## 3. Player controller `BP_MainHorrorPlayerController`

- **Messages** component: Contacts = [`DA_Contact_Mom`, `DA_Contact_Jake`]. Keep the other defaults. Sounds: if the
  project already has short UI / phone sounds, use them (Notification, Received, Sent) and report which; else leave
  empty.
- **Phone** component → **Apps**: report what is there now. Set it to exactly two entries, in this order:
  1. **Phone App: Flashlight** — Icon `T_App_Flashlight` (this also fixes the white icon square);
  2. **Phone App: Messages** — Icon `T_App_Messages` (App Id "Messages" and Display Name "Messages" come from C++).
- No pose overrides on the Phone component (they must stay at the C++ defaults).

## 4. App icon badge: `/Game/UI/Phone/WBP_PhoneAppIcon`

- Add **`Badge`**: a red circle (0.9, 0.15, 0.12) about 34 × 34 at the icon's top-right corner (overlay over the
  icon, slightly outside), with TextBlock **`BadgeText`** (16, bold, white, centred). Collapsed by default.
- Function **`RefreshBadge`**: Count = App → **Get Badge Count**; `Badge` Visible when Count > 0, else Collapsed;
  `BadgeText` = Count, or "9+" above 9.
- Call `RefreshBadge` at the end of Event Construct.

## 5. New small widgets in `/Game/UI/Phone/`

- **`WBP_PhoneContactRow`** (about 480 × 96): variable **`View`** (`HorrorPhoneContactView`, Instance Editable,
  Expose on Spawn); function **`SetSelected(bSelected)`** (same look as the app icon: selected = fill black 0.45 +
  white outline, else transparent).
  - Layout: `Border` **`Highlight`** (rounded, padding 12) → HorizontalBox:
    - Avatar 64 × 64: an Overlay with a grey (0.3) circle, TextBlock **`AvatarLetter`** (28, white, centred) and Image
      **`AvatarImage`** (Collapsed when View.Avatar is null; else Set Brush From Texture and hide the letter).
    - VerticalBox (fill, padding left 14): **`NameText`** (22, white; bold when Unread Count > 0) and
      **`PreviewText`** (16, grey 0.7, one line, clipped).
    - VerticalBox (right aligned): **`TimeText`** (14, grey 0.7) and an unread badge (red circle 26 × 26 with the
      count, 14 bold white; Collapsed when Unread Count = 0).
  - Event Construct: AvatarLetter = first letter of View.Display Name; NameText = Display Name; PreviewText =
    "typing..." (italic, light blue) when View.bTyping, else ("You: " + Last Message when bLastFromPlayer, else Last
    Message), cut to about 34 characters with "..."; TimeText = Last Time.
- **`WBP_PhoneMessageBubble`**: variable **`Message`** (`HorrorPhoneMessage`, Instance Editable, Expose on Spawn).
  - Layout: HorizontalBox (fill width) → Spacer on the left for Player / on the right for Contact, and a SizeBox
    (Max Desired Width 380) → `Border` **`Bubble`** (rounded box radius 18, padding 14 / 10) → VerticalBox:
    TextBlock **`BubbleText`** (20, auto wrap, wrap at 350) and TextBlock **`TimeText`** (12, alpha 0.6, right).
  - Event Construct: Player = Bubble colour blue (0.1, 0.42, 0.95), text white, aligned right; Contact = Bubble grey
    (0.2, 0.2, 0.22), text white, aligned left. TimeText = Message.Time (Collapsed when empty). Padding 4 above.
- **`WBP_PhoneReplyButton`**: variable **`Reply`** (`HorrorPhoneReplyView`, Expose on Spawn); function
  **`SetSelected(bSelected)`**. Layout: `Border` (rounded radius 16, outline white 2, padding 12 / 8) → TextBlock
  **`ReplyText`** (18, white, auto wrap). Selected: fill blue (0.1, 0.42, 0.95) 0.85; else fill black 0.35.
  Construct: ReplyText = Reply.Text; render opacity 0.4 when Reply.bLocked.

## 6. Screen UI: `/Game/UI/Phone/WBP_Phone`

Add next to `FlashlightPage` (same slot settings, fill, **Collapsed** by default):

- **`MessagesPage`** (dark background black 0.85) → `WidgetSwitcher` **`MessagesSwitcher`**:
  - 0 **`ContactsView`**: VerticalBox → TextBlock "Messages" (30, white, padding 20); ScrollBox **`ContactsScroll`**
    (fill) → VerticalBox **`ContactsList`**; TextBlock **`NoContactsText`** "No messages" (20, grey, centred,
    Collapsed).
  - 1 **`ChatView`**: VerticalBox →
    - header (height 80, black 0.4, padding 16): letter avatar 48 × 48 (**`ChatAvatarLetter`** / **`ChatAvatarImage`**
      as in the contact row) + VerticalBox [**`ChatName`** (24, white), **`ChatTyping`** "typing..." (14, light blue,
      Collapsed)];
    - ScrollBox **`ChatScroll`** (fill, padding 12) → VerticalBox **`ChatList`**, and below it (inside the ScrollBox)
      **`TypingBubble`**: a grey bubble on the left with "..." (Collapsed);
    - VerticalBox **`ReplyBox`** (padding 12, spacing 8, Collapsed);
    - input row (height 70, padding 12): `Border` **`InputField`** (rounded radius 24, grey 0.15, padding 16 / 10,
      fill) → TextBlock **`InputText`** (18); TextBlock "Send" (18, blue) on the right.
- **`NotificationBanner`** (top of the root Overlay, below the status bar, Collapsed): `Border` (rounded radius 18,
  black 0.85, padding 14, margin 16) → HorizontalBox: Image `T_App_Messages` 40 × 40 + VerticalBox
  [**`NotificationTitle`** (18, bold, white), **`NotificationText`** (16, grey 0.8, one line, clipped)].
- Variables: `ContactRows` (array of `WBP_PhoneContactRow`), `ReplyButtons` (array of `WBP_PhoneReplyButton`),
  `NotificationTimer` (Timer Handle).
- Helper function **`ScrollChatToEnd`**: Delay Until Next Tick (or a 0 s timer) → `ChatScroll` → Scroll To End.
  (A function can't hold a delay: make it a custom event if needed.)

Events:
- **App Opened**: keep the Flashlight branch. If App Id == `Messages`: `HomePanel` Collapsed, `MessagesPage` Visible.
- **App Closed**: also `MessagesPage` Collapsed (and `NotificationBanner` stays as it is).
- **Messages Show Contacts**: `MessagesSwitcher` index 0; clear `ContactsList` / `ContactRows`; for each contact
  create `WBP_PhoneContactRow` (View = element), add it; `NoContactsText` Visible when the list is empty; select
  `SelectedIndex` (SetSelected on all rows); HintText = "Up / Down: Move   LMB / E: Open   RMB: Back".
- **Messages Contact Selected**: SetSelected on all rows; `ContactsScroll` → Scroll Widget Into View (that row).
- **Messages Show Chat**: `MessagesSwitcher` index 1; `ChatName` = Contact.Display Name; avatar as in the contact
  row; clear `ChatList`; add a `WBP_PhoneMessageBubble` per message; ScrollChatToEnd.
- **Messages Message Added**: add a bubble; ScrollChatToEnd.
- **Messages Status Changed**: `ChatTyping` and `TypingBubble` Visible when bContactTyping (then ScrollChatToEnd);
  rebuild `ReplyBox` (clear, a `WBP_PhoneReplyButton` per reply, SetSelected(index == SelectedReply)), `ReplyBox`
  Collapsed when there are no replies; `InputText` = TypedText in white, or "Message" in grey 0.5 when TypedText is
  empty; HintText = "Up / Down: Choose   LMB / E: Send   RMB: Back" with replies, else "Up / Down: Scroll   RMB: Back".
- **Messages Scroll (Direction)**: `ChatScroll` Set Scroll Offset = clamp(current offset − Direction × 120, 0, Scroll
  Offset Of End).
- **Message Notification (Contact, Text)**: `NotificationTitle` = Contact.Display Name, `NotificationText` = Text,
  banner Visible; clear and set `NotificationTimer` (3 s) → banner Collapsed.
- **Badges Changed**: for each in `IconWidgets` → `RefreshBadge`.
- **Show Home**: after building the icons nothing more is needed (each icon refreshes its badge in Construct).

Compile and save.

## 7. HUD: `WBP_HUD`

- Add **`PhoneBanner`** (top centre, about 70 px from the top, Collapsed): `Border` (rounded radius 16, black 0.75,
  padding 14 / 10) → HorizontalBox: Image `T_App_Messages` 36 × 36 + VerticalBox [**`PhoneBannerTitle`** (18, bold,
  white), **`PhoneBannerText`** (16, grey 0.8, max ~40 characters with "...")].
- Event **Phone Notification (Title, Text)**: PhoneBannerTitle = "New message from " + Title; PhoneBannerText =
  Text; Visible (a short fade in is welcome); a timer handle variable: clear it and set 4 s → Collapsed.
- Compile and save.

## 8. Test trigger in `Lvl_StalkerTest`

- Place an **`HorrorEventTrigger`** (the C++ class) about 5 m in front of the Player Start, label
  `Trigger_SMS_Test`. Trigger On Overlap on, Trigger Once on, no other reactions.
- Reactions: **Phone Contact** = `DA_Contact_Jake`, **Phone Conversation** = `DLG_SMS_Test`.
- Save the level.

## 9. Test in PIE (report each)

1. Tab: the home screen has Flashlight (real icon now) and Messages. Messages → the list shows Mom (letter avatar,
   "Good. Love you. Call me tomorrow.", 21:06, no badge). Open: 3 bubbles (left, right, left). RMB → list, RMB → home.
2. Put the phone away, walk into the trigger. After ~1.5 s + typing: HUD banner "New message from Jake", then a
   second one; the Messages icon shows a badge 2 when the phone comes up.
3. Open Messages: Jake is on top with unread 2 and the preview. Open the chat: badge cleared, 2 bubbles, 3 replies
   under the chat. Up / down moves the reply highlight.
4. Choose "What? Who?": it types into the input field, is sent as a blue bubble, then Jake is "typing..." and S3
   comes. Then "Hold on, I'll check." types and sends by itself, then S6. Replies empty afterwards.
5. Repeat (new PIE) with "[Don't answer]": nothing is sent, then "hello??" comes.
6. Leave the chat while Jake is typing: the list shows "typing..." on Jake; when the message comes, the phone
   shows the in-phone banner and Jake's unread count.
7. While the replies wait: Tab (phone away), walk around, Tab again → Messages → Jake: the replies are still there.
8. Save while the replies wait, then load that save: history kept, the replies come back. Save while Jake is typing,
   load: the message comes again after the delay.
9. Hold the phone as a flashlight (light on, Tab) while a message comes: HUD banner (not the phone one).

## 10. Report

- Assets created / changed (paths), the DLG node ids, what was in Phone → Apps before, sounds used, the widget
  trees, test results, anything that didn't match these instructions.
