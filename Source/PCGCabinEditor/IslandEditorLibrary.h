#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IslandEditorLibrary.generated.h"

class ALandscape;
class ALandscapeProxy;
class UMaterialInterface;
class UStaticMesh;

/**
 * Editor-only helpers used by Tools/Python/build_island.py.
 * Generates the 2 km island of Hollowmere around the original cabin landscape.
 * Layout (metres, +X north, +Y east): cove/pier south, lighthouse south-east, woods north-east,
 * grotto north (cliffs, sea access only), highlands west, cabin glade in the centre.
 */
UCLASS()
class PCGCABINEDITOR_API UIslandEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Procedural island height in world cm (before blending with the original cabin landscape). */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static float GetProceduralHeight(float WorldX, float WorldY, float SeaLevel);

	/** Distance (cm) from the island centre to the coastline along a world direction angle (degrees, 0 = north/+X). */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static float GetCoastRadius(float AngleDegrees);

	/** Points along the coast, pushed OffsetCm out to sea. Used for the ocean spline. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static TArray<FVector> GetCoastline(int32 NumPoints, float OffsetCm, float Z);

	/**
	 * Creates the island landscape (2017x2017 verts at 1 m) centred on the origin.
	 * Heights inside the original landscape's footprint are copied from SourceLandscape and blended outward.
	 */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static ALandscape* GenerateIslandLandscape(ALandscapeProxy* SourceLandscape, UMaterialInterface* Material, float SeaLevel, int32 ComponentsPerSide = 16);

	/** Height of the landscape at a world XY (cm). Returns Fallback if nothing is there. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static float SampleLandscapeHeight(ALandscapeProxy* Landscape, float WorldX, float WorldY, float Fallback);

	/** Merges the actors' static mesh components into one new static mesh asset (pivot at the world origin, collision kept, Nanite on). Returns the mesh or null. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static UStaticMesh* MergeActorsToMesh(const TArray<AActor*>& Actors, const FString& PackageName, bool bNanite = true);

	/**
	 * Copies the actors (and foliage) of another map into the open level, moved by Xform. Classes named in SkipClasses
	 * (sky, fog, lights that would fight the island lighting...) are left out. Lights keep their look but lose shadows.
	 * Returns the number of actors created; their labels get LabelPrefix and they go into Folder.
	 */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static int32 ImportLevelActors(const FString& SourceMap, const FTransform& Xform, const TArray<FString>& SkipClasses, const FString& LabelPrefix, const FString& Folder);

	/**
	 * Blends the landscape toward target heights given on a regular grid (row-major, NX columns along world Y, NY rows along world X):
	 * new = lerp(old, TargetZ, Alpha). Cells with Alpha <= 0 are left alone. Returns the number of vertices changed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static int32 ApplyHeightGrid(ALandscapeProxy* Landscape, float OriginX, float OriginY, float Cell, int32 NX, int32 NY, const TArray<float>& TargetZ, const TArray<float>& Alpha);

	/** Adds foliage instances of Mesh to the open level (one foliage type per mesh, culled between CullStart and CullEnd cm). */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static int32 AddFoliage(UStaticMesh* Mesh, const TArray<FTransform>& Instances, float CullStart, float CullEnd, bool bCollision);

	/** Removes every foliage instance in the open level whose mesh is in Meshes (all of them when Meshes is empty) and that lies inside the XY box. */
	UFUNCTION(BlueprintCallable, Category = "Island")
	static int32 RemoveFoliage(const TArray<UStaticMesh*>& Meshes, FVector2D BoxMin, FVector2D BoxMax);
};
