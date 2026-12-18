// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Components/SlateWrapperTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HorrorUIFade.generated.h"

class UUserWidget;
class UWidget;

/**
 *  One child widget a user widget fades by itself when its Blueprint shows / hides it
 *  (UHorrorHUDWidget Faded Widgets, the phone screen's Faded Widgets)
 */
USTRUCT(BlueprintType)
struct HORRORTEMPLATE_API FHorrorFadedWidget
{
	GENERATED_BODY()

	/** Name of the child in the widget's hierarchy (e.g. SubtitlePanel). A missing name is skipped */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade")
	FName WidgetName;

	/** Seconds to fade in when it is shown. Below 0 = Project Settings -> Horror Template -> UI Fades -> Show Time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade", meta = (Units = "s"))
	float ShowTime = -1.0f;

	/** Seconds to fade out when it is hidden. Below 0 = Project Settings -> Horror Template -> UI Fades -> Hide Time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fade", meta = (Units = "s"))
	float HideTime = -1.0f;

	FHorrorFadedWidget() = default;
	FHorrorFadedWidget(FName InWidgetName, float InShowTime = -1.0f, float InHideTime = -1.0f)
		: WidgetName(InWidgetName), ShowTime(InShowTime), HideTime(InHideTime)
	{
	}
};

namespace HorrorUIFade
{
	/** Visible, HitTestInvisible or SelfHitTestInvisible: drawn on screen */
	HORRORTEMPLATE_API bool IsShown(ESlateVisibility Visibility);

	/** Project Settings -> Horror Template -> UI Fades -> Enable UI Fades */
	HORRORTEMPLATE_API bool AreEnabled();
}

/**
 *  Fades widgets' Render Opacity over time (smooth step). Plain C++, owned by a widget as a member.
 *  Runs on the core ticker with real time, so it works while the game is paused and ignores time dilation.
 *  A fade can end in a visibility (e.g. Collapsed after fading out) and / or a callback.
 */
class HORRORTEMPLATE_API FHorrorUIFader
{
public:

	FHorrorUIFader() = default;
	~FHorrorUIFader();

	FHorrorUIFader(const FHorrorUIFader&) = delete;
	FHorrorUIFader& operator=(const FHorrorUIFader&) = delete;

	/**
	 *  Fades Widget from its current opacity to TargetOpacity in Duration seconds (0 = at once), replacing a fade
	 *  already running on it. FinalVisibility is applied at the end when set; OnFinished runs at the end (not when
	 *  the fade is replaced, cancelled or stopped)
	 */
	void FadeTo(UWidget* Widget, float TargetOpacity, float Duration, TOptional<ESlateVisibility> FinalVisibility = TOptional<ESlateVisibility>(), TFunction<void()> OnFinished = TFunction<void()>());

	/** True while a fade runs on Widget. OutTargetOpacity / OutFinalVisibility tell where it goes */
	bool IsFading(const UWidget* Widget, float* OutTargetOpacity = nullptr, TOptional<ESlateVisibility>* OutFinalVisibility = nullptr) const;

	/** True while Widget fades towards 0 opacity and ends in a hidden visibility */
	bool IsFadingOut(const UWidget* Widget) const;

	/** Stops the fade on Widget where it is (no end visibility, no callback) */
	void Cancel(const UWidget* Widget);

	/** Changes where a running fade on Widget ends (no-op without a fade) */
	void SetFinalVisibility(const UWidget* Widget, ESlateVisibility FinalVisibility);

	/** Stops every fade. bApplyEnd: jump to the end opacity and visibility (no callbacks) */
	void StopAll(bool bApplyEnd);

	bool IsIdle() const { return Fades.IsEmpty(); }

private:

	struct FFade
	{
		TWeakObjectPtr<UWidget> Widget;
		float From = 1.0f;
		float To = 1.0f;
		float Duration = 0.0f;
		float Elapsed = 0.0f;
		TOptional<ESlateVisibility> FinalVisibility;
		TFunction<void()> OnFinished;
	};

	TArray<FFade> Fades;
	FTSTicker::FDelegateHandle TickHandle;

	int32 FindFade(const UWidget* Widget) const;
	void EnsureTicking();
	bool Tick(float DeltaTime);
};

/**
 *  Fades named children of a user widget when they are shown or hidden by anything (Blueprint graphs included):
 *   - Shown (Collapsed / Hidden -> drawn): opacity from 0 (or where a fade-out left it) up to its designer opacity.
 *   - Hidden: the old visibility is put back but without hit testing, it fades to 0, then the hidden visibility
 *     the Blueprint asked for is applied.
 *  Call Refresh from the owner's NativeTick (before the children paint) and wrap C++ -> Blueprint calls in a
 *  FHorrorUIFadeWatch::FScope, so changes made in those calls are caught at once.
 */
class HORRORTEMPLATE_API FHorrorUIFadeWatch
{
public:

	/** Finds the children by name. Call from NativeConstruct; again to rebuild */
	void Init(UUserWidget* Owner, const TArray<FHorrorFadedWidget>& Entries);

	/** Stops all fades (their end visibility applied) and forgets the children. Call from NativeDestruct */
	void Reset();

	/** Compares every watched child with its last state and starts fades */
	void Refresh();

	/** Number of watched children found */
	int32 Num() const { return Watched.Num(); }

	/**
	 *  Wrap a call that may show / hide watched children: while it runs, children fading out report their real
	 *  (hidden) visibility, so a Blueprint that checks or re-shows them sees the truth. Nesting is fine
	 */
	struct FScope
	{
		explicit FScope(FHorrorUIFadeWatch& InWatch) : Watch(InWatch) { Watch.BeginScope(); }
		~FScope() { Watch.EndScope(); }

		FScope(const FScope&) = delete;
		FScope& operator=(const FScope&) = delete;

	private:
		FHorrorUIFadeWatch& Watch;
	};

private:

	struct FWatched
	{
		TWeakObjectPtr<UWidget> Widget;
		float RestOpacity = 1.0f;
		float ShowTime = 0.15f;
		float HideTime = 0.25f;

		/** What the Blueprint wants: shown or not */
		bool bShown = false;

		/** Its visibility while shown, and the visibility held while it fades out */
		ESlateVisibility ShownVisibility = ESlateVisibility::Visible;
		ESlateVisibility HoldVisibility = ESlateVisibility::HitTestInvisible;

		/** Fading out, and inside a scope its real hidden visibility was applied */
		bool bSnapped = false;
		ESlateVisibility SnappedVisibility = ESlateVisibility::Collapsed;
	};

	TArray<FWatched> Watched;
	FHorrorUIFader Fader;
	int32 ScopeDepth = 0;

	void BeginScope();
	void EndScope();
	void RefreshOne(FWatched& Entry);
};

/** Blueprint helpers: fade any widget by hand (e.g. a panel the automatic fades don't know) */
UCLASS()
class HORRORTEMPLATE_API UHorrorUIFadeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  Shows Widget (Visibility, e.g. Self Hit Test Invisible) and fades its opacity from 0 to 1.
	 *  Duration below 0 = Project Settings -> Horror Template -> UI Fades -> Show Time. Works while paused
	 */
	UFUNCTION(BlueprintCallable, Category = "UI|Fade", meta = (DefaultToSelf = "Widget", AdvancedDisplay = "Visibility"))
	static void FadeInWidget(UWidget* Widget, float Duration = -1.0f, ESlateVisibility Visibility = ESlateVisibility::SelfHitTestInvisible);

	/**
	 *  Fades Widget's opacity to 0, then sets FinalVisibility (Collapsed by default) and puts the opacity back to 1.
	 *  Duration below 0 = Project Settings -> Horror Template -> UI Fades -> Hide Time. Works while paused
	 */
	UFUNCTION(BlueprintCallable, Category = "UI|Fade", meta = (DefaultToSelf = "Widget", AdvancedDisplay = "FinalVisibility"))
	static void FadeOutWidget(UWidget* Widget, float Duration = -1.0f, ESlateVisibility FinalVisibility = ESlateVisibility::Collapsed);

private:

	/** The fades of these helpers (one shared fader) */
	static FHorrorUIFader& GetSharedFader();
};
