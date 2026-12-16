#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TravellerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class ATravellerBoat;
class ABoatDock;
class ATravellerBike;

/**
 * Elias, the traveller. Third-person explorer with interaction, sprint, boat boarding,
 * locked-region push back and "cursed water" recovery.
 * Mesh/anim paths are config driven (DefaultGame.ini) so a MetaHuman or Fab character can be swapped in.
 */
UCLASS(Config = Game)
class PCGCABIN_API ATravellerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ATravellerCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera") TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera") TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(Config, EditDefaultsOnly, Category = "Appearance") FSoftObjectPath CharacterMesh;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Appearance") FSoftClassPath AnimClass;
	/** Assembled MetaHuman Blueprint worn over the (hidden) animated mesh. Empty = show the mesh itself. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Appearance") FSoftClassPath MetaHumanAppearance;

	UPROPERTY(EditAnywhere, Category = "Movement") float JogSpeed = 420.f;
	UPROPERTY(EditAnywhere, Category = "Movement") float SprintSpeed = 680.f;
	UPROPERTY(EditAnywhere, Category = "Interaction") float InteractRadius = 320.f;
	UPROPERTY(EditAnywhere, Category = "Safety") float DeepWaterDepth = 120.f;

	// Input (routed by the player controller)
	void MoveInput(const FVector2D& Axis);
	void LookInput(const FVector2D& Axis);
	void SetSprinting(bool bSprint);
	void TryInteract();

	// Boat
	void BoardBoat(ATravellerBoat* Boat, bool bInstant);
	void LeaveBoat(ABoatDock* Dock);
	bool IsInBoat() const { return bInBoat; }
	ATravellerBoat* GetBoat() const { return CurrentBoat.Get(); }

	// Motorbike
	void BoardBike(ATravellerBike* Bike);
	void LeaveBike(const FVector& StandAt);
	bool IsOnBike() const { return CurrentBike.IsValid(); }
	ATravellerBike* GetBike() const { return CurrentBike.Get(); }

	void TeleportTraveller(const FVector& Location, const FRotator& Rotation);
	FTransform GetSafeTransform() const;

	/** Freezes the traveller for a scripted scene (no input, no movement, no collision, no interaction). */
	void SetInCutscene(bool bCutscene);
	bool IsInCutscene() const { return bInCutscene; }

	AActor* GetFocusedInteractable() const { return FocusedActor.Get(); }
	FText GetFocusPrompt() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void ApplyAppearance();
	void UpdateFocus();
	void UpdateSafety(float Step);
	void RecoverToSafety(const FText& Message);

	TWeakObjectPtr<AActor> FocusedActor;
	TWeakObjectPtr<ATravellerBoat> CurrentBoat;
	TWeakObjectPtr<ATravellerBike> CurrentBike;
	UPROPERTY(Transient) TObjectPtr<UClass> RideSavedAnimClass;
	bool bInBoat = false;
	bool bRecovering = false;
	float FocusTimer = 0.f;
	float SafetyTimer = 0.f;
	float DeepWaterTime = 0.f;
	double LastLockedToast = -100.0;
	FVector LastSafeLocation = FVector::ZeroVector;
	FRotator LastSafeRotation = FRotator::ZeroRotator;
	bool bSprinting = false;
	bool bWasOnStairs = false;
	bool bInCutscene = false;
};
