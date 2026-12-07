# HorrorTemplate — Unreal Engine 5.8 project

## Layout

Repository root is one level above the Unreal project.

```
<repo root>/                      <- git root, run claude from here
├── .gitignore
├── README.md
├── CLAUDE.md                     <- this file
├── Docs/                         <- design docs / specs (ROADMAP.md, VHS_PostProcess.md)
└── HorrorTemplate/               <- Unreal project
    ├── HorrorTemplate.uproject
    ├── Config/
    ├── Content/                  <- binary assets, do not edit
    ├── Plugins/                  <- own project plugins: QuestSystem, DialogueSystem, SaveKit
    └── Source/
        ├── HorrorTemplate/       <- primary game module
        │   ├── *.h/.cpp          <- shared FP framework (template)
        │   ├── Interaction/      <- OWN: world interactables (Public/ + Private/)
        │   ├── Items/            <- OWN: item hierarchy + inventory (Public/ + Private/)
        │   ├── Player/           <- OWN: horror player pawn, controller, interaction
        │   ├── Story/            <- OWN: glue to the Quest / Dialogue plugins, native event tags
        │   ├── UI/               <- OWN: HUD widget base class
        │   ├── Variant_Horror/   <- template sample (reference only)
        │   └── Variant_Shooter/  <- template sample (reference only)
        ├── HorrorTemplate.Target.cs
        └── HorrorTemplateEditor.Target.cs
```

`Interaction/`, `Items/`, `Player/`, `Story/` and `UI/` are the actual game being built. `Variant_Horror/`
and `Variant_Shooter/` are untouched Epic template code kept for reference. New game
code goes into the OWN folders (or new sibling folders with the same `Public/` +
`Private/` split, added to `PublicIncludePaths` in `HorrorTemplate.Build.cs`).

Absolute paths on this machine:

- Repo root: `C:\Users\harad\Documents\GitHub\HorrorTemplate`
- Project file: `C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject`
- Engine: `C:\Program Files\Epic Games\UE_5.8\Engine`

Environment: Unreal Engine 5.8, Windows Win64, JetBrains Rider 2026.

Plugins in use (from `HorrorTemplate/HorrorTemplate.uproject`):

- **StateTree** — runtime StateTree framework.
- **GameplayStateTree** — `UStateTreeAIComponent` and gameplay StateTree integration;
  drives the Shooter NPC AI.
- **ModelingToolsEditorMode** — editor-only mesh modelling tools, allow-listed to the
  `Editor` target. No runtime impact.
- **ModelContextProtocol**, **AllToolsets** — the editor-side MCP server and its toolsets
  that the unreal-mcp connection from Claude Code in Rider talks to.

Project plugins in `HorrorTemplate/Plugins/` (not listed in the `.uproject`; project
plugins load by default) — see "Project plugins" below: **QuestSystem**,
**DialogueSystem** (pulls in **CommonUI**), **SaveKit**.

The primary module additionally links Enhanced Input, `AIModule` (AI perception, EQS,
navigation) and `UMG`/`Slate` — see `Source/HorrorTemplate/HorrorTemplate.Build.cs`
(`EnhancedInput`, `AIModule`, `StateTreeModule`, `GameplayStateTreeModule`,
`GameplayTags`, `UMG`, `Slate`). `GameplayTags` is used for `AItemBase::ItemTag`. Every
source folder is listed in `PublicIncludePaths`, so includes are by bare file name
(`#include "ItemBase.h"`). The `.uproject` also names `Engine`, `AIModule` and `UMG` as additional
module dependencies. These are engine features rather than separately toggled plugins.
The game module also depends publicly on the project plugins `QuestSystem`,
`DialogueSystem` and `SaveKit`. Their headers are included by bare name too
(`#include "QuestFunctionLibrary.h"`), except DialogueSystem's, which sit in a
`Dialogue/` subfolder (`#include "Dialogue/DialogueAction.h"`).

## Hard rules

1. **Never guess engine API.** Before using any UE type, function or macro, grep
   `C:\Program Files\Epic Games\UE_5.8\Engine\Source` and confirm the exact signature.
   My training data predates UE 5.8 — anything I "remember" about 5.8 APIs may be wrong.
2. **Never edit `.uasset` / `.umap` files directly** (no text tools, no scripts writing
   their bytes) — they are binary. **Changing assets through the running editor is
   allowed and preferred:** use the unreal-mcp tools to spawn / move / duplicate actors,
   prototype levels, create or edit Blueprints, materials, widgets, set properties and
   run Live Coding; the editor saves the assets. For editor work:
   - small, clearly requested changes: just do them;
   - larger changes (many actors, a level layout, restructuring a Blueprint): give the
     plan in a few lines and wait for my OK, and remind me to commit first — binary
     assets can't be diffed or merged;
   - when done, save the changed assets and list them (asset paths);
   - if the MCP connection to the editor is not available, say so, then fall back to
     describing the clicks or writing an editor Python script.
3. **Never launch or close the Unreal Editor without asking.**
4. **Ask before touching `Config/*.ini`.** Renderer and scalability settings there
   affect every performance measurement.
5. Ignore entirely: `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`,
   `.idea/`. Don't read or grep the files in `Content/` — inspect and change assets
   through the editor (MCP) instead.

## Build and test

Build the editor target (run from anywhere):

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" HorrorTemplateEditor Win64 Development -Project="C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject" -WaitMutex
```

Regenerate project files after adding or removing source files:

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" -projectfiles -project="C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject" -game -rocket -progress
```

Run automation tests headless:

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject" -ExecCmds="Automation RunTests HorrorTemplate" -unattended -nopause -nosplash -testexit="Automation Test Queue Empty" -log
```

Always build after C++ changes. Do not report a task as done if the build fails.
The editor must be closed for a build to succeed — if the build fails on locked DLLs,
tell me to close the editor rather than killing the process yourself.

## Code conventions

- UE prefixes: `U` UObject, `A` AActor, `F` struct, `E` enum, `I` interface, `T` template.
- `TObjectPtr<>` for UPROPERTY object references; raw pointers only for locals.
- Forward-declare in headers, include in `.cpp`. Keep headers lean.
- `check()` for programmer errors that must abort, `ensure()` for recoverable ones.
- `UE_LOG` with a project log category — no `AddOnScreenDebugMessage` in committed code.
- Designer-facing values: `UPROPERTY(EditAnywhere, BlueprintReadWrite)` with a `Category`.
- Replicated state needs `GetLifetimeReplicatedProps`.

## C++ / Blueprint split

The project started as the Unreal "First Person" sample with two variants (Horror,
Shooter); the game's own systems (items, inventory, interaction, player) are built on
top of the shared framework in `Interaction/`, `Items/`, `Player/` and `UI/`.
**Every gameplay system currently lives in C++**, each as an `abstract` class; Blueprints
only subclass them to supply assets — meshes, `UInputAction` / `UInputMappingContext`,
montages, anim instances — plus data tables, StateTree assets, AI perception config,
widget layouts (via `BlueprintImplementableEvent`) and level content. No gameplay logic
has been moved into Blueprint graphs yet.

Default direction: logic that runs every frame or across many actors belongs in C++.
Blueprints are for composition, designer tuning and one-off scripted behaviour.

### Systems implemented in C++

**Shared first-person framework (`Source/HorrorTemplate/`)**

- `AHorrorTemplateCharacter` — base FP pawn: capsule, owner-only first-person skeletal
  mesh, camera on the `head` socket, Enhanced Input bindings for move / look / jump /
  mouse-look. Input is routed through virtual `DoMove` / `DoAim` / `DoJumpStart` /
  `DoJumpEnd` so either controls or touch UI can drive the pawn.
- `AHorrorTemplatePlayerController` — sets the custom camera manager, adds Input Mapping
  Contexts through the Enhanced Input subsystem, spawns UMG touch controls on mobile or
  when forced.
- `AHorrorTemplateCameraManager` — `APlayerCameraManager` that clamps view pitch.
- `AHorrorTemplateGameMode` — minimal `AGameModeBase`.
- `HorrorTemplate.h/.cpp` — module bootstrap and the `LogHorrorTemplate` log category.

**Game core — player (`Player/`)** — this is the game's real player setup

- `AHorrorPlayerPawn` (`: AHorrorTemplateCharacter`) — the game's FP pawn. Tick off.
  Hold-to-sprint (`WalkSpeed` 150 / `SprintSpeed` 400 cm/s, no stamina — unlike the
  template's `AHorrorCharacter`). Owns `UInteractionComponent`. Input actions:
  `SprintAction`, `InteractAction` (E), `CancelAction` (Esc), `UseLeftAction` (LMB),
  `UseRightAction` (RMB). While inspecting, `DoAim` rotates the inspected item instead
  of the camera and `DoMove` / `DoJumpStart` / hand use are suppressed. Hand use goes
  through the controller's inventory (`UseHandItem`). `DoStartSprint` / `DoStopSprint` /
  `DoUseLeftHand` / `DoUseRightHand` are `BlueprintCallable` for touch UI.
  `NotifyControllerChanged` binds to the new controller's inventory `OnEquippedChanged`
  (unbinds the old one, also in `EndPlay`) and forwards every hand change to a
  `UHorrorPlayerAnimInstance` on both meshes (first person + `GetMesh()`).
- `UHorrorPlayerAnimInstance` (abstract `UAnimInstance`) — hand hold poses chosen by the
  equipped item's `ItemTag` (exact match): `RightHandHoldPoses` / `LeftHandHoldPoses`
  maps (tag → `UAnimSequenceBase`), exposed as `RightHandHoldPose` + `bHasRightHandPose`
  (and Left). Pose selection is event driven via `SetHandItem` / `ClearHandItems`.
  The body doesn't pitch with the view, so while a hold pose is active
  `NativeUpdateAnimation` computes `HoldPoseAimRotation` (component space, from the
  level view direction to `GetBaseAimRotation()`); it returns early otherwise.
  A two-handed item uses the right-hand map. BP subclass `ABP_HorrorPlayer` (copy of
  `ABP_Unarmed`, used by both pawn meshes): `Main States` → `Layered blend per bone`
  (branch `upperarm_r`, mesh-space rotation, weight = `bHasRightHandPose`, pose from a
  Sequence Evaluator bound to `RightHandHoldPose`) → `Transform (Modify) Bone`
  (`upperarm_r`, rotation Add to Existing in component space = `HoldPoseAimRotation`)
  → `DefaultSlot` → foot IK. The pose
  snaps in/out (no blend time), like the item itself. Map entry:
  `Item.Flashlight → MM_Flashlight_Hold` (a copy of `MF_Pistol_Idle_ADS`, placeholder).
  Left-hand poses are not wired in the anim graph yet.
- `AHorrorMainPlayerController` — registers `DefaultMappingContexts` at
  `InputMappingPriority`; **owns `UInventoryComponent`** and **`UQuestManagerComponent`**
  (`QuestManager`, the quest log + story tags; `GetQuestManager()`), so both survive pawn
  death / respawn. `UQuestFunctionLibrary::GetQuestManager` finds it through its fallback
  even with Manager Location = GameState. Implements `IDialogueStateProvider`:
  `GetDialogueTags` returns the quest log's granted tags plus the `ItemTag` of every held
  item. `OnPossess`: creates the HUD (`HUDWidgetClass`, local players only) and binds it
  to the inventory, the quest log and the pawn's interaction component, *then* calls
  `Inventory->HandlePawnChanged()`. `OnUnPossess`: hands items off and unbinds the HUD.
- `UInteractionComponent` (on the pawn) — focus line trace from the FP camera on a
  **timer** (`FocusCheckInterval` 0.05 s, `TraceDistance` 250 cm, `ECC_Visibility`).
  An `AItemBase` with `CanBeInspected()` under the crosshair is highlighted; otherwise
  an actor implementing `IInteractableInterface` (C++ or BP, tested with
  `Implements<>`) becomes `FocusedInteractable` and is highlighted through
  `Execute_SetInteractionHighlight`. `Interact()` flow: focused item → `BeginInspect`
  (attach to camera at `InspectDistance`; collision, physics and transform saved and
  turned off); interact again → `ConfirmPickup` if `CanBePickedUp()` (hands **the actor
  itself** to `Inventory->AddItemActor`, then `AutoEquipItemActor`; puts it back if
  there's no inventory) and reports the quest event `Event.Item.PickedUp` (context =
  the item's `ItemTag`, instigator = the pawn); `CancelInspect()` restores it. Focused interactable →
  `Execute_OnInteract(PlayerController)`. Delegates: `OnFocusedItemChanged`,
  `OnFocusedInteractableChanged` (also re-fired after each use so prompts refresh),
  `OnInspectStateChanged`; also forwards to the inventory's inspection delegates.

**Game core — items (`Items/`)**

- `ItemTypes.h` — `EItemEquipHand` (Any / Left / Right) and `FItemData` (DisplayName,
  soft `Icon`, `bRequiresBothHands`, `EquipHand`).
- `AItemBase` (abstract, tick off) — `TObjectPtr` static mesh root, `FItemData`,
  `FGameplayTag ItemTag` (matched exactly by locks), outline highlight via Custom Depth
  (`HighlightStencilValue`, read by an outline post-process material),
  `BP_OnHighlightChanged`. Constructor takes `FObjectInitializer` and the whole item
  chain forwards it (`AItemBase` → `AItemEquippable` → `ALightItem` → `AFlashlightItem`),
  so subobject class overrides are explicit. Virtual `OnStashed()` (+ `BP_OnStashed`) is
  called whenever the inventory puts the item away out of sight. Capability virtuals
  `CanBeInspected` / `CanBePickedUp` / `CanBeEquipped` define the item kind:
  - `AItemEquippable` — inspect + pick up + equip. `SocketName` (None → inventory's hand
    socket), `HandScale`, virtual `UseItem()`, `OnEquipped(Hand)` / `OnUnequipped()`
    (+ BP events; Hand = Any for a two-handed item), helper `TraceForInteractable()`
    returning the `AActor*` under the crosshair that implements the interface.
  - `AItemUsable` — inspect + pick up (e.g. key). No code of its own: a key is an
    `AItemUsable` Blueprint with an `ItemTag` that a lock's `RequiredItemTag` matches.
  - `AItemInspectable` — inspect only (view-only prop).
- `ALightItem` (`: AItemEquippable`) — carryable light; `UPointLightComponent` (named
  `LightComponentName`) so subclasses can swap the class. `UseItem` toggles on/off;
  `OnStashed` switches it off. Percentage battery drained on a **timer**
  (`BatteryLifeSeconds`, `BatteryDrainTickInterval`) unless `bIsInfinite`; auto-off at
  0; `LowBatteryResponse()` called each drain tick at/below `LowBatteryThreshold`.
- `AFlashlightItem` (`: ALightItem`) — swaps in `USpotLightComponent` via
  `SetDefaultSubobjectClass`; random flicker (`LowBatteryFlickerChance`,
  `FlickerOffDuration`) while battery is low.
- `UInventoryComponent` (on the controller, tick off) — holds **the item actors
  themselves** (`TArray<TObjectPtr<AItemBase>> Items`), so per-item state such as
  battery charge persists through pickup, unequip and respawn. Stashed items are
  hidden, collision + physics off, detached. Equipped items (`EquippedRightItem` /
  `EquippedLeftItem`) are shown and attached to the pawn's FP mesh at `hand_r` /
  `hand_l` (or the item's own socket). A two-handed item is one actor in both slots
  (`bTwoHandedEquipped`); `UseHandItem` only activates it from Left (LMB). Picking up an
  actor from a streamed level / World Partition cell re-spawns it in the persistent
  level (`SpawnParams.Template` copies its UPROPERTY values) so unloading can't destroy
  it. The component destroys all its items in `EndPlay`. API (class-based calls act on
  the first matching item, stashed copies first): `AddItem(Class)` → spawns default
  item, `AddItemActor(Actor)` → returns the held actor (may be a copy — use the return
  value), `RemoveItem` / `RemoveItemActor`, `HasItem`, `HasItemWithTag` /
  `FindItemWithTag` (exact tag match), `EquipToHand` / `EquipItemActor` (moves an
  equipped item between hands), `AutoEquip` / `AutoEquipItemActor` (never displaces),
  `UseHandItem`, `UnequipHand`, `UnequipAll`, `HandlePawnChanged`, `GetItems`,
  `GetOwnedItems` (classes), `GetEquippedItem`, `IsItemEquipped`. Delegates:
  `OnInventoryChanged`, `OnEquippedChanged(Hand, Item)`, `OnInspectionStarted`,
  `OnInspectionEnded`.

**Game core — interaction (`Interaction/`)**

- `IInteractableInterface` (`Blueprintable`) — interface for doors, levers, switches…
  All functions are `BlueprintNativeEvent`s: `OnInteract(APlayerController*)`,
  `SetInteractionHighlight(bool)`, `GetInteractionText() const`. C++ classes override
  the `*_Implementation` functions; Blueprints add the interface in Class Settings.
  **Always** call `IInteractableInterface::Execute_*` and test with
  `Actor->Implements<UInteractableInterface>()` — a `Cast` to the I-class misses BP
  implementations.
- `AInteractiveObject` (abstract, tick off) — base actor implementing the interface:
  - lock: `RequiredItemTag` (empty = unlocked), `bConsumeRequiredItem`,
    `bStayUnlocked`, `bUnlocked`, `IsLocked()`, `Unlock()`. `OnInteract` finds the
    inventory with `FindComponentByClass` on the controller, checks
    `FindItemWithTag`, and fires `Interaction Denied` / `Unlocked` BP events;
  - behaviour: C++ subclasses override `PerformInteract` (call Super); BP subclasses
    implement the **`Interacted`** event. Never override the interface's `On Interact`
    event in a BP subclass — that bypasses the lock;
  - outline: caches its primitive components on BeginPlay, toggles Custom Depth with
    `HighlightStencilValue`, `Highlight Changed` BP event;
  - prompt: `InteractionText` / `LockedText`;
  - quests: `InteractableTag` (e.g. `Object.Door.Basement`) is the context tag of the
    events it reports through `ReportQuestEvent` — `Event.Interact.Denied` (locked, no
    item), `Event.Interact.Unlocked` (also from `Unlock()`; context adds
    `RequiredItemTag`) and `Event.Interact.Used` (after `PerformInteract`).
  No concrete C++ subclasses yet (`BP_Door` is a Blueprint one).

**Game core — story (`Story/`)** — glue between the game and the Quest / Dialogue plugins

- `HorrorGameplayTags.h` — native tags in namespace `HorrorTags` (defined in C++, no ini
  entry needed): `Event_Item_PickedUp`, `Event_Interact_Used`, `Event_Interact_Unlocked`,
  `Event_Interact_Denied`. Add new event tags the game reports here.
- `StoryDialogueActions.h` — `UDialogueAction` subclasses for dialogue options:
  **Grant Story Tags** (`TagsToGrant` / `TagsToRemove` on the quest log),
  **Report Quest Event** (`EventTag`, `ContextTags`, `Amount`), **Start Quest**
  (`QuestTag`, `bIgnoreRequirements`). They find the quest log from the conversation's
  player controller. The plugins don't know each other; this is the only bridge.

**UI (`UI/`)**

- `UHorrorHUDWidget` (abstract `UUserWidget`) — spawned by `AHorrorMainPlayerController`.
  `SetupInventory` / `SetupInteraction` bind (and unbind) the delegates; everything is
  forwarded to BP events so the layout lives in a `WBP_` subclass:
  `Interaction Prompt Changed (bVisible, Text, bIsItem)`,
  `Inspection Changed (bInspecting, Item, bCanPickUp)`, `Inventory Changed (Items)`,
  `Equipped Changed (Hand, Item)`. `SetupQuests` binds the quest log's
  `OnQuestDataChanged` → `Quests Changed (ActiveQuests: TArray<FQuestView>)`.
  The current state is pushed on setup.

**Post process (assets only, no C++)** — in `/Game/Blueprints/Materials/`:
`M_PP_Outline` / `MI_PP_Outline` (item outline, `BL_SceneColorAfterDOF`) and
`M_PP_VHS` / `MI_PP_VHS` (VHS look, `BL_SceneColorAfterTonemapping`, so it runs after
the outline; spec in `Docs/VHS_PostProcess.md`). Both are blendables on the single
unbound Post Process Volume in `Lvl_FirstPerson`, which also carries the VHS built-in
settings (grain, fringe, vignette, bloom, grading, motion blur 0).

**Known gaps / review candidates in the game core**

- After the Dec 2026 rework (inventory holds actors, interface became
  BlueprintNativeEvent, HUD widget) the module builds and interaction + outline work in
  the editor. Still worth testing: flashlight battery across pickup / unequip / respawn,
  key consumption on `BP_Door`.
- Blueprint-facing changes from that rework: inventory properties `OwnedItems`,
  `EquippedRightClass`, `EquippedLeftClass` were replaced by `Items`,
  `EquippedRightItem`, `EquippedLeftItem`; `AddItem` now returns the item instead of a
  bool. Any BP node using the old ones must be refreshed / replaced.
- Game setup in the editor: `GM_Horror` (pawn `BP_HorrorPlayerPawn`, controller
  `BP_MainHorrorPlayerController` with `HUDWidgetClass = WBP_HUD`) must be the GameMode
  Override of every level that uses this game core — the `Variant_Horror` game mode /
  controller are template classes without inventory or interaction.
- Outline needs Custom Depth-Stencil Pass = Enabled with Stencil; it also shows through
  occluders (no depth test yet).
- Key tags live in the `DT_GameplayTag_Keys` table (`Item.Key.*`); `BP_Key`
  (`AItemUsable`) + `BP_Door` (`AInteractiveObject`) are the first lock/key pair.
- No way to drop an item back into the world yet.
- Plugin wiring (Dec 7 2026: Build.cs deps, quest log on the controller, quest events,
  dialogue state provider, dialogue actions, HUD quest hook) was written from the
  Claude app and **not built yet** — build, then test in the editor. If
  `BP_MainHorrorPlayerController` got a QuestManagerComponent added by hand, remove it
  (there must be one, the C++ one). Nothing is saved through SaveKit yet (inventory,
  item state, door lock state, quest log).
- Hand hold poses: `MM_Flashlight_Hold` is a placeholder from the pistol ADS pose; no
  equip / unequip animation or blend time; left-hand pose branch not in `ABP_HorrorPlayer`.

### Project plugins (`HorrorTemplate/Plugins/`)

Own, game-independent C++ plugins. Each has a `README.md` (Polish) with setup, full API
and examples — read it before using or changing a plugin. They do not depend on game
code; the game depends on them (all three are linked in `Build.cs`).

- **QuestSystem 1.1** (`QuestSystem` runtime + `QuestSystemEditor`) — Gameplay Tag quest
  system with a node graph editor (Add → Gameplay → Quest). A quest
  (`UQuestDefinition`, listed in a `UQuestDatabase` set in Project Settings → Plugins →
  Quest System) is a graph of steps; each step has objectives (Single Event, Counter,
  Have Amount, Has Granted Tags, Custom BP via `UQuestObjectiveLogic`; C++ types derive
  from `FQuestObjective`) and exits: Success plus any number of branches (e.g. Fail,
  loop back). The game only **reports events** — `UQuestFunctionLibrary::ReportEvent` /
  BP `Report Quest Event` (`FQuestEvent`: tag, amount, context tags, instigator).
  `UQuestManagerComponent` (one per game; location set in settings: PlayerController /
  GameState / PlayerState) holds state, replicates it, grants **world-state tags**
  (`GrantTag` / `RemoveTag` / `HasGrantedTag` — use these as the story flags), exposes
  `FQuestView` + `OnQuestDataChanged` for UI and saves via `ExportSaveData` /
  `ImportSaveData` or `SerializeQuestState(FArchive&)`. Helpers: `AQuestTriggerVolume`
  (reports an event when the player enters a box), `UQuestMarkerComponent`. Tag
  conventions: `Quest.*`, `Step.*`, `Objective.*`, `Event.*`, `Fact.*` / `Progress.*`.
  Console: `Quest.Start`, `Quest.Event`, `Quest.SetStep`, `Quest.Dump`, … Not built
  yet in this project (no `Binaries/` in the plugin folder).
- **DialogueSystem** (`DialogueSystem` runtime + `DialogueSystemEditor`; needs CommonUI)
  — graph dialogues from the Lombard project. `UDialogueAsset` (Line / Option / Branch
  nodes), `UDialogueComponent` on the speaker, conditions (`FDialogueRequirement_*`
  on tags, or BP `UDialogueCondition`), option actions (`UDialogueAction`), view
  `UDialogueMainWidget` (`WBP_DialogueMainWidget` in plugin content; manages input mode
  unless `bManageInputMode = false`), `UTypewriterSubsystem`. Start with
  `UDialogueFunctionLibrary::BeginDialogue`. Tag conditions read an
  `IDialogueStateProvider` found on PlayerState → Controller → Pawn and their
  components — in this game that is `AHorrorMainPlayerController`.
- **SaveKit** (`SaveKit` runtime, MK Studios) — save slots, async save/load, autosave,
  thumbnails, level / World Partition state, respawn of runtime actors.
  `USaveKitSubsystem` (session, `SaveGame`, autosave, load, slots, events such as
  `OnBeforeSave` / full-world-restored). Objects opt in with `ISaveKitSaveable`: every
  `UPROPERTY(SaveGame)` is saved automatically (tagged format, fields inside structs
  need the flag too) plus optional `SerializeCustomData(FArchive&, DataVersion)`.
  Stable actor ids: `USaveKitIdComponent`; saveable actor references:
  `FSaveKitActorRef`. Settings: Project Settings → Plugins → Save Kit
  (`DefaultGame.ini`).

Integration status (tracked in `Docs/ROADMAP.md`, phase 0): done in code (not built
yet) — module deps, quest log on `AHorrorMainPlayerController`, quest events from
pickup and `AInteractiveObject`, `IDialogueStateProvider` on the controller (granted
tags = the one source of truth for story flags), dialogue actions in `Story/`, HUD
`Quests Changed`. Still to do — a `QuestDatabase` asset set in Project Settings, the
`WBP_HUD` quest list layout, and SaveKit: `ISaveKitSaveable` on the inventory, items,
`AInteractiveObject` and the quest log.

**Template sample — Horror variant (`Variant_Horror/`)** — reference only

- `AHorrorCharacter` — head-mounted `USpotLightComponent` flashlight plus a stamina-based
  sprint system driven by a fixed-interval **timer** (not `Tick`): burns / regenerates a
  sprint meter and swaps `MaxWalkSpeed` between walk / sprint / recovery speeds. Exposes
  `OnSprintMeterUpdated` and `OnSprintStateChanged` multicast delegates.
- `AHorrorPlayerController` — IMC + touch setup; on possess spawns `UHorrorUI` and binds
  it to the character.
- `AHorrorGameMode` — split-screen local player creation; tag-based (`Player0`,
  `Player1`, …) `PlayerStart` selection.
- `UHorrorUI` — listens to the sprint delegates and forwards to BP events.

**Template sample — Shooter variant (`Variant_Shooter/`)** — reference only

Weapons (`Weapons/`):

- `IShooterWeaponHolder` — interface between a weapon and its holder (player or NPC):
  attach meshes, play montage, apply recoil, update HUD, provide aim location, grant a
  weapon, activate / deactivate, semi-auto refire notification.
- `AShooterWeapon` — base weapon actor with first- and third-person skeletal meshes,
  magazine / ammo tracking, semi- and full-auto fire via timers, projectile spawn
  transform with an aim-variance cone, recoil, and AI-perception noise on every shot.
  Sets the holder's anim instance classes on activation. (`bCanEverTick = true` with no
  `Tick` override — a perf-review candidate.)
- `AShooterProjectile` — sphere collision + `UProjectileMovementComponent`; single-hit or
  radial explosion damage (`OverlapMultiByObjectType`), physics impulse on hit, AI noise
  on impact, deferred self-destruction timer, `BP_OnProjectileHit` hook.
- `AShooterPickup` — weapon pickup configured from a `FWeaponTableRow` DataTable row
  (mesh + weapon class); sphere overlap grants the weapon through the holder interface,
  then hides and respawns on a timer with a BP respawn hook.

Characters:

- `AShooterCharacter` — player FP pawn implementing `IShooterWeaponHolder`: weapon
  inventory and switching, pickup ingestion, health / `TakeDamage`, death and timed
  respawn, camera line trace for the aim point, recoil, `UPawnNoiseEmitterComponent`,
  team byte, and `OnBulletCountUpdated` / `OnDamaged` HUD delegates.
- `AShooterNPC` — AI FP pawn also implementing `IShooterWeaponHolder`: spawns and holds a
  weapon, aims with a vertical offset + cone randomness + line-of-sight trace, HP /
  damage, ragdoll death with deferred destruction, `StartShooting` / `StopShooting`
  (called from StateTree tasks), `OnPawnDeath` delegate.

AI (`AI/`):

- `AShooterAIController` — owns a `UStateTreeAIComponent` (manual start) and a
  `UAIPerceptionComponent`; relays perception updated / forgotten events to StateTree via
  delegates, tracks the current target, tears down on pawn death.
- `AShooterNPCSpawner` — spawns NPCs one at a time, waiting for the current one to die
  before spawning the next; honours `AShooterGameMode::ShouldSpawnEnemyNPCs()`
  (single-player only). Tick disabled.
- `UEnvQueryContext_Target` — EQS context returning the controller's current target actor
  (falls back to the controller itself).
- `ShooterStateTreeUtility` — custom StateTree nodes: condition **Has Line of Sight to
  Target** (multi-height LOS traces inside a cone) and tasks **Face Towards Actor**,
  **Face Towards Location**, **Set Random Float**, **Shoot at Target**, and **Sense
  Enemies** (binds the controller's perception delegates; distinguishes a direct sighting
  from a partial stimulus, broadcasts investigate-location vs. attack, decays stimulus
  strength over time).

Framework + UI:

- `AShooterPlayerController` — IMC / touch setup, spawns the bullet-counter widget, tags
  and teams the pawn, respawns it at a team-tagged `PlayerStart` when destroyed, forwards
  ammo / damage delegates to the HUD.
- `AShooterGameMode` — spawns the scoreboard UI, creates local players with alternating
  team assignment, tag-based `PlayerStart` selection, keeps a per-team score map
  (`IncrementTeamScore`), and gates NPC spawning (`ShouldSpawnEnemyNPCs`).
- `UShooterBulletCounterUI` — BP events for ammo count and damage / life feedback.
- `UShooterUI` — BP event for scoreboard updates.

When converting Blueprint to C++, expose the same pins as `UPROPERTY`/`UFUNCTION` so
existing Blueprint subclasses keep working, and list which BP assets need reparenting.

## Performance

Frame time is the current focus. Treat every gameplay change as a performance change.

Flag on sight, in C++ and in Blueprint graphs alike:

- `Tick` where a timer or longer tick interval would do; default to
  `PrimaryActorTick.bCanEverTick = false`
- `GetAllActorsOfClass` / `GetAllActorsWithTag` outside one-time init
- Casts and `FindComponentByClass` in hot paths — cache them
- Per-frame allocations, `TArray` growth in loops, string building
- Dynamic material instance creation per frame
- Overlap events where a single trace would be enough

Profiling workflow:

1. `stat unit` first — Frame / Game / Draw / GPU decides where to look at all.
2. `csvprofile start` / `csvprofile stop` writes to `Saved/Profiling/CSV`.
   Analyse the CSV rather than reasoning about the code in the abstract.
3. `memreport -full` for memory questions.
4. Measure a baseline, change one thing, measure again with the same scenario.
   Never claim an optimisation worked without a second measurement.

## Workflow preferences

- Plan before editing when a task touches more than two files.
- Small, reviewable diffs. One concern per commit.
- Explain trade-offs in one or two sentences, not in essays.
- If a task needs the editor or a Blueprint change, stop and tell me what to click.
- Keep this file current: when a system is added or its behaviour changes, update the
  matching section here in the same change.
- Planned mechanics and their order live in `Docs/ROADMAP.md` (Polish). Check it before
  starting a new system, and tick items off there when one is done.

## Two Claude setups on this project

- **Claude Code in Rider** (terminal, run from the repo root) — full local access: builds,
  tests, engine-source grep, and the unreal-mcp connection to the live editor.
- **Claude app (claude.ai / desktop) with this folder connected** — reads and writes
  repo files, plans and reviews code, but cannot build, run the editor or reach MCP.
  Anything written there must be built and verified from Rider before it counts as done.
