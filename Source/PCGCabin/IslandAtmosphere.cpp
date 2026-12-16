#include "IslandAtmosphere.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "EngineUtils.h"

AIslandAtmosphere::AIslandAtmosphere()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AIslandAtmosphere::BeginPlay()
{
	Super::BeginPlay();
	Capture();
}

void AIslandAtmosphere::Capture()
{
	if (bCaptured)
	{
		return;
	}
	bCaptured = true;
	UWorld* World = GetWorld();
	for (TActorIterator<ADirectionalLight> It(World); It; ++It) { Sun = *It; break; }
	for (TActorIterator<ASkyLight> It(World); It; ++It) { Sky = *It; break; }
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { Fog = *It; break; }
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		if (It->bUnbound) { Post = *It; break; }
		if (!Post.IsValid()) { Post = *It; }
	}

	if (ADirectionalLight* S = Sun.Get())
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(S->GetLightComponent());
		SunIntensity = C->Intensity;
		SunColor = C->GetLightColor();
		SunRotation = S->GetActorRotation();
		C->SetMobility(EComponentMobility::Movable);
	}
	if (ASkyLight* K = Sky.Get())
	{
		SkyIntensity = K->GetLightComponent()->Intensity;
		K->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	}
	if (AExponentialHeightFog* F = Fog.Get())
	{
		UExponentialHeightFogComponent* C = F->GetComponent();
		FogDensity = C->FogDensity;
		FogFalloff = C->FogHeightFalloff;
		FogColor = C->FogInscatteringLuminance;
	}
	if (APostProcessVolume* P = Post.Get())
	{
		Saturation = P->Settings.bOverride_ColorSaturation ? P->Settings.ColorSaturation : FVector4(1, 1, 1, 1);
	}
}

void AIslandAtmosphere::SetCurseLifted(bool bLifted, bool bInstant)
{
	Capture();
	TargetAlpha = bLifted ? 1.f : 0.f;
	if (bInstant)
	{
		Alpha = TargetAlpha;
		Apply(Alpha);
		SetActorTickEnabled(false);
	}
	else
	{
		SetActorTickEnabled(true);
	}
}

void AIslandAtmosphere::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Alpha = FMath::FInterpConstantTo(Alpha, TargetAlpha, DeltaSeconds, 1.f / FMath::Max(0.1f, BlendSeconds));
	Apply(FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f));
	if (FMath::IsNearlyEqual(Alpha, TargetAlpha))
	{
		SetActorTickEnabled(false);
	}
}

void AIslandAtmosphere::Apply(float A)
{
	if (ADirectionalLight* S = Sun.Get())
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(S->GetLightComponent());
		C->SetIntensity(FMath::Lerp(SunIntensity * CursedSunScale, SunIntensity, A));
		C->SetLightColor(FLinearColor::LerpUsingHSV(CursedSunColor, SunColor, A));
		FRotator R = SunRotation;
		R.Pitch = FMath::Lerp(CursedSunPitch, SunRotation.Pitch, A);
		S->SetActorRotation(R);
	}
	if (ASkyLight* K = Sky.Get())
	{
		K->GetLightComponent()->SetIntensity(FMath::Lerp(SkyIntensity * CursedSkyScale, SkyIntensity, A));
	}
	if (AExponentialHeightFog* F = Fog.Get())
	{
		UExponentialHeightFogComponent* C = F->GetComponent();
		C->SetFogDensity(FMath::Lerp(CursedFogDensity, FogDensity, A));
		C->SetFogHeightFalloff(FMath::Lerp(CursedFogFalloff, FogFalloff, A));
		C->SetFogInscatteringColor(FMath::Lerp(CursedFogColor, FogColor, A));
	}
	if (APostProcessVolume* P = Post.Get())
	{
		P->Settings.bOverride_ColorSaturation = true;
		const FVector4 Cursed(CursedSaturation, CursedSaturation, CursedSaturation, 1.f);
		P->Settings.ColorSaturation = Cursed + (Saturation - Cursed) * A;
	}
}
