#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "IslandTypes.h"
#include "StoryNPC.generated.h"

/** A stationary story character (Maren the hermit). Quest target when the step asks for it, otherwise says an idle line. */
UCLASS(Config = Game)
class PCGCABIN_API AStoryNPC : public ACharacter, public IIslandInteractable
{
	GENERATED_BODY()
public:
	AStoryNPC();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC") FName QuestId = TEXT("Maren");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC") FString IdleDialogue = TEXT("maren_idle");
	UPROPERTY(Config, EditDefaultsOnly, Category = "Appearance") FSoftObjectPath CharacterMesh;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Appearance") FSoftClassPath AnimClass;
	UPROPERTY(EditAnywhere, Category = "Appearance") TObjectPtr<UMaterialInterface> OverrideMaterial;

	virtual bool CanInteract(const ATravellerCharacter* Who) const override { return true; }
	virtual FText GetInteractPrompt() const override;
	virtual void Interact(ATravellerCharacter* Who) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	float HomeYaw = 0.f;
};
