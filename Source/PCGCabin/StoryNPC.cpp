#include "StoryNPC.h"
#include "IslandStorySubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "StoryNPC"

AStoryNPC::AStoryNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 88.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -88.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetRelativeScale3D(FVector(0.95f));
	AutoPossessAI = EAutoPossessAI::Disabled;
	DisplayName = LOCTEXT("Maren", "Maren");
	CharacterMesh = FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
	AnimClass = FSoftClassPath(TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C"));
}

void AStoryNPC::BeginPlay()
{
	Super::BeginPlay();
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh->GetSkeletalMeshAsset() && CharacterMesh.IsValid())
	{
		SkelMesh->SetSkeletalMeshAsset(Cast<USkeletalMesh>(CharacterMesh.TryLoad()));
	}
	if (!SkelMesh->GetAnimClass() && AnimClass.IsValid())
	{
		SkelMesh->SetAnimInstanceClass(AnimClass.TryLoadClass<UAnimInstance>());
	}
	if (OverrideMaterial)
	{
		for (int32 i = 0; i < SkelMesh->GetNumMaterials(); ++i)
		{
			SkelMesh->SetMaterial(i, OverrideMaterial);
		}
	}
	HomeYaw = GetActorRotation().Yaw;
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RegisterQuestActor(QuestId, this);
	}
}

void AStoryNPC::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->UnregisterQuestActor(QuestId, this);
	}
	Super::EndPlay(Reason);
}

FText AStoryNPC::GetInteractPrompt() const
{
	return FText::Format(LOCTEXT("TalkTo", "Talk to {0}"), DisplayName);
}

void AStoryNPC::Interact(ATravellerCharacter* Who)
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (!Story)
	{
		return;
	}
	if (Story->CanInteractWithTarget(QuestId, QuestId, -1, false))
	{
		Story->NotifyTargetInteracted(this, QuestId, QuestId, -1);
	}
	else if (!Story->IsDialogueActive())
	{
		Story->PlayDialogue(IdleDialogue);
	}
}

void AStoryNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Turn to face the player when they come close.
	float TargetYaw = HomeYaw;
	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector To = Pawn->GetActorLocation() - GetActorLocation();
		if (To.SizeSquared2D() < 700.f * 700.f)
		{
			TargetYaw = To.Rotation().Yaw;
		}
	}
	const FRotator Current = GetActorRotation();
	SetActorRotation(FMath::RInterpTo(Current, FRotator(0.f, TargetYaw, 0.f), DeltaSeconds, 3.f));
}

#undef LOCTEXT_NAMESPACE
