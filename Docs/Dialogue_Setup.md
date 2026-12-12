# Dialogues with choices: editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++.
- `Config/*.ini`: only the **Project Settings → Game → Horror Template** page (approved).
- Don't launch or close the editor. Level changes only in `Lvl_StalkerTest`.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- Plugin `DialogueSystem` (own plugin, changed):
  - Line node (graph): **Voice** (optional sound) and **Choice Time Limit** (seconds for the answers, 0 = none).
  - Option node: **On Timeout** - picked by itself when the time runs out (e.g. "[Say nothing]"). With no such
    option, the talk ends.
  - `UDialogueComponent` (on the speaker), new presentation fields:
    - **Speaker Name** (used when a line has none);
    - **Babble Sound** (short blip every few letters of an unvoiced line) and **Babble Pitch Range**;
    - **Face Speaker** (camera turns to it; off for a phone);
    - **Look At Socket** (`head`).
  - `UDialogueMainWidget::NativeShowNode` (virtual), `GetDialogueComponent()`.
- `Player/Public/HorrorConversationComponent.h` - **Conversation** component on the player controller:
  - **Start Conversation (Speaker, Widget Class)**, static **Start Conversation With (Speaker)**,
    **End Conversation**, **Is In Conversation**, Is Player In Conversation;
  - events On Conversation Started / Ended.
  - While talking:
    - inspection, journal and monologue are closed;
    - interaction is blocked (no prompt on the speaker);
    - the camera turns to the speaker's head and the cursor looks a little around;
    - Game Over ends the talk.
- `UI/Public/HorrorDialogueWidget.h` - parent of the dialogue view (**HorrorDialogueWidget**):
  - **Typing**: text typed out letter by letter, voice played from the speaker's head, babble on unvoiced lines.
  - **Continue**: a click / Space / Enter / E; voiced lines go on by themselves.
  - **Answers**: mouse, keys 1-9, arrows / W S / pad + confirm; the answer timer.
  - **Pause**: Esc opens the pause menu and the dialogue gets the focus back after it.
  - **Text blocks**: optional ones named `SpeakerText` and `LineText` are filled by C++.
  - **BP events**: Line Started, Line Text Updated, Line Finished (bWaitsForContinue), Show Options
    (Options, TimeLimit), Hide Options, Option Highlighted (VisibleIndex), Choice Timer Updated (Alpha,
    SecondsLeft).
  - **Callable**: Advance Or Skip, Select Visible Option (VisibleIndex), Highlight Visible Option
    (VisibleIndex), Is Typing, Are Options Shown.
- Project Settings → Game → Horror Template → **Dialogue Widget Class**.

## 1. Plugin assets still load

Open the plugin's `DT_Dialogue_Test` (Show Plugin Content), compile and save it. Report any errors.

## 2. `WBP_DialogueOption` (`/Game/UI/Dialogue/`, plain UserWidget)

- A Button with **Is Focusable off**, transparent style, containing a TextBlock `OptionText`.
  - Text 22 pt, off-white; locked = grey 50 %; highlighted = brighter, with "> " in front.
- Variables:
  - `VisibleIndex` (int);
  - `Dialogue` (HorrorDialogueWidget object reference);
  - `Option` (Dialogue Option View).
- Function **Setup (Dialogue, Option, VisibleIndex)**: sets the text "{VisibleIndex+1}. {Option.Text}". If
  `Option.bLocked`, set it to the locked look and disable the button.
- Function **SetHighlighted (bool)**: switches the highlighted look.
- **Clicked** → `Dialogue.Select Visible Option (VisibleIndex)`.
- **Hovered** → `Dialogue.Highlight Visible Option (VisibleIndex)`.

## 3. `WBP_Dialogue` (`/Game/UI/Dialogue/`, parent **HorrorDialogueWidget**)

Fears to Fathom look: plain, at the bottom of the screen, no portraits.

### Layout

- Root Canvas Panel, **Visibility = Visible** (a click anywhere goes on).
- Bottom panel: full width, ~28 % height, black 55 %, padding 40 / 24, with a Vertical Box:
  - TextBlock **`SpeakerText`**: 18 pt, warm yellow (#E8C872), Shadow 1 px.
  - TextBlock **`LineText`**: 24 pt, off-white, **Auto Wrap Text**, Shadow 1 px.
  - Horizontal Box at the bottom:
    - Vertical Box **`OptionsBox`** (Collapsed);
    - Spacer;
    - Text **`ContinueHint`** "▼" (16 pt, grey, Collapsed).
  - Progress Bar **`ChoiceTimer`** (height 4, off-white fill, Collapsed) above `OptionsBox`.
- Variable `OptionWidgets` (array of WBP_DialogueOption).

### Events

- **Line Started**: `ContinueHint` Collapsed.
- **Line Finished (bWaitsForContinue)**: `ContinueHint` Visible if bWaitsForContinue. Optional: a slow blink
  animation.
- **Show Options (Options, TimeLimit)**:
  1. Clear `OptionsBox` and `OptionWidgets`.
  2. For each option (index = visible index), create a `WBP_DialogueOption`, call Setup (self, option, index)
     and add it to the box and the array.
  3. Make `OptionsBox` Visible.
  4. `ChoiceTimer` Visible with percent 1 if TimeLimit > 0, else Collapsed.
- **Hide Options**: clear the box and the array, then Collapse `OptionsBox` and `ChoiceTimer`.
- **Option Highlighted (VisibleIndex)**: on each widget in `OptionWidgets`, call SetHighlighted(its index ==
  VisibleIndex).
- **Choice Timer Updated (Alpha, SecondsLeft)**: `ChoiceTimer` percent = Alpha.

Class Defaults: leave Characters Per Second (40), Babble Every Letters (2), Auto Advance (on, 0.6 s).
Compile and save.

## 4. Project Settings → Game → Horror Template → Dialogue Widget Class = `WBP_Dialogue`

## 5. Test dialogue `/Game/Dialogue/DLG_Test` (Miscellaneous → Dialogue)

Content (English):

```
Start → L1  "Oh. You're awake."
L1 → L2     "Didn't think anyone lived out here anymore."   (Choice Time Limit 8)
   Option "Who are you?"           → L3 "Just passing through. My car broke down by the road." → L5
   Option "You should leave."      → L4 "Alright, alright. No need to be rude."   (end)
   Option "[Say nothing]" On Timeout → L4b "...Quiet type, huh." → L5
L5          "Mind if I wait here till morning?"
   Option "Sure."                  → L6 "Thanks. I'll stay out of your way."   (end)
   Option "No."                    → L7 "Your call."   (end)
```

- Speaker Name on the lines: empty (the component's name is used).
- No voices, no actions, no conditions.
- If the MCP tools can't build the graph, try to fill the asset's compiled `StartingNodes` / `Nodes`
  (opening it rebuilds the graph from them). If that doesn't work either, stop at this step and report, so the
  user can click it together.

## 6. Test talker `/Game/Blueprints/Test/BP_TestTalker`

- Actor with:
  - a Capsule (half height 88, radius 34, Block Visibility) as root;
  - a Skeletal Mesh (the UE5 mannequin used by the stalker, its idle animation if there is one, offset -88);
  - a **DialogueComponent**:
    - Dialogue = `DLG_Test`;
    - Speaker Name "Stranger";
    - Babble Sound = a short soft blip / click if one exists in the project (else empty);
    - Look At Socket `head`.
- Implements **Interactable Interface**:
  - On Interact (Interacting Controller) → cast to `HorrorMainPlayerController` → Get Conversation →
    **Start Conversation** (Dialogue component, no widget class);
  - Get Interaction Text → "Talk";
  - Set Interaction Highlight → nothing (or the same outline call `BP_Door` uses, if simple).
- Place one in `Lvl_StalkerTest` in a lit spot near the player start, facing it. Make sure the stalker's
  route doesn't pass through it, or deactivate the stalker for the test (`bStartActive` off on the placed one
  only - tell the user).

Compile and save everything. Report what was created and anything that didn't work.

## Test (the user, in PIE)

1. Look at the Stranger: prompt "Talk". Press E:
   - the view turns to its face, the text types out with blips, ▼ shows when done;
   - moving the mouse looks a bit around;
   - WASD does nothing.
2. Click / Space → next line. At L2 the answers appear with a timer bar:
   - try 1-3 keys, arrows + Enter, the mouse;
   - wait 8 s → "[Say nothing]" is picked by itself.
3. Esc during the talk → pause menu; Resume → the talk goes on, keys work.
4. After the last line the dialogue closes, the player walks again, the prompt is back.
