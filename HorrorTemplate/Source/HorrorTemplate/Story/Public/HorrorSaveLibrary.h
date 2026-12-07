// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HorrorSaveLibrary.generated.h"

/**
 *  Shortcuts over USaveKitSubsystem for the game's own save flow. Everything else
 *  (slots, autosave, thumbnails, events) is on the SaveKit subsystem itself.
 *
 *  Console (not in Shipping): Horror.Save [Slot], Horror.Load [Slot].
 */
UCLASS()
class HORRORTEMPLATE_API UHorrorSaveLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** Saves to the session's slot (asynchronous). Returns false if the save didn't start, e.g. no session or a restore in progress */
	UFUNCTION(BlueprintCallable, Category="Save", meta = (WorldContext = "WorldContextObject"))
	static bool QuickSave(const UObject* WorldContextObject);

	/** Loads the session's slot, or the newest save when that slot doesn't exist yet, and reopens the saved map */
	UFUNCTION(BlueprintCallable, Category="Save", meta = (WorldContext = "WorldContextObject"))
	static bool QuickLoad(const UObject* WorldContextObject);
};
