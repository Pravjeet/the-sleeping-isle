#include "PrincessCharacter.h"
#include "CharacterAppearance.h"
#include "IslandStorySubsystem.h"
#include "TravellerCharacter.h"
#include "TravellerBoat.h"
#include "TravellerBike.h"
#include "AIController.h"
#include "NavigationInvokerComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimSequence.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "Princess"

APrincessCharacter::APrincessCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 90.f);
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 420.f, 0.f);
	Move->MaxWalkSpeed = 230.f;
	bUseControllerRotationYaw = false;

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));

	CurseAura = CreateDefaultSubobject<UPointLightComponent>(TEXT("CurseAura"));
	CurseAura->SetupAttachment(RootComponent);
	CurseAura->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	CurseAura->SetLightColor(FLinearColor(0.45f, 0.6f, 1.f));
	CurseAura->SetIntensity(2500.f);
	CurseAura->SetAttenuationRadius(450.f);
	CurseAura->SetCastShadows(false);

	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(3500.f, 5000.f);

	CharacterMesh = FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn"));
	AnimClass = FSoftClassPath(TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C"));
}

void APrincessCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyAppearance();
	SleepLocation = GetActorLocation();
	if (!SleepSpot.IsNearlyZero())
	{
		SleepLocation = SleepSpot;
	}
	SleepRotation = GetActorRotation();
	DefaultMeshLocation = GetMesh()->GetRelativeLocation();
	DefaultMeshRotation = GetMesh()->GetRelativeRotation();
	if (WakeLocation.IsNearlyZero())
	{
		WakeLocation = SleepLocation + SleepRotation.RotateVector(FVector(0.f, 150.f, 0.f));
		WakeYaw = SleepRotation.Yaw - 90.f;
	}
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RegisterQuestActor(TEXT("Princess"), this);
	}
	SetAwake(false);
}

void APrincessCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->UnregisterQuestActor(TEXT("Princess"), this);
	}
	Super::EndPlay(Reason);
}

void APrincessCharacter::ApplyAppearance()
{
	USkeletalMeshComponent* SkelMesh = GetMesh();
	if (!SkelMesh->GetSkeletalMeshAsset() && CharacterMesh.IsValid())
	{
		if (USkeletalMesh* Loaded = Cast<USkeletalMesh>(CharacterMesh.TryLoad()))
		{
			SkelMesh->SetSkeletalMeshAsset(Loaded);
		}
	}
	LoadedAnimClass = SkelMesh->GetAnimClass();
	if (!LoadedAnimClass && AnimClass.IsValid())
	{
		LoadedAnimClass = AnimClass.TryLoadClass<UAnimInstance>();
	}
	IslandAppearance::AttachMetaHuman(this, MetaHumanAppearance);
}

void APrincessCharacter::SetAwake(bool bInAwake)
{
	bAwake = bInAwake;
	USkeletalMeshComponent* SkelMesh = GetMesh();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!bAwake)
	{
		SetActorLocationAndRotation(SleepLocation, SleepRotation, false, nullptr, ETeleportType::TeleportPhysics);
		Move->DisableMovement();
		Move->GravityScale = 0.f;
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		SkelMesh->SetRelativeLocationAndRotation(SleepMeshOffset, SleepMeshRotation);
		UAnimSequence* Sleeping = SleepingAnimation.IsValid() ? Cast<UAnimSequence>(SleepingAnimation.TryLoad()) : nullptr;
		if (Sleeping)
		{
			SkelMesh->PlayAnimation(Sleeping, true);
		}
		else if (LoadedAnimClass)
		{
			SkelMesh->SetAnimInstanceClass(LoadedAnimClass);
		}
		CurseAura->SetVisibility(true);
		// Settle onto the bed once the pose has been evaluated.
		GetWorldTimerManager().SetTimer(FitTimer, this, &APrincessCharacter::FitToBed, 0.35f, false);
		return;
	}

	GetWorldTimerManager().ClearTimer(FitTimer);
	SkelMesh->SetRelativeLocationAndRotation(DefaultMeshLocation, DefaultMeshRotation);
	if (LoadedAnimClass)
	{
		SkelMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		SkelMesh->SetAnimInstanceClass(LoadedAnimClass);
	}
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Move->GravityScale = 1.f;
	Move->SetMovementMode(MOVE_Walking);
	CurseAura->SetVisibility(false);
	SetActorLocationAndRotation(WakeLocation, FRotator(0.f, WakeYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
}

namespace KissTiming
{
	constexpr float FadeOut = 0.5f;      // to black, then the scene is staged
	constexpr float AfterKiss = 1.9f;    // close-up and glow before the white fade
	constexpr float WhiteFade = 1.2f;
	constexpr float Wake = 2.0f;         // fade back in, standing
}

float APrincessCharacter::PlayWakeSequence(ACharacter* Waker)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(Waker);
	UAnimSequence* Kiss = KissAnimation.IsValid() ? Cast<UAnimSequence>(KissAnimation.TryLoad()) : nullptr;
	if (!Traveller || !PC || !Kiss)
	{
		// Fallback: the old fade-and-banner version.
		if (PC && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, 1.2f, FLinearColor::Black, false, true);
		}
		if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
		{
			Story->ShowBanner(FText::GetEmpty(), LOCTEXT("Kiss", "He leans over the sleeping princess... and kisses her."), 4.f);
		}
		TWeakObjectPtr<ACharacter> WeakWaker(Waker);
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakWaker]()
		{
			SetAwake(true);
			if (ATravellerCharacter* T = Cast<ATravellerCharacter>(WeakWaker.Get()))
			{
				const FVector Facing = FRotator(0.f, WakeYaw, 0.f).Vector();
				const FVector Spot = WakeLocation + Facing * 170.f;
				T->TeleportTraveller(Spot, (WakeLocation - Spot).Rotation());
			}
			if (APlayerController* PC2 = UGameplayStatics::GetPlayerController(this, 0))
			{
				PC2->PlayerCameraManager->StartCameraFade(1.f, 0.f, 2.5f, FLinearColor::Black, false, false);
			}
		}), 3.f, false);
		return 4.5f;
	}

	KissTraveller = Traveller;
	Traveller->SetInCutscene(true);
	CutStage = 0;
	CutTime = 0.f;
	PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, KissTiming::FadeOut, FLinearColor::Black, false, true);
	return KissTiming::FadeOut + KissLeanTime + KissTiming::AfterKiss + KissTiming::WhiteFade + KissTiming::Wake * 0.5f;
}

void APrincessCharacter::PlaceCamera(ACameraActor* Cam, const FVector& Location, const FVector& LookAt) const
{
	if (Cam)
	{
		Cam->SetActorLocationAndRotation(Location, (LookAt - Location).Rotation());
	}
}

void APrincessCharacter::StageKiss()
{
	ATravellerCharacter* Traveller = KissTraveller.Get();
	UAnimSequence* Kiss = Cast<UAnimSequence>(KissAnimation.TryLoad());
	if (!Traveller || !Kiss)
	{
		return;
	}
	USkeletalMeshComponent* BodyMesh = GetMesh();
	const FVector Head = BodyMesh->DoesSocketExist(TEXT("head")) ? BodyMesh->GetSocketLocation(TEXT("head")) : GetActorLocation();
	const FVector Pelvis = BodyMesh->DoesSocketExist(TEXT("pelvis")) ? BodyMesh->GetSocketLocation(TEXT("pelvis")) : GetActorLocation();
	FVector Along = (Pelvis - Head).GetSafeNormal2D();   // head -> feet
	if (Along.IsNearlyZero())
	{
		Along = GetActorForwardVector();
	}
	const FVector Up = FVector::UpVector;

	// Find the nearer side of the bed with open floor beside her head.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KissStage), false, this);
	Params.AddIgnoredActor(Traveller);
	FVector Side = FVector::CrossProduct(Up, Along);
	float Edge = 120.f;
	float FloorZ = Head.Z - 110.f;
	bool bFound = false;
	for (float D = 30.f; D <= 220.f && !bFound; D += 10.f)
	{
		for (const float Sign : {1.f, -1.f})
		{
			const FVector Probe = Head + FVector::CrossProduct(Up, Along) * Sign * D;
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Probe + Up * 40.f, Probe - Up * 300.f, ECC_Visibility, Params)
				&& Hit.ImpactPoint.Z < Head.Z - 70.f)
			{
				Side = FVector::CrossProduct(Up, Along) * Sign;
				Edge = D;
				FloorZ = Hit.ImpactPoint.Z;
				bFound = true;
				break;
			}
		}
	}

	// Stand him beside the bed, facing her, then slide him so his head at full lean meets hers.
	const FRotator Facing = (-Side).Rotation();
	const float HalfHeight = Traveller->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Feet = Head + Side * (Edge + 35.f);
	Feet.Z = FloorZ;
	Traveller->SetActorLocationAndRotation(Feet + Up * HalfHeight, FRotator(0.f, Facing.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	const FVector LeanHead = Traveller->GetMesh()->GetComponentTransform().TransformPosition(KissHeadMeshSpace);
	const FVector Target = Head + Along * 4.f + Up * 22.f;   // measured from the face rigs: puts his lips on hers
	FVector Shift = Target - LeanHead;
	Shift.Z = FMath::Clamp(Shift.Z, -8.f, 6.f);   // small height fix only: his feet stay (nearly) on the floor
	Traveller->AddActorWorldOffset(Shift, false, nullptr, ETeleportType::TeleportPhysics);
	UE_LOG(LogTemp, Display, TEXT("Kiss staged: head %s side %s edge %.0f floor %.0f shift %s feet %s"), *Head.ToString(), *Side.ToString(), Edge, FloorZ,
		*Shift.ToString(), *(Traveller->GetActorLocation() - Up * HalfHeight).ToString());

	TravellerAnimClass = Traveller->GetMesh()->GetAnimClass();
	Traveller->GetMesh()->PlayAnimation(Kiss, false);

	// Cameras: a slow push-in from the foot of the bed, then a close profile for the kiss.
	const FVector Lips = Head + Along * 3.f + Up * 11.f;
	CamWideFrom = Head + Along * 240.f + Side * 110.f + Up * 55.f;   // kept under the sloping roof
	CamWideTo = Head + Along * 190.f + Side * 85.f + Up * 45.f;
	CamWideLook = Head + Side * 30.f + Up * 25.f;
	CamCloseFrom = Lips + Along * 105.f + Side * 5.f + Up * 12.f;
	CamCloseTo = Lips + Along * 88.f + Side * 2.f + Up * 8.f;
	CamCloseLook = Lips;

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CamWide = GetWorld()->SpawnActor<ACameraActor>(CamWideFrom, FRotator::ZeroRotator, SpawnParams);
	CamClose = GetWorld()->SpawnActor<ACameraActor>(CamCloseFrom, FRotator::ZeroRotator, SpawnParams);
	for (ACameraActor* Cam : {CamWide.Get(), CamClose.Get()})
	{
		Cam->GetCameraComponent()->SetFieldOfView(Cam == CamWide ? 55.f : 40.f);
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	PlaceCamera(CamWide, CamWideFrom, CamWideLook);
	PlaceCamera(CamClose, CamCloseFrom, CamCloseLook);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTarget(CamWide);
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.8f, FLinearColor::Black, false, false);
	}
}

void APrincessCharacter::FinishKiss()
{
	if (ATravellerCharacter* Traveller = KissTraveller.Get())
	{
		USkeletalMeshComponent* TravMesh = Traveller->GetMesh();
		TravMesh->Stop();
		if (TravellerAnimClass)
		{
			TravMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			TravMesh->SetAnimInstanceClass(TravellerAnimClass);
		}
		SetAwake(true);
		const FVector Facing = FRotator(0.f, WakeYaw, 0.f).Vector();
		const FVector Spot = WakeLocation + Facing * 170.f;
		Traveller->SetInCutscene(false);
		Traveller->TeleportTraveller(Spot, (WakeLocation - Spot).Rotation());
	}
	else
	{
		SetAwake(true);
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			PC->SetViewTarget(Pawn);
		}
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, KissTiming::Wake, FLinearColor::White, false, false);
	}
	for (ACameraActor* Cam : {CamWide.Get(), CamClose.Get()})
	{
		if (Cam)
		{
			Cam->Destroy();
		}
	}
	CamWide = nullptr;
	CamClose = nullptr;
	CutStage = -1;
}

void APrincessCharacter::TickCutscene(float DeltaSeconds)
{
	CutTime += DeltaSeconds;
	const float Staged = KissTiming::FadeOut;
	const float KissAt = Staged + KissLeanTime;
	const float WhiteAt = KissAt + KissTiming::AfterKiss;
	const float WakeAt = WhiteAt + KissTiming::WhiteFade;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);

	if (CutStage == 0 && CutTime >= Staged)
	{
		CutStage = 1;
		StageKiss();
	}
	if (CutStage == 1)
	{
		const float A = FMath::Clamp((CutTime - Staged) / FMath::Max(KissAt - Staged, 0.1f), 0.f, 1.f);
		PlaceCamera(CamWide, FMath::Lerp(CamWideFrom, CamWideTo, FMath::InterpEaseInOut(0.f, 1.f, A, 2.f)), CamWideLook);
		if (CutTime >= KissAt - 0.35f)
		{
			CutStage = 2;
			if (PC && CamClose)
			{
				PC->SetViewTarget(CamClose);
			}
		}
	}
	if (CutStage == 2)
	{
		const float A = FMath::Clamp((CutTime - (KissAt - 0.35f)) / (KissTiming::AfterKiss + 0.35f), 0.f, 1.f);
		PlaceCamera(CamClose, FMath::Lerp(CamCloseFrom, CamCloseTo, A), CamCloseLook);
		// The curse's cold light turns warm and blooms.
		const float Glow = FMath::Clamp((CutTime - KissAt) / 1.2f, 0.f, 1.f);
		CurseAura->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(0.45f, 0.6f, 1.f), FLinearColor(1.f, 0.72f, 0.5f), Glow));
		CurseAura->SetIntensity(FMath::Lerp(2000.f, 16000.f, Glow * Glow));
		if (CutTime >= WhiteAt)
		{
			CutStage = 3;
			if (PC)
			{
				PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, KissTiming::WhiteFade, FLinearColor::White, false, true);
			}
		}
	}
	if (CutStage == 3)
	{
		PlaceCamera(CamClose, CamCloseTo, CamCloseLook);
		if (CutTime >= WakeAt)
		{
			CurseAura->SetLightColor(FLinearColor(0.45f, 0.6f, 1.f));
			FinishKiss();
		}
	}
}

void APrincessCharacter::SetFollowing(bool bFollow)
{
	bFollowing = bFollow && bAwake;
	if (!bFollowing)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->StopMovement();
		}
	}
}

void APrincessCharacter::TeleportNear(AActor* Target)
{
	if (!Target || !bAwake)
	{
		return;
	}
	const FVector Behind = Target->GetActorLocation() - Target->GetActorForwardVector() * 180.f + Target->GetActorRightVector() * 90.f;
	SetActorLocation(Behind + FVector(0, 0, 50.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void APrincessCharacter::SitInBoat(ATravellerBoat* Boat)
{
	if (!Boat || bInBoat)
	{
		return;
	}
	bInBoat = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AttachToComponent(Boat->PassengerSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
}

void APrincessCharacter::LeaveBoat(const FVector& Location)
{
	if (!bInBoat)
	{
		return;
	}
	bInBoat = false;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocationAndRotation(Location, FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
}

bool APrincessCharacter::CanInteract(const ATravellerCharacter* Who) const
{
	if (CutStage >= 0)
	{
		return false;
	}
	if (bAwake)
	{
		return !bInBoat && !bOnBike;
	}
	const UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	return Story && Story->CanInteractWithTarget(TEXT("Princess"), TEXT("Princess"), -1, false);
}

FText APrincessCharacter::GetInteractPrompt() const
{
	return bAwake ? LOCTEXT("Talk", "Talk to Aurelia") : LOCTEXT("KissPrompt", "Kiss the sleeping princess");
}

void APrincessCharacter::Interact(ATravellerCharacter* Who)
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (!Story)
	{
		return;
	}
	if (bAwake)
	{
		if (!Story->IsDialogueActive())
		{
			Story->PlayDialogue(TEXT("aurelia_idle"));
		}
		return;
	}
	Story->NotifyTargetInteracted(this, TEXT("Princess"), TEXT("Princess"), -1);
}

void APrincessCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (CutStage >= 0)
	{
		TickCutscene(DeltaSeconds);
		return;
	}
	if (!bAwake)
	{
		CurseAura->SetIntensity(1800.f + 900.f * FMath::Sin(Time * 1.3f));
		return;
	}
	if (bFollowing && !bInBoat && !bOnBike)
	{
		FollowTimer -= DeltaSeconds;
		if (FollowTimer <= 0.f)
		{
			FollowTimer = 0.4f;
			UpdateFollow();
		}
		if (bDirectFollow)
		{
			if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
			{
				AddMovementInput((Pawn->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 1.f);
			}
		}
	}
}

void APrincessCharacter::UpdateFollow()
{
	ATravellerCharacter* Traveller = nullptr;
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Traveller = Story->GetTraveller();
	}
	bDirectFollow = false;
	if (!Traveller || Traveller->IsInBoat() || Traveller->IsOnBike())
	{
		return;
	}
	const float Dist = FVector::Dist(GetActorLocation(), Traveller->GetActorLocation());
	UCharacterMovementComponent* Move = GetCharacterMovement();
	AAIController* AI = Cast<AAIController>(GetController());

	if (Dist > CatchUpDistance)
	{
		TeleportNear(Traveller);
		return;
	}
	// Stuck behind a railing or on the ladder (no navmesh there): rejoin him.
	if (Dist > FollowDistance * 2.f)
	{
		StuckTime = FVector::Dist(GetActorLocation(), LastFollowCheck) < 40.f ? StuckTime + 0.4f : 0.f;
		LastFollowCheck = GetActorLocation();
		if (StuckTime > 3.f)
		{
			StuckTime = 0.f;
			TeleportNear(Traveller);
			return;
		}
	}
	else
	{
		StuckTime = 0.f;
	}
	if (Dist < FollowDistance)
	{
		if (AI)
		{
			AI->StopMovement();
		}
		return;
	}
	Move->MaxWalkSpeed = Dist > 900.f ? 560.f : (Dist > 500.f ? 380.f : 230.f);

	bool bMoving = false;
	if (AI)
	{
		const EPathFollowingRequestResult::Type Result = AI->MoveToActor(Traveller, FollowDistance * 0.8f, true, true, true, nullptr, true);
		bMoving = Result != EPathFollowingRequestResult::Failed;
	}
	if (!bMoving)
	{
		// No navmesh here: walk straight toward him (applied every frame in Tick).
		bDirectFollow = true;
	}
}

#undef LOCTEXT_NAMESPACE

void APrincessCharacter::FitToBed()
{
	// Lays her onto whatever is under her (mattress, pillow): pelvis and back of the head on the surface,
	// with at most a few degrees of tilt so her heels don't sink in.
	USkeletalMeshComponent* BodyMesh = GetMesh();
	if (bAwake || !BodyMesh || !BodyMesh->DoesSocketExist(TEXT("head")) || !BodyMesh->DoesSocketExist(TEXT("pelvis")))
	{
		return;
	}
	const FVector Head = BodyMesh->GetSocketLocation(TEXT("head"));
	const FVector Pelvis = BodyMesh->GetSocketLocation(TEXT("pelvis"));
	const FVector Flat = Head - Pelvis;
	UE_LOG(LogTemp, Display, TEXT("Sleep fit diag: actor %s rot %s | mesh rel %s rot %s scale %s | mesh world %s rot %s | head cs %s pelvis cs %s | asset %s"),
		*GetActorLocation().ToString(), *GetActorRotation().ToString(), *BodyMesh->GetRelativeLocation().ToString(), *BodyMesh->GetRelativeRotation().ToString(),
		*BodyMesh->GetRelativeScale3D().ToString(), *BodyMesh->GetComponentLocation().ToString(), *BodyMesh->GetComponentRotation().ToString(),
		*BodyMesh->GetBoneLocation(TEXT("head"), EBoneSpaces::ComponentSpace).ToString(), *BodyMesh->GetBoneLocation(TEXT("pelvis"), EBoneSpaces::ComponentSpace).ToString(),
		BodyMesh->GetSkeletalMeshAsset() ? *BodyMesh->GetSkeletalMeshAsset()->GetName() : TEXT("none"));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SleepFit), true, this);
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);
	auto Surface = [&](const FVector& P, float& OutZ)
	{
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 50.f), P - FVector(0.f, 0.f, 160.f), ECC_Visibility, Params))
		{
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
		return false;
	};
	float HeadZ = 0.f, PelvisZ = 0.f;
	// The back of the skull is a little beyond the head bone (towards the crown).
	if (!Surface(Head + Flat.GetSafeNormal2D() * 8.f, HeadZ) || !Surface(Pelvis, PelvisZ))
	{
		UE_LOG(LogTemp, Warning, TEXT("Sleep fit: nothing under her (head %s pelvis %s)"), *Head.ToString(), *Pelvis.ToString());
		return;
	}
	const float Dz = PelvisZ + SleepPelvisLift - Pelvis.Z;
	const float Rise = HeadZ + SleepHeadLift - (Head.Z + Dz);
	const float Tilt = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Rise, FMath::Max(Flat.Size2D(), 1.f))), -4.f, 4.f);
	const FVector Axis = FVector::CrossProduct(Flat.GetSafeNormal2D(), FVector::UpVector).GetSafeNormal();
	const FQuat R(Axis, FMath::DegreesToRadians(Tilt));
	const FTransform W = BodyMesh->GetComponentTransform();
	BodyMesh->SetWorldLocationAndRotation(Pelvis + R.RotateVector(W.GetLocation() - Pelvis) + FVector(0.f, 0.f, Dz), R * W.GetRotation());
	UE_LOG(LogTemp, Display, TEXT("Sleep fit: surface head %.1f pelvis %.1f -> lift %.1f tilt %.1f; head now %s pelvis now %s"), HeadZ, PelvisZ, Dz, Tilt,
		*BodyMesh->GetSocketLocation(TEXT("head")).ToString(), *BodyMesh->GetSocketLocation(TEXT("pelvis")).ToString());
}

void APrincessCharacter::SitOnBike(ATravellerBike* Bike)
{
	if (!Bike || bOnBike || bInBoat || !bAwake)
	{
		return;
	}
	bOnBike = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	bDirectFollow = false;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AttachToComponent(Bike->PassengerSeat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Bike->SetPillion(this);
	Bike->ApplyPillionPose(GetMesh());
}

void APrincessCharacter::LeaveBike(const FVector& Location)
{
	if (!bOnBike)
	{
		return;
	}
	bOnBike = false;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	USkeletalMeshComponent* SkelMesh = GetMesh();
	SkelMesh->Stop();
	if (LoadedAnimClass)
	{
		SkelMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		SkelMesh->SetAnimInstanceClass(LoadedAnimClass);
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocationAndRotation(Location, FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	StuckTime = 0.f;
}
