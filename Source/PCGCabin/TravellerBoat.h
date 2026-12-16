#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "IslandTypes.h"
#include "TravellerBoat.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UAudioComponent;
class ATravellerCharacter;

/** A small rowing/sail boat that rides the ocean surface (Water plugin waves when available). */
UCLASS()
class PCGCABIN_API ATravellerBoat : public APawn, public IIslandInteractable
{
	GENERATED_BODY()

public:
	ATravellerBoat();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UBoxComponent> Collision;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<USceneComponent> Visual;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UStaticMeshComponent> HullDetail;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UStaticMeshComponent> Mast;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<USceneComponent> DriverSeat;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<USceneComponent> PassengerSeat;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat") TObjectPtr<UAudioComponent> WaterSound;

	UPROPERTY(EditAnywhere, Category = "Handling") float MaxForwardSpeed = 1100.f;
	UPROPERTY(EditAnywhere, Category = "Handling") float MaxReverseSpeed = 350.f;
	UPROPERTY(EditAnywhere, Category = "Handling") float Acceleration = 0.7f;
	UPROPERTY(EditAnywhere, Category = "Handling") float TurnRate = 55.f;
	UPROPERTY(EditAnywhere, Category = "Handling") float FloatOffset = -15.f;

	// Input (routed by controller)
	void MoveInput(const FVector2D& Axis);
	void LookInput(const FVector2D& Axis);
	void TryDisembark();

	void SetDriver(ATravellerCharacter* InDriver);
	ATravellerCharacter* GetDriver() const { return Driver.Get(); }
	float GetSpeed() const { return Speed; }

	// IIslandInteractable
	virtual bool CanInteract(const ATravellerCharacter* Who) const override;
	virtual FText GetInteractPrompt() const override;
	virtual void Interact(ATravellerCharacter* Who) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void CheckBoundaries();

	TWeakObjectPtr<ATravellerCharacter> Driver;
	FVector2D PendingInput = FVector2D::ZeroVector;
	float Speed = 0.f;
	float Yaw = 0.f;
	float Time = 0.f;
	float BoundaryTimer = 0.f;
	double LastBoundaryToast = -100.0;
	FVector LastValidLocation;
};
