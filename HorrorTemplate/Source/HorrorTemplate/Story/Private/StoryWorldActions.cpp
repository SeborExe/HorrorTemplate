// Copyright Epic Games, Inc. All Rights Reserved.

#include "StoryWorldActions.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "DoorActor.h"
#include "FuseBox.h"
#include "HidingSpot.h"
#include "HorrorGameFlow.h"
#include "HorrorNPC.h"
#include "HorrorTemplate.h"
#include "PowerSubsystem.h"
#include "SceneAsyncActions.h"
#include "SceneControlComponent.h"
#include "StalkerCharacter.h"
#include "StalkerRoute.h"

#define LOCTEXT_NAMESPACE "StoryWorldActions"

namespace StoryWorldActionsPrivate
{
	/** The level actor a soft reference points at, or null with a warning naming the action and the field */
	template <typename ActorType>
	static ActorType* Resolve(const UObject* ActionObject, const TSoftObjectPtr<ActorType>& Reference, const TCHAR* FieldName)
	{
		ActorType* Resolved = Reference.Get();
		if (!Resolved)
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': %s is empty or not in this level (%s)."),
				*GetNameSafe(ActionObject), FieldName, *Reference.ToString());
		}
		return Resolved;
	}

	/** A short name for descriptions: the actor's name from the soft path, or "?" */
	template <typename ActorType>
	static FText ShortName(const TSoftObjectPtr<ActorType>& Reference)
	{
		if (Reference.IsNull())
		{
			return LOCTEXT("None", "?");
		}

		// "/Game/Maps/Lvl_X.Lvl_X:PersistentLevel.Door_Back" -> "Door_Back"
		const FString Path = Reference.ToString();
		int32 Dot = INDEX_NONE;
		return FText::FromString(Path.FindLastChar(TEXT('.'), Dot) ? Path.RightChop(Dot + 1) : Path);
	}

	/** A point on the floor (a Target Point) as the location of a character standing on it */
	static FVector StandingLocation(const ACharacter* Character, const FVector& FloorPoint)
	{
		const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
		return Capsule ? FloorPoint + FVector(0.0f, 0.0f, Capsule->GetScaledCapsuleHalfHeight()) : FloorPoint;
	}

	template <typename EnumType>
	static FText EnumText(EnumType Value)
	{
		return StaticEnum<EnumType>()->GetDisplayNameTextByValue(static_cast<int64>(Value));
	}
}

// ---------------------------------------------------------------- Power

void UDialogueAction_Power::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	const bool bRestore = Command == EHorrorPowerCommand::Restore;

	if (!FuseBox.IsNull())
	{
		if (AFuseBox* Box = StoryWorldActionsPrivate::Resolve(this, FuseBox, TEXT("Fuse Box")))
		{
			if (bRestore)
			{
				Box->RestorePower(bInstant);
			}
			else
			{
				Box->TripPower(bInstant);
			}
		}
		return;
	}

	if (!Circuit.IsValid())
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': set a Fuse Box or a Circuit."), *GetNameSafe(this));
		return;
	}

	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->SetCircuitPowered(Circuit, bRestore, bInstant);
	}
}

FText UDialogueAction_Power::GetDescription_Implementation() const
{
	const FText What = FuseBox.IsNull() ? FText::FromName(Circuit.GetTagName()) : StoryWorldActionsPrivate::ShortName(FuseBox);
	return Command == EHorrorPowerCommand::Restore
		? FText::Format(LOCTEXT("PowerRestore", "Restore power: {0}"), What)
		: FText::Format(LOCTEXT("PowerTrip", "Trip power: {0}"), What);
}

// ---------------------------------------------------------------- Stalker Command

void UDialogueAction_StalkerCommand::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	AStalkerCharacter* Character = nullptr;
	if (Stalker.IsNull())
	{
		if (const UWorld* World = GetWorld())
		{
			for (TActorIterator<AStalkerCharacter> It(World); It; ++It)
			{
				Character = *It;
				break;
			}
		}

		if (!Character)
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': no stalker in the level."), *GetNameSafe(this));
			return;
		}
	}
	else
	{
		Character = StoryWorldActionsPrivate::Resolve(this, Stalker, TEXT("Stalker"));
		if (!Character)
		{
			return;
		}
	}

	// commands that need a place
	AActor* TargetActor = nullptr;
	switch (Command)
	{
	case EHorrorStalkerCommand::AppearAt:
	case EHorrorStalkerCommand::FollowRoute:
	case EHorrorStalkerCommand::GoTo:
	case EHorrorStalkerCommand::Investigate:
	case EHorrorStalkerCommand::SearchArea:
	case EHorrorStalkerCommand::CheckHidingSpot:
	case EHorrorStalkerCommand::LeaveTo:
		TargetActor = StoryWorldActionsPrivate::Resolve(this, Target, TEXT("Target"));
		if (!TargetActor)
		{
			return;
		}
		break;
	default:
		break;
	}

	switch (Command)
	{
	case EHorrorStalkerCommand::Activate:
		Character->Activate();
		break;

	case EHorrorStalkerCommand::Deactivate:
		Character->Deactivate(bHide);
		break;

	case EHorrorStalkerCommand::AppearAt:
		Character->AppearAt(StoryWorldActionsPrivate::StandingLocation(Character, TargetActor->GetActorLocation()), TargetActor->GetActorRotation(), bActivateAfterAppear);
		break;

	case EHorrorStalkerCommand::FollowRoute:
		if (AStalkerRoute* Route = Cast<AStalkerRoute>(TargetActor))
		{
			Character->FollowRoute(Route, bStartAtNearest);
		}
		else
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': Follow Route needs a Stalker Route as Target."), *GetNameSafe(this));
		}
		break;

	case EHorrorStalkerCommand::GoTo:
		Character->GoTo(TargetActor->GetActorLocation(), Pace, bIgnorePlayer);
		break;

	case EHorrorStalkerCommand::Investigate:
		Character->Investigate(TargetActor->GetActorLocation());
		break;

	case EHorrorStalkerCommand::SearchArea:
		Character->SearchArea(TargetActor->GetActorLocation(), SearchRadius, SearchDuration);
		break;

	case EHorrorStalkerCommand::CheckHidingSpot:
		if (AHidingSpot* Spot = Cast<AHidingSpot>(TargetActor))
		{
			Character->CheckHidingSpot(Spot, bKnowsPlayerInside);
		}
		else
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': Check Hiding Spot needs a Hiding Spot as Target."), *GetNameSafe(this));
		}
		break;

	case EHorrorStalkerCommand::StartChase:
		Character->StartChase();
		break;

	case EHorrorStalkerCommand::LeaveTo:
		Character->LeaveTo(TargetActor->GetActorLocation(), bHideOnArrival);
		break;

	case EHorrorStalkerCommand::StandStill:
		Character->StandStill();
		break;

	case EHorrorStalkerCommand::SetIntelligence:
		Character->SetIntelligence(NewIntelligence);
		break;
	}
}

FText UDialogueAction_StalkerCommand::GetDescription_Implementation() const
{
	const FText Who = Stalker.IsNull() ? LOCTEXT("AnyStalker", "stalker") : StoryWorldActionsPrivate::ShortName(Stalker);
	if (Target.IsNull())
	{
		return FText::Format(LOCTEXT("StalkerDesc", "{0}: {1}"), Who, StoryWorldActionsPrivate::EnumText(Command));
	}
	return FText::Format(LOCTEXT("StalkerDescTarget", "{0}: {1} {2}"), Who, StoryWorldActionsPrivate::EnumText(Command), StoryWorldActionsPrivate::ShortName(Target));
}

// ---------------------------------------------------------------- NPC Command

void UDialogueAction_NPCCommand::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	AHorrorNPC* Character = nullptr;
	if (NPC.IsNull())
	{
		Character = Cast<AHorrorNPC>(Speaker);
		if (!Character)
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': set the NPC (the speaker is not one)."), *GetNameSafe(this));
			return;
		}
	}
	else
	{
		Character = StoryWorldActionsPrivate::Resolve(this, NPC, TEXT("NPC"));
		if (!Character)
		{
			return;
		}
	}

	AActor* TargetActor = nullptr;
	switch (Command)
	{
	case EHorrorNPCCommand::GoTo:
	case EHorrorNPCCommand::FollowRoute:
	case EHorrorNPCCommand::LeaveTo:
	case EHorrorNPCCommand::AppearAt:
	case EHorrorNPCCommand::TurnToward:
	case EHorrorNPCCommand::LookAt:
	case EHorrorNPCCommand::AppearWhenUnseen:
		TargetActor = StoryWorldActionsPrivate::Resolve(this, Target, TEXT("Target"));
		if (!TargetActor)
		{
			return;
		}
		break;
	default:
		break;
	}

	switch (Command)
	{
	case EHorrorNPCCommand::GoTo:
		Character->GoTo(TargetActor->GetActorLocation(), Pace);
		break;

	case EHorrorNPCCommand::FollowRoute:
		if (AStalkerRoute* Route = Cast<AStalkerRoute>(TargetActor))
		{
			Character->FollowRoute(Route, bStartAtNearest);
		}
		else
		{
			UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': Follow Route needs a Stalker Route as Target."), *GetNameSafe(this));
		}
		break;

	case EHorrorNPCCommand::StandStill:
		Character->StandStill();
		break;

	case EHorrorNPCCommand::LeaveTo:
		Character->LeaveTo(TargetActor->GetActorLocation(), bHideOnArrival);
		break;

	case EHorrorNPCCommand::AppearAt:
		Character->AppearAt(StoryWorldActionsPrivate::StandingLocation(Character, TargetActor->GetActorLocation()), TargetActor->GetActorRotation());
		break;

	case EHorrorNPCCommand::SetPresent:
		Character->SetPresent(bEnable);
		break;

	case EHorrorNPCCommand::SetAttention:
		Character->SetAttention(NewAttention);
		break;

	case EHorrorNPCCommand::TurnToward:
		Character->TurnToward(TargetActor->GetActorLocation());
		break;

	case EHorrorNPCCommand::TurnAwayFromPlayer:
		Character->TurnAwayFromPlayer();
		break;

	case EHorrorNPCCommand::LookAt:
		Character->LookAt(TargetActor->GetActorLocation());
		break;

	case EHorrorNPCCommand::ClearLook:
		Character->ClearScriptLook();
		break;

	case EHorrorNPCCommand::SayLine:
		Character->SayLine(Line);
		break;

	case EHorrorNPCCommand::StartTalk:
		Character->StartTalk();
		break;

	case EHorrorNPCCommand::SetTalkEnabled:
		Character->SetTalkEnabled(bEnable);
		break;

	case EHorrorNPCCommand::VanishWhenUnseen:
		Character->VanishWhenUnseen();
		break;

	case EHorrorNPCCommand::AppearWhenUnseen:
		Character->AppearWhenUnseen(StoryWorldActionsPrivate::StandingLocation(Character, TargetActor->GetActorLocation()), TargetActor->GetActorRotation());
		break;
	}
}

FText UDialogueAction_NPCCommand::GetDescription_Implementation() const
{
	const FText Who = NPC.IsNull() ? LOCTEXT("Speaker", "speaker") : StoryWorldActionsPrivate::ShortName(NPC);
	if (Target.IsNull())
	{
		return FText::Format(LOCTEXT("NPCDesc", "{0}: {1}"), Who, StoryWorldActionsPrivate::EnumText(Command));
	}
	return FText::Format(LOCTEXT("NPCDescTarget", "{0}: {1} {2}"), Who, StoryWorldActionsPrivate::EnumText(Command), StoryWorldActionsPrivate::ShortName(Target));
}

// ---------------------------------------------------------------- Door Command

void UDialogueAction_DoorCommand::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	ADoorActor* DoorActor = StoryWorldActionsPrivate::Resolve(this, Door, TEXT("Door"));
	if (!DoorActor)
	{
		return;
	}

	switch (Command)
	{
	case EHorrorDoorCommand::Open:
		DoorActor->Open(nullptr);
		break;

	case EHorrorDoorCommand::Close:
		DoorActor->Close();
		break;

	case EHorrorDoorCommand::OpenTo:
		DoorActor->OpenTo(OpenAlpha, SwingTime, nullptr);
		break;

	case EHorrorDoorCommand::Slam:
		DoorActor->Slam(bBoltAfterSlam);
		break;

	case EHorrorDoorCommand::Bolt:
		DoorActor->SetBolted(true, bPlayBoltSound);
		break;

	case EHorrorDoorCommand::Unbolt:
		DoorActor->SetBolted(false, bPlayBoltSound);
		break;

	case EHorrorDoorCommand::Rattle:
		DoorActor->Rattle(nullptr);
		break;
	}
}

FText UDialogueAction_DoorCommand::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("DoorDesc", "{0} door {1}"), StoryWorldActionsPrivate::EnumText(Command), StoryWorldActionsPrivate::ShortName(Door));
}

// ---------------------------------------------------------------- Show / Hide Actors

void UDialogueAction_SetActorsVisible::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	for (const TSoftObjectPtr<AActor>& Reference : Actors)
	{
		AActor* Placed = StoryWorldActionsPrivate::Resolve(this, Reference, TEXT("Actors"));
		if (!Placed)
		{
			continue;
		}

		Placed->SetActorHiddenInGame(!bVisible);
		if (bAffectCollision)
		{
			Placed->SetActorEnableCollision(bVisible);
		}
	}
}

FText UDialogueAction_SetActorsVisible::GetDescription_Implementation() const
{
	return FText::Format(bVisible ? LOCTEXT("ShowActors", "Show {0} actor(s)") : LOCTEXT("HideActors", "Hide {0} actor(s)"), FText::AsNumber(Actors.Num()));
}

// ---------------------------------------------------------------- Show Scene Text

void UDialogueAction_ShowSceneText::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	USceneControlComponent* SceneControl = USceneControlComponent::GetSceneControl(this);
	if (!SceneControl)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': no Scene Control on the player controller."), *GetNameSafe(this));
		return;
	}

	SceneControl->ShowSceneText(SceneText);

	UWorld* World = GetWorld();
	if (ShowTime <= 0.0f || !World)
	{
		return;
	}

	// the action object can go away with its trigger / dialogue: the timer belongs to the scene control.
	// Scene text has one slot: a newer line shown meanwhile is hidden too (don't overlap two of them)
	FTimerHandle HideHandle;
	World->GetTimerManager().SetTimer(HideHandle, FTimerDelegate::CreateWeakLambda(SceneControl, [SceneControl]()
	{
		SceneControl->HideSceneText();
	}), ShowTime, false);
}

FText UDialogueAction_ShowSceneText::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("SceneTextDesc", "Scene text \"{0}\""), SceneText);
}

// ---------------------------------------------------------------- Time Skip

void UDialogueAction_TimeSkip::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UAsyncTimeSkip* Skip = UAsyncTimeSkip::TimeSkip(this, SkipText, SkipFadeTime, SkipTextTime, bLockControls);
	if (!Skip)
	{
		return;
	}

	SkipPlayerController = PlayerController;
	SkipSpeaker = Speaker;

	if (!BlackoutActions.IsEmpty())
	{
		Skip->Blackout.AddUniqueDynamic(this, &ThisClass::HandleBlackout);
	}
	Skip->Activate();
}

void UDialogueAction_TimeSkip::HandleBlackout()
{
	// the world of the skip: the one this action last ran in
	UWorld* World = GetWorld();
	for (UDialogueAction* BlackoutAction : BlackoutActions)
	{
		if (BlackoutAction)
		{
			BlackoutAction->Run(SkipPlayerController.Get(), SkipSpeaker.Get(), World);
		}
	}
}

FText UDialogueAction_TimeSkip::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("TimeSkipDesc", "Time skip \"{0}\" (+{1} action(s))"), SkipText, FText::AsNumber(BlackoutActions.Num()));
}

// ---------------------------------------------------------------- Teleport Player

void UDialogueAction_TeleportPlayer::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	AActor* DestinationActor = StoryWorldActionsPrivate::Resolve(this, Destination, TEXT("Destination"));
	APlayerController* Controller = PlayerController ? PlayerController : UGameplayStatics::GetPlayerController(this, 0);
	ACharacter* PlayerCharacter = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	if (!DestinationActor || !PlayerCharacter)
	{
		return;
	}

	const FRotator Facing(0.0f, DestinationActor->GetActorRotation().Yaw, 0.0f);
	PlayerCharacter->TeleportTo(StoryWorldActionsPrivate::StandingLocation(PlayerCharacter, DestinationActor->GetActorLocation()), Facing, false, true);
	Controller->SetControlRotation(Facing);
}

FText UDialogueAction_TeleportPlayer::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("TeleportDesc", "Teleport player to {0}"), StoryWorldActionsPrivate::ShortName(Destination));
}

// ---------------------------------------------------------------- Lock Controls

void UDialogueAction_LockControls::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	USceneControlComponent* SceneControl = USceneControlComponent::GetSceneControl(this);
	if (!SceneControl)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("Story action '%s': no Scene Control on the player controller."), *GetNameSafe(this));
		return;
	}

	if (bLock)
	{
		SceneControl->LockControls(bLockMovement, bLockLook, bLockInteraction);
	}
	else
	{
		SceneControl->UnlockControls();
	}
}

FText UDialogueAction_LockControls::GetDescription_Implementation() const
{
	return bLock ? LOCTEXT("LockDesc", "Lock controls") : LOCTEXT("UnlockDesc", "Unlock controls");
}

// ---------------------------------------------------------------- End Chapter

void UDialogueAction_EndChapter::Execute_Implementation(APlayerController* PlayerController, AActor* Speaker)
{
	UHorrorGameFlowLibrary::EndChapter(this, ChapterTitle, ChapterSubtitle, FadeTime, HoldTime, bDeleteSave);
}

FText UDialogueAction_EndChapter::GetDescription_Implementation() const
{
	return FText::Format(LOCTEXT("EndChapterDesc", "End chapter \"{0}\""), ChapterTitle);
}

#undef LOCTEXT_NAMESPACE
