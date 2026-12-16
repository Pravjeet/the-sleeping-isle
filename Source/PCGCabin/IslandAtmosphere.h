#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandAtmosphere.generated.h"

class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class APostProcessVolume;

/**
 * Blends the level's sun, sky light, fog and post process between the gloomy "cursed" look
 * and the level's original golden look (restored when the curse is lifted).
 */
UCLASS()
class PCGCABIN_API AIslandAtmosphere : public AActor
{
	GENERATED_BODY()
public:
	AIslandAtmosphere();

	UPROPERTY(EditAnywhere, Category = "Curse") float CursedSunScale = 0.3f;
	UPROPERTY(EditAnywhere, Category = "Curse") FLinearColor CursedSunColor = FLinearColor(0.62f, 0.72f, 0.85f);
	UPROPERTY(EditAnywhere, Category = "Curse") float CursedSkyScale = 0.55f;
	UPROPERTY(EditAnywhere, Category = "Curse") float CursedFogDensity = 0.06f;
	UPROPERTY(EditAnywhere, Category = "Curse") float CursedFogFalloff = 0.12f;
	UPROPERTY(EditAnywhere, Category = "Curse") FLinearColor CursedFogColor = FLinearColor(0.22f, 0.27f, 0.3f);
	UPROPERTY(EditAnywhere, Category = "Curse") float CursedSaturation = 0.62f;
	UPROPERTY(EditAnywhere, Category = "Curse") float CursedSunPitch = -12.f;
	UPROPERTY(EditAnywhere, Category = "Curse") float BlendSeconds = 10.f;

	void SetCurseLifted(bool bLifted, bool bInstant);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Capture();
	void Apply(float LiftedAlpha);

	TWeakObjectPtr<ADirectionalLight> Sun;
	TWeakObjectPtr<ASkyLight> Sky;
	TWeakObjectPtr<AExponentialHeightFog> Fog;
	TWeakObjectPtr<APostProcessVolume> Post;

	bool bCaptured = false;
	float SunIntensity = 10.f;
	FLinearColor SunColor = FLinearColor::White;
	FRotator SunRotation;
	float SkyIntensity = 1.f;
	float FogDensity = 0.02f;
	float FogFalloff = 0.2f;
	FLinearColor FogColor = FLinearColor::White;
	FVector4 Saturation = FVector4(1, 1, 1, 1);

	float Alpha = 0.f;
	float TargetAlpha = 0.f;
};
