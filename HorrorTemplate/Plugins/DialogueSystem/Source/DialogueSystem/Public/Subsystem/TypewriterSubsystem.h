// Dialogue System plugin (wydzielony z projektu Lombard)

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TypewriterSubsystem.generated.h"

class UTextBlock;
 
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTypewriterFinished, UTextBlock*, TextBlock);

struct FTypewriterEntry
{
	TWeakObjectPtr<UTextBlock> TextBlock;
	FString FullText;
	float CharsPerSecond = 30.f;
	float Elapsed = 0.f;
	int32 VisibleChars = 0;
};

UCLASS()
class DIALOGUESYSTEM_API UTypewriterSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
	
public:

	UFUNCTION(BlueprintCallable, Category = "Typewriter")
	void StartTypewriter(UTextBlock* TextBlock, const FText& Text, float CharsPerSecond = 30.f);
 
	// Natychmiast pokazuje cały tekst
	UFUNCTION(BlueprintCallable, Category = "Typewriter")
	void FinishTypewriter(UTextBlock* TextBlock);
 
	// Przerywa pisanie i zostawia tekst w obecnym stanie
	UFUNCTION(BlueprintCallable, Category = "Typewriter")
	void StopTypewriter(UTextBlock* TextBlock);
 
	UFUNCTION(BlueprintPure, Category = "Typewriter")
	bool IsTyping(const UTextBlock* TextBlock) const;
	
	UPROPERTY(BlueprintAssignable, Category = "Typewriter")
	FOnTypewriterFinished OnTypewriterFinished;
 

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTypewriterSubsystem, STATGROUP_Tickables); }
	virtual bool IsTickableWhenPaused() const override { return false; }
 
private:
	int32 FindEntryIndex(const UTextBlock* TextBlock) const;
 
	TArray<FTypewriterEntry> Entries;
};
