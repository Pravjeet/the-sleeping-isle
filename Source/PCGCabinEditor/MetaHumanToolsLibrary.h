#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MetaHumanToolsLibrary.generated.h"

/**
 * Script helpers for turning imported MetaHuman Creator characters (.mhpkg) into
 * assembled game characters without clicking through the MetaHuman Creator UI.
 * Called from Tools/Python/build_characters.py.
 */
UCLASS()
class PCGCABINEDITOR_API UMetaHumanToolsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** One-line state of a MetaHuman Character asset (rig, textures, pending cloud work). */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static FString DescribeCharacter(UObject* Character);

	/** Registers the character with the MetaHuman Creator subsystem (needed before any edit/build). */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static bool BeginEdit(UObject* Character);

	/** Asks Epic's cloud service for the face textures (2048, 4096 or 8192). Signs in if needed. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static bool RequestTextures(UObject* Character, int32 Resolution = 2048);

	/** Asks Epic's cloud service to rig the face, if the character has no face rig yet. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static bool RequestFaceRig(UObject* Character);

	/** True while a texture or rig request is still running. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static bool IsBusy(UObject* Character);

	/** Empty string when the character can be assembled, otherwise the reason it can't. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static FString CanBuild(UObject* Character);

	/** Puts a wardrobe item (e.g. an outfit) on the character. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static bool WearItem(UObject* Character, UObject* WardrobeItem, FName Slot = NAME_None);

	/**
	 * Assembles the character into a game-ready MetaHuman Blueprint using the Optimized pipeline.
	 * Quality: 0 Low, 1 Medium, 2 High. Output goes to <RootPath>/<Name>.
	 */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static bool Build(UObject* Character, const FString& RootPath, const FString& Name, int32 Quality = 1);

	/** Opens Epic's account sign-in for MetaHuman cloud services (rig/textures). Result via IsSignedIn. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static void SignInToEpic();

	/** 0 = unknown/pending, 1 = signed in, -1 = sign-in failed or not signed in. Refreshes asynchronously. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static int32 SignInState();

	/** Saves the character asset after edits. */
	UFUNCTION(BlueprintCallable, Category = "Island|MetaHuman")
	static void EndEdit(UObject* Character);
};
