#include "BoatDock.h"
#include "IslandStorySubsystem.h"
#include "Components/BoxComponent.h"

ABoatDock::ABoatDock()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	LandingZone = CreateDefaultSubobject<UBoxComponent>(TEXT("LandingZone"));
	LandingZone->SetupAttachment(Root);
	LandingZone->SetBoxExtent(FVector(900.f, 900.f, 600.f));
	LandingZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisembarkPoint = CreateDefaultSubobject<USceneComponent>(TEXT("DisembarkPoint"));
	DisembarkPoint->SetupAttachment(Root);
	MooringPoint = CreateDefaultSubobject<USceneComponent>(TEXT("MooringPoint"));
	MooringPoint->SetupAttachment(Root);
}

void ABoatDock::BeginPlay()
{
	Super::BeginPlay();
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RegisterQuestActor(DockId, this);
	}
}

void ABoatDock::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->UnregisterQuestActor(DockId, this);
	}
	Super::EndPlay(Reason);
}

bool ABoatDock::IsBoatInZone(const FVector& BoatLocation) const
{
	const FVector Local = LandingZone->GetComponentTransform().InverseTransformPosition(BoatLocation);
	const FVector Extent = LandingZone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}
