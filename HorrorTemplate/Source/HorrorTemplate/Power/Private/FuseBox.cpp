// Copyright Epic Games, Inc. All Rights Reserved.

#include "FuseBox.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "FearComponent.h"
#include "HorrorCameraLibrary.h"
#include "HorrorCameraShakes.h"
#include "HorrorGameplayTags.h"
#include "HorrorHUDWidget.h"
#include "HorrorMainPlayerController.h"
#include "HorrorNoise.h"
#include "HorrorPhone.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPlayerPawn.h"
#include "HorrorSettings.h"
#include "HorrorTemplate.h"
#include "InteractionComponent.h"
#include "PowerSubsystem.h"
#include "QuestFunctionLibrary.h"

#define LOCTEXT_NAMESPACE "FuseBox"

AFuseBox::AFuseBox()
{
	FuseBoxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FuseBoxMesh"));
	SetRootComponent(FuseBoxMesh);

	// a fuse is used up and needed again after every outage
	bConsumeRequiredItem = true;
	bStayUnlocked = false;

	LidMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LidMesh"));
	LidMesh->SetupAttachment(FuseBoxMesh);

	// minigame view: 40 cm along +X looking back at the box; place it in front of the switches in the Blueprint
	MinigameCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("MinigameCamera"));
	MinigameCamera->SetupAttachment(FuseBoxMesh);
	MinigameCamera->SetRelativeLocationAndRotation(FVector(40.0f, 0.0f, 0.0f), FRotator(0.0f, 180.0f, 0.0f));
	MinigameCamera->bUsePawnControlRotation = false;
	MinigameCamera->SetFieldOfView(70.0f);

	// after the dark outage the eye is wide open: adapt to the lit switches fast (engine default Speed Up is 3)
	MinigameCamera->PostProcessSettings.bOverride_AutoExposureSpeedUp = true;
	MinigameCamera->PostProcessSettings.AutoExposureSpeedUp = 10.0f;

	// a soft light from the camera, like the player's own torch; only on during the minigame
	MinigameLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("MinigameLight"));
	MinigameLight->SetupAttachment(MinigameCamera);
	MinigameLight->SetMobility(EComponentMobility::Movable);
	MinigameLight->SetVisibility(false);
	MinigameLight->AttenuationRadius = 250.0f;
	MinigameLight->InnerConeAngle = 20.0f;
	MinigameLight->OuterConeAngle = 40.0f;

	MistakeShake = UHorrorShake_Impact::StaticClass();

	// ticks only while the lid or a switch moves, or the minigame runs
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	OpenLidText = LOCTEXT("OpenLid", "Open");
	CloseLidText = LOCTEXT("CloseLid", "Close");
	RestoreText = LOCTEXT("RestorePower", "Restore power");
	LockedText = LOCTEXT("NeedsFuse", "Needs a fuse");
	UseItemText = LOCTEXT("InsertFuse", "Insert fuse");
	MinigameHintText = LOCTEXT("MinigameHint", "[LMB] Flip switch    [Esc] Step back");
}

void AFuseBox::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// the lid's editor rotation is "closed"; cached before BeginPlay or a save load can move it
	LidClosedRotation = LidMesh->GetRelativeRotation().Quaternion();

	// same for the minigame camera and the switches (Blueprint components exist by now)
	CameraRestRotation = MinigameCamera->GetRelativeRotation().Quaternion();
	MinigameLightIntensity = MinigameLight->Intensity;
	GatherSwitches();
}

void AFuseBox::BeginPlay()
{
	Super::BeginPlay();

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(LidOpenSound, &UHorrorProjectSettings::FuseLidOpenSound);
	HorrorDefaultSounds::Fill(LidCloseSound, &UHorrorProjectSettings::FuseLidCloseSound);
	HorrorDefaultSounds::Fill(PowerDownSound, &UHorrorProjectSettings::PowerDownSound);
	HorrorDefaultSounds::Fill(PowerUpSound, &UHorrorProjectSettings::PowerUpSound);
	HorrorDefaultSounds::Fill(SwitchFlipSound, &UHorrorProjectSettings::FuseSwitchFlipSound);
	HorrorDefaultSounds::Fill(MistakeSound, &UHorrorProjectSettings::FuseMistakeSound);
	HorrorDefaultSounds::Fill(SwitchResetSound, &UHorrorProjectSettings::FuseSwitchResetSound);
	HorrorDefaultSounds::Fill(SolvedSound, &UHorrorProjectSettings::FuseSolvedSound);

	ApplyPowerState(true);
	SetLidOpen(bLidOpen, true);

	ApplySwitchPoses();
}

void AFuseBox::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// the box goes away under the player: give the body and the controls back
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		if (bMinigameActive)
		{
			ExitMinigame(true);
		}
		else if (bExitPending)
		{
			FinishExit();
		}
	}
	bMinigameActive = false;
	bExitPending = false;

	if (UWorld* GameWorld = GetWorld())
	{
		GameWorld->GetTimerManager().ClearAllTimersForObject(this);
	}

	Super::EndPlay(EndPlayReason);
}

void AFuseBox::OnSaveDataLoaded_Implementation()
{
	// may come before or after BeginPlay; the lamps listen either way
	ApplyPowerState(true);
	SetLidOpen(bLidOpen, true);

	// switch poses follow the saved state (progress of an unsolved order isn't saved)
	ApplySwitchPoses();

	Super::OnSaveDataLoaded_Implementation();
}

void AFuseBox::OnInteract_Implementation(APlayerController* InteractingController)
{
	// lid: closed -> open it; open with nothing to fix -> close it
	if (HasLid())
	{
		if (!bLidOpen)
		{
			SetLidOpen(true);
			return;
		}

		if (bPowered && !bPlayerCanCutPower)
		{
			SetLidOpen(false);
			return;
		}
	}

	// while powered there is nothing to fix: no fuse check, no fuse used up
	if (bPowered)
	{
		if (bPlayerCanCutPower)
		{
			TripPower();
			BP_OnInteracted(InteractingController);
			ReportQuestEvent(HorrorTags::Event_Interact_Used, InteractingController);
		}
		return;
	}

	// minigame left with Esc: the fuse is already in, straight back to the switches
	if (bUseSwitchMinigame && bFuseInserted && !bMinigameSolved)
	{
		StartMinigame(InteractingController);
		return;
	}

	// out: lock (fuse) check, then PerformInteract
	Super::OnInteract_Implementation(InteractingController);
}

void AFuseBox::PerformInteract(APlayerController* InteractingController)
{
	// the lock check passed: a fuse (if any) is in for this outage
	if (RequiredItemTag.IsValid())
	{
		bFuseInserted = true;
	}

	if (bUseSwitchMinigame && !bMinigameSolved)
	{
		// no switches / no player: fall back to the plain restore so the level can't get stuck
		if (!StartMinigame(InteractingController) && Switches.Num() == 0)
		{
			RestorePower();
		}
	}
	else if (bRestoreOnInteract || bUseSwitchMinigame)
	{
		RestorePower();
	}
	else
	{
		BP_OnFuseBoxUsed(InteractingController);
	}

	Super::PerformInteract(InteractingController);
}

bool AFuseBox::IsInteractionAvailable_Implementation() const
{
	return HasLid() || !bPowered || bPlayerCanCutPower;
}

FText AFuseBox::GetInteractionText_Implementation() const
{
	if (HasLid())
	{
		if (!bLidOpen)
		{
			return OpenLidText;
		}

		if (bPowered && !bPlayerCanCutPower)
		{
			return CloseLidText;
		}
	}

	if (bPowered)
	{
		return bPlayerCanCutPower ? PoweredText : FText::GetEmpty();
	}

	if (IsLocked() && !bFuseInserted)
	{
		return Super::GetInteractionText_Implementation();
	}

	return RestoreText.IsEmpty() ? InteractionText : RestoreText;
}

void AFuseBox::TripPower(bool bInstant)
{
	if (!bPowered)
	{
		return;
	}

	bPowered = false;
	ApplyPowerState(bInstant);

	// the breakers trip: the order has to be set again (always while it was never solved)
	if (bUseSwitchMinigame && (bRepeatMinigameAfterOutage || !bMinigameSolved))
	{
		ResetSwitches(bInstant);
	}

	if (!bInstant)
	{
		PlayPowerSound(PowerDownSound);

		if (FearOnPowerLoss > 0.0f)
		{
			if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
			{
				Fear->AddFear(FearOnPowerLoss);
			}
		}
	}

	BP_OnPowerLost(bInstant);
	ReportPowerEvent(HorrorTags::Event_Power_Lost, nullptr);
}

void AFuseBox::RestorePower(bool bInstant)
{
	if (bPowered)
	{
		return;
	}

	bPowered = true;
	bFuseInserted = false;
	ApplyPowerState(bInstant);

	if (!bInstant)
	{
		PlayPowerSound(PowerUpSound);
	}

	BP_OnPowerRestored(bInstant);
	ReportPowerEvent(HorrorTags::Event_Power_Restored, nullptr);
}

bool AFuseBox::HasLid() const
{
	return LidMesh && LidMesh->GetStaticMesh();
}

void AFuseBox::SetLidOpen(bool bOpen, bool bInstant)
{
	const bool bChanged = bOpen != bLidOpen;
	bLidOpen = bOpen;

	if (bInstant || !HasLid())
	{
		LidAlpha = bLidOpen ? 1.0f : 0.0f;
		ApplyLidAlpha(LidAlpha);
		UpdateTickEnabled();
		BP_OnLidToggled(bLidOpen, true);
		return;
	}

	if (!bChanged)
	{
		return;
	}

	if (USoundBase* Sound = bLidOpen ? LidOpenSound : LidCloseSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, LidMesh->GetComponentLocation());
	}

	UpdateTickEnabled();
	BP_OnLidToggled(bLidOpen, false);
}

void AFuseBox::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TickLid(DeltaSeconds);
	TickSwitches(DeltaSeconds);

	if (bMinigameActive)
	{
		TickMinigame(DeltaSeconds);
	}

	UpdateTickEnabled();
}

bool AFuseBox::TickLid(float DeltaSeconds)
{
	const float LidTarget = bLidOpen ? 1.0f : 0.0f;
	if (FMath::IsNearlyEqual(LidAlpha, LidTarget))
	{
		return false;
	}

	LidAlpha = FMath::FInterpConstantTo(LidAlpha, LidTarget, DeltaSeconds, 1.0f / FMath::Max(LidSwingTime, 0.05f));
	ApplyLidAlpha(LidAlpha);
	return !FMath::IsNearlyEqual(LidAlpha, LidTarget);
}

bool AFuseBox::TickSwitches(float DeltaSeconds)
{
	bool bAnyMoving = false;
	const float Speed = 1.0f / FMath::Max(SwitchFlipTime, 0.02f);

	for (FFuseBoxSwitch& Switch : Switches)
	{
		const float SwitchTarget = Switch.bUp ? 1.0f : 0.0f;
		if (FMath::IsNearlyEqual(Switch.Alpha, SwitchTarget))
		{
			continue;
		}

		Switch.Alpha = FMath::FInterpConstantTo(Switch.Alpha, SwitchTarget, DeltaSeconds, Speed);
		ApplySwitchAlpha(Switch);
		bAnyMoving |= !FMath::IsNearlyEqual(Switch.Alpha, SwitchTarget);
	}

	return bAnyMoving;
}

void AFuseBox::UpdateTickEnabled()
{
	bool bNeedsTick = bMinigameActive || !FMath::IsNearlyEqual(LidAlpha, bLidOpen ? 1.0f : 0.0f);

	for (const FFuseBoxSwitch& Switch : Switches)
	{
		bNeedsTick |= !FMath::IsNearlyEqual(Switch.Alpha, Switch.bUp ? 1.0f : 0.0f);
	}

	if (bNeedsTick != IsActorTickEnabled())
	{
		SetActorTickEnabled(bNeedsTick);
	}
}

void AFuseBox::ApplyLidAlpha(float Alpha)
{
	if (!LidMesh)
	{
		return;
	}

	// eased swing around the lid's own Z, on top of its closed rotation
	const float Angle = FMath::DegreesToRadians(LidOpenAngle * FMath::SmoothStep(0.0f, 1.0f, Alpha));
	LidMesh->SetRelativeRotation(LidClosedRotation * FQuat(FVector::UpVector, Angle));
}

void AFuseBox::ApplyPowerState(bool bInstant)
{
	UPowerSubsystem* Power = UPowerSubsystem::Get(this);
	if (!Power)
	{
		return;
	}

	for (const FGameplayTag& Circuit : Circuits)
	{
		Power->SetCircuitPowered(Circuit, bPowered, bInstant);
	}
}

void AFuseBox::PlayPowerSound(USoundBase* Sound) const
{
	if (!Sound)
	{
		return;
	}

	if (bPowerSoundsIn2D)
	{
		// not a UI sound: it should pause with the game
		UGameplayStatics::PlaySound2D(this, Sound, 1.0f, 1.0f, 0.0f, nullptr, this, /*bIsUISound*/ false);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}

void AFuseBox::ReportPowerEvent(const FGameplayTag& EventTag, AActor* InstigatorActor) const
{
	FQuestEvent Event(EventTag);
	Event.ContextTags.AppendTags(Circuits);

	if (InteractableTag.IsValid())
	{
		Event.ContextTags.AddTag(InteractableTag);
	}

	Event.Instigator = InstigatorActor;
	UQuestFunctionLibrary::ReportEvent(this, Event);
}

// ---------------------------------------------------------------------------------------------------------------------
// Switch minigame
// ---------------------------------------------------------------------------------------------------------------------

void AFuseBox::GatherSwitches()
{
	Switches.Reset();

	TInlineComponentArray<UStaticMeshComponent*> Meshes;
	GetComponents(Meshes);

	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (!Mesh || Mesh == FuseBoxMesh || Mesh == LidMesh || SwitchNamePrefix.IsEmpty())
		{
			continue;
		}

		// "Switch3" / "Switch_3" -> 3
		const FString ComponentName = Mesh->GetName();
		if (!ComponentName.StartsWith(SwitchNamePrefix, ESearchCase::IgnoreCase))
		{
			continue;
		}

		FString NumberText = ComponentName.RightChop(SwitchNamePrefix.Len());
		NumberText.RemoveFromStart(TEXT("_"));
		if (NumberText.IsEmpty() || !NumberText.IsNumeric())
		{
			continue;
		}

		// switches turn at runtime
		if (Mesh->Mobility != EComponentMobility::Movable)
		{
			Mesh->SetMobility(EComponentMobility::Movable);
		}

		FFuseBoxSwitch& Switch = Switches.AddDefaulted_GetRef();
		Switch.Mesh = Mesh;
		Switch.Number = FCString::Atoi(*NumberText);
		Switch.DownRotation = Mesh->GetRelativeRotation().Quaternion();
	}

	Switches.Sort([](const FFuseBoxSwitch& A, const FFuseBoxSwitch& B) { return A.Number < B.Number; });

	if (bUseSwitchMinigame && Switches.Num() == 0)
	{
		UE_LOG(LogHorrorTemplate, Warning, TEXT("%s: bUseSwitchMinigame is on, but there are no StaticMesh components named %s1, %s2, ..."),
			*GetName(), *SwitchNamePrefix, *SwitchNamePrefix);
	}
}

int32 AFuseBox::FindSwitchIndex(int32 SwitchNumber) const
{
	return Switches.IndexOfByPredicate([SwitchNumber](const FFuseBoxSwitch& Switch) { return Switch.Number == SwitchNumber; });
}

void AFuseBox::GetSolution(TArray<int32>& OutOrder) const
{
	OutOrder.Reset();

	for (const int32 Number : SolutionOrder)
	{
		// numbers without a switch (typos) are skipped, so the order can still be finished
		if (FindSwitchIndex(Number) != INDEX_NONE && !OutOrder.Contains(Number))
		{
			OutOrder.Add(Number);
		}
	}

	if (OutOrder.Num() == 0)
	{
		for (const FFuseBoxSwitch& Switch : Switches)
		{
			OutOrder.Add(Switch.Number);
		}
	}
}

int32 AFuseBox::GetNextSolutionNumber() const
{
	TArray<int32> Order;
	GetSolution(Order);
	return Order.IsValidIndex(SolvedSteps) ? Order[SolvedSteps] : 0;
}

int32 AFuseBox::GetAimedSwitch() const
{
	return Switches.IsValidIndex(AimedIndex) ? Switches[AimedIndex].Number : 0;
}

void AFuseBox::SetSwitchUp(int32 Index, bool bUp, bool bInstant, bool bPlaySound)
{
	if (!Switches.IsValidIndex(Index))
	{
		return;
	}

	FFuseBoxSwitch& Switch = Switches[Index];
	const bool bChanged = Switch.bUp != bUp;
	Switch.bUp = bUp;

	if (bInstant)
	{
		Switch.Alpha = bUp ? 1.0f : 0.0f;
		ApplySwitchAlpha(Switch);
		UpdateTickEnabled();
		return;
	}

	if (!bChanged)
	{
		return;
	}

	if (bPlaySound && SwitchFlipSound && Switch.Mesh)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SwitchFlipSound, Switch.Mesh->GetComponentLocation());
	}

	BP_OnSwitchFlipped(Switch.Number, bUp);
	UpdateTickEnabled();
}

void AFuseBox::ApplySwitchAlpha(const FFuseBoxSwitch& Switch) const
{
	if (!Switch.Mesh)
	{
		return;
	}

	const FVector Axis = SwitchFlipAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	const float FlipRadians = FMath::DegreesToRadians(SwitchFlipAngle * FMath::SmoothStep(0.0f, 1.0f, Switch.Alpha));
	Switch.Mesh->SetRelativeRotation(Switch.DownRotation * FQuat(Axis, FlipRadians));
}

void AFuseBox::ApplySwitchPoses()
{
	// solved or powered = the order's switches up (a box that starts with power looks set); else all down
	const bool bWasSolved = bMinigameSolved;
	const bool bShowUp = bWasSolved || bPowered;

	ResetSwitches(true);
	bMinigameSolved = bWasSolved;

	if (bShowUp)
	{
		TArray<int32> Order;
		GetSolution(Order);
		for (const int32 Number : Order)
		{
			SetSwitchUp(FindSwitchIndex(Number), true, true, false);
		}
		SolvedSteps = Order.Num();
	}
}

void AFuseBox::ResetSwitches(bool bInstant)
{
	bool bAnyWasUp = false;

	for (int32 Index = 0; Index < Switches.Num(); ++Index)
	{
		bAnyWasUp |= Switches[Index].bUp;
		SetSwitchUp(Index, false, bInstant, false);
	}

	SolvedSteps = 0;
	bMinigameSolved = false;

	if (!bInstant && bAnyWasUp && SwitchResetSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SwitchResetSound, GetActorLocation());
	}
}

bool AFuseBox::StartMinigame(APlayerController* InteractingController)
{
	APawn* PlayerPawn = InteractingController ? InteractingController->GetPawn() : nullptr;
	AHorrorPlayerPawn* HorrorPawn = Cast<AHorrorPlayerPawn>(PlayerPawn);

	if (bMinigameActive || bExitPending || !HorrorPawn || Switches.Num() == 0)
	{
		return false;
	}

	bMinigameActive = true;
	bInputLocked = false;
	MinigamePlayer = InteractingController;
	MinigamePawn = PlayerPawn;
	HorrorPawn->SetFuseMinigame(this);

	// controls off (the phone stows itself while move input is ignored); look input still turns the view
	InteractingController->SetIgnoreMoveInput(true);
	if (UInteractionComponent* Interaction = HorrorPawn->GetInteraction())
	{
		Interaction->SetInteractionBlocked(true);
	}

	// look: the control rotation becomes the camera's rest view and is read back, clamped, every tick
	SavedControlRotation = InteractingController->GetControlRotation();
	MinigameCamera->SetRelativeRotation(CameraRestRotation);
	LookBase = MinigameCamera->GetComponentRotation();
	LookBase.Roll = 0.0f;
	InteractingController->SetControlRotation(LookBase);

	// the body would stand in front of the camera
	SetPlayerHidden(PlayerPawn, true);
	MinigameLightAlpha = MinigameLightFadeTime > 0.0f ? 0.0f : 1.0f;
	MistakeFlashElapsed = -1.0f;
	ApplyMinigameLight();
	MinigameLight->SetVisibility(true);

	// outgoing view locked: the pawn's camera already turned to LookBase this frame
	InteractingController->SetViewTargetWithBlend(this, EnterBlendTime, VTBlend_EaseInOut, 2.0f, true);

	if (bShowMinigameHint && !MinigameHintText.IsEmpty())
	{
		if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(InteractingController))
		{
			if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
			{
				HUD->ShowControlHint(MinigameHintText);
			}
		}
	}

	AimedIndex = INDEX_NONE;
	UpdateTickEnabled();

	BP_OnMinigameStarted(InteractingController);
	return true;
}

void AFuseBox::ExitMinigame(bool bInstant)
{
	if (!bMinigameActive)
	{
		return;
	}

	bMinigameActive = false;
	bInputLocked = false;

	if (UWorld* GameWorld = GetWorld())
	{
		FTimerManager& Timers = GameWorld->GetTimerManager();
		Timers.ClearTimer(UnlockTimer);
		Timers.ClearTimer(SolvedTimer);
		Timers.ClearTimer(MistakeTimer);
	}

	// stepping back mid-punishment still knocks the switches down
	if (bMistakePending)
	{
		FinishMistake();
	}

	// solved but left before the power came back: don't lose it
	if (bMinigameSolved && !bPowered)
	{
		RestorePower();
	}

	SetAimedSwitch(INDEX_NONE);
	MinigameLight->SetVisibility(false);
	MinigameLight->SetIntensity(MinigameLightIntensity);
	MistakeFlashElapsed = -1.0f;

	APlayerController* PlayerController = MinigamePlayer.Get();
	APawn* PlayerPawn = MinigamePawn.Get();

	if (AHorrorPlayerPawn* HorrorPawn = Cast<AHorrorPlayerPawn>(PlayerPawn))
	{
		HorrorPawn->SetFuseMinigame(nullptr);
	}

	if (PlayerController)
	{
		PlayerController->SetControlRotation(SavedControlRotation);

		if (const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(PlayerController))
		{
			if (UHorrorHUDWidget* HUD = HorrorController->GetHUDWidget())
			{
				HUD->HideControlHint();
			}
		}

		if (PlayerPawn)
		{
			PlayerController->SetViewTargetWithBlend(PlayerPawn, bInstant ? 0.0f : ExitBlendTime, VTBlend_EaseInOut, 2.0f, true);
		}
	}

	BP_OnMinigameEnded(bMinigameSolved);

	// the body and the controls come back when the view is in the head again
	bExitPending = true;
	UWorld* GameWorld = GetWorld();
	if (bInstant || ExitBlendTime <= 0.0f || !GameWorld)
	{
		FinishExit();
	}
	else
	{
		GameWorld->GetTimerManager().SetTimer(ExitTimer, this, &AFuseBox::FinishExit, ExitBlendTime, false);
	}

	UpdateTickEnabled();
}

void AFuseBox::FinishExit()
{
	if (!bExitPending)
	{
		return;
	}

	bExitPending = false;
	MinigameCamera->SetRelativeRotation(CameraRestRotation);

	APawn* PlayerPawn = MinigamePawn.Get();
	SetPlayerHidden(PlayerPawn, false);

	if (APlayerController* PlayerController = MinigamePlayer.Get())
	{
		PlayerController->SetIgnoreMoveInput(false);
	}

	if (const AHorrorPlayerPawn* HorrorPawn = Cast<AHorrorPlayerPawn>(PlayerPawn))
	{
		if (UInteractionComponent* Interaction = HorrorPawn->GetInteraction())
		{
			Interaction->SetInteractionBlocked(false);
		}
	}

	MinigamePlayer.Reset();
	MinigamePawn.Reset();
}

void AFuseBox::TickMinigame(float DeltaSeconds)
{
	APlayerController* PlayerController = MinigamePlayer.Get();

	// a scene, a catch or game over took the controls (they lock look input): leave at once so their camera works
	if (!PlayerController || !MinigamePawn.IsValid() || PlayerController->GetPawn() != MinigamePawn.Get() || PlayerController->IsLookInputIgnored())
	{
		ExitMinigame(true);
		return;
	}

	// held items the phone / inventory show again (the phone stowing gives the hand item back): keep them hidden
	TArray<AActor*> Attached;
	MinigamePawn->GetAttachedActors(Attached, true, true);
	for (AActor* Actor : Attached)
	{
		if (Actor && !Actor->IsHidden())
		{
			Actor->SetActorHiddenInGame(true);
			HiddenActors.AddUnique(Actor);
		}
	}

	// the light fades in like a torch being raised; a mistake's spark flashes and flickers it
	if (MinigameLightAlpha < 1.0f || MistakeFlashElapsed >= 0.0f)
	{
		MinigameLightAlpha = FMath::Min(MinigameLightAlpha + DeltaSeconds / FMath::Max(MinigameLightFadeTime, 0.01f), 1.0f);

		if (MistakeFlashElapsed >= 0.0f)
		{
			MistakeFlashElapsed += DeltaSeconds;
			if (MistakeFlashElapsed >= MistakeFlashTime)
			{
				MistakeFlashElapsed = -1.0f;
			}
		}

		ApplyMinigameLight();
	}

	// look: control rotation relative to the rest view, clamped, mirrored onto the camera
	const FRotator Delta = (PlayerController->GetControlRotation() - LookBase).GetNormalized();
	const float Yaw = FMath::Clamp(Delta.Yaw, -MinigameYawLimit, MinigameYawLimit);
	const float Pitch = FMath::Clamp(Delta.Pitch, -MinigamePitchLimit, MinigamePitchLimit);

	if (!FMath::IsNearlyEqual(Yaw, Delta.Yaw) || !FMath::IsNearlyEqual(Pitch, Delta.Pitch))
	{
		PlayerController->SetControlRotation(LookBase + FRotator(Pitch, Yaw, 0.0f));
	}

	MinigameCamera->SetWorldRotation(LookBase + FRotator(Pitch, Yaw, 0.0f));

	// the switch closest to the screen centre, within the tolerance
	const FVector ViewLocation = MinigameCamera->GetComponentLocation();
	const FVector ViewForward = MinigameCamera->GetForwardVector();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(SwitchAimTolerance));

	int32 BestIndex = INDEX_NONE;
	float BestDot = MinDot;

	for (int32 Index = 0; Index < Switches.Num(); ++Index)
	{
		const UStaticMeshComponent* Mesh = Switches[Index].Mesh;
		if (!Mesh)
		{
			continue;
		}

		const float Dot = FVector::DotProduct(ViewForward, (Mesh->Bounds.Origin - ViewLocation).GetSafeNormal());
		if (Dot >= BestDot)
		{
			BestDot = Dot;
			BestIndex = Index;
		}
	}

	SetAimedSwitch(BestIndex);
}

void AFuseBox::SetAimedSwitch(int32 Index)
{
	if (Index == AimedIndex)
	{
		return;
	}

	if (Switches.IsValidIndex(AimedIndex) && Switches[AimedIndex].Mesh)
	{
		Switches[AimedIndex].Mesh->SetRenderCustomDepth(false);
	}

	AimedIndex = Index;

	if (Switches.IsValidIndex(AimedIndex) && Switches[AimedIndex].Mesh)
	{
		Switches[AimedIndex].Mesh->SetRenderCustomDepth(true);
	}

	BP_OnSwitchAimed(GetAimedSwitch());
}

void AFuseBox::FlipAimedSwitch()
{
	if (Switches.IsValidIndex(AimedIndex))
	{
		FlipSwitch(Switches[AimedIndex].Number);
	}
}

void AFuseBox::FlipSwitch(int32 SwitchNumber)
{
	const int32 Index = FindSwitchIndex(SwitchNumber);
	if (!bMinigameActive || bInputLocked || bMinigameSolved || !Switches.IsValidIndex(Index))
	{
		return;
	}

	// already up: it stays up (only the order of going up counts)
	if (Switches[Index].bUp)
	{
		return;
	}

	SetSwitchUp(Index, true, false, true);

	if (SwitchNoiseLoudness > 0.0f && Switches[Index].Mesh)
	{
		UHorrorNoiseLibrary::ReportNoise(this, Switches[Index].Mesh->GetComponentLocation(), SwitchNoiseLoudness, MinigamePawn.Get(), TEXT("FuseBox"));
	}

	if (SwitchNumber != GetNextSolutionNumber())
	{
		HandleMistake(Index);
		return;
	}

	++SolvedSteps;
	if (GetNextSolutionNumber() == 0)
	{
		HandleSolved();
	}
}

void AFuseBox::HandleMistake(int32 Index)
{
	bInputLocked = true;
	bMistakePending = true;

	const FVector Location = GetActorLocation();

	if (MistakeSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, MistakeSound, Location);
	}

	// the stalker may hear it
	if (MistakeNoiseLoudness > 0.0f)
	{
		UHorrorNoiseLibrary::ReportNoise(this, Location, MistakeNoiseLoudness, MinigamePawn.Get(), TEXT("FuseBox"));
	}

	if (FearOnMistake > 0.0f)
	{
		if (UFearComponent* Fear = UFearComponent::GetPlayerFear(this))
		{
			Fear->AddFear(FearOnMistake);
		}
	}

	// a spark: the light flashes, then flickers; the view jolts
	if (MistakeFlashTime > 0.0f)
	{
		MistakeFlashElapsed = 0.0f;
		MistakeFlickerUntil = 0.0f;
		ApplyMinigameLight();
	}

	if (MistakeShake && MistakeShakeScale > 0.0f)
	{
		UHorrorCameraLibrary::PlayCameraShake(this, MistakeShake, MistakeShakeScale);
	}

	BP_OnMinigameMistake(Switches.IsValidIndex(Index) ? Switches[Index].Number : 0);

	if (UWorld* GameWorld = GetWorld())
	{
		FTimerManager& Timers = GameWorld->GetTimerManager();

		if (MistakeResetDelay > 0.0f)
		{
			Timers.SetTimer(MistakeTimer, this, &AFuseBox::FinishMistake, MistakeResetDelay, false);
		}
		else
		{
			FinishMistake();
		}

		// at least until the switches are down again
		const float LockTime = FMath::Max(MistakeLockTime, MistakeResetDelay + SwitchFlipTime);
		Timers.SetTimer(UnlockTimer, this, &AFuseBox::UnlockInput, LockTime, false);
	}
	else
	{
		FinishMistake();
		bInputLocked = false;
	}
}

void AFuseBox::ApplyMinigameLight()
{
	float Scale = FMath::SmoothStep(0.0f, 1.0f, MinigameLightAlpha);

	if (MistakeFlashElapsed >= 0.0f)
	{
		// the first frames: a bright flash
		static constexpr float FlashPart = 0.07f;
		if (MistakeFlashElapsed < FlashPart)
		{
			Scale *= MistakeFlashScale;
		}
		else
		{
			// then random dips, a new one every few hundredths of a second
			if (MistakeFlashElapsed >= MistakeFlickerUntil)
			{
				MistakeFlickerScale = FMath::FRandRange(0.15f, 1.0f);
				MistakeFlickerUntil = MistakeFlashElapsed + FMath::FRandRange(0.03f, 0.08f);
			}
			Scale *= MistakeFlickerScale;
		}
	}

	MinigameLight->SetIntensity(MinigameLightIntensity * Scale);
}

void AFuseBox::UnlockInput()
{
	bInputLocked = false;
}

void AFuseBox::FinishMistake()
{
	bMistakePending = false;
	ResetSwitches(false);
}

void AFuseBox::HandleSolved()
{
	bMinigameSolved = true;
	bInputLocked = true;
	SetAimedSwitch(INDEX_NONE);

	if (SolvedSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SolvedSound, GetActorLocation());
	}

	BP_OnMinigameSolved();

	UWorld* GameWorld = GetWorld();
	if (GameWorld && SolvedRestoreDelay > 0.0f)
	{
		GameWorld->GetTimerManager().SetTimer(SolvedTimer, this, &AFuseBox::FinishSolvedRestore, SolvedRestoreDelay, false);
	}
	else
	{
		FinishSolvedRestore();
	}
}

void AFuseBox::FinishSolvedRestore()
{
	RestorePower();

	UWorld* GameWorld = GetWorld();
	if (GameWorld && SolvedExitDelay > 0.0f)
	{
		GameWorld->GetTimerManager().SetTimer(SolvedTimer, this, &AFuseBox::FinishSolvedExit, SolvedExitDelay, false);
	}
	else
	{
		FinishSolvedExit();
	}
}

void AFuseBox::FinishSolvedExit()
{
	ExitMinigame(false);
}

void AFuseBox::SetPlayerHidden(APawn* PlayerPawn, bool bHide)
{
	if (!PlayerPawn)
	{
		return;
	}

	if (bHide)
	{
		// remember whether the body was visible, so a pawn hidden by someone else stays hidden
		HiddenActors.Reset();

		TArray<AActor*> Attached;
		PlayerPawn->GetAttachedActors(Attached, true, true);
		Attached.Add(PlayerPawn);

		for (AActor* Actor : Attached)
		{
			if (Actor && !Actor->IsHidden())
			{
				Actor->SetActorHiddenInGame(true);
				HiddenActors.Add(Actor);
			}
		}
	}
	else
	{
		// the phone was out when the minigame began and has been put away since: it stays hidden
		const AHorrorMainPlayerController* HorrorController = Cast<AHorrorMainPlayerController>(MinigamePlayer.Get());
		const UHorrorPhoneComponent* PhoneComp = HorrorController ? HorrorController->GetPhone() : nullptr;
		const AActor* StowedPhone = (PhoneComp && !PhoneComp->IsPhoneOut()) ? PhoneComp->GetPhone() : nullptr;

		for (const TWeakObjectPtr<AActor>& Actor : HiddenActors)
		{
			if (Actor.IsValid() && Actor.Get() != StowedPhone)
			{
				Actor->SetActorHiddenInGame(false);
			}
		}
		HiddenActors.Reset();
	}
}

#undef LOCTEXT_NAMESPACE
