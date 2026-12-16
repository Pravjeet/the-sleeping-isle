#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "IslandSaveGame.generated.h"

UCLASS()
class PCGCABIN_API UIslandSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 StepIndex = 0;
	UPROPERTY() int32 Progress = 0;
	UPROPERTY() TArray<FName> UnlockedRegions;
	UPROPERTY() TArray<FName> DiscoveredRegions;
	UPROPERTY() TArray<FName> Items;
	UPROPERTY() TArray<FName> ConsumedTargets;
	UPROPERTY() TArray<FName> ReadNotes;
	UPROPERTY() bool bCurseLifted = false;
	UPROPERTY() bool bPrincessAwake = false;
	UPROPERTY() bool bPrincessFollowing = false;
	UPROPERTY() bool bInBoat = false;
	UPROPERTY() FTransform PlayerTransform;
	UPROPERTY() FTransform BoatTransform;
	UPROPERTY() float PlayTimeSeconds = 0.f;
	UPROPERTY() FString SaveDescription;
};
