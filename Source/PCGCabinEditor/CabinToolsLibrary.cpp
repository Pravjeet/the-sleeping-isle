#include "CabinToolsLibrary.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorAssetLibrary.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogCabinTools, Log, All);

UStaticMesh* UCabinToolsLibrary::CutHole(UStaticMesh* Source, const FString& DestPath, FBox LocalBox)
{
	if (!Source)
	{
		return nullptr;
	}
	UStaticMesh* Mesh = Cast<UStaticMesh>(UEditorAssetLibrary::LoadAsset(DestPath));
	if (!Mesh)
	{
		Mesh = Cast<UStaticMesh>(UEditorAssetLibrary::DuplicateAsset(Source->GetPathName(), DestPath));
	}
	if (!Mesh)
	{
		UE_LOG(LogCabinTools, Error, TEXT("CutHole: could not duplicate %s to %s"), *Source->GetPathName(), *DestPath);
		return nullptr;
	}
	FMeshDescription* MD = Mesh->GetMeshDescription(0);
	if (!MD)
	{
		return nullptr;
	}
	Mesh->Modify();
	TVertexAttributesConstRef<FVector3f> Positions = MD->GetVertexPositions();
	TArray<FPolygonID> ToDelete;
	FBox Removed(ForceInit);
	for (const FPolygonID Poly : MD->Polygons().GetElementIDs())
	{
		FVector3f Sum = FVector3f::ZeroVector;
		TArray<FVertexID> Verts = MD->GetPolygonVertices(Poly);
		for (const FVertexID V : Verts)
		{
			Sum += Positions[V];
		}
		const FVector C = FVector(Sum / FMath::Max(1, Verts.Num()));
		if (LocalBox.IsInside(C))
		{
			ToDelete.Add(Poly);
			for (const FVertexID V : Verts)
			{
				Removed += FVector(Positions[V]);
			}
		}
	}
	const int32 Total = MD->Polygons().Num();
	for (const FPolygonID Poly : ToDelete)
	{
		MD->DeletePolygon(Poly);
	}
	Mesh->CommitMeshDescription(0);
	Mesh->Build(false);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	UEditorAssetLibrary::SaveLoadedAsset(Mesh, false);
	UE_LOG(LogCabinTools, Display, TEXT("CutHole %s: removed %d of %d polygons, removed bounds %s"),
		*Mesh->GetName(), ToDelete.Num(), Total, *Removed.ToString());
	return Mesh;
}

bool UCabinToolsLibrary::UseComplexCollision(UStaticMesh* Mesh)
{
	if (!Mesh)
	{
		return false;
	}
	UBodySetup* Body = Mesh->GetBodySetup();
	if (!Body)
	{
		Mesh->CreateBodySetup();
		Body = Mesh->GetBodySetup();
	}
	if (!Body)
	{
		return false;
	}
	if (Body->CollisionTraceFlag != CTF_UseComplexAsSimple)
	{
		Mesh->Modify();
		Body->Modify();
		Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
		Body->InvalidatePhysicsData();
		Body->CreatePhysicsMeshes();
		Mesh->PostEditChange();
		Mesh->MarkPackageDirty();
		UEditorAssetLibrary::SaveLoadedAsset(Mesh, false);
	}
	return true;
}

namespace CabinAnim
{
	/** Local transforms of every bone at a frame time: animated tracks where present, otherwise the reference pose. */
	void SamplePose(const IAnimationDataModel* Model, const FReferenceSkeleton& Ref, const FFrameTime& Time, TArray<FTransform>& OutLocal)
	{
		const TArray<FTransform>& RefPose = Ref.GetRefBonePose();
		OutLocal.SetNum(Ref.GetNum());
		for (int32 i = 0; i < Ref.GetNum(); ++i)
		{
			const FName Name = Ref.GetBoneName(i);
			OutLocal[i] = (Model && Model->IsValidBoneTrackName(Name))
				? Model->EvaluateBoneTrackTransform(Name, Time, EAnimInterpolationType::Linear)
				: RefPose[i];
		}
	}

	void ToComponent(const FReferenceSkeleton& Ref, const TArray<FTransform>& Local, TArray<FTransform>& OutCS)
	{
		OutCS.SetNum(Local.Num());
		for (int32 i = 0; i < Local.Num(); ++i)
		{
			const int32 Parent = Ref.GetParentIndex(i);
			OutCS[i] = Parent == INDEX_NONE ? Local[i] : Local[i] * OutCS[Parent];
		}
	}

	float Ease(float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
}

UAnimSequence* UCabinToolsLibrary::MakeLeanAnimation(UAnimSequence* Source, const FString& DestPath, const TArray<FLeanBone>& Bends,
	FVector PelvisOffset, float InTime, float HoldTime, float OutTime)
{
	if (!Source || !Source->GetSkeleton())
	{
		return nullptr;
	}
	USkeleton* Skeleton = Source->GetSkeleton();
	const FReferenceSkeleton& Ref = Skeleton->GetReferenceSkeleton();
	const IAnimationDataModel* SrcModel = Source->GetDataModel();
	const int32 SrcFrames = FMath::Max(1, SrcModel->GetNumberOfFrames());
	const FFrameRate SrcRate = SrcModel->GetFrameRate();

	FString PackageName = DestPath;
	FString AssetName = FPackageName::GetLongPackageAssetName(PackageName);
	if (PackageName.Contains(TEXT(".")))
	{
		PackageName.Split(TEXT("."), &PackageName, &AssetName);
	}
	// Replace an older version completely (re-creating in place would keep its old data model).
	if (UEditorAssetLibrary::DoesAssetExist(PackageName))
	{
		UEditorAssetLibrary::DeleteAsset(PackageName);
	}
	if (UObject* Existing = StaticFindObject(UAnimSequence::StaticClass(), nullptr, *(PackageName + TEXT(".") + AssetName)))
	{
		Existing->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
	}
	UPackage* Package = CreatePackage(*PackageName);
	UAnimSequence* Seq = NewObject<UAnimSequence>(Package, *AssetName, RF_Public | RF_Standalone | RF_Transactional);
	Seq->SetSkeleton(Skeleton);
	Seq->SetPreviewMesh(Source->GetPreviewMesh());

	const FFrameRate Rate(30, 1);
	const float Length = InTime + HoldTime + OutTime;
	const int32 NumFrames = FMath::Max(2, FMath::RoundToInt(Length * 30.f));

	// Indices of bent bones.
	TArray<int32> BendIndex;
	for (const FLeanBone& B : Bends)
	{
		BendIndex.Add(Ref.FindBoneIndex(B.Bone));
		if (BendIndex.Last() == INDEX_NONE)
		{
			UE_LOG(LogCabinTools, Warning, TEXT("MakeLeanAnimation: bone %s not found"), *B.Bone.ToString());
		}
	}
	const int32 Pelvis = Ref.FindBoneIndex(TEXT("pelvis"));
	const int32 Head = Ref.FindBoneIndex(TEXT("head"));

	TArray<TArray<FVector3f>> Pos;
	TArray<TArray<FQuat4f>> Rot;
	TArray<TArray<FVector3f>> Scl;
	Pos.SetNum(Ref.GetNum());
	Rot.SetNum(Ref.GetNum());
	Scl.SetNum(Ref.GetNum());

	FVector PeakHead = FVector::ZeroVector;
	TArray<FTransform> Local, CS;
	for (int32 F = 0; F <= NumFrames; ++F)
	{
		const float T = F / 30.f;
		float Alpha = 1.f;
		if (T < InTime)
		{
			Alpha = CabinAnim::Ease(T / InTime);
		}
		else if (T > InTime + HoldTime)
		{
			Alpha = 1.f - CabinAnim::Ease((T - InTime - HoldTime) / FMath::Max(OutTime, 0.01f));
		}
		// Loop the source animation underneath.
		const double SrcSeconds = FMath::Fmod((double)T, SrcRate.AsSeconds(SrcFrames));
		CabinAnim::SamplePose(SrcModel, Ref, SrcRate.AsFrameTime(SrcSeconds), Local);
		CabinAnim::ToComponent(Ref, Local, CS);

		for (int32 k = 0; k < Bends.Num(); ++k)
		{
			const int32 Bone = BendIndex[k];
			if (Bone == INDEX_NONE)
			{
				continue;
			}
			const int32 Parent = Ref.GetParentIndex(Bone);
			const FQuat ParentRot = Parent == INDEX_NONE ? FQuat::Identity : CS[Parent].GetRotation();
			const FQuat Delta(Bends[k].Axis.GetSafeNormal(), FMath::DegreesToRadians(Bends[k].Degrees * Alpha));
			// Rotation about a mesh-space axis, expressed in the parent's frame.
			const FQuat LocalDelta = ParentRot.Inverse() * Delta * ParentRot;
			Local[Bone].SetRotation((LocalDelta * Local[Bone].GetRotation()).GetNormalized());
		}
		if (Pelvis != INDEX_NONE)
		{
			const int32 Parent = Ref.GetParentIndex(Pelvis);
			const FTransform ParentCS = Parent == INDEX_NONE ? FTransform::Identity : CS[Parent];
			Local[Pelvis].AddToTranslation(ParentCS.InverseTransformVectorNoScale(PelvisOffset * Alpha));
		}
		if (Head != INDEX_NONE && FMath::IsNearlyEqual(Alpha, 1.f) && PeakHead.IsZero())
		{
			TArray<FTransform> CSBent;
			CabinAnim::ToComponent(Ref, Local, CSBent);
			PeakHead = CSBent[Head].GetLocation();
		}
		for (int32 i = 0; i < Ref.GetNum(); ++i)
		{
			Pos[i].Add(FVector3f(Local[i].GetLocation()));
			Rot[i].Add(FQuat4f(Local[i].GetRotation()));
			Scl[i].Add(FVector3f(Local[i].GetScale3D()));
		}
	}

	IAnimationDataController& Ctrl = Seq->GetController();
	Ctrl.InitializeModel();
	Ctrl.OpenBracket(NSLOCTEXT("Cabin", "MakeLean", "Generate lean animation"), false);
	Ctrl.SetFrameRate(Rate, false);
	Ctrl.SetNumberOfFrames(FFrameNumber(NumFrames), false);
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const FName Name = Ref.GetBoneName(i);
		Ctrl.AddBoneCurve(Name, false);
		Ctrl.SetBoneTrackKeys(Name, Pos[i], Rot[i], Scl[i], false);
	}
	Ctrl.NotifyPopulated();
	Ctrl.CloseBracket(false);

	FAssetRegistryModule::AssetCreated(Seq);
	Seq->PostEditChange();
	Package->MarkPackageDirty();
	UEditorAssetLibrary::SaveLoadedAsset(Seq, false);
	UE_LOG(LogCabinTools, Display, TEXT("MakeLeanAnimation %s: %d frames, head at full lean (mesh space) %s"),
		*Seq->GetPathName(), NumFrames, *PeakHead.ToString());
	return Seq;
}

FVector UCabinToolsLibrary::GetBoneLocationAt(UAnimSequence* Anim, FName Bone, float Time)
{
	if (!Anim || !Anim->GetSkeleton())
	{
		return FVector::ZeroVector;
	}
	const FReferenceSkeleton& Ref = Anim->GetSkeleton()->GetReferenceSkeleton();
	const int32 Index = Ref.FindBoneIndex(Bone);
	if (Index == INDEX_NONE)
	{
		return FVector::ZeroVector;
	}
	const IAnimationDataModel* Model = Anim->GetDataModel();
	TArray<FTransform> Local, CS;
	CabinAnim::SamplePose(Model, Ref, Model->GetFrameRate().AsFrameTime(Time), Local);
	CabinAnim::ToComponent(Ref, Local, CS);
	return CS[Index].GetLocation();
}
