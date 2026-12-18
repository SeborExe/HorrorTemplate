// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorUIFade.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "HorrorSettings.h"
#include "HorrorTemplate.h"

// ---------------------------------------------------------------- helpers

bool HorrorUIFade::IsShown(ESlateVisibility Visibility)
{
	return Visibility == ESlateVisibility::Visible
		|| Visibility == ESlateVisibility::HitTestInvisible
		|| Visibility == ESlateVisibility::SelfHitTestInvisible;
}

bool HorrorUIFade::AreEnabled()
{
	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	return !ProjectSettings || ProjectSettings->bUIFades;
}

// ---------------------------------------------------------------- fader

FHorrorUIFader::~FHorrorUIFader()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
}

int32 FHorrorUIFader::FindFade(const UWidget* Widget) const
{
	return Fades.IndexOfByPredicate([Widget](const FFade& Fade) { return Fade.Widget.Get() == Widget; });
}

void FHorrorUIFader::FadeTo(UWidget* Widget, float TargetOpacity, float Duration, TOptional<ESlateVisibility> FinalVisibility, TFunction<void()> OnFinished)
{
	if (!IsValid(Widget))
	{
		return;
	}

	const int32 Existing = FindFade(Widget);
	if (Existing != INDEX_NONE)
	{
		Fades.RemoveAt(Existing);
	}

	// at once: no ticking
	if (Duration <= KINDA_SMALL_NUMBER)
	{
		Widget->SetRenderOpacity(TargetOpacity);
		if (FinalVisibility.IsSet())
		{
			Widget->SetVisibility(FinalVisibility.GetValue());
		}
		if (OnFinished)
		{
			OnFinished();
		}
		return;
	}

	FFade& Fade = Fades.AddDefaulted_GetRef();
	Fade.Widget = Widget;
	Fade.From = Widget->GetRenderOpacity();
	Fade.To = TargetOpacity;
	Fade.Duration = Duration;
	Fade.FinalVisibility = FinalVisibility;
	Fade.OnFinished = MoveTemp(OnFinished);

	EnsureTicking();
}

bool FHorrorUIFader::IsFading(const UWidget* Widget, float* OutTargetOpacity, TOptional<ESlateVisibility>* OutFinalVisibility) const
{
	const int32 Index = FindFade(Widget);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	if (OutTargetOpacity)
	{
		*OutTargetOpacity = Fades[Index].To;
	}
	if (OutFinalVisibility)
	{
		*OutFinalVisibility = Fades[Index].FinalVisibility;
	}
	return true;
}

bool FHorrorUIFader::IsFadingOut(const UWidget* Widget) const
{
	float TargetOpacity = 1.0f;
	TOptional<ESlateVisibility> FinalVisibility;
	return IsFading(Widget, &TargetOpacity, &FinalVisibility)
		&& TargetOpacity <= KINDA_SMALL_NUMBER
		&& FinalVisibility.IsSet() && !HorrorUIFade::IsShown(FinalVisibility.GetValue());
}

void FHorrorUIFader::Cancel(const UWidget* Widget)
{
	const int32 Index = FindFade(Widget);
	if (Index != INDEX_NONE)
	{
		Fades.RemoveAt(Index);
	}
}

void FHorrorUIFader::SetFinalVisibility(const UWidget* Widget, ESlateVisibility FinalVisibility)
{
	const int32 Index = FindFade(Widget);
	if (Index != INDEX_NONE)
	{
		Fades[Index].FinalVisibility = FinalVisibility;
	}
}

void FHorrorUIFader::StopAll(bool bApplyEnd)
{
	TArray<FFade> Stopped = MoveTemp(Fades);
	Fades.Reset();

	if (!bApplyEnd)
	{
		return;
	}

	for (const FFade& Fade : Stopped)
	{
		if (UWidget* Widget = Fade.Widget.Get())
		{
			Widget->SetRenderOpacity(Fade.To);
			if (Fade.FinalVisibility.IsSet())
			{
				Widget->SetVisibility(Fade.FinalVisibility.GetValue());
			}
		}
	}
}

void FHorrorUIFader::EnsureTicking()
{
	if (!TickHandle.IsValid())
	{
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FHorrorUIFader::Tick), 0.0f);
	}
}

bool FHorrorUIFader::Tick(float DeltaTime)
{
	// a hitch (level load) shouldn't skip a fade
	const float Step = FMath::Clamp(DeltaTime, 0.0f, 1.0f / 15.0f);

	TArray<FFade> Finished;
	for (int32 Index = Fades.Num() - 1; Index >= 0; --Index)
	{
		FFade& Fade = Fades[Index];
		UWidget* Widget = Fade.Widget.Get();
		if (!Widget)
		{
			Fades.RemoveAt(Index);
			continue;
		}

		Fade.Elapsed += Step;
		const float Alpha = FMath::Clamp(Fade.Elapsed / FMath::Max(Fade.Duration, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		Widget->SetRenderOpacity(FMath::Lerp(Fade.From, Fade.To, FMath::SmoothStep(0.0f, 1.0f, Alpha)));

		if (Alpha >= 1.0f)
		{
			Finished.Add(MoveTemp(Fade));
			Fades.RemoveAt(Index);
		}
	}

	// after the loop: an end callback may start or stop fades (or remove the widget)
	for (FFade& Fade : Finished)
	{
		if (UWidget* Widget = Fade.Widget.Get())
		{
			if (Fade.FinalVisibility.IsSet())
			{
				Widget->SetVisibility(Fade.FinalVisibility.GetValue());
			}
		}
		if (Fade.OnFinished)
		{
			Fade.OnFinished();
		}
	}

	if (Fades.IsEmpty())
	{
		// returning false removes this ticker
		TickHandle.Reset();
		return false;
	}
	return true;
}

// ---------------------------------------------------------------- watch

void FHorrorUIFadeWatch::Init(UUserWidget* Owner, const TArray<FHorrorFadedWidget>& Entries)
{
	Reset();

	if (!Owner || !Owner->WidgetTree)
	{
		return;
	}

	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	const float DefaultShowTime = ProjectSettings ? ProjectSettings->UIShowTime : 0.15f;
	const float DefaultHideTime = ProjectSettings ? ProjectSettings->UIHideTime : 0.25f;

	TArray<FString> Missing;
	for (const FHorrorFadedWidget& Entry : Entries)
	{
		if (Entry.WidgetName.IsNone())
		{
			continue;
		}

		UWidget* Child = Owner->WidgetTree->FindWidget(Entry.WidgetName);
		if (!Child)
		{
			Missing.Add(Entry.WidgetName.ToString());
			continue;
		}

		if (Watched.ContainsByPredicate([Child](const FWatched& Existing) { return Existing.Widget.Get() == Child; }))
		{
			continue;
		}

		FWatched& NewEntry = Watched.AddDefaulted_GetRef();
		NewEntry.Widget = Child;
		NewEntry.RestOpacity = FMath::Clamp(Child->GetRenderOpacity(), 0.0f, 1.0f);
		NewEntry.ShowTime = Entry.ShowTime >= 0.0f ? Entry.ShowTime : DefaultShowTime;
		NewEntry.HideTime = Entry.HideTime >= 0.0f ? Entry.HideTime : DefaultHideTime;
		NewEntry.bShown = HorrorUIFade::IsShown(Child->GetVisibility());
		NewEntry.ShownVisibility = NewEntry.bShown ? Child->GetVisibility() : ESlateVisibility::SelfHitTestInvisible;

		// a designer opacity of 0 would never show
		if (NewEntry.RestOpacity <= KINDA_SMALL_NUMBER)
		{
			NewEntry.RestOpacity = 1.0f;
		}
	}

	if (!Missing.IsEmpty())
	{
		UE_LOG(LogHorrorTemplate, Log, TEXT("UI fades: '%s' has no child named %s (skipped)."), *GetNameSafe(Owner), *FString::Join(Missing, TEXT(", ")));
	}
}

void FHorrorUIFadeWatch::Reset()
{
	// the end state the Blueprint asked for, and full opacity for the next show
	Fader.StopAll(true);
	for (const FWatched& Entry : Watched)
	{
		if (UWidget* Widget = Entry.Widget.Get())
		{
			Widget->SetRenderOpacity(Entry.RestOpacity);
		}
	}

	Watched.Reset();
	ScopeDepth = 0;
}

void FHorrorUIFadeWatch::Refresh()
{
	if (ScopeDepth > 0)
	{
		return;
	}

	for (FWatched& Entry : Watched)
	{
		RefreshOne(Entry);
	}
}

void FHorrorUIFadeWatch::RefreshOne(FWatched& Entry)
{
	UWidget* Widget = Entry.Widget.Get();
	if (!Widget)
	{
		return;
	}

	const ESlateVisibility Current = Widget->GetVisibility();
	const bool bEnabled = HorrorUIFade::AreEnabled();

	if (!Entry.bShown)
	{
		const bool bFadingOut = Fader.IsFadingOut(Widget);

		if (bFadingOut && Current == Entry.HoldVisibility)
		{
			// untouched: keep fading out
			return;
		}

		if (!HorrorUIFade::IsShown(Current))
		{
			// hidden in another way while fading out: end in that one
			if (bFadingOut)
			{
				Fader.SetFinalVisibility(Widget, Current);
				Widget->SetVisibility(Entry.HoldVisibility);
			}
			return;
		}

		// shown: fade in (from where a fade-out left it)
		Entry.bShown = true;
		Entry.ShownVisibility = Current;
		if (!bEnabled)
		{
			Fader.Cancel(Widget);
			Widget->SetRenderOpacity(Entry.RestOpacity);
			return;
		}

		if (!bFadingOut)
		{
			Widget->SetRenderOpacity(0.0f);
		}
		Fader.FadeTo(Widget, Entry.RestOpacity, Entry.ShowTime);
		return;
	}

	if (HorrorUIFade::IsShown(Current))
	{
		Entry.ShownVisibility = Current;
		return;
	}

	// hidden: hold it on screen without hit testing and fade out, then the hidden visibility it was given
	Entry.bShown = false;
	if (!bEnabled || Entry.HideTime <= KINDA_SMALL_NUMBER)
	{
		Fader.Cancel(Widget);
		Widget->SetRenderOpacity(Entry.RestOpacity);
		return;
	}

	// differs from what the Blueprint sets to show it again, so a re-show is seen
	Entry.HoldVisibility = Entry.ShownVisibility == ESlateVisibility::HitTestInvisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible;
	Widget->SetVisibility(Entry.HoldVisibility);

	TWeakObjectPtr<UWidget> WeakWidget = Widget;
	const float RestOpacity = Entry.RestOpacity;
	Fader.FadeTo(Widget, 0.0f, Entry.HideTime, Current, [WeakWidget, RestOpacity]()
	{
		// hidden now: full opacity again for the next show (that fades in from 0 anyway)
		if (UWidget* FadedWidget = WeakWidget.Get())
		{
			if (!HorrorUIFade::IsShown(FadedWidget->GetVisibility()))
			{
				FadedWidget->SetRenderOpacity(RestOpacity);
			}
		}
	});
}

void FHorrorUIFadeWatch::BeginScope()
{
	if (ScopeDepth++ > 0)
	{
		return;
	}

	// children fading out show their real (hidden) visibility to the Blueprint
	for (FWatched& Entry : Watched)
	{
		Entry.bSnapped = false;

		UWidget* Widget = Entry.Widget.Get();
		if (!Widget || Entry.bShown || !Fader.IsFadingOut(Widget))
		{
			continue;
		}

		TOptional<ESlateVisibility> FinalVisibility;
		Fader.IsFading(Widget, nullptr, &FinalVisibility);
		Entry.bSnapped = true;
		Entry.SnappedVisibility = FinalVisibility.IsSet() ? FinalVisibility.GetValue() : ESlateVisibility::Collapsed;
		Widget->SetVisibility(Entry.SnappedVisibility);
	}
}

void FHorrorUIFadeWatch::EndScope()
{
	if (--ScopeDepth > 0)
	{
		return;
	}
	ScopeDepth = 0;

	for (FWatched& Entry : Watched)
	{
		UWidget* Widget = Entry.Widget.Get();
		if (Entry.bSnapped && Widget && Widget->GetVisibility() == Entry.SnappedVisibility && Fader.IsFadingOut(Widget))
		{
			// the call didn't touch it: back on screen, the fade-out goes on
			Widget->SetVisibility(Entry.HoldVisibility);
		}
		Entry.bSnapped = false;

		RefreshOne(Entry);
	}
}

// ---------------------------------------------------------------- Blueprint library

FHorrorUIFader& UHorrorUIFadeLibrary::GetSharedFader()
{
	// never destroyed: its ticker must not outlive it at shutdown
	static FHorrorUIFader* SharedFader = new FHorrorUIFader();
	return *SharedFader;
}

void UHorrorUIFadeLibrary::FadeInWidget(UWidget* Widget, float Duration, ESlateVisibility Visibility)
{
	if (!IsValid(Widget))
	{
		return;
	}

	FHorrorUIFader& Fader = GetSharedFader();
	const bool bWasFading = Fader.IsFading(Widget);
	const bool bWasShown = HorrorUIFade::IsShown(Widget->GetVisibility());

	Widget->SetVisibility(HorrorUIFade::IsShown(Visibility) ? Visibility : ESlateVisibility::SelfHitTestInvisible);

	if (!HorrorUIFade::AreEnabled())
	{
		Fader.Cancel(Widget);
		Widget->SetRenderOpacity(1.0f);
		return;
	}

	// already on screen (and not fading out): nothing to fade
	if (!bWasFading && !bWasShown)
	{
		Widget->SetRenderOpacity(0.0f);
	}

	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	const float Time = Duration >= 0.0f ? Duration : (ProjectSettings ? ProjectSettings->UIShowTime : 0.15f);
	Fader.FadeTo(Widget, 1.0f, Time);
}

void UHorrorUIFadeLibrary::FadeOutWidget(UWidget* Widget, float Duration, ESlateVisibility FinalVisibility)
{
	if (!IsValid(Widget))
	{
		return;
	}

	FHorrorUIFader& Fader = GetSharedFader();
	const ESlateVisibility EndVisibility = HorrorUIFade::IsShown(FinalVisibility) ? ESlateVisibility::Collapsed : FinalVisibility;

	if (!HorrorUIFade::IsShown(Widget->GetVisibility()) || !HorrorUIFade::AreEnabled())
	{
		Fader.Cancel(Widget);
		Widget->SetVisibility(EndVisibility);
		Widget->SetRenderOpacity(1.0f);
		return;
	}

	// no clicks while it fades
	if (Widget->GetVisibility() == ESlateVisibility::Visible)
	{
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	const UHorrorProjectSettings* ProjectSettings = UHorrorProjectSettings::Get();
	const float Time = Duration >= 0.0f ? Duration : (ProjectSettings ? ProjectSettings->UIHideTime : 0.25f);

	TWeakObjectPtr<UWidget> WeakWidget = Widget;
	Fader.FadeTo(Widget, 0.0f, Time, EndVisibility, [WeakWidget]()
	{
		if (UWidget* FadedWidget = WeakWidget.Get())
		{
			FadedWidget->SetRenderOpacity(1.0f);
		}
	});
}
