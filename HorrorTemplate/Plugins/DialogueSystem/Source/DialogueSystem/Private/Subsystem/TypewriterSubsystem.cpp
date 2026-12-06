// Dialogue System plugin (wydzielony z projektu Lombard)

#include "Subsystem/TypewriterSubsystem.h"

#include "Components/TextBlock.h"

void UTypewriterSubsystem::StartTypewriter(UTextBlock* TextBlock, const FText& Text, float CharsPerSecond)
{
	if (!TextBlock) return;
	
	const int32 Existing = FindEntryIndex(TextBlock);
	if (Existing != INDEX_NONE)
	{
		Entries.RemoveAtSwap(Existing);
	}
 
	FTypewriterEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.TextBlock = TextBlock;
	Entry.FullText = Text.ToString();
	Entry.CharsPerSecond = FMath::Max(CharsPerSecond, 1.f);
 
	TextBlock->SetText(FText::GetEmpty());
}

void UTypewriterSubsystem::FinishTypewriter(UTextBlock* TextBlock)
{
	const int32 Index = FindEntryIndex(TextBlock);
	if (Index == INDEX_NONE)
	{
		return;
	}
 
	const FString Full = Entries[Index].FullText;
	Entries.RemoveAtSwap(Index);
 
	TextBlock->SetText(FText::FromString(Full));
	OnTypewriterFinished.Broadcast(TextBlock);
}

void UTypewriterSubsystem::StopTypewriter(UTextBlock* TextBlock)
{
	const int32 Index = FindEntryIndex(TextBlock);
	if (Index != INDEX_NONE)
	{
		Entries.RemoveAtSwap(Index);
	}
}

bool UTypewriterSubsystem::IsTyping(const UTextBlock* TextBlock) const
{
	return FindEntryIndex(TextBlock) != INDEX_NONE;
}

void UTypewriterSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
 
	if (Entries.Num() == 0)
	{
		return;
	}
 
	// Czas rzeczywisty – niezależny od slow-mo (time dilation) i pauzy.
	//const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
 
	TArray<UTextBlock*, TInlineAllocator<4>> Finished;
 
	for (int32 i = Entries.Num() - 1; i >= 0; --i)
	{
		FTypewriterEntry& Entry = Entries[i];
		UTextBlock* TextBlock = Entry.TextBlock.Get();
		
		if (!TextBlock)
		{
			Entries.RemoveAtSwap(i);
			continue;
		}
 
		Entry.Elapsed += DeltaTime;
 
		const int32 Total = Entry.FullText.Len();
		const int32 NewCount = FMath::Min(FMath::FloorToInt(Entry.Elapsed * Entry.CharsPerSecond), Total);
 
		if (NewCount != Entry.VisibleChars)
		{
			Entry.VisibleChars = NewCount;
			TextBlock->SetText(FText::FromString(Entry.FullText.Left(NewCount)));
		}
 
		if (NewCount >= Total)
		{
			Entries.RemoveAtSwap(i);
			Finished.Add(TextBlock);
		}
	}
	
	for (UTextBlock* TextBlock : Finished)
	{
		OnTypewriterFinished.Broadcast(TextBlock);
	}
}

int32 UTypewriterSubsystem::FindEntryIndex(const UTextBlock* TextBlock) const
{
	return Entries.IndexOfByPredicate([TextBlock](const FTypewriterEntry& E)
	{
		return E.TextBlock.Get() == TextBlock;
	});
}
