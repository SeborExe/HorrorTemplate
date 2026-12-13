// Copyright Epic Games, Inc. All Rights Reserved.

#include "HorrorNPC.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dialogue/DialogueComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HorrorConversationComponent.h"
#include "HorrorGameFlow.h"
#include "HorrorGameplayTags.h"
#include "HorrorNPCController.h"
#include "HorrorVisionLibrary.h"
#include "MonologueComponent.h"
#include "MonologueTypes.h"
#include "QuestFunctionLibrary.h"
#include "QuestManagerComponent.h"
#include "StalkerRoute.h"
#include "WatchableComponent.h"

#define LOCTEXT_NAMESPACE "HorrorNPC"

namespace HorrorNPCPrivate
{
	/** Attention, barks and unseen actions update this often */
	constexpr float AttentionInterval = 0.1f;

	/** Voiced barks stay on screen this long after the voice */
	constexpr float VoiceTail = 0.3f;

	/** The controller, spawning it if the NPC isn't possessed yet (a command right after spawning) */
	static AHorrorNPCController* EnsureController(AHorrorNPC* NPC)
	{
		if (!NPC)
		{
			return nullptr;
		}

		if (!NPC->GetController())
		{
			NPC->SpawnDefaultController();
		}

		return NPC->GetNPCController();
	}

	static float RandomInRange(const FVector2D& Range)
	{
		return FMath::FRandRange(FMath::Min(Range.X, Range.Y), FMath::Max(Range.X, Range.Y));
	}
}

AHorrorNPC::AHorrorNPC()
{
	PrimaryActorTick.bCanEverTick = true;

	AIControllerClass = AHorrorNPCController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// the controller's focus turns the body (walking: along the path; standing: what it faces)
	bUseControllerRotationYaw = false;
	ApplyMovementDefaults();

	// eyes about 160 cm above the floor (capsule half height 88)
	BaseEyeHeight = 72.0f;

	// the interaction trace (Visibility) has to hit it
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	// UE5 mannequin: feet on the capsule's bottom, facing X
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		Body->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -88.0f), FRotator(0.0f, -90.0f, 0.0f));
	}

	Dialogue = CreateDefaultSubobject<UDialogueComponent>(TEXT("Dialogue"));
	Watchable = CreateDefaultSubobject<UWatchableComponent>(TEXT("Watchable"));

	TalkText = LOCTEXT("Talk", "Talk");
}

void AHorrorNPC::ApplyMovementDefaults()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = true;
		Movement->RotationRate = FRotator(0.0f, 220.0f, 0.0f);
		Movement->MaxWalkSpeed = WalkSpeed;
	}
}

void AHorrorNPC::BeginPlay()
{
	Super::BeginPlay();

	DefaultDialogue = Dialogue ? Dialogue->Dialogue : nullptr;
	if (Dialogue && Dialogue->SpeakerName.IsEmpty())
	{
		Dialogue->SpeakerName = NPCName;
	}

	if (USkeletalMeshComponent* Body = GetMesh())
	{
		Body->SetCustomDepthStencilValue(HighlightStencilValue);
		Body->SetRenderCustomDepth(false);
	}

	// spread the NPCs' updates over the interval
	AttentionTimer = FMath::FRandRange(0.0f, HorrorNPCPrivate::AttentionInterval);

	if (!bStartPresent)
	{
		SetPresent(false);
	}
}

void AHorrorNPC::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVoice();

	if (bTalking)
	{
		if (UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this))
		{
			Conversation->OnConversationEnded.RemoveDynamic(this, &AHorrorNPC::HandleConversationEnded);
		}
		bTalking = false;
	}

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- commands

void AHorrorNPC::GoTo(FVector Location, EStalkerPace Pace)
{
	ClearScriptLook();
	if (AHorrorNPCController* AI = HorrorNPCPrivate::EnsureController(this))
	{
		AI->GoTo(Location, Pace);
	}
}

void AHorrorNPC::FollowRoute(AStalkerRoute* Route, bool bStartAtNearest)
{
	ClearScriptLook();
	if (AHorrorNPCController* AI = HorrorNPCPrivate::EnsureController(this))
	{
		AI->FollowRoute(Route, bStartAtNearest);
	}
}

void AHorrorNPC::StandStill()
{
	if (AHorrorNPCController* AI = HorrorNPCPrivate::EnsureController(this))
	{
		AI->StandStill();
	}
}

void AHorrorNPC::LeaveTo(FVector Location, bool bHideOnArrival)
{
	ClearScriptLook();
	if (AHorrorNPCController* AI = HorrorNPCPrivate::EnsureController(this))
	{
		AI->LeaveTo(Location, bHideOnArrival);
	}
}

void AHorrorNPC::AppearAt(FVector Location, FRotator Rotation)
{
	const FRotator Facing(0.0f, Rotation.Yaw, 0.0f);
	TeleportTo(Location, Facing, false, true);
	SetPresent(true);

	if (AHorrorNPCController* AI = HorrorNPCPrivate::EnsureController(this))
	{
		AI->SetControlRotation(Facing);
		AI->StandStill();
	}
}

void AHorrorNPC::SetPresent(bool bPresent)
{
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bPresent)
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
		else
		{
			// no collision: it would fall through the floor
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}
	}

	if (!bPresent)
	{
		StopVoice();
		bPlayerNear = false;
		bLookingAtPlayer = false;
		bBodyTurnedToPlayer = false;

		if (AHorrorNPCController* AI = GetNPCController(); AI && AI->GetNPCState() != EHorrorNPCState::Idle)
		{
			AI->StandStill();
		}
	}
}

void AHorrorNPC::SetAttention(EHorrorNPCAttention NewAttention)
{
	Attention = NewAttention;
	bLookingAtPlayer = false;
	bBodyTurnedToPlayer = false;
	GlanceTimer = 0.0f;
}

void AHorrorNPC::TurnToward(FVector Location)
{
	bScriptFacing = true;
	ScriptFacePoint = Location;
}

void AHorrorNPC::TurnAwayFromPlayer()
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn)
	{
		return;
	}

	FVector Away = GetActorLocation() - PlayerPawn->GetActorLocation();
	Away.Z = 0.0f;
	if (!Away.Normalize())
	{
		Away = -GetActorForwardVector();
	}

	TurnToward(GetActorLocation() + Away * 300.0f);
}

void AHorrorNPC::LookAt(FVector Location)
{
	bScriptHeadLook = true;
	ScriptHeadPoint = Location;
}

void AHorrorNPC::ClearScriptLook()
{
	bScriptFacing = false;
	bScriptHeadLook = false;
}

void AHorrorNPC::SetTalkEnabled(bool bEnabled)
{
	bTalkEnabled = bEnabled;
}

void AHorrorNPC::VanishWhenUnseen()
{
	UnseenAction = EHorrorNPCUnseenAction::Vanish;
	UnseenTimer = 0.0f;
}

void AHorrorNPC::AppearWhenUnseen(FVector Location, FRotator Rotation)
{
	UnseenAction = EHorrorNPCUnseenAction::Appear;
	UnseenLocation = Location;
	UnseenRotation = FRotator(0.0f, Rotation.Yaw, 0.0f);
	UnseenTimer = 0.0f;
}

void AHorrorNPC::CancelUnseenAction()
{
	UnseenAction = EHorrorNPCUnseenAction::None;
	UnseenTimer = 0.0f;
}

// ---------------------------------------------------------------- queries

AHorrorNPCController* AHorrorNPC::GetNPCController() const
{
	return Cast<AHorrorNPCController>(GetController());
}

EHorrorNPCState AHorrorNPC::GetNPCState() const
{
	const AHorrorNPCController* AI = GetNPCController();
	return AI ? AI->GetNPCState() : EHorrorNPCState::Idle;
}

bool AHorrorNPC::IsSeenByPlayer() const
{
	return Watchable && Watchable->IsSeen();
}

bool AHorrorNPC::GetHeadLookTarget(FVector& OutLocation) const
{
	if (IsHidden())
	{
		return false;
	}

	bool bHasTarget = false;
	if (bScriptHeadLook)
	{
		OutLocation = ScriptHeadPoint;
		bHasTarget = true;
	}
	else if (bTalking || bLookingAtPlayer)
	{
		if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			OutLocation = PlayerPawn->GetPawnViewLocation();
			bHasTarget = true;
		}
	}

	if (!bHasTarget)
	{
		return false;
	}

	// past the neck's reach: look ahead (the body turns instead, when it does)
	FVector ToTarget = OutLocation - GetPawnViewLocation();
	ToTarget.Z = 0.0f;
	if (!ToTarget.Normalize())
	{
		return false;
	}

	const float CosAngle = FVector::DotProduct(ToTarget, GetActorForwardVector().GetSafeNormal2D());
	return CosAngle >= FMath::Cos(FMath::DegreesToRadians(HeadLookMaxAngle));
}

// ---------------------------------------------------------------- talk

bool AHorrorNPC::CanTalkNow() const
{
	return bTalkEnabled && !bTalking && !IsHidden();
}

void AHorrorNPC::OnInteract_Implementation(APlayerController* InteractingController)
{
	StartTalk();
}

void AHorrorNPC::SetInteractionHighlight_Implementation(bool bHighlighted)
{
	if (USkeletalMeshComponent* Body = GetMesh())
	{
		Body->SetRenderCustomDepth(bHighlighted && CanTalkNow());
	}
}

FText AHorrorNPC::GetInteractionText_Implementation() const
{
	return CanTalkNow() ? TalkText : FText::GetEmpty();
}

UDialogueAsset* AHorrorNPC::PickDialogue() const
{
	const UQuestManagerComponent* QuestLog = UQuestFunctionLibrary::GetQuestManager(this);

	for (const FHorrorNPCDialogue& Entry : Dialogues)
	{
		if (!Entry.Dialogue || (Entry.bFirstTalkOnly && TalkCount > 0))
		{
			continue;
		}

		if (!Entry.RequiredStoryTags.IsEmpty() && (!QuestLog || !QuestLog->HasAllGrantedTags(Entry.RequiredStoryTags)))
		{
			continue;
		}

		if (!Entry.BlockedByStoryTags.IsEmpty() && QuestLog && QuestLog->HasAnyGrantedTags(Entry.BlockedByStoryTags))
		{
			continue;
		}

		return Entry.Dialogue;
	}

	return DefaultDialogue;
}

bool AHorrorNPC::StartTalk()
{
	if (!CanTalkNow() || !Dialogue || UHorrorGameFlowLibrary::IsGameOver(this))
	{
		return false;
	}

	UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this);
	if (!Conversation || Conversation->IsInConversation())
	{
		return false;
	}

	UDialogueAsset* TalkDialogue = PickDialogue();
	if (!TalkDialogue)
	{
		return false;
	}

	Dialogue->Dialogue = TalkDialogue;
	StopVoice();

	AHorrorNPCController* AI = HorrorNPCPrivate::EnsureController(this);
	if (AI)
	{
		AI->BeginTalk(UGameplayStatics::GetPlayerPawn(this, 0));
	}

	bTalking = true;
	Conversation->OnConversationEnded.AddUniqueDynamic(this, &AHorrorNPC::HandleConversationEnded);

	if (!Conversation->StartConversation(Dialogue))
	{
		Conversation->OnConversationEnded.RemoveDynamic(this, &AHorrorNPC::HandleConversationEnded);
		bTalking = false;
		if (AI)
		{
			AI->EndTalk();
		}
		return false;
	}

	BP_OnTalkStarted();
	return true;
}

void AHorrorNPC::HandleConversationEnded(UDialogueComponent* EndedSpeaker)
{
	if (EndedSpeaker != Dialogue)
	{
		return;
	}

	if (UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this))
	{
		Conversation->OnConversationEnded.RemoveDynamic(this, &AHorrorNPC::HandleConversationEnded);
	}

	bTalking = false;
	++TalkCount;

	// no bark right after a talk
	if (const UWorld* MyWorld = GetWorld())
	{
		LastBarkTime = MyWorld->GetTimeSeconds();
	}

	if (AHorrorNPCController* AI = GetNPCController())
	{
		AI->EndTalk();
	}

	FQuestEvent Event(HorrorTags::Event_NPC_Talked);
	if (NPCTag.IsValid())
	{
		Event.ContextTags.AddTag(NPCTag);
	}
	Event.Instigator = UGameplayStatics::GetPlayerController(this, 0);
	UQuestFunctionLibrary::ReportEvent(this, Event);

	BP_OnTalkEnded();
	OnTalkEnded.Broadcast();
}

// ---------------------------------------------------------------- barks

bool AHorrorNPC::SayLine(const FHorrorNPCLine& Line)
{
	if (Line.IsEmpty() || IsHidden())
	{
		return false;
	}

	UMonologueComponent* Monologue = UMonologueComponent::GetMonologue(this);
	if (!Monologue)
	{
		return false;
	}

	// the subtitle goes through the monologue (never over the player character's own line)
	FMonologueLine Subtitle;
	Subtitle.Text = Line.Text;
	Subtitle.Speaker = NPCName.IsEmpty() && Dialogue ? Dialogue->SpeakerName : NPCName;
	Subtitle.Duration = Line.Duration;
	if (Subtitle.Duration <= 0.0f && Line.Voice && !Line.Voice->IsLooping())
	{
		const float VoiceLength = Line.Voice->GetDuration();
		if (VoiceLength > 0.0f && VoiceLength < 60.0f)
		{
			Subtitle.Duration = VoiceLength + HorrorNPCPrivate::VoiceTail;
		}
	}

	if (!Line.Text.IsEmpty() && Monologue->PlayLines({ Subtitle }, EMonologuePlayMode::IfSilent, NAME_None) == 0)
	{
		return false;
	}

	// the voice from its mouth
	if (Line.Voice)
	{
		StopVoice();
		const FName HeadSocket = Dialogue ? Dialogue->LookAtSocket : NAME_None;
		USkeletalMeshComponent* Body = GetMesh();
		const bool bHasHead = Body && !HeadSocket.IsNone() && Body->DoesSocketExist(HeadSocket);
		VoiceComponent = UGameplayStatics::SpawnSoundAttached(Line.Voice, Body ? static_cast<USceneComponent*>(Body) : GetRootComponent(),
			bHasHead ? HeadSocket : NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}

	if (const UWorld* MyWorld = GetWorld())
	{
		LastBarkTime = MyWorld->GetTimeSeconds();
	}
	LastBarkText = Line.Text.ToString();

	BP_OnBarked(Line);
	return true;
}

bool AHorrorNPC::TryBark(const TArray<FHorrorNPCLine>& Lines)
{
	const UWorld* MyWorld = GetWorld();
	if (Lines.IsEmpty() || !MyWorld || MyWorld->GetTimeSeconds() - LastBarkTime < BarkCooldown)
	{
		return false;
	}

	if (bTalking || UHorrorConversationComponent::IsPlayerInConversation(this))
	{
		return false;
	}

	// a random line, not the one said last time (when there is a choice)
	TArray<int32, TInlineAllocator<8>> Candidates;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		if (!Lines[Index].IsEmpty() && (Lines.Num() == 1 || Lines[Index].Text.ToString() != LastBarkText))
		{
			Candidates.Add(Index);
		}
	}

	if (Candidates.IsEmpty())
	{
		return false;
	}

	return SayLine(Lines[Candidates[FMath::RandRange(0, Candidates.Num() - 1)]]);
}

void AHorrorNPC::StopVoice()
{
	if (UAudioComponent* Voice = VoiceComponent.Get())
	{
		Voice->Stop();
	}
	VoiceComponent.Reset();
}

// ---------------------------------------------------------------- tick: attention, barks, unseen

void AHorrorNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AttentionTimer -= DeltaSeconds;
	if (AttentionTimer > 0.0f)
	{
		return;
	}

	const float Step = HorrorNPCPrivate::AttentionInterval - AttentionTimer;
	AttentionTimer = HorrorNPCPrivate::AttentionInterval;

	UpdateUnseenAction(Step);
	UpdateAttention(Step);
}

bool AHorrorNPC::HasLineOfSightTo(const APawn* PlayerPawn) const
{
	const UWorld* MyWorld = GetWorld();
	if (!MyWorld || !PlayerPawn)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorrorNPCSight), false, this);
	Params.AddIgnoredActor(PlayerPawn);

	FHitResult Hit;
	return !MyWorld->LineTraceSingleByChannel(Hit, GetPawnViewLocation(), PlayerPawn->GetPawnViewLocation(), ECC_Visibility, Params);
}

void AHorrorNPC::UpdateAttention(float DeltaSeconds)
{
	AHorrorNPCController* AI = GetNPCController();
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);

	if (IsHidden() || !PlayerPawn || UHorrorGameFlowLibrary::IsGameOver(this))
	{
		bPlayerNear = false;
		bLookingAtPlayer = false;
		bBodyTurnedToPlayer = false;
		if (AI)
		{
			AI->SetFacing(nullptr, FVector::ZeroVector, false);
		}
		return;
	}

	const float Distance = FVector::Dist(GetPawnViewLocation(), PlayerPawn->GetPawnViewLocation());
	const bool bWasNear = bPlayerNear;
	bPlayerNear = Distance <= NoticeDistance && HasLineOfSightTo(PlayerPawn);

	const bool bStanding = AI && AI->IsStanding();
	const bool bReacts = Attention != EHorrorNPCAttention::Ignore && !bTalking;

	// ---------- head and body
	switch (Attention)
	{
	case EHorrorNPCAttention::Stare:
		bLookingAtPlayer = true;
		bBodyTurnedToPlayer = bStareTurnsBody && bStanding;
		break;

	case EHorrorNPCAttention::Normal:
		if (!bPlayerNear)
		{
			bLookingAtPlayer = false;
			bBodyTurnedToPlayer = false;
			break;
		}

		// noticed just now: look right away; then glances and looking away by turns
		if (!bWasNear)
		{
			bLookingAtPlayer = true;
			GlanceTimer = HorrorNPCPrivate::RandomInRange(LookAtPlayerTime);
		}
		else
		{
			GlanceTimer -= DeltaSeconds;
			if (GlanceTimer <= 0.0f)
			{
				bLookingAtPlayer = !bLookingAtPlayer;
				GlanceTimer = HorrorNPCPrivate::RandomInRange(bLookingAtPlayer ? LookAtPlayerTime : LookAwayTime);
				if (!bLookingAtPlayer)
				{
					bBodyTurnedToPlayer = false;
				}
			}
		}

		// far to its side: the whole body turns for this glance
		if (bLookingAtPlayer && bStanding && !bBodyTurnedToPlayer)
		{
			FVector ToPlayer = PlayerPawn->GetActorLocation() - GetActorLocation();
			ToPlayer.Z = 0.0f;
			if (ToPlayer.Normalize())
			{
				const float CosAngle = FVector::DotProduct(ToPlayer, GetActorForwardVector().GetSafeNormal2D());
				bBodyTurnedToPlayer = CosAngle < FMath::Cos(FMath::DegreesToRadians(BodyTurnAngle));
			}
		}
		if (!bStanding)
		{
			bBodyTurnedToPlayer = false;
		}
		break;

	default:
		bLookingAtPlayer = false;
		bBodyTurnedToPlayer = false;
		break;
	}

	if (AI)
	{
		if (bScriptFacing)
		{
			AI->SetFacing(nullptr, ScriptFacePoint, true);
		}
		else if (bBodyTurnedToPlayer)
		{
			AI->SetFacing(PlayerPawn, FVector::ZeroVector, false);
		}
		else
		{
			AI->SetFacing(nullptr, FVector::ZeroVector, false);
		}
	}

	// ---------- noticing and barks
	if (!bReacts)
	{
		bStareBarkDone = false;
		return;
	}

	if (bPlayerNear && !bWasNear)
	{
		BP_OnPlayerNoticed();
		if (FMath::FRand() < NoticeBarkChance)
		{
			TryBark(NoticeBarks);
		}
	}

	if (Watchable && Watchable->IsLookedAt() && Distance <= NoticeDistance)
	{
		if (!bStareBarkDone && Watchable->GetLookTime() >= StareBarkTime)
		{
			bStareBarkDone = true;
			TryBark(StareBarks);
		}
	}
	else
	{
		bStareBarkDone = false;
	}
}

void AHorrorNPC::UpdateUnseenAction(float DeltaSeconds)
{
	if (UnseenAction == EHorrorNPCUnseenAction::None || bTalking)
	{
		return;
	}

	// it must be out of view (a hidden NPC never is) ...
	bool bOutOfView = !IsSeenByPlayer();

	// ... and for Appear, the place it appears at too
	if (bOutOfView && UnseenAction == EHorrorNPCUnseenAction::Appear)
	{
		const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
		const EWatchState PlaceState = UHorrorVisionLibrary::GetLocationWatchState(this, UnseenLocation + FVector(0.0f, 0.0f, HalfHeight), 10.0f, 0.0f, this);
		bOutOfView = PlaceState == EWatchState::NotVisible;
	}

	UnseenTimer = bOutOfView ? UnseenTimer + DeltaSeconds : 0.0f;
	if (UnseenTimer < UnseenDelay)
	{
		return;
	}

	const EHorrorNPCUnseenAction Action = UnseenAction;
	UnseenAction = EHorrorNPCUnseenAction::None;
	UnseenTimer = 0.0f;

	if (Action == EHorrorNPCUnseenAction::Vanish)
	{
		SetPresent(false);
		BP_OnVanished();
		OnVanished.Broadcast();
		return;
	}

	AppearAt(UnseenLocation, UnseenRotation);
	BP_OnAppeared();
}

// ---------------------------------------------------------------- notifications from the controller

void AHorrorNPC::NotifyArrived()
{
	BP_OnArrived();
	OnArrived.Broadcast();
}

void AHorrorNPC::NotifyRouteFinished()
{
	BP_OnRouteFinished();
	OnRouteFinished.Broadcast();
}

void AHorrorNPC::NotifyDoorBlocked(AActor* Door)
{
	BP_OnDoorBlocked(Door);
}

// ---------------------------------------------------------------- save

FSaveKitPolicy AHorrorNPC::GetSavePolicy_Implementation() const
{
	FSaveKitPolicy Policy;
	Policy.bSaveTransform = true;
	// only for NPCs spawned at runtime: spawned again on load. Placed ones go by name
	Policy.bRespawn = true;
	return Policy;
}

void AHorrorNPC::OnPreSave_Implementation()
{
	if (const AHorrorNPCController* AI = GetNPCController())
	{
		AI->CaptureSaveState(SaveState);
	}
	else
	{
		SaveState.State = EHorrorNPCState::Idle;
	}

	SaveState.bPresent = !IsHidden();
	SaveState.bValid = true;
}

void AHorrorNPC::OnPostRestore_Implementation()
{
	if (!SaveState.bValid)
	{
		return;
	}

	// a load in the middle of a talk (the conversation is gone)
	if (bTalking)
	{
		if (UHorrorConversationComponent* Conversation = UHorrorConversationComponent::Get(this))
		{
			Conversation->OnConversationEnded.RemoveDynamic(this, &AHorrorNPC::HandleConversationEnded);
		}
		bTalking = false;
	}

	StopVoice();
	ClearScriptLook();
	bLookingAtPlayer = false;
	bBodyTurnedToPlayer = false;
	UnseenTimer = 0.0f;
	SetPresent(SaveState.bPresent);

	if (AHorrorNPCController* AI = GetNPCController())
	{
		AI->RestoreSaveState(SaveState);
	}
	else
	{
		// restored before possession: the controller picks it up in OnPossess
		bPendingRestore = true;
	}
}

bool AHorrorNPC::ConsumePendingRestore()
{
	const bool bWasPending = bPendingRestore;
	bPendingRestore = false;
	return bWasPending;
}

#undef LOCTEXT_NAMESPACE
