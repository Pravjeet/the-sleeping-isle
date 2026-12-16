#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "IslandGameMode.generated.h"

UCLASS(Config = Game)
class PCGCABIN_API AIslandGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AIslandGameMode();

	/** Optional Blueprint (e.g. a MetaHuman based BP_Traveller) to use instead of the C++ traveller. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Classes") FSoftClassPath TravellerClassOverride;

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void StartStory();
};
