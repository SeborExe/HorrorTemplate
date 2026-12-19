// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HorrorUIFade.h"
#include "HorrorMenus.generated.h"

/** The menu sounds of Project Settings -> Horror Template -> Default Sounds -> Menu */
UENUM(BlueprintType)
enum class EHorrorMenuSound : uint8
{
	Hover,
	Click,
	Back
};

/**
 *  Base for menu screens (main menu, pause, settings, confirm boxes). Takes keyboard focus; Escape fires
 *  "Back" (default: nothing - the screen decides: close the settings, resume from pause...).
 *  Fades (UI Fades -> Menu Fade Time): the screen fades in when built and whenever Set Visibility shows it, and
 *  fades out (no input meanwhile) before a hide takes effect. The pause menu fades out on close (Fade Out And Remove).
 */
UCLASS(Abstract)
class HORRORTEMPLATE_API UHorrorMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UHorrorMenuWidget(const FObjectInitializer& ObjectInitializer);

	/** Escape / gamepad back was pressed on this screen */
	UFUNCTION(BlueprintNativeEvent, Category = "Menu")
	void Back();
	virtual void Back_Implementation() {}

	/** Plays a menu sound (2D, also while paused) - for buttons: On Hovered -> Hover, On Clicked -> Click. Escape already plays Back */
	UFUNCTION(BlueprintCallable, Category = "Menu", meta = (WorldContext = "WorldContextObject"))
	static void PlayMenuSound(const UObject* WorldContextObject, EHorrorMenuSound MenuSound);

	/** Shown: fades in. Hidden (Collapsed / Hidden): fades out first, then hides */
	virtual void SetVisibility(ESlateVisibility InVisibility) override;

	/** Fades the whole screen in from 0 (done by itself when the screen is built) */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void PlayFadeIn();

	/** Fades out (no input meanwhile), then Remove From Parent. At once when fades are off */
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void FadeOutAndRemove();

	/** Fading out before Remove From Parent */
	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsClosing() const { return bClosing; }

	/** Stops a Fade Out And Remove and fades back in (e.g. the pause menu opened again while it was closing) */
	void CancelClose();

protected:

	/** This screen fades (UI Fades in Project Settings). Off = it pops as before */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu")
	bool bFadeScreen = true;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:

	FHorrorUIFader ScreenFader;

	/** Fading out before a hide (Set Visibility) / before Remove From Parent */
	bool bHiding = false;
	bool bClosing = false;
	ESlateVisibility PendingVisibility = ESlateVisibility::Collapsed;
	ESlateVisibility VisibilityBeforeClose = ESlateVisibility::SelfHitTestInvisible;

	/** Frame the screen was built in: visibility set up while building (Construct graphs) is applied at once */
	uint64 ConstructedFrame = MAX_uint64;

	bool CanFade() const;
	float GetScreenFadeTime() const;
	void FinishHide();
	void FinishClose();
};

/**
 *  Base for one focusable menu element (WBP_MenuButton, the settings rows): highlighted while it holds keyboard /
 *  gamepad focus (itself or a child, e.g. its Button or Slider) or the mouse is over it. "Highlight Changed" tells
 *  the Blueprint to show it (brighter text, "> "), so mouse, keyboard and gamepad look the same.
 *  Focus On Hover: the mouse moves the focus here, so only one element is lit and the arrows / d-pad go on from it
 *  (needs Is Focusable or a Desired Focus Widget, e.g. the inner Button). Moving the focus with the arrows / d-pad
 *  plays the menu Hover sound (the mouse hover sound stays in the Blueprint).
 */
UCLASS(Abstract)
class HORRORTEMPLATE_API UHorrorMenuItemWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Lit now (focused or hovered) */
	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsHighlighted() const { return bHighlighted; }

protected:

	/** The highlight turned on / off: show it (e.g. the hover look) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Menu", meta = (DisplayName = "Highlight Changed"))
	void HighlightChanged(bool bNowHighlighted);

	/** The mouse moves the focus to this element (one highlight at a time). Off = hover and focus light it separately */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu")
	bool bFocusOnHover = true;

	/** Focus moved here with the arrows / d-pad: play the menu Hover sound */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu")
	bool bPlayFocusSound = true;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:

	bool bInFocusPath = false;
	bool bMouseOver = false;
	bool bHighlighted = false;

	void RefreshHighlight();
};

/**
 *  Player controller of the main menu map: no pawn, the view from the level's menu camera (a Camera Actor
 *  tagged "MenuCamera", else the first one), MenuWidgetClass on screen, mouse cursor, UI-only input.
 *  Applies the player's settings (volumes, gamma, VHS strength) on start.
 */
UCLASS()
class HORRORTEMPLATE_API AHorrorMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	AHorrorMenuPlayerController();

	UFUNCTION(BlueprintPure, Category = "Menu")
	UHorrorMenuWidget* GetMenuWidget() const { return MenuWidget; }

protected:

	/** The main menu screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu")
	TSubclassOf<UHorrorMenuWidget> MenuWidgetClass;

	/** Camera Actor tag for the menu view */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu")
	FName MenuCameraTag = TEXT("MenuCamera");

	UPROPERTY(Transient)
	TObjectPtr<UHorrorMenuWidget> MenuWidget;

	virtual void BeginPlay() override;
};

/** Game mode of the main menu map: AHorrorMenuPlayerController, no pawn, no HUD */
UCLASS()
class HORRORTEMPLATE_API AHorrorMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AHorrorMenuGameMode();
};
