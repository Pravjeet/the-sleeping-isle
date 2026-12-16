#include "TravellerCharacter.h"
#include "CharacterAppearance.h"
#include "IslandTypes.h"
#include "IslandStorySubsystem.h"
#include "IslandWater.h"
#include "RegionVolume.h"
#include "TravellerBoat.h"
#include "BoatDock.h"
#include "TravellerBike.h"
#include "PrincessCharacter.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/HUD.h"

#define LOCTEXT_NAMESPACE "Traveller"

ATravellerCharacter::ATravellerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->JumpZVelocity = 520.f;
	Move->AirControl = 0.35f;
	Move->MaxWalkSpeed = JogSpeed;
	Move->MinAnalogWalkSpeed = 20.f;
	Move->BrakingDecelerationWalking = 2000.f;
	Move->MaxStepHeight = 55.f;
	Move->SetWalkableFloorAngle(50.f);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 320.f;
	CameraBoom->SocketOffset = FVector(0.f, 55.f, 55.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(80.f);

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));

	CharacterMesh = FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"));
	AnimClass = FSoftClassPath(TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"));
}

void ATravellerCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyAppearance();
	LastSafeLocation = GetActorLocation();
	LastSafeRotation = GetActorRotation();
}

void ATravellerCharacter::ApplyAppearance()
{
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh->GetSkeletalMeshAsset() && CharacterMesh.IsValid())
	{
		if (USkeletalMesh* Loaded = Cast<USkeletalMesh>(CharacterMesh.TryLoad()))
		{
			SkelMesh->SetSkeletalMeshAsset(Loaded);
		}
	}
	if (!SkelMesh->GetAnimClass() && AnimClass.IsValid())
	{
		if (UClass* Loaded = AnimClass.TryLoadClass<UAnimInstance>())
		{
			SkelMesh->SetAnimInstanceClass(Loaded);
		}
	}
	IslandAppearance::AttachMetaHuman(this, MetaHumanAppearance);
}

void ATravellerCharacter::MoveInput(const FVector2D& Axis)
{
	if (!Controller || bInBoat || IsOnBike())
	{
		return;
	}
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void ATravellerCharacter::LookInput(const FVector2D& Axis)
{
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ATravellerCharacter::SetSprinting(bool bSprint)
{
	bSprinting = bSprint;
	GetCharacterMovement()->MaxWalkSpeed = bSprint ? SprintSpeed : JogSpeed;
}

void ATravellerCharacter::TryInteract()
{
	if (bInCutscene)
	{
		return;
	}
	if (bInBoat || bRecovering || IsOnBike())
	{
		return;
	}
	UpdateFocus();
	if (AActor* Actor = FocusedActor.Get())
	{
		if (IIslandInteractable* Interactable = Cast<IIslandInteractable>(Actor))
		{
			Interactable->Interact(this);
			FocusTimer = 0.f;
		}
	}
}

FText ATravellerCharacter::GetFocusPrompt() const
{
	if (const IIslandInteractable* Interactable = Cast<IIslandInteractable>(FocusedActor.Get()))
	{
		return Interactable->GetInteractPrompt();
	}
	return FText::GetEmpty();
}

void ATravellerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bInBoat || IsOnBike())
	{
		FocusedActor.Reset();
		return;
	}
	FocusTimer -= DeltaSeconds;
	if (FocusTimer <= 0.f)
	{
		FocusTimer = 0.1f;
		UpdateFocus();
	}
	SafetyTimer -= DeltaSeconds;
	if (SafetyTimer <= 0.f)
	{
		SafetyTimer = 0.25f;
		UpdateSafety(0.25f);
	}
	// Steep cabin ladder (invisible ramp tagged "Stairs"): climb at a believable pace.
	const UPrimitiveComponent* Floor = GetCharacterMovement()->CurrentFloor.HitResult.GetComponent();
	const bool bOnStairs = Floor && Floor->ComponentHasTag(TEXT("Stairs")) && GetCharacterMovement()->IsMovingOnGround();
	if (bOnStairs != bWasOnStairs)
	{
		bWasOnStairs = bOnStairs;
		GetCharacterMovement()->MaxWalkSpeed = bOnStairs ? 140.f : (bSprinting ? SprintSpeed : JogSpeed);
	}
}

void ATravellerCharacter::UpdateFocus()
{
	FocusedActor.Reset();
	if (!IsPlayerControlled() || bInCutscene)
	{
		return;
	}
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_Vehicle);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TravellerInteract), false, this);
	const FVector Location = GetActorLocation();
	GetWorld()->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity, Objects, FCollisionShape::MakeSphere(InteractRadius), Params);

	const FVector Facing = GetActorForwardVector();
	float BestScore = TNumericLimits<float>::Max();
	TSet<AActor*> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || Seen.Contains(Actor))
		{
			continue;
		}
		Seen.Add(Actor);
		IIslandInteractable* Interactable = Cast<IIslandInteractable>(Actor);
		if (!Interactable || !Interactable->CanInteract(this))
		{
			continue;
		}
		FVector Closest = Actor->GetActorLocation();
		if (UPrimitiveComponent* Prim = Overlap.GetComponent())
		{
			FVector Point;
			if (Prim->GetClosestPointOnCollision(Location, Point) >= 0.f)
			{
				Closest = Point;
			}
		}
		const FVector ToActor = Closest - Location;
		const float Dist = ToActor.Size();
		if (Dist > InteractRadius)
		{
			continue;
		}
		const float Facingness = FVector::DotProduct(Facing, ToActor.GetSafeNormal2D());
		const float Score = Dist * (1.6f - 0.6f * Facingness);
		if (Score < BestScore)
		{
			BestScore = Score;
			FocusedActor = Actor;
		}
	}
}

void ATravellerCharacter::UpdateSafety(float Step)
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (!Story || bRecovering)
	{
		return;
	}
	const FVector Location = GetActorLocation();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float FeetZ = Location.Z - HalfHeight;
	const float WaterZ = IslandWater::GetWaterHeight(this, Location);
	const float Depth = WaterZ - FeetZ;

	// Wading slows you; deep water is cursed and drags you back.
	if (!bSprinting && !bWasOnStairs)
	{
		GetCharacterMovement()->MaxWalkSpeed = Depth > 35.f ? JogSpeed * 0.6f : JogSpeed;
	}
	if (bInCutscene)
	{
		return;
	}
	if (Depth > DeepWaterDepth || Location.Z < WaterZ - 3000.f)
	{
		DeepWaterTime += Step;
		if (DeepWaterTime > 1.0f)
		{
			RecoverToSafety(LOCTEXT("Drowning", "The cursed current drags you back toward the shore..."));
		}
		return;
	}
	DeepWaterTime = 0.f;

	if (ARegionVolume* Region = Story->FindRegionAt(Location))
	{
		if (!Story->IsRegionUnlocked(Region->RegionId))
		{
			const double Now = UIslandStorySubsystem::Now();
			if (Now - LastLockedToast > 4.0)
			{
				LastLockedToast = Now;
				Story->ShowToast(Story->GetRegionLockedMessage(Region->RegionId));
			}
			SetActorLocation(LastSafeLocation, false, nullptr, ETeleportType::TeleportPhysics);
			GetCharacterMovement()->StopMovementImmediately();
			return;
		}
		if (Story->IsStoryRunning())
		{
			Story->DiscoverRegion(Region->RegionId);
		}
	}

	if (GetCharacterMovement()->IsMovingOnGround() && Depth < 25.f && FVector::DistSquared(Location, LastSafeLocation) > 150.f * 150.f)
	{
		LastSafeLocation = Location;
		LastSafeRotation = GetActorRotation();
	}
}

void ATravellerCharacter::RecoverToSafety(const FText& Message)
{
	bRecovering = true;
	DeepWaterTime = 0.f;
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->ShowToast(Message);
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.6f, FLinearColor::Black, false, true);
	}
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TeleportTraveller(LastSafeLocation + FVector(0, 0, 30.f), LastSafeRotation);
		GetCharacterMovement()->StopMovementImmediately();
		APlayerController* PC2 = Cast<APlayerController>(GetController());
		if (PC2 && PC2->PlayerCameraManager)
		{
			PC2->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.8f, FLinearColor::Black, false, false);
		}
		bRecovering = false;
	}), 0.8f, false);
}

void ATravellerCharacter::TeleportTraveller(const FVector& Location, const FRotator& Rotation)
{
	const FRotator Yaw(0.f, Rotation.Yaw, 0.f);
	SetActorLocationAndRotation(Location, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller)
	{
		Controller->SetControlRotation(FRotator(-12.f, Rotation.Yaw, 0.f));
	}
	LastSafeLocation = Location;
	LastSafeRotation = Yaw;
}

FTransform ATravellerCharacter::GetSafeTransform() const
{
	if (bInBoat || IsOnBike())
	{
		return GetActorTransform();
	}
	return FTransform(LastSafeRotation, LastSafeLocation);
}

void ATravellerCharacter::BoardBoat(ATravellerBoat* Boat, bool bInstant)
{
	if (!Boat || bInBoat || Boat->GetDriver())
	{
		return;
	}
	bInBoat = true;
	CurrentBoat = Boat;
	SetSprinting(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // or the boat's camera arm hits him
	AttachToComponent(Boat->DriverSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Boat->SetDriver(this);

	AController* MyController = GetController();
	if (!MyController)
	{
		MyController = UGameplayStatics::GetPlayerController(this, 0);
	}
	if (MyController)
	{
		MyController->Possess(Boat);
		MyController->SetControlRotation(Boat->GetActorRotation() + FRotator(-15.f, 0.f, 0.f));
	}

	for (TActorIterator<APrincessCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsFollowing() && FVector::Dist(It->GetActorLocation(), Boat->GetActorLocation()) < 3000.f)
		{
			It->SitInBoat(Boat);
		}
	}
	if (!bInstant)
	{
		if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
		{
			Story->NotifyBoarded();
		}
	}
}

void ATravellerCharacter::BoardBike(ATravellerBike* Bike)
{
	if (!Bike || bInBoat || IsOnBike() || bInCutscene || bRecovering || Bike->GetRider())
	{
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("Traveller boards %s"), *Bike->GetName());
	CurrentBike = Bike;
	SetSprinting(false);
	FocusedActor.Reset();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // or the bike's camera arm and sweeps hit the rider
	AttachToComponent(Bike->DriverSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	RideSavedAnimClass = GetMesh()->GetAnimClass();
	Bike->ApplyRidePose(GetMesh());
	Bike->SetRider(this);

	AController* MyController = GetController();
	if (!MyController)
	{
		MyController = UGameplayStatics::GetPlayerController(this, 0);
	}
	if (MyController)
	{
		MyController->Possess(Bike);
		MyController->SetControlRotation(FRotator(-14.f, Bike->GetActorRotation().Yaw, 0.f));
	}
	// She hops on behind him if she is with him.
	for (TActorIterator<APrincessCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsFollowing() && !It->IsInBoat() && FVector::Dist(It->GetActorLocation(), Bike->GetActorLocation()) < 2500.f)
		{
			It->SitOnBike(Bike);
		}
	}
}

void ATravellerCharacter::LeaveBike(const FVector& StandAt)
{
	ATravellerBike* Bike = CurrentBike.Get();
	if (!Bike)
	{
		return;
	}
	AController* BikeController = Bike->GetController();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	CurrentBike.Reset();
	Bike->SetRider(nullptr);
	USkeletalMeshComponent* SkelMesh = GetMesh();
	SkelMesh->Stop();
	if (RideSavedAnimClass)
	{
		SkelMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		SkelMesh->SetAnimInstanceClass(RideSavedAnimClass);
	}
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (BikeController)
	{
		BikeController->Possess(this);
	}
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FRotator Facing(0.f, Bike->GetActorRotation().Yaw, 0.f);
	TeleportTraveller(StandAt + FVector(0.f, 0.f, Half + 5.f), Facing);
	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(-12.f, Facing.Yaw, 0.f));
	}
	for (TActorIterator<APrincessCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsOnBike())
		{
			It->LeaveBike(StandAt - Facing.Vector() * 110.f + FVector(0.f, 0.f, Half + 5.f));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Traveller left %s, standing at %s"), *Bike->GetName(), *GetActorLocation().ToString());
	Bike->SetPillion(nullptr);
}

void ATravellerCharacter::LeaveBoat(ABoatDock* Dock)
{
	ATravellerBoat* Boat = CurrentBoat.Get();
	if (!bInBoat || !Boat || !Dock)
	{
		return;
	}
	AController* BoatController = Boat->GetController();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	bInBoat = false;
	CurrentBoat.Reset();
	Boat->SetDriver(nullptr);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	const FTransform Landing = Dock->DisembarkPoint->GetComponentTransform();
	if (BoatController)
	{
		BoatController->Possess(this);
	}
	TeleportTraveller(Landing.GetLocation() + FVector(0.f, 0.f, 100.f), Landing.Rotator());

	for (TActorIterator<APrincessCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsInBoat())
		{
			It->LeaveBoat(Landing.GetLocation() + Landing.GetRotation().GetRightVector() * 120.f + FVector(0, 0, 100.f));
		}
	}
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->NotifyDocked(Dock->DockId);
	}
}

#undef LOCTEXT_NAMESPACE

void ATravellerCharacter::SetInCutscene(bool bCutscene)
{
	bInCutscene = bCutscene;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	if (bCutscene)
	{
		Move->DisableMovement();
	}
	else
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	SetActorEnableCollision(!bCutscene);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetIgnoreMoveInput(bCutscene);
		PC->SetIgnoreLookInput(bCutscene);
		if (PC->GetHUD())
		{
			PC->GetHUD()->bShowHUD = !bCutscene;
		}
	}
	FocusedActor.Reset();
}
