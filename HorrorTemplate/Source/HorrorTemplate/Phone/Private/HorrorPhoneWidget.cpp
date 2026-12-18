// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneWidget.h"
#include "HorrorPhoneComponent.h"
#include "HorrorSettings.h"

UHorrorPhoneWidget::UHorrorPhoneWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// WBP_Phone's children (CLAUDE.md); a name the screen doesn't have is skipped
	FadedWidgets = {
		FHorrorFadedWidget(TEXT("NotificationBanner")),
		FHorrorFadedWidget(TEXT("InCallOverlay")),
		FHorrorFadedWidget(TEXT("TorchDim"), 0.2f, 0.2f),
		FHorrorFadedWidget(TEXT("LowBatteryPopup")),
		FHorrorFadedWidget(TEXT("BatteryEmptyPanel"), 0.15f, 0.0f)
	};
}

void UHorrorPhoneWidget::NativeConstruct()
{
	Super::NativeConstruct();

	FadeWatch.Init(this, FadedWidgets);
}

void UHorrorPhoneWidget::NativeDestruct()
{
	FadeWatch.Reset();
	PageFader.StopAll(true);

	Super::NativeDestruct();
}

void UHorrorPhoneWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// before the children paint: a child the Blueprint just showed starts at 0 opacity
	FadeWatch.Refresh();
}

void UHorrorPhoneWidget::PlayPageTransition()
{
	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	const float FadeTime = ProjectSettings ? ProjectSettings->PhonePageFadeTime : 0.12f;
	const float StartOpacity = ProjectSettings ? ProjectSettings->PhonePageStartOpacity : 0.3f;

	if (!HorrorUIFade::AreEnabled() || FadeTime <= KINDA_SMALL_NUMBER)
	{
		PageFader.StopAll(false);
		SetRenderOpacity(1.0f);
		return;
	}

	// from where a transition still running left it, if that is dimmer
	SetRenderOpacity(FMath::Min(GetRenderOpacity(), FMath::Clamp(StartOpacity, 0.0f, 1.0f)));
	PageFader.FadeTo(this, 1.0f, FadeTime);
}

void UHorrorPhoneWidget::SetPhoneComponent(UHorrorPhoneComponent* InPhoneComponent)
{
	// in the .cpp: TWeakObjectPtr needs the complete component type
	PhoneComponent = InPhoneComponent;
}

UHorrorPhoneComponent* UHorrorPhoneWidget::GetPhoneComponent() const
{
	return PhoneComponent.Get();
}
