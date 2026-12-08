# Note text in Data Assets — editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Use the editor through MCP tools and never edit `.uasset` files directly. Don't launch or close
the editor, and don't change C++.

## What changed (read the headers)

- A new asset class **`UNoteData`** (`Source/HorrorTemplate/Items/Public/NoteData.h`), a `UDataAsset`
  holding `Content` (`FNoteContent`: `Title`, `Pages`, `Image`).
- **`ANoteItem`** lost its inline `NoteContent`. It now has **`NoteData`** (a reference to a
  `UNoteData`). `NoteTag`, `StoryTagsOnRead`, `bAddToJournal`, `bReadOnInspect` and `ReadSound` stay
  on the actor.
- The HUD events are unchanged. `Note Reading Changed` still passes an `FNoteContent`, and journal
  entries still have `Content`, plus a new `NoteData` reference. The HUD widget needs no change.

## Steps

1. Find **`BP_Note`** (parent `NoteItem`) and every placed note actor in the open level. The old inline
   text on them is gone after the rebuild. If the editor still shows the old values anywhere
   (redirect / stale defaults), copy them; otherwise use the example text below.
2. Create a folder **`Notes`** next to `BP_Note`'s folder, e.g. `.../Items/Notes/`.
3. Create Data Asset **`DA_Note_Example`** of class **Note Data**:
   - Title "Note";
   - Pages: "If you're reading this, don't go to the basement." and
     "It only moves when you aren't looking.".
4. Set **`BP_Note` → Note Data** = `DA_Note_Example` (class default). Placed instances that override it
   keep their own value: report those.
5. Compile and save `BP_Note`. Save the new asset.
6. Report the asset paths and any placed notes without Note Data.

## Naming for future notes

Use `DA_Note_<Name>` for each note asset, e.g. `DA_Note_LetterMom`, in the same `Notes` folder. One asset
can be used by several note actors, and the journal lists it once.
