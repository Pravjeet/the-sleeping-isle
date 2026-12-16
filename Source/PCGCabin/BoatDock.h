#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BoatDock.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** A pier where the traveller can come ashore. The boat can only be left at docks. */
UCLASS()
class PCGCABIN_API ABoatDock : public AActor
{
	GENERATED_BODY()
public:
	ABoatDock();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dock") FName DockId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dock") FText DisplayName;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dock") TObjectPtr<USceneComponent> Root;
	/** Boat must be inside this box to land. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dock") TObjectPtr<UBoxComponent> LandingZone;
	/** Where the traveller steps off. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dock") TObjectPtr<USceneComponent> DisembarkPoint;
	/** Where the boat is tied up. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dock") TObjectPtr<USceneComponent> MooringPoint;

	bool IsBoatInZone(const FVector& BoatLocation) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
