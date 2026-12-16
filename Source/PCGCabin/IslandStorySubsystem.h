#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "IslandTypes.h"
#include "IslandStorySubsystem.generated.h"

class ARegionVolume;
class AQuestTarget;
class ATravellerCharacter;
class ATravellerBoat;
class APrincessCharacter;
class UIslandSaveGame;

struct FIslandToast
{
	FText Text;
	double Time = 0.0;
};

struct FIslandBanner
{
	FText Title;
	FText Sub;
	float Duration = 4.f;
};

/**
 * Runs the whole story: missions, steps, dialogue, notes, regions, items, checkpoints.
 * Story content is read from Content/Story/Story.json so it can be edited without the editor.
 */
UCLASS()
class PCGCABIN_API UIslandStorySubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	static UIslandStorySubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bWorldReady; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return CurrentWorld.Get(); }

	// ---- Global data
	FText GameTitle;
	FText GameSubtitle;
	float SeaLevel = -500.f;
	float WorldRadius = 150000.f;
	TArray<FString> Credits;

	// ---- Flow
	void BeginWorld(UWorld* World);
	void EndWorld();
	void StartNewGame();
	void ContinueGame();
	void RetryFromCheckpoint();
	void ReturnToMainMenu();
	bool HasSaveGame() const;
	bool ShouldShowMainMenu() const { return bShowMainMenu; }
	bool IsStoryRunning() const { return bStoryStarted; }

	// ---- Quest queries
	const FQuestStep* GetCurrentStep() const;
	const FMissionInfo* GetCurrentMission() const;
	int32 GetCurrentMissionIndex() const;
	int32 GetNumMissions() const { return Missions.Num(); }
	const FMissionInfo* GetMission(int32 Index) const { return Missions.IsValidIndex(Index) ? &Missions[Index] : nullptr; }
	int32 GetProgress() const { return Progress; }
	FText GetObjectiveText() const;
	bool IsMarkerVisible() const;
	bool GetMarkerLocation(FVector& Out) const;
	bool IsHintAvailable() const;
	bool IsHintRevealed() const { return bHintRevealed; }
	void RevealHint();
	float GetTimeRemaining() const;
	bool IsCompleting() const { return bCompleting; }

	// ---- Regions
	void RegisterRegion(ARegionVolume* Region);
	void UnregisterRegion(ARegionVolume* Region);
	ARegionVolume* FindRegionAt(const FVector& Location) const;
	const TArray<TWeakObjectPtr<ARegionVolume>>& GetRegions() const { return Regions; }
	bool IsRegionUnlocked(FName Id) const;
	bool IsRegionDiscovered(FName Id) const { return DiscoveredRegions.Contains(Id); }
	void DiscoverRegion(FName Id);
	void UnlockRegion(FName Id, bool bAnnounce);
	FText GetRegionName(FName Id) const;
	FText GetRegionLockedMessage(FName Id) const;

	// ---- Quest actors (QuestTargets, NPCs, docks, boat, princess register here)
	void RegisterQuestActor(FName QuestId, AActor* Actor);
	void UnregisterQuestActor(FName QuestId, AActor* Actor);
	bool IsTargetCurrent(FName QuestId, int32 SequenceIndex) const;
	bool CanInteractWithTarget(FName QuestId, FName UniqueKey, int32 SequenceIndex, bool bAlwaysInteractable) const;
	void NotifyTargetReached(FName QuestId);
	void NotifyTargetInteracted(AActor* Target, FName QuestId, FName UniqueKey, int32 SequenceIndex);
	bool IsConsumed(FName UniqueKey) const { return ConsumedTargets.Contains(UniqueKey); }
	void NotifyBoarded();
	void NotifyDocked(FName DockId);

	// ---- Items
	bool HasItem(FName Item) const { return Items.Contains(Item); }
	void GiveItem(FName Item, bool bAnnounce = true);
	int32 GetLostPagesFound() const;
	static constexpr int32 TotalLostPages = 10;

	// ---- Dialogue
	void PlayDialogue(const FString& Key, TFunction<void()> OnFinished = nullptr);
	bool IsDialogueActive() const { return DialogueIndex >= 0 && DialogueQueue.IsValidIndex(DialogueIndex); }
	const FDialogueLine* GetCurrentLine() const { return IsDialogueActive() ? &DialogueQueue[DialogueIndex] : nullptr; }
	float GetLineElapsed() const { return LineElapsed; }
	void AdvanceDialogue();

	// ---- Notes
	const FNoteData* FindNote(FName Key) const { return Notes.Find(Key); }
	void OpenNote(FName Key);
	void CloseNote();
	bool IsNoteOpen() const { return !OpenNoteKey.IsNone(); }
	const FNoteData* GetOpenNote() const { return FindNote(OpenNoteKey); }
	const TArray<FName>& GetReadNotes() const { return ReadNotes; }

	// ---- UI feed (pulled by the HUD every frame)
	void ShowBanner(const FText& Title, const FText& Sub, float Duration = 4.f);
	void ShowToast(const FText& Text);
	const FIslandBanner* GetActiveBanner(float& OutAlpha) const;
	const TArray<FIslandToast>& GetToasts() const { return Toasts; }
	bool IsShowingCredits() const { return bShowCredits; }
	double GetCreditsElapsed() const;
	void SkipCredits() { bShowCredits = false; }
	static double Now() { return FPlatformTime::Seconds(); }

	// ---- State
	bool IsCurseLifted() const { return bCurseLifted; }
	bool IsPrincessAwake() const { return bPrincessAwake; }
	bool IsPrincessFollowing() const { return bPrincessFollowing; }
	float GetPlayTime() const { return PlayTime; }
	void SaveCheckpoint(bool bAnnounce = true);

	ATravellerCharacter* GetTraveller() const;
	APawn* GetPlayerPawn() const;

private:
	bool LoadStory();
	void ResetState();
	void StartStep(int32 Index, bool bFromLoad);
	void CompleteCurrentStep();
	void FinishStep(int32 CompletedIndex);
	void FailMission(const FText& Reason);
	void RunAction(const FString& Action, float& InOutDelay);
	/** Development only: -IslandStep=<id> starts the story at that step (earlier unlocks and items applied). */
	void DevJumpToStep(int32 Index);
	/** Development only: -IslandWalk walks the traveller into the cabin and up to the loft; -IslandAutoKiss then kisses the princess. Screenshots go to Saved/Screenshots. */
	void TickDevScript(float DeltaTime);
	/** Development only: -IslandTour photographs the village, rides the motorbike (princess pillion) and visits the ruins. */
	void TickDevTour(float DeltaTime);
	float TourClock = 0.f;
	int32 TourStage = 0;
	int32 TourRuin = 0;
	float TourLog = 0.f;
	bool bTourViewed = false;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> TourCam;
	float DevClock = 0.f;
	int32 DevStage = 0;
	int32 DevWaypoint = 0;
	float DevWaypointTime = 0.f;
	float DevLogTime = 0.f;
	int32 DevShot = 0;
	void ApplyWorldState();
	void RefreshTargets();
	void SetSequenceTargetsActivated(FName QuestId, bool bActivated);
	AActor* FindQuestActor(FName QuestId, int32 SequenceIndex = -1) const;
	APrincessCharacter* FindPrincess() const;
	ATravellerBoat* FindBoat() const;
	bool LoadSaveInto();
	void PlacePlayerFromSave();
	void ReloadCurrentLevel();
	void OpenNoteIfExists(FName UniqueKey, FName QuestId);

	UPROPERTY() TObjectPtr<UIslandSaveGame> PendingSave;

	TArray<FQuestStep> Steps;
	TArray<FMissionInfo> Missions;
	TMap<FString, TArray<FDialogueLine>> Dialogues;
	TMap<FName, FNoteData> Notes;
	TMap<FName, FRegionInfo> RegionInfo;
	TArray<FName> InitiallyUnlocked;

	int32 CurrentStep = 0;
	int32 Progress = 0;
	float StepElapsed = 0.f;
	float PlayTime = 0.f;
	bool bHintRevealed = false;
	bool bCompleting = false;
	bool bFailed = false;
	int32 LastMissionAnnounced = -1;

	TSet<FName> UnlockedRegions;
	TSet<FName> DiscoveredRegions;
	TSet<FName> Items;
	TSet<FName> ConsumedTargets;
	TArray<FName> ReadNotes;
	bool bCurseLifted = false;
	bool bPrincessAwake = false;
	bool bPrincessFollowing = false;

	TArray<FDialogueLine> DialogueQueue;
	int32 DialogueIndex = -1;
	float LineElapsed = 0.f;
	TFunction<void()> DialogueFinished;

	FName OpenNoteKey;
	bool bPausedForNote = false;

	TArray<FIslandBanner> BannerQueue;
	double BannerStart = 0.0;
	TArray<FIslandToast> Toasts;
	bool bShowCredits = false;
	double CreditsStart = 0.0;

	bool bShowMainMenu = true;
	bool bPendingLoad = false;
	bool bStoryStarted = false;
	bool bWorldReady = false;
	TWeakObjectPtr<UWorld> CurrentWorld;
	TArray<TWeakObjectPtr<ARegionVolume>> Regions;
	TMultiMap<FName, TWeakObjectPtr<AActor>> QuestActors;
};
