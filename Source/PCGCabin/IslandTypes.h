#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "IslandTypes.generated.h"

class ATravellerCharacter;

/** How a quest step is completed. */
UENUM(BlueprintType)
enum class EQuestStepType : uint8
{
	Reach,      // walk/sail into the trigger of a target
	Interact,   // press E on a target
	Collect,    // interact with N distinct targets sharing an id
	Sequence,   // interact with targets in SequenceIndex order
	Dialogue,   // play the start dialogue, complete when it ends
	Board,      // board the boat
	Dock,       // leave the boat at a specific dock
	FreeRoam    // never completes
};

USTRUCT()
struct FQuestStep
{
	GENERATED_BODY()

	FString Id;
	int32 MissionIndex = 0;
	EQuestStepType Type = EQuestStepType::Reach;
	FName Target;
	int32 Count = 1;
	FText Objective;
	FText Hint;
	FText MistakeText;
	FText FailText;
	float HintDelay = 90.f;
	float TimeLimit = 0.f;
	bool bShowMarker = true;
	bool bResetOnMistake = true;
	bool bCheckpoint = false;
	bool bUnlockAll = false;
	FString StartDialogue;
	FString CompleteDialogue;
	TArray<FName> Unlock;
	TArray<FString> StartActions;
	TArray<FString> Actions;
};

USTRUCT()
struct FMissionInfo
{
	GENERATED_BODY()
	FText Title;
	FText Intro;
	int32 FirstStep = 0;
	int32 NumSteps = 0;
};

USTRUCT()
struct FDialogueLine
{
	GENERATED_BODY()
	FText Speaker;
	FText Text;
	float Duration = 4.f;
};

USTRUCT()
struct FNoteData
{
	GENERATED_BODY()
	FText Title;
	FText Text;
};

USTRUCT()
struct FRegionInfo
{
	GENERATED_BODY()
	FText Name;
	FText LockedMessage;
};

/** Anything the traveller can press E on. Native only. */
UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UIslandInteractable : public UInterface
{
	GENERATED_BODY()
};

class PCGCABIN_API IIslandInteractable
{
	GENERATED_BODY()
public:
	virtual bool CanInteract(const ATravellerCharacter* Who) const { return true; }
	virtual FText GetInteractPrompt() const { return FText::GetEmpty(); }
	virtual void Interact(ATravellerCharacter* Who) {}
};
