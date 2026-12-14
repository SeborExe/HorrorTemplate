// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "HorrorPhotoTargetComponent.generated.h"

class UPrimitiveComponent;

/** A photo target owner's primitive lighting before it was stripped (not reflected) */
struct FHorrorSavedPrimitiveLighting
{
	TWeakObjectPtr<UPrimitiveComponent> Primitive;
	bool bAffectIndirect = true;
	bool bCastShadow = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FHorrorPhotographedSignature);

/** Who sees the actor that owns a photo target */
UENUM(BlueprintType)
enum class EHorrorPhotoVisibility : uint8
{
	/** A normal object: seen with the eyes, through the camera and on photos */
	Always,
	/** Only through the phone camera (the viewfinder) and on photos, never with the eyes */
	ThroughCamera,
	/** Only on the photos: invisible with the eyes and in the viewfinder */
	OnlyOnPhoto
};

/**
 *  Something worth a photo (place it on the spot that must be in the shot, e.g. the footprints or the figure's chest).
 *  A photo with this point inside the frame (minus Frame Margin), within Max Distance and not blocked (Visibility
 *  trace, the owner itself doesn't block) "captures" it: Photo Tag goes into the photo's Subjects, Story Tags To Grant
 *  are granted, the quest event Event.Phone.PhotoTaken is reported with Photo Tag as context, On Photographed fires.
 *  Visibility hides the whole owner actor from the player's own view (ThroughCamera / OnlyOnPhoto: give its meshes no
 *  collision, the hiding is only visual).
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorPhotoTargetComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	UHorrorPhotoTargetComponent();

	/** What it is on a photo, e.g. Photo.Footprints (context of Event.Phone.PhotoTaken) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target")
	FGameplayTag PhotoTag;

	/** Story flags granted by a photo of it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target")
	FGameplayTagContainer StoryTagsToGrant;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target")
	EHorrorPhotoVisibility Visibility = EHorrorPhotoVisibility::Always;

	/** Farther than this it doesn't count (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target", meta = (ClampMin = 50, Units = "cm"))
	float MaxDistance = 1500.0f;

	/** Part of the frame's half size kept free at the edges (0.1 = the point must be in the inner 90 %) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target", meta = (ClampMin = 0, ClampMax = 0.9))
	float FrameMargin = 0.1f;

	/** A wall between the camera and the point spoils the photo */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target")
	bool bRequireLineOfSight = true;

	/** Off = it no longer counts (e.g. after its story moment) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo Target")
	bool bTargetEnabled = true;

	/** ThroughCamera / OnlyOnPhoto: the owner's meshes don't light the room through Lumen (emissive) and cast no
	 *  shadows, so the hidden thing doesn't give itself away. Restored when Visibility goes back to Always */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Photo Target")
	bool bStripHiddenLighting = true;

	/** A photo captured it */
	UPROPERTY(BlueprintAssignable, Category = "Photo Target")
	FHorrorPhotographedSignature OnPhotographed;

	/** Changes who sees the owner (e.g. a figure that turns visible after its photo) */
	UFUNCTION(BlueprintCallable, Category = "Photo Target")
	void SetPhotoVisibility(EHorrorPhotoVisibility NewVisibility);

	/** Called by the phone camera for a captured target: tags, quest event, On Photographed */
	void NotifyPhotographed();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** Strips or restores the owner's lighting influence (bStripHiddenLighting) */
	void UpdateOwnerLighting();

	/** What the owner's primitives had before stripping (empty = nothing stripped) */
	TArray<FHorrorSavedPrimitiveLighting> SavedLighting;
};
