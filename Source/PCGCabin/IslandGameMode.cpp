#include "IslandGameMode.h"
#include "IslandStorySubsystem.h"
#include "IslandPlayerController.h"
#include "IslandHUD.h"
#include "TravellerCharacter.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

AIslandGameMode::AIslandGameMode()
{
	DefaultPawnClass = ATravellerCharacter::StaticClass();
	PlayerControllerClass = AIslandPlayerController::StaticClass();
	HUDClass = AIslandHUD::StaticClass();
}

void AIslandGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (TravellerClassOverride.IsValid())
	{
		if (UClass* Override = TravellerClassOverride.TryLoadClass<APawn>())
		{
			DefaultPawnClass = Override;
		}
	}
}

void AIslandGameMode::BeginPlay()
{
	Super::BeginPlay();
	// Wait one tick so every actor has run BeginPlay and the player pawn is possessed.
	GetWorldTimerManager().SetTimerForNextTick(this, &AIslandGameMode::StartStory);
}

void AIslandGameMode::StartStory()
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->BeginWorld(GetWorld());
	}
	if (AIslandPlayerController* PC = Cast<AIslandPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->OnStoryWorldReady();
	}
}

void AIslandGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->EndWorld();
	}
	Super::EndPlay(Reason);
}
