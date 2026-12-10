# Monologue and subtitles: editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools and never edit `.uasset` / `.umap` files directly.
- Don't launch or close the editor, and don't change C++ or `Config/*.ini`.
- Level changes only in `/Game/Maps/Lvl_StalkerTest`.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- `Story/Public/MonologueTypes.h`:
  - `UMonologueData`, a Data Asset holding `Lines`. Each line has Text, Voice, Speaker, Duration and PauseAfter.
    The asset also has `bOnlyOnce`.
  - `FMonologueComment`, a slot: an asset or one line typed in place, plus `bOnlyOnce`.
  - `EMonologuePlayMode`: Queue / Interrupt / IfSilent.
- `Story/Public/MonologueComponent.h`: `UMonologueComponent`, already on the player controller as
  `Monologue`. BP nodes: Say, Play Monologue, Play Comment, Stop Monologue, Is Speaking, Say And Wait,
  Play Monologue And Wait.
- `UI/Public/HorrorHUDWidget.h`: new HUD events **Subtitle (Speaker, Text, Duration)** and **Hide Subtitle**.
- Comment slots:
  - items: `InspectComment` / `PickupComment` (category Item|Comments);
  - interactive objects: `UseComment` / `DeniedComment` (category Interaction|Comments);
  - `AHorrorEventTrigger`: `Monologue` + `MonologueMode` (category Reactions);
  - `UHorrorQuestManagerComponent`: `QuestMonologues`;
  - dialogue action: Play Monologue.

## 1. HUD: subtitles (`WBP_HUD`, the controller's HUD Widget Class)

- Add `SubtitlePanel` (Collapsed by default):
  - bottom centre, about 110 px above the bottom edge, max width ~1100 px;
  - in the widget order: above everything else, but below `GameOverPanel`.
- Inside it, a horizontal or vertical box with:
  - `SubtitleSpeaker`: a small text, light grey, for the speaker's name. Collapsed when the Speaker is empty.
  - `SubtitleText`:
    - about 22 pt, off-white, centred, Auto Wrap on;
    - a soft dark shadow (offset 1,1, black 70%) so it reads on bright walls.
- **Event Subtitle (Speaker, Text, Duration)**:
  1. Set `SubtitleText` to Text.
  2. Set `SubtitleSpeaker` to Speaker, and collapse it when Speaker is empty.
  3. Make `SubtitlePanel` visible.
  4. Play a 0.15 s opacity fade-in animation (create `SubtitleFadeIn`).
- **Event Hide Subtitle**: collapse `SubtitlePanel`. A fade-out is optional; if you add one, collapse after it.
- Compile and save.

## 2. Test monologue

In `/Game/Data/Monologues/`, create `DA_Monologue_Test` (`MonologueData`) with 3 lines, no voice, Duration 0:
1. "Okay. Just the trash, then bed."
2. "Why is it so quiet tonight?"
3. Speaker "Radio", Text "...static..."

Leave `bOnlyOnce` off, so it can be tested again and again.

## 3. Test hooks in `Lvl_StalkerTest` (the user asked for this level only)

- **Monologue trigger**: place an `AHorrorEventTrigger` about 3 m in front of the PlayerStart (a box across
  the room). Set:
  - Reactions → `Monologue.Monologue` = `DA_Monologue_Test`;
  - `Monologue.bOnlyOnce` off;
  - `MonologueMode` Queue;
  - Trigger: `bTriggerOnce` off, `RetriggerCooldown` 10.
- **Flashlight** (the placed one, instance values only):
  - `InspectComment.Line.Text` = "An old flashlight. Hope the batteries still work.", bOnlyOnce on;
  - `PickupComment.Line.Text` = "Better than nothing.", bOnlyOnce on.
- **Door** between B and C (the placed `BP_Door`): `UseComment.Line.Text` = "Creaky...", bOnlyOnce on.
- **Wardrobe** (placed): `UseComment.Line.Text` = "Stay quiet. Stay still.", bOnlyOnce off.
- Save the level.

## 4. Report

- Assets and widgets created or changed, with paths.
- The values set on the placed actors.
- Anything that didn't match these instructions.
