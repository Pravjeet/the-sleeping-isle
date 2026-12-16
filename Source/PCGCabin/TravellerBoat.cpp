#include "TravellerBoat.h"
#include "TravellerCharacter.h"
#include "BoatDock.h"
#include "RegionVolume.h"
#include "IslandStorySubsystem.h"
#include "IslandWater.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "Boat"

ATravellerBoat::ATravellerBoat()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->SetBoxExtent(FVector(260.f, 95.f, 60.f));
	Collision->SetCollisionObjectType(ECC_Vehicle);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	SetRootComponent(Collision);

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);

	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	Hull->SetupAttachment(Visual);
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HullDetail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullDetail"));
	HullDetail->SetupAttachment(Visual);
	HullDetail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mast = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mast"));
	Mast->SetupAttachment(Visual);
	Mast->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(Visual);
	DriverSeat->SetRelativeLocation(FVector(-120.f, 0.f, 105.f));
	PassengerSeat = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat"));
	PassengerSeat->SetupAttachment(Visual);
	PassengerSeat->SetRelativeLocation(FVector(110.f, 0.f, 105.f));
	PassengerSeat->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Collision);
	CameraBoom->TargetArmLength = 950.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 220.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 6.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 8.f;
	CameraBoom->bDoCollisionTest = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(82.f);

	WaterSound = CreateDefaultSubobject<UAudioComponent>(TEXT("WaterSound"));
	WaterSound->SetupAttachment(Collision);
	WaterSound->bAutoActivate = false;

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
}

void ATravellerBoat::BeginPlay()
{
	Super::BeginPlay();
	Yaw = GetActorRotation().Yaw;
	LastValidLocation = GetActorLocation();
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RegisterQuestActor(TEXT("Boat"), this);
	}
}

void ATravellerBoat::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->UnregisterQuestActor(TEXT("Boat"), this);
	}
	Super::EndPlay(Reason);
}

void ATravellerBoat::MoveInput(const FVector2D& Axis)
{
	PendingInput = Axis;
}

void ATravellerBoat::LookInput(const FVector2D& Axis)
{
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ATravellerBoat::SetDriver(ATravellerCharacter* InDriver)
{
	Driver = InDriver;
	if (WaterSound->Sound)
	{
		if (InDriver)
		{
			WaterSound->Play();
		}
		else
		{
			WaterSound->Stop();
		}
	}
	if (!InDriver)
	{
		Speed = 0.f;
		PendingInput = FVector2D::ZeroVector;
	}
}

bool ATravellerBoat::CanInteract(const ATravellerCharacter* Who) const
{
	return !Driver.IsValid();
}

FText ATravellerBoat::GetInteractPrompt() const
{
	return LOCTEXT("Board", "Board boat");
}

void ATravellerBoat::Interact(ATravellerCharacter* Who)
{
	if (Who)
	{
		Who->BoardBoat(this, false);
	}
}

void ATravellerBoat::TryDisembark()
{
	ATravellerCharacter* MyDriver = Driver.Get();
	if (!MyDriver)
	{
		return;
	}
	for (TActorIterator<ABoatDock> It(GetWorld()); It; ++It)
	{
		if (It->IsBoatInZone(GetActorLocation()))
		{
			ABoatDock* Dock = *It;
			MyDriver->LeaveBoat(Dock);
			const FTransform Moor = Dock->MooringPoint->GetComponentTransform();
			SetActorLocationAndRotation(Moor.GetLocation(), FRotator(0.f, Moor.Rotator().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			Yaw = Moor.Rotator().Yaw;
			Speed = 0.f;
			return;
		}
	}
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->ShowToast(LOCTEXT("NoDock", "You can only come ashore at a pier. Piers are marked on your map [M]."));
	}
}

void ATravellerBoat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	const bool bDriven = Driver.IsValid() && IsPlayerControlled();
	const float Throttle = bDriven ? FMath::Clamp((float)PendingInput.Y, -1.f, 1.f) : 0.f;
	const float Steer = bDriven ? FMath::Clamp((float)PendingInput.X, -1.f, 1.f) : 0.f;
	PendingInput = FVector2D::ZeroVector;

	const float TargetSpeed = Throttle >= 0.f ? Throttle * MaxForwardSpeed : Throttle * MaxReverseSpeed;
	const float Rate = FMath::IsNearlyZero(Throttle) ? 0.45f : Acceleration;
	Speed = FMath::FInterpTo(Speed, TargetSpeed, DeltaSeconds, Rate);

	const float SpeedFactor = FMath::Clamp(FMath::Abs(Speed) / 300.f, 0.3f, 1.f);
	Yaw += Steer * TurnRate * SpeedFactor * (Speed < -10.f ? -1.f : 1.f) * DeltaSeconds;

	const FVector Forward = FRotator(0.f, Yaw, 0.f).Vector();
	FVector Location = GetActorLocation();

	if (!FMath::IsNearlyZero(Speed))
	{
		FHitResult Hit;
		SetActorLocation(Location + Forward * Speed * DeltaSeconds, true, &Hit);
		if (Hit.bBlockingHit)
		{
			Speed *= -0.25f;
		}
		Location = GetActorLocation();
	}

	const float WaterZ = IslandWater::GetWaterHeight(this, Location);
	const float Bob = FMath::Sin(Time * 1.4f) * 7.f + FMath::Sin(Time * 0.63f + 1.3f) * 5.f;
	Location.Z = WaterZ + FloatOffset + Bob;

	const float Pitch = FMath::Sin(Time * 0.9f) * 1.6f - Speed / MaxForwardSpeed * 2.5f;
	const float Roll = FMath::Sin(Time * 1.17f + 0.5f) * 2.2f - Steer * (Speed / MaxForwardSpeed) * 7.f;
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
	Visual->SetRelativeRotation(FRotator(Pitch, 0.f, Roll));

	if (WaterSound->IsPlaying())
	{
		WaterSound->SetVolumeMultiplier(0.35f + 0.65f * FMath::Clamp(FMath::Abs(Speed) / MaxForwardSpeed, 0.f, 1.f));
	}

	if (bDriven)
	{
		BoundaryTimer -= DeltaSeconds;
		if (BoundaryTimer <= 0.f)
		{
			BoundaryTimer = 0.25f;
			CheckBoundaries();
		}
	}
}

void ATravellerBoat::CheckBoundaries()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (!Story)
	{
		return;
	}
	const FVector Location = GetActorLocation();
	const double Now = UIslandStorySubsystem::Now();

	bool bBlocked = false;
	FText Message;
	if (FVector2D(Location).Size() > Story->WorldRadius)
	{
		bBlocked = true;
		Message = LOCTEXT("Storm", "A wall of storm clouds and black waves turns you back. The curse won't let you leave.");
	}
	else if (ARegionVolume* Region = Story->FindRegionAt(Location))
	{
		if (!Story->IsRegionUnlocked(Region->RegionId))
		{
			bBlocked = true;
			Message = Story->GetRegionLockedMessage(Region->RegionId);
		}
		else if (Story->IsStoryRunning())
		{
			Story->DiscoverRegion(Region->RegionId);
		}
	}

	if (bBlocked)
	{
		SetActorLocation(FVector(LastValidLocation.X, LastValidLocation.Y, Location.Z), false, nullptr, ETeleportType::TeleportPhysics);
		Speed = -Speed * 0.3f;
		if (Now - LastBoundaryToast > 4.0)
		{
			LastBoundaryToast = Now;
			Story->ShowToast(Message);
		}
	}
	else
	{
		LastValidLocation = Location;
	}
}

#undef LOCTEXT_NAMESPACE
