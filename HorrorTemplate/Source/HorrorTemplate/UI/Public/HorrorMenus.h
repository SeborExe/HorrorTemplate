// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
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

protected:

	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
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
