#include "TravellerBike.h"
#include "TravellerCharacter.h"
#include "PrincessCharacter.h"
#include "IslandStorySubsystem.h"
#include "IslandWater.h"
#include "RegionVolume.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "Bike"

namespace BikeParts
{
	const TCHAR* Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* Cylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* Sphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* Chrome = TEXT("/Game/StarterContent/Materials/M_Metal_Chrome.M_Metal_Chrome");
	const TCHAR* Steel = TEXT("/Game/StarterContent/Materials/M_Metal_Burnished_Steel.M_Metal_Burnished_Steel");
	const TCHAR* Paint = TEXT("/Game/StarterContent/Materials/M_Metal_Copper.M_Metal_Copper");
	const TCHAR* Rubber = TEXT("/Game/StarterContent/Materials/M_Rock_Basalt.M_Rock_Basalt");
	const TCHAR* Leather = TEXT("/Game/StarterContent/Materials/M_Wood_Walnut.M_Wood_Walnut");
	const TCHAR* Dark = TEXT("/Game/StarterContent/Materials/M_Metal_Rust.M_Metal_Rust");
}

ATravellerBike::ATravellerBike()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->InitBoxExtent(FVector(100.f, 32.f, 55.f));
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetGenerateOverlapEvents(true);
	RootComponent = Collision;

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Collision);

	// Wheels: centres WheelRadius above the ground (the box bottom is the ground).
	RearWheel = CreateDefaultSubobject<USceneComponent>(TEXT("RearWheel"));
	RearWheel->SetupAttachment(Visual);
	RearWheel->SetRelativeLocation(FVector(-70.f, 0.f, -22.f));
	Steering = CreateDefaultSubobject<USceneComponent>(TEXT("Steering"));
	Steering->SetupAttachment(Visual);
	Steering->SetRelativeLocation(FVector(48.f, 0.f, 46.f));
	Steering->SetRelativeRotation(FRotator(24.f, 0.f, 0.f));   // fork rake: the steering axis leans back at the top
	FrontWheel = CreateDefaultSubobject<USceneComponent>(TEXT("FrontWheel"));
	FrontWheel->SetupAttachment(Steering);
	FrontWheel->SetRelativeLocation(FVector(0.f, 0.f, -74.f));

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(Visual);
	DriverSeat->SetRelativeLocation(FVector(-17.f, 0.f, 52.f));       // matched to A_Ride (pelvis 11 cm above the saddle)
	PassengerSeat = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat"));
	PassengerSeat->SetupAttachment(Visual);
	PassengerSeat->SetRelativeLocation(FVector(-57.5f, 0.f, 49.4f)); // matched to A_Pillion

	Headlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlight"));
	Headlight->SetupAttachment(Steering);
	Headlight->SetRelativeLocation(FVector(22.f, 0.f, 2.f));
	Headlight->SetRelativeRotation(FRotator(-32.f, 0.f, 0.f));   // 8 degrees below level
	Headlight->SetIntensity(9000.f);
	Headlight->SetAttenuationRadius(3200.f);
	Headlight->SetOuterConeAngle(30.f);
	Headlight->SetInnerConeAngle(14.f);
	Headlight->SetLightColor(FLinearColor(1.f, 0.9f, 0.72f));
	Headlight->SetCastShadows(false);
	Headlight->SetVisibility(false);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Collision);
	CameraBoom->TargetArmLength = 520.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 120.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 9.f;
	CameraBoom->bDoCollisionTest = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	EngineSound = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineSound"));
	EngineSound->SetupAttachment(Collision);
	EngineSound->bAutoActivate = false;

	// Primitive body: bike faces +X.
	auto Tube = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& From, const FVector& To, float Thick, const TCHAR* Mat)
	{
		const FVector D = To - From;
		const FRotator Rot = D.Rotation() + FRotator(-90.f, 0.f, 0.f);  // cylinder axis (Z) along D
		return AddPart(Name, Parent, BikeParts::Cylinder, (From + To) * 0.5f, Rot, FVector(Thick, Thick, D.Size()), Mat);
	};
	for (int32 i = 0; i < 2; ++i)
	{
		USceneComponent* Hub = i == 0 ? RearWheel.Get() : FrontWheel.Get();
		const FString P = i == 0 ? TEXT("Rear") : TEXT("Front");
		AddPart(*(P + TEXT("Tyre")), Hub, BikeParts::Cylinder, FVector::ZeroVector, FRotator(0.f, 0.f, 90.f), FVector(66.f, 66.f, 13.f), BikeParts::Rubber);
		AddPart(*(P + TEXT("Rim")), Hub, BikeParts::Cylinder, FVector::ZeroVector, FRotator(0.f, 0.f, 90.f), FVector(46.f, 46.f, 14.f), BikeParts::Chrome);
		AddPart(*(P + TEXT("Hub")), Hub, BikeParts::Cylinder, FVector::ZeroVector, FRotator(0.f, 0.f, 90.f), FVector(14.f, 14.f, 22.f), BikeParts::Steel);
		for (int32 s = 0; s < 3; ++s)
		{
			AddPart(*(P + FString::Printf(TEXT("Spoke%d"), s)), Hub, BikeParts::Cube, FVector::ZeroVector, FRotator(60.f * s, 0.f, 0.f), FVector(44.f, 2.f, 2.f), BikeParts::Chrome);
		}
	}
	// Frame (Visual space).
	Tube(TEXT("TopTube"), Visual, FVector(-40.f, 0.f, 30.f), FVector(44.f, 0.f, 42.f), 7.f, BikeParts::Dark);
	Tube(TEXT("DownTube"), Visual, FVector(44.f, 0.f, 40.f), FVector(4.f, 0.f, -20.f), 7.f, BikeParts::Dark);
	Tube(TEXT("SeatStayL"), Visual, FVector(-40.f, 8.f, 30.f), FVector(-70.f, 8.f, -22.f), 4.f, BikeParts::Dark);
	Tube(TEXT("SeatStayR"), Visual, FVector(-40.f, -8.f, 30.f), FVector(-70.f, -8.f, -22.f), 4.f, BikeParts::Dark);
	Tube(TEXT("ChainStayL"), Visual, FVector(-6.f, 8.f, -18.f), FVector(-70.f, 8.f, -22.f), 4.f, BikeParts::Dark);
	Tube(TEXT("ChainStayR"), Visual, FVector(-6.f, -8.f, -18.f), FVector(-70.f, -8.f, -22.f), 4.f, BikeParts::Dark);
	AddPart(TEXT("Engine"), Visual, BikeParts::Cube, FVector(-4.f, 0.f, -6.f), FRotator::ZeroRotator, FVector(42.f, 26.f, 30.f), BikeParts::Steel);
	AddPart(TEXT("Cylinder"), Visual, BikeParts::Cylinder, FVector(10.f, 0.f, 16.f), FRotator(-20.f, 0.f, 0.f), FVector(16.f, 16.f, 22.f), BikeParts::Chrome);
	AddPart(TEXT("Tank"), Visual, BikeParts::Sphere, FVector(18.f, 0.f, 46.f), FRotator(-6.f, 0.f, 0.f), FVector(58.f, 30.f, 24.f), BikeParts::Paint);
	AddPart(TEXT("Seat"), Visual, BikeParts::Cube, FVector(-26.f, 0.f, 41.f), FRotator(4.f, 0.f, 0.f), FVector(54.f, 26.f, 8.f), BikeParts::Leather);
	AddPart(TEXT("Pillion"), Visual, BikeParts::Cube, FVector(-62.f, 0.f, 43.f), FRotator::ZeroRotator, FVector(34.f, 24.f, 7.f), BikeParts::Leather);
	AddPart(TEXT("RearFender"), Visual, BikeParts::Cube, FVector(-74.f, 0.f, 18.f), FRotator(-10.f, 0.f, 0.f), FVector(54.f, 16.f, 3.f), BikeParts::Paint);
	Tube(TEXT("Exhaust"), Visual, FVector(-2.f, -16.f, -14.f), FVector(-86.f, -16.f, -4.f), 8.f, BikeParts::Chrome);
	// Foot pegs where the A_Ride / A_Pillion feet land.
	AddPart(TEXT("PegL"), Visual, BikeParts::Cylinder, FVector(13.f, -23.f, 1.f), FRotator(0.f, 0.f, 90.f), FVector(3.f, 3.f, 16.f), BikeParts::Steel);
	AddPart(TEXT("PegR"), Visual, BikeParts::Cylinder, FVector(13.f, 23.f, 1.f), FRotator(0.f, 0.f, 90.f), FVector(3.f, 3.f, 16.f), BikeParts::Steel);
	AddPart(TEXT("RearPegL"), Visual, BikeParts::Cylinder, FVector(-34.f, -16.f, 5.f), FRotator(0.f, 0.f, 90.f), FVector(3.f, 3.f, 14.f), BikeParts::Steel);
	AddPart(TEXT("RearPegR"), Visual, BikeParts::Cylinder, FVector(-34.f, 16.f, 5.f), FRotator(0.f, 0.f, 90.f), FVector(3.f, 3.f, 14.f), BikeParts::Steel);
	// Steering (rotates with the bars): fork legs, headlight, bars.
	Tube(TEXT("ForkL"), Steering, FVector(0.f, 8.f, 8.f), FVector(0.f, 8.f, -74.f), 4.f, BikeParts::Chrome);
	Tube(TEXT("ForkR"), Steering, FVector(0.f, -8.f, 8.f), FVector(0.f, -8.f, -74.f), 4.f, BikeParts::Chrome);
	AddPart(TEXT("FrontFender"), Steering, BikeParts::Cube, FVector(15.5f, 0.f, -39.3f), FRotator(-24.f, 0.f, 0.f), FVector(40.f, 15.f, 3.f), BikeParts::Paint);
	AddPart(TEXT("Lamp"), Steering, BikeParts::Sphere, FVector(14.f, 0.f, 2.f), FRotator::ZeroRotator, FVector(17.f, 17.f, 17.f), BikeParts::Chrome);
	// Bars: grips just beyond the A_Ride wrists (bike space ~(49, +-27, 72)).
	Tube(TEXT("Riser"), Steering, FVector(0.f, 0.f, 8.f), FVector(11.5f, 0.f, 23.4f), 4.f, BikeParts::Chrome);
	Tube(TEXT("Bars"), Steering, FVector(11.5f, 33.f, 23.4f), FVector(11.5f, -33.f, 23.4f), 3.5f, BikeParts::Chrome);
	Tube(TEXT("GripL"), Steering, FVector(11.5f, -33.f, 23.4f), FVector(11.5f, -24.f, 23.4f), 5.f, BikeParts::Rubber);
	Tube(TEXT("GripR"), Steering, FVector(11.5f, 33.f, 23.4f), FVector(11.5f, 24.f, 23.4f), 5.f, BikeParts::Rubber);
}

UStaticMeshComponent* ATravellerBike::AddPart(const TCHAR* Name, USceneComponent* Parent, const TCHAR* Shape, const FVector& Location,
	const FRotator& Rotation, const FVector& Size, const TCHAR* Material)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Parent);
	static TMap<FString, UStaticMesh*> Meshes;
	UStaticMesh*& Mesh = Meshes.FindOrAdd(Shape);
	if (!Mesh)
	{
		Mesh = LoadObject<UStaticMesh>(nullptr, Shape);
	}
	Part->SetStaticMesh(Mesh);
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, Material))
	{
		Part->SetMaterial(0, Mat);
	}
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->SetRelativeScale3D(Size / 100.f);    // the basic shapes are 100 cm
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->bCastDynamicShadow = true;
	BodyParts.Add(Part);
	return Part;
}

void ATravellerBike::BeginPlay()
{
	Super::BeginPlay();
	Yaw = GetActorRotation().Yaw;
	LastValidLocation = GetActorLocation();
	if (BodyMesh.IsValid())
	{
		if (UStaticMesh* Mesh = Cast<UStaticMesh>(BodyMesh.TryLoad()))
		{
			CustomBody = NewObject<UStaticMeshComponent>(this, TEXT("CustomBody"));
			CustomBody->SetupAttachment(Visual);
			CustomBody->SetStaticMesh(Mesh);
			CustomBody->SetRelativeTransform(BodyMeshTransform);
			CustomBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			CustomBody->RegisterComponent();
			for (UStaticMeshComponent* Part : BodyParts)
			{
				Part->SetVisibility(false);
			}
		}
	}
	// Settle on the ground where it was placed.
	float Z;
	FVector N;
	if (TraceGround(GetActorLocation(), Z, N))
	{
		SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, Z + Collision->GetUnscaledBoxExtent().Z), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (USoundBase* Wind = LoadObject<USoundBase>(nullptr, TEXT("/Game/StarterContent/Audio/Starter_Wind05.Starter_Wind05")))
	{
		EngineSound->SetSound(Wind);
	}
}

bool ATravellerBike::TraceGround(const FVector& At, float& OutZ, FVector& OutNormal) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BikeGround), false, this);
	if (Rider.IsValid())
	{
		Params.AddIgnoredActor(Rider.Get());
	}
	if (Pillion.IsValid())
	{
		Params.AddIgnoredActor(Pillion.Get());
	}
	FHitResult Hit;
	const FVector Start(At.X, At.Y, At.Z + 120.f);
	const FVector End(At.X, At.Y, At.Z - 2500.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		OutZ = Hit.ImpactPoint.Z;
		OutNormal = Hit.ImpactNormal;
		return true;
	}
	return false;
}

void ATravellerBike::MoveInput(const FVector2D& Axis)
{
	PendingInput = Axis;
}

void ATravellerBike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bDriven = Rider.IsValid() && IsPlayerControlled();
	const float Throttle = bDriven ? FMath::Clamp((float)PendingInput.Y, -1.f, 1.f) : 0.f;
	const float Steer = bDriven ? FMath::Clamp((float)PendingInput.X, -1.f, 1.f) : 0.f;
	PendingInput = FVector2D::ZeroVector;
	LookTimer -= DeltaSeconds;

	// Throttle, brake, reverse, coast.
	const float Top = bBoost ? BoostSpeed : CruiseSpeed;
	if (Throttle > 0.05f)
	{
		Speed = FMath::FInterpConstantTo(Speed, Throttle * Top, DeltaSeconds, Speed < 0.f ? Braking : Acceleration);
	}
	else if (Throttle < -0.05f)
	{
		Speed = Speed > 20.f ? FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, Braking)
			: FMath::FInterpConstantTo(Speed, Throttle * ReverseSpeed, DeltaSeconds, 400.f);
	}
	else
	{
		Speed = FMath::FInterpConstantTo(Speed, 0.f, DeltaSeconds, 320.f);
	}

	// Steering: sharper when slow, gentler at speed.
	const float SpeedAlpha = FMath::Clamp(FMath::Abs(Speed) / BoostSpeed, 0.f, 1.f);
	SteerAngle = FMath::FInterpTo(SteerAngle, Steer * FMath::Lerp(32.f, 9.f, SpeedAlpha), DeltaSeconds, 8.f);
	const float Grip = FMath::Clamp(FMath::Abs(Speed) / 350.f, 0.f, 1.f);
	Yaw += Steer * TurnRate * Grip * FMath::Lerp(1.f, 0.55f, SpeedAlpha) * (Speed < 0.f ? -1.f : 1.f) * DeltaSeconds;
	const FRotator YawRot(0.f, Yaw, 0.f);
	const FVector Forward = YawRot.Vector();

	const FVector Location = GetActorLocation();
	const float HalfHeight = Collision->GetUnscaledBoxExtent().Z;
	const FVector Desired = Location + Forward * Speed * DeltaSeconds;
	float FrontZ = 0.f, RearZ = 0.f;
	FVector FrontN, RearN;
	const bool bFront = TraceGround(Desired + Forward * WheelBase * 0.5f, FrontZ, FrontN);
	const bool bRear = TraceGround(Desired - Forward * WheelBase * 0.5f, RearZ, RearN);
	const double Now = UIslandStorySubsystem::Now();
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	auto Toast = [&](const FText& Msg)
	{
		if (Story && Now - LastToast > 3.5)
		{
			LastToast = Now;
			Story->ShowToast(Msg);
		}
	};

	bool bBlocked = false;
	if (!FMath::IsNearlyZero(Speed) && bFront && bRear)
	{
		const float Climb = FMath::RadiansToDegrees(FMath::Atan2((FrontZ - RearZ) * FMath::Sign(Speed), WheelBase));
		const float GroundZ = (FrontZ + RearZ) * 0.5f;
		const float WaterZ = IslandWater::GetWaterHeight(this, Desired);
		if (Climb > MaxClimbDegrees && FrontZ - (Location.Z - HalfHeight) > 25.f)
		{
			bBlocked = true;
			Toast(LOCTEXT("Steep", "Too steep for the old bike."));
		}
		else if (WaterZ - GroundZ > 45.f)
		{
			bBlocked = true;
			Toast(LOCTEXT("Water", "The bike would drown out there. Keep to dry land."));
		}
	}
	if (!bBlocked && bDriven && !FMath::IsNearlyZero(Speed))
	{
		BoundaryTimer -= DeltaSeconds;
		if (BoundaryTimer <= 0.f)
		{
			BoundaryTimer = 0.2f;
			bBlocked = !CheckBoundaries(Desired);
		}
	}

	if (bBlocked)
	{
		Speed = -Speed * 0.2f;
	}
	else if (!FMath::IsNearlyZero(Speed))
	{
		FHitResult Hit;
		// Swept a little above the ground so bumps and small steps don't count as walls; the height code below settles it back down.
		const float StepUp = 30.f;
		SetActorLocation(FVector(Location.X, Location.Y, Location.Z + StepUp), false);
		SetActorLocation(FVector(Desired.X, Desired.Y, Location.Z + StepUp), true, &Hit);
		if (Hit.bBlockingHit && Now - LastHitLog > 1.0)
		{
			LastHitLog = Now;
			UE_LOG(LogTemp, Display, TEXT("Bike blocked by %s / %s (start penetrating %d, normal %s, time %.2f)"), *GetNameSafe(Hit.GetActor()),
				*GetNameSafe(Hit.GetComponent()), Hit.bStartPenetrating ? 1 : 0, *Hit.ImpactNormal.ToString(), Hit.Time);
		}
		if (Hit.bBlockingHit)
		{
			// Try to slide along walls and tree trunks; bounce off when hitting them head-on.
			const float Dot = FVector::DotProduct(Hit.ImpactNormal.GetSafeNormal2D(), Forward);
			if (Dot < -0.75f)
			{
				Speed = -Speed * 0.25f;
			}
			else
			{
				const FVector Slide = FVector::VectorPlaneProject(Forward * Speed * DeltaSeconds, Hit.ImpactNormal.GetSafeNormal2D());
				SetActorLocation(GetActorLocation() + FVector(Slide.X, Slide.Y, 0.f), true);
				Speed *= 0.97f;
			}
		}
		SetActorLocation(GetActorLocation() - FVector(0.f, 0.f, StepUp), false);
	}

	// Height and pitch from the two wheel contacts; fall when riding off a ledge.
	FVector Now2 = GetActorLocation();
	float FZ = 0.f, RZ = 0.f;
	const bool bF = TraceGround(Now2 + Forward * WheelBase * 0.5f, FZ, FrontN);
	const bool bR = TraceGround(Now2 - Forward * WheelBase * 0.5f, RZ, RearN);
	if (bF || bR)
	{
		const float GroundZ = (bF && bR) ? (FZ + RZ) * 0.5f : (bF ? FZ : RZ);
		const float TargetZ = GroundZ + HalfHeight;
		if (Now2.Z > TargetZ + 25.f)
		{
			VerticalSpeed -= 980.f * DeltaSeconds;
			Now2.Z = FMath::Max(TargetZ, Now2.Z + VerticalSpeed * DeltaSeconds);
		}
		else
		{
			VerticalSpeed = 0.f;
			Now2.Z = FMath::FInterpTo(Now2.Z, TargetZ, DeltaSeconds, 16.f);
		}
		if (bF && bR)
		{
			Pitch = FMath::FInterpTo(Pitch, FMath::RadiansToDegrees(FMath::Atan2(FZ - RZ, WheelBase)), DeltaSeconds, 10.f);
		}
		SetActorLocation(Now2, false, nullptr, ETeleportType::TeleportPhysics);
	}
	SetActorRotation(YawRot);

	// Lean into turns, spin the wheels, turn the bars.
	Lean = FMath::FInterpTo(Lean, Steer * FMath::Clamp(FMath::Abs(Speed) / 1200.f, 0.f, 1.f) * 20.f, DeltaSeconds, 5.f);
	Visual->SetRelativeRotation(FRotator(Pitch, 0.f, Lean));
	WheelSpin = FMath::Fmod(WheelSpin - FMath::RadiansToDegrees(Speed * DeltaSeconds / WheelRadius), 360.f);
	RearWheel->SetRelativeRotation(FRotator(WheelSpin, 0.f, 0.f));
	FrontWheel->SetRelativeRotation(FRotator(WheelSpin, 0.f, 0.f));
	// Turn the bars about the (raked) steering axis.
	Steering->SetRelativeRotation(FQuat(FRotator(24.f, 0.f, 0.f)) * FQuat(FRotator(0.f, SteerAngle, 0.f)));

	// The camera settles behind the bike when the player isn't looking around.
	if (bDriven && LookTimer <= 0.f && FMath::Abs(Speed) > 250.f)
	{
		if (AController* C = GetController())
		{
			const FRotator Cur = C->GetControlRotation();
			const FRotator Goal(-14.f, Yaw, 0.f);
			C->SetControlRotation(FMath::RInterpTo(Cur, Goal, DeltaSeconds, 2.2f));
		}
	}
	if (EngineSound->IsPlaying())
	{
		EngineSound->SetVolumeMultiplier(0.15f + 0.6f * SpeedAlpha);
		EngineSound->SetPitchMultiplier(0.6f + 0.7f * SpeedAlpha);
	}
}

bool ATravellerBike::CheckBoundaries(const FVector& NewLocation)
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (!Story)
	{
		return true;
	}
	if (ARegionVolume* Region = Story->FindRegionAt(NewLocation))
	{
		if (!Story->IsRegionUnlocked(Region->RegionId))
		{
			const double Now = UIslandStorySubsystem::Now();
			if (Now - LastToast > 4.0)
			{
				LastToast = Now;
				Story->ShowToast(Story->GetRegionLockedMessage(Region->RegionId));
			}
			SetActorLocation(LastValidLocation, false, nullptr, ETeleportType::TeleportPhysics);
			return false;
		}
		if (Story->IsStoryRunning())
		{
			Story->DiscoverRegion(Region->RegionId);
		}
	}
	LastValidLocation = GetActorLocation();
	return true;
}

void ATravellerBike::ApplyRidePose(USkeletalMeshComponent* Mesh) const
{
	if (!Mesh)
	{
		return;
	}
	if (UAnimSequence* Ride = RideAnimation.IsValid() ? Cast<UAnimSequence>(RideAnimation.TryLoad()) : nullptr)
	{
		Mesh->PlayAnimation(Ride, true);
	}
}

void ATravellerBike::ApplyPillionPose(USkeletalMeshComponent* Mesh) const
{
	const FSoftObjectPath& Path = PillionAnimation.IsValid() ? PillionAnimation : RideAnimation;
	if (UAnimSequence* Pose = (Mesh && Path.IsValid()) ? Cast<UAnimSequence>(Path.TryLoad()) : nullptr)
	{
		Mesh->PlayAnimation(Pose, true);
	}
}

void ATravellerBike::SetRider(ATravellerCharacter* InRider)
{
	// Riders sit inside the bike's box: don't let their bodies block its sweeps.
	if (Rider.IsValid())
	{
		Collision->IgnoreActorWhenMoving(Rider.Get(), false);
	}
	if (InRider)
	{
		Collision->IgnoreActorWhenMoving(InRider, true);
	}
	Rider = InRider;
	Headlight->SetVisibility(InRider != nullptr);
	if (InRider)
	{
		Yaw = GetActorRotation().Yaw;
		LastValidLocation = GetActorLocation();
		EngineSound->Play();
	}
	else
	{
		EngineSound->Stop();
		Speed = 0.f;
	}
}

void ATravellerBike::SetPillion(APrincessCharacter* Princess)
{
	if (Pillion.IsValid())
	{
		Collision->IgnoreActorWhenMoving(Pillion.Get(), false);
	}
	if (Princess)
	{
		Collision->IgnoreActorWhenMoving(Princess, true);
	}
	Pillion = Princess;
}

FVector ATravellerBike::FindDismountSpot() const
{
	// Step off to the left, else the right, else behind.
	const FVector Right = GetActorRightVector();
	const FVector Candidates[] = { -Right * 110.f, Right * 110.f, -GetActorForwardVector() * 170.f };
	for (const FVector& Offset : Candidates)
	{
		const FVector P = GetActorLocation() + Offset;
		float Z;
		FVector N;
		if (TraceGround(P, Z, N) && N.Z > 0.7f && FMath::Abs(Z - (GetActorLocation().Z - 55.f)) < 80.f)
		{
			return FVector(P.X, P.Y, Z);
		}
	}
	return GetActorLocation() - Right * 110.f;
}

void ATravellerBike::TryDismount()
{
	UE_LOG(LogTemp, Display, TEXT("Bike dismount requested: rider %s speed %.0f"), *GetNameSafe(Rider.Get()), Speed);
	if (ATravellerCharacter* R = Rider.Get())
	{
		if (FMath::Abs(Speed) > 400.f)
		{
			if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
			{
				Story->ShowToast(LOCTEXT("SlowDown", "Slow down before getting off."));
			}
			return;
		}
		R->LeaveBike(FindDismountSpot());
	}
}

bool ATravellerBike::CanInteract(const ATravellerCharacter* Who) const
{
	return !Rider.IsValid() && Who && !Who->IsInBoat();
}

FText ATravellerBike::GetInteractPrompt() const
{
	return LOCTEXT("Ride", "Ride the motorbike");
}

void ATravellerBike::Interact(ATravellerCharacter* Who)
{
	if (Who)
	{
		Who->BoardBike(this);
	}
}


bool ATravellerBike::SummonTo(ATravellerCharacter* Who)
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	auto Say = [Story](const FText& Msg)
	{
		if (Story)
		{
			Story->ShowToast(Msg);
		}
	};
	if (!Who || Rider.IsValid())
	{
		return false;
	}
	if (Who->IsInBoat())
	{
		Say(LOCTEXT("SummonBoat", "You can't call the motorbike out to sea."));
		return false;
	}
	const FVector From = Who->GetActorLocation();
	if (FVector::Dist2D(From, GetActorLocation()) < 1500.f)
	{
		Say(LOCTEXT("SummonNear", "Your motorbike is right here."));
		return false;
	}
	const double Now = UIslandStorySubsystem::Now();
	if (Now - LastSummon < 8.0)
	{
		Say(LOCTEXT("SummonWait", "The motorbike is on its way. Give it a moment."));
		return false;
	}

	const float FeetZ = From.Z - Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float HalfHeight = Collision->GetUnscaledBoxExtent().Z;
	const FRotator Facing(0.f, Who->GetActorRotation().Yaw, 0.f);
	const FVector Fwd = Facing.Vector();
	const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	const FVector Offsets[] = { Right * 260.f + Fwd * 120.f, -Right * 260.f + Fwd * 120.f, Fwd * 380.f, Right * 380.f, -Right * 380.f,
		-Fwd * 320.f, Fwd * 650.f, Right * 600.f + Fwd * 300.f, -Right * 600.f + Fwd * 300.f, -Fwd * 600.f };
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BikeSummon), false, this);
	Params.AddIgnoredActor(Who);
	for (const FVector& Offset : Offsets)
	{
		const FVector P = From + Offset;
		float FZ = 0.f, RZ = 0.f, MZ = 0.f;
		FVector FN, RN, MN;
		if (!TraceGround(P + Fwd * WheelBase * 0.5f, FZ, FN) || !TraceGround(P - Fwd * WheelBase * 0.5f, RZ, RN) || !TraceGround(P, MZ, MN))
		{
			continue;
		}
		if (MN.Z < 0.85f || FMath::Abs(FZ - RZ) > 35.f || FMath::Abs(MZ - FeetZ) > 150.f
			|| IslandWater::GetWaterHeight(this, P) - MZ > 20.f)
		{
			continue;
		}
		const FVector Loc(P.X, P.Y, (FZ + RZ) * 0.5f + HalfHeight + 4.f);
		const FQuat Rot = Facing.Quaternion();
		if (GetWorld()->OverlapBlockingTestByChannel(Loc + FVector(0.f, 0.f, 10.f), Rot, Collision->GetCollisionObjectType(),
			FCollisionShape::MakeBox(Collision->GetUnscaledBoxExtent()), Params))
		{
			continue;
		}
		SetActorLocationAndRotation(Loc, Facing, false, nullptr, ETeleportType::TeleportPhysics);
		Yaw = Facing.Yaw;
		Speed = 0.f;
		VerticalSpeed = 0.f;
		Pitch = 0.f;
		LastValidLocation = Loc;
		LastSummon = Now;
		Say(LOCTEXT("Summoned", "Your motorbike is here."));
		UE_LOG(LogTemp, Display, TEXT("Bike summoned to %s"), *Loc.ToString());
		return true;
	}
	Say(LOCTEXT("SummonNoRoom", "There's no room for the motorbike here. Try somewhere flatter and more open."));
	return false;
}

#undef LOCTEXT_NAMESPACE
