// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhone.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"

AHorrorPhone::AHorrorPhone(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	UStaticMeshComponent* PhoneMesh = GetMesh();
	PhoneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PhoneMesh->SetCastShadow(false);

	// 540 x 960 px on the 6.34 x 11.27 cm glass of SM_Phone. A widget faces +X, the screen faces -X: turned around
	Screen = CreateDefaultSubobject<UWidgetComponent>(TEXT("Screen"));
	Screen->SetupAttachment(PhoneMesh);
	Screen->SetWidgetSpace(EWidgetSpace::World);
	Screen->SetDrawSize(FVector2D(540.0, 960.0));
	Screen->SetRelativeLocation(FVector(-0.43, 0.0, 0.15));
	Screen->SetRelativeRotation(FRotator(0.0, 180.0, 0.0));
	Screen->SetRelativeScale3D(FVector(0.01174));
	Screen->SetBlendMode(EWidgetBlendMode::Opaque);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);

	// the wrist of a right hand holding the phone from behind: lower right, fingers reaching up to the left edge (console: Horror.Phone.Debug 1)
	Grip = CreateDefaultSubobject<USceneComponent>(TEXT("Grip"));
	Grip->SetupAttachment(PhoneMesh);
	Grip->SetRelativeLocation(FVector(3.0, 4.0, -5.0));

	// LED next to the back camera, shining forward (+X)
	if (UPointLightComponent* Led = GetLightComponent())
	{
		Led->SetRelativeLocation(FVector(0.6, 0.0, 4.35));
	}

	BatteryLifeSeconds = 600.0f;
}

void AHorrorPhone::BeginPlay()
{
	Super::BeginPlay();

	// drawn like the arms: first person FOV and scale, no clipping into walls
	GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	Screen->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);

	SetScreenBrightness(ScreenBrightness);
}

void AHorrorPhone::SetScreenBrightness(float NewBrightness)
{
	ScreenBrightness = FMath::Max(NewBrightness, 0.0f);
	ApplyScreenTint();
}

void AHorrorPhone::SetLowPowerDim(bool bDim)
{
	if (bLowPowerDim != bDim)
	{
		bLowPowerDim = bDim;
		ApplyScreenTint();
	}
}

void AHorrorPhone::ApplyScreenTint()
{
	const float Brightness = ScreenBrightness * (bLowPowerDim ? LowBatteryScreenScale : 1.0f);
	Screen->SetTintColorAndOpacity(FLinearColor(Brightness, Brightness, Brightness, 1.0f));
}

void AHorrorPhone::SetScreenOn(bool bOn)
{
	if (bScreenOn != bOn)
	{
		bScreenOn = bOn;
		Screen->SetVisibility(bOn);
	}
}

void AHorrorPhone::TurnOn()
{
	if (!bIsInfinite && BatteryLevel <= 0.0f)
	{
		return;
	}

	Super::TurnOn();
}

void AHorrorPhone::TurnOff()
{
	Super::TurnOff();
}

void AHorrorPhone::SetBatteryLevel(float NewLevel)
{
	BatteryLevel = FMath::Clamp(NewLevel, 0.0f, 100.0f);

	if (BatteryLevel <= 0.0f && !bIsInfinite)
	{
		TurnOff();
	}
}

UUserWidget* AHorrorPhone::GetScreenWidget() const
{
	return Screen ? Screen->GetUserWidgetObject() : nullptr;
}

FSaveKitPolicy AHorrorPhone::GetSavePolicy_Implementation() const
{
	FSaveKitPolicy Policy = Super::GetSavePolicy_Implementation();
	Policy.bExcludeFromSave = true;
	return Policy;
}
