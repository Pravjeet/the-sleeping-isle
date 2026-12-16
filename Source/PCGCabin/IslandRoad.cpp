#include "IslandRoad.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

AIslandRoad::AIslandRoad()
{
	PrimaryActorTick.bCanEverTick = false;
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	Spline->SetMobility(EComponentMobility::Static);
	RootComponent = Spline;
}

void AIslandRoad::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build(true);
}

void AIslandRoad::BeginPlay()
{
	Super::BeginPlay();
	TArray<USplineMeshComponent*> Existing;
	GetComponents(Existing);
	if (Existing.Num() == 0)
	{
		Build(false);
	}
}

void AIslandRoad::Build(bool bConstruction)
{
	if (!Mesh || Points.Num() < 2)
	{
		return;
	}
	Spline->ClearSplinePoints(false);
	for (const FVector& P : Points)
	{
		Spline->AddSplinePoint(P, ESplineCoordinateSpace::World, false);
	}
	Spline->UpdateSpline();

	const FBoxSphereBounds MB = Mesh->GetBounds();
	const float MeshWidth = FMath::Max(1.f, MB.BoxExtent.Y * 2.f);
	const float ScaleY = Width / MeshWidth;
	const int32 Num = Spline->GetNumberOfSplinePoints() - 1;
	for (int32 i = 0; i < Num; ++i)
	{
		USplineMeshComponent* Seg = NewObject<USplineMeshComponent>(this, NAME_None, RF_Transactional);
		if (bConstruction)
		{
			Seg->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		}
		Seg->SetMobility(EComponentMobility::Static);
		Seg->SetStaticMesh(Mesh);
		if (Material)
		{
			Seg->SetMaterial(0, Material);
		}
		Seg->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Seg->SetCanEverAffectNavigation(false);
		Seg->SetCastShadow(false);
		Seg->bReceivesDecals = false;
		Seg->LDMaxDrawDistance = CullDistance;
		Seg->SetupAttachment(Spline);
		Seg->SetForwardAxis(ESplineMeshAxis::X, false);
		FVector P0, T0, P1, T1;
		Spline->GetLocationAndTangentAtSplinePoint(i, P0, T0, ESplineCoordinateSpace::Local);
		Spline->GetLocationAndTangentAtSplinePoint(i + 1, P1, T1, ESplineCoordinateSpace::Local);
		Seg->SetStartAndEnd(P0, T0, P1, T1, false);
		Seg->SetStartScale(FVector2D(ScaleY, 1.f), false);
		Seg->SetEndScale(FVector2D(ScaleY, 1.f), false);
		Seg->SetStartRoll(FMath::DegreesToRadians(Rolls.IsValidIndex(i) ? Rolls[i] : 0.f), false);
		Seg->SetEndRoll(FMath::DegreesToRadians(Rolls.IsValidIndex(i + 1) ? Rolls[i + 1] : 0.f), false);
		Seg->RegisterComponent();
		Seg->UpdateMesh();
		if (!bConstruction)
		{
			AddInstanceComponent(Seg);
		}
	}
}
