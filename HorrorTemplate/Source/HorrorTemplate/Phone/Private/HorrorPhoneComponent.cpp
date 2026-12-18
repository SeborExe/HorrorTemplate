// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneComponent.h"
#include "HorrorPhone.h"
#include "HorrorPhoneApp.h"
#include "HorrorPhoneWidget.h"
#include "HorrorPlayerPawn.h"
#include "HorrorMainPlayerController.h"
#include "HorrorConversationComponent.h"
#include "HorrorGameFlow.h"
#include "HorrorSettings.h"
#include "HidingComponent.h"
#include "InteractionComponent.h"
#include "InventoryComponent.h"
#include "JournalComponent.h"
#include "ItemBase.h"
#include "LightItem.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "HorrorTemplate.h"

static TAutoConsoleVariable<int32> CVarHorrorPhoneDebug(
	TEXT("Horror.Phone.Debug"),
	0,
	TEXT("1 = draw the phone's hand target (Grip, long axes) and the hand_r bone (short axes), and print their distance"));

UHorrorPhoneComponent::UHorrorPhoneComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// the pawn's animation (prerequisite on this tick) runs in PrePhysics and reads this frame's pose
	PrimaryComponentTick.TickGroup = TG_PrePhysics;

	ClockText = NSLOCTEXT("HorrorPhone", "DefaultClock", "23:47");
}

void UHorrorPhoneComponent::BeginPlay()
{
	Super::BeginPlay();

	// after the controller's tick: the view rotation is this frame's
	AddTickPrerequisiteActor(GetOwner());

	// empty sound slots: the defaults from Project Settings -> Horror Template
	HorrorDefaultSounds::Fill(RaiseSound, &UHorrorProjectSettings::PhoneRaiseSound);
	HorrorDefaultSounds::Fill(StowSound, &UHorrorProjectSettings::PhoneStowSound);
	HorrorDefaultSounds::Fill(NavigateSound, &UHorrorProjectSettings::PhoneNavigateSound);
	HorrorDefaultSounds::Fill(SelectSound, &UHorrorProjectSettings::PhoneSelectSound);
	HorrorDefaultSounds::Fill(BackSound, &UHorrorProjectSettings::PhoneBackSound);
	HorrorDefaultSounds::Fill(BuzzSound, &UHorrorProjectSettings::PhoneBuzzSound);

	// works out of the box: one flashlight app when nothing was set up
	if (Apps.IsEmpty())
	{
		Apps.Add(NewObject<UHorrorPhoneApp_Flashlight>(this));
	}

	for (UHorrorPhoneApp* App : Apps)
	{
		if (App)
		{
			App->InitApp(this);
		}
	}
}

void UHorrorPhoneComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetInteractionBlock(false);
	RestoreHandItem();
	OrderPawnMeshes(nullptr);

	if (Phone)
	{
		Phone->Destroy();
		Phone = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

AHorrorPlayerPawn* UHorrorPhoneComponent::GetPlayerPawn() const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	return PlayerController ? Cast<AHorrorPlayerPawn>(PlayerController->GetPawn()) : nullptr;
}

UInventoryComponent* UHorrorPhoneComponent::GetInventory() const
{
	const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner());
	return PlayerController ? PlayerController->GetInventory() : nullptr;
}

void UHorrorPhoneComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!EnsurePhone())
	{
		return;
	}

	const UWorld* MyWorld = GetWorld();
	const double Now = MyWorld ? MyWorld->GetTimeSeconds() : 0.0;

	// TAB held: away at once, LED off
	if (PressTime >= 0.0 && !bPressConsumed && Mode != EHorrorPhoneMode::Stowed && Now - PressTime >= HoldToStowTime)
	{
		bPressConsumed = true;
		StowPhone();
	}

	// hiding, inspecting, journal, conversation, scripted scene, game over: put it away
	if (Mode != EHorrorPhoneMode::Stowed && !CanUsePhone())
	{
		StowPhone();
	}

	// vibration sound: one 0.4 s burst as each buzz starts (same clock as the shake in the pose)
	if (bVibrating && BuzzSound && FMath::Fmod(Now, 1.0) < 0.15)
	{
		const int64 BuzzSecond = static_cast<int64>(Now);
		if (BuzzSecond != LastBuzzSecond)
		{
			LastBuzzSecond = BuzzSecond;
			PlayPhoneSound(BuzzSound);
		}
	}

	// procedural raise / lower and pose change
	const float TargetRaise = Mode != EHorrorPhoneMode::Stowed ? 1.0f : 0.0f;
	const float TargetTorch = Mode == EHorrorPhoneMode::Torch ? 1.0f : 0.0f;
	const UHorrorPhoneApp* ActiveApp = GetOpenApp();
	const float TargetRead = Mode == EHorrorPhoneMode::Using && ActiveApp && ActiveApp->WantsCloseUp() ? 1.0f : 0.0f;
	const float TargetCall = Mode == EHorrorPhoneMode::Call ? 1.0f : 0.0f;
	RaiseAlpha = FMath::FInterpConstantTo(RaiseAlpha, TargetRaise, DeltaTime, 1.0f / FMath::Max(RaiseTime, 0.05f));
	TorchAlpha = FMath::FInterpConstantTo(TorchAlpha, TargetTorch, DeltaTime, 1.0f / FMath::Max(PoseChangeTime, 0.05f));
	ReadAlpha = FMath::FInterpConstantTo(ReadAlpha, TargetRead, DeltaTime, 1.0f / FMath::Max(PoseChangeTime, 0.05f));
	CallAlpha = FMath::FInterpConstantTo(CallAlpha, TargetCall, DeltaTime, 1.0f / FMath::Max(PoseChangeTime, 0.05f));

	if (IsPhoneOut())
	{
		UpdatePhoneTransform();
		UpdateHandItem();
	}
	else
	{
		// fully in the pocket
		if (!Phone->IsHidden())
		{
			Phone->SetActorHiddenInGame(true);
		}
		RestoreHandItem();
	}

	BatteryLevel = Phone->GetBatteryLevel();

	UpdateWidget();

	if (CVarHorrorPhoneDebug.GetValueOnGameThread() > 0 && IsPhoneOut())
	{
		DrawDebug();
	}
}

bool UHorrorPhoneComponent::EnsurePhone()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return false;
	}

	AHorrorPlayerPawn* Pawn = Cast<AHorrorPlayerPawn>(PlayerController->GetPawn());
	UCameraComponent* Camera = Pawn ? Pawn->GetFirstPersonCameraComponent() : nullptr;

	if (!Camera)
	{
		// no pawn (dead / unpossessed): nothing in the hand
		if (Phone && IsPhoneOut())
		{
			SnapStowed();
		}
		return false;
	}

	if (!Phone)
	{
		TSubclassOf<AHorrorPhone> ClassToSpawn = PhoneClass;
		if (!ClassToSpawn)
		{
			ClassToSpawn = UHorrorProjectSettings::Get()->PhoneClass.LoadSynchronous();
		}

		if (!ClassToSpawn)
		{
			if (!bReportedMissingClass)
			{
				bReportedMissingClass = true;
				UE_LOG(LogHorrorTemplate, Warning, TEXT("Phone: no Phone Class (Project Settings -> Horror Template -> Phone), TAB does nothing."));
			}
			return false;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = Pawn;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		Phone = GetWorld()->SpawnActor<AHorrorPhone>(ClassToSpawn, Camera->GetComponentTransform(), SpawnParams);
		if (!Phone)
		{
			return false;
		}

		Phone->SetBatteryLevel(BatteryLevel);
		Phone->SetActorHiddenInGame(true);
	}

	// first spawn or a new pawn: onto its camera (UpdatePhoneTransform moves it to the hand socket while it is out)
	if (Phone->GetAttachParentActor() != Pawn)
	{
		Phone->SetOwner(Pawn);
		AttachPhone(Camera, NAME_None);
		Phone->SetActorRelativeTransform(StowedPose);
		OrderPawnMeshes(Pawn);
	}

	return true;
}

bool UHorrorPhoneComponent::CanUsePhone() const
{
	if (!bPhoneAvailable)
	{
		return false;
	}

	const AHorrorPlayerPawn* Pawn = GetPlayerPawn();
	if (!Pawn || !Pawn->GetFirstPersonCameraComponent())
	{
		return false;
	}

	if (UHorrorGameFlowLibrary::IsGameOver(this))
	{
		return false;
	}

	// a call holds the player in its dialogue (ignored input, blocked interaction): that is fine at the ear
	if (Mode == EHorrorPhoneMode::Call)
	{
		return true;
	}

	// scripted scene holding the player
	if (Pawn->IsMoveInputIgnored())
	{
		return false;
	}

	const UHidingComponent* Hiding = Pawn->GetHiding();
	if (Hiding && Hiding->IsBusy())
	{
		return false;
	}

	const UInteractionComponent* Interaction = Pawn->GetInteraction();
	if (Interaction)
	{
		if (Interaction->IsInspecting() || Interaction->IsReading())
		{
			return false;
		}

		// blocked by someone else than the open phone UI
		if (Interaction->IsInteractionBlocked() && BlockedInteraction.Get() != Interaction)
		{
			return false;
		}
	}

	if (const AHorrorMainPlayerController* PlayerController = Cast<AHorrorMainPlayerController>(GetOwner()))
	{
		const UJournalComponent* Journal = PlayerController->GetJournal();
		if (Journal && Journal->IsJournalOpen())
		{
			return false;
		}

		const UHorrorConversationComponent* Conversation = PlayerController->GetConversation();
		if (Conversation && Conversation->IsInConversation())
		{
			return false;
		}
	}

	return true;
}

// ---------- input

void UHorrorPhoneComponent::PhonePressed()
{
	// during a call the dialogue has the input (TAB does nothing)
	if (Mode == EHorrorPhoneMode::Call)
	{
		return;
	}

	const UWorld* MyWorld = GetWorld();
	PressTime = MyWorld ? MyWorld->GetTimeSeconds() : 0.0;

	// a stowed phone comes up on the press itself; this press is then done (no hold, no toggle on release)
	if (Mode == EHorrorPhoneMode::Stowed)
	{
		bPressConsumed = true;
		RaisePhone();
		return;
	}

	bPressConsumed = false;
}

void UHorrorPhoneComponent::PhoneReleased()
{
	if (PressTime < 0.0)
	{
		return;
	}

	const bool bWasConsumed = bPressConsumed;
	PressTime = -1.0;
	bPressConsumed = false;

	if (bWasConsumed)
	{
		return;
	}

	switch (Mode)
	{
	case EHorrorPhoneMode::Using:
		if (IsFlashlightOn())
		{
			SetMode(EHorrorPhoneMode::Torch);
		}
		else
		{
			StowPhone();
		}
		break;

	case EHorrorPhoneMode::Torch:
		SetMode(EHorrorPhoneMode::Using);
		break;

	case EHorrorPhoneMode::Stowed:
	case EHorrorPhoneMode::Call:
		break;
	}
}

void UHorrorPhoneComponent::Navigate(const FVector2D& Value)
{
	const FIntPoint Direction(
		FMath::Abs(Value.X) >= 0.5 ? static_cast<int32>(FMath::Sign(Value.X)) : 0,
		FMath::Abs(Value.Y) >= 0.5 ? static_cast<int32>(FMath::Sign(Value.Y)) : 0);

	// one step per new direction (a held key or a fast wheel doesn't race through the apps)
	if (Direction == LastNavDirection)
	{
		return;
	}
	LastNavDirection = Direction;

	if (Direction == FIntPoint::ZeroValue || !IsUIOpen())
	{
		return;
	}

	if (UHorrorPhoneApp* App = GetOpenApp())
	{
		if (App->HandleNavigate(Direction))
		{
			PlayPhoneSound(NavigateSound);
		}
		return;
	}

	const int32 Count = GetVisibleApps().Num();
	if (Count == 0)
	{
		return;
	}

	// left / right by one, up / down by a row
	const int32 Columns = FMath::Max(HomeColumns, 1);
	const int32 Step = Direction.X != 0 ? Direction.X : -Direction.Y * Columns;
	const int32 NewIndex = FMath::Clamp(SelectedIndex + Step, 0, Count - 1);

	if (NewIndex != SelectedIndex)
	{
		SelectedIndex = NewIndex;
		PlayPhoneSound(NavigateSound);

		if (UHorrorPhoneWidget* Widget = GetWidget())
		{
			Widget->SelectionChanged(SelectedIndex);
		}
	}
}

void UHorrorPhoneComponent::NavigateReleased()
{
	LastNavDirection = FIntPoint::ZeroValue;
}

void UHorrorPhoneComponent::Select()
{
	if (!IsUIOpen())
	{
		return;
	}

	if (UHorrorPhoneApp* App = GetOpenApp())
	{
		if (App->HandleSelect())
		{
			PlayPhoneSound(SelectSound);
		}
		return;
	}

	const TArray<UHorrorPhoneApp*> Visible = GetVisibleApps();
	if (Visible.IsValidIndex(SelectedIndex))
	{
		OpenAppAt(Apps.IndexOfByKey(Visible[SelectedIndex]));
	}
}

void UHorrorPhoneComponent::Back()
{
	if (!IsUIOpen())
	{
		return;
	}

	if (UHorrorPhoneApp* App = GetOpenApp())
	{
		if (!App->HandleBack())
		{
			CloseApp();
		}
		PlayPhoneSound(BackSound);
		return;
	}

	// home screen: leave the phone like TAB does
	if (IsFlashlightOn())
	{
		SetMode(EHorrorPhoneMode::Torch);
	}
	else
	{
		StowPhone();
	}
}

// ---------- state

float UHorrorPhoneComponent::GetHandIKAlpha() const
{
	// on almost at once: with the Hand Socket the phone is wherever the hand is
	return FMath::SmoothStep(0.0f, 0.1f, RaiseAlpha);
}

bool UHorrorPhoneComponent::IsLookFree() const
{
	const UHorrorPhoneApp* ActiveApp = GetOpenApp();
	return IsUIOpen() && ActiveApp && ActiveApp->WantsFreeLook();
}

float UHorrorPhoneComponent::GetLookScale() const
{
	const UHorrorPhoneApp* ActiveApp = GetOpenApp();
	return IsUIOpen() && ActiveApp && ActiveApp->WantsFreeLook() ? ActiveApp->GetLookScale() : 1.0f;
}

UHorrorPhoneApp* UHorrorPhoneComponent::GetOpenApp() const
{
	return Apps.IsValidIndex(OpenAppIndex) ? Apps[OpenAppIndex].Get() : nullptr;
}

TArray<UHorrorPhoneApp*> UHorrorPhoneComponent::GetVisibleApps() const
{
	TArray<UHorrorPhoneApp*> Visible;
	for (UHorrorPhoneApp* App : Apps)
	{
		if (App && App->IsAppVisible())
		{
			Visible.Add(App);
		}
	}
	return Visible;
}

UHorrorPhoneApp* UHorrorPhoneComponent::FindApp(FName AppId) const
{
	for (UHorrorPhoneApp* App : Apps)
	{
		if (App && App->GetAppId() == AppId)
		{
			return App;
		}
	}
	return nullptr;
}

// ---------- scripting

bool UHorrorPhoneComponent::RaisePhone()
{
	if (Mode == EHorrorPhoneMode::Using)
	{
		return true;
	}

	// at the ear: the call ends first
	if (Mode == EHorrorPhoneMode::Call)
	{
		return false;
	}

	if (!EnsurePhone() || !CanUsePhone())
	{
		return false;
	}

	SetMode(EHorrorPhoneMode::Using);
	return true;
}

void UHorrorPhoneComponent::StowPhone()
{
	if (Phone)
	{
		Phone->TurnOff();
	}

	if (Mode != EHorrorPhoneMode::Stowed)
	{
		SetMode(EHorrorPhoneMode::Stowed);
	}
}

bool UHorrorPhoneComponent::OpenApp(FName AppId)
{
	UHorrorPhoneApp* App = FindApp(AppId);
	if (!App || !App->IsAppVisible() || !RaisePhone())
	{
		return false;
	}

	const int32 VisibleIndex = GetVisibleApps().IndexOfByKey(App);
	if (VisibleIndex != INDEX_NONE)
	{
		SelectedIndex = VisibleIndex;
	}

	OpenAppAt(Apps.IndexOfByKey(App));
	return true;
}

void UHorrorPhoneComponent::OpenAppAt(int32 AppIndex)
{
	if (!Apps.IsValidIndex(AppIndex) || !Apps[AppIndex] || AppIndex == OpenAppIndex)
	{
		return;
	}

	CloseApp();

	OpenAppIndex = AppIndex;
	UHorrorPhoneApp* App = Apps[AppIndex];

	PlayPhoneSound(SelectSound);

	if (UHorrorPhoneWidget* Widget = GetWidget())
	{
		Widget->PlayPageTransition();
		Widget->AppOpened(App);
	}

	App->OnOpened();
}

void UHorrorPhoneComponent::CloseApp()
{
	UHorrorPhoneApp* App = GetOpenApp();
	OpenAppIndex = INDEX_NONE;

	if (!App)
	{
		return;
	}

	App->OnClosed();

	if (UHorrorPhoneWidget* Widget = GetWidget())
	{
		Widget->PlayPageTransition();
		Widget->AppClosed(App);
	}
}

void UHorrorPhoneComponent::SetFlashlightOn(bool bOn)
{
	if (!Phone)
	{
		return;
	}

	if (bOn)
	{
		Phone->TurnOn();
	}
	else
	{
		Phone->TurnOff();
	}
}

void UHorrorPhoneComponent::ToggleFlashlight()
{
	SetFlashlightOn(!IsFlashlightOn());
}

bool UHorrorPhoneComponent::IsFlashlightOn() const
{
	return Phone && Phone->IsOn();
}

void UHorrorPhoneComponent::SetPhoneAvailable(bool bAvailable)
{
	bPhoneAvailable = bAvailable;

	if (!bPhoneAvailable)
	{
		StowPhone();
	}
}

void UHorrorPhoneComponent::SetClockText(FText NewTime)
{
	ClockText = NewTime;

	if (UHorrorPhoneWidget* Widget = GetWidget())
	{
		Widget->ClockChanged(ClockText);
	}
}

void UHorrorPhoneComponent::SetBatteryLevel(float NewLevel)
{
	BatteryLevel = FMath::Clamp(NewLevel, 0.0f, 100.0f);

	if (Phone)
	{
		Phone->SetBatteryLevel(BatteryLevel);
	}
}

bool UHorrorPhoneComponent::BeginCallHold()
{
	if (Mode == EHorrorPhoneMode::Call)
	{
		return true;
	}

	if (!bPhoneAvailable || !EnsurePhone() || UHorrorGameFlowLibrary::IsGameOver(this))
	{
		return false;
	}

	CloseApp();

	// the LED points at the wall next to the head: off
	if (Phone)
	{
		Phone->TurnOff();
	}

	PressTime = -1.0;
	bPressConsumed = false;
	LastNavDirection = FIntPoint::ZeroValue;
	bVibrating = false;

	SetMode(EHorrorPhoneMode::Call);
	return true;
}

void UHorrorPhoneComponent::EndCallHold()
{
	if (Mode == EHorrorPhoneMode::Call)
	{
		StowPhone();
	}
}

void UHorrorPhoneComponent::RefreshHomeScreen()
{
	const TArray<UHorrorPhoneApp*> Visible = GetVisibleApps();
	SelectedIndex = Visible.IsEmpty() ? 0 : FMath::Clamp(SelectedIndex, 0, Visible.Num() - 1);

	// the open app was hidden
	const UHorrorPhoneApp* App = GetOpenApp();
	if (App && !App->IsAppVisible())
	{
		CloseApp();
	}

	if (UHorrorPhoneWidget* Widget = GetWidget())
	{
		Widget->ShowHome(Visible, SelectedIndex, FMath::Max(HomeColumns, 1));
	}
}

// ---------- modes and poses

void UHorrorPhoneComponent::SetMode(EHorrorPhoneMode NewMode)
{
	if (Mode == NewMode)
	{
		return;
	}

	const EHorrorPhoneMode OldMode = Mode;
	Mode = NewMode;

	// the UI owns E / clicks: no item focus, no prompts
	SetInteractionBlock(Mode == EHorrorPhoneMode::Using);

	if (OldMode == EHorrorPhoneMode::Stowed)
	{
		if (Phone)
		{
			if (RaiseAlpha <= 0.0f)
			{
				Phone->SetActorRelativeTransform(StowedPose);
			}
			Phone->SetActorHiddenInGame(false);
		}
		UpdateHandItem();
		PlayPhoneSound(RaiseSound);
	}

	if (Mode == EHorrorPhoneMode::Stowed)
	{
		CloseApp();
		PressTime = -1.0;
		LastNavDirection = FIntPoint::ZeroValue;
		PlayPhoneSound(StowSound);
	}

	if (UHorrorPhoneWidget* Widget = GetWidget())
	{
		Widget->ModeChanged(Mode);
	}

	OnModeChanged.Broadcast(Mode);
}

void UHorrorPhoneComponent::SnapStowed()
{
	if (Phone)
	{
		Phone->TurnOff();
	}

	SetMode(EHorrorPhoneMode::Stowed);
	RaiseAlpha = 0.0f;
	TorchAlpha = 0.0f;
	ReadAlpha = 0.0f;
	CallAlpha = 0.0f;
	bVibrating = false;
	bHeldPoseValid = false;

	if (Phone)
	{
		Phone->SetActorHiddenInGame(true);
	}
	RestoreHandItem();
}

FTransform UHorrorPhoneComponent::GetCurrentPose() const
{
	const float RaiseEase = FMath::InterpEaseInOut(0.0f, 1.0f, RaiseAlpha, 2.0f);
	const float TorchEase = FMath::InterpEaseInOut(0.0f, 1.0f, TorchAlpha, 2.0f);
	const float ReadEase = FMath::InterpEaseInOut(0.0f, 1.0f, ReadAlpha, 2.0f);
	const float CallEase = FMath::InterpEaseInOut(0.0f, 1.0f, CallAlpha, 2.0f);

	FTransform UsingPose;
	UsingPose.Blend(UsePose, ReadPose, ReadEase);

	FTransform HandPose;
	HandPose.Blend(UsingPose, TorchPose, TorchEase);

	FTransform UpPose;
	UpPose.Blend(HandPose, CallPose, CallEase);

	FTransform Pose;
	Pose.Blend(StowedPose, UpPose, RaiseEase);

	const UWorld* MyWorld = GetWorld();
	const double Time = MyWorld ? MyWorld->GetTimeSeconds() : 0.0;

	// slight drift of a hand holding something
	if (IdleSway > 0.0f)
	{
		const FVector Sway(0.0, FMath::Sin(Time * 0.9) * IdleSway, FMath::Sin(Time * 1.3) * IdleSway);
		Pose.AddToTranslation(Sway * RaiseEase);
	}

	// an incoming call: short buzzes (0.4 s of every second)
	if (bVibrating && VibrateAmplitude > 0.0f && FMath::Fmod(Time, 1.0) < 0.4)
	{
		const double Buzz = FMath::Sin(Time * UE_DOUBLE_TWO_PI * 30.0) * VibrateAmplitude;
		Pose.AddToTranslation(FVector(0.0, Buzz, Buzz * 0.5) * RaiseEase);
	}

	return Pose;
}

void UHorrorPhoneComponent::UpdatePhoneTransform()
{
	if (!Phone)
	{
		return;
	}

	const AHorrorPlayerPawn* Pawn = GetPlayerPawn();
	USkeletalMeshComponent* ArmsMesh = Pawn ? Pawn->GetFirstPersonMesh() : nullptr;
	UCameraComponent* Camera = Pawn ? Pawn->GetFirstPersonCameraComponent() : nullptr;

	UpdateHandInPhone(ArmsMesh);

	HeldPose = FitPoseToArm(GetCurrentPose());
	bHeldPoseValid = true;

	if (bHandFromSocket)
	{
		// in the hand: the animation puts the hand (and so the phone) on HeldPose
		AttachPhone(ArmsMesh, HandSocket);
		Phone->SetActorRelativeTransform(FTransform::Identity);
	}
	else if (Camera)
	{
		AttachPhone(Camera, NAME_None);
		Phone->SetActorRelativeTransform(HeldPose);
	}
}

void UHorrorPhoneComponent::AttachPhone(USceneComponent* Parent, FName Socket)
{
	const USceneComponent* PhoneRoot = Phone ? Phone->GetRootComponent() : nullptr;
	if (!PhoneRoot || !Parent)
	{
		return;
	}

	if (PhoneRoot->GetAttachParent() != Parent || PhoneRoot->GetAttachSocketName() != Socket)
	{
		Phone->AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	}
}

void UHorrorPhoneComponent::UpdateHandInPhone(const USkeletalMeshComponent* ArmsMesh)
{
	static const FName HandBone(TEXT("hand_r"));
	static const FName KnuckleBone(TEXT("middle_01_r"));

	// the Grip: hand_r there, fingers as the phone says
	bHandFromSocket = false;
	HandInPhone = GetGripInPhone();
	HandFingerInPhone = Phone ? HandInPhone.GetRotation().RotateVector(Phone->GetHandFingerDirection().GetSafeNormal()) : FVector::ZeroVector;

	if (!Phone || !ArmsMesh || HandSocket.IsNone() || !ArmsMesh->DoesSocketExist(HandSocket) || !ArmsMesh->DoesSocketExist(HandBone))
	{
		return;
	}

	// the socket sits on hand_r: their relation doesn't change with the pose
	const FTransform HandWorld = ArmsMesh->GetSocketTransform(HandBone);
	FTransform SocketInHand = ArmsMesh->GetSocketTransform(HandSocket).GetRelativeTransform(HandWorld);
	SocketInHand.SetScale3D(FVector::OneVector);

	HandInPhone = SocketInHand.Inverse();
	bHandFromSocket = true;

	HandFingerInPhone = FVector::ZeroVector;
	if (ArmsMesh->DoesSocketExist(KnuckleBone))
	{
		const FVector FingerInHand = HandWorld.InverseTransformVectorNoScale(ArmsMesh->GetSocketLocation(KnuckleBone) - HandWorld.GetLocation()).GetSafeNormal();
		HandFingerInPhone = HandInPhone.GetRotation().RotateVector(FingerInHand);
	}
}

bool UHorrorPhoneComponent::GetViewTransform(FTransform& OutView) const
{
	const AHorrorPlayerPawn* Pawn = GetPlayerPawn();
	const UCameraComponent* Camera = Pawn ? Pawn->GetFirstPersonCameraComponent() : nullptr;
	if (!Camera)
	{
		return false;
	}

	// the camera turns to the view rotation late in the frame (camera update): use the rotation it will have
	OutView = Camera->GetComponentTransform();
	OutView.SetScale3D(FVector::OneVector);
	if (Camera->bUsePawnControlRotation)
	{
		OutView.SetRotation(Pawn->GetViewRotation().Quaternion());
	}
	return true;
}

FTransform UHorrorPhoneComponent::GetGripInPhone() const
{
	const USceneComponent* Grip = Phone ? Phone->GetGrip() : nullptr;
	return Grip ? Grip->GetComponentTransform().GetRelativeTransform(Phone->GetActorTransform()) : FTransform::Identity;
}

bool UHorrorPhoneComponent::GetHandTarget(FTransform& OutHand, FVector& OutElbowTarget, bool& bOutExactRotation) const
{
	FTransform View;
	if (!Phone || !bHeldPoseValid || !IsPhoneOut() || !GetViewTransform(View))
	{
		return false;
	}

	OutHand = HandInPhone * HeldPose * View;
	OutElbowTarget = View.TransformPosition(ElbowTargetOffset);
	bOutExactRotation = bHandFromSocket;
	return true;
}

FTransform UHorrorPhoneComponent::FitPoseToArm(const FTransform& DesiredPose)
{
	DebugArmLength = 0.0f;
	DebugReach = 0.0f;
	DebugPull = 1.0f;
	DebugWristBend = 0.0f;

	static const FName ShoulderBone(TEXT("upperarm_r"));
	static const FName ElbowBone(TEXT("lowerarm_r"));
	static const FName WristBone(TEXT("hand_r"));

	const AHorrorPlayerPawn* Pawn = GetPlayerPawn();
	const USkeletalMeshComponent* ArmsMesh = Pawn ? Pawn->GetFirstPersonMesh() : nullptr;
	FTransform View;
	if (!Phone || !ArmsMesh || !GetViewTransform(View)
		|| !ArmsMesh->DoesSocketExist(ShoulderBone) || !ArmsMesh->DoesSocketExist(ElbowBone) || !ArmsMesh->DoesSocketExist(WristBone))
	{
		return DesiredPose;
	}

	// everything in camera space (X forward, Y right, Z up). The shoulder doesn't move with the hand IK: last frame's bones are fine
	const FVector ShoulderWorld = ArmsMesh->GetBoneLocation(ShoulderBone);
	const FVector ElbowWorld = ArmsMesh->GetBoneLocation(ElbowBone);
	const FVector WristWorld = ArmsMesh->GetBoneLocation(WristBone);
	const double UpperLength = FVector::Dist(ShoulderWorld, ElbowWorld);
	const double LowerLength = FVector::Dist(ElbowWorld, WristWorld);
	if (UpperLength < 1.0 || LowerLength < 1.0)
	{
		return DesiredPose;
	}

	const FVector Shoulder = View.InverseTransformPosition(ShoulderWorld);
	FTransform Pose = DesiredPose;
	FVector Wrist = (HandInPhone * Pose).GetLocation();

	DebugShoulder = Shoulder;
	DebugArmLength = static_cast<float>(UpperLength + LowerLength);

	// 1. reach: slide the phone along the view ray (same place on the screen) until the wrist is close enough
	const double Reach = (UpperLength + LowerLength) * MaxReach;
	if (MaxReach < 1.0f && FVector::Dist(Wrist, Shoulder) > Reach)
	{
		const FVector Ray = Pose.GetLocation();
		const FVector FromShoulder = Wrist - Shoulder;
		const double RaySq = Ray.SizeSquared();
		if (RaySq > UE_KINDA_SMALL_NUMBER)
		{
			// |FromShoulder + Slide * Ray| = Reach, the root nearest to 0 (Slide <= 0 moves towards the camera)
			const double RayDot = FVector::DotProduct(FromShoulder, Ray);
			const double Disc = RayDot * RayDot - RaySq * (FromShoulder.SizeSquared() - Reach * Reach);
			double Slide = Disc >= 0.0 ? (-RayDot + FMath::Sqrt(Disc)) / RaySq : -RayDot / RaySq;
			Slide = FMath::Clamp(Slide, static_cast<double>(MinPullRatio) - 1.0, 0.0);

			Pose.SetLocation(Ray * (1.0 + Slide));
			Wrist += Ray * Slide;
			DebugPull = static_cast<float>(1.0 + Slide);
		}
	}

	DebugReach = static_cast<float>(FVector::Dist(Wrist, Shoulder) / (UpperLength + LowerLength));

	// 2. the forearm as the Two Bone IK will place it: elbow in the plane of shoulder, wrist and ElbowTargetOffset
	const FVector ToWrist = Wrist - Shoulder;
	const double WristDistance = ToWrist.Size();
	if (WristDistance < 1.0)
	{
		return Pose;
	}

	const FVector ArmDir = ToWrist / WristDistance;
	const double SolveDistance = FMath::Clamp(WristDistance, FMath::Abs(UpperLength - LowerLength) + 0.1, UpperLength + LowerLength - 0.1);
	const double Along = (UpperLength * UpperLength - LowerLength * LowerLength + SolveDistance * SolveDistance) / (2.0 * SolveDistance);
	const double Height = FMath::Sqrt(FMath::Max(UpperLength * UpperLength - Along * Along, 0.0));

	FVector BendDir = ElbowTargetOffset - Shoulder;
	BendDir -= ArmDir * FVector::DotProduct(BendDir, ArmDir);
	if (!BendDir.Normalize())
	{
		return Pose;
	}

	const FVector Elbow = Shoulder + ArmDir * Along + BendDir * Height;
	FVector Forearm = Wrist - Elbow;
	if (!Forearm.Normalize())
	{
		return Pose;
	}

	// 3. wrist bend: tilt the phone with the hand (about the wrist) towards the forearm
	if (HandFingerInPhone.IsNearlyZero())
	{
		return Pose;
	}

	const FVector Finger = Pose.GetRotation().RotateVector(HandFingerInPhone);
	const double Bend = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Finger, Forearm), -1.0, 1.0)));
	DebugWristBend = static_cast<float>(Bend);

	if (Bend > MaxWristBend)
	{
		FVector TiltAxis = FVector::CrossProduct(Finger, Forearm);
		if (TiltAxis.Normalize())
		{
			const FQuat Tilt(TiltAxis, FMath::DegreesToRadians(Bend - static_cast<double>(MaxWristBend)));
			Pose.SetLocation(Wrist + Tilt.RotateVector(Pose.GetLocation() - Wrist));
			Pose.SetRotation(Tilt * Pose.GetRotation());
		}
	}

	return Pose;
}

void UHorrorPhoneComponent::OrderPawnMeshes(AHorrorPlayerPawn* Pawn)
{
	AActor* MyOwner = GetOwner();

	for (const TWeakObjectPtr<USkeletalMeshComponent>& OldMesh : OrderedMeshes)
	{
		if (USkeletalMeshComponent* Mesh = OldMesh.Get())
		{
			Mesh->RemoveTickPrerequisiteComponent(this);
			Mesh->RemoveTickPrerequisiteActor(MyOwner);
		}
	}
	OrderedMeshes.Reset();

	if (!Pawn)
	{
		return;
	}

	// the hand IK reads the phone's pose and the view rotation (set in the controller's tick)
	TArray<USkeletalMeshComponent*> PawnMeshes;
	Pawn->GetComponents<USkeletalMeshComponent>(PawnMeshes);

	for (USkeletalMeshComponent* Mesh : PawnMeshes)
	{
		Mesh->AddTickPrerequisiteComponent(this);
		Mesh->AddTickPrerequisiteActor(MyOwner);
		OrderedMeshes.Add(Mesh);
	}
}

void UHorrorPhoneComponent::UpdateHandItem()
{
	UInventoryComponent* PlayerInventory = GetInventory();
	AItemBase* HandItem = PlayerInventory ? PlayerInventory->GetEquippedItem(EItemEquipHand::Right) : nullptr;

	// a different item in the hand now (picked up, swapped): the old one is the inventory's again
	if (HiddenHandItem.Get() != HandItem)
	{
		HiddenHandItem.Reset();
		bRestoreHandLight = false;

		if (HandItem)
		{
			HiddenHandItem = HandItem;

			if (ALightItem* HandLight = Cast<ALightItem>(HandItem))
			{
				bRestoreHandLight = HandLight->IsOn();
				HandLight->TurnOff();
			}
		}
	}

	// the inventory may show it again (reattach): keep it hidden
	if (HandItem && !HandItem->IsHidden())
	{
		HandItem->SetActorHiddenInGame(true);
	}
}

void UHorrorPhoneComponent::RestoreHandItem()
{
	AItemBase* Item = HiddenHandItem.Get();
	HiddenHandItem.Reset();

	const bool bRestoreLight = bRestoreHandLight;
	bRestoreHandLight = false;

	const UInventoryComponent* PlayerInventory = GetInventory();
	if (!Item || !PlayerInventory || PlayerInventory->GetEquippedItem(EItemEquipHand::Right) != Item)
	{
		return;
	}

	Item->SetActorHiddenInGame(false);

	if (bRestoreLight)
	{
		if (ALightItem* HandLight = Cast<ALightItem>(Item))
		{
			HandLight->TurnOn();
		}
	}
}

void UHorrorPhoneComponent::SetInteractionBlock(bool bBlock)
{
	if (bBlock)
	{
		if (BlockedInteraction.IsValid())
		{
			return;
		}

		const AHorrorPlayerPawn* Pawn = GetPlayerPawn();
		if (UInteractionComponent* Interaction = Pawn ? Pawn->GetInteraction() : nullptr)
		{
			Interaction->SetInteractionBlocked(true);
			BlockedInteraction = Interaction;
		}
		return;
	}

	if (UInteractionComponent* Interaction = BlockedInteraction.Get())
	{
		Interaction->SetInteractionBlocked(false);
	}
	BlockedInteraction.Reset();
}

// ---------- screen widget

UHorrorPhoneWidget* UHorrorPhoneComponent::GetWidget() const
{
	return Phone ? Cast<UHorrorPhoneWidget>(Phone->GetScreenWidget()) : nullptr;
}

void UHorrorPhoneComponent::PushAllToWidget()
{
	UHorrorPhoneWidget* Widget = GetWidget();
	if (!Widget)
	{
		return;
	}

	Widget->SetPhoneComponent(this);

	RefreshHomeScreen();

	if (UHorrorPhoneApp* App = GetOpenApp())
	{
		Widget->AppOpened(App);
	}

	bWidgetLightOn = IsFlashlightOn();
	Widget->FlashlightChanged(bWidgetLightOn);

	WidgetBatteryPercent = FMath::CeilToInt(BatteryLevel);
	bWidgetBatteryLow = Phone && Phone->IsBatteryLow();
	Widget->BatteryChanged(static_cast<float>(WidgetBatteryPercent), bWidgetBatteryLow);

	Widget->ClockChanged(ClockText);
	Widget->ModeChanged(Mode);

	WidgetBadgeSum = GetBadgeSum();
	Widget->BadgesChanged();
}

void UHorrorPhoneComponent::UpdateWidget()
{
	UHorrorPhoneWidget* Widget = GetWidget();

	// the widget component creates its widget on its own schedule: fill it once it is there
	if (Widget != BoundWidget.Get())
	{
		BoundWidget = Widget;
		PushAllToWidget();
		return;
	}

	if (!Widget)
	{
		return;
	}

	const bool bLightOn = IsFlashlightOn();
	if (bLightOn != bWidgetLightOn)
	{
		bWidgetLightOn = bLightOn;
		Widget->FlashlightChanged(bLightOn);
	}

	const int32 Percent = FMath::CeilToInt(BatteryLevel);
	const bool bLow = Phone && Phone->IsBatteryLow();
	if (Percent != WidgetBatteryPercent || bLow != bWidgetBatteryLow)
	{
		WidgetBatteryPercent = Percent;
		bWidgetBatteryLow = bLow;
		Widget->BatteryChanged(static_cast<float>(Percent), bLow);
	}

	// badges of any app (journal entries, missed calls, messages) without every system telling the phone
	const int32 BadgeSum = GetBadgeSum();
	if (BadgeSum != WidgetBadgeSum)
	{
		WidgetBadgeSum = BadgeSum;
		Widget->BadgesChanged();
	}
}

int32 UHorrorPhoneComponent::GetBadgeSum() const
{
	// weighted by the position, so one badge going up while another goes down still counts as a change
	int32 Sum = 0;
	for (int32 AppIndex = 0; AppIndex < Apps.Num(); ++AppIndex)
	{
		if (const UHorrorPhoneApp* App = Apps[AppIndex])
		{
			Sum += App->GetBadgeCount() * (AppIndex + 1) * 1000 + (App->IsAppVisible() ? AppIndex + 1 : 0);
		}
	}
	return Sum;
}

void UHorrorPhoneComponent::PlayPhoneSound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

// ---------- save

void UHorrorPhoneComponent::OnPreSave_Implementation()
{
	if (Phone)
	{
		BatteryLevel = Phone->GetBatteryLevel();
	}
}

void UHorrorPhoneComponent::OnSaveDataLoaded_Implementation()
{
	// a loaded game starts with the phone in the pocket
	SnapStowed();

	if (Phone)
	{
		Phone->SetBatteryLevel(BatteryLevel);
	}

	if (UHorrorPhoneWidget* Widget = GetWidget())
	{
		Widget->ClockChanged(ClockText);
	}
}

// ---------- debug

void UHorrorPhoneComponent::DrawDebug() const
{
	const AHorrorPlayerPawn* Pawn = GetPlayerPawn();
	const UWorld* MyWorld = GetWorld();
	if (!Phone || !Pawn || !MyWorld)
	{
		return;
	}

	FTransform Target;
	FVector ElbowTarget = FVector::ZeroVector;
	bool bExactRotation = false;
	const bool bHasTarget = GetHandTarget(Target, ElbowTarget, bExactRotation);
	if (bHasTarget)
	{
		DrawDebugCoordinateSystem(MyWorld, Target.GetLocation(), Target.Rotator(), 6.0f, false, -1.0f, SDPG_Foreground, 0.2f);
	}

	const USkeletalMeshComponent* ArmsMesh = Pawn->GetFirstPersonMesh();
	if (ArmsMesh && ArmsMesh->DoesSocketExist(TEXT("hand_r")))
	{
		const FTransform Hand = ArmsMesh->GetSocketTransform(TEXT("hand_r"));
		DrawDebugCoordinateSystem(MyWorld, Hand.GetLocation(), Hand.Rotator(), 3.0f, false, -1.0f, SDPG_Foreground, 0.4f);

		// the bones are last frame's here: read it while standing still
		if (bHasTarget && GEngine)
		{
			const double Distance = FVector::Dist(Target.GetLocation(), Hand.GetLocation());
			GEngine->AddOnScreenDebugMessage(static_cast<uint64>(0x50484F4E45ull), 0.0f, FColor::Yellow,
				FString::Printf(TEXT("Phone: hand_r to target %.1f cm (raise %.2f, torch %.2f, %s)"), Distance, RaiseAlpha, TorchAlpha,
					bExactRotation ? TEXT("on the hand socket") : TEXT("Grip, no hand socket")));
			GEngine->AddOnScreenDebugMessage(static_cast<uint64>(0x50484F4E46ull), 0.0f, FColor::Yellow,
				FString::Printf(TEXT("Phone: shoulder (camera space) %s, arm %.1f cm, reach %.0f%%, pulled to %.0f%%, wrist bend %.0f deg (max %.0f)"),
					*DebugShoulder.ToCompactString(), DebugArmLength, DebugReach * 100.0f, DebugPull * 100.0f, DebugWristBend, MaxWristBend));

			// a socket on hand_r that holds the phone where it is now (to start the Hand Socket from)
			if (!bExactRotation)
			{
				const FTransform PhoneInHand = Phone->GetActorTransform().GetRelativeTransform(Hand);
				const FVector SocketLocation = PhoneInHand.GetLocation();
				const FRotator SocketRotation = PhoneInHand.Rotator();
				GEngine->AddOnScreenDebugMessage(static_cast<uint64>(0x50484F4E47ull), 0.0f, FColor::Cyan,
					FString::Printf(TEXT("Phone: same hold as a hand_r socket: Location X %.2f Y %.2f Z %.2f, Rotation X %.1f Y %.1f Z %.1f"),
						SocketLocation.X, SocketLocation.Y, SocketLocation.Z, SocketRotation.Roll, SocketRotation.Pitch, SocketRotation.Yaw));
			}
		}
	}
}
