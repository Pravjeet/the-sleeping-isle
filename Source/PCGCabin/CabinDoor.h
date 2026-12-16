#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandTypes.h"
#include "CabinDoor.generated.h"

class UStaticMeshComponent;
class USceneComponent;

/**
 * A hinged door. The traveller opens/closes it with E; it also swings open on its own
 * for the awake princess so she can follow him in and out.
 * The actor origin is the hinge; the leaf extends along +Y and opens towards +X (inwards when placed so).
 */
UCLASS()
class PCGCABIN_API ACabinDoor : public AActor, public IIslandInteractable
{
	GENERATED_BODY()

public:
	ACabinDoor();

	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<USceneComponent> Hinge;
	/** Rotates about the hinge; the leaf hangs off it (offset set when placing the door). */
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<USceneComponent> Swing;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY(EditAnywhere, Category = "Door") float OpenAngle = 100.f;
	UPROPERTY(EditAnywhere, Category = "Door") float SwingSpeed = 140.f;
	UPROPERTY(EditAnywhere, Category = "Door") float AutoOpenRadius = 230.f;

	virtual bool CanInteract(const ATravellerCharacter* Who) const override { return true; }
	virtual FText GetInteractPrompt() const override;
	virtual void Interact(ATravellerCharacter* Who) override;

	void SetOpen(bool bOpen);
	bool IsOpen() const { return bOpen; }

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	bool bOpen = false;
	float Angle = 0.f;
	float AutoTimer = 0.f;
};
