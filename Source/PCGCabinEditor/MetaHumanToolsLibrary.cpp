#include "MetaHumanToolsLibrary.h"

#include "MetaHumanCharacter.h"
#include "MetaHumanCharacterEditorSubsystem.h"
#include "Subsystem/MetaHumanCharacterBuild.h"
#include "MetaHumanCharacterPaletteProjectSettings.h"
#include "MetaHumanCollection.h"
#include "MetaHumanCollectionPipeline.h"
#include "MetaHumanCharacterInstance.h"
#include "MetaHumanCharacterPipelineSpecification.h"
#include "MetaHumanWardrobeItem.h"
#include "MetaHumanTypes.h"
#include "Cloud/MetaHumanARServiceRequest.h"
#include "EditorAssetLibrary.h"
#include "Engine/Texture2D.h"
#include "Cloud/MetaHumanServiceRequest.h"

DEFINE_LOG_CATEGORY_STATIC(LogIslandMetaHuman, Log, All);

namespace
{
	// The assembly pipeline indexes every body texture without checking (crashes if one is missing).
	int32 MissingBodyTextures(const UMetaHumanCharacter* Character)
	{
		int32 Missing = 0;
		for (EBodyTextureType Type : TEnumRange<EBodyTextureType>())
		{
			const TObjectPtr<UTexture2D>* Found = Character->BodyTextures.Find(Type);
			if (!Found || !*Found)
			{
				++Missing;
			}
		}
		return Missing;
	}

	int32 MissingFaceTextures(const UMetaHumanCharacter* Character)
	{
		int32 Missing = 0;
		for (EFaceTextureType Type : TEnumRange<EFaceTextureType>())
		{
			const TObjectPtr<UTexture2D>* Found = Character->SynthesizedFaceTextures.Find(Type);
			if (!Found || !*Found)
			{
				++Missing;
			}
		}
		return Missing;
	}

	UMetaHumanCharacter* AsCharacter(UObject* Obj)
	{
		UMetaHumanCharacter* Character = Cast<UMetaHumanCharacter>(Obj);
		if (!Character)
		{
			UE_LOG(LogIslandMetaHuman, Error, TEXT("%s is not a MetaHuman Character"), *GetNameSafe(Obj));
		}
		return Character;
	}

	UMetaHumanCharacterEditorSubsystem* Subsystem()
	{
		return UMetaHumanCharacterEditorSubsystem::Get();
	}
}

FString UMetaHumanToolsLibrary::DescribeCharacter(UObject* Obj)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	if (!Character)
	{
		return TEXT("not a character");
	}
	UMetaHumanCharacterEditorSubsystem* Sub = Subsystem();
	const bool bEditing = Sub && Sub->IsObjectAddedForEditing(Character);
	return FString::Printf(TEXT("%s: faceRig=%d blendshapes=%d highResTextures=%d editing=%d texRequest=%d rigRequest=%d missingBodyTextures=%d missingFaceTextures=%d"),
		*Character->GetName(),
		Character->HasFaceDNA() ? 1 : 0,
		Character->HasFaceDNABlendshapes() ? 1 : 0,
		Character->HasHighResolutionTextures() ? 1 : 0,
		bEditing ? 1 : 0,
		(bEditing && Sub->IsRequestingHighResolutionTextures(Character)) ? 1 : 0,
		(bEditing && Sub->IsAutoRiggingFace(Character)) ? 1 : 0,
		MissingBodyTextures(Character),
		MissingFaceTextures(Character));
}

bool UMetaHumanToolsLibrary::BeginEdit(UObject* Obj)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	UMetaHumanCharacterEditorSubsystem* Sub = Subsystem();
	if (!Character || !Sub)
	{
		return false;
	}
	if (Sub->IsObjectAddedForEditing(Character))
	{
		return true;
	}
	return Sub->TryAddObjectToEdit(Character);
}

bool UMetaHumanToolsLibrary::RequestTextures(UObject* Obj, int32 Resolution)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	if (!Character || !BeginEdit(Character))
	{
		return false;
	}
	ERequestTextureResolution Res = ERequestTextureResolution::Res2k;
	if (Resolution >= 8192)
	{
		Res = ERequestTextureResolution::Res8k;
	}
	else if (Resolution >= 4096)
	{
		Res = ERequestTextureResolution::Res4k;
	}
	Subsystem()->RequestHighResolutionTextures(Character, Res);
	return true;
}

bool UMetaHumanToolsLibrary::RequestFaceRig(UObject* Obj)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	if (!Character || !BeginEdit(Character))
	{
		return false;
	}
	if (Character->HasFaceDNA())
	{
		return true;
	}
	Subsystem()->AutoRigFace(Character, UE::MetaHuman::ERigType::JointsAndBlendshapes);
	return true;
}

bool UMetaHumanToolsLibrary::IsBusy(UObject* Obj)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	UMetaHumanCharacterEditorSubsystem* Sub = Subsystem();
	if (!Character || !Sub || !Sub->IsObjectAddedForEditing(Character))
	{
		return false;
	}
	return Sub->IsRequestingHighResolutionTextures(Character) || Sub->IsAutoRiggingFace(Character);
}

FString UMetaHumanToolsLibrary::CanBuild(UObject* Obj)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	if (!Character || !BeginEdit(Character))
	{
		return TEXT("Character could not be opened for editing");
	}
	FText Error;
	if (!Subsystem()->CanBuildMetaHuman(Character, Error))
	{
		return Error.ToString();
	}
	if (const int32 MissingFace = MissingFaceTextures(Character))
	{
		return FString::Printf(TEXT("%d face textures are missing (request textures again)"), MissingFace);
	}
	if (const int32 Missing = MissingBodyTextures(Character))
	{
		return FString::Printf(TEXT("%d body textures are missing (install MetaHuman Creator optional content or download texture sources)"), Missing);
	}
	return FString();
}

bool UMetaHumanToolsLibrary::WearItem(UObject* Obj, UObject* ItemObj, FName WantedSlot)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	UMetaHumanWardrobeItem* Item = Cast<UMetaHumanWardrobeItem>(ItemObj);
	if (!Character || !Item)
	{
		UE_LOG(LogIslandMetaHuman, Error, TEXT("WearItem: %s is not a wardrobe item"), *GetNameSafe(ItemObj));
		return false;
	}
	UMetaHumanCollection* Collection = Character->GetMutableInternalCollection();
	const UMetaHumanCollectionPipeline* Pipeline = Collection ? Collection->GetPipeline() : nullptr;
	if (!Pipeline)
	{
		UE_LOG(LogIslandMetaHuman, Error, TEXT("WearItem: %s has no collection pipeline"), *Character->GetName());
		return false;
	}

	// Pick the first slot that accepts this item's principal asset type (e.g. an Outfit slot for a dress).
	UObject* Principal = Item->PrincipalAsset.LoadSynchronous();
	for (const TPair<FName, FMetaHumanCharacterPipelineSlot>& Slot : Pipeline->GetSpecification()->Slots)
	{
		if (!WantedSlot.IsNone() && Slot.Key != WantedSlot)
		{
			continue;
		}
		bool bSupported = false;
		for (const TSoftClassPtr<UObject>& Type : Slot.Value.SupportedPrincipalAssetTypes)
		{
			UClass* TypeClass = Type.LoadSynchronous();
			if (Principal && TypeClass && Principal->IsA(TypeClass))
			{
				bSupported = true;
				break;
			}
		}
		if (!bSupported)
		{
			continue;
		}

		FMetaHumanPaletteItemKey Key;
		if (Collection->TryAddItemFromWardrobeItem(Slot.Key, Item, Key))
		{
			Collection->Modify();
			Collection->GetMutableDefaultInstance()->SetSingleSlotSelection(Slot.Key, Key);
			Character->MarkPackageDirty();
			UE_LOG(LogIslandMetaHuman, Display, TEXT("%s now wears %s (slot %s)"), *Character->GetName(), *Item->GetName(), *Slot.Key.ToString());
			return true;
		}
	}
	TArray<FName> SlotNames;
	Pipeline->GetSpecification()->Slots.GetKeys(SlotNames);
	FString AllSlots;
	for (const FName& N : SlotNames) { AllSlots += N.ToString() + TEXT(" "); }
	UE_LOG(LogIslandMetaHuman, Error, TEXT("WearItem: no slot on %s accepts %s (wanted %s; slots: %s)"), *Character->GetName(), *Item->GetName(), *WantedSlot.ToString(), *AllSlots);
	return false;
}

bool UMetaHumanToolsLibrary::Build(UObject* Obj, const FString& RootPath, const FString& Name, int32 Quality)
{
	UMetaHumanCharacter* Character = AsCharacter(Obj);
	if (!Character)
	{
		return false;
	}
	// Epic's cloud does not always return the three animated colour maps (CM1-3). The pipeline indexes
	// them unchecked, so give it copies of the base colour (only the subtle blush variation is lost).
	if (const TObjectPtr<UTexture2D>* Base = Character->SynthesizedFaceTextures.Find(EFaceTextureType::Basecolor); Base && *Base)
	{
		for (EFaceTextureType Type : { EFaceTextureType::Basecolor_Animated_CM1, EFaceTextureType::Basecolor_Animated_CM2, EFaceTextureType::Basecolor_Animated_CM3 })
		{
			const TObjectPtr<UTexture2D>* Found = Character->SynthesizedFaceTextures.Find(Type);
			if (!Found || !*Found)
			{
				Character->SynthesizedFaceTextures.Add(Type, DuplicateObject<UTexture2D>(*Base, GetTransientPackage()));
				UE_LOG(LogIslandMetaHuman, Display, TEXT("%s: filled missing face texture %d with base colour"), *Character->GetName(), static_cast<int32>(Type));
			}
		}
	}

	const FString Reason = CanBuild(Character);
	if (!Reason.IsEmpty())
	{
		UE_LOG(LogIslandMetaHuman, Error, TEXT("Cannot assemble %s: %s"), *Character->GetName(), *Reason);
		return false;
	}

	const EMetaHumanQualityLevel Level = static_cast<EMetaHumanQualityLevel>(FMath::Clamp(Quality, 0, 2));
	const UMetaHumanCharacterPaletteProjectSettings* Settings = GetDefault<UMetaHumanCharacterPaletteProjectSettings>();
	const TSoftClassPtr<UMetaHumanCollectionPipeline>* PipelineClassPtr = Settings->DefaultCharacterLegacyPipelines.Find(Level);
	UClass* PipelineClass = PipelineClassPtr ? PipelineClassPtr->LoadSynchronous() : nullptr;
	if (!PipelineClass)
	{
		UE_LOG(LogIslandMetaHuman, Error, TEXT("No optimized MetaHuman pipeline for quality %d"), Quality);
		return false;
	}

	TObjectPtr<UMetaHumanCollectionPipeline>& Pipeline = Character->PipelinesPerClass.FindOrAdd(PipelineClass);
	if (!Pipeline)
	{
		Pipeline = NewObject<UMetaHumanCollectionPipeline>(Character, PipelineClass);
	}

	FMetaHumanCharacterEditorBuildParameters Params;
	Params.AbsoluteBuildPath = RootPath;
	Params.NameOverride = Name;
	Params.CommonFolderPath = RootPath / TEXT("Common");
	Params.PipelineOverride = Pipeline;
	FMetaHumanCharacterEditorBuild::BuildMetaHumanCharacter(Character, Params);
	UE_LOG(LogIslandMetaHuman, Display, TEXT("Assembled %s into %s/%s (quality %d)"), *Character->GetName(), *RootPath, *Name, Quality);
	return true;
}

namespace
{
	int32 GSignInState = 0;
}

void UMetaHumanToolsLibrary::SignInToEpic()
{
	using namespace UE::MetaHuman::ServiceAuthentication;
	GSignInState = 0;
	CheckHasLoggedInUserAsync(FOnCheckHasLoggedInUserCompleteDelegate::CreateLambda([](bool bLoggedIn)
	{
		if (bLoggedIn)
		{
			GSignInState = 1;
			return;
		}
		UE_LOG(LogIslandMetaHuman, Display, TEXT("Opening Epic sign-in for MetaHuman cloud services"));
		LoginToAuthEnvironment(
			FOnLoginCompleteDelegate::CreateLambda([]() { GSignInState = 1; UE_LOG(LogIslandMetaHuman, Display, TEXT("Signed in to Epic")); }),
			FOnLoginFailedDelegate::CreateLambda([]() { GSignInState = -1; UE_LOG(LogIslandMetaHuman, Warning, TEXT("Epic sign-in failed")); }));
	}));
}

int32 UMetaHumanToolsLibrary::SignInState()
{
	return GSignInState;
}

void UMetaHumanToolsLibrary::EndEdit(UObject* Obj)
{
	if (UMetaHumanCharacter* Character = AsCharacter(Obj))
	{
		UEditorAssetLibrary::SaveLoadedAsset(Character, false);
	}
}
