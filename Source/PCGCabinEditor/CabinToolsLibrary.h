#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CabinToolsLibrary.generated.h"

class UStaticMesh;
class UAnimSequence;

/** One bone's bend in the generated lean animation: a rotation about a mesh-space axis at full lean. */
USTRUCT(BlueprintType)
struct FLeanBone
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lean") FName Bone;
	/** Mesh-space axis (the UE mannequin faces +Y, so X is the lateral axis). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lean") FVector Axis = FVector(1, 0, 0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lean") float Degrees = 0.f;
};

/** Editor helpers for the cabin: doorway cutting and the generated kiss animation. */
UCLASS()
class PCGCABINEDITOR_API UCabinToolsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/**
	 * Duplicates Source to DestPath (a full object path such as /Game/Cabin/SM_Glass_Door) and deletes every polygon
	 * whose centroid lies inside LocalBox (mesh space). Returns the new mesh; logs how many polygons were removed.
	 */
	UFUNCTION(BlueprintCallable, Category = "Island|Cabin")
	static UStaticMesh* CutHole(UStaticMesh* Source, const FString& DestPath, FBox LocalBox);

	/** Switches the mesh's collision to "use complex as simple" so characters collide with the real geometry. */
	UFUNCTION(BlueprintCallable, Category = "Island|Cabin")
	static bool UseComplexCollision(UStaticMesh* Mesh);

	/**
	 * Builds a new animation from Source (looped as the base pose): eases into the bends over InTime, holds for
	 * HoldTime and eases back over OutTime. PelvisOffset is added to the pelvis (mesh space) at full lean.
	 * Logs the mesh-space position of the "head" bone at full lean.
	 */
	UFUNCTION(BlueprintCallable, Category = "Island|Cabin")
	static UAnimSequence* MakeLeanAnimation(UAnimSequence* Source, const FString& DestPath, const TArray<FLeanBone>& Bends,
		FVector PelvisOffset, float InTime = 1.6f, float HoldTime = 2.4f, float OutTime = 1.4f);

	/** Mesh-space location of a bone at a time of an animation (for staging). */
	UFUNCTION(BlueprintCallable, Category = "Island|Cabin")
	static FVector GetBoneLocationAt(UAnimSequence* Anim, FName Bone, float Time);
};
