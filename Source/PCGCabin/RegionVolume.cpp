#include "RegionVolume.h"
#include "IslandStorySubsystem.h"
#include "Components/BoxComponent.h"

ARegionVolume::ARegionVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetBoxExtent(FVector(5000.f, 5000.f, 20000.f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->ShapeColor = FColor(80, 200, 255);
	SetRootComponent(Bounds);
	SetActorHiddenInGame(true);
}

void ARegionVolume::BeginPlay()
{
	Super::BeginPlay();
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RegisterRegion(this);
	}
}

void ARegionVolume::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->UnregisterRegion(this);
	}
	Super::EndPlay(Reason);
}

bool ARegionVolume::ContainsLocation(const FVector& Location) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Location);
	const FVector Extent = Bounds->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

float ARegionVolume::GetArea() const
{
	const FVector Extent = Bounds->GetScaledBoxExtent();
	return Extent.X * Extent.Y * 4.f;
}

void ARegionVolume::GetRect2D(FVector2D& OutMin, FVector2D& OutMax) const
{
	const FBox Box = Bounds->Bounds.GetBox();
	OutMin = FVector2D(Box.Min.X, Box.Min.Y);
	OutMax = FVector2D(Box.Max.X, Box.Max.Y);
}
