#include "IslandMapCapture.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TimerManager.h"

AIslandMapCapture::AIslandMapCapture()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(GetRootComponent());
	Capture->SetRelativeLocation(FVector(0, 0, 60000.f));
	Capture->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Capture->ProjectionType = ECameraProjectionMode::Orthographic;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetVolumetricFog(false);
	Capture->ShowFlags.SetCloud(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetBloom(false);
	Capture->ShowFlags.SetEyeAdaptation(false);
	Capture->ShowFlags.SetDynamicShadows(true);
}

void AIslandMapCapture::BeginPlay()
{
	Super::BeginPlay();
	RenderTarget = NewObject<UTextureRenderTarget2D>(this);
	RenderTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8;
	RenderTarget->ClearColor = FLinearColor(0.05f, 0.12f, 0.16f);
	RenderTarget->InitAutoFormat(Resolution, Resolution);
	RenderTarget->UpdateResourceImmediate(true);
	Capture->TextureTarget = RenderTarget;
	Capture->OrthoWidth = MapWorldSize;
	Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Capture->PostProcessSettings.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	Capture->PostProcessSettings.bOverride_AutoExposureBias = true;
	Capture->PostProcessSettings.AutoExposureBias = 11.f;
	RequestCapture();
}

void AIslandMapCapture::RequestCapture()
{
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &AIslandMapCapture::DoCapture, 2.5f, false);
}

void AIslandMapCapture::DoCapture()
{
	Capture->CaptureScene();
	bHasCapture = true;
}

FVector2D AIslandMapCapture::WorldToMap(const FVector& World) const
{
	const FVector Center = Capture->GetComponentLocation();
	const float U = (float)((World.Y - Center.Y) / MapWorldSize) + 0.5f;
	const float V = 0.5f - (float)((World.X - Center.X) / MapWorldSize);
	return FVector2D(U, V);
}
