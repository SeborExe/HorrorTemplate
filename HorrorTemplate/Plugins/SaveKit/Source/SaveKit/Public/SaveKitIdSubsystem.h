// MK Studios. 2026. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SaveKitIdSubsystem.generated.h"

USTRUCT(BlueprintType)
struct SAVEKIT_API FSaveKitActorRef
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, VisibleAnywhere, BlueprintReadOnly, Category = "SaveKit")
	FGuid Id;
	
	void Set(AActor* Actor);
	void Reset();
	bool IsSet() const { return Id.IsValid(); }
	
	AActor* Get(const UObject* WorldContext) const;

	template <typename T>
	T* Get(const UObject* WorldContext) const { return Cast<T>(Get(WorldContext)); }

private:
	mutable TWeakObjectPtr<AActor> Cached;
};

UCLASS()
class SAVEKIT_API USaveKitIdSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
	
public:
	static USaveKitIdSubsystem* Get(const UObject* WorldContext);

	void Register(const FGuid& Id, AActor* Actor);
	void Unregister(const FGuid& Id, const AActor* Actor);

	UFUNCTION(BlueprintPure, Category = "SaveKit|References")
	AActor* FindActorById(FGuid Id) const;
	
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TMap<FGuid, TWeakObjectPtr<AActor>> Actors;
};

UCLASS()
class SAVEKIT_API USaveKitRefLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "SaveKit|References", meta = (DisplayName = "Make SaveKit Actor Ref"))
	static FSaveKitActorRef MakeActorRef(AActor* Actor);
	
	UFUNCTION(BlueprintPure, Category = "SaveKit|References", meta = (WorldContext = "WorldContextObject", DisplayName = "Resolve SaveKit Actor Ref"))
	static AActor* ResolveActorRef(const UObject* WorldContextObject, const FSaveKitActorRef& Ref);

	UFUNCTION(BlueprintPure, Category = "SaveKit|References", meta = (DisplayName = "Is Set (SaveKit Actor Ref)"))
	static bool IsActorRefSet(const FSaveKitActorRef& Ref) { return Ref.IsSet(); }
	
	UFUNCTION(BlueprintPure, Category = "SaveKit|References")
	static FGuid GetActorSaveId(AActor* Actor);
};