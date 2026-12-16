#include "CabinDoor.h"
#include "PrincessCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "CabinDoor"

ACabinDoor::ACabinDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	RootComponent = Hinge;
	Swing = CreateDefaultSubobject<USceneComponent>(TEXT("Swing"));
	Swing->SetupAttachment(Hinge);
	Swing->SetMobility(EComponentMobility::Movable);
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Swing);
	Leaf->SetCollisionProfileName(TEXT("BlockAll"));
	Leaf->SetMobility(EComponentMobility::Movable);
}

FText ACabinDoor::GetInteractPrompt() const
{
	return bOpen ? LOCTEXT("Close", "Close the door") : LOCTEXT("Open", "Open the door");
}

void ACabinDoor::Interact(ATravellerCharacter* Who)
{
	SetOpen(!bOpen);
}

void ACabinDoor::SetOpen(bool bInOpen)
{
	if (bOpen == bInOpen)
	{
		return;
	}
	bOpen = bInOpen;
	if (USoundBase* Creak = LoadObject<USoundBase>(nullptr, TEXT("/Game/StarterContent/Audio/Collapse01.Collapse01")))
	{
		UGameplayStatics::PlaySoundAtLocation(this, Creak, GetActorLocation(), 0.25f, bOpen ? 1.6f : 1.3f);
	}
}

void ACabinDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AutoTimer -= DeltaSeconds;
	if (AutoTimer <= 0.f)
	{
		AutoTimer = 0.3f;
		for (TActorIterator<APrincessCharacter> It(GetWorld()); It; ++It)
		{
			if (It->IsFollowing() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < AutoOpenRadius)
			{
				SetOpen(true);
			}
		}
	}

	const float Target = bOpen ? OpenAngle : 0.f;
	if (!FMath::IsNearlyEqual(Angle, Target))
	{
		Angle = FMath::FInterpConstantTo(Angle, Target, DeltaSeconds, SwingSpeed);
		Swing->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
	}
}

#undef LOCTEXT_NAMESPACE
