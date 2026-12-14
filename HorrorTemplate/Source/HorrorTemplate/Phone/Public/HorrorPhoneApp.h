// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "HorrorPhoneApp.generated.h"

class UHorrorPhoneComponent;
class AHorrorPhone;
class UTexture2D;

/**
 *  One app on the phone's home screen. Created inline in the Apps list of the phone component
 *  (BP_HorrorPlayerController -> Phone -> Apps); a Blueprint subclass can make a new app.
 *  While the app is open the component passes it the input first: Navigate (arrows / wheel), Select (LMB / E)
 *  and Back (RMB / Esc). Return true when the app used it; Back returning false closes the app (home screen).
 *  The screen widget (UHorrorPhoneWidget) draws the app from "App Opened" and the app's own state.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class HORRORTEMPLATE_API UHorrorPhoneApp : public UObject
{
	GENERATED_BODY()

protected:

	/** Identifies the app for the widget and scripts, e.g. Flashlight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	FName AppId;

	/** Name under the icon */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	FText DisplayName;

	/** Icon on the home screen (T_App_*) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Hidden apps are not on the home screen (e.g. installed later by the story) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	bool bVisible = true;

	/** While open, the phone comes close to the eyes (the phone component's Read Pose), e.g. for reading messages */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	bool bCloseUp = false;

	/** While open, mouse look turns the player (e.g. the Camera app); else the view stays put */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	bool bFreeLook = false;

	/** The phone component that owns the app */
	UPROPERTY(Transient)
	TWeakObjectPtr<UHorrorPhoneComponent> OwnerPhone;

public:

	/** Called by the phone component once, before the first use */
	void InitApp(UHorrorPhoneComponent* InOwner);

	virtual UWorld* GetWorld() const override;

	UFUNCTION(BlueprintPure, Category="App")
	FName GetAppId() const { return AppId; }

	UFUNCTION(BlueprintPure, Category="App")
	FText GetDisplayName() const { return DisplayName; }

	UFUNCTION(BlueprintPure, Category="App")
	TSoftObjectPtr<UTexture2D> GetIcon() const { return Icon; }

	UFUNCTION(BlueprintPure, Category="App")
	bool IsAppVisible() const { return bVisible; }

	UFUNCTION(BlueprintPure, Category="App")
	bool WantsCloseUp() const { return bCloseUp; }

	UFUNCTION(BlueprintPure, Category="App")
	bool WantsFreeLook() const { return bFreeLook; }

	/** Look speed multiplier while the app has Free Look (e.g. slower when the camera zooms) */
	virtual float GetLookScale() const { return 1.0f; }

	/** Shows / hides the app on the home screen */
	UFUNCTION(BlueprintCallable, Category="App")
	void SetAppVisible(bool bNewVisible);

	UFUNCTION(BlueprintPure, Category="App")
	UHorrorPhoneComponent* GetPhoneComponent() const;

	/** The phone actor in the hand (its light, battery, screen widget) */
	UFUNCTION(BlueprintPure, Category="App")
	AHorrorPhone* GetPhone() const;

	/** The app was opened from the home screen */
	UFUNCTION(BlueprintNativeEvent, Category="App")
	void OnOpened();

	/** The app was closed (Back, or the phone was put away) */
	UFUNCTION(BlueprintNativeEvent, Category="App")
	void OnClosed();

	/** Arrows / wheel while open. Direction: X = right (+1) / left (-1), Y = up (+1) / down (-1). True = used */
	UFUNCTION(BlueprintNativeEvent, Category="App")
	bool HandleNavigate(FIntPoint Direction);

	/** LMB / E while open. True = used */
	UFUNCTION(BlueprintNativeEvent, Category="App")
	bool HandleSelect();

	/** RMB / Esc while open. False = close the app (back to the home screen) */
	UFUNCTION(BlueprintNativeEvent, Category="App")
	bool HandleBack();

	/** Number on the app's icon (e.g. unread messages). 0 = no badge. The home screen reads it on "Badges Changed" */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="App")
	int32 GetBadgeCount() const;

	virtual int32 GetBadgeCount_Implementation() const { return 0; }
	virtual void OnOpened_Implementation() {}
	virtual void OnClosed_Implementation() {}
	virtual bool HandleNavigate_Implementation(FIntPoint Direction) { return false; }
	virtual bool HandleSelect_Implementation() { return false; }
	virtual bool HandleBack_Implementation() { return false; }
};

/**
 *  Flashlight app: Select switches the phone's LED on / off (the battery drains while it is on).
 *  Leaving the phone with TAB while the light is on holds the phone as a flashlight (Torch mode).
 */
UCLASS(meta = (DisplayName = "Phone App: Flashlight"))
class HORRORTEMPLATE_API UHorrorPhoneApp_Flashlight : public UHorrorPhoneApp
{
	GENERATED_BODY()

protected:

	/** Opening the app already switches the light on (one click from the home screen) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="App")
	bool bToggleOnOpen = false;

public:

	UHorrorPhoneApp_Flashlight();

	virtual void OnOpened_Implementation() override;
	virtual bool HandleSelect_Implementation() override;
};
