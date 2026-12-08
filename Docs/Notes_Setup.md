# Notes + journal — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ for notes is
already built. Do everything in the editor through MCP tools and never edit `.uasset` files directly.
Don't launch or close the editor. Don't change C++. If something below doesn't match the project
(a class or event is missing, names differ), stop and report.

## What the C++ gives you (read the headers, don't guess)

- `ANoteItem` (`Source/HorrorTemplate/Items/Public/NoteItem.h`) is a view-only item with `NoteContent`
  (`FNoteContent`: `Title`, `Pages` (array of text, one per page), `Image` (soft texture, optional)),
  `NoteTag`, `StoryTagsOnRead`, `bAddToJournal`, `bReadOnInspect` and `ReadSound`.
- Flow for the player:
  1. E on a note inspects it.
  2. E again reads it. The HUD gets **Note Reading Changed**.
  3. While reading, LMB turns to the previous page and RMB to the next one.
  4. E or Esc stops reading and goes back to inspecting. Esc again puts the note back.
- `UJournalComponent` (`Items/Public/JournalComponent.h`) sits on the player controller (`Journal`).
  The J key (`JournalAction` on the pawn) or Esc toggles it. While it is open the mouse cursor is shown
  and look, move and interaction are blocked. The HUD gets **Journal Toggled** (with all entries) and
  **Journal Entry Added**.
- `UHorrorHUDWidget` (`UI/Public/HorrorHUDWidget.h`) has new events:
  - `Note Reading Changed(bReading, Content, Page, PageCount)`
  - `Journal Toggled(bOpen, Entries)`
  - `Journal Entry Added(Entry)`
  - Getter: `Get Journal`.

## 1. Input

- Create Input Action **`IA_Journal`** (Value Type: Digital/bool, **no triggers**) next to the other
  `IA_*` actions.
- Add it to the mapping context the player controller Blueprint lists in **Default Mapping Contexts**.
  Map it to **J** with no triggers or modifiers.
- Open the player pawn Blueprint (child of `HorrorPlayerPawn`) and set **Journal Action** = `IA_Journal`.
- Check that `IA_UseLeft` / `IA_UseRight` (or whatever **Use Left Action** / **Use Right Action** point to)
  have no triggers that would block a single click. Report what they have and don't change them.

## 2. Note Blueprint

- If `SM_Note_Paper` has been imported (the user imports `SourceArt/Notes/SM_Note_Paper.glb`), create
  **`BP_Note`** with parent **`NoteItem`** in the folder where the other item Blueprints live (find `BP_Key`).
  Set Mesh = `SM_Note_Paper`.
- Give it example content:
  - Title "Note";
  - Pages: 2 short lines, e.g. "If you're reading this, don't go to the basement." and
    "It only moves when you aren't looking.";
  - Item Data → Display Name "Note".
- If the mesh isn't imported yet, still create `BP_Note` and tell the user to set the mesh.

## 3. HUD widget

Find the HUD widget Blueprint: the **HUD Widget Class** on the player controller Blueprint, a child of
`HorrorHUDWidget`. Add the following. Keep the existing layout working and the style plain:
dark overlay, paper-coloured panel (≈ #D9D0B8), dark ink text (≈ #2A2520). If the project already
has a font, use it.

### 3a. Reading panel (`ReadingPanel`, Collapsed by default)

- A full-screen overlay: a black Image or Border at 70 % opacity. On top of it, centred, a paper Border
  about 700 × 880, padding 48.
- Inside the paper Border, a vertical box:
  - `ReadTitle` TextBlock, size 26;
  - `ReadImage` Image, Collapsed, max height 400, Scale To Fit;
  - `ReadBody` TextBlock, size 20, **Auto Wrap**, fill;
  - a bottom row with `ReadPageLabel` ("1 / 3") and a hint text `ReadHint`.
- Implement **Event Note Reading Changed**:
  - `bReading` false → ReadingPanel Collapsed, then stop.
  - Otherwise make it Visible and set `ReadTitle` = Content.Title.
  - `ReadBody`: if Page is a valid index of Content.Pages, use Pages[Page]; otherwise empty text.
    (A note with no pages still reports PageCount 1.)
  - Image: if Content.Image is valid, **Load Asset Blocking** (or Load Synchronous) → Set Brush from
    Texture → Visible. Otherwise Collapsed.
  - PageCount > 1 → `ReadPageLabel` = "{Page+1} / {PageCount}" and hint "LMB / RMB  page    E / Esc  close".
    Otherwise hide the label and use hint "E / Esc  close".

### 3b. Inspection prompt for notes

- Find where **Event Inspection Changed** shows the inspection hints ("E: Take" / "Esc: Put back").
- When `Item` casts to **NoteItem**, show **"E  Read"** in place of the take hint. Keep "Esc  Put back".
- Notes can't be picked up, so `bCanPickUp` is false for them. Don't remove the existing branch for
  other items.

### 3c. Journal

- Create **`WBP_JournalEntryButton`**:
  - a Button (Is Focusable **off**) containing a TextBlock `EntryTitle`;
  - an integer variable `EntryIndex` (Expose on Spawn, Instance Editable);
  - an Event Dispatcher **`OnEntryClicked(int32 Index)`**, called from the button's On Clicked.
- In the HUD widget, add `JournalPanel` (Collapsed by default):
  - a full-screen dark overlay (80 %);
  - a centred panel about 1100 × 760, title "Journal" and a close Button "X" (Is Focusable off);
  - on the left a ScrollBox `JournalList` about 320 wide;
  - on the right a paper Border with `JournalTitle`, `JournalBody` (Auto Wrap) and a page row:
    Buttons "<" and ">" (Is Focusable off) plus `JournalPageLabel`;
  - a text "No notes yet" (`JournalEmpty`) shown when there are no entries.
- Variables in the HUD widget: `JournalEntries` (array of `Journal Entry`), `SelectedEntry` (int),
  `JournalPage` (int).
- Function **ShowJournalEntry(Index)**:
  - store `SelectedEntry` = Index and set `JournalPage` = 0;
  - set `JournalTitle` from Entries[Index].Content.Title;
  - set `JournalBody` from Pages[JournalPage] (empty if there is no such page);
  - set `JournalPageLabel` to "x / y", hidden when there is only one page;
  - enable / disable "<" and ">" at the first and last page.
  - The page buttons change `JournalPage` and refresh the body and label the same way.
- Implement **Event Journal Toggled**:
  - `bOpen` false → JournalPanel Collapsed, then stop.
  - Otherwise make it Visible, store Entries in `JournalEntries` and Clear Children of `JournalList`.
  - For each entry, Create Widget `WBP_JournalEntryButton` with EntryIndex = loop index and
    EntryTitle = Content.Title. Bind `OnEntryClicked` → ShowJournalEntry, then Add Child to JournalList.
  - No entries → show `JournalEmpty` and clear the reading side. Otherwise ShowJournalEntry(last index),
    so the newest note opens.
- The close button: **Get Journal** → **Close Journal**.
- Don't touch input modes or the cursor in Blueprint; the C++ handles them.

### 3d. "Journal updated" toast

- Add a TextBlock `JournalToast`, "Journal updated", bottom-right, Collapsed by default.
- In **Event Journal Entry Added**: make it Visible and play a short fade-in widget animation. Hide it
  after 2.5 s (Delay → fade-out animation → Collapsed). A second toast during the delay just restarts it.

## 4. Check and report

- Compile and save every Blueprint you touched and fix any compile errors.
- Report:
  - the assets created and changed, with their paths;
  - where `IA_Journal` was mapped;
  - anything you couldn't do or that didn't match these instructions.
