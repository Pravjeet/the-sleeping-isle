#include "RegionGate.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"

ARegionGate::ARegionGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Barrier = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Barrier"));
	Barrier->SetupAttachment(Root);
	Barrier->SetCollisionProfileName(TEXT("BlockAll"));
	BarrierDetail = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BarrierDetail"));
	BarrierDetail->SetupAttachment(Root);
	BarrierDetail->SetCollisionProfileName(TEXT("BlockAll"));
	OpenSound = CreateDefaultSubobject<UAudioComponent>(TEXT("OpenSound"));
	OpenSound->SetupAttachment(Root);
	OpenSound->bAutoActivate = false;
}

void ARegionGate::SetOpen(bool bInOpen, bool bAnimate)
{
	bOpen = bInOpen;
	if (!bOpen)
	{
		SinkAlpha = 0.f;
		SetActorHiddenInGame(false);
		SetActorEnableCollision(true);
		Barrier->SetRelativeLocation(FVector::ZeroVector);
		BarrierDetail->SetRelativeLocation(FVector::ZeroVector);
		SetActorTickEnabled(false);
		return;
	}
	SetActorEnableCollision(false);
	if (bAnimate)
	{
		if (OpenSound->Sound)
		{
			OpenSound->Play();
		}
		SetActorTickEnabled(true);
	}
	else
	{
		SetActorHiddenInGame(true);
	}
}

void ARegionGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinkAlpha = FMath::Min(1.f, SinkAlpha + DeltaSeconds / FMath::Max(0.1f, SinkTime));
	const FVector Offset(0.f, 0.f, -SinkDepth * FMath::InterpEaseIn(0.f, 1.f, SinkAlpha, 2.f));
	Barrier->SetRelativeLocation(Offset);
	BarrierDetail->SetRelativeLocation(Offset);
	if (SinkAlpha >= 1.f)
	{
		SetActorHiddenInGame(true);
		SetActorTickEnabled(false);
	}
}
