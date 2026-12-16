#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RegionVolume.generated.h"

class UBoxComponent;

/** A named area of the island. Locked regions push the player back; entering an open one "discovers" it. */
UCLASS()
class PCGCABIN_API ARegionVolume : public AActor
{
	GENERATED_BODY()
public:
	ARegionVolume();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Region") FName RegionId;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Region") TObjectPtr<UBoxComponent> Bounds;

	bool ContainsLocation(const FVector& Location) const;
	float GetArea() const;
	/** World-space 2D rectangle (min, max) used by the map. */
	void GetRect2D(FVector2D& OutMin, FVector2D& OutMax) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
