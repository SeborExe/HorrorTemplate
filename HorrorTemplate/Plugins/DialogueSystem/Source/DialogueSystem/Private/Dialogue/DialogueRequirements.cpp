// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Dialogue/DialogueRequirements.h"

#include "Dialogue/DialogueStateProvider.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

#define LOCTEXT_NAMESPACE "DialogueRequirements"

namespace DialogueRequirementsPrivate
{
	UObject* FindProviderOn(AActor* Actor)
	{
		if (!Actor)
		{
			return nullptr;
		}
		if (Actor->Implements<UDialogueStateProvider>())
		{
			return Actor;
		}
		for (UActorComponent* Component : Actor->GetComponents())
		{
			if (Component && Component->Implements<UDialogueStateProvider>())
			{
				return Component;
			}
		}
		return nullptr;
	}
}

UObject* FDialogueSystemContext::FindStateProvider() const
{
	AController* Controller = PlayerController.Get();
	AActor* PlayerActor = Player.Get();
	if (!Controller && PlayerActor)
	{
		const APawn* Pawn = Cast<APawn>(PlayerActor);
		Controller = Pawn ? Pawn->GetController() : PlayerActor->GetInstigatorController();
	}

	APlayerState* PS = Controller ? Controller->GetPlayerState<APlayerState>() : nullptr;
	AActor* Pawn = PlayerActor ? PlayerActor : (Controller ? Controller->GetPawn() : nullptr);

	for (AActor* Candidate : { static_cast<AActor*>(PS), static_cast<AActor*>(Controller), Pawn })
	{
		if (UObject* Provider = DialogueRequirementsPrivate::FindProviderOn(Candidate))
		{
			return Provider;
		}
	}
	return nullptr;
}

void FDialogueSystemContext::GetPlayerTags(FGameplayTagContainer& OutTags) const
{
	OutTags.Reset();
	if (UObject* Provider = FindStateProvider())
	{
		IDialogueStateProvider::Execute_GetDialogueTags(Provider, OutTags);
	}
}

bool FDialogueRequirement_Tag::IsMet(const FDialogueSystemContext& Context) const
{
	if (!Tag.IsValid())
	{
		return true;
	}
 
	FGameplayTagContainer Tags;
	Context.GetPlayerTags(Tags);
	return bExactMatch ? Tags.HasTagExact(Tag) : Tags.HasTag(Tag);
}

bool FDialogueRequirement_TagWithValue::IsMet(const FDialogueSystemContext& Context) const
{
	if (!Tag.IsValid())
	{
		return true;
	}

	UObject* Provider = Context.FindStateProvider();
	return Provider && IDialogueStateProvider::Execute_HasDialogueTagValue(Provider, Tag, Value, bTotal);
}

FText FDialogueRequirement_TagWithValue::GetDescription() const
{
	if (!Tag.IsValid())
	{
		return LOCTEXT("TagValueNotSet", "Tag >= wartosc: (nie ustawiony)");
	}
	
	return FText::Format(LOCTEXT("TagValue", "Tag: {0} >= {1}{2}"),
		FText::FromName(Tag.GetTagName()),
		FText::AsNumber(Value),
		bTotal ? LOCTEXT("TagValueTotal", " (total)") : FText::GetEmpty());
}

bool FDialogueRequirement_TagQuery::IsMet(const FDialogueSystemContext& Context) const
{
	if (Query.IsEmpty())
	{
		return true;
	}
 
	FGameplayTagContainer Tags;
	Context.GetPlayerTags(Tags);
	return Query.Matches(Tags);
}

bool FDialogueRequirement_Custom::IsMet(const FDialogueSystemContext& Context) const
{
	return Condition ? Condition->IsMet(Context) : true;
}

bool DialogueRequirements::AllMet(const TArray<FInstancedStruct>& Requirements, const FDialogueSystemContext& Context)
{
	for (const FInstancedStruct& Entry : Requirements)
	{
		if (const FDialogueRequirement* Requirement = Entry.GetPtr<FDialogueRequirement>())
		{
			if (!Requirement->IsMet(Context))
			{
				return false;
			}
		}
	}
	
	return true;
}

bool DialogueRequirements::AnyMet(const TArray<FInstancedStruct>& Requirements, const FDialogueSystemContext& Context)
{
	for (const FInstancedStruct& Entry : Requirements)
	{
		if (const FDialogueRequirement* Requirement = Entry.GetPtr<FDialogueRequirement>())
		{
			if (Requirement->IsMet(Context))
			{
				return true;
			}
		}
	}
	
	return false;
}

// ---------------------------------------------------------------------------
// Opisy dla grafu

FText FDialogueRequirement::GetDescription() const
{
	return LOCTEXT("BaseRequirement", "Requirement");
}

FText FDialogueRequirement_Tag::GetDescription() const
{
	if (!Tag.IsValid())
	{
		return LOCTEXT("TagNotSet", "Tag: (nie ustawiony)");
	}
	return bExactMatch
		? FText::Format(LOCTEXT("TagExact", "Tag: {0} (exact)"), FText::FromName(Tag.GetTagName()))
		: FText::Format(LOCTEXT("Tag", "Tag: {0}"), FText::FromName(Tag.GetTagName()));
}

FText FDialogueRequirement_TagQuery::GetDescription() const
{
	if (Query.IsEmpty())
	{
		return LOCTEXT("QueryEmpty", "Tag Query: (pusty)");
	}
#if WITH_EDITOR
	return FText::Format(LOCTEXT("Query", "Tag Query: {0}"), FText::FromString(Query.GetDescription()));
#else
	return LOCTEXT("QueryRuntime", "Tag Query");
#endif
}

FText FDialogueRequirement_Custom::GetDescription() const
{
	return Condition ? Condition->GetDescription() : LOCTEXT("CustomEmpty", "Custom: (nie wybrano klasy)");
}

FText UDialogueCondition::GetDescription_Implementation() const
{
	return GetClass()->GetDisplayNameText();
}

FText DialogueRequirements::Describe(const FInstancedStruct& Requirement)
{
	if (const FDialogueRequirement* Ptr = Requirement.GetPtr<FDialogueRequirement>())
	{
		return Ptr->GetDescription();
	}
	return LOCTEXT("EmptyEntry", "(nie wybrano typu)");
}

#undef LOCTEXT_NAMESPACE
