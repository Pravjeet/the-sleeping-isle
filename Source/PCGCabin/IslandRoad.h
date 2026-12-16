#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandRoad.generated.h"

class USplineComponent;
class UStaticMesh;
class UMaterialInterface;

/**
 * A paved track laid along ground-hugging points (written by Tools/Python/lay_roads.py).
 * Drawn as a chain of spline meshes; no collision, so the bike and walkers stay on the landscape just below it.
 */
UCLASS()
class PCGCABIN_API AIslandRoad : public AActor
{
	GENERATED_BODY()
public:
	AIslandRoad();

	/** Centre-line points in world space, already at ground height. */
	UPROPERTY(EditAnywhere, Category = "Road") TArray<FVector> Points;
	/** Sideways tilt per point (degrees), so the road follows the slope across it. */
	UPROPERTY(EditAnywhere, Category = "Road") TArray<float> Rolls;
	UPROPERTY(EditAnywhere, Category = "Road") float Width = 520.f;
	UPROPERTY(EditAnywhere, Category = "Road") TObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, Category = "Road") TObjectPtr<UMaterialInterface> Material;
	UPROPERTY(EditAnywhere, Category = "Road") float CullDistance = 30000.f;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	void Build(bool bConstruction);

	UPROPERTY(VisibleAnywhere, Category = "Road") TObjectPtr<USplineComponent> Spline;
};
