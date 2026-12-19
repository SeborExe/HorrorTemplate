# HorrorTemplate — Unreal Engine 5.9 project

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
        │   ├── AI/               <- OWN: scripted stalker enemy (character, controller, routes), non-hostile NPCs
        │   ├── Camera/           <- OWN: camera shakes, forced look, on-demand camera effects library
        │   ├── Events/           <- OWN: scripted world events (event trigger, jumpscare), player gaze (watchable)
        │   ├── Interaction/      <- OWN: world interactables, doors (Public/ + Private/)
        │   ├── Items/            <- OWN: item hierarchy + inventory (Public/ + Private/)
        │   ├── Player/           <- OWN: horror player pawn, controller, interaction
        │   ├── Story/            <- OWN: glue to the Quest / Dialogue / Save plugins, native event tags
        │   ├── UI/               <- OWN: HUD widget base class, menu base classes (main menu, pause)
        │   ├── Variant_Horror/   <- template sample (reference only)
        │   └── Variant_Shooter/  <- template sample (reference only)
        ├── HorrorTemplate.Target.cs
        └── HorrorTemplateEditor.Target.cs
```

`AI/`, `Camera/`, `Events/`, `Interaction/`, `Items/`, `Player/`, `Power/`, `Story/` and `UI/` are the actual game being built. `Variant_Horror/`
and `Variant_Shooter/` are untouched Epic template code kept for reference. New game
code goes into the OWN folders (or new sibling folders with the same `Public/` +
`Private/` split, added to `PublicIncludePaths` in `HorrorTemplate.Build.cs`).

Absolute paths on this machine:

- Repo root: `C:\Users\harad\Documents\GitHub\HorrorTemplate`
- Project file: `C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject`
- Engine: `C:\Program Files\Epic Games\UE_5.9\Engine`

Environment: Unreal Engine 5.9 (project migrated from 5.8 on 2026-12-13; all work continues on 5.9), Windows Win64, JetBrains Rider 2026.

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
`GameplayTags`, `UMG`, `Slate`, `SlateCore` - `FReply` in the menu widgets). `GameplayTags` is used for `AItemBase::ItemTag`. Every
source folder is listed in `PublicIncludePaths`, so includes are by bare file name
(`#include "ItemBase.h"`). The `.uproject` also names `Engine`, `AIModule` and `UMG` as additional
module dependencies. These are engine features rather than separately toggled plugins.
The game module also depends publicly on the project plugins `QuestSystem`,
`DialogueSystem` and `SaveKit`. Their headers are included by bare name too
(`#include "QuestFunctionLibrary.h"`), except DialogueSystem's, which sit in a
`Dialogue/` subfolder (`#include "Dialogue/DialogueAction.h"`). Private dependency on
`EngineCameras` (engine plugin, enabled by default) for the camera shake patterns
(`#include "Shakes/PerlinNoiseCameraShakePattern.h"`), `PhysicsCore` (footstep surfaces) and
`NavigationSystem` (the stalker's NavMesh queries, `#include "NavigationSystem.h"`) and `CommonUI`
(`UHorrorDialogueWidget` derives from the DialogueSystem's `UCommonActivatableWidget`).
Public dependency on `DeveloperSettings` (`UHorrorProjectSettings` in the public `HorrorSettings.h`).

## Hard rules

1. **Never guess engine API.** Before using any UE type, function or macro, grep
   `C:\Program Files\Epic Games\UE_5.9\Engine\Source` and confirm the exact signature.
   My training data predates UE 5.9 — anything I "remember" about 5.9 APIs may be wrong.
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
"C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" HorrorTemplateEditor Win64 Development -Project="C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject" -WaitMutex
```

Regenerate project files after adding or removing source files:

```
"C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" -projectfiles -project="C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject" -game -rocket -progress
```

Run automation tests headless:

```
"C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Users\harad\Documents\GitHub\HorrorTemplate\HorrorTemplate\HorrorTemplate.uproject" -ExecCmds="Automation RunTests HorrorTemplate" -unattended -nopause -nosplash -testexit="Automation Test Queue Empty" -log
```

Always build after C++ changes. Do not report a task as done if the build fails.
The editor must be closed for a build to succeed — if the build fails on locked DLLs,
tell me to close the editor rather than killing the process yourself.

## Code conventions

- UE prefixes: `U` UObject, `A` AActor, `F` struct, `E` enum, `I` interface, `T` template.
- `TObjectPtr<>` for UPROPERTY object references; raw pointers only for locals.
- Forward-declare in headers, include in `.cpp`. Keep headers lean.
- `check()` for programmer errors that must abort, `ensure()` for recoverable ones.
- `UE_LOG` with a project log category — no `AddOnScreenDebugMessage` in committed code. One documented exception
  (audit PHN-4): the debug lines of `Horror.Phone.Debug 1` in `UHorrorPhoneComponent::DrawDebug` (debug only, behind the CVar).
- Designer-facing values: `UPROPERTY(EditAnywhere, BlueprintReadWrite)` with a `Category`.
- Replicated state needs `GetLifetimeReplicatedProps`.
- Warnings are errors, including C4458 (a local hides a member): in controller / actor / component
  subclasses don't name locals after inherited members - e.g. `Character`, `Pawn` (AController),
  `bHidden`, `Owner`, `Instigator`, `Tags` (AActor). Use `StalkerPawn`, `PlayerPawn`, `bPlayerHidden`…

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

**Game core — camera (`Camera/`)**

- `HorrorCameraShakes.h` — `UHorrorCameraShakeBase` (abstract, `: UCameraShakeBase`): root
  pattern swapped to `UPerlinNoiseCameraShakePattern` via `SetDefaultSubobjectClass`
  (`"RootShakePattern"`, same as the engine's `UDefaultCameraShakeBase`). Presets tuned in
  their constructors (degrees / cm / Hz), Scale 1 = full strength: `UHorrorShake_Impact`
  (0.55 s jolt, no blend-in: jumpscare, hit; 0.3–0.5 for a door slam),
  `UHorrorShake_Rumble` (3 s fast vibration, `bSingleInstance`), `UHorrorShake_Fear`
  (Duration 0 = loops until stopped, slow handheld sway, `bSingleInstance`). Tweak through
  BP subclasses (Class Defaults → Root Shake Pattern).
  **Gotcha:** `UPerlinNoiseCameraShakePattern`'s constructor sets
  `RotationAmplitudeMultiplier = 0` (location-only by default) — presets and
  `UHorrorCameraShakeBase` set it back to 1; a from-scratch BP shake must too. Rotation is
  what sells a first-person shake; FOV reads as a zoom, so presets leave it at 0.
- `UHorrorCameraLibrary` (BP function library, local player 0 by default) —
  `PlayCameraShake(Shake, Scale)` → returns the instance (needed to stop a looping one),
  `PlayCameraShakeAtLocation(Shake, Epicenter, InnerRadius, OuterRadius, Scale, Falloff)`
  (scale from the camera's distance), `StopCameraShake(Instance)`,
  `StopCameraShakesOfClass`, `StopAllCameraShakes` (blend out unless `bImmediately`).
  Every shake is multiplied by a global `CameraShakeIntensity` (0–2,
  `Set/GetCameraShakeIntensity`; process-wide static, set from the player's settings by
  `UHorrorSettingsSubsystem` - Camera Shake option). Call shakes through this library, not `StartCameraShake` directly, so
  the intensity setting applies everywhere. Forced look: `ForceLookAtLocation` /
  `ForceLookAtComponent(Target, Socket, TurnTime, HoldTime, bLockMovement)` → return the
  `UForcedLookComponent` (bind `OnForcedLookFinished`), `StopForcedLook`,
  `IsForcedLookActive`. A controller without the component gets one on first use.
- `UForcedLookComponent` (on `AHorrorMainPlayerController` as `ForcedLook`; ticks only while
  a look runs) — turns the control rotation to a point / component (+ socket, followed while
  it moves): eased turn over `TurnTime` (`FQuat::Slerp`, `TurnEaseExponent`; 0 = snap),
  then hold for `HoldTime` tracking with `RInterpTo(TrackingSpeed)` (negative = until
  `StopForcedLook`), then releases input and broadcasts `OnForcedLookFinished`. Locks with
  the engine's stacked `SetIgnoreLookInput` / `SetIgnoreMoveInput` (each taken once, released
  in `EndPlay` too); a new look replaces the running one. Puts an inspected item back first.
  Target pitch is clamped to the camera manager's `ViewPitchMin/Max`.
  `AHorrorPlayerPawn::DoJumpStart` also refuses while move input is ignored.

**Game core — player (`Player/`)** — this is the game's real player setup

- `AHorrorPlayerPawn` (`: AHorrorTemplateCharacter`) — the game's FP pawn. Tick off.
  Hold-to-sprint (`WalkSpeed` 150 / `SprintSpeed` 400 cm/s, no stamina — unlike the
  template's `AHorrorCharacter`). Owns `UInteractionComponent`. Input actions:
  `SprintAction`, `InteractAction` (E), `CancelAction` (Esc), `UseLeftAction` (LMB),
  `UseRightAction` (RMB), `JournalAction` (J, optional, bound only when set), `CrouchAction`
  (optional; hold, or toggle with `bToggleCrouch`; `SetCrouching(bool)` refuses to crouch while inspecting
  or move-ignored; jump or sprint while crouched stands up; standing waits for room - the engine retries).
  Constructor: Nav Agent `bCanCrouch`, `SetCrouchedHalfHeight(55)`, `MaxWalkSpeedCrouched` 90.
  `ZoomAction` (Q, optional, hold) → `FocusZoom->SetZooming` (refused while inspecting / journal open);
  `DoAim` scales look input by `FocusZoom->GetLookScale()` × `LookSensitivity` (pitch negated with
  `bInvertLookY`; inspect rotation scaled by the sensitivity too). `SetLookSettings(Sensitivity, bInvert)`,
  `SetToggleCrouch(bToggle)` (off while crouched stands up) - set by `UHorrorSettingsSubsystem`; `BeginPlay`
  re-applies the settings for a locally controlled pawn (at level start the pawn is possessed before its
  components' BeginPlay, and `UFocusZoomComponent` would take the camera's own FOV back). `CancelAction` →
  `DoCancel`: at a fuse box minigame (`GetFuseMinigame`) steps back from it, else closes the journal, else while inspecting / reading `Interaction->CancelInspect` (reading →
  inspecting, inspecting → put back), else the controller's `OpenPauseMenu` (also in a hiding spot - E exits
  it; Esc no longer does, since Dec 10 2026). While reading a note LMB / RMB turn pages (`TurnPage(-1/+1)`); while the journal
  is open hand use is ignored. `DropAction` (G, optional): Started records the time, Completed /
  Canceled → `DropHeldItem(GetThrowCharge())`: tap (< `DropHoldThreshold` 0.2 s) drops forward at
  `DropSpeed` 120, hold throws at Lerp(`MinThrowSpeed` 500, `MaxThrowSpeed` 1400, charge over
  `ThrowChargeTime` 0.8 s) aimed `ThrowUpAngle` 6° up, scaled by mass after the drop (item simulates →
  `GetMass`): × (`ThrowFullSpeedMass` 1 kg / Mass)^`ThrowMassExponent` 1 above that mass, spin too; pawn velocity added; released `DropDistance` 55 cm
  in front of the camera (pulled back 15 cm from a wall hit). Right hand / two-handed item first, else
  left; refused while inspecting, interaction-blocked or in the journal. `GetThrowCharge` (BlueprintPure,
  -1 when not charging) feeds a HUD bar. While inspecting, `DoAim` rotates the inspected item instead
  of the camera (only while LMB is held: LMB Started → `Interaction->SetInspectDragging(true)`, released → false) and `DoMove` / `DoJumpStart` / hand use are suppressed. Hand use goes
  through the controller's inventory (`UseHandItem`). `DoStartSprint` / `DoStopSprint` /
  `DoUseLeftHand` / `DoUseRightHand` are `BlueprintCallable` for touch UI.
  `NotifyControllerChanged` binds to the new controller's inventory `OnEquippedChanged`
  (unbinds the old one, also in `EndPlay`) and forwards every hand change to a
  `UHorrorPlayerAnimInstance` on both meshes (first person + `GetMesh()`).
  `ISaveKitSaveable`: global record `PlayerPawn` with its transform, restored only when a
  save is loaded (`bRestoreTransformOnlyOnLoad`; after a map change it stays at the PlayerStart).
  Also owns `UHeadBobComponent` (`HeadBob`) and `UFearComponent` (`Fear`); jumping is refused
  while move input is ignored.
- `UHeadBobComponent` (on the pawn; ticks in `TG_PostPhysics`, enabled in BeginPlay when the
  owner has a camera, skips pawns that aren't locally controlled) — bob as
  `UCameraComponent::AddAdditiveOffset` (Clear + Add each frame; local space X fwd / Y right /
  Z up), so it stacks with control rotation, forced look and shakes. Stride phase advances by
  ground speed / step length (one step = PI): vertical `-cos(2φ)` and nod (low point = foot
  contact), sway and roll `sin(φ)`. Walk vs sprint values blended by speed between
  `ReferenceWalkSpeed` 150 and `ReferenceSprintSpeed` 400 (match the pawn's speeds);
  `MoveBlend` fades the bob in/out; `BobScale` / `SetBobEnabled` for settings. Landing
  (`ACharacter::LandedDelegate`) dips the view by fall speed. **Footsteps** on each PI
  crossing: line trace under the capsule (`bReturnPhysicalMaterial`) →
  `UGameplayStatics::GetSurfaceType` → `FootstepSounds` map (`EPhysicalSurface` → sound,
  `DefaultFootstepSound` fallback), volume walk/sprint/landing, random pitch;
  `OnFootstep(Surface, Location, Loudness 0..1)` for future AI hearing. Needs `PhysicsCore`
  (private dep). Surface names: Project Settings → Physics (user edits; ini rule).
  Noise: every step / landing also goes to `UHorrorNoiseLibrary::ReportNoise` (tag `Footstep`, when
  `bMakeFootstepNoise`): Loudness = Lerp(`WalkNoiseLoudness` 0.3, 1, sprint alpha) × crouch scale; landing
  Lerp(0.3, 1, fall speed / LandingDipFallSpeed). `OnFootstep`'s Loudness is that same value.
  Breathing (feel pass, Dec 17 2026; category Head Bob|Breathing): a slow rise (`Vertical`) and nod (`Pitch`) that
  runs always, also standing still. Intensity FInterpTo 1.5 towards max(fear × `FearBreathInfluence` 1, `Exertion`);
  `Exertion` builds over `ExertionBuildTime` 5 s while sprinting (moving, sprint alpha > 0.5) and falls over
  `ExertionRecoveryTime` 7 s. Calm → heavy: amplitude `CalmBreathAmplitude` 0.35 → `HeavyBreathAmplitude` 1.1 cm,
  nod 0.12 → 0.45°, rate 0.22 → 0.6 Hz; × `MovingBreathScale` 0.35 while walking; × `BobScale`, off with
  `SetBobEnabled(false)`. Fear source = the pawn's `UFearComponent` (cached in BeginPlay).
  Crouch view: the engine keeps meshes in place when the capsule shrinks (ACharacter::OnStartCrouch
  offsets the mesh), so the component lowers `ViewRoot` (the camera's attach parent = FP arms mesh,
  or the camera itself if it sits on the capsule) by `CrouchViewDrop` 60 cm in world down, converted
  to the parent's space, FInterpTo `CrouchTransitionSpeed` 9; base relative location cached in BeginPlay
  and restored in EndPlay. Crouched: bob × `CrouchBobScale` 0.6, footstep volume and loudness ×
  `CrouchFootstepScale` 0.35.
- `UHidingComponent` (on the pawn as `Hiding`, ticks while hidden or breath refills) — `EnterSpot(Spot)`:
  move input ignored (stacked), interaction blocked, uncrouch, zoom moved to the spot's camera
  (`FocusZoom->SetZoomCamera`), spot camera flight from the current view (see AHidingSpot),
  movement disabled, actor collision off, pawn teleported to ExitPoint (+ capsule half height), pawn and
  its attached actors hidden (only those not hidden already are remembered and shown again), control
  rotation = spot rest view (`LookBase`). Look input still goes to the controller (same sensitivity /
  settings); each tick the control rotation delta to LookBase is clamped to the spot limits, written back
  and mirrored to `Spot->SetLook`. `ExitSpot`: control rotation = exit facing, pawn shown, collision on,
  MOVE_Walking, zoom back to the pawn camera, the spot flies its camera back into the head, then (`OnSpotExited`) the pawn is shown
  again (kept hidden through the blend - the view target is still the spot, so OwnerNoSee doesn't hide the
  body and the camera would fly through it; fix Dec 9 2026), move input and interaction restored. `IsHidden` (entering .. exit start; for AI later), `IsBusy` (hidden or flying), `IsTransitioning`
  (flying; the pawn ignores look input then).
  Breath: `SetHoldingBreath` (refused after a gasp until `MinBreathToHold` 0.35), drains over
  `BreathHoldTime` 6 s, refills over `BreathRecoverTime` 5 s; empty → gasp sound (spot's `GaspSound`), noise
  `GaspNoiseLoudness` 0.5 tag `Gasp`, `OnGasp`. Delegates `OnHiddenChanged`, `OnBreathChanged(Breath, bHolding)`.
  A save made while hidden stores the pawn at ExitPoint (it stands there), so loading puts it in front.
  `SetCaught(LookAt)` (by the stalker): `bCaught` blocks `ExitSpot`, peeking and breath holding; control
  rotation turned to LookAt from the spot camera (the tick clamps it to the limits).
  Pawn routing: Interact is bound to pawn `DoInteractPressed` / `Released` (busy → `ExitSpot`, else the
  interaction component); Esc pauses (since Dec 10 2026; it used to exit); Space = hold breath (`DoJumpEnd` releases); LMB = peek (Completed /
  Canceled → `DoUseLeftReleased`); RMB ignored; look ignored while blending; crouch / drop / journal are
  refused through the move-ignore / interaction-block checks.
- `UFocusZoomComponent` (on the pawn as `FocusZoom`, ticks only while easing) — caches the camera
  and its `FieldOfView` (BaseFOV) at BeginPlay; `SetZooming(bool)` eases `ZoomAlpha` (FInterpTo
  `ZoomInSpeed` 7 / `ZoomOutSpeed` 9) and sets FOV = BaseFOV × Lerp(1, `ZoomFOVScale` 0.85, alpha) via
  `SetFieldOfView`; with `bZoomArms` (default) also `SetFirstPersonFieldOfView` so the arms get the same
  magnification (FP FOV from the tan ratio) - held items render with the world FOV and would otherwise
  drift off the hand (seen in testing). `GetLookScale` = Lerp(1, ZoomFOVScale, alpha)
  when `bScaleLookWithZoom`. `SetBaseFieldOfView` for an FOV setting. `SetZoomCamera(Camera)` zooms another camera (hiding spot; null = the
  pawn's), giving the old one its normal FOV back. EndPlay resets the FOV.
- `UFearComponent` (on the pawn, `ISaveKitSaveable`, ticks only while the value moves) —
  fear 0..1 = `BaseFear` (SaveGame, `SetBaseFear`) + spikes (`AddFear`, decay
  `SpikeDecayPerSecond`), shown value eased (`RiseSpeed` / `FallSpeed`), `OnFearChanged`.
  Effects: an unbound `UPostProcessComponent` created in BeginPlay (priority
  `PostProcessPriority` 10, `BlendWeight` = fear, settings = `FearPostProcess`, default
  vignette 1 / fringe 3 / film grain 0.5 / saturation 0.6); scalar `FearParameterName` in
  `FearParameterCollection` (MPC, for `M_PP_VHS`); looping `HeartbeatSound` (2D audio
  component, volume from `HeartbeatThreshold` to `HeartbeatMaxVolume`); `FearShake`
  (default `UHorrorShake_Fear`) started at `ShakeStartFear`, stopped under `ShakeStopFear`,
  `ShakeScale` = fear × global shake intensity. Load: spikes dropped, shown = base.
  `UFearComponent::GetPlayerFear(WorldContext)` (BlueprintPure) finds it on the player pawn.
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
  Phone (Dec 13 2026): `PhoneHoldPose` replaces the right-hand pose while the phone is out, plus the hand IK
  variables `PhoneIKAlpha` / `PhoneHandLocation` / `PhoneHandRotation` / `PhoneElbowTarget` — see "Game core — phone".
- `AHorrorMainPlayerController` — registers `DefaultMappingContexts` at
  `InputMappingPriority`; **owns `UInventoryComponent`** and **`UHorrorQuestManagerComponent`**
  (`QuestManager`, the quest log + story tags; `GetQuestManager()`), so both survive pawn
  death / respawn; also `UForcedLookComponent` (`ForcedLook`, `GetForcedLook()`) and
  `USceneControlComponent` (`SceneControl`, `GetSceneControlComponent()`). `ISaveKitSaveable`: global record `Player` (fixed id), saved together with
  its saveable components (inventory, quest log) and `SavedControlRotation` (view rotation,
  restored only when the world comes from a save file). `BeginPlay`: if
  `bStartSaveSessionIfNone` and no SaveKit session is active (level played directly, no main
  menu yet), `StartNewGame(DefaultSaveSlot "Slot_0", ..., bDeleteExistingSlot=false)` +
  `ApplyToWorld()` — the empty restore pass is what makes SaveKit track this world (without
  it, placed actors destroyed later, e.g. picked up items, are not remembered). `UQuestFunctionLibrary::GetQuestManager` finds it through its fallback
  even with Manager Location = GameState. Implements `IDialogueStateProvider`:
  `GetDialogueTags` returns the quest log's granted tags plus the `ItemTag` of every held
  item. `OnPossess`: creates the HUD (`HUDWidgetClass`, local players only) and binds it
  to the inventory, the quest log and the pawn's interaction component, *then* calls
  `Inventory->HandlePawnChanged()`, then `UHorrorSettingsSubsystem::ApplyToPlayer` (local players).
  `OnUnPossess`: hands items off and unbinds the HUD. Pause menu (Dec 10 2026): `PauseMenuClass`
  (`UHorrorMenuWidget`), `PauseMenuZOrder` 50; `OpenPauseMenu` (local, not during game over; creates the widget
  once, `FlushPressedKeys`, `AddToPlayerScreen`, `SetPause(true)`, UI-only input focused on it, cursor on;
  remembers whether the cursor was on before), `ClosePauseMenu` (RemoveFromParent, unpause, GameOnly - or
  GameAndUI + cursor when the cursor was on before), `TogglePauseMenu`, `IsPauseMenuOpen` (IsInViewport),
  `GetPauseMenu`. Default subobject `Conversation` (`UHorrorConversationComponent`, `GetConversation()`);
  `SetModalWidget(UUserWidget*)` - `ClosePauseMenu` gives a modal widget still in the viewport the UI-only
  focus + cursor back instead of game input (the dialogue). `BeginPlay` (local) sets `FInputModeGameOnly` + hides the cursor: the input mode lives on the
  game viewport and survives `OpenLevel`, so after the main menu (UI-only, focus on the gone menu widget) the
  game had no keys and no mouse look (fix Dec 10 2026).
- `UHorrorConversationComponent` (Dec 12 2026; on the controller as `Conversation`) — `StartConversation(Speaker
  UDialogueComponent*, WidgetClass = project's DialogueWidgetClass)`: false if talking / game over / no class /
  no start node; cancels inspect / reading (up to 2 × CancelInspect), closes the journal, `StopMonologue`,
  `FlushPressedKeys`, `UDialogueFunctionLibrary::BeginDialogue` (no stack: viewport; the plugin widget sets
  UI-only input, cursor, ignore move / look), binds the speaker's `OnDialogueEnded`, blocks interaction
  (`SetInteractionBlocked(true)`, undone at the end), `SetModalWidget`, tick on, `OnConversationStarted`.
  Tick: no speaker → finish; game over → `EndConversation`; `bFaceSpeaker` → control rotation `RInterpTo`
  (`TurnSpeed` 5) to the look point (skeletal mesh socket `LookAtSocket`, else `GetActorEyesViewPoint`) +
  cursor offset (-1..1 of the viewport) × `LookAroundYaw` 8 / `LookAroundPitch` 5. `EndConversation`,
  `IsInConversation`, `GetSpeaker`, `GetDialogueWidget`, static `Get(ctx)`, `StartConversationWith(ctx,
  Speaker)`, `IsPlayerInConversation(ctx)`, `OnConversationEnded`.
- `USceneControlComponent` (on the controller; `GetSceneControl(WorldContext)` finds it or
  adds one) — `LockControls(bMovement, bLook, bInteraction)` / `UnlockControls` (engine
  stacked ignore-input counters, each taken once; interaction via the pawn's
  `UInteractionComponent::SetInteractionBlocked`, inspection cancelled first; released in
  EndPlay), `FadeOut(Duration, Color, bFadeAudio)` (camera manager `StartCameraFade` from the
  current `FadeAmount`, held) / `FadeIn`, `ShowSceneText` / `HideSceneText` → HUD events.
- `SceneAsyncActions.h` — async BP nodes (`UBlueprintAsyncActionBase`, timers on the world):
  **Fade Screen** (`bFadeOut`, Duration, Color → `Finished`) and **Time Skip** (Text, FadeTime
  1.5, TextTime 3, bLockControls → lock, fade out, `Blackout`, scene text, hide, 0.4 s, fade in,
  unlock, `Finished`; aborts safely — fade in + unlock — if the scene control disappears).
- `UInteractionComponent` (on the pawn) — focus line trace from the FP camera on a
  **timer** (`FocusCheckInterval` 0.05 s, `TraceDistance` 250 cm, `ECC_Visibility`).
  An `AItemBase` with `CanBeInspected()` under the crosshair is highlighted; otherwise
  an actor implementing `IInteractableInterface` (C++ or BP, tested with
  `Implements<>`) becomes `FocusedInteractable` and is highlighted through
  `Execute_SetInteractionHighlight`. `Interact()` flow: focused item → `BeginInspect`
  (attach to camera at `InspectDistance`; collision, physics and transform saved and
  turned off); interact again → `ConfirmPickup` if `CanBePickedUp()` (hands the actor
  to `Inventory->AddItemActor` — which returns a runtime copy for placed items — then `AutoEquipItemActor`; puts it back if
  there's no inventory) and reports the quest event `Event.Item.PickedUp` (context =
  the item's `ItemTag`, instigator = the pawn); `CancelInspect()` restores it. Focused interactable →
  `Execute_OnInteract(PlayerController)`. Delegates: `OnFocusedItemChanged`,
  `OnFocusedInteractableChanged` (also re-fired after each use so prompts refresh),
  `OnInspectStateChanged`; also forwards to the inventory's inspection delegates.
  Inspect blend (feel pass, Dec 17 2026): `InspectBlendTime` 0.25 s (0 = snap). `BeginInspect` attaches with
  KeepWorld and the component ticks (tick off otherwise) to fly the item to (`InspectDistance`, 0, 0) / identity
  rotation, SmoothStep; rotate input is ignored until it arrives. `CancelInspect` detaches and flies it back in world
  space to the saved transform, then `FinishReturn` restores collision / physics. A new inspect or `EndPlay`
  (after its cancel) finishes a running return at once. A save made during the 0.25 s return could store the item
  mid-air (not handled).
  Inspect rotate on LMB drag (Dec 18 2026, `Docs/InspectRotate_Setup.md`; built, checked in PIE by
  Claude, waiting for the user's test): `AddInspectRotation` turns the item only while `bInspectDragging` when `bRequireDragToRotate`
  (EditAnywhere, default true; false = old free rotation). `SetInspectDragging(bool)` (BlueprintCallable; set only while
  inspecting and not reading) / `IsInspectDragging` (BlueprintPure); the drag is cleared in `BeginInspect`,
  `CancelInspect`, `ConfirmPickup` and `StartReading`. The pawn sets it from `UseLeftAction` (LMB) Started while
  inspecting and clears it on Completed / Canceled (`DoUseLeftReleased`). Without LMB the mouse does nothing during
  inspection (camera stays locked, cursor hidden, no inertia - user's picks). HUD hint: second line of
  `WBP_PickupItemInfo` (`SetSecondaryInfoText`), `Hold [LMB] to rotate   Click [Esc] to put down`, the same for items and
  notes. `IA_LeftAction` has Pressed + Released triggers: together they act as a hold (Released keeps it Ongoing), so
  don't remove Released alone.
  `SetInteractionBlocked(bool)` (counted) clears focus and makes `Interact` a no-op.
  Hold: for an `AInteractiveObject` with `SupportsHoldInteraction()`, `Interact` (key pressed,
  `ETriggerEvent::Started`) calls `BeginHoldInteract` and stores `HeldObject`; `StopInteract`
  (bound to `Completed` and `Canceled`) calls `EndHoldInteract(PC, false)`; blocking ends it
  with `bCancelled`. The hold survives the crosshair slipping off the object.
  Notes: `Interact` while inspecting an `ANoteItem` → `StartReading` (calls `Note->NotifyRead(PC)`);
  `Interact` / `CancelInspect` while reading → `StopReading` (back to inspecting); `BeginInspect`
  starts reading at once for `bReadOnInspect`. `TurnPage(Dir)` clamps to the page count; no item
  rotation while reading; `ConfirmPickup` / `EndPlay` stop reading. `OnReadingChanged(bReading,
  Note, Page)` fires on start / stop / page turn. `IsReading`, `GetReadPage`, `GetReadNote`.

**Game core — items (`Items/`)**

- `ItemTypes.h` — `EItemEquipHand` (Any / Left / Right) and `FItemData` (DisplayName,
  soft `Icon`, `bRequiresBothHands`, `EquipHand`).
- `AItemBase` (abstract, tick off) — `TObjectPtr` static mesh root, `FItemData`,
  `FGameplayTag ItemTag` (matched exactly by locks), outline highlight via Custom Depth
  (`HighlightStencilValue`, read by an outline post-process material),
  `BP_OnHighlightChanged`. Drop support: `WorldScale` (SaveGame; recorded by the inventory on pickup,
  restored on drop), `ImpactSound` / `MinImpactSpeed` 100 / `FullImpactSpeed` 800 (mesh `OnComponentHit`,
  speed = impulse / mass, volume 0.25..1, 0.12 s cooldown, ignored while held), virtual `OnDropped(bThrown)`
  (turns on hit events, BP `Item Dropped`), BP `Item Impact(Speed, Location)` = hook for AI noise later.
  Constructor takes `FObjectInitializer` and the whole item
  chain forwards it (`AItemBase` → `AItemEquippable` → `ALightItem` → `AFlashlightItem`),
  so subobject class overrides are explicit. Virtual `OnStashed()` (+ `BP_OnStashed`) is
  called whenever the inventory puts the item away out of sight. `ISaveKitSaveable`: every
  `UPROPERTY(SaveGame)` is saved; policy = `bRespawn` + `bSaveTransform`, and
  `bExcludeFromSave` while `IsInInventory()` (the inventory saves held items itself). After
  saved values are written back (by SaveKit or the inventory) virtual `OnItemStateRestored()`
  (+ BP `Item State Restored`) rebuilds visuals / timers from them. Capability virtuals
  `CanBeInspected` / `CanBePickedUp` / `CanBeEquipped` define the item kind:
  - `AItemEquippable` — inspect + pick up + equip. `SocketName` (None → inventory's hand
    socket), `HandScale`, virtual `UseItem()`, `OnEquipped(Hand)` / `OnUnequipped()`
    (+ BP events; Hand = Any for a two-handed item), helper `TraceForInteractable()`
    returning the `AActor*` under the crosshair that implements the interface.
  - `AItemUsable` — inspect + pick up (e.g. key). No code of its own: a key is an
    `AItemUsable` Blueprint with an `ItemTag` that a lock's `RequiredItemTag` matches.
  - `AItemInspectable` — inspect only (view-only prop).
  - `ANoteItem` (`: AItemInspectable`, Blueprintable) — readable note. Text lives in a
    `UNoteData` asset (`NoteData.h`, `UDataAsset`, `Content` = `FNoteContent` from `NoteTypes.h`:
    `Title`, `Pages` (multi-line texts), soft `Image`; all SaveGame; assets named `DA_Note_<Name>`).
    Actor: `NoteData`, `NoteTag`, `StoryTagsOnRead`, `bAddToJournal`, `bReadOnInspect`, `ReadSound`
    (2D), `bHasBeenRead` (SaveGame). `GetNoteContent` (empty without NoteData), `GetNoteData`.
    `NotifyRead`: sound, journal `AddEntry(NoteData)` every time (journal dedupes by asset path), first
    time only: grant story tags, `Event.Note.Read` (context NoteTag), always BP `Note Read(Reader,
    bFirstTime)`. `GetPageCount` is at least 1. Test mesh `SourceArt/Notes/SM_Note_Paper.glb`
    (A5, curled, dog-ear, two material slots front / back with 0..1 UVs; `make_note.py`).
- `UJournalComponent` (on the controller as `Journal`, `ISaveKitSaveable`) — `Entries`
  (`TArray<FJournalEntry>` {Id = asset path, soft `NoteData`, `Content` copy}, SaveGame, oldest
  first), `AddEntry(UNoteData*)` (once per asset, fires `OnEntryAdded`), `HasEntry(UNoteData*)`,
  `GetEntries`; `OnSaveDataLoaded` refreshes each `Content` from its asset (edited text reaches old
  saves). Future: the journal becomes an app on an in-game phone (user's plan, later). `OpenJournal` (refused while inspecting or while
  interaction is blocked): stacked look / move ignore, blocks the pawn's interaction, shows the
  cursor, `FInputModeGameAndUI` (keys still reach the game); `CloseJournal` reverses it with
  `FInputModeGameOnly`; `ToggleJournal`; `OnJournalToggled(bOpen)`. Not paused. Closes in `EndPlay`.
- `UInventoryComponent::DropItemActor(Item, Location, Rotation, Velocity, bThrown)` — out of the hand
  without stashing (`OnUnequipped`, slot cleared, `OnEquippedChanged`; a lit flashlight stays lit), removed
  from `Items`, owner cleared, detached, `WorldScale` restored, teleported, shown, collision + physics on,
  linear velocity + random spin, `OnDropped`, `OnInventoryChanged`. Needs simple collision on the mesh
  (logs a warning otherwise). The dropped actor is a runtime actor: SaveKit respawns it with its transform.
- `ALightItem` (`: AItemEquippable`) — carryable light; `UPointLightComponent` (named
  `LightComponentName`) so subclasses can swap the class. `UseItem` toggles on/off;
  `OnStashed` switches it off. Percentage battery drained on a **timer**
  (`BatteryLifeSeconds`, `BatteryDrainTickInterval`) unless `bIsInfinite`; auto-off at
  0; `LowBatteryResponse()` called each drain tick at/below `LowBatteryThreshold`.
  `BatteryLevel` and `bIsOn` are `SaveGame`; `OnItemStateRestored` resets the light to off
  and calls `TurnOn()` if it was on (and has charge).
- `AFlashlightItem` (`: ALightItem`) — swaps in `USpotLightComponent` via
  `SetDefaultSubobjectClass`; random flicker (`LowBatteryFlickerChance`,
  `FlickerOffDuration`) while battery is low.
- `UInventoryComponent` (on the controller, tick off) — holds **the item actors
  themselves** (`TArray<TObjectPtr<AItemBase>> Items`), so per-item state such as
  battery charge persists through pickup, unequip and respawn. Stashed items are
  hidden, collision + physics off, detached. Equipped items (`EquippedRightItem` /
  `EquippedLeftItem`) are shown and attached to the pawn's FP mesh at `hand_r` /
  `hand_l` (or the item's own socket). A two-handed item is one actor in both slots
  (`bTwoHandedEquipped`); `UseHandItem` only activates it from Left (LMB). Held items are
  always **runtime actors in the persistent level**: picking up an item placed in a level
  (or living in a streamed level / World Partition cell) re-spawns a copy
  (`MoveToPersistentLevel`, `SpawnParams.Template` copies its UPROPERTY values) and
  destroys the original, so SaveKit records the placed one as destroyed and unloading
  can't destroy the held one. Held items get `SetInInventory(true)`. The component
  destroys all its items in `EndPlay`. **Saving** (`ISaveKitSaveable`, inside the
  controller's `Player` record): `SerializeCustomData` writes a format version and, per
  held item, class path + hand slot (stashed / right / left / both) + the item's
  `SaveGame` properties and custom data (written like SaveKit's own `WriteObject`,
  `ArNoDelta`). Loading only parses; `OnSaveDataLoaded` clears the current items, spawns
  each one with `AddItem`, equips it into its saved slot, *then* writes the saved values
  back (stash / equip must not run on them) and calls the item's `OnSaveDataLoaded`.
  Independent of level state, so the inventory follows the player between maps. API (class-based calls act on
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
  - prompt: `InteractionText` (usable), `LockedText` (locked, item missing), `UseItemText`
    (locked and the first local player holds the required item, e.g. "Use Key"; empty →
    `LockedText`). The interface's `GetInteractionText` has no viewer parameter, so it
    checks `GetWorld()->GetFirstPlayerController()` (single player). `FindRequiredItem(PC)`
    (BlueprintPure) returns the key from that player's inventory or null;
  - locked feedback: BP event **`Interaction Denied`** fires on every attempt without the
    item (handle rattle animation, sound, text) — `BP_Door` should implement it;
  - saving (`ISaveKitSaveable`, level scope, placed actors): `bUnlocked` is `SaveGame`;
    Blueprint variables marked SaveGame are saved too. `OnSaveDataLoaded` → BP
    **`State Restored`** — snap the object into its saved state there (e.g. door rotation
    without the timeline). BP subclasses must not override the interface's
    `On Save Data Loaded` event;
  - quests: `InteractableTag` (e.g. `Object.Door.Basement`) is the context tag of the
    events it reports through `ReportQuestEvent` — `Event.Interact.Denied` (locked, no
    item), `Event.Interact.Unlocked` (also from `Unlock()`; context adds
    `RequiredItemTag`) and `Event.Interact.Used` (after `PerformInteract`);
  - subclass hooks: `IsInteractionRefused(PC)` (extra reason to refuse, checked before the
    key lock) and `HandleInteractionDenied(PC)` (virtual; base fires `Interaction Denied` +
    `Event.Interact.Denied`; overrides add feedback and call Super);
  - `IsInteractionAvailable()` (BlueprintNativeEvent, default true): false = not focused at all
    (no outline / prompt, E does nothing), checked in `UInteractionComponent::UpdateFocus`.
    Overridden by `AFuseBox` (only without power, or `bPlayerCanCutPower`) and `ADoorBolt` (door
    open with empty `DoorOpenText`). The HUD also hides the prompt box when the text is empty;
  - hold support (public virtuals, C++ only): `SupportsHoldInteraction()` (false),
    `BeginHoldInteract(PC)`, `EndHoldInteract(PC, bCancelled)`; the object runs the normal path
    itself with `Execute_OnInteract`.
- `ADoorActor` (`: AInteractiveObject`, Blueprintable, ticks only while swinging / rattling / held) —
  components `DoorRoot`, `Frame` (optional mesh), `Hinge` (its editor rotation = closed,
  cached in `PostInitializeComponents`), `DoorMesh` on the hinge (`SetCanEverAffectNavigation(false)`:
  the leaf doesn't cut the NavMesh, AI opens doors itself; a bolted door therefore doesn't block paths -
  the stalker finds out at the door). `Rattle(FromActor)` = locked sound + leaf rattle without the
  camera shake (AI trying a bolted door). Supports hold: press →
  `BeginHoldInteract` (locked / bolted → `Execute_OnInteract` at once: deny or key-unlock + open,
  no hold); released before `HoldThreshold` 0.2 s = tap → `Execute_OnInteract` → `PerformInteract`
  → `Toggle(pawn)` → Super (shut → open, ajar / open → close; mid-swing reverses); held past it →
  easing (`UpdateHold` in Tick): `CurrentAlpha` = `TargetAlpha` moves at `PeekSpeed` 0.35/s,
  opening unless fully open (then closing), `CreakSound`, opening-from-shut events; stops at
  release, at 0 / 1, or past `MaxHoldDistance` 350 cm; any swing (`StartSwing`) cancels a hold.
  Partial swings take proportional time. `OpenAngle` 100, `OpenTime` 0.9 / `CloseTime` 0.7, `SwingEaseExponent`,
  `StartOpenAlpha` (game worlds only), `bOpenAwayFromPlayer` (chosen only while shut: leaf
  direction W = `DoorMesh` bounds centre − hinge, projected flat; +yaw swings towards Up × W;
  opener on that side → negative yaw — works for meshes modelled along any horizontal axis) /
  `bInvertOpenDirection`. Test meshes: `SourceArt/Doors/SM_Door_Leaf.glb` +
  `SM_Door_Frame.glb` (glTF, meters, generated by `SourceArt/Doors/make_door.py`; pivot on the
  hinge edge at floor level, same origin for both, so Frame / Hinge / DoorMesh all at relative 0;
  leaf 90 × 203 × 4 cm, 2.2 cm hinge-side gap so the leaf clears the jamb when swinging both ways). API: `Open(From)`,
  `Close`, `Toggle`, `OpenTo(Alpha, Time, From)` (ajar), `Slam(bBoltAfter)` (`SlamTime` 0.15,
  `SlamSound`, `SlamShake` default Impact at the door via `PlayCameraShakeAtLocation`
  300/1500 cm × `SlamShakeScale`), `SetBolted(b, bPlaySound)`; `IsOpen` (target > 0),
  `IsClosed`, `IsMoving`, `IsBolted`, `GetOpenAlpha`. Bolted = `IsInteractionRefused`;
  denied (bolted or key-locked) plays `LockedSound`, a camera jolt (`RattleShake` default
  Impact × `RattleShakeScale` 0.08) and a rattle: a shut door first picks the swing side for that
  player, then `RattleCount` 3 tugs over `RattleTime` 0.5 s (fast pull-out over the first 25 %,
  squared settle back, each 25 % weaker) of `RattleAngle` 2°; a new attempt restarts it. Texts `OpenText` / `CloseText` / `BoltedText` (→ `LockedText`); key lock uses
  the base texts. Sounds at the leaf: open (swing starts opening), close (fully shut), slam,
  locked, bolt. BP events `Door Opening`, `Door Closed`, `Door Slammed`, `Bolted Changed`;
  quest events `Event.Door.Opened` / `.Closed`. Saved: `TargetAlpha`, `OpenSign`, `bBolted`;
  `OnSaveDataLoaded` snaps to the saved state, then Super (`State Restored`).
- `ADoorBolt` (`: AInteractiveObject`) — inside bolt, `BoltMesh` root, `Door` (instance
  reference). E toggles `Door->SetBolted` only while the door `IsClosed()`; texts `LockText` /
  `UnlockText` / `DoorOpenText`; BP `Bolt Toggled`. The door owns and saves the state.

**Game core — power (`Power/`)** — lamps, switches, fuse boxes, outages

- `UPowerSubsystem` (`UWorldSubsystem`) — circuits are gameplay tags (e.g. `Power.House.Ground`),
  hierarchical: cutting `Power.House` cuts every `Power.House.*`. Unset / empty tag = powered.
  `IsCircuitPowered`, `SetCircuitPowered(Circuit, bPowered, bInstant)` (not saved by itself);
  native `OnCircuitPowerChanged(Circuit, bPowered, bInstant)` + BP `OnCircuitPowerChangedBP`.
- `ULampComponent` (add to any lamp BP; ticks only while flickering) — caches every
  `ULightComponent` of its actor + original `Intensity`, and MIDs for mesh slots whose material
  has scalar `EmissiveParameterName` (default `EmissiveStrength`, checked with
  `GetScalarParameterValue`). Lit = switched on && circuit powered && !burnt out. Off =
  `SetVisibility(false)`; flicker = random steps (`FlickerStepMin/Max`, `FlickerDarkChance`) of
  intensity + emissive. Power lost (not instant) → sputter `PowerLossFlickerTime` then dark;
  power back → sputter `PowerOnFlickerTime`; a switch just snaps. `Flicker(Duration, bBurnOut)`,
  `SetBurntOut`, `SetBroken` (endless flicker while lit), `SetSwitchedOn`, `IsLit`,
  `OnLitChanged`. `SetSwitchedOn` before its BeginPlay is remembered (switch may begin first).
  Lights must be Movable / Stationary. Burnt-out / broken / scripted state isn't saved.
- `ALightSwitch` (`: AInteractiveObject`) — `SwitchMesh` root, `Lamps` (instance actor refs),
  `bIsOn` (start state, SaveGame), `ClickSound`, `OnText` / `OffText`. E toggles (works without
  power). Pushes its state instantly to the lamps at BeginPlay and `OnSaveDataLoaded`. BP
  `Switch Toggled(bNowOn, bInstant)` (also fires instantly at start / load, for the rocker pose).
- `AFuseBox` (`: AInteractiveObject`) — `FuseBoxMesh` root, `Circuits` (container), `bPowered`
  (SaveGame, pushed instantly at BeginPlay / load). `TripPower(bInstant)`: circuits off,
  `PowerDownSound` (2D by default), `FearOnPowerLoss`, BP `Power Lost`, `Event.Power.Lost`
  (context: circuits + InteractableTag). `RestorePower(bInstant)`: `PowerUpSound`, BP
  `Power Restored`, `Event.Power.Restored`. Overrides `OnInteract`: while powered E does nothing
  (no fuse check) unless `bPlayerCanCutPower`; while out → base lock check (fuse via
  `RequiredItemTag`; defaults `bConsumeRequiredItem` true, `bStayUnlocked` false = a fuse per
  outage) → `PerformInteract`: `RestorePower` or, with `bRestoreOnInteract` off, BP
  `Fuse Box Used` (minigame hook: the BP runs the minigame and calls `Restore Power`). Texts
  `RestoreText`, `PoweredText`, base `LockedText` "Needs a fuse" / `UseItemText` "Insert fuse".
  Lid: C++ `LidMesh` on `FuseBoxMesh` (pivot on the hinge, editor rotation = closed, cached in
  `PostInitializeComponents`); no mesh = no lid. With a lid: E on the closed box opens it; lid open +
  power out → normal fuse path; lid open + powered (and no `bPlayerCanCutPower`) → E closes it.
  `bLidOpen` (SaveGame, start state), `LidOpenAngle` 110 (around the lid's own Z, negative = other way),
  `LidSwingTime` 0.6 (smoothstep), `LidOpenSound` / `LidCloseSound`, `OpenLidText` / `CloseLidText`,
  BP `Lid Toggled(bOpen, bInstant)`, `SetLidOpen`, `IsLidOpen`, `HasLid`. Ticks only while the lid / a switch moves
  or the minigame runs (`UpdateTickEnabled`).
  `IsInteractionAvailable` = has lid || power out || `bPlayerCanCutPower`. Known limit: with
  `bPlayerCanCutPower` the open lid can't be closed by E while powered (E cuts the power instead).
- `AFuseBox` switch minigame (Dec 14 2026, editor setup `Docs/FuseBox_Minigame_Setup.md`; user's picks: switch
  ORDER from a note, mistake = noise for the stalker + reset, camera at the box / movement locked / Esc leaves
  without penalty, solved state saved). `bUseSwitchMinigame` (default off): `PerformInteract` (after the fuse check)
  → `StartMinigame(PC)` instead of `RestorePower`; no switches → plain restore + log warning; solved and
  `!bRepeatMinigameAfterOutage` → plain restore. Switches = StaticMesh components named `SwitchNamePrefix` + number
  (`Switch3`, `Switch_3`), gathered in `PostInitializeComponents` (BP components exist then) into
  `TArray<FFuseBoxSwitch>` (plain struct in the header: raw `Mesh`, `Number`, `DownRotation` = editor rotation,
  `Alpha`, `bUp`), sorted by number, forced Movable. Up pose = DownRotation × FQuat(`SwitchFlipAxis` (0,1,0),
  `SwitchFlipAngle` 40 × smoothstep), `SwitchFlipTime` 0.12. `SolutionOrder` (numbers; unknown / duplicate numbers
  skipped; empty = all by number; others are decoys). C++ components `MinigameCamera` (child of FuseBoxMesh, default
  +X 40 cm yaw 180, FOV 70, rest rotation cached) and `MinigameLight` (spot on the camera, Movable, hidden outside
  the minigame, attenuation 250, cones 20/40; intensity set in the BP). `StartMinigame`: refused while active / exit
  pending / no `AHorrorPlayerPawn` / no switches; pawn `SetFuseMinigame(this)`, `SetIgnoreMoveInput(true)` (the phone
  auto-stows), interaction blocked, `SavedControlRotation`, control rotation = camera rest view (`LookBase`), pawn +
  attached actors hidden (re-hidden every tick: the phone's stow gives the hand item back), light on, view target
  blend `EnterBlendTime` 0.6 (EaseInOut, outgoing locked), HUD `ShowControlHint(MinigameHintText)` (`bShowMinigameHint`).
  `TickMinigame`: no PC / pawn changed / `IsLookInputIgnored` (scene, catch, game over lock look) →
  `ExitMinigame(true)`; look = control rotation − LookBase clamped to `MinigameYawLimit` 20 / `MinigamePitchLimit`
  15 → camera world rotation; aimed switch = smallest angle between the camera forward and the switch bounds centre
  within `SwitchAimTolerance` 6° → `SetRenderCustomDepth` (interaction outline), BP `Switch Aimed`. Pawn routing:
  E / LMB → `FlipAimedSwitch`, Esc → `ExitMinigame` (no pause), RMB / TAB / J / Q / crouch / G ignored.
  `FlipSwitch(Number)`: refused while locked / solved; an up switch stays up; flips up (sound at the switch,
  optional `SwitchNoiseLoudness`), wrong (≠ next of the order) → `HandleMistake`: `MistakeSound`, `ReportNoise`
  (`MistakeNoiseLoudness` 0.7, tag `FuseBox`, instigator the pawn), `FearOnMistake` 0.1, BP `Minigame Mistake`,
  after `MistakeResetDelay` 0.4 `ResetSwitches` (all down, `SwitchResetSound`, progress 0), input locked for
  max(`MistakeLockTime` 1, reset + flip). Last of the order → `HandleSolved`: `bMinigameSolved`, `SolvedSound`, BP
  `Minigame Solved`, after `SolvedRestoreDelay` 0.5 `RestorePower`, after `SolvedExitDelay` 1.5 `ExitMinigame`.
  Mistake spark (feel pass, Dec 17 2026): `MinigameLight` jumps to × `MistakeFlashScale` 4 for 0.07 s, then
  flickers (random 0.15–1 steps every 0.03–0.08 s) for `MistakeFlashTime` 0.5 s (`ApplyMinigameLight`), plus
  `MistakeShake` (default `UHorrorShake_Impact`) at `MistakeShakeScale` 0.25 via `UHorrorCameraLibrary::PlayCameraShake`.
  `ExitMinigame(bInstant)`: clears timers, a pending mistake reset runs now, solved but unpowered → `RestorePower`,
  control rotation restored, scene text hidden, blend back `ExitBlendTime` 0.5 (0 when instant), BP `Minigame
  Ended(bWasSolved)`; `FinishExit` (after the blend): camera rest, body / items shown again (not the phone if it was
  stowed meanwhile), move input + interaction back. `EndPlay` (Destroyed) restores the player. Fuse: `PerformInteract`
  sets `bFuseInserted` (SaveGame) when `RequiredItemTag` is set; while it is set (power out, unsolved) E skips the lock
  check and goes straight back to the switches, prompt = RestoreText; `RestorePower` clears it. Saved `bMinigameSolved`;
  `ApplySwitchPoses` (BeginPlay, load): solved or powered → the order's switches up, else down. `TripPower` →
  `ResetSwitches` when `bRepeatMinigameAfterOutage` (default) or never solved. BP events `Minigame Started(PC)`,
  `Minigame Ended(bWasSolved)`, `Switch Flipped(SwitchNumber, bFlippedUp)`, `Switch Aimed`, `Minigame Mistake`,
  `Minigame Solved`; callable `StartMinigame`, `ExitMinigame`, `FlipAimedSwitch`, `FlipSwitch`, `ResetSwitches`;
  pure `IsMinigameActive`, `IsMinigameSolved`, `GetMinigameProgress`, `GetAimedSwitch`, `GetSwitchCount`.
  Pawn: `TWeakObjectPtr<AFuseBox> FuseMinigame`, `GetFuseMinigame` (BlueprintPure) / `SetFuseMinigame` (in .cpp).
  Status: built; editor setup done Dec 14 2026 (compiled + saved), waiting for the user's PIE test.
  `BP_FuseBox` (`/Game/Blueprints/InteractablePlace/`; mesh front = local +Y, body X 0..30 / Y -11..0 / Z 0..70, lid
  Z 0..40): `Switch1..4` (engine Cube, scale 0.02/0.03/0.07, `M_FuseBox_Toggle`, NoCollision, Movable) at X 6/12/18/24,
  Y -2.2, Z 20, rotation (pitch 20, yaw -90) - a pure Y tilt would lean them sideways, this one leans the top to the
  front when down and 20° back when up with the default flip (+40 around local Y); `Label1..4` (TextRender 2.5, white,
  centred, no shadow) at Y -1, Z 27, yaw 90; MinigameCamera (15, 36, 20) yaw -90 FOV 70; MinigameLight 8 cd, warm
  (255, 235, 200), shadows on. Class defaults: Use Switch Minigame on, Solution Order 3, 1, 4, 2; no sounds (the
  project has none). `/Game/Blueprints/Item/Notes/DA_Note_FuseBox` ("Breaker panel", 3 - 1 - 4 - 2).
  `Lvl_StalkerTest`: `FuseBox_B` (1550, 21, 110) on room B's south wall, Powered = false (no trip trigger in the
  level), `Note_FuseBox` (`BP_Note`, (1350, 35, 0.5), yaw 15, on the floor 2 m away). `Lvl_FirstPerson` has another
  placed `BP_FuseBox` (powered); it now also uses the minigame through the class defaults.
  Fix 1 (Dec 14 2026, user's PIE test: white flash on entering after the dark, then it normalised = eye adaptation):
  `MinigameLight` fades in over `MinigameLightFadeTime` 1 s (smoothstep, from its BP intensity cached in
  `PostInitializeComponents`; restored on exit), and `MinigameCamera` post process overrides Auto Exposure
  **Speed Up** = 10 (engine default 3). C++ only.
  Fix 2 (Dec 14 2026, user: the hint covered the switches): the hint goes to the new HUD event
  `Control Hint Changed(bShowHint, HintText)` (`UHorrorHUDWidget::ShowControlHint` / `HideControlHint`) instead of the
  scene text; editor step `Docs/FuseBox_Hint_Fix.md` (TextBlock `ControlHintText` bottom centre, 12 px up, below the
  subtitles). Fixes 1-2 waiting for build + Rider step + PIE test.
- Test meshes: `SourceArt/Power/` (glTF, meters, generated by `make_power.py`; `preview.png`).
  Pairs share an origin, so the second mesh sits at relative 0 and turns on its own pivot:
  `SM_LightSwitch_Plate` + `SM_LightSwitch_Rocker` (origin = rocker pivot; tilt ±10° for on / off);
  `SM_Lamp_Pendant` + `SM_Lamp_Bulb` (origin = ceiling mount; bulb centre 69 cm below; bulb is its
  own mesh so it can skip shadows, the point light sits inside it); `SM_FuseBox_Body` +
  `SM_FuseBox_Door` (origin = door hinge axis at the box bottom; door swings around Z).
  Wall pieces: back to the wall, front faces glTF +Z.
- Bulb material (spec `Docs/M_Bulb.md`): `/Game/Blueprints/Graphics/Models/SM_Lamp_Bulb/Materials/M_Bulb`
  (`GlassColor`, `Roughness`, emissive = `EmissiveColor` × `EmissiveStrength` 15 = "fully on") on
  `SM_Lamp_Bulb`'s glass slot. `BP_Lamp` (`/Game/Blueprints/InteractablePlace/`): root pendant mesh,
  `Bulb` (Cast Shadow off), `PointLight` at Z -69 (Movable), `Lamp` (Circuit `Power.House`).

- `AHidingSpot` (`: AInteractiveObject`, Blueprintable, ticks while occupied or doors swing) — components
  `Root`, `SpotMesh`, optional `DoorA` / `DoorB` (swing `DoorAOpenAngle` / `DoorBOpenAngle` around their
  own Z, smoothstep, closed = editor rotation cached in `PostInitializeComponents`), `HideCamera` (rest pose
  = editor transform), `EntryPoint` (optional waypoint, location only; at the origin = none), `PeekPoint`
  (location only), `ExitPoint` (arrow on the floor). Peek / lean (Dec 10 2026, tested after the Blueprint tuning): look
  limits blend to `PeekYawLimit` 80 / `PeekPitchLimit` 40 with PeekAlpha (`GetYawLimit` / `GetPitchLimit`
  return the blended value, so `UHidingComponent` clamps to it); `GetLeanSide` = LookYaw / max limit (-1..1);
  the peek target = PeekPoint + rest-view right × lean × `PeekSideShift` 12 cm (the reach sweep goes to it);
  the door on the lean side (`DoorASide` / `DoorBSide` from the doors' bounds vs the rest camera, cached in
  `PostInitializeComponents`) opens `PeekLookDoorAngle` 35° more, on top of `PeekDoorAngle` (now 15);
  `GetPeekExposure` = min(PeekAlpha, PeekReach) × lerp(`PeekExposure` 0.35, `LeanExposure` 0.8, |lean|).
  The stalker sees a peeking face (`CheckPeekSight`): range SightRange × visibility × exposure, its cone, the
  hide camera facing it (75°), Visibility line ignoring the spot actor; awareness builds slower by exposure;
  ≥ InvestigateAwareness → `CheckHidingSpot(spot, false)`, 1 → `CheckHidingSpot(spot, true)` (no chase while
  it goes for a known spot). Debug text `SEES PEEK`. AI API: `BeginInspect(DoorAlpha)` (doors to alpha at
  1.5 /s and held), `EndInspect` (shut at 2 /s), `OpenWide` (8 /s; `Opened Wide` BP event), `Inspected(bStarted)`
  BP event, `IsPlayerInside` (Entering / Inside), `GetOccupant`, `GetInspectLocation` (= ExitPoint); the
  door swing speed is `DoorSwingSpeed` (3 /s for enter / exit). Camera flights instead of view-target blends (a blend
  is a straight line and cut through the bed; fix Dec 9 2026): phases Empty / Entering / Inside / Exiting;
  `NotifyEntered(Hider, FromView)` puts HideCamera at the player's view (PCM camera pose) and the hider
  switches the view target with 0 blend, then `BeginFlight(From, To, Duration, bOutsideIsStart)` /
  `UpdateFlight` move it along a sampled path at even speed (SmoothStep over `EnterTime`, slerped rotation,
  no roll): outside view ↔ EntryPoint is a quadratic curve with the control point = the outside view moved
  down to EntryPoint's height (crouch down then crawl in / crawl out then stand up - a two-leg straight path
  still cut across the bed on the way out, Dec 9 2026), EntryPoint ↔ hiding camera is straight. Console
  `Horror.Hiding.DebugPath 1` draws the path for 5 s (cyan; yellow sphere = the entry point used). In testing the
  placed bed still flew straight, i.e. its EntryPoint was at the origin, so an unplaced EntryPoint now means an
  automatic one: `AutoEntryFraction` 0.55 of the way from the hiding camera to ExitPoint, at the camera's height
  (`GetEntryLocation`); `bCurvedFlight` (default true) can turn the curve off. Camera rest / peek math goes
  through `HideCamera`'s attach parent (`GetCameraParentTransform`, `GetPeekLocationInCameraSpace`) instead of
  assuming `Root` and call
  `Hider->OnSpotEntered()`; `NotifyExited(ToView)` flies from the current camera pose back through
  EntryPoint into the pawn camera at ExitPoint (exit facing), then `Hider->OnSpotExited()` (view target
  back to the pawn, 0 blend). Look / peek only in `Inside`; `ForceEmpty` on the hider's EndPlay. Editor
  values for EntryPoint: `Docs/Hiding_EntryPoint.md`. E → `PerformInteract`
  → pawn's `UHidingComponent::EnterSpot`. `NotifyEntered` / `NotifyExited`: reset look / peek, sounds,
  noise `EnterNoiseLoudness` 0.25 (tag `Hiding`), doors open then shut (`DoorCloseDelay`), BP
  `Occupied Changed`. `SetLook(Yaw, Pitch)` clamped to `YawLimit` / `PitchLimit`; camera world rotation =
  rest view (`GetRestViewRotation`) + look (no roll); `SetPeeking` lerps the camera to PeekPoint
  (`PeekSpeed`), but only as far as a sphere sweep of `PeekClearance` 12 cm (Visibility, the spot's own
  `SpotMesh` ignored - its hull wraps the camera; line trace fallback when the sweep starts penetrating)
  allows, so the camera never pokes into the doors (near clip 10 cm; the camera has no per-camera
  perspective near clip in 5.8). Peeking also cracks the doors open by `PeekDoorAngle` 10° × peek alpha in
  their opening direction (fix after testing, Dec 9 2026). `IsInteractionAvailable` = not occupied. `GetExitTransform` (yaw only). Test meshes
  `SourceArt/Hiding/` (`make_hiding.py`): wardrobe body (origin = DoorA hinge) + DoorA + DoorB (own origin =
  its hinge, 1 m along the width), 1.5 cm slit; bed (origin floor centre, 30 cm under the frame). Editor
  spec `Docs/Hiding_Setup.md`.

**Game core — AI (`AI/`)** — the scripted stalker (phase 6; written Dec 9 2026, built and tested in PIE Dec 10 2026)

- `AStalkerCharacter` (`ACharacter`, Blueprintable) — settings + script API; `AIControllerClass` =
  `AStalkerAIController`, `AutoPossessAI` PlacedInWorldOrSpawned; turning by controller desired rotation
  (`bOrientRotationToMovement` off), `BaseEyeHeight` 72, mesh at (0, 0, −88) yaw −90 (UE5 mannequin).
  Commands (BP, all forward to the controller, spawning it if needed): `Activate`, `Deactivate(bHide)`
  (hidden = no collision + `DisableMovement`, via `SetPresent`), `AppearAt(Loc, Rot, bActivate)`,
  `FollowRoute(Route, bStartAtNearest)`, `GoTo(Loc, Pace Walk/Hurry/Run, bIgnorePlayer)` → `OnArrived`,
  `Investigate(Loc)`, `SearchArea(Center, Radius, Duration)`, `CheckHidingSpot(Spot, bKnowsPlayerInside)`,
  `StartChase`, `LeaveTo(Loc, bHideOnArrival)` → `OnArrived`, `StandStill`; queries `GetStalkerState`,
  `CanSeePlayer`, `GetAwareness`. Delegates `OnStateChanged(New, Old)`, `OnPlayerSpotted`, `OnPlayerLost`,
  `OnArrived`, `OnRouteFinished`, `OnHidingSpotChecked(Spot, bFound)`, `OnCaughtPlayer`; BP events
  `State Changed`, `Inspecting Hiding Spot`, `Caught Player`, `Door Blocked`, `Heard Noise`. Defaults:
  speeds Walk 120 / Hurry 230 / Chase 370 (player walk 150, sprint 400); sight 1600 cm, half angle 55°,
  `CloseSenseRadius` 150 (all round), `InstantNoticeDistance` 350, notice time 0.4..2.2 s by distance,
  crouch × 0.6 range and ÷ 0.6 speed, `InvestigateAwareness` 0.4, decay 0.25/s; hearing 1800 × loudness,
  × 0.5 through walls; search radius 800, 20 s after a chase / 8 s after a noise, `LookAroundTime` 2.5,
  `HidingSpotCheckChance` 0.35, `HeardHidingCheckChance` 0.75; `WitnessTime` 1 s, `FindChance` 0.7,
  `FindChanceHoldingBreath` 0.2, `InspectDoorAlpha` 0.35, `InspectTime` 1.8; `CatchRange` 120, `HeadSocket`
  `head`, jumpscare sound (2D) / shake (Impact) / `CatchFear` 1, `bGameOverOnCatch`, `GameOverDelay` 1.2,
  `GameOverText`, `ChaseStartSound`, `ChaseMusic` (own chase loop for the threat music), `PostLoadGraceTime` 3 s.
  Saved (Dec 12 2026): implements `ISaveKitSaveable` - policy `bSaveTransform` + `bRespawn` (runtime-spawned
  ones are spawned again; placed ones go by name; destroyed placed ones stay destroyed - SaveKit's own tracking).
  `UPROPERTY(SaveGame) FStalkerSaveState SaveState` (struct in StalkerCharacter.h, every member SaveGame: bValid,
  bPresent, State, Route (object path), RouteIndex / PreviousRouteIndex / RouteDirection, MoveGoal, MovePace,
  bScriptIgnoresPlayer, bHideOnArrival) filled in `OnPreSave` (`AStalkerAIController::CaptureSaveState` + `!IsHidden()`);
  `Intelligence` and `bAffectedByDifficulty` are SaveGame too. `OnPostRestore`: `ApplyIntelligencePreset`, then
  `RestoreSaveState` - or `bPendingRestore` when there is no controller yet (`OnPossess` → `ConsumePendingRestore`
  → restore instead of the start behaviour). Restore = calm down: Dormant stays, ScriptedMove → GoTo(goal, pace,
  ignore), Leaving → LeaveTo(goal, hide), Idle → StandStill, everything else (patrol, investigate, chase, search,
  check, catching) → the saved route from the saved point (else StandStill); awareness reset;
  `SenseGraceEndTime` = now + PostLoadGraceTime (`HasSenses()` false until then - no sight, no hearing).
  Sounds: default subobject `Sounds` (`UStalkerSoundComponent`); `NotifyStateChanged` → `Sounds->HandleStateChanged`
  and, on Chase, `UHorrorThreatMusicSubsystem::NotifyChaseStarted`; BeginPlay / EndPlay (un)register with the
  threat music.
  Intelligence (Dec 10 2026, tested): `Intelligence` (`EStalkerIntelligence`: None (default) /
  SuperStupid / Stupid / Normal / Smart / Genius) — a preset table in `StalkerCharacter.cpp`
  (`IntelligencePresets`) writes the sight (range, half angle, notice times, crouch scale,
  InvestigateAwareness, decay, DarkVisibility, BeamNoticeScale, bNoticesLightSpots, LightSpotNoticeTime),
  hearing (range, wall scale), search (radius, times, spot check chances) and hiding-spot (WitnessTime, find
  chances) settings in `BeginPlay` and in `PostEditChangeProperty` when picked (Details show the values);
  Normal = the C++ defaults; None changes nothing. `SetIntelligence` (BP, applies now), `GetIntelligence`.
  Movement / catch / sound settings are never part of a preset. Debug text shows the effective intelligence.
  Difficulty (Dec 11 2026): the presets are applied from `GetEffectiveIntelligence()` =
  `GetIntelligenceForDifficulty(Intelligence, difficulty)` (static BP pure: Easy -1, Hard +1, clamped
  SuperStupid..Genius, None stays None) unless `bAffectedByDifficulty` is off; outside a game (Details panel)
  the difficulty is Normal. BeginPlay binds `UHorrorDifficultySubsystem::OnDifficultyChanged` →
  `HandleDifficultyChanged` → re-apply (unbound in EndPlay). Spawning: static BP `SpawnStalker(ctx,
  StalkerClass, Location (floor point, projected to NavMesh with extent 100/100/250), Rotation (yaw only), Route,
  bStartActive)` / `SpawnStalkerAt(ctx, StalkerClass, SpawnPoint, Route, bStartActive)` (DeterminesOutputType):
  `SpawnActorDeferred` (AdjustIfPossibleButAlwaysSpawn) at floor + CDO capsule half height + 2, sets
  `StartRoute` / `bStartActive` before `FinishSpawning` (the controller's OnPossess reads them). Spawned stalkers
  are saved since Dec 12 2026 (SaveKit respawn).
- `StalkerSoundComponent.h` (Dec 12 2026) — `UStalkerSoundComponent` ("Sounds" on the stalker): mood from the state
  (`EStalkerSoundMood` Silent = Dormant or actor hidden, Calm, Alert = Investigate / Search / CheckHidingSpot, Chase =
  Chase / Catching). Footsteps: every `FootstepStride` 70 cm of 2D speed (< 20 cm/s = standing), at the capsule
  bottom, × `ChaseFootstepVolumeScale` 1.4 in a chase, pitch ±5 %. Breathing: looping asset via
  `SpawnSoundAttached` (no auto destroy, kept) at `HeadHeight` 70, volume blends (`BreathingBlendTime` 1 s) to
  Calm 0.4 / Alert 0.7 / Chase 1.0, stopped at 0. Voices: `CalmVoices` / `AlertVoices` / `ChaseVoices`, random
  (not the same twice) every `Calm/Alert/ChaseVoiceInterval` (10-25 / 4-9 / 2.5-5 s; getting worked up → next one
  within 1 s), `PlayVoiceNow()` (BP). `Attenuation` overrides the assets' attenuation. Not AI noise.
- `HorrorThreatMusic.h` (Dec 12 2026) — `UHorrorThreatMusicSubsystem` (world, Game / PIE; timer 0.2 s from
  OnWorldBeginPlay): stalkers register; tension loop while a present stalker in Investigate / Search /
  CheckHidingSpot is within `TensionRange` of the player and no chase music plays; chase loop while any chases
  (first chaser's `ChaseMusic` or the settings' `ChaseMusic`), kept `ChaseLingerTime` after the last chaser
  stops, then fades; any Catching → both fade in 0.3 s; `ChaseSting` (2D, not UI sound) on NotifyChaseStarted
  unless the chase music already plays. Loops: `CreateSound2D` (no auto destroy, kept) + FadeIn / FadeOut(t, 0)
  (stops; `bIsUISound` set false after CreateSound2D - it makes UI sounds that ignore the pause).
  `SetThreatMusicEnabled` (BP), `IsChaseMusicPlaying`, `IsTensionMusicPlaying`. Settings in
  `UHorrorProjectSettings` category Threat Music: TensionMusic, ChaseMusic, ChaseSting (soft, loaded on use),
  TensionRange 2000, TensionFadeIn 2 / Out 3, ChaseFadeIn 0.3, ChaseLingerTime 4, ChaseFadeOut 3. Editor spec
  `Docs/Stalker_Audio_Setup.md` (ATT_Stalker with occlusion, asset roles, loops, classes).
- `AStalkerAIController` (`AAIController`) — C++ state machine (`EStalkerState`: Dormant, Idle, Patrol,
  ScriptedMove, Investigate, Chase, Search, CheckHidingSpot, Catching, Leaving), no StateTree / perception
  component. Moves with `MoveToLocation(..., bProjectDestinationToNavigation, bCanStrafe false)` /
  `MoveToActor` (only while it sees the player); arrival via `OnMoveCompleted` (interrupted results
  ignored), polled per state; stuck = < 25 cm in 2.5 s → failed. Doors: every 0.15 s a 20 cm sphere sweep
  (Visibility) 110 cm ahead; a shut / ajar door → `OpenTo(1, -1 or ChaseDoorOpenTime, self)` + `PauseMove`
  0.5 s (0.15 chasing); bolted (or key-locked without `bCanOpenLockedDoors`) → `ADoorActor::Rattle` (1×,
  3× chasing) + `Door Blocked`, then the move fails. Its own doors' noises are ignored for 2.5 s.
  Senses every 0.1 s (not Dormant / Catching / Leaving / `GoTo` with bIgnorePlayer): sight = range + cone
  (actor forward) + Visibility line to the player's view location or actor location (player + attached
  actors ignored); a hidden player (`UHidingComponent::IsHidden`) is never seen. Light (written Dec 10
  2026, tested in PIE the same day incl. the light-spot reaction; `bUseLightLevel`): `PlayerLightLevel` = `UHorrorLightLibrary::GetPlayerLightLevel`,
  raised to `CarriedLightLevel` 0.75 while the player holds a switched-on `ALightItem`; `PlayerVisibility`
  = lerp(`DarkVisibility` 0.3, 1, level) scales the sight range and InstantNoticeDistance and divides the
  notice time; the flashlight's spot cone reaching its eyes or body (within `BeamSightRange` 2500 - not
  limited by the light's attenuation radius: a light pointed at you is seen from far - unblocked) =
  `bInPlayerBeam`: view cone ignored, range at least BeamSightRange, notice time × `BeamNoticeScale` 0.35,
  instant notice × 1.5, awareness at least `InvestigateAwareness` at once (it turns and comes; fix Dec 10
  2026 - it used to need facing the player and the beam's attenuation radius).
  `bNoticesLightSpots` (on; the "smart" switch): the beam's landing point (Visibility trace along the
  spot direction up to its AttenuationRadius, not on the stalker) seen by it - within `LightSpotSightRange`
  2000, in its view cone, unblocked, light level there ≤ `LightSpotMaxLightLevel` 0.5 - for
  `LightSpotNoticeTime` 0.8 s (timer decays when not seen) → `Noticed Light (Location)` BP event +
  `Investigate(spot)` (from Idle / Patrol / Search / ScriptedMove, or a non-sight Investigate older than 3 s
  and 3 m away). Debug: yellow → orange sphere + line to the spot. Awareness 1 → Chase;
  ≥ 0.4 while seen → Investigate the spot, staring. Hearing: binds `UHorrorNoiseSubsystem::OnNoise`.
  `Gasp` → `CheckHidingSpot(player's spot, true)`; `Hiding` noise → investigate that spot's front, then
  check it with `HeardHidingCheckChance`; in a chase, noises out of sight move `LastKnownLocation`.
  Witness: the player hides ≤ `WitnessTime` after being seen (while chasing or aware ≥ 0.4) → straight
  to that spot, catch. Chase: out of sight → runs to `LastKnownLocation`, then Search. Search: random
  reachable points (`GetRandomReachablePointInRadius`) with look-arounds, or the nearest unchecked
  `AHidingSpot` in the area. Spot check: walk to `GetInspectLocation` (ExitPoint), face the camera,
  `BeginInspect(InspectDoorAlpha)`, after `InspectTime` roll the find chance (1 if it knows) →
  catch, else `EndInspect`. Catch: `LockControls`, hidden → `OpenWide` + `UHidingComponent::SetCaught(head)`,
  else `ForceLookAtComponent(mesh, HeadSocket)`; sound / shake / fear, `Caught Player`, after
  `GameOverDelay` → `UHorrorGameFlowLibrary::GameOver`. Debug: console `Horror.Stalker.Debug 1`
  (cone, state + awareness, goal line, last known location, search circle, route).
- `AStalkerRoute` — `Waypoints` (`FStalkerWaypoint`: `Location` with `MakeEditWidget`, relative;
  `WaitTime`; `bLookAround`), `Mode` Loop / PingPong / Once / Random (any other point, not the previous
  one with 3+ points); randomness: `ReverseChance` 0.15 (Loop / PingPong turn around at a point),
  `WaitTimeVariance` 0.4 (wait × 1 ± v), `RandomPauseChance` 0.2 (stop + look around
  `RandomPauseMin` 1.5 .. `RandomPauseMax` 4 s at points without a wait); the controller tracks
  `PreviousRouteIndex`. Editor billboard. Editor spec
  `Docs/Stalker_Setup.md`.

**Game core — NPCs (`AI/`, Dec 13 2026, editor setup per `Docs/NPC_Setup.md`, tested in PIE by the user Dec 13 2026: all working as planned)**

- `HorrorNPCTypes.h` — `EHorrorNPCState` (Idle, Route, GoTo, Leaving, Talking), `EHorrorNPCAttention` (Normal,
  Stare, Ignore), `EHorrorNPCUnseenAction` (None, Vanish, Appear), `FHorrorNPCLine` (Text, Voice 3D, Duration),
  `FHorrorNPCDialogue` (Dialogue, RequiredStoryTags, BlockedByStoryTags, bFirstTalkOnly), `FHorrorNPCSaveState`.
  Pace reuses `EStalkerPace`, routes reuse `AStalkerRoute`.
- `AHorrorNPC` (`ACharacter`, Blueprintable, `IInteractableInterface` + `ISaveKitSaveable` in C++) — mesh -88 / yaw -90,
  eye height 72, capsule blocks Visibility, `bUseControllerDesiredRotation` (rate 220). Components `Dialogue`
  (`UDialogueComponent`; `SpeakerName` filled from `NPCName` when empty) and `Watchable` (`UWatchableComponent`).
  Script API: GoTo, FollowRoute, StandStill, LeaveTo (+hide), AppearAt, SetPresent (hidden = no collision, movement
  off), SetAttention, TurnToward, TurnAwayFromPlayer, LookAt (head), ClearScriptLook (move commands clear it),
  SayLine, StartTalk, SetTalkEnabled, VanishWhenUnseen, AppearWhenUnseen (also needs the target point out of view,
  `UHorrorVisionLibrary::GetLocationWatchState`), CancelUnseenAction (after `UnseenDelay` 0.3 s out of view).
  Tick every 0.1 s (`UpdateUnseenAction`, `UpdateAttention`): `bPlayerNear` = within `NoticeDistance` 450 + Visibility
  line of sight; Normal = glances (`LookAtPlayerTime` 2..5 / `LookAwayTime` 1.5..4 s), body turns to the player
  during a glance when standing and the player is beyond `BodyTurnAngle` 60; Stare = head always, body when
  standing (`bStareTurnsBody`); Ignore = nothing. Facing goes to the controller (`SetFacing`); script facing wins.
  `GetHeadLookTarget` (script head point > talk / glance → player view location; false beyond `HeadLookMaxAngle` 75).
  Barks: `NoticeBarks` (chance `NoticeBarkChance`) on noticing, `StareBarks` after `StareBarkTime` of the
  Watchable's look time within NoticeDistance; `BarkCooldown` 20, never the same text twice in a row, not while
  talking / in any conversation. `SayLine` → `UMonologueComponent::PlayLines` IfSilent with `Speaker` = NPCName
  (subtitle; duration from the voice) + `SpawnSoundAttached` at `Dialogue->LookAtSocket`. Talk: interface
  OnInteract → `StartTalk` (`CanTalkNow` = talk enabled, not talking, present) → `PickDialogue` (first fitting
  `Dialogues` entry, else the component's asset cached in BeginPlay) → controller `BeginTalk` →
  `UHorrorConversationComponent::StartConversation`, bound to `OnConversationEnded` → `TalkCount`++, controller
  `EndTalk`, quest `Event.NPC.Talked` (context `NPCTag`), `Talk Ended`. Outline: mesh custom depth
  (`HighlightStencilValue` 1). Save: policy transform + respawn; `SaveState` (controller state, Talking saved as the
  state before it), `TalkCount`, `Attention`, `bTalkEnabled`, unseen action + target; restore before possession →
  `bPendingRestore`. BP events Arrived, Route Finished, Player Noticed, Talk Started / Ended, Barked (SaidLine),
  Vanished, Appeared, Door Blocked; dispatchers OnArrived, OnRouteFinished, OnTalkEnded, OnVanished.
- `AHorrorNPCController` (`AAIController`) — movement copied from the stalker (MoveToLocation, stuck 2.5 s, door
  sweep every 0.15 s: opens closed doors with `OpenTo`, locked / bolted / `bOpensDoors` off → rattle, move fails,
  `Door Blocked`), routes like the stalker (waits, random pauses, glances ±80°). Facing only while standing (Idle,
  Talking, route wait): talk partner > `SetFacing` actor > point > glance; walking clears the Gameplay focus.
  `BeginTalk` remembers the state (route wait keeps running), `EndTalk` resumes it.
- `UHorrorNPCAnimInstance` — `LookAtLocation` (world, VInterpTo `LookFollowSpeed` 6), `LookAtAlpha`
  (FInterpConstantTo `LookBlendSpeed` 3), `Speed`. ABP: copy of `ABP_Unarmed` reparented, Look At node on `head`.
- `UInteractionComponent` focuses an `AHorrorNPC` only when `CanTalkNow()`.
- Editor setup (Dec 13 2026, compiled + saved, tested in PIE the same day):
  - `/Game/Blueprints/AI/ABP_NPC`: copy of `ABP_Unarmed` reparented to `HorrorNPCAnimInstance`. AnimGraph:
    foot IK ControlRig → Local To Component → Look At (`head`, location ← `LookAtLocation`, alpha ← `LookAtAlpha`,
    axis (0, 1, 0) local, look-up axis off, clamp 75, Sinusoidal 0.2) → Component To Local → Output. Added with the
    AnimBlueprint DSL tool. With no target bone, Look At Location is world space (engine `FBoneSocketTarget`).
  - `/Game/Dialogue/DLG_NPC_Again`: "Oh. You again." → "It's getting late. You should go home." (end). Built by
    putting generated graph node text on the clipboard (`unreal.SystemLibrary.clipboard_copy`), opening the asset
    editor and sending Ctrl+A / Delete / Ctrl+V to its graph panel (WidgetExecutor); the editor compiles it.
    The compiled `Nodes` / `StartingNodes` are read-only for Python and ObjectToolset.
  - `/Game/Blueprints/AI/BP_NPC_Test` (parent `HorrorNPC`): `SKM_Manny_Simple` + `ABP_NPC`, no material override,
    C++ transform / capsule; NPC Name "Neighbour"; notice barks "Evening." / "Oh... hi." (0.7), stare barks
    "Can I help you?" / "Why are you staring at me?" (2.5 s), cooldown 10; Talk Text "Talk", Dialogues = [`DLG_Test`,
    First Talk Only]; Dialogue component `DLG_NPC_Again`, socket `head`. Talk Ended: talk count 2 → Stare; 3 → Ignore,
    Turn Away From Player, Set Talk Enabled false, Vanish When Unseen.
  - `Lvl_StalkerTest` room S: `NPCRoute` (`AStalkerRoute` at (120, 150, 0), PingPong, points (0, 0) / (400, 0) wait 4
    + look around / (400, 230), all on the NavMesh) and `NPC_Test` (`BP_NPC_Test` at (120, 150, 90), yaw 0, Start Route
    = NPCRoute). Room S has no lamp (`Lamp_S_Corner` from the light test is not in the level), only the night ambient.

**Game core — phone (`Phone/`, written Dec 13 2026; editor setup per `Docs/Phone_Setup.md` + `Phone_Fix_1`..`5` the same day; step 1 tested by the user Dec 13 2026)**

Step 1 of the phone: model, TAB raise / lower, home screen with apps, Flashlight app. Step 2: Messages. Step 3: Camera +
Gallery (tested, Camera Fix 1 confirmed Dec 14 2026). Step 4 (tested by the user Dec 14 2026, with Phone Calls Fix 1):
Journal app next to J, incoming calls through the dialogue system.

- Source art `SourceArt/Phone/` (generated by `SourceArt/Phone/Generator/gen_phone.py` / `gen_tex.py`, no logo):
  `SM_Phone.obj` written in Unreal's frame (Z up, cm: 7.2 × 14.2 × 0.81, screen faces -X, width on Y, pivot in the
  body's centre; slots Body / Front / Screen / Details; screen glass 6.34 × 11.27 at X = -0.405, Z centre 0.15; LED
  on the back at (0.435, 0, 4.35)), `T_Phone_Wallpaper` (720 × 1280 low-poly), `T_App_Flashlight / Journal /
  Messages / Phone` (256²).
- `EHorrorPhoneMode` (`HorrorPhoneTypes.h`): Stowed / Using (UI has the input) / Torch (held low as a flashlight).
- `AHorrorPhone` (abstract, **child of `AFlashlightItem`**, so the LED, battery drain, low-battery flicker and the
  stalker's carried-light detection (`GetCarriedLight` scans actors attached to the pawn) come for free). Not an
  inventory item: spawned by the phone component, root `Mesh` (NoCollision, no shadow), `Screen` (`UWidgetComponent`,
  world space, 540 × 960, scale 0.01174, at (-0.43, 0, 0.15), yaw 180 because a widget faces +X), `Grip` (scene
  component = where `hand_r` goes when the arms have no hand socket, default (3, 4, -5)), LED (the inherited spot) at (0.6, 0, 4.35).
  BeginPlay sets Mesh and Screen to `EFirstPersonPrimitiveType::FirstPerson` (UWidgetComponent's proxy honours it:
  `FDynamicMeshBuilderSettings::bIsFirstPerson`). `TurnOn` refuses an empty battery; `TurnOff` re-exposed as public
  (AFlashlightItem declares it protected); `SetBatteryLevel`; `GetScreenWidget`; save policy `bExcludeFromSave`.
  `BatteryLifeSeconds` 600. `ScreenBrightness` 1 (`SetScreenBrightness` = the Screen's tint). `HandFingerDirection`
  (0, -0.7, 0.7) / `HandPalmDirection` (-1, 0, 0) in the Grip's space (only used without the hand socket).
- `UHorrorPhoneComponent` on `AHorrorMainPlayerController` (**`Phone`**, `GetPhone()`), ticks:
  - `EnsurePhone`: spawns `PhoneClass` (component override, else `UHorrorProjectSettings::PhoneClass`, soft class)
    once, owner = pawn, attached to the pawn's first person camera (`SnapToTargetNotIncludingScale`), re-attached
    when the pawn changes; no pawn / camera → snapped stowed.
  - Input from the pawn: `PhonePressed` (Stowed → `RaisePhone` at once and the press is consumed; otherwise starts a
    hold timer), `PhoneReleased` (Using → Torch if the LED is on, else Stowed; Torch → Using; nothing after a consumed
    press), hold ≥ `HoldToStowTime` 0.4 s → `StowPhone` (always LED off). `Navigate(FVector2D)` acts once per new
    direction (X ±1 = next / previous, Y ±1 = a row up / down by `HomeColumns` 3; clamped, no wrap); `Select`; `Back`
    (app's `HandleBack`, else `CloseApp`, at home = leave like TAB).
  - Procedural motion: `RaiseAlpha` / `TorchAlpha` move linearly (`RaiseTime` 0.35, `PoseChangeTime` 0.3), eased with
    `InterpEaseInOut` exp 2; relative transform = Blend(`StowedPose`, Blend(`UsePose`, `TorchPose`, torch), raise)
    + `IdleSway` (0.15 cm sine). Defaults: Use (34, 2, -8) pitch -8; Torch (32, 12, -15) (-4, -6, 0);
    Stowed (18, 14, -42) (40, 10, -25). `GetHandIKAlpha` = SmoothStep(0, 0.1, raise). Hidden when fully stowed.
  - The poses are wishes, fitted to the right arm every tick (`FitPoseToArm`, fix 4): reads `upperarm_r` /
    `lowerarm_r` / `hand_r` of the first person mesh (last frame's bones; the shoulder doesn't move with the IK).
    1) `MaxReach` 0.88: wrist further from the shoulder than 88% of the arm → the phone slides along the view ray
    towards the camera (same screen spot), at most to `MinPullRatio` 0.7. 2) The forearm is solved like the Two Bone
    IK (elbow in the plane of shoulder, wrist and `ElbowTargetOffset` (0, 35, -45), camera space); a hand bent more
    than `MaxWristBend` 30° from it → the phone tilts about the wrist. Result = `HeldPose` (camera relative).
  - Hand socket (fix 5): `HandSocket` (default `PhoneSocket`). When the first person mesh has it, the phone is attached
    to it while out (relative identity, always in the hand) and the hand target = socket-in-hand inverse × `HeldPose`
    × view, with an exact rotation. Without it the phone sits on the camera at `HeldPose` and the hand goes to the
    Grip (rotation from the finger / palm directions). `GetHandTarget(OutHand, OutElbowTarget, bOutExactRotation)`
    uses the camera location + the pawn's **view rotation** (the camera turns to it only in the camera update, after
    the animation).
  - Tick order: `TG_PrePhysics`, after the owner controller (`AddTickPrerequisiteActor`); every skeletal mesh of the
    pawn ticks after this component and the controller (`OrderPawnMeshes`, redone on pawn change, undone in EndPlay).
  - Auto-stow (polled): phone unavailable, no pawn, Game Over, `IsMoveInputIgnored` (scenes), hiding busy,
    inspecting / reading, interaction blocked by someone else, journal open, in a conversation.
  - While out: the right hand's item (or two-handed item) is hidden every frame (the inventory may re-show it) and
    an `ALightItem` there is switched off; when fully stowed it is shown again (and its light restored) only if still
    equipped in the right hand. While Using: `SetInteractionBlocked(true)` (its own block is ignored by the
    auto-stow check).
  - Apps: `Apps` (Instanced `UHorrorPhoneApp` list; empty → a `UHorrorPhoneApp_Flashlight` is added in BeginPlay;
    `InitApp` on all). `OpenApp(AppId)`, `CloseApp`, `GetVisibleApps`, `FindApp`, `RefreshHomeScreen`.
  - Widget sync: finds `UHorrorPhoneWidget` on the Screen (`GetUserWidgetObject`) whenever it changes and pushes
    everything (ShowHome, AppOpened, FlashlightChanged, BatteryChanged, ClockChanged, ModeChanged); then only
    changes (LED, battery whole %, low flag).
  - Scripting: `RaisePhone`, `StowPhone`, `SetFlashlightOn` / `ToggleFlashlight`, `SetPhoneAvailable`,
    `SetClockText` (running clock since the phone polish, see below), `SetBatteryLevel`, `OnModeChanged`. Sounds (optional, 2D): Raise, Stow,
    Navigate, Select, Back.
  - Save (ISaveKitSaveable, with the controller's `Player` record): `bPhoneAvailable`, `BatteryLevel` (synced from
    the phone every tick and in `OnPreSave`), `ClockMinutes` / `bClockRunning` / `ClockOverride` (`ClockText` is now
    Transient, built from them). `OnSaveDataLoaded` → snapped stowed, battery applied.
  - Console `Horror.Phone.Debug 1`: hand target axes (6 cm) and `hand_r` axes (3 cm), foreground; on-screen lines:
    hand-to-target distance (socket / Grip mode), shoulder in camera space, arm length, reach %, pull %, wrist bend;
    without the socket also the cyan "same hold as a hand_r socket" values.
- `UHorrorPhoneApp` (Abstract, Blueprintable, EditInlineNew, DefaultToInstanced): `AppId`, `DisplayName`, `Icon`
  (soft), `bVisible` / `SetAppVisible`; BlueprintNativeEvents `OnOpened`, `OnClosed`, `HandleNavigate(FIntPoint)`,
  `HandleSelect`, `HandleBack` (bool = used); `GetPhoneComponent`, `GetPhone`; `GetWorld` via the owner (null on the
  CDO). `UHorrorPhoneApp_Flashlight` (AppId `Flashlight`): Select toggles the LED, `bToggleOnOpen` option.
- `UHorrorPhoneWidget` (abstract UUserWidget, draws only): events `ShowHome(Apps, SelectedIndex, Columns)`,
  `SelectionChanged`, `AppOpened`, `AppClosed`, `FlashlightChanged`, `BatteryChanged(Percent, bLow)`,
  `ClockChanged`, `ModeChanged`; `GetPhoneComponent`.
- Pawn (`AHorrorPlayerPawn`): `PhoneAction` (TAB, Started / Completed / Canceled) and `PhoneNavigateAction` (Axis2D,
  Triggered / Completed / Canceled), both optional. UI open: `DoAim` ignored, `DoMove` input × `UseMoveScale` 0.6
  and MaxWalkSpeed capped to WalkSpeed, `DoStartSprint` ignored, Q zoom ignored, E / LMB = `Select`, RMB / Esc =
  `Back`. Torch: RMB toggles the phone LED. `DropHeldItem` refused while the phone is out.
- Anim (`UHorrorPlayerAnimInstance`): `UpdatePhone` each update reads pawn → controller → phone component
  `GetHandTarget`: `PhoneIKAlpha`, `PhoneHandLocation`, `PhoneHandRotation` (socket mode: the target's rotation;
  Grip mode: `MakeFromXZ(finger, palm)` × inverse of `HandBoneFrame`, the hand bone's frame read once from the
  reference pose of `hand_r` / `middle_01_r` / `index_01_r` / `pinky_01_r`), `PhoneElbowTarget`, `bPhoneInHand`. The item's right-hand pose is kept in `ItemRightHandPose`;
  `RightHandHoldPose` = `PhoneHoldPose` while the phone is in the hand. `ABP_HorrorPlayer` gets Two Bone IK
  (`hand_r`, world-space effector / joint target) + Transform (Modify) Bone (`hand_r` rotation Replace, world space),
  both alpha `PhoneIKAlpha` (see `Docs/Phone_Setup.md` step 8).
- Settings: `UHorrorProjectSettings::PhoneClass` (category Phone). Build.cs include path `HorrorTemplate/Phone/Public`.
- Editor setup (Dec 13 2026, compiled + saved):
  - `/Game/Blueprints/Item/Phone/SM_Phone`: one mesh, bounds X -0.43..0.545, Y ±3.66, Z ±7.1, slots Body / Front / Screen /
    Details. Imported with `StaticMeshToolset.ImportFile` (combine meshes on, materials and collision off). The default
    Interchange OBJ import makes one mesh per `g` group plus a material per slot.
  - `M_Phone` (BaseColor, Metallic, Roughness, Specular) and `MI_Phone_Body / Front / Screen / Details`.
  - `Textures/` (UI group, UserInterface2D, no mips).
  - `/Game/UI/Phone/WBP_PhoneAppIcon`: `App` is expose-on-spawn; `SetSelected` sets the `Highlight` alpha to 0.28; Construct
    sets the name and icon.
  - `/Game/UI/Phone/WBP_Phone`:
    - Tree: `Wallpaper`; status bar with `ClockText`, `TorchIcon`, `BatteryText`; `HomePanel` → `AppGrid`;
      `FlashlightPage` with `TorchButton` and `TorchStateText`; `HintText`; `TorchDim`.
    - Function `ApplySelection(Index)`.
    - Design size not set: `DesignTimeSize` is a plain UPROPERTY the tools can't write.
  - `BP_Phone`: `SM_Phone`, Screen = `WBP_Phone`, LED 2500 unitless / cones 18-42 / radius 1500 / 6500 K, Grip
    (3, 4, -5) (fix 2).
  - Skeleton of the first person mesh: socket `PhoneSocket` on `hand_r` (fix 5), placed by the user by eye with the
    `SM_Phone` preview and `MM_Flashlight_Hold`. The phone rides on it. Defaults: "Phone", 600 s, low battery threshold 15.
  - Input: `IA_Phone` (Tab), `IA_PhoneNavigate` (arrows, mouse wheel) in `IMC_Default`. The arrows were removed from
    `IA_Move` (fix 1), so `IA_Move` is WASD + the gamepad stick only.
  - Fix 1 (`Docs/Phone_Fix_1.md`, Dec 13 2026):
    - `/Game/UI/Phone/M_PhoneScreen`: a copy of the root `/Engine/EngineMaterials/Widget3DPassThrough`, Opaque, one-sided.
      Emissive = old emissive → `EyeAdaptationInverse` (Alpha 1) × scalar `ScreenBrightness` 0.6, so the screen looks
      the same at any exposure. It is set as `BP_Phone` → Screen Element 0; the widget component's `GetMaterial(0)`
      uses override materials.
    - `WBP_Phone` has `WallpaperDim` (black 0.35).
    - `WBP_PhoneAppIcon`: variables `BrushNormal` / `BrushSelected` (Rounded Box, radius 22, white outline 4; selected =
      fill black 0.45 + outline alpha 1). `SetSelected` swaps the brush and sets render scale 1.1 / 1. Name shadow alpha 0.8.
  - `ABP_HorrorPlayer`: Slot → foot IK (`ControlRig_0`) → `PhoneToCS` → `PhoneHandIK` (Two Bone IK) → `PhoneHandRot`
    (Modify Bone) → `PhoneToLocal` → Root. Phone Hold Pose = `MM_Flashlight_Hold`.
    - The phone IK runs after the foot IK because foot IK lowers the whole body: before it, the hand ended 2.14 cm below
      the Grip (fix 3, Dec 13 2026). Now the error is ≤ 0.04 cm looking ahead / down, also while turning fast.
    - Looking up 35° the Grip is ~61 cm from the shoulder and the arm is 55 cm, so the hand misses it by 5.7 (Use) /
      6.1 (Torch) cm.
  - In 5.9 the IMC mappings live in `default_key_mappings.mappings`; the top-level `mappings` is a stale, empty list.
  - PIE check: raise, app open, LED, battery drain, Torch / Using and hold-to-stow all work.
  - The C++ pose defaults are final: keep no Use / Torch / Stowed Pose overrides in `BP_MainHorrorPlayerController`.
  - Apps (since step 2): `BP_MainHorrorPlayerController` → Phone → Apps = [Flashlight (`T_App_Flashlight`), Messages (`T_App_Messages`)].
- Step 2, Messages app — C++ (`Phone/`, tested by the user Dec 13 2026):
  - `UHorrorPhoneContact` (`HorrorPhoneMessageTypes.h`, Primary Data Asset `DA_Contact_*`): DisplayName, Avatar (soft;
    empty = letter), ContactTag (context of the phone quest events), bKnownFromStart, History. Structs
    `FHorrorPhoneMessage` (Sender Contact / Player, Text, Time), `FHorrorPhoneContactView`, `FHorrorPhoneReplyView`,
    `FHorrorPhoneThread` (SaveGame: Contact soft, Messages, UnreadCount, LastActivity, Dialogue soft, NodeId,
    bNodeDelivered; runtime phase / timers / replies / typed text).
  - `UHorrorMessagesComponent` on the controller as `Messages` (`GetMessages()`), `ISaveKitSaveable` (saved with the
    "Player" record; `OnSaveDataLoaded` resumes: delivered node → replies again, else the node is entered again).
    Its own runner over `UDialogueAsset` data, not `UDialogueComponent` (whose EnterNode is private: no resume at a
    node). Node Text = contact message; SpeakerName == `PlayerSpeakerName` ("Me") = the player's own message (typed +
    sent by itself); empty Text = no message; Choice options = replies (`GetState` → Locked / Hidden); "[...]" option
    = silent. After the reply is sent: option actions (`UDialogueAction::Run`), then `PickNextNode`. Timing: ReplyDelay,
    ContactTypingSpeed, Min / MaxTypingTime, PlayerTypingSpeed, SendPause. Not viewed → unread, NotificationSound,
    notification (phone UI open: widget `MessageNotification`, else HUD `QueuePhoneMessage`), `BadgesChanged`.
    Quest events `Event.Phone.MessageReceived` / `Event.Phone.ConversationFinished` (context ContactTag). Delegates
    OnMessageAdded, OnChatChanged (null = everything, after a load), OnConversationFinished.
  - Start: `StartPhoneConversation(Contact, Conversation, bReplaceRunning)`, static `StartPhoneConversationForPlayer`,
    dialogue action `UDialogueAction_StartPhoneConversation`, `AHorrorEventTrigger` PhoneContact + PhoneConversation
    (+ `bPhoneConversationRestarts`, off: a running conversation is left alone),
    `QuestConversations` (via `UHorrorQuestManagerComponent::OnQuestMoment`, a C++ multicast broadcast after the
    monologue mute gate; the 4 quest handlers are now always bound).
  - `UHorrorPhoneApp_Messages` (AppId `Messages`, `bCloseUp`): list (up / down, Select = chat, Back = home) and chat
    (up / down = reply, past the first / last reply or with no replies = `MessagesScroll`; Select = `ChooseReply`;
    Back = list). Binds the component's delegates and the phone's OnModeChanged (back from Torch = mark read) while open.
  - `UHorrorPhoneApp`: `GetBadgeCount` (BlueprintNativeEvent), `bCloseUp` / `WantsCloseUp()`. `UHorrorPhoneWidget`:
    BadgesChanged, MessageNotification, MessagesShowContacts / ContactSelected / ShowChat / MessageAdded /
    StatusChanged / Scroll. `UHorrorHUDWidget`: phone banner queue (see Phone Calls Fix 1) → BP "Phone Notification".
  - Close up: `UHorrorPhoneComponent::ReadPose` (20, 2.5, -4.5) pitch -8 (was (19, 0.5, -1.5) pitch -4 until the Dec 17 2026 polish:
    moved lower and right so the hand shows), blended by `ReadAlpha` (PoseChangeTime) while
    Using with an open app that `WantsCloseUp()`; GetCurrentPose blends Use → Read, then → Torch. Tested OK.
  - Plugin: `DIALOGUESYSTEM_API` added to `FDialogueBranch`, `FDialogueOption`, `FDialogueNode`, `FDialogueStartEntry`
    (the game calls their methods).
- Step 2, Messages app — editor setup per `Docs/Messages_Setup.md` (Dec 13 2026, compiled + saved, steps 9.1-9.9 checked in PIE):
  - Contacts: `/Game/Phone/Contacts/DA_Contact_Mom` (known from start, 3 history messages) and `DA_Contact_Jake`.
  - `/Game/Dialogue/DLG_SMS_Test`: graph pasted as node text. Node ids: S1 `Node_1`, S2 `Node_2` (3 options), S3 `Node_3`,
    S4 `Node_4`, S4b `Node_5`, S5 "Me" `Node_6`, S6 `Node_7`.
  - Paste gotcha: send Ctrl+A, Delete and Ctrl+V to the graph panel one call at a time. Parallel calls can arrive out of order.
  - `BP_MainHorrorPlayerController` → Messages → Contacts = [Mom, Jake]. No message sounds: the project has none.
  - `WBP_PhoneAppIcon`:
    - `IconOverlay` wraps `IconImage` + `Badge` (SizeBox 34², red rounded `BadgeCircle`, `BadgeText`).
    - `RefreshBadge` is called at the end of Construct.
  - New widgets in `/Game/UI/Phone/`:
    - `WBP_PhoneContactRow`: `View`, `SetSelected`, brush vars, font vars for bold / italic.
    - `WBP_PhoneMessageBubble`: `Message`; a left / right spacer chooses the side.
    - `WBP_PhoneReplyButton`: `Reply`, `SetSelected` with brush vars.
  - `WBP_Phone`:
    - `MessagesPage` → `MessagesSwitcher`:
      - `ContactsView`: `ContactsScroll` / `ContactsList`, `NoContactsText`.
      - `ChatView`: header, `ChatScroll` with `ChatList` + `TypingBubble`, `ReplyBox`, `InputField` / `InputText`.
    - `NotificationBanner`.
    - Vars `ContactRows`, `ReplyButtons`, `NotificationTimer`.
    - Custom events `ScrollChatToEnd`, `HideNotification`.
  - `WBP_HUD`: `PhoneBanner` (top centre, 70 px), custom event `HidePhoneBanner`; no fade animation. Since Phone Calls
    Fix 1 there is no WBP timer: the C++ queue hides it through "Hide Phone Notification".
  - `Lvl_StalkerTest`: `Trigger_SMS_Test` (`AHorrorEventTrigger` at (800, 500, 100), box 40 × 200 × 100, once; Jake +
    `DLG_SMS_Test`).
  - DSL notes: a call that mixes keywords needs the target as :`self`. World-context pins are hidden: don't pass `self`
    to `K2_ClearAndInvalidateTimerHandle`.
- Step 3, Camera + Gallery apps — C++ (`Phone/`, Dec 13 2026, fixes Dec 13):
  - `UHorrorPhoneCameraComponent` on the controller as `PhoneCamera` (`ISaveKitSaveable`, photos saved as JPEG bytes):
    the view starts when the Camera app is open and the phone's close up alpha ≥ `EnterViewAlpha`; the pawn, its
    attached actors and the phone go into `PlayerController->HiddenActors` (and the capture's); a
    `UHorrorPhoneCameraModifier` (camera modifier) adds the zoom FOV and the filter post process; the HUD is hidden
    and `ViewWidgetClass` (`UHorrorCameraViewWidget`) is shown. A `USceneCaptureComponent2D` (480 × 270, FinalColorLDR,
    persistent view state) renders only on demand since Dec 18 2026 (audit CAM-1, see "Menu focus + camera performance"
    below): `CaptureFrame` = follow the camera + `CaptureSceneDeferred`; `TakePhoto` starts a shot, Tick reads the render target
    (`ReadPixels`), applies `PhotoBrightness` (C++ default 1.3 since Dec 17 2026), compresses JPEG (`FImageUtils::CompressImage`). Modes Photo / Flash
    (LED × 8, battery, noise "PhoneFlash") / Night (`NightGain` colour gain, battery drain; no exposure bias:
    it triggers Lumen's CachedLightingPreExposure warning).
  - Scene captures turn Lumen GI / reflections off by default (`SetupViewFamilyForSceneCapture`): `bPhotoLumen`
    turns them back on for the capture, else rooms lit by bounce light are black on photos.
  - `UHorrorPhotoTargetComponent`: Photo Tag, Story Tags To Grant, Visibility Always / ThroughCamera / OnlyOnPhoto
    (hidden via `HiddenActors`), Max Distance, Frame Margin, line of sight; `bStripHiddenLighting` turns off the
    owner's `AffectDynamicIndirectLighting` and `CastShadow` while hidden (an emissive hidden sign tinted the room).
    Quest event `Event.Phone.PhotoTaken`.
  - Apps `UHorrorPhoneApp_Camera` (`bFreeLook`, `GetLookScale`) and `UHorrorPhoneApp_Gallery`; app flags
    `bFreeLook` (pawn `DoAim` works while the UI is open) and `bCloseUp`.
- Step 3, Camera + Gallery apps — editor setup per `Docs/Camera_Setup.md` (Dec 13 2026, compiled + saved, steps 7.1-7.9
  checked in PIE):
  - Icons `T_App_Camera` / `T_App_Gallery` (UI settings like the others).
  - `/Game/UI/Phone/M_PhoneCameraFilter`:
    - Post Process, After Tonemapping.
    - Custom HLSL snaps the UVs to 960 × 540 for `PostProcessInput0`.
    - A second Custom adds a moving noise band (0.03) and `Night` × (0, 0.04, 0).
  - `/Game/UI/Phone/WBP_CameraView` (parent `HorrorCameraViewWidget`):
    - Root canvas:
      - `FrameTint` (Border, no brush; its content colour tints everything inside, green in Night) → `FrameCanvas`:
        8 corner Images, `FocusSquare`, `ModeRow` (red dot + `ModeText`), `StatusRow` (`ClockText`, `BatteryText`),
        `BottomBox` (`ZoomText`, `HintText`).
      - `ThumbBox` (`ThumbImage` 192 × 108 in a white border, `CountText`).
      - `FailText`.
      - `ShutterFlash` and `FadeOverlay`: both animated by float vars `FadeTime` / `FlashTime` in Tick, no widget
        animations.
    - `FailTimer` with custom event `HideFail`.
    - ZoomText is built from integer tenths: `Conv_DoubleToText` printed "1,0x" under the Polish editor culture.
  - `/Game/UI/Phone/WBP_GalleryThumb`: `Photo` (expose on spawn), `SetSelected` with brush vars, grey placeholder.
  - `WBP_Phone`:
    - `CameraPage` (icon + "Camera").
    - `GalleryPage` → `GallerySwitcher`:
      - `GalleryGridView`: `GalleryScroll` / `GalleryGrid`, `NoPhotosText`.
      - `GalleryPhotoView` (Overlay): `GalleryPhoto` 520 × 292, `GalleryTimeText` / `GalleryIndexText`, `DeletePrompt`.
    - Var `GalleryThumbs`; gallery events per the spec.
  - Controller:
    - PhoneCamera → View Widget Class `WBP_CameraView`, Filter Material `M_PhoneCameraFilter`; no sounds.
    - Phone → Apps = Flashlight, Messages, Camera, Gallery.
  - Test targets in `/Game/Blueprints/Test/`:
    - `BP_PhotoTest_Marks` (stain, Always), placed `PhotoTest_Marks` (900, 500, 0).
    - `BP_PhotoTest_Figure` (Manny + MM_Idle, Only On Photo), placed `PhotoTest_Figure` (1720, 920, 0).
    - `BP_PhotoTest_Symbol` (circle + cross, emissive × 4, Through Camera), placed `PhotoTest_Symbol` (789, 700, 150).
    - Materials `M_PhotoTest_Stain` / `M_PhotoTest_Symbol`. Components were added with `SubobjectDataSubsystem`.
  - Camera Fix 1 (`Docs/Camera_Fix_1.md`, Dec 13 2026, checked in PIE). C++ Photo Lumen, Night Gain and Strip Hidden
    Lighting; no BP overrides:
    - Photos show the scene now, a little darker than the viewfinder: Photo Brightness 1.3 matched better (tried in
      PIE only, the asset keeps 1.0).
    - Night: no Lumen warning.
    - The symbol no longer tints the room and casts no shadow.
    - In Gallery and Messages the phone comes close (Read Pose) and only a sliver of the hand shows at the bottom
      right; it doesn't hold the phone.
    - Camera view cost: render thread about 13-15 ms vs 8 ms, GPU about 8-9 ms vs 6 ms (both capped at 60 fps).
  - Python test gotcha: callbacks added to a dynamic delegate with `add_callable` must be kept referenced, or they can stop
    firing.
- Step 4, Journal app + incoming calls — C++ (`Phone/`, Dec 14 2026; editor setup `Docs/Phone_Calls_Setup.md`, done Dec 14 2026 - see below).
  User's choices: the journal app works next to J (same `UJournalComponent`); only incoming calls, a spoken dialogue
  graph with `bFaceSpeaker = false`, voice or babble, subtitles.
  - `UHorrorPhoneApp_Journal` (`HorrorPhoneJournalCallApps.h`, AppId `Journal`, close up): list newest first, entry
    with pages (left / right or Select) and scroll (up / down); widget events `JournalShowList`,
    `JournalSelectionChanged`, `JournalShowEntry(Entry, Page, PageCount)`, `JournalScroll`. Badge =
    `UJournalComponent::GetUnseenCount` (`SeenCount`, SaveGame; `MarkAllSeen` on `OpenJournal` and on app open).
  - `UHorrorPhoneCallComponent` on the controller as `Calls` (`GetCalls()`, `ISaveKitSaveable`: only the call log
    `RecentCalls` is saved; a load resets any call). States Idle / Ringing / Connecting / InCall
    (`HorrorPhoneCallTypes.h`). `StartPhoneCall(Contact, Conversation, RingTime 20 (0 = until answered), bCanDecline)`
    (refused while another call goes on or the phone is unavailable), static `StartPhoneCallForPlayer`, dialogue action
    `UDialogueAction_StartPhoneCall`, `AHorrorEventTrigger` `PhoneCallContact` / `PhoneCallConversation` /
    `PhoneCallRingTime` / `bPhoneCallCanDecline`.
    - Ringing: `RingSound` every `RingInterval` 3.5 s, optional AI noise "PhoneRing" (`RingNoiseLoudness`, 0 = off),
      HUD `ShowIncomingCall` / `HideIncomingCall` / `QueueMissedCall` → BP "Phone Call" while the UI is not open, the phone buzzes in the hand
      (`UHorrorPhoneComponent::SetVibrating`). With the phone UI open it forces the Phone app (`PhoneAppId`).
      `RingTime` out → Missed; `DeclineCall` → Declined.
    - `AnswerCall` (refused during another conversation / game over): `UHorrorPhoneComponent::BeginCallHold` (app closed,
      LED off, mode `Call`, `CallPose` (8, 16, -5) yaw 90 at the ear), `AnswerDelay` 0.7 s, then the controller's
      `Conversation->StartConversation(CallSpeaker)`. `CallSpeaker` = a `UDialogueComponent` created on the controller in
      BeginPlay (`bFaceSpeaker` false, no socket → 2D voice / babble); per call: Dialogue, SpeakerName = contact
      DisplayName, BabbleSound / BabblePitchRange = contact `CallBabbleSound` / `CallBabblePitchRange`. The
      conversation's `OnConversationEnded` → `FinishCall` → `EndCallHold` (stow). Safety: phone no longer in Call mode
      while InCall → `CancelCall`.
    - Quest events `Event.Phone.CallAnswered / CallMissed / CallDeclined / CallFinished` (context ContactTag).
      Delegates `OnCallStateChanged`, `OnCallEnded(Contact, Result)`. `GetCallSeconds`, `GetRecentCalls` (views,
      newest first), `GetNewMissedCount`, `MarkCallsSeen`.
  - `UHorrorPhoneApp_Phone` (AppId `Phone`, close up): incoming screen while ringing (Select = answer, Back = decline
    when allowed, else Back is swallowed), else the call log (showing it marks missed calls seen). Widget events
    `CallShowIncoming(Caller, bCanDecline)`, `CallShowRecents`, `CallSelectionChanged`, `CallScreen(bInCall, Caller)`.
  - Phone component: `EHorrorPhoneMode::Call` (no UI input, TAB ignored, `CanUsePhone` only checks phone / pawn /
    game over so the dialogue's ignored input doesn't stow it), `CallAlpha` blend after the torch blend, vibration
    (0.4 s of every second, `VibrateAmplitude` 0.25 cm). `BadgesChanged` is also sent whenever the apps' badge
    counts change (polled in `UpdateWidget`).
- Step 4 — editor setup per `Docs/Phone_Calls_Setup.md` (Dec 14 2026, compiled + saved; steps 7.1-7.8 checked in PIE by
  Claude through MCP; tested by the user Dec 14 2026):
  - `/Game/UI/Phone/WBP_JournalRow` and `WBP_CallRow`: copies of `WBP_PhoneContactRow` (same brushes, fonts, `SetSelected`).
    - JournalRow: `Entry` (FJournalEntry, expose on spawn); `TitleText` + `PagesText` ("N pages", grey 0.6).
      The avatar and right column were removed.
    - CallRow: `Call` (FHorrorPhoneCallView, expose on spawn); letter / avatar, `NameText`, `StatusText`, `TimeText`.
      Status: Answered → "Incoming", Declined → "Declined" (both grey 0.7); Missed → red (1, 0.25, 0.2) when bNew,
      else (0.75, 0.4, 0.4). Unread badge removed.
  - `WBP_Phone`:
    - `JournalPage` → `JournalSwitcher`:
      - `JournalListView`: `JournalListScroll` / `JournalList`, `NoEntriesText`.
      - `JournalEntryView`: `JournalEntryTitle` (26 bold), `JournalTextScroll` → `JournalPageText` (22, wrap) + `JournalImage`
        (440 px wide), row with `PageText` + hint.
    - `PhonePage` → `PhoneSwitcher`:
      - `IncomingView`: avatar 160, `IncomingName` 32, `IncomingStatus` (pulsing in Tick), `AnswerHint` green, `DeclineHint` red.
      - `RecentsView`: `RecentsScroll` / `RecentsList`, `NoCallsText`.
    - `InCallOverlay`: last child of `RootOverlay`, with `InCallName`, "Call in progress" and `CallTimeText`.
    - Vars `JournalRows`, `CallRows`, `CachedCalls` (set in Call Screen from Get Phone Component → Owner → Get Calls).
    - Tick: pulse + mm:ss from integer maths.
    - Mode Changed: `Call` → TorchDim collapsed.
    - App Opened / Closed handle `Journal` / `Phone`.
  - `WBP_HUD`: `CallBanner` (copy of `PhoneBanner` with `T_App_Phone`, ZOrder 61) with `CallerText` / `CallStatusText`.
    It has custom event `HideCallBanner`. Phone Call: bShow → texts, visible; else `HideCallBanner` (no timer since Fix 1).
    (Phone Calls Fix 1 removes both banner timers: the C++ queue hides them.)
  - `BP_MainHorrorPlayerController` → Phone → Apps: Flashlight, Messages, Camera, Gallery, Journal, Phone. Calls keeps
    its defaults.
  - `/Game/Dialogue/DLG_Call_Test`: built like `DLG_SMS_Test` (a duplicate whose graph was replaced by pasted node text).
    Node ids: C1 `Node_1`, C2 `Node_2`, C3 `Node_3`, C4 `Node_4`, C5 `Node_5`, C6 `Node_6`.
  - `Lvl_StalkerTest`: `Trigger_Call_Test` (`AHorrorEventTrigger` at (1050, 500, 100) in room B, box 40 × 200 × 100,
    Mom + `DLG_Call_Test`, ring 20 s, can decline, not once, cooldown 30 s).
  - PIE gotchas:
    - `WBP_Dialogue` reads keys in Slate (`NativeOnKeyDown`), so InputToolset doesn't reach it. Use WidgetExecutor PressKey.
    - The stalker in `Lvl_StalkerTest` can catch a test pawn teleported into room B: Game Over reloads the world.
      Deactivate it first.
- Phone Calls Fix 1 (`Docs/Phone_Calls_Fix_1.md`, Dec 14 2026, confirmed by the user): banners overlapped (message + call in the same spot,
  each with its own WBP timer) and a repeatable trigger restarted a running text conversation.
  - `UHorrorHUDWidget` phone banner queue (C++, world timer, so pause keeps it): one banner at a time, `PhoneBannerGap`
    0.35 s between them. `QueuePhoneMessage(Title, Text)` (Phone Banner Time 4 s; same Title shown / waiting = only the
    text changes), `ShowIncomingCall(Caller, Status)` (goes first, stays while ringing; the banner it pushes away goes
    back to the queue front), `HideIncomingCall`, `QueueMissedCall` (4 s), `MaxQueuedPhoneBanners` 4 (oldest dropped).
    New BP event "Hide Phone Notification". `ShowPhoneNotification` / `ShowPhoneCall` are gone. Queue types
    `EHorrorHUDPhoneBanner` / `FHorrorHUDPhoneBanner` (plain C++, outside the UCLASS).
  - `AHorrorEventTrigger::bPhoneConversationRestarts` (default off) → `StartPhoneConversation(..., bReplaceRunning)`.
  - Editor (Dec 14 2026, compiled + saved, checked in PIE by Claude):
    - `WBP_HUD`: Phone Notification sets the texts + visible; Hide Phone Notification → `HidePhoneBanner`; Phone Call
      bShow → texts + visible, else `HideCallBanner`.
    - The variables `PhoneBannerTimer` / `CallBannerTimer` were removed.
  - PIE results:
    - Never two banners at once.
    - Ring-out order: the message banner the call pushed away comes back first (with the newer text), then "Missed call".
      This is the C++ "back to the queue front" rule; the Fix 1 doc expected Missed call first.
    - Re-entering a repeatable SMS trigger doesn't restart the chat.
    - No HUD banner while the phone UI is open.
    - A banner stays while paused.

**Game core — events (`Events/`)**

- `AJumpscareActor` (Blueprintable, tick off, `ISaveKitSaveable`) — components `Root`,
  `Trigger` (box, `Trigger` profile, player pawns only), `LookTarget` (scene component the
  view is pulled to). `TriggerJumpscare(Instigator)` → if `CanTrigger()` (not running, not
  used up when `bTriggerOnce`, quest log has all `RequiredStoryTags` and none of
  `BlockedByStoryTags`) → after `TriggerDelay`: unhide (`bHiddenOutsideScare`), sound
  (2D, or 3D at `LookTarget` with `bSoundIn3D`; not a UI sound), `CameraShake` (default
  Impact) × `ShakeScale` and forced look (`LookTurnTime` 0.15 / `LookHoldTime` 0.8 /
  `bLockMovement`) through `UHorrorCameraLibrary`, fear spike `FearAmount` (0.6) on the
  player's `UFearComponent`, BP **`Jumpscare Started`**, quest event
  `Event.Scare.Triggered` (context `ScareTag`) → after `VisibleTime` (≤ 0 = stays) hide,
  BP **`Jumpscare Ended`**. `bHasTriggered` is `SaveGame`; `ApplyRestingState()` (BeginPlay,
  load, `ResetJumpscare`) sets visibility and trigger overlaps from it. Meshes are added in
  a BP subclass and should be NoCollision (hidden actors still collide).
  `WatchRule` (`EJumpscareWatchRule`: Always / WhenNotSeen / WhenLookedAt, `WatchLookAngle`
  15°): `TryTrigger` fires only when the gaze condition holds (points: its meshes' bounds +
  `LookTarget`, hidden or not, via `UHorrorVisionLibrary::EvaluatePoints`); otherwise it is
  pending and `CheckPending` runs every 0.1 s — from an overlap while the player stays in
  the box, from a BP call until it fires or `CancelPendingJumpscare`. `IsJumpscarePending`.
- `AHorrorEventTrigger` (Blueprintable, tick off, `ISaveKitSaveable`) — generic scripted event,
  independent of quests. Components `Root`, `Trigger` (box, player pawns), `FocusPoint` (3D
  sound, forced look and gaze rule target). Conditions like the jumpscare: `bTriggerOnce`
  (saved `bHasFired`) or repeatable with `RetriggerCooldown`, `RequiredStoryTags` /
  `BlockedByStoryTags`, `WatchRule` (`EJumpscareWatchRule`, pending loop identical to the
  jumpscare's), `TriggerDelay`. Reactions in `RunReactions` (virtual): grant / remove story
  tags, sound (at `FocusPoint` or 2D), `CameraShake` × `ShakeScale`, `FearAmount`, forced look
  at `FocusPoint`, `Jumpscares` array → `TriggerJumpscare`, BP **`Event Triggered`**,
  dispatcher `OnTriggered(Instigator)` (bind from the Level BP), quest event
  `Event.Trigger.Fired` (context `TriggerTag`).
  Dec 19 2026 (demo chapter): `Actions` (Instanced `UDialogueAction` array; each `Run(PC, this, World)` in
  `RunReactions` before the BP event, so a trigger can drive the world without a Level BP - see `StoryWorldActions.h`).
  `bTriggerOnStoryTags`: fires by itself when `RequiredStoryTags` / `BlockedByStoryTags` become met (poll 0.25 s,
  first check 0.5 s after BeginPlay; edge-detected on pure `AreStoryTagsMet()`, so a repeatable trigger doesn't re-fire
  every cooldown; skipped while SaveKit `IsLoading()`); the box still works too. `bReactionsPending` (SaveGame): set
  when the reactions are scheduled, cleared in `RunReactions`, so a save taken during `TriggerDelay` re-runs them after
  the load (BeginPlay / `OnSaveDataLoaded`). `CanTrigger` = once / cooldown checks + `AreStoryTagsMet()`.
- `UHorrorVisionLibrary` — "can the player see it": `EWatchState` NotVisible / Peripheral (on
  screen) / LookedAt. `EvaluatePoints(PC, Points, LookAngle, MaxDistance, IgnoreActor)`: a point
  counts when `ProjectWorldLocationToScreen` lands inside the viewport and a Visibility trace
  from the camera reaches it (ignores the pawn, everything attached to it recursively — held /
  inspected items — and IgnoreActor); LookedAt when within LookAngle of the camera forward.
  `GatherActorWatchPoints`: centre / ±60 % half-height of the union bounds of the actor's
  shown primitives (registered, `IsVisible`, not `bHiddenInGame` — trigger shapes excluded;
  the actor's own hidden flag is ignored), else its location. `WasActorRendered`: any shown
  primitive `WasRecentlyRendered(0.2)`. BP: `GetActorWatchState`, `GetLocationWatchState`.
  See-through meshes (glass) must ignore Visibility.
- `UWatchSubsystem` (world subsystem, Game / PIE) — one looping timer (`UpdateInterval` 0.1 s)
  for every registered `UWatchableComponent`, only while any is registered; viewer = first
  player controller; passes real elapsed time capped at 0.5 s; iterates a snapshot.
- `UWatchableComponent` (no tick; registers in BeginPlay) — state + `LookTime` (current look) /
  `TotalLookTime`. Settings: `LookAngle` 10°, `MaxDistance` 3000 (0 = none), `bRequireRendered`
  (cheap early out; off for hidden actors), `LookTimeThreshold` (0 = off). Events, all with
  `APawn* Player` first (the viewer's pawn from the last check, kept in `Viewer`, `GetPlayer()`):
  `OnWatchStateChanged(Player, New, Old)`, `OnSeen(Player)`, `OnStoppedSeeing(Player)`,
  `OnLookStarted(Player)`, `OnLookEnded(Player, LookTime)`, `OnLookTimeReached(Player, LookTime)`
  (once per look). Quest events with `WatchTag` as context: `Event.Watch.Seen` on coming into
  view, `Event.Watch.LookedAt` when the threshold is reached (or on look start without one).
  Fear spikes: `FearOnSeen`, `FearOnLookStarted`, `FearOnLookTimeReached`; plus
  `FearPerSecondLooked` while looked at. `SetWatchEnabled(false)` = NotVisible with events.

- `HorrorNoise.h` — `UHorrorNoiseSubsystem` (world): `MakeNoise(Location, Loudness 0..1, Instigator,
  Tag)` → `UAISense_Hearing::ReportNoiseEvent` (MaxRange 0; Loudness scales the listener's Hearing Range),
  debug sphere with console `Horror.Noise.Debug 1` (radius = loudness × `Horror.Noise.DebugRange` 1500),
  BP `OnNoise(Location, Loudness, Instigator, Tag)`. `UHorrorNoiseLibrary::ReportNoise` /
  `GetNoiseSubsystem` (BP). Sources: footsteps (HeadBob, `Footstep`), item hits (`AItemBase`,
  `ImpactNoiseLoudness` 0.8 × hit strength 0.25..1, instigator = the item, `Impact`), doors
  (`ADoorActor::PlayDoorSound(Sound, Loudness)` × `DoorNoiseScale`: open 0.15, close 0.3, creak 0.1, locked
  0.4, bolt 0.2, slam 1, instigator = the door, `Door`; noise even without a sound asset), hiding spots
  (`Hiding` 0.25, instigator = the spot), the gasp (`Gasp` 0.5, instigator = the pawn).
- `HorrorLightLevel.h` (Dec 10 2026, tested) — `UHorrorLightSubsystem` (world): estimated light
  level 0..1 at a place from the level's light components (re-collected each 1 s via
  `TObjectIterator<ULightComponent>`, this world only): local lights in range (`AttenuationRadius`) → intensity
  converted to candelas (`ULocalLightComponent::GetUnitsConversionFactor`, Nits taken as is) / metres² (min
  0.25 m) × UE's radius window × spot cone (smoothstep outer..inner) × color luminance; directional lights =
  Intensity lux if a 500 m Visibility trace towards the sky is clear; shadow = Visibility trace light → place;
  ignored: invisible / hidden / bAffectsWorld off lights, lights on the given actor or attached to it (the
  player's flashlight), sky lights. Level = clamp(`AmbientLightLevel` 0.05 + sqrt(lux / `FullyLitLux` 10)).
  `GetPlayerLightLevel` = max(chest, head), cached 0.1 s. `UHorrorLightLibrary`: `GetLightLevelAt`,
  `GetPlayerLightLevel`, `SetAmbientLightLevel`, `GetCarriedLight(Pawn)` (a switched-on, visible `ALightItem`
  attached to the pawn), `GetLightSubsystem`. Debug: console `Horror.Light.Debug 1` (yellow lines from the
  lights reaching the player; brighter = more); the stalker debug text shows the player's light / visibility /
  IN BEAM.

**Game core — story (`Story/`)** — glue between the game and the Quest / Dialogue plugins

- `HorrorGameplayTags.h` — native tags in namespace `HorrorTags` (defined in C++, no ini
  entry needed): `Event_Item_PickedUp`, `Event_Interact_Used`, `Event_Interact_Unlocked`,
  `Event_Interact_Denied`, `Event_Scare_Triggered`, `Event_Watch_Seen`, `Event_Watch_LookedAt`, `Event_Trigger_Fired`, `Event_Door_Opened`, `Event_Door_Closed`, `Event_Power_Lost`, `Event_Power_Restored`, `Event_Note_Read`, `Event_NPC_Talked`. Add new event tags the game reports here.
- `UHorrorQuestManagerComponent` (`: UQuestManagerComponent, ISaveKitSaveable`) — the quest
  log the controller creates. `SerializeCustomData` → `SerializeQuestState(Ar)` (whole
  state: quests, steps, objective progress, granted tags, tracked quest; import re-evaluates).
  If SaveKit `IsRestoring()` at `BeginPlay`, it sets `bEvaluateOnBeginPlay = false` and
  waits for `OnRestoreFinished(bFullWorld = true)`; then calls `RefreshQuests()` only if
  no quest state was loaded — so a loaded game doesn't re-run auto-start quests first.
  **Story autosave**: binds the plugin's `OnSaveRequested` (a step with `bAutoSave` was
  finished) and saves on the next frame — `SaveKit->AutoSave()` (autosave slots) or, with
  `bStepSavesUseAutosaveSlots` off, `SaveGame()` into the session's slot. Skipped while a
  save is loading / restoring; if SaveKit can't save yet, retries every 0.5 s for 10 s.
  This is the game's only automatic save (no checkpoint actors).
- `UHorrorSaveLibrary` — `QuickSave` (session's slot) / `QuickLoad` (session's slot, else
  newest save; `OpenSavedMap`). Console (non-Shipping): `Horror.Save [Slot]`,
  `Horror.Load [Slot]`.
- Monologue (Dec 10 2026, tested; editor spec `Docs/Monologue_Setup.md`, HUD layout `Docs/Subtitle_Layout_Fix.md`: one `BottomStack`, subtitle above the hints) —
  `MonologueTypes.h`: `FMonologueLine` (Text, Voice, Speaker - empty = the player character, Duration 0 =
  auto, PauseAfter 0.35), `UMonologueData` (`DA_Monologue_*`: Lines, bOnlyOnce), `FMonologueComment` (a slot:
  Monologue asset wins, else one inline Line; bOnlyOnce default true), `EMonologuePlayMode` Queue / Interrupt
  (current line cut, its id finishes interrupted, the new one goes first, queue kept) / IfSilent (skipped while
  anything plays or waits; not marked said). `UMonologueComponent` (on the controller as `Monologue`,
  `ISaveKitSaveable`, `SaidOnce` TArray<FName> SaveGame - keys: asset path, or `Line_<hash>` of the voice
  path / text): `PlayMonologue`, `Say`, `PlayComment`, `PlayLines` return an id (0 = skipped), queue of
  entries, per line: `SpawnSound2D` voice, HUD `ShowSubtitle(Speaker, Text, Duration)` (if `bShowSubtitles`),
  `OnLineStarted`, timer = Duration, else voice length + `VoiceTail` 0.3 (not looping, < 60 s), else
  chars / `ReadingSpeed` 14 + 0.6 clamped `MinLineTime` 1.8 .. `MaxLineTime` 8; then hide + PauseAfter;
  `OnMonologueFinished(Id, bInterrupted)`; `StopMonologue` (all finish interrupted), `IsSpeaking`,
  `WasSaid`, `SetSubtitlesEnabled`. `UHorrorMonologueLibrary` (Say, Play Monologue, Play Comment - default
  IfSilent, Stop, Is Speaking, Get Monologue Component); `UAsyncPlayMonologue` (Say And Wait / Play Monologue
  And Wait, Finished also when skipped). Hooks: `AHorrorEventTrigger::Monologue` + `MonologueMode` (Queue) in
  RunReactions; `AItemBase::InspectComment` (InteractionComponent BeginInspect, IfSilent) / `PickupComment`
  (after a successful pickup, Queue); `AInteractiveObject::UseComment` (after PerformInteract, IfSilent) /
  `DeniedComment` (HandleInteractionDenied, IfSilent); `UHorrorQuestManagerComponent::QuestMonologues`
  (`FQuestMonologue`: QuestTag, Moment QuestStarted / StepEntered (StepTag) / QuestCompleted / QuestFailed,
  Monologue, Mode; muted while a save loads - until the next tick after SerializeCustomData - and while
  waiting for the restore); dialogue action `UDialogueAction_PlayMonologue`; Game Over stops it.
  Editor setup (Dec 10 2026, the C++ is compiled into the editor; not tested in PIE yet): `WBP_HUD` `BottomStack`
  (VerticalBox, bottom centre 40 px up, alignment (0.5, 1), auto size, ZOrder 50 - under `GameOverPanel` 100; per
  `Docs/Subtitle_Layout_Fix.md`): `SubtitlePanel`, `BottomStackSpacer` 12 px, `WBP_PickupItemInfo` (interaction
  prompt + inspection hints), `HidingHints` - all Collapsed when unused, so the subtitle drops to the bottom;
  `BreathBar` moved below the stack (20 px up). `SubtitlePanel` (SizeBox, max width 1100, Collapsed) →
  `SubtitleBox` → `SubtitleSpeaker` (15 pt grey, Collapsed when empty) + `SubtitleText` (22 pt off-white,
  centred, auto wrap, shadow 1,1 black 70%); functions `ShowSubtitleLine(InSpeaker, InText)` / `HideSubtitlePanel`
  called from Event Subtitle / Hide Subtitle. No `SubtitleFadeIn` animation yet (MCP can't create widget
  animations - to be added by hand). `/Game/Data/Monologues/DA_Monologue_Test` (3 lines, the last one Speaker
  "Radio", bOnlyOnce off). `Lvl_StalkerTest`: `MonologueTrigger_Test` (`AHorrorEventTrigger` at (600, 500, 150),
  box 25 × 490 × 150 across room S, DA_Monologue_Test, Queue, not once, cooldown 10), comments on
  `Flashlight_Test` (inspect / pickup), `Door_BC` (use "Creaky...") and `Wardrobe_B` (use, repeatable).
- `HorrorGameFlow.h` — `UHorrorGameFlowSubsystem` (world, once per world): `GameOver(Message, FadeTime,
  ReloadDelay)` → `LockControls`, `FadeOut` (with audio), HUD `ShowGameOver`, `OnGameOver`, after
  `ReloadDelay` (< 0 = never) `ReloadLastSave` = SaveKit `GetNewestSlot(autosaves too)` + `LoadGame(OpenSavedMap)`,
  else `OpenLevel(current)`. `UHorrorGameFlowLibrary::GameOver` (FadeTime 1.5, ReloadDelay 4),
  `IsGameOver`, `ReloadLastSave`, `GetGameFlow`. Console (non-Shipping): `Horror.GameOver`.
  End of chapter (Dec 19 2026): `EndChapter(Title, Subtitle, FadeTime 2, HoldTime 7, bDeleteSave true)` → stop the
  monologue, `LockControls`, `FadeOut`, HUD `ShowChapterEnd`, `OnChapterEnded`; after FadeTime + HoldTime
  `FinishChapter` (waits 0.25 s while SaveKit `IsSaving`) → `EndSession`, delete every slot when bDeleteSave (the
  chapter is one playthrough; the menu's Continue disappears), `ReturnToMainMenu`. `IsChapterEnding`; `GameOver` is
  ignored while the chapter ends. Library `EndChapter` / `IsChapterEnding`. Console: `Horror.EndChapter [keep]`
  (`keep` = don't delete the saves).
  Menus (Dec 10 2026, category Game Flow|Menu; maps / slot from `UHorrorProjectSettings`): `StartNewGame`
  (deletes every SaveKit slot incl. autosaves - one playthrough -, `StartNewGame(GameSlot, GameSlot, true)`,
  `OpenLevelBySoftObjectPtr(NewGameMap)`; false without a map), `ContinueGame` (`GetNewestSlot(autosaves too)` +
  `LoadGame(OpenSavedMap)`), `HasSavedGame` (pure, `HasAnySave`), `ReturnToMainMenu` (unpause, `EndSession`,
  open MainMenuMap - progress since the last autosave is lost), `QuitGame` (`UKismetSystemLibrary::QuitGame`).
  No manual save / slot list: the save model is autosave + Continue. `StartNewGame(ctx, Difficulty = Normal)`
  sets the difficulty after SaveKit's StartNewGame (which clears the session metadata);
  `GetSavedGameDifficulty(ctx, out Difficulty)` reads it from the newest slot's `Metadata`.
  Level fades (feel pass, Dec 17 2026; `UHorrorProjectSettings` Game Flow: `LevelFadeOutTime` 0.5, `LevelFadeInTime`
  1.0): `StartNewGame`, `ContinueGame` and `ReturnToMainMenu` run their level change inside
  `RunAfterLevelFade(TFunction)` (camera fade to black with audio, held; then the action; 0 or no camera manager =
  at once; refused while one is pending, `IsLevelChangePending`). `ContinueGame` checks the slot first; a failed
  `LoadGame` → warning + `AbortLevelChange` (fades back in). `ReturnToMainMenu` unpauses at once (world timers don't
  run while paused). `UHorrorGameFlowLibrary::FadeInLevel(PC)` (black → clear over `LevelFadeInTime`) is called in
  BeginPlay of `AHorrorMainPlayerController` (local) and `AHorrorMenuPlayerController`. Caveat: it overrides a Level
  BP fade-out started in BeginPlay; set `LevelFadeInTime` 0 or delay the Level BP fade.
- `UHorrorProjectSettings` category Dialogue (Dec 12 2026): `DialogueWidgetClass` (TSoftClassPtr<UHorrorDialogueWidget>).
- `HorrorDifficulty.h` (Dec 11 2026) — `EHorrorDifficulty` Easy / Normal / Hard. `UHorrorDifficultySubsystem`
  (Game Instance; `Get(ctx)`; Initialize: `InitializeDependency<USaveKitSubsystem>`): `GetDifficulty`,
  `SetDifficulty` (writes the SaveKit session metadata key `Difficulty` = enum name when a session is active,
  broadcasts `OnDifficultyChanged` when changed), `GetDifficultyDisplayName`, `ParseDifficulty`, `MetadataKey`.
  SaveKit `OnBeforeSave` → writes the metadata again (sessions started without New Game); `OnSlotDataLoaded`
  (before the saved map opens) → reads it (missing = Normal). Editor spec `Docs/Difficulty_Setup.md`
  (`WBP_Difficulty`, menu / pause wiring). Editor setup done Dec 11 2026 (compiled + saved, not tested in PIE yet):
  `/Game/UI/Menu/WBP_Difficulty` (`HorrorMenuWidget`, Confirm style; Easy / Normal / Hard + grey descriptions, Back;
  `Open` shows it and focuses Normal; dispatchers `Chosen(Difficulty)` and `Cancelled`; Back button / Event Back → Cancelled).
  **`Chosen`'s parameter is a Byte (0 Easy, 1 Normal, 2 Hard)** - the MCP tools can't create enum-typed parameters;
  `WBP_MainMenu` converts it with Byte to Enum EHorrorDifficulty. `WBP_MenuButton.SetLabel(NewLabel)`.
  `WBP_MainMenu`: `DifficultyPanel` (Collapsed, ZOrder 15), function `ShowDifficulty` (hide MenuBox, Open); New Game
  (no save) / Confirmed → ShowDifficulty; Chosen → Start New Game(Difficulty); Cancelled → MenuBox + focus New Game;
  Construct sets the Continue label "Continue (<difficulty>)" when Get Saved Game Difficulty is true.
  `WBP_Pause`: `DifficultyText` under the title (16 pt grey), `UpdateDifficultyText` called from Construct (runs on
  every open - the widget is re-added to the screen). `BP_Stalker` and the stalker in `Lvl_StalkerTest` were switched
  from Intelligence None to **Normal** (Dec 11 2026, user's decision), so the difficulty now affects them.
- `HorrorSettings.h` (Dec 10 2026) — the player's options. `FHorrorSettingsData` (BP struct): MouseSensitivity
  1 (0.1..3), bInvertY, bToggleCrouch, FieldOfView 90 (60..120), CameraShake 1, bHeadBob true, Master / Music /
  Effects / VoiceVolume 1, bSubtitles true, SubtitleScale 1 (0.5..2), Brightness 1 (0.5..1.5), VhsStrength 1.
  Graphics quality / resolution / window mode / VSync / frame limit are the engine's `UGameUserSettings`, not
  here. `UHorrorProjectSettings` (`UDeveloperSettings`, Config=Game, DefaultConfig → `DefaultGame.ini`, Project
  Settings → Game → **Horror Template**; `Get()`): MainMenuMap, NewGameMap (`TSoftObjectPtr<UWorld>`), GameSlot
  "Slot_0" (= the controller's DefaultSaveSlot), SettingsSoundMix, Master / Music / Effects / VoiceSoundClass,
  HorrorParameters (MPC), VhsStrengthParameter "VhsStrength". `UHorrorSettingsSubsystem` (Game Instance;
  `Get(ctx)`): loaded in Initialize from `GGameUserSettingsIni` section `[HorrorTemplate.Settings]` key
  `Settings` (struct `ExportText` delta vs defaults / `ImportText`; NOT a SaveKit slot - SaveKit owns
  `Saved/<SaveDirectory>`), `GetSettings`, `SetSettings(Data, bSave)` (apply + broadcast `OnSettingsChanged`),
  `GetDefaultSettings`, `SaveSettings` (SetString + Flush), `ApplyNow(ctx)` (player 0, else world only),
  `ApplyToPlayer(PC)`: global (`UHorrorCameraLibrary::SetCameraShakeIntensity`, `GEngine->DisplayGamma` =
  2.2 × Brightness), audio (`PushSoundMixModifier(SettingsSoundMix)` + `SetSoundMixClassOverride` per class,
  fade 0, apply to children), picture (MPC scalar), pawn (`SetLookSettings`, `SetToggleCrouch`,
  `HeadBob->SetBobEnabled`, `FocusZoom->SetBaseFieldOfView`), `Monologue->SetSubtitlesEnabled`, HUD
  `ApplySettings`. Callers: menu controller BeginPlay, game controller OnPossess, pawn BeginPlay, SetSettings.
  `FHorrorSettingsData::Sanitize()` clamps every float into its range (not finite → default; meta ClampMin/Max
  don't apply to a struct built in a graph) - called by `SetSettings` (logs a warning when it clamped) and on load.
  Key `Version` (= 2) next to `Settings`: another / missing version → defaults, written back (the first PIE test
  saved FOV 0, all volumes / sizes 0 from `WBP_Settings`, Dec 10 2026 - black screen in game; widget fix spec
  `Docs/Settings_Widget_Fix.md`).
- `StoryWorldActions.h` (Dec 19 2026, demo chapter) — `UDialogueAction` subclasses that drive the world, used in
  `AHorrorEventTrigger::Actions` (and usable on dialogue options). Level actors are `TSoftObjectPtr` (fine in a level
  actor; avoid them in dialogue assets); an empty or unloaded reference logs a warning (`Resolve`).
  **Power** (Trip / Restore, `FuseBox` or `Circuit` (Power.*), `bInstant`), **Stalker Command** (Activate, Deactivate,
  Appear At, Follow Route, Go To, Investigate, Search Area, Check Hiding Spot, Start Chase, Leave To, Stand Still,
  Set Intelligence; empty Stalker = first in the world), **NPC Command** (Go To, Follow Route, Stand Still, Leave To,
  Appear At, Set Present, Set Attention, Turn Toward, Turn Away From Player, Look At, Clear Look, Say Line, Start Talk,
  Set Talk Enabled, Vanish / Appear When Unseen; empty NPC = the Speaker), **Door Command** (Open, Close, Open To,
  Slam, Bolt, Unbolt, Rattle), **Show / Hide Actors** (not saved - drive it from story tags so a load repeats it),
  **Show Scene Text** (hidden after `ShowTime`), **Time Skip** (`UAsyncTimeSkip`; `BlackoutActions` run while the
  screen is black), **Teleport Player** (`TeleportTo` + control rotation; capsule half-height added), **Lock
  Controls**, **End Chapter** (→ `UHorrorGameFlowLibrary::EndChapter`).
- `DemoChapterTags.cpp` (Dec 19 2026) — the demo chapter's tags as static native tags
  (`UE_DEFINE_GAMEPLAY_TAG_STATIC`, no ini): `Quest.Demo.HouseSitting`, `Step.Demo.*`, `Objective.Demo.*`,
  `Fact.Demo.*`, `Trigger.Demo.*`, `Object.Demo.*`, `Item.Key.Demo.House` / `Car`, `Photo.Demo.Backyard`,
  `Contact.Demo.Carol` / `Unknown`, `NPC.Demo.Hale`, `Power.Demo.House`. Full list in `Docs/DemoChapter_Design.md`.
- `StoryDialogueActions.h` — `UDialogueAction` subclasses for dialogue options:
  **Grant Story Tags** (`TagsToGrant` / `TagsToRemove` on the quest log),
  **Report Quest Event** (`EventTag`, `ContextTags`, `Amount`), **Start Quest**
  (`QuestTag`, `bIgnoreRequirements`), **Play Camera Shake** (`Shake`, `Scale`, through
  `UHorrorCameraLibrary`). They find the quest log from the conversation's player
  controller. The plugins don't know each other; this is the only bridge.

**UI (`UI/`)**

- `UHorrorHUDWidget` (abstract `UUserWidget`) — spawned by `AHorrorMainPlayerController`.
  `SetupInventory` / `SetupInteraction` bind (and unbind) the delegates; everything is
  forwarded to BP events so the layout lives in a `WBP_` subclass:
  `Interaction Prompt Changed (bVisible, Text, bIsItem)`,
  `Inspection Changed (bInspecting, Item, bCanPickUp)`, `Inventory Changed (Items)`,
  `Equipped Changed (Hand, Item)`. `SetupQuests` binds the quest log's
  `OnQuestDataChanged` → `Quests Changed (ActiveQuests: TArray<FQuestView>)`.
  `ShowControlHint` / `HideControlHint` (fuse box minigame) → BP `Control Hint Changed(bShowHint, HintText)` - a
  small line of keys at the bottom; `WBP_HUD` `ControlHintText` (root canvas, bottom centre, alignment (0.5, 1),
  offset (0, -12), auto size, ZOrder 49 under `BottomStack` 50, DroidSansMono 14, white 0.8, shadow (1, 1) black 0.6,
  centred, Collapsed; the event sets the text, then HitTestInvisible / Collapsed via a Select; Dec 14 2026, not
  tested in PIE yet). `ShowSceneText` / `HideSceneText` (called by `USceneControlComponent`) → BP
  `Show Scene Text (Text)` / `Hide Scene Text` — a line over the screen, drawn above fades.
  `ShowGameOver` (`UHorrorGameFlowSubsystem`) → BP `Game Over (Message)`. `ShowChapterEnd(Title, Subtitle)`
  (`EndChapter`) → BP `Chapter End (ChapterTitle, ChapterSubtitle)` (Dec 19 2026; `ChapterEndPanel` with
  `ChapterEndTitle` / `ChapterEndSubtitle`, drawn above the fade). `ShowSubtitle(Speaker, Text,
  Duration)` / `HideSubtitle` (`UMonologueComponent`) → BP `Subtitle` / `Hide Subtitle`.
  `ApplySettings(FHorrorSettingsData)` (`UHorrorSettingsSubsystem`) → BP `Settings Changed (Settings)`
  (subtitle size). The current state is pushed on setup.
- `HorrorDialogueWidget.h` (Dec 12 2026) — `UHorrorDialogueWidget` (Abstract, parent of `WBP_Dialogue`, derives
  `UDialogueMainWidget`; focusable). `NativeShowNode`: stops the voice, hides answers, speaker name via
  `GetSpeakerNameFor`, voiced lines (`Node.Voice`, not looping) play `SpawnSoundAttached` at the speaker's
  `LookAtSocket` (else root; `bFaceSpeaker` off / no owner → CreateSound2D with `bIsUISound = false`) and type at
  `Len / (duration × VoicedTypingShare 0.85)` letters/s, else `CharactersPerSecond` 40 with `BabbleSound` (2D, not
  UI, pitch in `BabblePitchRange`, × `BabbleVolume` 0.6) every `BabbleEveryLetters` 2 alphanumerics.
  `NativeTick` (skipped while `IsGamePaused`): typing → `FinishTyping` (Choice with options → `ShowOptions`
  (first selectable highlighted, timer = `ChoiceTimeLimit`), else Line Finished(true)); answer timer → at 0 the
  visible option whose OptionIndex == `TimeoutOption` if selectable, else `EndDialogue`; voiced Continue lines
  auto-advance `AutoAdvanceDelay` 0.6 s after the voice stops (`bAutoAdvanceVoicedLines`). Keys
  (`NativeOnKeyDown`): Esc / pad Start → controller `OpenPauseMenu`; Space / Enter / E / pad A (not repeats) →
  `AdvanceOrSkip` (typing → finish; answers → select highlighted; else stop voice + `RequestContinue`); Up / W /
  DPad / stick ↑↓ → `MoveHighlight` (wraps, skips locked); 1-9 / NumPad 1-9 → `SelectVisibleOption` (while
  typing: finishes it). Left click with no answers shown → `AdvanceOrSkip`. Optional `BindWidgetOptional`
  `SpeakerText`, `LineText`. BP events Line Started / Line Text Updated / Line Finished / Show Options / Hide
  Options / Option Highlighted / Choice Timer Updated; callable `AdvanceOrSkip`, `SelectVisibleOption`,
  `HighlightVisibleOption`, `IsTyping`, `AreOptionsShown`. Editor spec `Docs/Dialogue_Setup.md`
  (`WBP_Dialogue`, `WBP_DialogueOption`, `DLG_Test`, `BP_TestTalker`). Editor setup done Dec 12 2026, tested in PIE
  Dec 13 2026 (works):
  - `/Game/UI/Dialogue/WBP_DialogueOption`: non-focusable transparent Button `OptionButton` → `OptionText`
    (DroidSansMono 22, colour (1, 0.97, 0.9)). Vars `VisibleIndex`, `Dialogue`, `Option`, `Label`.
    `Setup(InDialogue, InOption, InVisibleIndex)`: Label = "N. text", button disabled when locked.
    `SetHighlighted(bHighlight)` tints the whole widget (normal 0.9 / highlighted 1 + "> " / locked 0.5 grey at
    alpha 0.5). Clicked / Hovered → Select / Highlight Visible Option.
  - `/Game/UI/Dialogue/WBP_Dialogue` (parent HorrorDialogueWidget): `RootCanvas` (Visible) → `BottomPanel` (Border,
    anchors y 0.72..1, black 55 %, padding 40 / 24) → `DialogueBox`: `SpeakerText` 18 (#E8C872), `LineText` 24
    (auto wrap), `ChoiceTimer` (4 px, Collapsed), `BottomRow` [`OptionsBox`, Spacer (fill), `ContinueHint` ▼
    (Roboto 16 grey)]. `OptionWidgets` array; events per the spec. No blink animation yet.
  - Project Settings → Horror Template → Dialogue Widget Class = `WBP_Dialogue`.
  - `/Game/Dialogue/DLG_Test`: graph built by pasting generated node text into the asset editor (the compiled
    `Nodes` are VisibleAnywhere, MCP can't write them; generic graph tools only take Blueprints). Node ids came out
    `Node_1..8`.
  - `/Game/Blueprints/Test/BP_TestTalker`: parent **`AInteractiveObject`** (MCP can't add an interface to a BP), so
    the prompt is `InteractionText` "Talk", the outline comes from the base class, and the `Interacted` event goes
    Cast To HorrorMainPlayerController → Get Conversation → Start Conversation (Dialogue, no widget class).
    Components: `Capsule` (root, 34 / 88, BlockAllDynamic), `Mesh` (`SKM_Manny_Simple`, single node `MM_Idle`
    looping, z -88 / yaw -90, no collision), `Dialogue` (`DLG_Test`, "Stranger", `head`, no babble sound - none in
    the project). Placed in `Lvl_StalkerTest` as `TestTalker` at (400, 800, 90) facing the PlayerStart; the
    stalker stays active (its route is in rooms B / C).
- Default sounds (Dec 17 2026, audio pass; editor spec `Docs/Audio_Setup.md`; user picked "synthetic + hook-up") —
  `UHorrorProjectSettings` category **Default Sounds** (Phone / Messages / Calls / Camera / Power / Items / Player /
  Menu / Scares): 35 `TSoftObjectPtr<USoundBase>` (PhoneRaise / Stow / Navigate / Select / Back / BuzzSound,
  MessageNotification / Received / SentSound, CallRing / Answer / HangUpSound, CameraShutter / Zoom / Mode /
  ErrorSound, FuseLidOpen / LidClose, PowerDown / PowerUp, FuseSwitchFlip / Mistake / SwitchReset / SolvedSound,
  LightSwitchClickSound, LampFlicker / LampHumSound, FlashlightOn / OffSound, ItemPickupSound, HeartbeatSound,
  MenuHover / Click / BackSound, JumpscareSound). Free functions in `namespace HorrorDefaultSounds` (HorrorSettings.h,
  outside the UCLASS so UHT never sees the member pointers): `Fill(TObjectPtr<USoundBase>& Slot, FSetting Default)`
  (`FSetting` = `TSoftObjectPtr<USoundBase> UHorrorProjectSettings::*`; only fills an EMPTY slot, `LoadSynchronous`)
  and `PlayUI(ctx, FSetting)` (PlaySound2D, bIsUISound true). Filled in BeginPlay of `UHorrorPhoneComponent`,
  `UHorrorMessagesComponent`, `UHorrorPhoneCallComponent`, `UHorrorPhoneCameraComponent`, `AFuseBox`, `ALightSwitch`,
  `ULampComponent`, `UFearComponent`, `AStalkerCharacter` (first line, before the preset), `AJumpscareActor`; lazily in
  `ALightItem::UseItem` and `AItemBase::PlayPickupSound`. A sound set on the BP / instance always wins; there is
  no per-instance opt-out (set a silent sound). New slots:
  - `UHorrorPhoneComponent::BuzzSound`: TickComponent plays it (2D) once per vibration second, when
    `Fmod(WorldTime, 1) < 0.15` and the second changed (`LastBuzzSecond`) - same clock as the 0.4 s shake in the pose.
  - `ULampComponent::HumSound` + `HumVolume` 1 (category Lamp|Sound): `UpdateHum(Brightness)` from `ApplyBrightness`;
    `SpawnSoundAttached` on the owner's root (bAutoDestroy false, `HumComponent` Transient) the first time it glows,
    volume = HumVolume × brightness (min 0.01 while flickering, so dark flicker steps keep the loop), Stop when dark
    and not flickering, Stop in EndPlay. The asset needs an attenuation (ATT_Synth_Hum).
  - `ALightItem::TurnOnSound` / `TurnOffSound` (Item|Sound): only from `UseItem` when the state really changed
    (not loads, stashing, flat battery), `PlaySoundAtLocation` at the item. Phone LED (flashlight app) stays silent
    apart from the app's Select sound.
  - `AItemBase::PickupSound` (Item|Sound) + `PlayPickupSound()` (2D, not UI), called by
    `UInteractionComponent::ConfirmPickup` right after `AddItemActor` succeeds (not on load restores).
  - `UHorrorMenuWidget::PlayMenuSound(ctx, EHorrorMenuSound Hover / Click / Back)` (static BlueprintCallable);
    `NativeOnKeyDown` plays Back before calling `Back()`.
  - Footsteps (added the same day): `UHeadBobComponent` slots `FootstepVariants` / `SprintFootstepVariants`
    (TArray) + `LandingFootstepSound` + `VolumeVariation` 0.12; settings `FootstepWalkSounds` / `FootstepSprintSounds`
    (TArray of soft refs, `HorrorDefaultSounds::FillArray` - fills only an EMPTY array, skips missing) +
    `FootstepLandingSound`. `PlayFootstep(Volume, Loudness, bSprint, bLanding)`: the surface's `FootstepSounds` entry
    wins, else `PickFootstepVariant` (landing sound; sprint pool when SprintAlpha > 0.5 and not crouched, else walk
    pool; random, never the same index twice - `LastFootstepIndex`), else `DefaultFootstepSound`. Pitch ± PitchVariation,
    volume ± VolumeVariation. No physical surface types exist yet, so every floor uses the variants.
- Synthetic sounds (Dec 17 2026): `SourceArt/Audio/gen_audio.py` (numpy only, fixed seeds,
  `python gen_audio.py [out_dir] [S_Name ...]`) writes 40 WAVs (44.1 kHz 16-bit) to
  `SourceArt/Audio/<Category>/S_<Category>_<Name>.wav`: Phone (Raise, Stow, Navigate, Select, Back, Buzz), Msg
  (Notification, Received, Sent), Call (Ring - one ~2 s ring, the component repeats it every RingInterval 3.5 s;
  Answer, HangUp), Cam (Shutter, Zoom, Mode, Error), Fuse (LidOpen, LidClose, PowerDown, PowerUp, SwitchFlip,
  Mistake, SwitchReset, Solved), Light (SwitchClick, Flicker, Hum_Loop, FlashlightOn / Off), Item (Pickup), UI
  (Hover, Click, Back), Player (Heartbeat_Loop, 75 bpm), Amb (RoomTone_Loop 30 s, Drone_Loop 40 s, stereo), Music
  (Tension_Loop 24 s, Chase_Loop 8 s at 120 bpm, ChaseSting), Stalker (Jumpscare). Loops are seamless: noise is
  shaped circularly in the FFT domain, tones snapped to whole periods (`loop_freq`), hits wrapped (`place_wrap`).
  Step (synthetic stand-ins: `Wood_Walk_01..08`, `Wood_Run_01..06`, `Wood_Land`, `Concrete_Walk_01..06`,
  `Concrete_Run_01..04`, `Concrete_Land`; v2 of the same day, physically inspired: contact force pulse (sharp heel
  rise, then the weight) convolved with a floor impulse response (`Floor`: board modes + decaying noise bands, poor
  low radiation), heel click, grainy sole scuff (grit on concrete), 30 % of wood walks with a stick-slip creak, then
  a small room (`Room`: early reflections + tail, 22 % wet); heel then toe; 0.6 s, landing 0.9 s). Wood is the default set; concrete is
  imported for a later surface setup. Voices, breathing, door creaks, paper, hiding are NOT generated (need
  recordings; their slots are unchanged). Imported to `/Game/Audio/Synth/<Category>/` (SC_Effects, Music → SC_Music; Fuse / light
  switch / flicker / flashlight → `ATT_Synth_Small`, hum → `ATT_Synth_Hum`, the rest 2D), ambience as Ambient Sound
  actors in `Lvl_StalkerTest` / `Lvl_MainMenu`.
  Editor setup done Dec 17 2026 (tested in PIE the same day, OK): 35 Default Sounds + the 3 Threat Music sounds set in
  `DefaultGame.ini`; `WBP_MenuButton` plays Hover / Click first; `Amb_RoomTone` (1.0) + `Amb_Drone` (0.5) in
  `Lvl_StalkerTest`, `Amb_Drone` (0.6, not spatially loaded) in `Lvl_MainMenu`. Only slot overriding a default:
  `BP_Jumpscare_Test` Sound = engine `EndPlayInEditor`.
  Footsteps (same day; v2 WAVs reimported, tested in PIE, OK): 26 sounds in `/Game/Audio/Synth/Step/` (`ATT_Synth_Small`); defaults = `S_Step_Wood_*`
  (8 walk, 6 sprint, landing); `S_Step_Concrete_*` unassigned (for a later surface type). `BP_HorrorPlayerPawn` HeadBob:
  the engine test sounds in Footstep Sounds / Default Footstep Sound were cleared.
- UI fades (Dec 18 2026, polish stage 2 / audit UIX-1, DLG-2, HUD-3, STK-3 panel; editor check `Docs/UIAnim_Setup.md`
  done by Rider; built and tested in PIE by the user Dec 18 2026: "jest dobrze") — `UI/HorrorUIFade.h`:
  - `FHorrorUIFader` (plain C++ member): `FadeTo(Widget, Target, Duration, FinalVisibility?, OnFinished)` on Render
    Opacity with smooth step, on `FTSTicker::GetCoreTicker()` (real delta clamped to 1/15 s, so it runs while paused
    and ignores dilation); end visibility / callbacks run after the loop (a callback may remove the widget);
    `IsFading` / `IsFadingOut` / `Cancel` / `SetFinalVisibility` / `StopAll(bApplyEnd)`. Ticker removed when idle and
    in the destructor.
  - `FHorrorUIFadeWatch`: `Init(Owner, TArray<FHorrorFadedWidget>)` finds children by name (`WidgetTree->FindWidget`,
    missing names logged once at Log), `Refresh()` from the owner's `NativeTick` (runs before the children paint, so
    a child the BP just showed starts at 0 - no flash), `FScope` (RAII, nestable) around C++ → BP event calls:
    children fading out are snapped to their real hidden visibility during the call (BP checks see the truth) and
    put back if the call didn't touch them. Shown → opacity 0 (or where a fade-out left it) → designer opacity.
    Hidden → the old visibility is held as HitTestInvisible (SelfHitTestInvisible if it was HitTestInvisible, so a
    re-show with the BP's usual value is detected), fade to 0, then the hidden visibility the BP set, opacity back.
    Known limit: a hide done inside a BP timer / click is caught in `NativeTick`, after the layout prepass, so an
    auto-sized parent may be one frame off.
  - `FHorrorFadedWidget` (USTRUCT: WidgetName, ShowTime, HideTime; < 0 = settings). `UHorrorUIFadeLibrary::FadeInWidget`
    / `FadeOutWidget` (BP, shared never-destroyed fader; fade-out restores opacity 1 at the end).
  - `UHorrorProjectSettings` **UI Fades**: `bUIFades`, `UIShowTime` 0.15, `UIHideTime` 0.25, `MenuFadeTime` 0.2,
    `PhonePageFadeTime` 0.12, `PhonePageStartOpacity` 0.3, `DialogueFadeInTime` 0.25, `ContinueHintBlinkTime` 1.0,
    `ContinueHintMinOpacity` 0.25.
  - `UHorrorHUDWidget`: ctor, `FadedWidgets` (HUD|Fades) default SubtitlePanel, WBP_PickupItemInfo 0.1 / 0.12,
    HidingHints, BreathBar, ControlHintText, PhoneBanner, CallBanner, JournalToast, ReadingPanel, JournalPanel,
    SceneText 0.6 / 0.8 (`WBP_HUD` class default: the real widget, `FadeInfo_Text`), GameOverPanel 1.5 / 0 (the "1.5 s fade by hand" is now C++), ChapterEndPanel 1.5 / 0 (Dec 19 2026). Every BP event call
    is wrapped in a scope (the formerly inline Show/Hide Scene Text, Control Hint, Subtitle, Game Over moved to the .cpp).
  - `UHorrorMenuWidget`: overrides virtual `UWidget::SetVisibility` (no UFUNCTION on the override): show → fade in;
    hide → `HitTestInvisible` + fade out, then `Super::SetVisibility(pending)`; nothing fades in the frame the screen
    was built (`ConstructedFrame` = `GFrameCounter` set before the Construct graph). `PlayFadeIn` (also in
    `NativeConstruct`), `FadeOutAndRemove`, `IsClosing`, `CancelClose`, class default `bFadeScreen`.
    `AHorrorMainPlayerController`: Close Pause Menu → `FadeOutAndRemove` + unpause at once; `IsPauseMenuOpen` is false
    while closing; Open while closing → `CancelClose`; Open → `PlayFadeIn`.
  - `UHorrorPhoneWidget`: ctor, `FadedWidgets` (Phone|Fades: NotificationBanner, InCallOverlay, TorchDim 0.2 / 0.2),
    `PlayPageTransition()` (whole screen opacity min(current, start) → 1). Called in `UHorrorPhoneComponent::OpenAppAt`
    / `CloseApp`, Messages `OpenChat` / Back to contacts, Gallery photo open / back, Journal `ShowEntry` (open + page
    turn) / Back. Not on list refreshes.
  - `UHorrorDialogueWidget`: `NativeOnActivated` fades the view in; `BindWidgetOptional` `ContinueHint` (UWidget, `BlueprintReadOnly` because the WBP graph reads it)
    blinks (cosine, real time) while shown, opacity 1 when hidden / deactivated.
  - UMG facts checked in 5.9 source: `UWidget::SetVisibility` / `RemoveFromParent` virtual (`UUserWidget` overrides
    SetVisibility and broadcasts OnVisibilityChanged); `UUserWidget` has class meta `DisableNativeTick`, a WBP ticks
    natively only per `ClassRequiresNativeTick` / BP Tick / latent actions / animations (WBP_HUD, WBP_Phone have a BP
    Tick); frame order: world tick → Slate input → Slate widget tick + paint → FTSTicker; `NativeConstruct` runs after
    the cached Slate widget is set (`IsConstructed()` true).
- Phone polish: battery and clock (Dec 18 2026, polish stage 5 / audit PHN-2, PHN-3, PHN-4, MSG-1; user's picks =
  the recommended options; editor setup `Docs/PhonePolish_Setup.md`; built and set up in the editor Dec 18 2026, see "Editor setup" below; tested by the user Dec 18 2026):
  - `UHorrorPhoneComponent` battery: `ScreenBatteryDrain` 0.05 %/s while Using / Call (on top of the LED timer, the
    camera's Night drain and flash cost). `UpdatePower` (each tick with the phone actor): battery ≤ 0 (not infinite) →
    `EnterDeadState` (CloseApp, LED off, a call leaves the ear via `EndCallHold`, Using → `ShowDeadScreen` else the
    screen off, `ShutdownSound`, `OnBatteryDeadChanged(true)`); dead and ≥ `MinBootBattery` 2 → `LeaveDeadState`
    (screen on, `PushAllToWidget`, broadcast false). `ShowDeadScreen`: `AHorrorPhone::SetScreenOn(true)` + widget
    `ShowBatteryEmpty(true)` for `DeadScreenTime` 1.5 s, then `ShowBatteryEmpty(false)` + `SetScreenOn(false)` (the widget
    component hidden = the dark glass of SM_Phone). Raising a dead phone (SetMode Stowed → Using) shows it again;
    stowing hides it. Dead: Navigate / Select / OpenApp / OpenAppAt / SetFlashlightOn(true) / BeginCallHold refused,
    Back / TAB stow as usual. `LowBatteryWarnings` {15, 5}: crossing a level downwards → `LowBatterySound` + widget
    `ShowLowBatteryWarning(true, Percent)` for `LowBatteryPopupTime` 3 s; `AHorrorPhone::SetLowPowerDim(IsBatteryLow)`
    multiplies the screen tint by `LowBatteryScreenScale` 0.75. `bBatteryDead` is derived (BeginPlay / load: battery ≤ 0).
    API: `IsBatteryDead`, `CanReceiveCalls` (available, not dead, not on a charger), `IsOnCharger`, `GetCharger`,
    `PlaceOnCharger(Charger, bInstant)`, `TakeFromCharger`, delegate `OnBatteryDeadChanged(bDead)`. `CanUsePhone` is
    false while on a charger. `UpdateClock` + `UpdateCharging` run before `EnsurePhone` (work without a pawn).
  - Clock: `ClockMinutes` (0..1440, SaveGame), `bClockRunning` (SaveGame), `ClockOverride` (SaveGame). BeginPlay sets the
    start time from `UHorrorProjectSettings` **Phone|Clock** (`PhoneClockStartHour` 23, `PhoneClockStartMinute` 40,
    `PhoneClockSpeed` 1 clock min per real min, 0 = scripts only, `bPhoneClock24Hour`) unless a load came first
    (`bClockFromSave`). `UpdateClockText` on a new minute → `ClockText` ("%02d:%02d" or "h:mm AM/PM", or the override)
    → widget `ClockChanged`. `SetPhoneTime(H, M)`, `AdvancePhoneTime(Minutes)` (wraps, negative ok), `SetClockRunning`,
    `GetPhoneTime`; `SetClockText` parses "H:MM"/"HH:MM" (24 h) into `SetPhoneTime`, other text = override, empty =
    clear. Messages / calls / photos still read `GetClockText()` when they happen. Dialogue action
    `UDialogueAction_SetPhoneTime` ("Set Phone Time": bAdvance, Hour, Minute, AdvanceMinutes) in StoryDialogueActions.
    Console: `Horror.Phone.SetBattery <0-100>`, `Horror.Phone.SetTime <text>` (FAutoConsoleCommandWithWorldAndArgs).
  - `AHorrorPhone`: `SetScreenOn` / `IsScreenOn` (Screen `SetVisibility`), `SetLowPowerDim`, `LowBatteryScreenScale`;
    tint applied in `ApplyScreenTint`.
  - `UHorrorPhoneWidget`: events `ShowBatteryEmpty(bShow)`, `ShowLowBatteryWarning(bShow, Percent)`; Faded Widgets
    defaults + `LowBatteryPopup`, `BatteryEmptyPanel` (0.15 / 0). `PushAllToWidget` also sends ShowBatteryEmpty.
  - `UHorrorPhoneCallComponent`: `StartPhoneCall` while `!CanReceiveCalls()` → `QueueCall` (one pending call: contact,
    conversation, ring time, can decline; a newer one replaces it; Transient, not saved), returns true. Idle tick rings
    it when the phone can. Ringing and the phone can't receive any more → back to pending with the remaining ring time
    (no log entry). Connecting with a dead phone → `CancelCall`. `ResetCall` clears the pending call.
  - `UHorrorMessagesComponent`: the whole tick pauses while the phone is dead (chats wait). MSG-1: at the end of
    ContactTyping, `TypingPauseChance` 0.3 (at most `MaxTypingPauses` 1 per node, `FHorrorPhoneThread::TypingPauses`,
    reset in `ResetRunningState`) → back to Waiting for `TypingPauseMin..Max` 1.5..4 s, then typing again.
  - `AHorrorPhoneCharger` (`Phone/`, `: AInteractiveObject`, ticks every 0.25 s): `ChargerMesh` root, `PhoneMesh`
    (NoCollision, visible = `bHoldsPhone`), `StatusLight` (point light, radius 40, no shadows; `ChargingColor` /
    `FullColor` at 100 %, on only while `IsCharging` = holds + `UPowerSubsystem::IsCircuitPowered(PowerCircuit)`).
    `ChargeRate` 1 %/s (the phone component charges in `UpdateCharging`). `bHoldsPhone` EditAnywhere + SaveGame; Tick
    claims the phone when it should hold it and the component has no charger (start state / load; a phone on another
    charger clears it). Prompts `PlaceText` "Charge phone", `TakeText` "Take phone ({0}%)", `TakeNoPowerText`.
    `IsInteractionAvailable`: holds, or the player has the phone and it isn't on a charger. `SetPhoneOnCharger(bool)`
    (script, no sound), BP event `Phone Changed(bPhoneHere)`, `PlugSound` (default `PhoneChargerSound`).
    `OnSaveDataLoaded`: not holding but the component points here → `TakeFromCharger`.
  - `AHorrorBatteryPickup` (`Items/`, `: AInteractiveObject`): `BatteryMesh`, `ChargeAmount` 100, `bChargesFlashlight`
    (emptiest non-infinite `ALightItem` below 100 in `UInventoryComponent::GetItems`), `bChargesPhone` (off),
    `bUsedUp` SaveGame (hidden, no collision, no highlight). `IsInteractionRefused` when nothing needs it →
    Denied Comment "I don't need these yet." (bOnlyOnce off). `ALightItem::RechargeBattery(Amount)` (new).
  - Settings Default Sounds|Phone: `PhoneLowBatterySound`, `PhoneShutdownSound`, `PhoneChargerSound`.
  - Editor setup (Dec 18 2026, compiled + saved, checked in PIE by Claude):
    - `WBP_Phone` (`RootOverlay`): `LowBatteryPopup` (top centre, 64 px, 460 × 120; `LowBatteryTitle`, `LowBatteryText`
      "{Percent}% remaining") and, topmost, `BatteryEmptyPanel` (black; red battery icon + `BatteryEmptyText`). Both
      Collapsed by default, toggled by the two events.
    - `/Game/Blueprints/InteractablePlace/BP_PhoneCharger`: plug = engine Cube 4 × 6 × 8 cm (the scaled root, so
      `PhoneMesh` / `StatusLight` carry the inverse scale / divided offsets), front = local +X, phone flat with the
      screen up 12 cm in front; `StatusLight` **0.02 cd** (the spec's 0.5 cd lit up the wall).
    - `/Game/Blueprints/Item/BP_BatteryPickup`: engine Cylinder, `M_FuseBox_Accent`.
    - `Lvl_StalkerTest`: `Charger_B` (1440, 12.2, 4.6) yaw 90, Power Circuit `Power.House` (= `FuseBox_B`);
      `Battery_Test` (440, 465, 0.75).
    - Sounds: low battery `S_Phone_Buzz`, shutdown `S_Cam_Error`, charger `S_Light_SwitchClick`.
- Menu focus + camera performance (Dec 18 2026, polish / audit UIX-2 + CAM-1; editor steps `Docs/MenuCamPolish_Setup.md`,
  built and set up, see the open issues below):
  - `UHorrorMenuItemWidget` (`HorrorMenus.h`, abstract): parent for one focusable menu element (`WBP_MenuButton`,
    `WBP_SettingSlider` / `Toggle` / `Choice`). Highlighted = in the focus path (`NativeOnAddedToFocusPath` /
    `NativeOnRemovedFromFocusPath`, so focus on its inner Button / Slider counts) or mouse over
    (`NativeOnMouseEnter` / `Leave`). BP event **Highlight Changed (bNowHighlighted)** (also once after Construct),
    pure `IsHighlighted`. `bFocusOnHover` (on): mouse enter focuses `GetDesiredFocusWidget()`, else the widget when
    `IsFocusable()`, else nothing - `FSlateApplication::SetUserFocus` walks up to the nearest focusable widget, so a
    non-focusable row would focus the whole menu screen. `bPlayFocusSound` (on): Hover menu sound only when the cause
    is `EFocusCause::Navigation` (screen-open focus and mouse play nothing; the BP's On Hovered keeps the mouse sound).
    Engine facts checked: `UUserWidget::NativeOnFocusChanging` fires Added only when newly in the path, so focus moving
    from the user widget to its own child fires nothing; `NativeOnFocusReceived` forwards to the Desired Focus Widget.
  - `UHorrorPhoneCameraComponent`: the capture never has `bCaptureEveryFrame`. `ViewWarmupFrames` (2) captures when
    the view comes up, `PhotoWarmupFrames` (8; flash at least 2) captures after the shutter, then Tick reads the shot
    one frame after the last capture (`ShotFramesLeft`: N..1 = capture, 0 = read, -1 = idle; replaces
    `FlashFramesLeft`). `ViewfinderCaptureInterval` (0) = extra captures while aiming; console
    `Horror.Phone.CaptureInterval` (-1 = component, 0 = shot only, 1 = every frame like before). After more than 10
    frames without a capture `bCameraCutThisFrame` is set (fresh TAA / Lumen history; the engine's eye adaptation
    jumps to its target on a camera cut, `PostProcessEyeAdaptation.cpp` ForceTarget). The capture keeps its own
    Lumen scene data (`AddLumenSceneData` per view state), which is why it warms up. Before (cost): render thread 13-15 ms vs
    8 ms, GPU 8-9 vs 6 ms in the camera view (Dec 13 2026); after (Dec 19 2026, csvprofile): GPU 6.2 ms (9.1 with
    interval 1, 6.5 with interval 3, 6.0 stowed), game thread 13.1 vs 15.8 ms.
  - Editor setup done Dec 19 2026 (the four widgets reparented, compiled + saved). Open issues found in PIE:
    - Fixed: the `WBP_MenuButton` instances in `WBP_MainMenu`, `WBP_Settings`, `WBP_Confirm` and `WBP_Difficulty` had their
      own Is Focusable = off, so the main menu opened with the focus on the screen itself. Now on; gamepad checked in PIE.
      A new menu button instance needs it on too (Desired Focus Widget can't forward to a non-focusable one).
    - `UHorrorMenuItemWidget`: highlighted = focus || mouse over, so a resting mouse + arrows light two buttons.
    - Settings: Down / Up skip the toggle rows and don't reach Reset / Back (Tab does).
    - Settings → Picture (Dec 19 2026, user's PIE screenshot): "Windowed fullscreen" in the Window mode row is wider than
      the space between `WBP_SettingChoice`'s `<` / `>` and runs into both arrows. Layout fix (wider value slot = slider
      width, 12 px padding, value text Clip To Bounds + Ellipsis, option texts unchanged) in
      `Docs/SettingChoice_Layout_Fix.md`, waiting for Rider + test.
  - Photos after a light change (fixed Dec 19 2026): the paused capture kept the old Lumen lighting, so a room whose
    power just went out was still lit in the photo. `TakePhoto` now calls `ResetCaptureState` (view state released
    through `bAlwaysPersistRenderingState` off + `GetViewState(0)`; not with capture interval 1) and `UpdateCapture`
    sets Lumen Scene Lighting Update Speed 16, Final Gather 4 and Auto Exposure Speed Up / Down 100 on the capture
    only. Faster Lumen or more frames without the reset don't help; the reset without the fast exposure overexposes lit
    rooms. Checked in PIE against interval 1: dark, lit, flash, right after opening; Night is a little darker
    (mean luma 65 vs 83). A shot takes about 0.2 s.
- Demo chapter (Dec 19 2026; 10-15 min, built from the existing systems; editor work in progress):
  - Story: house-sitting for aunt Carol in a house in the woods, one night; neighbour Mr. Hale (NPC; twist: nobody has
    lived next door for years), glimpses of a watcher (`AHorrorNPC` with VanishWhenUnseen, driven by trigger watch
    rules), a figure only on the photo (OnlyOnPhoto target), bed time skip to 02:13, power trip, shed fuse box, one hunt
    for the car keys, the car = End Chapter → "End of Chapter One" → main menu.
  - Scripting: quest `QD_Demo_HouseSitting` (9 steps, autosave, each grants a `Fact.Demo.*` tag on success) +
    `AHorrorEventTrigger`s with `bTriggerOnStoryTags` and `StoryWorldActions` (no Level BP). Watcher appear / vanish
    = two triggers chained by `Fact.Demo.WatcherTreeline` / `WatcherGarden`.
  - Docs: `Docs/DemoChapter_Design.md` (beats, quest, triggers, texts), editor specs in order
    `Docs/DemoChapter_Map_Setup.md` (`Lvl_Demo_House`, no World Partition, greybox) → `Docs/DemoChapter_Story_Setup.md`
    (contacts, dialogues, notes, keys, quest, triggers, HUD `ChapterEndPanel`, New Game Map) →
    `Docs/DemoChapter_Stalker_Setup.md` (watcher, photo figure, stalker, route, hiding spots, hunt triggers).
  - Sound: `SourceArt/Audio/Door/S_Door_Knock.wav` (synthetic, 5 knocks, 48 kHz mono).
  - Part 1 (map) built Dec 19 2026 per `Docs/DemoChapter_Map_Setup.md`, not played in PIE yet: `/Game/Maps/Lvl_Demo_House`
    (no World Partition, `GM_Horror`), materials in `/Game/Demo/Materials/`. Differences from the spec:
    - Door openings 110.8 wide, header from Z 224 (the size of `BP_Door`'s frame). All four doors have Open Away From
      Player off, so they always open into the house / room.
    - `TV_Stand` Y 345..545 (it blocked the living room arch), shed doorway X 1940..2060 (100 cm got no NavMesh),
      `TP_Stalker_Living` (415, 250, 10) (it was inside `Coffee_Table`), NavMesh bounds from Y -2700 (`TP_Hale_Leave`
      was outside), `Lamp_Shed` X 1900 (its shade hangs at 170 cm), `Bolt_Back` Z 130 (above the handle).
    - `PostProcess` (unbound): the settings of `Lvl_FirstPerson`'s volume (VHS, outline; `Lvl_StalkerTest` has none) plus
      exposure fixed at EV100 0.5 like `Lvl_MainMenu` (with free auto exposure the night looked like dusk).
  - Part 2 (story) built Dec 19 2026 per `Docs/DemoChapter_Story_Setup.md`, checked in PIE by Claude from the key to the
    main menu (one load from the autosave in the Power step), not played by the user yet. Assets in `/Game/Demo/` (Phone,
    Dialogue, Notes, Items, Blueprints, Quests), actors in `Demo/Story` and `Demo/Triggers`, New Game Map =
    `Lvl_Demo_House`, `WBP_HUD` `ChapterEndPanel` (ZOrder 200, in Faded Widgets: the WBP overrides that list, so new C++
    defaults don't reach it). Differences from the spec:
    - Phone Conversation Restarts on for `Trigger_Inside` and `Trigger_Escape` (an unanswered chat would block the next).
    - `Bolt_Back` Y 993, scale Y 0.1: the door's collision hull covered it, so it couldn't be focused.
    - Keys at Z 19.8 / 92.8 (the mesh pivot is above the mesh), `ATT_Synth_Door` (falloff 2500) for the knock.
    - Ending: a 10th quest step (no tag, hidden objective: conversation with Carol finished) follows "Get to the car";
      `Trigger_End` waits for the completed quest's tag `Quest.Demo.HouseSitting`, delay 4 (SMS take 17-33 s).
      `Trigger_EndFallback` (`Fact.Demo.Escaped`, 45 s) ends the chapter when the phone is dead (chats pause then).
    - `Key_Car` starts hidden without collision; `Trigger_CarKeysShow` (`Fact.Demo.PowerBack`, blocked by
      `Fact.Demo.HasCarKeys`, repeatable so it runs again after a load) shows it.
    - `DA_Quest_Test` Auto Start off (it was tracked before the demo quest); start it with `Quest.Start Quest.Test`.
  - Quest graphs can be built with WidgetExecutor: drag from a pin to empty space, type "Step" in the menu (this doesn't
    link), then drag pin to pin; the red error overlay blocks pins under it. Fill a node's `step` from Python with
    `QuestStep.import_text`.
  - Editor Python gotcha: setting a property on a BP component of a placed actor re-creates the component, so get the
    component again before each `set_editor_property`. NavMesh: console `BUILDPATHS` (`RebuildNavigation` isn't enough).
- `HorrorMenus.h` (Dec 10 2026) — `UHorrorMenuWidget` (abstract; `SetIsFocusable(true)` in the constructor;
  `NativeOnKeyDown` Escape / `Gamepad_FaceButton_Right` / `Gamepad_Special_Right` → BlueprintNativeEvent
  `Back`, Handled - nested menus handle their own Back first because key events bubble up from the focus),
  parent of every menu screen. `AHorrorMenuPlayerController` (main menu map; `MenuWidgetClass`,
  `MenuCameraTag` "MenuCamera"): BeginPlay applies the settings, view target = Camera Actor with the tag (else
  the first one), widget at Z 10, UI-only input focused on it, cursor. `AHorrorMenuGameMode`: that controller,
  `DefaultPawnClass` null. Editor spec `Docs/Menu_Setup.md` (sound classes `SC_*` + `SCM_Settings`,
  `MPC_Horror.VhsStrength` in `M_PP_VHS`, `Lvl_MainMenu`, `WBP_MenuButton` / `WBP_Confirm` / `WBP_Settings` /
  `WBP_MainMenu` / `WBP_Pause`, `BP_MainHorrorPlayerController.PauseMenuClass`, HUD subtitle scale). PIE: Esc
  stops play by default - rebind Editor Preferences → Play World → Stop to Shift+Esc to test the pause menu.
  Editor setup done Dec 10 2026 (compiled + saved). The settings-saved-as-zeros bug is fixed per
  `Docs/Settings_Widget_Fix.md` and tested in PIE the same day (defaults, change + reload, tabs / reopen, reset,
  New Game FOV 90):
  - Audio `/Game/Audio/Mix/`: `SC_Master` (children `SC_Music` / `SC_Effects` / `SC_Voice`), `SCM_Settings`. Until the Dec 17 2026
    audio pass the only sound asset was `FirstPersonTemplateWeaponFire02` (`SC_Effects`); synthetic sounds now in
    `/Game/Audio/Synth/` (see "Default sounds" above).
  - `MPC_Horror.VhsStrength` (default 1). `M_PP_VHS`: Emissive = Lerp(clean PostProcessInput0 RGB, VHS_Post, VhsStrength).
  - Project Settings → Horror Template filled (MainMenuMap `Lvl_MainMenu`, NewGameMap `Lvl_StalkerTest`).
  - `/Game/UI/Menu/`:
    - `WBP_MenuButton`: `Label`, dispatcher `Clicked`, `FocusButton`; focusable, forwards focus to its Button.
      Hover = brighter text + "> "; keyboard / gamepad focus has no highlight yet (Dec 18 2026: to be reparented to
      `HorrorMenuItemWidget`, look moved to Highlight Changed, per `Docs/MenuCamPolish_Setup.md`).
    - `WBP_Confirm`: `Ask(Message)`, `Confirmed` / `Cancelled`.
    - Row widgets with `FocusControl`:
      - `WBP_SettingSlider`: Min / Max / Step / DisplayMultiplier / Decimals / Prefix / Suffix, `SetValue` / `GetValue`, `ValueChanged`.
        The value lives in `CurrentValue`. `ApplyToSlider` (PreConstruct, Construct, SetValue) sets min / max / step
        before the value, under the `bApplying` guard. **Gotcha:** `USlider::SetValue` broadcasts `OnValueChanged`
        (engine `Slider.cpp`), so without the guard a programmatic set looks like a user change.
        `UCheckBox::SetIsChecked` doesn't broadcast.
      - `WBP_SettingToggle`: `SetChecked` / `GetChecked`, `Toggled`.
      - `WBP_SettingChoice`: `Options`, `SetOptions` / `SetIndex` / `GetIndex`, `Changed`.
        `ControlBox` (SizeBox 400 px, same as the slider row's 300 + 100) → `ControlRow` [`<`, `ValueText` (Fill, 12 px
        side padding, Clip To Bounds + Ellipsis), `>`] (Dec 19 2026, `Docs/SettingChoice_Layout_Fix.md`).
    - `WBP_Settings`:
      - `Working` is the only source of truth.
        - `Open`: Working = Get Settings → `FillControls`.
        - `FillControls` runs under `bFilling`; row handlers return while it is set.
        - Each row → `SetField_<Field>(Value)`: Set Members in HorrorSettingsData on Working with only that field
          (pin shown via the node's `ShowPinForProperties`), then Set Settings(bSave false).
        - No Make HorrorSettingsData anywhere; `ApplyFromControls` was removed.
        - `ResetToDefaults`: Working = Get Default Settings → Fill → Set Settings.
        - Engine options: `ReadEngineOptions` / `ApplyEngineOptions` (Apply button).
        - Other functions: `ShowTab`.
      - `CloseSettings` = Save Settings + `Closed`.
      - Three tabs.
    - `WBP_MainMenu` and `WBP_Pause`, each with Settings / Confirm children.
      - Pause: Desired Focus = ResumeButton; Back → Resume.
  - `/Game/Blueprints/Menu/`: `BP_MenuPlayerController` (Menu Widget Class = `WBP_MainMenu`) and `GM_MainMenu`.
  - `BP_MainHorrorPlayerController.PauseMenuClass = WBP_Pause`.
  - `WBP_HUD`: `ApplySubtitleScale(Scale)` (22 / 15 × scale), called from Event Settings Changed.
  - `/Game/Maps/Lvl_MainMenu`:
    - Made as a copy of `Lvl_Horror` with its content removed, so it is a World Partition map; its actors are not spatially loaded.
    - Room x 0..500 / y 0..400 / h 280 built from engine cubes, with a window in the far wall.
    - Contents: `SM_Bed`, wardrobe, a desk with a note and the flashlight, `SM_Lamp_Pendant` + a 12 cd / 2600 K point light,
      and a cold spot light outside as moonlight.
    - `MenuCamera` (tag MenuCamera, FOV 75).
    - Unbound PPV with the `Lvl_FirstPerson` VHS values plus `MI_PP_VHS`; exposure fixed at EV100 0.5.
    - GameMode Override = `GM_MainMenu`.
  - No widget animations yet (fades to be added by hand).

**Post process (assets only, no C++)** — in `/Game/Blueprints/Materials/`:
`M_PP_Outline` / `MI_PP_Outline` (item outline, `BL_SceneColorAfterDOF`) and
`M_PP_VHS` / `MI_PP_VHS` (VHS look, `BL_SceneColorAfterTonemapping`, so it runs after
the outline; spec in `Docs/VHS_PostProcess.md`). Both are blendables on the single
unbound Post Process Volume in `Lvl_FirstPerson`, which also carries the VHS built-in
settings (grain, fringe, vignette, bloom, grading, motion blur 0).
Fear wiring (spec `Docs/VHS_Fear.md`, applied Dec 7 2026): `/Game/Blueprints/Materials/MPC_Horror`
(scalar `Fear`, default 0, written by `UFearComponent`) read in `M_PP_VHS` —
`F = Saturate(Fear ^ FearCurve × FearInfluence)` lerps Jitter / Band / Chroma / Scanline /
Noise / PixelHeight (via `If`, 0 stays off) towards their `Fear*` versions (parameter group
`Fear`, 11 params, `MI_PP_VHS` doesn't override them), adds a UV warp (`VHS_UV` input `Warp`)
and a ghost double image (4th `PostProcessInput0` sample lerped into `VHS_Post`'s `Color`),
plus a tunnel-vision vignette in `VHS_Post` (inputs `VigStrength` / `VigRadius` / `VigPulse` /
`VigSoftness`; group `Vignette`: `VignetteStrength` 0 = off when calm, `VignetteRadius` 0.75,
`VignetteSoftness` 0.45; `FearVignetteStrength` 0.95 / `FearVignetteRadius` 0.32 /
`FearVignettePulse` 0.03 heartbeat pulse);
`BP_HorrorPlayerPawn` → Fear → `FearParameterCollection = MPC_Horror`. Tested in PIE.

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
- Plugin wiring (quest log on the controller, quest events, dialogue state provider,
  dialogue actions, HUD quest hook) builds (Dec 7 2026). The SaveKit integration (same
  day: items, inventory, interactive objects, quest log, controller, pawn, save library,
  Quest System settings moved to Project Settings → Game), the `Camera/` module
  (shakes, library, Play Camera Shake dialogue action) and the quest step `bAutoSave`
  (plugin + `UHorrorQuestManagerComponent`) are built and tested (Dec 7 2026), shake retune
  too, as are `UseItemText`, `UForcedLookComponent` and `AJumpscareActor` (Dec 7 2026).
  `UHeadBobComponent` (footsteps too), `UFearComponent` + the VHS fear wiring and jumpscare
  `FearAmount` are tested (Dec 7 2026), as are `UHorrorVisionLibrary`, `UWatchSubsystem`,
  `UWatchableComponent` (Player in events), jumpscare `WatchRule`, `AHorrorEventTrigger`,
  `USceneControlComponent`, `SceneAsyncActions`, interaction blocking and HUD scene text.
  `ADoorActor`, `ADoorBolt`, the `AInteractiveObject` hooks and `Event.Door.*` are tested too.
  Hold interaction (door tap / hold-to-peek) is tested too (Dec 8 2026; `IA_Interact` must have
  no triggers, so Started / Completed map to press / release). The `Power/` module is built and partly
  tested (Dec 8 2026: lamps, switch, outage via trigger, restore); still to check: fuse item, save,
  minigame hook. `IsInteractionAvailable` + the HUD empty-prompt rule are
  tested (Dec 8 2026). The fuse box lid is tested too (Dec 8 2026). Notes + journal (`ANoteItem`,
  `UJournalComponent`, reading in `UInteractionComponent`, pawn `JournalAction` / `DoCancel`, HUD
  `Note Reading Changed` / `Journal Toggled` / `Journal Entry Added`, `Event.Note.Read`) are set up per
  `Docs/Notes_Setup.md` and tested (Dec 8 2026):
  `IA_Journal` (J in `IMC_Default`), pawn `JournalAction`, `/Game/Blueprints/Item/BP_Note`,
  `WBP_JournalEntryButton` (`EntryIndex`, `OnEntryClicked(Index)`), and in `WBP_HUD`: `ReadingPanel`,
  `JournalPanel` (functions `ShowJournalEntry`, `RefreshJournalPage`, `BindEntryButton`,
  `SetReadImageTexture`, `ApplyNoteInspectHint` - "Click [E] to read" after the inspection hints),
  `JournalToast` (shown 2.5 s via Retriggerable Delay; no fade animation yet). Note text moved into
  `UNoteData` assets (`ANoteItem::NoteData`, journal entries keep a soft `NoteData` ref + a refreshed
  `Content` copy) - compiled into the editor and migrated per `Docs/NoteData_Setup.md` (Dec 8 2026):
  `/Game/Blueprints/Item/Notes/DA_Note_Example`, `BP_Note` → Note Data = it. Tested (Dec 8 2026). Drop /
  throw (`AHorrorPlayerPawn` `DropAction` + `DropHeldItem`, `UInventoryComponent::DropItemActor`,
  `AItemBase` impact sound / `Item Dropped` / `Item Impact`) is compiled into the editor and set up per
  `Docs/Drop_Setup.md` (Dec 8 2026, mass scaling of throws included): `IA_Drop` (G in `IMC_Default`), pawn `DropAction`, `WBP_HUD`
  `ThrowCharge` bar (160 × 6 under the crosshair) driven by Event Tick → `UpdateThrowCharge` (pawn cached
  in `CachedPawn`, cast only when the owning pawn changes; visibility set only on change). Tested (Dec 8 2026). Item meshes all have convex simple collision + `BlockAllDynamic`; `BP_Key` still uses the
  engine placeholder mesh `VivePreControllerMesh`. Crouch (pawn
  `CrouchAction` / `bToggleCrouch` / `SetCrouching`, head bob crouch view drop + quieter steps) is compiled
  into the editor and set up per `Docs/Crouch_Setup.md` (Dec 8 2026): `IA_Crouch` (Left Ctrl + C in
  `IMC_Default`), `BP_HorrorPlayerPawn` Crouch Action; the BP doesn't override the C++ movement defaults
  (Can Crouch true, half height 55, speed 90). Tested (Dec 8 2026). Focus zoom (`UFocusZoomComponent`,
  pawn `ZoomAction`) is in the editor and set up per `Docs/Zoom_Setup.md` (Dec 8 2026): `IA_Zoom` (Q in
  `IMC_Default`; Q was removed from `IA_Cancel`, which is Escape only now), `BP_HorrorPlayerPawn` Zoom
  Action. Camera FOV 90 (zoomed 76.5), First Person FOV 70 enabled; no Blueprint sets the FOV at runtime.
  Tested (Dec 8 2026, with the arms zoom fix). Hiding spots
  (`AHidingSpot`, `UHidingComponent`, zoom camera override, pawn input routing, HUD `Hidden Changed` /
  `Breath Changed`) are in the editor and set up per `Docs/Hiding_Setup.md` (Dec 8 2026), not tested in PIE
  yet: `/Game/Blueprints/InteractablePlace/BP_Wardrobe` (DoorB at (100, 0, 0); front = +Y; `DoorAOpenAngle`
  +70 / `DoorBOpenAngle` -70, opposite to the C++ defaults; doors `IgnoreOnlyPawn` (QueryOnly), body
  `BlockAllDynamic`; camera (50, -25, 160) yaw 90, peek (50, -2, 160), exit (50, 72, 0) yaw 90, entry (50, 35, 160); peek tuning Dec 10 2026 (`Docs/Peek_Tuning.md`): PeekDoorAngle 20, PeekLookDoorAngle 40, PeekYaw/PitchLimit 80 / 35, PeekSideShift 15) and `BP_Bed`
  (long side +Y; camera (0, 0, 14) yaw 90, peek (0, 38.5, 14), exit (0, 133.5, 0) yaw 90, entry (0, 75, 22); PeekYaw/PitchLimit 70 / 15, PeekSideShift 15, PeekExposure 0.25, LeanExposure 0.55;
  `BlockAllDynamic`).
  Both meshes have one convex hull over the whole piece, so the hide cameras sit inside the collision
  (fine for rendering). `WBP_HUD`: `HidingHints` text (bottom centre) and `BreathBar` (200 × 6, red tint
  below 0.25), both Collapsed by default. Tested Dec 9 2026 including the fixes (peek clearance + door
  crack, body hidden through the exit, curved camera flight with the automatic entry point). Noise
  (`Events/HorrorNoise.h`; footsteps, item impacts, door sounds) confirmed through the stalker's hearing
  Dec 10 2026. The stalker (`AI/`, `HorrorGameFlow`,
  HUD `Game Over`, the hiding spot inspect API, `UHidingComponent::SetCaught`, door `Rattle` + the leaf
  out of the NavMesh) is written Dec 9 2026; editor spec `Docs/Stalker_Setup.md`. Editor setup done
  Dec 9 2026, tested in PIE Dec 10 2026 (route + randomness, hearing, sight, chase, hiding spots, catch,
  Game Over + reload all working): `/Game/Blueprints/AI/M_Stalker`, `/Game/Blueprints/AI/BP_Stalker`
  (`SKM_Manny_Simple` + `ABP_Unarmed`, mesh Z -88 / yaw -90 / scale 1.08, capsule 34 / 88, Game Over Text
  "They found you", no jumpscare sound yet), `WBP_HUD` `GameOverPanel` (+ `GameOverText`,
  `GameOverLoadingText`, function `ShowGameOverPanel` called from Event Game Over; the 1.5 s fade-in
  animation still has to be added by hand). Test map `/Game/Maps/Lvl_StalkerTest` (GameMode Override
  `GM_Horror`): rooms S (x 0..800, PlayerStart) | open doorway | B (800..1800, wardrobe) | `BP_Door` +
  open gap | C (1800..2800), y 0..1000, 3 m walls (engine cubes, no ceiling), NavMeshBoundsVolume,
  `StalkerRoute_BC` (Loop, 4 points B <-> C through the door, point 1 waits 3 s and looks around),
  `BP_Stalker` on point 0 in C. Light test setup (Dec 10 2026, `Docs/Light_Test_Setup.md`): `Ceiling` (engine
  cube, x −10..2810, y −10..1010, z 300..310, Can Ever Affect Navigation off), night (Directional 0.05 lux, Sky
  Light 0.05, real-time capture), `Lamp_B` (`BP_Lamp` at (1300, 500, 300), light 80 cd / radius 1000) +
  `LightSwitch_B` (`BP_LightSwitch` on the S|B wall at (811, 610, 120), yaw −90), `Lamp_S_Corner` (Point Light
  (60, 940, 150), 15 cd / 600), room C unlit, `Flashlight_Test` (`BP_Flashlight`, (450, 500, 2.5)). Known
  limits: a bolted door doesn't cut the NavMesh (paths go through it, the stalker rattles it and gives up
  that move); no light / darkness in sight checks; no saving of the stalker.
- Saving, known limits: an item being inspected at save time is saved where it floats
  (in front of the camera); `AQuestTriggerVolume`'s consumed state isn't saved (a used
  trigger re-arms after load - harmless unless a Counter objective listens to it); BP
  interactables must mark their own state variables SaveGame and handle `State Restored`;
  Level Blueprint references to a placed item break once it's picked up (it's replaced
  by a copy).
- Hand hold poses: `MM_Flashlight_Hold` is a placeholder from the pistol ADS pose; no
  equip / unequip animation or blend time; left-hand pose branch not in `ABP_HorrorPlayer`.

### Project plugins (`HorrorTemplate/Plugins/`)

Own, game-independent C++ plugins. Each has a `README.md` (Polish) with setup, full API
and examples — read it before using or changing a plugin. They do not depend on game
code; the game depends on them (all three are linked in `Build.cs`).

- **QuestSystem 1.1** (`QuestSystem` runtime + `QuestSystemEditor`) — Gameplay Tag quest
  system with a node graph editor (Add → Gameplay → Quest). A quest
  (`UQuestDefinition`, listed in a `UQuestDatabase` set in Project Settings → Game →
  Quest System) is a graph of steps; each step has objectives (Single Event, Counter,
  Have Amount, Has Granted Tags, Custom BP via `UQuestObjectiveLogic`; C++ types derive
  from `FQuestObjective`) and exits: Success plus any number of branches (e.g. Fail,
  loop back). The game only **reports events** — `UQuestFunctionLibrary::ReportEvent` /
  BP `Report Quest Event` (`FQuestEvent`: tag, amount, context tags, instigator).
  `UQuestManagerComponent` (one per game; location set in settings: PlayerController /
  GameState / PlayerState) holds state, replicates it, grants **world-state tags**
  (`GrantTag` / `RemoveTag` / `HasGrantedTag` — use these as the story flags), exposes
  `FQuestView` + `OnQuestDataChanged` for UI and saves via `ExportSaveData` /
  `ImportSaveData` or `SerializeQuestState(FArchive&)`. Settings: Project Settings →
  **Game** → Quest System (`GetCategoryName` returns `Game`). Helpers: `AQuestTriggerVolume`
  (reports an event when the player enters a box), `UQuestMarkerComponent`. Tag
  conventions: `Quest.*`, `Step.*`, `Objective.*`, `Event.*`, `Fact.*` / `Progress.*`.
  Console: `Quest.Start`, `Quest.Event`, `Quest.SetStep`, `Quest.Dump`, … Step option
  `bAutoSave` → the manager broadcasts `OnSaveRequested(QuestTag, StepTag)` once per
  operation, after all other delegates, when such a step is finished (Success or a branch,
  not when skipped). The plugin doesn't save by itself.
- **DialogueSystem** (`DialogueSystem` runtime + `DialogueSystemEditor`; needs CommonUI)
  — graph dialogues from the Lombard project. `UDialogueAsset` (Line / Option / Branch
  nodes), `UDialogueComponent` on the speaker, conditions (`FDialogueRequirement_*`
  on tags, or BP `UDialogueCondition`), option actions (`UDialogueAction`), view
  `UDialogueMainWidget` (`WBP_DialogueMainWidget` in plugin content; manages input mode
  unless `bManageInputMode = false`), `UTypewriterSubsystem`. Start with
  `UDialogueFunctionLibrary::BeginDialogue`. Tag conditions read an
  `IDialogueStateProvider` found on PlayerState → Controller → Pawn and their
  components — in this game that is `AHorrorMainPlayerController`.
  Changed for this game (Dec 12 2026; plugin files are CRLF): `FDialogueNode` + `Voice` (USoundBase),
  `ChoiceTimeLimit`, `TimeoutOption` (compiled index, INDEX_NONE = end); graph Line node `Voice`,
  `ChoiceTimeLimit`; Option node `bTimeoutChoice` ("On Timeout", first one wins; the compiler and the
  asset→graph import copy them). `UDialogueComponent` presentation fields `SpeakerName`, `BabbleSound`,
  `BabblePitchRange`, `bFaceSpeaker`, `LookAtSocket` ("head"), `GetSpeakerNameFor(Node)`.
  `UDialogueMainWidget`: `virtual NativeShowNode` (default → BP_ShowNode; SetDialogue / HandleNodeEntered call
  it), `GetDialogueComponent()`. In-game view: `UHorrorDialogueWidget`; start: `UHorrorConversationComponent`.
- **SaveKit** (`SaveKit` runtime, MK Studios) — save slots, async save/load, autosave,
  thumbnails, level / World Partition state, respawn of runtime actors.
  `USaveKitSubsystem` (session, `SaveGame`, autosave, load, slots, events such as
  `OnBeforeSave` / full-world-restored). Objects opt in with `ISaveKitSaveable`: every
  `UPROPERTY(SaveGame)` is saved automatically (tagged format, fields inside structs
  need the flag too) plus optional `SerializeCustomData(FArchive&, DataVersion)`.
  Stable actor ids: `USaveKitIdComponent`; saveable actor references:
  `FSaveKitActorRef`. Settings: Project Settings → Plugins → Save Kit
  (`DefaultGame.ini`).

Integration status (tracked in `Docs/ROADMAP.md`, phase 0): built — module deps, quest
log on `AHorrorMainPlayerController`, quest events from pickup and `AInteractiveObject`,
`IDialogueStateProvider` on the controller (granted tags = the one source of truth for
story flags), dialogue actions in `Story/`, HUD `Quests Changed`, and SaveKit:
`ISaveKitSaveable` on items, the inventory, `AInteractiveObject`, the quest log
(`UHorrorQuestManagerComponent`), the controller and the pawn (built and tested Dec 7
2026). `WBP_QuestView` shows the tracked quest (title + step / objectives from
`FQuestView`). The main menu starts (New Game) or loads (Continue) the session through
`UHorrorGameFlowLibrary` (C++ Dec 10 2026, editor setup `Docs/Menu_Setup.md`); story saves come from quest
steps with `bAutoSave`.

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
