#include "QuestTarget.h"
#include "IslandStorySubsystem.h"
#include "TravellerCharacter.h"
#include "TravellerBoat.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/AudioComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "QuestTarget"

AQuestTarget::AQuestTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	LidMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LidMesh"));
	LidMesh->SetupAttachment(Root);
	LidMesh->SetCollisionProfileName(TEXT("BlockAll"));

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Root);
	Trigger->SetSphereRadius(400.f);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Trigger->SetGenerateOverlapEvents(true);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(Root);
	GlowLight->SetRelativeLocation(FVector(0, 0, 60));
	GlowLight->SetIntensity(0.f);
	GlowLight->SetAttenuationRadius(350.f);
	GlowLight->SetCastShadows(false);
	GlowLight->SetVisibility(false);

	ActivatedLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ActivatedLight"));
	ActivatedLight->SetupAttachment(Root);
	ActivatedLight->SetRelativeLocation(FVector(0, 0, 90));
	ActivatedLight->SetAttenuationRadius(1200.f);
	ActivatedLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	ActivatedLight->SetIntensity(0.f);
	ActivatedLight->SetCastShadows(false);
	ActivatedLight->SetVisibility(false);

	Spot = CreateDefaultSubobject<USpotLightComponent>(TEXT("Spot"));
	Spot->SetupAttachment(Root);
	Spot->SetIntensity(0.f);
	Spot->SetVisibility(false);
	Spot->SetAttenuationRadius(60000.f);
	Spot->SetOuterConeAngle(6.f);
	Spot->SetInnerConeAngle(2.f);
	Spot->SetCastShadows(false);
	Spot->bUseInverseSquaredFalloff = false;

	Fire = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("Fire"));
	Fire->SetupAttachment(Root);
	Fire->bAutoActivate = false;

	ActivatedSound = CreateDefaultSubobject<UAudioComponent>(TEXT("ActivatedSound"));
	ActivatedSound->SetupAttachment(Root);
	ActivatedSound->bAutoActivate = false;

	Prompt = LOCTEXT("Examine", "Examine");
}

void AQuestTarget::BeginPlay()
{
	Super::BeginPlay();
	LidClosedRotation = LidMesh->GetRelativeRotation();
	Trigger->SetSphereRadius(TriggerRadius);
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AQuestTarget::OnTriggerBegin);
	GlowLight->SetLightColor(GlowColor);
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RegisterQuestActor(QuestId, this);
	}
}

void AQuestTarget::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->UnregisterQuestActor(QuestId, this);
	}
	Super::EndPlay(Reason);
}

FName AQuestTarget::GetUniqueKey() const
{
	return UniqueKey.IsNone() ? GetFName() : UniqueKey;
}

bool AQuestTarget::CanInteract(const ATravellerCharacter* Who) const
{
	if (bConsumed || bReachTrigger && !bAlwaysInteractable)
	{
		return false;
	}
	const UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	return Story && Story->CanInteractWithTarget(QuestId, GetUniqueKey(), SequenceIndex, bAlwaysInteractable);
}

FText AQuestTarget::GetInteractPrompt() const
{
	return Prompt;
}

void AQuestTarget::Interact(ATravellerCharacter* Who)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->NotifyTargetInteracted(this, QuestId, GetUniqueKey(), SequenceIndex);
	}
}

void AQuestTarget::Consume()
{
	bConsumed = true;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetHighlighted(false);
}

void AQuestTarget::SetActivated(bool bActive, bool bInstant)
{
	if (bActivated == bActive && !bInstant)
	{
		return;
	}
	bActivated = bActive;
	ActivatedLight->SetVisibility(bActive);
	ActivatedLight->SetIntensity(bActive ? ActivatedLightIntensity : 0.f);
	if (Fire->Template)
	{
		if (bActive)
		{
			Fire->Activate(true);
		}
		else
		{
			Fire->Deactivate();
		}
	}
	if (SpotSpinSpeed != 0.f)
	{
		Spot->SetVisibility(bActive);
		Spot->SetIntensity(bActive ? 400000.f : 0.f);
	}
	if (bActive && !bInstant && ActivatedSound->Sound)
	{
		ActivatedSound->Play();
	}
	if (bInstant)
	{
		LidAlpha = bActive ? 1.f : 0.f;
		LidMesh->SetRelativeRotation(bActive ? LidClosedRotation + LidOpenRotation : LidClosedRotation);
	}
}

void AQuestTarget::SetHighlighted(bool bOn)
{
	bHighlighted = bOn && bGlowWhenCurrent && !bConsumed;
	GlowLight->SetVisibility(bHighlighted);
	if (!bHighlighted)
	{
		GlowLight->SetIntensity(0.f);
	}
}

bool AQuestTarget::IsPlayerInside() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	return Pawn && bReachTrigger && FVector::Dist(Pawn->GetActorLocation(), GetActorLocation()) <= TriggerRadius;
}

void AQuestTarget::OnTriggerBegin(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep)
{
	if (!bReachTrigger || bConsumed)
	{
		return;
	}
	const APawn* Pawn = Cast<APawn>(Other);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
		{
			Story->NotifyTargetReached(QuestId);
		}
	}
}

void AQuestTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	if (bHighlighted)
	{
		const float Pulse = 0.55f + 0.45f * FMath::Sin(Time * 2.4f);
		GlowLight->SetIntensity(1800.f * Pulse);
	}

	const float TargetLid = bActivated ? 1.f : 0.f;
	if (!FMath::IsNearlyEqual(LidAlpha, TargetLid) && LidMesh->GetStaticMesh())
	{
		LidAlpha = FMath::FInterpConstantTo(LidAlpha, TargetLid, DeltaSeconds, 0.7f);
		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, LidAlpha, 2.f);
		LidMesh->SetRelativeRotation(LidClosedRotation + LidOpenRotation * Eased);
	}

	if (bActivated && SpotSpinSpeed != 0.f)
	{
		Spot->AddLocalRotation(FRotator(0.f, SpotSpinSpeed * DeltaSeconds, 0.f));
	}
	if (bActivated && Fire->Template)
	{
		ActivatedLight->SetIntensity(ActivatedLightIntensity * (0.85f + 0.15f * FMath::Sin(Time * 13.f) * FMath::Sin(Time * 7.3f)));
	}
}

#undef LOCTEXT_NAMESPACE
