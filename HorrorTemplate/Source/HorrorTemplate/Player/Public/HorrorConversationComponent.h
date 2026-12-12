// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HorrorConversationComponent.generated.h"

class UDialogueComponent;
class UHorrorDialogueWidget;
class UInteractionComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHorrorConversationSignature, UDialogueComponent*, Speaker);

/**
 *  Conversations of the player (on AHorrorMainPlayerController as "Conversation"): a DialogueSystem dialogue
 *  shown in the game's dialogue widget (UHorrorDialogueWidget), with the player held still.
 *   - Start: puts back an inspected item, closes the journal, stops the monologue, blocks interaction (no
 *     prompt on the speaker), then the dialogue widget
 *     (Project Settings -> Game -> Horror Template -> Dialogue Widget Class, or the class passed in) takes over
 *     the input: no walking, the cursor shows for the answers.
 *   - Camera: turns smoothly to the speaker's face (UDialogueComponent::LookAtSocket, else its eyes) and
 *     follows it; moving the cursor looks a little around (LookAroundYaw / LookAroundPitch). Speakers with
 *     bFaceSpeaker off (a phone) leave the camera where it is.
 *   - Ends when the dialogue ends, with EndConversation, or at Game Over.
 *  Start from an NPC: its Interact (Interactable Interface) -> Start Conversation (its Dialogue component).
 */
UCLASS(ClassGroup = (Horror), meta = (BlueprintSpawnableComponent))
class HORRORTEMPLATE_API UHorrorConversationComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UHorrorConversationComponent();

	/** The local player's conversation component (null without the game's player controller) */
	static UHorrorConversationComponent* Get(const UObject* WorldContextObject);

	/**
	 *  Starts talking with Speaker (its Dialogue asset). WidgetClass empty = the project's Dialogue Widget Class.
	 *  False: already talking, game over, no dialogue asset, or no start node is available
	 */
	UFUNCTION(BlueprintCallable, Category = "Conversation")
	bool StartConversation(UDialogueComponent* Speaker, TSubclassOf<UHorrorDialogueWidget> WidgetClass = nullptr);

	/** Start Conversation for the local player (from a trigger, a level script, a phone ringing) */
	UFUNCTION(BlueprintCallable, Category = "Conversation", meta = (WorldContext = "WorldContextObject"))
	static bool StartConversationWith(const UObject* WorldContextObject, UDialogueComponent* Speaker);

	/** Ends the conversation now (as if the dialogue ended) */
	UFUNCTION(BlueprintCallable, Category = "Conversation")
	void EndConversation();

	UFUNCTION(BlueprintPure, Category = "Conversation")
	bool IsInConversation() const { return Speaker.IsValid(); }

	/** True while the local player talks with someone */
	UFUNCTION(BlueprintPure, Category = "Conversation", meta = (WorldContext = "WorldContextObject"))
	static bool IsPlayerInConversation(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Conversation")
	UDialogueComponent* GetSpeaker() const { return Speaker.Get(); }

	UFUNCTION(BlueprintPure, Category = "Conversation")
	UHorrorDialogueWidget* GetDialogueWidget() const { return Widget.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "Conversation")
	FHorrorConversationSignature OnConversationStarted;

	UPROPERTY(BlueprintAssignable, Category = "Conversation")
	FHorrorConversationSignature OnConversationEnded;

	/** How fast the view turns to the speaker (and follows it) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation|Camera", meta = (ClampMin = 0))
	float TurnSpeed = 5.0f;

	/** The cursor at the screen's left / right edge turns the view this much */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation|Camera", meta = (ClampMin = 0, Units = "deg"))
	float LookAroundYaw = 8.0f;

	/** The cursor at the screen's top / bottom edge tilts the view this much */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation|Camera", meta = (ClampMin = 0, Units = "deg"))
	float LookAroundPitch = 5.0f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UFUNCTION()
	void HandleDialogueEnded();

	/** Where the camera looks: the speaker's head socket, else its eyes / centre */
	bool GetSpeakerLookPoint(FVector& OutPoint) const;

	/** Cursor offset from the screen centre, -1..1 (0 without a mouse) */
	FVector2D GetCursorOffset() const;

	void Finish();

	TWeakObjectPtr<UDialogueComponent> Speaker;
	TWeakObjectPtr<UHorrorDialogueWidget> Widget;

	/** Interaction blocked for the talk (no prompt / outline on the speaker); unblocked at the end */
	TWeakObjectPtr<UInteractionComponent> BlockedInteraction;
};
