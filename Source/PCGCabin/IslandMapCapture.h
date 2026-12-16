#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandMapCapture.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** Captures an orthographic top-down image of the island at runtime. The HUD draws it as the map. */
UCLASS()
class PCGCABIN_API AIslandMapCapture : public AActor
{
	GENERATED_BODY()
public:
	AIslandMapCapture();

	/** World size (cm) covered by the map image. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map") float MapWorldSize = 220000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map") int32 Resolution = 2048;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Map") TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	void RequestCapture();
	UTextureRenderTarget2D* GetMapTexture() const { return bHasCapture ? RenderTarget.Get() : nullptr; }
	/** 0..1 map coordinates (u right = east, v down = south). */
	FVector2D WorldToMap(const FVector& World) const;

protected:
	virtual void BeginPlay() override;

private:
	void DoCapture();
	bool bHasCapture = false;
};
