// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "StalkerTypes.h"
#include "HorrorDifficulty.h"
#include "SaveKitSaveable.h"
#include "StalkerCharacter.generated.h"

class ADoorActor;
class AHidingSpot;
class AStalkerAIController;
class AStalkerRoute;
class UCameraShakeBase;
class USoundBase;
class UStalkerSoundComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FStalkerStateChangedSignature, EStalkerState, NewState, EStalkerState, OldState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FStalkerEventSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FStalkerSpotCheckedSignature, AHidingSpot*, Spot, bool, bFoundPlayer);

/**
 *  What a save keeps of a stalker besides its transform (SaveKit, filled in OnPreSave).
 *  On load a stalker calms down: chase / search / checks become its route again (from the saved point)
 */
USTRUCT()
struct FStalkerSaveState
{
	GENERATED_BODY()

	/** Filled by a save (false: nothing to restore) */
	UPROPERTY(SaveGame)
	bool bValid = false;

	UPROPERTY(SaveGame)
	bool bPresent = true;

	UPROPERTY(SaveGame)
	EStalkerState State = EStalkerState::Dormant;

	/** A route placed in the level (saved as its path) */
	UPROPERTY(SaveGame)
	TObjectPtr<AStalkerRoute> Route;

	UPROPERTY(SaveGame)
	int32 RouteIndex = INDEX_NONE;

	UPROPERTY(SaveGame)
	int32 PreviousRouteIndex = INDEX_NONE;

	UPROPERTY(SaveGame)
	int32 RouteDirection = 1;

	/** Go To / Leave To target */
	UPROPERTY(SaveGame)
	FVector MoveGoal = FVector::ZeroVector;

	UPROPERTY(SaveGame)
	EStalkerPace MovePace = EStalkerPace::Walk;

	UPROPERTY(SaveGame)
	bool bScriptIgnoresPlayer = false;

	UPROPERTY(SaveGame)
	bool bHideOnArrival = false;
};

/**
 *  The scripted stalker: an enemy that does what the story tells it (walk a route, go somewhere, check a
 *  noise, leave) and reacts on its own when it notices the player (chase, search, look into hiding spots).
 *  The brain is AStalkerAIController (set automatically); this actor holds the settings and the script API.
 *
 *  Senses (off while Dormant / Leaving / Catching):
 *   - Sight: a cone (SightRange, SightHalfAngle) plus a small all-round radius (CloseSenseRadius), blocked
 *     by walls and closed doors. Seeing fills Awareness - faster up close, slower far away and when the
 *     player crouches. Half aware = it comes to look; full = Chase. A hidden player is never seen.
 *     Light: in the dark the range shrinks and noticing slows (DarkVisibility); a switched-on flashlight
 *     lights its holder (CarriedLightLevel), and its beam on the stalker is seen from far away whichever way
 *     it faces: it turns and comes at once, and notices fast (BeamSightRange, BeamNoticeScale).
 *     bNoticesLightSpots: it also sees where the beam lands (a lit patch on a wall in the next room) and
 *     comes to check it.
 *   - Hearing: every UHorrorNoiseSubsystem noise (footsteps, doors, dropped items, hiding, gasps).
 *     Heard when closer than HearingRange × loudness (× WallHearingScale through walls). It goes to
 *     check the noise, then searches the area.
 *  Hiding spots: if it saw the player get in (WitnessTime) or heard the gasp of a held breath running out,
 *  it goes straight there and pulls the player out. Otherwise it looks into nearby spots while searching
 *  (HidingSpotCheckChance) and finds the player inside with FindChance - much lower while the breath is held.
 *  Doors: it opens them itself (fast while chasing); a bolted door stops it - it rattles it and gives up.
 *  Catch: within CatchRange (or found in a hiding spot): the player's view snaps to its face, jumpscare
 *  sound + shake + fear, then Game Over (UHorrorGameFlowLibrary) reloads the newest save.
 *
 *  Difficulty (UHorrorDifficultySubsystem): Easy = the Intelligence preset one level lower, Hard = one higher
 *  (clamped to Super Stupid .. Genius); None (hand-set values) and bAffectedByDifficulty off are not changed.
 *  Spawning from a script: SpawnStalker / SpawnStalkerAt with a Blueprint subclass.
 *  Saved (SaveKit): transform, shown / hidden, state, route + point, Go To / Leave To target, intelligence.
 *  Placed stalkers are restored in place, spawned ones are spawned again, destroyed ones stay destroyed. After
 *  a load it calms down (chase, search, checks -> back to its route) and is blind and deaf for PostLoadGraceTime.
 *  Sounds: the "Sounds" component (footsteps, breathing, voice); chase / tension music: UHorrorThreatMusicSubsystem.
 *
 *  Needs a NavMeshBoundsVolume over the level. Debug: console "Horror.Stalker.Debug 1".
 */
UCLASS(Blueprintable)
class HORRORTEMPLATE_API AStalkerCharacter : public ACharacter, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	AStalkerCharacter();

	// ---------- spawning

	/**
	 *  Spawns a stalker of StalkerClass (e.g. your BP_Stalker) standing on the floor at Location (snapped to the
	 *  NavMesh when one is near; pass a point on the floor). Route: walked from the start (empty = it stands).
	 *  bStartActive off = Dormant until Activate / a command. Returns null when it could not spawn.
	 *  Not saved by SaveKit: spawn it again from the script after a load if needed
	 */
	UFUNCTION(BlueprintCallable, Category = "Stalker", meta = (WorldContext = "WorldContextObject", DeterminesOutputType = "StalkerClass"))
	static AStalkerCharacter* SpawnStalker(const UObject* WorldContextObject, TSubclassOf<AStalkerCharacter> StalkerClass,
		FVector Location, FRotator Rotation, AStalkerRoute* Route = nullptr, bool bStartActive = true);

	/** Spawn Stalker at an actor's location and yaw (e.g. a Target Point placed on the floor) */
	UFUNCTION(BlueprintCallable, Category = "Stalker", meta = (WorldContext = "WorldContextObject", DeterminesOutputType = "StalkerClass"))
	static AStalkerCharacter* SpawnStalkerAt(const UObject* WorldContextObject, TSubclassOf<AStalkerCharacter> StalkerClass,
		AActor* SpawnPoint, AStalkerRoute* Route = nullptr, bool bStartActive = true);

	// ---------- script commands

	/** Wakes it up: shows it and starts its default behaviour (the route if it has one, else standing) */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void Activate();

	/** Stops everything (Dormant). bHide: also invisible and without collision (gone until Appear At / Activate) */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void Deactivate(bool bHide = false);

	/** Teleports it there and shows it. bActivate: also start its default behaviour */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void AppearAt(FVector Location, FRotator Rotation, bool bActivate = true);

	/** Walks Route (becomes its default behaviour). bStartAtNearest: start from the closest point, else point 0 */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void FollowRoute(AStalkerRoute* Route, bool bStartAtNearest = true);

	/** Goes to Location, then stands there (On Arrived). bIgnorePlayer: doesn't see or hear anything on the way */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void GoTo(FVector Location, EStalkerPace Pace = EStalkerPace::Walk, bool bIgnorePlayer = false);

	/** Goes to check Location (as if it heard something there), then searches around */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void Investigate(FVector Location);

	/** Walks around Center for Duration seconds, looking into hiding spots now and then */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void SearchArea(FVector Center, float Radius = 800.0f, float Duration = 20.0f);

	/** Goes to Spot and looks in. bKnowsPlayerInside: finds the player for sure (if they are in there) */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void CheckHidingSpot(AHidingSpot* Spot, bool bKnowsPlayerInside = false);

	/** Starts chasing the player right away, wherever they are */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void StartChase();

	/** Walks to Location without looking at anything, then (bHideOnArrival) disappears - Deactivate(true) */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void LeaveTo(FVector Location, bool bHideOnArrival = true);

	/** Stops where it is and stands (senses stay on) */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void StandStill();

	// ---------- queries

	UFUNCTION(BlueprintPure, Category = "Stalker")
	EStalkerState GetStalkerState() const;

	UFUNCTION(BlueprintPure, Category = "Stalker")
	bool CanSeePlayer() const;

	/** 0 = nothing noticed .. 1 = chasing */
	UFUNCTION(BlueprintPure, Category = "Stalker")
	float GetAwareness() const;

	UFUNCTION(BlueprintPure, Category = "Stalker")
	AStalkerAIController* GetStalkerController() const;

	/**
	 *  Switches the intelligence preset now (a script can make it smarter mid-game). None keeps the current
	 *  values. The difficulty still shifts it (see Get Effective Intelligence)
	 */
	UFUNCTION(BlueprintCallable, Category = "Stalker")
	void SetIntelligence(EStalkerIntelligence NewIntelligence);

	/** The intelligence as set (Normal difficulty) */
	UFUNCTION(BlueprintPure, Category = "Stalker")
	EStalkerIntelligence GetIntelligence() const { return Intelligence; }

	/** The intelligence in use: Intelligence shifted by the difficulty (Easy -1, Hard +1, clamped); None stays None */
	UFUNCTION(BlueprintPure, Category = "Stalker")
	EStalkerIntelligence GetEffectiveIntelligence() const;

	/** Intelligence shifted by a difficulty: Easy -1, Hard +1, clamped to Super Stupid .. Genius; None stays None */
	UFUNCTION(BlueprintPure, Category = "Stalker")
	static EStalkerIntelligence GetIntelligenceForDifficulty(EStalkerIntelligence BaseIntelligence, EHorrorDifficulty Difficulty);

	/** Writes the effective preset's values into the settings (nothing for None) */
	void ApplyIntelligencePreset();

	// ---------- events

	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerStateChangedSignature OnStateChanged;

	/** Started chasing */
	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerEventSignature OnPlayerSpotted;

	/** Lost the player and gave up searching */
	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerEventSignature OnPlayerLost;

	/** Reached a Go To / Leave To location */
	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerEventSignature OnArrived;

	/** Reached the end of a Once route */
	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerEventSignature OnRouteFinished;

	/** Looked into a hiding spot */
	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerSpotCheckedSignature OnHidingSpotChecked;

	/** Got the player (the jumpscare is playing) */
	UPROPERTY(BlueprintAssignable, Category = "Stalker")
	FStalkerEventSignature OnCaughtPlayer;

	// ---------- intelligence

	/**
	 *  Preset for the Sight, Hearing, Search and Hiding Spots settings (Super Stupid .. Genius). Picking one in
	 *  the editor fills the settings so you see them; at the start of play they are set again from the preset.
	 *  None = the settings exactly as set by hand. To tune a preset: pick it, then switch to None and change
	 *  the values. Movement, catch and sound settings are never touched
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Stalker|Intelligence")
	EStalkerIntelligence Intelligence = EStalkerIntelligence::None;

	/**
	 *  The game's difficulty shifts the preset: Easy = one level lower, Hard = one higher (Normal = as set).
	 *  Off = always as set (e.g. a scripted scene that must play the same). No effect with None
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Stalker|Intelligence")
	bool bAffectedByDifficulty = true;

	// ---------- start

	/** Active from the start of the level. Off = Dormant until a script calls Activate / a command */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Start")
	bool bStartActive = true;

	/** Route walked from the start (and returned to after a search). Empty = it stands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Start")
	TObjectPtr<AStalkerRoute> StartRoute;

	// ---------- movement

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Movement", meta = (ClampMin = 10, Units = "cm/s"))
	float WalkSpeed = 120.0f;

	/** Checking a noise, searching after a chase */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Movement", meta = (ClampMin = 10, Units = "cm/s"))
	float HurrySpeed = 230.0f;

	/** Chasing. A bit below the player's sprint (400) gives a chance to get away */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Movement", meta = (ClampMin = 10, Units = "cm/s"))
	float ChaseSpeed = 370.0f;

	/** Opens doors locked with a key (it has the keys). Bolted doors always stop it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Movement")
	bool bCanOpenLockedDoors = true;

	/** How fast it throws a door open while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Movement", meta = (ClampMin = 0.05, Units = "s"))
	float ChaseDoorOpenTime = 0.3f;

	// ---------- sight

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, Units = "cm"))
	float SightRange = 1600.0f;

	/** Half of the view cone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 5, ClampMax = 180, Units = "deg"))
	float SightHalfAngle = 55.0f;

	/** Notices the player this close even behind its back (if nothing is between them) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, Units = "cm"))
	float CloseSenseRadius = 150.0f;

	/** Closer than this, one look is enough: chase at once (not when the player crouches) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, Units = "cm"))
	float InstantNoticeDistance = 350.0f;

	/** Seconds of looking at the player until a chase: up close .. at SightRange */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0.05, Units = "s"))
	float MinNoticeTime = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0.05, Units = "s"))
	float MaxNoticeTime = 2.2f;

	/** Crouching player: sight range × this, noticing ÷ this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0.05, ClampMax = 1))
	float CrouchSightScale = 0.6f;

	/** Darkness hides the player (light level from the level's lamps, UHorrorLightSubsystem). Off = always as if lit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight")
	bool bUseLightLevel = true;

	/** Player in pitch dark: sight range × this, noticing ÷ this. Lit = full range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0.05, ClampMax = 1, EditCondition = "bUseLightLevel"))
	float DarkVisibility = 0.3f;

	/** A switched-on flashlight / lamp in the player's hand lights them at least this much (0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bUseLightLevel"))
	float CarriedLightLevel = 0.75f;

	/** Flashlight shone at it (face or body, any facing): it sees the holder up to this far - beyond the reach of the light itself */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, Units = "cm", EditCondition = "bUseLightLevel"))
	float BeamSightRange = 2500.0f;

	/** Flashlight shone into its face: noticing takes this much of the time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0.05, ClampMax = 1, EditCondition = "bUseLightLevel"))
	float BeamNoticeScale = 0.35f;

	/**
	 *  Smart stalker: notices the spot of the player's flashlight on a wall / floor it can see (the next room,
	 *  through a doorway) and comes to check. Off = only a beam shone at the stalker itself counts
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (EditCondition = "bUseLightLevel"))
	bool bNoticesLightSpots = true;

	/** Sees a flashlight spot up to this far */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, Units = "cm", EditCondition = "bUseLightLevel && bNoticesLightSpots"))
	float LightSpotSightRange = 2000.0f;

	/** Seconds the spot has to be in its view before it goes to check (a quick sweep gets away) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, Units = "s", EditCondition = "bUseLightLevel && bNoticesLightSpots"))
	float LightSpotNoticeTime = 0.8f;

	/** A spot in a place lit above this (0..1) doesn't stand out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bUseLightLevel && bNoticesLightSpots"))
	float LightSpotMaxLightLevel = 0.5f;

	/** Awareness at which it comes over to look (below a chase) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0, ClampMax = 1))
	float InvestigateAwareness = 0.4f;

	/** Awareness lost per second while it doesn't see the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sight", meta = (ClampMin = 0))
	float AwarenessDecay = 0.25f;

	// ---------- hearing

	/** A noise of loudness 1 is heard this far; quieter ones proportionally less */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hearing", meta = (ClampMin = 0, Units = "cm"))
	float HearingRange = 1800.0f;

	/** Hearing range through walls / closed doors × this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hearing", meta = (ClampMin = 0, ClampMax = 1))
	float WallHearingScale = 0.5f;

	// ---------- search

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Search", meta = (ClampMin = 100, Units = "cm"))
	float SearchRadius = 800.0f;

	/** Search after losing the player in a chase */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Search", meta = (ClampMin = 0, Units = "s"))
	float SearchTime = 20.0f;

	/** Search after checking a noise and finding nothing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Search", meta = (ClampMin = 0, Units = "s"))
	float InvestigateSearchTime = 8.0f;

	/** Seconds standing at the checked spot / at each search point, looking around */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Search", meta = (ClampMin = 0, Units = "s"))
	float LookAroundTime = 2.5f;

	/** Chance to look into a nearby hiding spot instead of walking to the next search point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Search", meta = (ClampMin = 0, ClampMax = 1))
	float HidingSpotCheckChance = 0.35f;

	/** Heard someone get into a hiding spot (without seeing it): chance it looks into that one */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Search", meta = (ClampMin = 0, ClampMax = 1))
	float HeardHidingCheckChance = 0.75f;

	// ---------- hiding spots

	/** Saw the player this many seconds before they hid = knows which spot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hiding Spots", meta = (ClampMin = 0, Units = "s"))
	float WitnessTime = 1.0f;

	/** Looking into the spot the player is in (without knowing): chance to find them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hiding Spots", meta = (ClampMin = 0, ClampMax = 1))
	float FindChance = 0.7f;

	/** ... while the player holds their breath */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hiding Spots", meta = (ClampMin = 0, ClampMax = 1))
	float FindChanceHoldingBreath = 0.2f;

	/** How far it opens the spot's doors to look in (0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hiding Spots", meta = (ClampMin = 0, ClampMax = 1))
	float InspectDoorAlpha = 0.35f;

	/** Seconds it looks in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Hiding Spots", meta = (ClampMin = 0.1, Units = "s"))
	float InspectTime = 1.8f;

	// ---------- catch

	/** Grabs the player this close (while seeing them) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch", meta = (ClampMin = 30, Units = "cm"))
	float CatchRange = 120.0f;

	/** Bone / socket the player's view snaps to (UE5 mannequin: head) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch")
	FName HeadSocket = TEXT("head");

	/** Played (2D, full volume) when it grabs the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch")
	TObjectPtr<USoundBase> JumpscareSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch")
	TSubclassOf<UCameraShakeBase> JumpscareShake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch", meta = (ClampMin = 0))
	float JumpscareShakeScale = 1.0f;

	/** Fear spike on the catch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch", meta = (ClampMin = 0, ClampMax = 1))
	float CatchFear = 1.0f;

	/** Catch = Game Over (reload the newest save). Off: only On Caught Player fires, the script decides */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch")
	bool bGameOverOnCatch = true;

	/** Seconds of jumpscare before the game over fade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch", meta = (ClampMin = 0, Units = "s"))
	float GameOverDelay = 1.2f;

	/** Shown by the HUD's Game Over event */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Catch")
	FText GameOverText;

	// ---------- sounds

	/** Played at the stalker when a chase starts (a scream). The 2D sting and the music: Threat Music settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound")
	TObjectPtr<USoundBase> ChaseStartSound;

	/** This stalker's own chase loop instead of Project Settings -> Horror Template -> Chase Music (empty = that) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Sound")
	TObjectPtr<USoundBase> ChaseMusic;

	/** Footsteps, breathing, voice */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stalker|Sound")
	TObjectPtr<UStalkerSoundComponent> Sounds;

	// ---------- save

	/** After a save is loaded it neither sees nor hears the player this long (no catch right after loading) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stalker|Save", meta = (ClampMin = 0, Units = "s"))
	float PostLoadGraceTime = 3.0f;

	/** A restore waiting for the controller (the save was applied before possession) */
	bool ConsumePendingRestore();

	const FStalkerSaveState& GetSaveState() const { return SaveState; }

	// ISaveKitSaveable
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;
	virtual void OnPreSave_Implementation() override;
	virtual void OnPostRestore_Implementation() override;

	// ---------- called by the controller

	void NotifyStateChanged(EStalkerState NewState, EStalkerState OldState);
	void NotifyInspecting(AHidingSpot* Spot, bool bStarted);
	void NotifySpotChecked(AHidingSpot* Spot, bool bFound);
	void NotifyCaughtPlayer(bool bPlayerWasHidden);
	void NotifyDoorBlocked(ADoorActor* Door);
	void NotifyNoiseHeard(FVector Location, float Loudness, FName Tag);
	void NotifyNoticedLight(FVector Location);

	/** Shows / hides the body (Deactivate(true), Appear At) */
	void SetPresent(bool bPresent);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(SaveGame)
	FStalkerSaveState SaveState;

	bool bPendingRestore = false;

	/** The difficulty changed (New Game, a loaded save): the preset is applied again */
	UFUNCTION()
	void HandleDifficultyChanged(EHorrorDifficulty NewDifficulty);

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/** State changed (animations, chase music) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Stalker", meta = (DisplayName = "State Changed"))
	void BP_OnStateChanged(EStalkerState NewState, EStalkerState OldState);

	/** Started (true) / stopped looking into a hiding spot (lean / crouch animation) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Stalker", meta = (DisplayName = "Inspecting Hiding Spot"))
	void BP_OnInspecting(AHidingSpot* Spot, bool bStarted);

	/** Grabbed the player (attack animation). bPlayerWasHidden: pulled out of a hiding spot */
	UFUNCTION(BlueprintImplementableEvent, Category = "Stalker", meta = (DisplayName = "Caught Player"))
	void BP_OnCaughtPlayer(bool bPlayerWasHidden);

	/** A bolted door is in the way (it has just rattled it) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Stalker", meta = (DisplayName = "Door Blocked"))
	void BP_OnDoorBlocked(ADoorActor* Door);

	/** Noticed the player's flashlight spot and goes to check it (a head turn, a grunt) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Stalker", meta = (DisplayName = "Noticed Light"))
	void BP_OnNoticedLight(FVector Location);

	/** Heard a noise it reacts to (a head turn, a grunt) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Stalker", meta = (DisplayName = "Heard Noise"))
	void BP_OnNoiseHeard(FVector Location, float Loudness, FName Tag);
};
