#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RegionGate.generated.h"

class UInstancedStaticMeshComponent;
class UAudioComponent;

/** Physical barrier (thorns, rockfall, fallen trees) that sinks away when its region unlocks. */
UCLASS()
class PCGCABIN_API ARegionGate : public AActor
{
	GENERATED_BODY()
public:
	ARegionGate();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gate") FName RegionId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gate") float SinkDepth = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gate") float SinkTime = 4.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gate") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gate") TObjectPtr<UInstancedStaticMeshComponent> Barrier;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gate") TObjectPtr<UInstancedStaticMeshComponent> BarrierDetail;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gate") TObjectPtr<UAudioComponent> OpenSound;

	void SetOpen(bool bOpen, bool bAnimate);

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	bool bOpen = false;
	float SinkAlpha = 0.f;
};
