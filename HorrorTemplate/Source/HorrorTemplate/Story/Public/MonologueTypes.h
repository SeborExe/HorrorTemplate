// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MonologueTypes.generated.h"

class USoundBase;

/** What happens when a monologue is started while the player character is already talking */
UENUM(BlueprintType)
enum class EMonologuePlayMode : uint8
{
	/** Waits until the current lines (and anything queued before) are finished */
	Queue,
	/** Cuts the current line off and speaks now (the queue stays) */
	Interrupt,
	/** Only if nothing is being said; otherwise skipped (and not counted as said) */
	IfSilent
};

/** One subtitle line, optionally voiced */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FMonologueLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (MultiLine = true))
	FText Text;

	/** Recorded line (2D). Optional */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue")
	TObjectPtr<USoundBase> Voice;

	/** Who speaks. Empty = the player character (the HUD shows no name) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue")
	FText Speaker;

	/** Seconds on screen. 0 = automatic: the voice's length, or the reading time of the text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 0, Units = "s"))
	float Duration = 0.0f;

	/** Silence after the line before the next one */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue", meta = (ClampMin = 0, Units = "s"))
	float PauseAfter = 0.35f;

	bool IsEmpty() const { return Text.IsEmpty() && !Voice; }
};

/**
 *  A monologue: lines the player character says (or thinks) one after another, shown as subtitles while
 *  the game goes on. Create as a Data Asset (DA_Monologue_*), play with Play Monologue / a trigger /
 *  an item comment / a quest step / a dialogue action.
 */
UCLASS(BlueprintType)
class HORRORTEMPLATE_API UMonologueData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
	TArray<FMonologueLine> Lines;

	/** Said only once per playthrough (saved); later requests are ignored */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
	bool bOnlyOnce = false;
};

/**
 *  A monologue slot on items, objects, triggers and quest steps: a Monologue asset, or a single line typed
 *  right here (used when no asset is set). Empty = nothing is said
 */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FMonologueComment
{
	GENERATED_BODY()

	/** A whole monologue. Wins over Line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue")
	TObjectPtr<UMonologueData> Monologue;

	/** A quick single line, used when Monologue is empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue")
	FMonologueLine Line;

	/** Said once per playthrough (saved). The asset's own bOnlyOnce also counts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Monologue")
	bool bOnlyOnce = true;

	bool IsSet() const { return Monologue != nullptr || !Line.IsEmpty(); }
};
