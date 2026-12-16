#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandTypes.h"
#include "QuestTarget.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UPointLightComponent;
class USpotLightComponent;
class UParticleSystemComponent;
class UAudioComponent;

/**
 * Generic story object: clue, collectible, brazier, lantern, casket, lamp or invisible trigger.
 * Behaviour is decided by the story step whose target matches QuestId.
 */
UCLASS()
class PCGCABIN_API AQuestTarget : public AActor, public IIslandInteractable
{
	GENERATED_BODY()

public:
	AQuestTarget();

	/** Id referenced by Story.json "target". Several actors may share one (collectibles, sequences). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") FName QuestId;
	/** Unique id for saves and notes. Defaults to the actor name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") FName UniqueKey;
	/** Order for Sequence steps (0-based). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") int32 SequenceIndex = -1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") FText Prompt;
	/** Hide after use (collectibles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") bool bConsumeOnUse = false;
	/** Interactable even when not the current target (lost pages, re-readable signs). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") bool bAlwaysInteractable = false;
	/** Completes "Reach" steps when the player enters the sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") bool bReachTrigger = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") float TriggerRadius = 400.f;
	/** Soft glow when this is the current target. Off for "find it yourself" puzzles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") bool bGlowWhenCurrent = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") FLinearColor GlowColor = FLinearColor(1.f, 0.8f, 0.45f);
	/** Lid opens (rotates) when activated: casket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") FRotator LidOpenRotation = FRotator(0.f, 0.f, -105.f);
	/** Spin the spotlight when activated: lighthouse lamp. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") float SpotSpinSpeed = 0.f;
	/** When activated, light and fire are switched on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quest") float ActivatedLightIntensity = 8000.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UStaticMeshComponent> LidMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<USphereComponent> Trigger;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UPointLightComponent> GlowLight;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UPointLightComponent> ActivatedLight;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<USpotLightComponent> Spot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UParticleSystemComponent> Fire;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components") TObjectPtr<UAudioComponent> ActivatedSound;

	// IIslandInteractable
	virtual bool CanInteract(const ATravellerCharacter* Who) const override;
	virtual FText GetInteractPrompt() const override;
	virtual void Interact(ATravellerCharacter* Who) override;

	FName GetUniqueKey() const;
	void Consume();
	bool IsConsumed() const { return bConsumed; }
	void SetActivated(bool bActive, bool bInstant);
	bool IsActivated() const { return bActivated; }
	void SetHighlighted(bool bOn);
	bool IsPlayerInside() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void OnTriggerBegin(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

private:
	bool bConsumed = false;
	bool bActivated = false;
	bool bHighlighted = false;
	float LidAlpha = 0.f;
	FRotator LidClosedRotation;
	float Time = 0.f;
};
