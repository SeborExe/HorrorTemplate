// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SaveKitSaveable.h"
#include "HorrorPhoneCallTypes.h"
#include "HorrorPhoneCallComponent.generated.h"

class UDialogueAsset;
class UDialogueComponent;
class UHorrorPhoneContact;
class UHorrorPhoneComponent;
class UHorrorPhoneWidget;
class USoundBase;
struct FGameplayTag;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorPhoneCallStateSignature, EHorrorCallState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHorrorPhoneCallEndedSignature, UHorrorPhoneContact*, Contact, EHorrorCallResult, Result);

/**
 *  Incoming phone calls. Lives on the player controller ("Calls"); the call log is saved with it (SaveKit, "Player"
 *  record). Only one call at a time; a ringing / running call is not saved (a script can start it again).
 *
 *  Start Phone Call (Contact, Conversation, Ring Time, Can Decline): the phone rings every Ring Interval (Ring Sound,
 *  the HUD's "Phone Call" banner while the phone is away, the phone buzzes in the hand). Raising the phone (TAB) opens
 *  the Phone app on the incoming call screen: Select (LMB / E) answers, Back (RMB) declines when allowed. Not answered
 *  within Ring Time = a missed call.
 *  Answered: the phone goes to the ear (the phone component's Call mode), and after Answer Delay the Conversation (a
 *  spoken dialogue graph, DLG_Call_*) runs in the game's dialogue widget through the controller's Conversation component:
 *  subtitles, the player's answers, voiced lines or the contact's Call Babble, all 2D, the view stays where it is
 *  (bFaceSpeaker off). The node's Speaker Name, else the contact's Display Name, is the speaker. The call ends with its
 *  dialogue: the phone goes back to the pocket.
 *  Quest events (context = the contact's ContactTag): Event.Phone.CallAnswered / CallMissed / CallDeclined / CallFinished.
 *  Start: Start Phone Call (Blueprint), Start Phone Call For Player, the dialogue action "Start Phone Call", an
 *  AHorrorEventTrigger (Phone Call Contact + Phone Call Conversation).
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorPhoneCallComponent : public UActorComponent, public ISaveKitSaveable
{
	GENERATED_BODY()

public:

	UHorrorPhoneCallComponent();

	/** The first local player's Calls (on its controller), or null */
	static UHorrorPhoneCallComponent* Get(const UObject* WorldContextObject);

	/** Start Phone Call for the first local player */
	UFUNCTION(BlueprintCallable, Category = "Phone|Calls", meta = (WorldContext = "WorldContextObject", DisplayName = "Start Phone Call For Player"))
	static bool StartPhoneCallForPlayer(const UObject* WorldContextObject, UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, float RingTime = 20.0f, bool bCanDecline = true);

	/**
	 *  The contact calls: the phone starts ringing. RingTime: seconds until it counts as missed (0 = rings until answered).
	 *  bCanDecline: RMB on the incoming call screen declines it. False when a call already rings / runs, or the contact /
	 *  conversation is empty
	 */
	UFUNCTION(BlueprintCallable, Category = "Phone|Calls")
	bool StartPhoneCall(UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, float RingTime = 20.0f, bool bCanDecline = true);

	/** Picks up the ringing call (the Phone app does this on Select). False when nothing rings or it can't start now */
	UFUNCTION(BlueprintCallable, Category = "Phone|Calls")
	bool AnswerCall();

	/** Declines the ringing call (if it may be declined) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Calls")
	bool DeclineCall();

	/** Stops a ringing call as missed, or hangs up a running one (its dialogue ends). Nothing when idle */
	UFUNCTION(BlueprintCallable, Category = "Phone|Calls")
	void CancelCall();

	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	EHorrorCallState GetCallState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	bool IsRinging() const { return State == EHorrorCallState::Ringing; }

	/** Answered and not over yet (also while the phone goes to the ear) */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	bool IsInCall() const { return State == EHorrorCallState::Connecting || State == EHorrorCallState::InCall; }

	/** The ringing / running call may be declined */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	bool CanDeclineCall() const { return State == EHorrorCallState::Ringing && bCurrentCanDecline; }

	/** Who is calling now (null when idle) */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	UHorrorPhoneContact* GetCaller() const { return CurrentContact; }

	/** The caller as the Phone app shows it */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	FHorrorPhoneCallView GetCallerView() const;

	/** Seconds since the call was answered (for a timer on the in call screen) */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	float GetCallSeconds() const;

	/** The call log as the Phone app shows it, newest first */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	TArray<FHorrorPhoneCallView> GetRecentCalls() const;

	/** Missed calls not looked at yet (the Phone app's badge) */
	UFUNCTION(BlueprintPure, Category = "Phone|Calls")
	int32 GetNewMissedCount() const;

	/** The missed calls have been looked at (the Phone app's call log was on the screen) */
	UFUNCTION(BlueprintCallable, Category = "Phone|Calls")
	void MarkCallsSeen();

	/** Idle / Ringing / Connecting / InCall changed */
	UPROPERTY(BlueprintAssignable, Category = "Phone|Calls")
	FHorrorPhoneCallStateSignature OnCallStateChanged;

	/** A call is over: Answered (talked to the end), Missed or Declined */
	UPROPERTY(BlueprintAssignable, Category = "Phone|Calls")
	FHorrorPhoneCallEndedSignature OnCallEnded;

	// ISaveKitSaveable: a loaded game has no call going on
	virtual void OnSaveDataLoaded_Implementation() override;

protected:

	/** App Id of the Phone app opened on the incoming call screen when the phone is raised while it rings */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls")
	FName PhoneAppId = TEXT("Phone");

	/** Seconds between rings (Ring Sound, HUD banner) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = 0.5, Units = "s"))
	float RingInterval = 3.5f;

	/** Seconds the phone takes to the ear before the first line */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = 0, Units = "s"))
	float AnswerDelay = 0.7f;

	/** Each ring is a noise for the stalker (UHorrorNoiseLibrary, tag "PhoneRing"). 0 = it doesn't hear it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = 0, ClampMax = 1))
	float RingNoiseLoudness = 0.0f;

	/** Show the HUD's "Phone Call" banner while the phone is away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls")
	bool bShowHUDNotification = true;

	/** Entries kept in the call log (oldest go first) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls", meta = (ClampMin = 1))
	int32 MaxRecentCalls = 20;

	/** One ring (2D), played every Ring Interval */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls|Sounds")
	TObjectPtr<USoundBase> RingSound;

	/** Picked up (2D) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls|Sounds")
	TObjectPtr<USoundBase> AnswerSound;

	/** Hung up / declined (2D) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Calls|Sounds")
	TObjectPtr<USoundBase> HangUpSound;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	/** The call log, oldest first. Saved */
	UPROPERTY(SaveGame)
	TArray<FHorrorPhoneCallRecord> RecentCalls;

	/** The speaker of the call's dialogue (on this controller, no face, 2D sounds) */
	UPROPERTY(Transient)
	TObjectPtr<UDialogueComponent> CallSpeaker;

	UPROPERTY(Transient)
	TObjectPtr<UHorrorPhoneContact> CurrentContact;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueAsset> CurrentConversation;

	EHorrorCallState State = EHorrorCallState::Idle;
	bool bCurrentCanDecline = true;

	/** Seconds left to ring (< 0 = no limit), to the next ring, to the first line */
	float RingTimeLeft = -1.0f;
	float NextRingIn = 0.0f;
	float ConnectTimeLeft = 0.0f;

	/** World time the call was answered */
	double AnsweredAt = 0.0;

	/** The phone clock when it started ringing (the log's time) */
	FText RangAt;

	/** The HUD banner is up */
	bool bHUDBannerShown = false;

	/** A call that came while the phone couldn't ring (dead battery, on a charger): it rings once the phone can. Not saved */
	UPROPERTY(Transient)
	TObjectPtr<UHorrorPhoneContact> PendingContact;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueAsset> PendingConversation;

	float PendingRingTime = 0.0f;
	bool bPendingCanDecline = true;

	/** Keeps the call for later (a newer one replaces a waiting one) */
	void QueueCall(UHorrorPhoneContact* Contact, UDialogueAsset* Conversation, float RingTime, bool bCanDecline);

	UHorrorPhoneComponent* GetPhoneComponent() const;
	UHorrorPhoneWidget* GetScreen() const;

	void SetState(EHorrorCallState NewState);

	/** Sound, noise, HUD banner */
	void Ring();

	/** Ringing ends without a talk */
	void StopRinging(EHorrorCallResult Result);

	/** The phone is at the ear: the dialogue starts */
	void StartTalking();

	/** The talk is over (or could not start): back to idle */
	void FinishCall();

	UFUNCTION()
	void HandleConversationEnded(UDialogueComponent* EndedSpeaker);

	void AddRecord(EHorrorCallResult Result);
	void ShowHUDBanner(const FText& Status);
	void HideHUDBanner();
	void ReportCallEvent(const FGameplayTag& EventTag) const;
	void PlayCallSound(USoundBase* Sound) const;

	/** Back to idle at once, nothing reported (EndPlay, load) */
	void ResetCall();

	FHorrorPhoneCallView MakeView(const UHorrorPhoneContact* Contact) const;
};
