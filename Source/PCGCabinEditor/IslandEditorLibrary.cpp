#include "IslandEditorLibrary.h"
#include "Landscape.h"
#include "LandscapeProxy.h"
#include "LandscapeInfo.h"
#include "LandscapeEdit.h"
#include "Materials/MaterialInterface.h"
#include "ActorEditorUtils.h"
#include "Editor.h"
#include "IMeshMergeUtilities.h"
#include "MeshMergeModule.h"
#include "MeshMerge/MeshMergingSettings.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Modules/ModuleManager.h"
#include "InstancedFoliageActor.h"
#include "InstancedFoliage.h"
#include "FoliageType.h"
#include "FoliageType_InstancedStaticMesh.h"
#include "LandscapeEdit.h"
#include "LandscapeDataAccess.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "Components/LightComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/Brush.h"
#include "Engine/LevelScriptActor.h"
#include "Misc/PackageName.h"

namespace IslandGen
{
	// Feature positions, metres.
	const FVector2D Lighthouse(-430.f, 520.f);
	const FVector2D Highlands(120.f, -440.f);
	const FVector2D Grotto(650.f, -80.f);
	const float OldHalfSize = 124.f;

	float AngDiff(float A, float B)
	{
		return FMath::Abs(FMath::FindDeltaAngleRadians(A, B));
	}
	float Gauss(float X, float Sigma)
	{
		return FMath::Exp(-(X * X) / (2.f * Sigma * Sigma));
	}
	float Smooth(float Edge0, float Edge1, float X)
	{
		const float T = FMath::Clamp((X - Edge0) / (Edge1 - Edge0), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
	float Fbm(float X, float Y, int32 Octaves, float Freq)
	{
		float Sum = 0.f, Amp = 1.f, Norm = 0.f;
		for (int32 i = 0; i < Octaves; ++i)
		{
			Sum += FMath::PerlinNoise2D(FVector2D(X * Freq + 17.3f * i, Y * Freq - 9.1f * i)) * Amp;
			Norm += Amp;
			Amp *= 0.5f;
			Freq *= 2.03f;
		}
		return Sum / Norm;
	}
	/** Coast radius in metres for angle theta (radians, atan2(Y, X)). */
	float CoastRadius(float Theta)
	{
		float R = 640.f
			+ 55.f * FMath::Sin(3.f * Theta + 0.7f)
			+ 35.f * FMath::Sin(5.f * Theta + 2.1f)
			+ 18.f * FMath::Sin(9.f * Theta + 4.0f);
		R += 150.f * Gauss(AngDiff(Theta, FMath::Atan2(Lighthouse.Y, Lighthouse.X)), 0.16f);  // lighthouse headland
		R -= 85.f * Gauss(AngDiff(Theta, PI), 0.14f);                                           // Driftwood Cove
		R -= 45.f * Gauss(AngDiff(Theta, FMath::Atan2(Grotto.Y, Grotto.X)), 0.05f);             // grotto inlet
		return R;
	}
	/** Height in metres relative to world zero. */
	float Height(float X, float Y, float SeaM)
	{
		const float Theta = FMath::Atan2(Y, X);
		const float R = FMath::Sqrt(X * X + Y * Y);
		const float Coast = CoastRadius(Theta);
		const float D = Coast - R; // >0 inland
		const float Noise = Fbm(X, Y, 5, 1.f / 220.f);

		if (D < 0.f)
		{
			return SeaM - 1.5f - 26.f * Smooth(0.f, 240.f, -D) + Noise * 1.5f;
		}

		float H = SeaM - 1.2f + 3.6f * Smooth(0.f, 35.f, D);              // beach
		const float Inland = Smooth(25.f, 260.f, D);
		H += Inland * (5.f + 12.f * Noise + 4.f * Fbm(X, Y, 3, 1.f / 60.f));

		// Highlands ridge (west)
		const float HD = FVector2D::Distance(FVector2D(X, Y), Highlands);
		H += 30.f * Gauss(HD, 150.f) * Inland;
		// Lighthouse cliff
		const float LD = FVector2D::Distance(FVector2D(X, Y), Lighthouse);
		const float LighthouseZone = Gauss(AngDiff(Theta, FMath::Atan2(Lighthouse.Y, Lighthouse.X)), 0.2f);
		H += LighthouseZone * 20.f * Smooth(0.f, 25.f, D) + 8.f * Gauss(LD, 70.f);
		// Northern cliffs with a small landing notch for the grotto
		const float North = Smooth(0.75f, 0.3f, AngDiff(Theta, 0.f));
		const float Notch = Gauss(AngDiff(Theta, FMath::Atan2(Grotto.Y, Grotto.X)), 0.05f);
		H += North * (1.f - Notch) * 16.f * Smooth(0.f, 18.f, D);
		return H;
	}
}

float UIslandEditorLibrary::GetProceduralHeight(float WorldX, float WorldY, float SeaLevel)
{
	return IslandGen::Height(WorldX / 100.f, WorldY / 100.f, SeaLevel / 100.f) * 100.f;
}

float UIslandEditorLibrary::GetCoastRadius(float AngleDegrees)
{
	return IslandGen::CoastRadius(FMath::DegreesToRadians(AngleDegrees)) * 100.f;
}

TArray<FVector> UIslandEditorLibrary::GetCoastline(int32 NumPoints, float OffsetCm, float Z)
{
	TArray<FVector> Points;
	NumPoints = FMath::Max(8, NumPoints);
	for (int32 i = 0; i < NumPoints; ++i)
	{
		const float Theta = 2.f * PI * i / NumPoints;
		const float R = IslandGen::CoastRadius(Theta) * 100.f + OffsetCm;
		Points.Add(FVector(FMath::Cos(Theta) * R, FMath::Sin(Theta) * R, Z));
	}
	return Points;
}

float UIslandEditorLibrary::SampleLandscapeHeight(ALandscapeProxy* Landscape, float WorldX, float WorldY, float Fallback)
{
	if (!Landscape)
	{
		return Fallback;
	}
	TOptional<float> H = Landscape->GetHeightAtLocation(FVector(WorldX, WorldY, 0.f), EHeightfieldSource::Editor);
	if (!H.IsSet())
	{
		H = Landscape->GetHeightAtLocation(FVector(WorldX, WorldY, 0.f), EHeightfieldSource::Complex);
	}
	return H.IsSet() ? H.GetValue() : Fallback;
}

ALandscape* UIslandEditorLibrary::GenerateIslandLandscape(ALandscapeProxy* SourceLandscape, UMaterialInterface* Material, float SeaLevel, int32 ComponentsPerSide)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	const int32 QuadsPerSection = 63;
	const int32 SectionsPerComponent = 2;
	const int32 QuadsPerComponent = QuadsPerSection * SectionsPerComponent;
	const int32 Size = ComponentsPerSide * QuadsPerComponent + 1; // 2017 for 16 components
	const float Spacing = 100.f;
	const float Half = (Size - 1) * Spacing * 0.5f;
	const FVector Origin(-Half, -Half, 0.f);

	// Read the original landscape heights (world Z, cm).
	TArray<float> OldHeights;
	int32 OldSize = 0;
	FVector OldOrigin = FVector::ZeroVector;
	float OldSpacing = 100.f;
	if (SourceLandscape)
	{
		if (ULandscapeInfo* Info = SourceLandscape->GetLandscapeInfo())
		{
			int32 MinX, MinY, MaxX, MaxY;
			if (Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
			{
				OldSize = MaxX - MinX + 1;
				const int32 OldSizeY = MaxY - MinY + 1;
				TArray<uint16> Raw;
				Raw.SetNumZeroed(OldSize * OldSizeY);
				FLandscapeEditDataInterface Edit(Info);
				Edit.GetHeightDataFast(MinX, MinY, MaxX, MaxY, Raw.GetData(), 0);
				const FTransform T = SourceLandscape->GetActorTransform();
				OldSpacing = (float)T.GetScale3D().X;
				OldOrigin = T.TransformPosition(FVector(MinX, MinY, 0.f));
				OldOrigin.Z = T.GetLocation().Z;
				const float ZScale = (float)T.GetScale3D().Z;
				OldHeights.SetNum(Raw.Num());
				for (int32 i = 0; i < Raw.Num(); ++i)
				{
					OldHeights[i] = (float)OldOrigin.Z + ((float)Raw[i] - 32768.f) / 128.f * ZScale;
				}
				if (OldSizeY != OldSize)
				{
					OldHeights.Reset();
				}
			}
		}
	}
	auto SampleOld = [&](float WX, float WY) -> float
	{
		const float FX = FMath::Clamp((WX - (float)OldOrigin.X) / OldSpacing, 0.f, (float)(OldSize - 1));
		const float FY = FMath::Clamp((WY - (float)OldOrigin.Y) / OldSpacing, 0.f, (float)(OldSize - 1));
		const int32 X0 = FMath::FloorToInt(FX), Y0 = FMath::FloorToInt(FY);
		const int32 X1 = FMath::Min(X0 + 1, OldSize - 1), Y1 = FMath::Min(Y0 + 1, OldSize - 1);
		const float AX = FX - X0, AY = FY - Y0;
		const float H00 = OldHeights[Y0 * OldSize + X0], H10 = OldHeights[Y0 * OldSize + X1];
		const float H01 = OldHeights[Y1 * OldSize + X0], H11 = OldHeights[Y1 * OldSize + X1];
		return FMath::Lerp(FMath::Lerp(H00, H10, AX), FMath::Lerp(H01, H11, AX), AY);
	};
	const FVector2D GladeCenter(500.f, -447.f);  // the cabin
	const float GladeHeight = OldHeights.Num() > 0 ? SampleOld(GladeCenter.X, GladeCenter.Y) : 0.f;

	TArray<uint16> Heights;
	Heights.SetNumUninitialized(Size * Size);
	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const float WX = (float)Origin.X + X * Spacing;
			const float WY = (float)Origin.Y + Y * Spacing;
			float H = GetProceduralHeight(WX, WY, SeaLevel);
			if (OldHeights.Num() > 0)
			{
				// The original map is a flat floor ringed by a steep 15 m rim; copying it whole leaves cliffs.
				// Keep only a flat glade at the cabin's original ground height and ease into the island.
				const float D = FVector2D::Distance(FVector2D(WX, WY), GladeCenter);
				const float W = IslandGen::Smooth(6000.f, 14000.f, D);
				H = FMath::Lerp(GladeHeight, H, W);
			}
			Heights[Y * Size + X] = (uint16)FMath::Clamp(FMath::RoundToInt(32768.f + H * 128.f / 100.f), 0, 65535);
		}
	}

	ALandscape* Landscape = World->SpawnActor<ALandscape>(Origin, FRotator::ZeroRotator);
	Landscape->bCanHaveLayersContent = false;
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(FVector(Spacing, Spacing, 100.f));
	Landscape->StaticLightingLOD = 1;

	TMap<FGuid, TArray<uint16>> HeightDataPerLayers;
	HeightDataPerLayers.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayerDataPerLayers;
	MaterialLayerDataPerLayers.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	Landscape->Import(FGuid::NewGuid(), 0, 0, Size - 1, Size - 1, SectionsPerComponent, QuadsPerSection, HeightDataPerLayers, TEXT(""), MaterialLayerDataPerLayers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	if (ULandscapeInfo* Info = Landscape->GetLandscapeInfo())
	{
		Info->UpdateLayerInfoMap(Landscape);
	}
	Landscape->SetActorLabel(TEXT("Hollowmere_Island"));
	Landscape->PostEditChange();
	return Landscape;
}

UStaticMesh* UIslandEditorLibrary::MergeActorsToMesh(const TArray<AActor*>& Actors, const FString& PackageName, bool bNanite)
{
	TArray<UPrimitiveComponent*> Components;
	UWorld* World = nullptr;
	for (AActor* Actor : Actors)
	{
		if (!Actor)
		{
			continue;
		}
		World = Actor->GetWorld();
		TArray<UStaticMeshComponent*> Comps;
		Actor->GetComponents(Comps);
		for (UStaticMeshComponent* C : Comps)
		{
			if (C && C->GetStaticMesh())
			{
				Components.Add(C);
			}
		}
	}
	if (Components.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("MergeActorsToMesh: nothing to merge for %s"), *PackageName);
		return nullptr;
	}
	FMeshMergingSettings Settings;
	Settings.bPivotPointAtZero = true;
	Settings.bMergePhysicsData = true;
	Settings.bMergeMaterials = false;
	Settings.bGenerateLightMapUV = false;
	Settings.LODSelectionType = EMeshLODSelectionType::SpecificLOD;
	Settings.SpecificLOD = 0;
	Settings.bIncludeImposters = false;

	const IMeshMergeUtilities& Utils = FModuleManager::Get().LoadModuleChecked<IMeshMergeModule>("MeshMergeUtilities").GetUtilities();
	TArray<UObject*> Assets;
	FVector Where = FVector::ZeroVector;
	Utils.MergeComponentsToStaticMesh(Components, World, Settings, nullptr, nullptr, PackageName, Assets, Where, TNumericLimits<float>::Max(), true);
	UStaticMesh* Mesh = nullptr;
	for (UObject* O : Assets)
	{
		if (UStaticMesh* SM = Cast<UStaticMesh>(O))
		{
			Mesh = SM;
		}
	}
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("MergeActorsToMesh: merge produced no mesh for %s (%d components)"), *PackageName, Components.Num());
		return nullptr;
	}
	if (bNanite)
	{
		Mesh->Modify();
		Mesh->NaniteSettings.bEnabled = true;
		Mesh->Build(true);
		Mesh->PostEditChange();
	}
	Mesh->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("MergeActorsToMesh: %s from %d components"), *Mesh->GetPathName(), Components.Num());
	return Mesh;
}

// ---------------------------------------------------------------------------------------------------------------
int32 UIslandEditorLibrary::ImportLevelActors(const FString& SourceMap, const FTransform& Xform, const TArray<FString>& SkipClasses, const FString& LabelPrefix, const FString& Folder)
{
	UWorld* Dest = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	FString Path = SourceMap;
	if (!Path.Contains(TEXT(".")))
	{
		Path += TEXT(".") + FPackageName::GetShortName(SourceMap);
	}
	UWorld* Src = LoadObject<UWorld>(nullptr, *Path);
	if (!Dest || !Src || !Src->PersistentLevel)
	{
		UE_LOG(LogTemp, Warning, TEXT("ImportLevelActors: cannot load %s"), *Path);
		return 0;
	}
	int32 Count = 0;
	for (AActor* A : Src->PersistentLevel->Actors)
	{
		if (!A || A->IsA<AWorldSettings>() || A->IsA<ABrush>() || A->IsA<AInstancedFoliageActor>() || A->IsA<ALevelScriptActor>()
			|| A->GetClass()->GetOutermost() == Src->GetOutermost())
		{
			continue;
		}
		const FString ClassName = A->GetClass()->GetName();
		if (SkipClasses.Contains(ClassName))
		{
			continue;
		}
		USceneComponent* Root = A->GetRootComponent();
		if (!Root)
		{
			continue;
		}
		// the source world is not initialised, so read the stored (relative) transform of the root
		const FTransform T = Root->GetRelativeTransform() * Xform;
		FActorSpawnParameters P;
		P.Template = A;
		P.OverrideLevel = Dest->PersistentLevel;
		P.bNoFail = true;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* N = Dest->SpawnActor(A->GetClass(), &T, P);
		if (!N)
		{
			continue;
		}
		N->SetActorTransform(T);
		N->SetActorLabel(LabelPrefix + A->GetActorLabel());
		N->SetFolderPath(FName(*Folder));
		TArray<ULightComponent*> Lights;
		N->GetComponents(Lights);
		for (ULightComponent* L : Lights)
		{
			L->SetMobility(EComponentMobility::Movable);
			L->SetCastShadows(false);
		}
		++Count;
	}

	// Foliage: same types, instances moved by Xform.
	for (AActor* A : Src->PersistentLevel->Actors)
	{
		AInstancedFoliageActor* SrcIFA = Cast<AInstancedFoliageActor>(A);
		if (!SrcIFA)
		{
			continue;
		}
		AInstancedFoliageActor* DstIFA = AInstancedFoliageActor::GetInstancedFoliageActorForLevel(Dest->PersistentLevel, true);
		int32 NumFoliage = 0;
		SrcIFA->ForEachFoliageInfo([&](UFoliageType* Type, FFoliageInfo& Info)
		{
			FFoliageInfo* DstInfo = nullptr;
			const UFoliageType* DstType = DstIFA->AddFoliageType(Type, &DstInfo);
			if (!DstInfo || !DstType)
			{
				return true;
			}
			TArray<FFoliageInstance> Moved;
			Moved.Reserve(Info.Instances.Num());
			for (const FFoliageInstance& I : Info.Instances)
			{
				FFoliageInstance M = I;
				const FTransform IT(I.Rotation, I.Location, FVector(I.DrawScale3D));
				const FTransform W = IT * Xform;
				M.Location = W.GetLocation();
				M.Rotation = W.Rotator();
				M.BaseId = FFoliageInstanceBaseCache::InvalidBaseId;
				M.BaseComponent = nullptr;
				Moved.Add(M);
			}
			TArray<const FFoliageInstance*> Ptrs;
			for (const FFoliageInstance& M : Moved)
			{
				Ptrs.Add(&M);
			}
			DstInfo->AddInstances(DstType, Ptrs);
			DstInfo->Refresh(false, true);
			NumFoliage += Moved.Num();
			return true;
		});
		UE_LOG(LogTemp, Display, TEXT("ImportLevelActors: %d foliage instances"), NumFoliage);
	}
	Dest->PersistentLevel->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("ImportLevelActors: %d actors from %s"), Count, *Path);
	return Count;
}

int32 UIslandEditorLibrary::ApplyHeightGrid(ALandscapeProxy* Landscape, float OriginX, float OriginY, float Cell, int32 NX, int32 NY, const TArray<float>& TargetZ, const TArray<float>& Alpha)
{
	if (!Landscape || NX < 2 || NY < 2 || TargetZ.Num() != NX * NY || Alpha.Num() != NX * NY)
	{
		UE_LOG(LogTemp, Warning, TEXT("ApplyHeightGrid: bad input"));
		return 0;
	}
	ULandscapeInfo* Info = Landscape->GetLandscapeInfo();
	if (!Info)
	{
		return 0;
	}
	int32 MinX, MinY, MaxX, MaxY;
	if (!Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
	{
		return 0;
	}
	const int32 W = MaxX - MinX + 1;
	const int32 H = MaxY - MinY + 1;
	TArray<uint16> Data;
	Data.SetNumZeroed(W * H);
	FLandscapeEditDataInterface Edit(Info);
	Edit.GetHeightDataFast(MinX, MinY, MaxX, MaxY, Data.GetData(), 0);

	const FTransform LT = Landscape->GetActorTransform();
	const float ZScale = LT.GetScale3D().Z;
	const float ZBase = LT.GetLocation().Z;
	int32 Changed = 0;
	auto Sample = [&](const TArray<float>& Grid, float GX, float GY)
	{
		const int32 X0 = FMath::Clamp(FMath::FloorToInt(GX), 0, NX - 2);
		const int32 Y0 = FMath::Clamp(FMath::FloorToInt(GY), 0, NY - 2);
		const float FX = FMath::Clamp(GX - X0, 0.f, 1.f);
		const float FY = FMath::Clamp(GY - Y0, 0.f, 1.f);
		const float A = FMath::Lerp(Grid[Y0 * NX + X0], Grid[Y0 * NX + X0 + 1], FX);
		const float B = FMath::Lerp(Grid[(Y0 + 1) * NX + X0], Grid[(Y0 + 1) * NX + X0 + 1], FX);
		return FMath::Lerp(A, B, FY);
	};
	for (int32 y = 0; y < H; ++y)
	{
		for (int32 x = 0; x < W; ++x)
		{
			const FVector WP = LT.TransformPosition(FVector(MinX + x, MinY + y, 0.f));
			// grid columns run along world Y, rows along world X
			const float GX = (WP.Y - OriginY) / Cell;
			const float GY = (WP.X - OriginX) / Cell;
			if (GX < 0.f || GY < 0.f || GX > NX - 1 || GY > NY - 1)
			{
				continue;
			}
			const float Al = FMath::Clamp(Sample(Alpha, GX, GY), 0.f, 1.f);
			if (Al <= 0.001f)
			{
				continue;
			}
			uint16& V = Data[y * W + x];
			const float OldZ = ZBase + LandscapeDataAccess::GetLocalHeight(V) * ZScale;
			const float NewZ = FMath::Lerp(OldZ, Sample(TargetZ, GX, GY), Al);
			V = LandscapeDataAccess::GetTexHeight((NewZ - ZBase) / ZScale);
			++Changed;
		}
	}
	Edit.SetHeightData(MinX, MinY, MaxX, MaxY, Data.GetData(), 0, true);
	Edit.Flush();
	Landscape->MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("ApplyHeightGrid: %d vertices changed"), Changed);
	return Changed;
}

int32 UIslandEditorLibrary::AddFoliage(UStaticMesh* Mesh, const TArray<FTransform>& Instances, float CullStart, float CullEnd, bool bCollision)
{
	UWorld* Dest = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!Dest || !Mesh || Instances.Num() == 0)
	{
		return 0;
	}
	AInstancedFoliageActor* IFA = AInstancedFoliageActor::GetInstancedFoliageActorForLevel(Dest->PersistentLevel, true);
	UFoliageType* Type = nullptr;
	FFoliageInfo* Info = nullptr;
	for (auto& Pair : IFA->GetAllInstancesFoliageType())
	{
		UFoliageType_InstancedStaticMesh* ISMType = Cast<UFoliageType_InstancedStaticMesh>(Pair.Key);
		if (ISMType && ISMType->GetStaticMesh() == Mesh)
		{
			Type = Pair.Key;
			Info = Pair.Value;
			break;
		}
	}
	if (!Info)
	{
		Info = IFA->AddMesh(Mesh, &Type);
	}
	if (!Info || !Type)
	{
		return 0;
	}
	Type->CullDistance.Min = FMath::RoundToInt(CullStart);
	Type->CullDistance.Max = FMath::RoundToInt(CullEnd);
	Type->CastShadow = true;
	Type->bCastDynamicShadow = true;
	Type->BodyInstance.SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	TArray<FFoliageInstance> New;
	New.Reserve(Instances.Num());
	for (const FTransform& T : Instances)
	{
		FFoliageInstance I;
		I.Location = T.GetLocation();
		I.Rotation = T.Rotator();
		I.DrawScale3D = FVector3f(T.GetScale3D());
		New.Add(I);
	}
	TArray<const FFoliageInstance*> Ptrs;
	for (const FFoliageInstance& I : New)
	{
		Ptrs.Add(&I);
	}
	Info->AddInstances(Type, Ptrs);
	Info->Refresh(false, true);
	IFA->MarkPackageDirty();
	return New.Num();
}

int32 UIslandEditorLibrary::RemoveFoliage(const TArray<UStaticMesh*>& Meshes, FVector2D BoxMin, FVector2D BoxMax)
{
	UWorld* Dest = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!Dest)
	{
		return 0;
	}
	AInstancedFoliageActor* IFA = AInstancedFoliageActor::GetInstancedFoliageActorForLevel(Dest->PersistentLevel, false);
	if (!IFA)
	{
		return 0;
	}
	int32 Removed = 0;
	for (auto& Pair : IFA->GetAllInstancesFoliageType())
	{
		UFoliageType_InstancedStaticMesh* ISMType = Cast<UFoliageType_InstancedStaticMesh>(Pair.Key);
		if (Meshes.Num() > 0 && (!ISMType || !Meshes.Contains(ISMType->GetStaticMesh())))
		{
			continue;
		}
		FFoliageInfo* Info = Pair.Value;
		TArray<int32> Doomed;
		for (int32 i = 0; i < Info->Instances.Num(); ++i)
		{
			const FVector& L = Info->Instances[i].Location;
			if (L.X >= BoxMin.X && L.X <= BoxMax.X && L.Y >= BoxMin.Y && L.Y <= BoxMax.Y)
			{
				Doomed.Add(i);
			}
		}
		if (Doomed.Num())
		{
			Info->RemoveInstances(Doomed, true);
			Removed += Doomed.Num();
		}
	}
	IFA->MarkPackageDirty();
	return Removed;
}
