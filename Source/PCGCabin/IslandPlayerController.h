#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "IslandPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;

UENUM()
enum class EIslandMenu : uint8
{
	None,
	Main,
	Pause,
	Settings,
	Map,
	Journal
};

struct FIslandMenuItem
{
	FName Id;
	FText Label;
	FText Value;
	bool bEnabled = true;
};

/**
 * Builds all input in code (Enhanced Input), routes it to the traveller or boat,
 * and owns the menu state machine (main menu, pause, settings, map, journal).
 */
UCLASS(Config = GameUserSettings)
class PCGCABIN_API AIslandPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AIslandPlayerController();

	UPROPERTY(Config) float MouseSensitivity = 1.f;
	UPROPERTY(Config) bool bInvertY = false;

	void OnStoryWorldReady();

	EIslandMenu GetMenu() const { return Menu; }
	void OpenMenu(EIslandMenu NewMenu);
	void CloseMenu();
	TArray<FIslandMenuItem> BuildMenuItems() const;
	int32 GetSelection() const { return Selection; }
	void SetSelection(int32 Index) { Selection = Index; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	UInputAction* MakeAction(EInputActionValueType Type, bool bWhenPaused);
	void MapKey(UInputAction* Action, FKey Key, bool bSwizzle = false, bool bNegate = false, bool bNegateY = false);

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnJump();
	void OnJumpEnd();
	void OnSprintStart();
	void OnSprintEnd();
	void OnInteract();
	void OnMap();
	void OnCallBike();
	void OnJournal();
	void OnHint();
	void OnBack();
	void OnUIUp();
	void OnUIDown();
	void OnUILeft();
	void OnUIRight();
	void OnUIAccept();
	void OnClick();

	void ActivateItem(int32 Index, int32 Direction);
	void ApplyInputMode();
	bool IsMenuOpen() const { return Menu != EIslandMenu::None; }

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Context;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookStickAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MapAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CallBikeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JournalAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BackAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> UpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DownAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LeftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AcceptAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ClickAction;

	EIslandMenu Menu = EIslandMenu::None;
	EIslandMenu PreviousMenu = EIslandMenu::None;
	int32 Selection = 0;
	bool bPausedByMenu = false;
};
