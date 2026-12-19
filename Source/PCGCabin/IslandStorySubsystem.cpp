#include "IslandStorySubsystem.h"
#include "PCGCabin.h"
#include "IslandSaveGame.h"
#include "QuestTarget.h"
#include "RegionVolume.h"
#include "RegionGate.h"
#include "IslandAtmosphere.h"
#include "IslandMapCapture.h"
#include "TravellerCharacter.h"
#include "TravellerBoat.h"
#include "BoatDock.h"
#include "Misc/CommandLine.h"
#include "CabinDoor.h"
#include "TravellerBike.h"
#include "IslandPlayerController.h"
#include "IslandRoad.h"
#include "Camera/CameraActor.h"
#include "Components/ChildActorComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"
#include "Misc/Parse.h"
#include "PrincessCharacter.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#define LOCTEXT_NAMESPACE "IslandStory"

static const TCHAR* SaveSlotName = TEXT("HollowmereSave");

namespace
{
	FText JText(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		FString S;
		O->TryGetStringField(Field, S);
		return FText::FromString(S);
	}
	FString JString(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		FString S;
		O->TryGetStringField(Field, S);
		return S;
	}
	float JNumber(const TSharedPtr<FJsonObject>& O, const TCHAR* Field, float Default)
	{
		double D = Default;
		O->TryGetNumberField(Field, D);
		return (float)D;
	}
	bool JBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Field, bool Default)
	{
		bool B = Default;
		O->TryGetBoolField(Field, B);
		return B;
	}
	TArray<FString> JStrings(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		TArray<FString> Out;
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (O->TryGetArrayField(Field, Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				Out.Add(V->AsString());
			}
		}
		return Out;
	}
}

UIslandStorySubsystem* UIslandStorySubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UIslandStorySubsystem>() : nullptr;
}

void UIslandStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadStory();
}

void UIslandStorySubsystem::Deinitialize()
{
	bWorldReady = false;
	Super::Deinitialize();
}

TStatId UIslandStorySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UIslandStorySubsystem, STATGROUP_Tickables);
}

// ------------------------------------------------------------------ Loading

bool UIslandStorySubsystem::LoadStory()
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Story/Story.json");
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogIsland, Error, TEXT("Could not read story file %s"), *Path);
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogIsland, Error, TEXT("Story.json is not valid JSON: %s"), *Reader->GetErrorMessage());
		return false;
	}

	GameTitle = JText(Root, TEXT("title"));
	GameSubtitle = JText(Root, TEXT("subtitle"));
	SeaLevel = JNumber(Root, TEXT("seaLevel"), -500.f);
	WorldRadius = JNumber(Root, TEXT("worldRadius"), 150000.f);
	Credits = JStrings(Root, TEXT("credits"));
	for (const FString& S : JStrings(Root, TEXT("initiallyUnlocked")))
	{
		InitiallyUnlocked.Add(FName(*S));
	}

	const TSharedPtr<FJsonObject>* RegionsObj = nullptr;
	if (Root->TryGetObjectField(TEXT("regions"), RegionsObj))
	{
		for (const auto& Pair : (*RegionsObj)->Values)
		{
			const TSharedPtr<FJsonObject> R = Pair.Value->AsObject();
			FRegionInfo Info;
			Info.Name = JText(R, TEXT("name"));
			Info.LockedMessage = JText(R, TEXT("locked"));
			RegionInfo.Add(FName(*Pair.Key), Info);
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* MissionArr = nullptr;
	if (Root->TryGetArrayField(TEXT("missions"), MissionArr))
	{
		for (const TSharedPtr<FJsonValue>& MV : *MissionArr)
		{
			const TSharedPtr<FJsonObject> M = MV->AsObject();
			FMissionInfo Mission;
			Mission.Title = JText(M, TEXT("title"));
			Mission.Intro = JText(M, TEXT("intro"));
			Mission.FirstStep = Steps.Num();
			const TArray<TSharedPtr<FJsonValue>>* StepArr = nullptr;
			if (M->TryGetArrayField(TEXT("steps"), StepArr))
			{
				for (const TSharedPtr<FJsonValue>& SV : *StepArr)
				{
					const TSharedPtr<FJsonObject> S = SV->AsObject();
					FQuestStep Step;
					Step.Id = JString(S, TEXT("id"));
					Step.MissionIndex = Missions.Num();
					const int64 TypeValue = StaticEnum<EQuestStepType>()->GetValueByNameString(JString(S, TEXT("type")));
					Step.Type = TypeValue == INDEX_NONE ? EQuestStepType::Reach : (EQuestStepType)TypeValue;
					Step.Target = FName(*JString(S, TEXT("target")));
					Step.Count = FMath::Max(1, (int32)JNumber(S, TEXT("count"), 1.f));
					Step.Objective = JText(S, TEXT("objective"));
					Step.Hint = JText(S, TEXT("hint"));
					Step.MistakeText = JText(S, TEXT("mistake"));
					Step.FailText = JText(S, TEXT("fail"));
					Step.HintDelay = JNumber(S, TEXT("hintDelay"), 90.f);
					Step.TimeLimit = JNumber(S, TEXT("timeLimit"), 0.f);
					Step.bShowMarker = JBool(S, TEXT("marker"), true);
					Step.bResetOnMistake = JBool(S, TEXT("resetOnMistake"), true);
					Step.bCheckpoint = JBool(S, TEXT("checkpoint"), false);
					Step.bUnlockAll = JBool(S, TEXT("unlockAll"), false);
					Step.StartDialogue = JString(S, TEXT("startDialogue"));
					Step.CompleteDialogue = JString(S, TEXT("completeDialogue"));
					for (const FString& U : JStrings(S, TEXT("unlock"))) { Step.Unlock.Add(FName(*U)); }
					Step.StartActions = JStrings(S, TEXT("startActions"));
					Step.Actions = JStrings(S, TEXT("actions"));
					Steps.Add(Step);
				}
			}
			Mission.NumSteps = Steps.Num() - Mission.FirstStep;
			Missions.Add(Mission);
		}
	}

	const TSharedPtr<FJsonObject>* DialogueObj = nullptr;
	if (Root->TryGetObjectField(TEXT("dialogues"), DialogueObj))
	{
		for (const auto& Pair : (*DialogueObj)->Values)
		{
			TArray<FDialogueLine>& Lines = Dialogues.Add(Pair.Key);
			for (const TSharedPtr<FJsonValue>& LV : Pair.Value->AsArray())
			{
				const TSharedPtr<FJsonObject> L = LV->AsObject();
				FDialogueLine Line;
				Line.Speaker = JText(L, TEXT("speaker"));
				Line.Text = JText(L, TEXT("text"));
				const float Auto = FMath::Clamp(2.0f + Line.Text.ToString().Len() * 0.055f, 3.f, 10.f);
				Line.Duration = JNumber(L, TEXT("duration"), Auto);
				Lines.Add(Line);
			}
		}
	}

	const TSharedPtr<FJsonObject>* NotesObj = nullptr;
	if (Root->TryGetObjectField(TEXT("notes"), NotesObj))
	{
		for (const auto& Pair : (*NotesObj)->Values)
		{
			const TSharedPtr<FJsonObject> N = Pair.Value->AsObject();
			FNoteData Note;
			Note.Title = JText(N, TEXT("title"));
			Note.Text = JText(N, TEXT("text"));
			Notes.Add(FName(*Pair.Key), Note);
		}
	}

	UE_LOG(LogIsland, Log, TEXT("Story loaded: %d missions, %d steps, %d dialogues, %d notes"), Missions.Num(), Steps.Num(), Dialogues.Num(), Notes.Num());
	return Steps.Num() > 0;
}

// ------------------------------------------------------------------ Flow

void UIslandStorySubsystem::ResetState()
{
	CurrentStep = 0;
	Progress = 0;
	StepElapsed = 0.f;
	PlayTime = 0.f;
	bHintRevealed = false;
	bCompleting = false;
	bFailed = false;
	LastMissionAnnounced = -1;
	UnlockedRegions = TSet<FName>(InitiallyUnlocked);
	DiscoveredRegions.Reset();
	Items.Reset();
	ConsumedTargets.Reset();
	ReadNotes.Reset();
	bCurseLifted = false;
	bPrincessAwake = false;
	bPrincessFollowing = false;
	bShowCredits = false;
	BannerQueue.Reset();
	Toasts.Reset();
	DialogueQueue.Reset();
	DialogueIndex = -1;
	DialogueFinished = nullptr;
	OpenNoteKey = NAME_None;
}

void UIslandStorySubsystem::BeginWorld(UWorld* World)
{
	CurrentWorld = World;
	bWorldReady = true;
	bPausedForNote = false;

	if (bPendingLoad && LoadSaveInto())
	{
		bPendingLoad = false;
		ApplyWorldState();
		PlacePlayerFromSave();
		bStoryStarted = true;
		LastMissionAnnounced = -1;
		StartStep(CurrentStep, true);
		return;
	}

	bPendingLoad = false;
	ResetState();
	ApplyWorldState();

	// New game: the traveller starts in the boat, out at sea.
	if (ATravellerCharacter* Traveller = GetTraveller())
	{
		if (ATravellerBoat* Boat = FindBoat())
		{
			Traveller->BoardBoat(Boat, true);
		}
	}

#if !UE_BUILD_SHIPPING
	FString JumpStep;
	if (FParse::Value(FCommandLine::Get(), TEXT("IslandStep="), JumpStep))
	{
		const int32 Index = Steps.IndexOfByPredicate([&JumpStep](const FQuestStep& S) { return S.Id == JumpStep; });
		if (Index != INDEX_NONE)
		{
			bShowMainMenu = false;
			bStoryStarted = true;
			DevJumpToStep(Index);
			return;
		}
		UE_LOG(LogIsland, Warning, TEXT("-IslandStep=%s: no such step"), *JumpStep);
	}
#endif

	bStoryStarted = false;
	if (!bShowMainMenu)
	{
		bStoryStarted = true;
		StartStep(0, false);
	}
}

void UIslandStorySubsystem::DevJumpToStep(int32 Index)
{
	for (int32 i = 0; i < Index; ++i)
	{
		const FQuestStep& Prev = Steps[i];
		for (const FName& Region : Prev.Unlock)
		{
			UnlockRegion(Region, false);
		}
		TArray<FString> All = Prev.StartActions;
		All.Append(Prev.Actions);
		for (const FString& Action : All)
		{
			FString Verb, Arg;
			if (Action.Split(TEXT(":"), &Verb, &Arg) && Verb == TEXT("GiveItem"))
			{
				GiveItem(FName(*Arg), false);
			}
		}
	}

	const FQuestStep& Step = Steps[Index];
	ATravellerCharacter* Traveller = GetTraveller();
	if (Traveller && Index > 0 && Traveller->IsInBoat() && Step.Type != EQuestStepType::Dock)
	{
		for (TActorIterator<ABoatDock> It(CurrentWorld.Get()); It; ++It)
		{
			if (It->DockId == TEXT("DriftwoodPier"))
			{
				Traveller->LeaveBoat(*It);
				break;
			}
		}
	}
	if (Traveller && !Traveller->IsInBoat() && Step.Type != EQuestStepType::Board)
	{
		if (AActor* Target = FindQuestActor(Step.Target))
		{
			FVector ToCentre = -Target->GetActorLocation();
			ToCentre.Z = 0.f;
			const FVector Spot = Target->GetActorLocation() + ToCentre.GetSafeNormal() * 400.f + FVector(0.f, 0.f, 200.f);
			Traveller->TeleportTraveller(Spot, (Target->GetActorLocation() - Spot).Rotation());
		}
	}
	UE_LOG(LogIsland, Log, TEXT("Dev jump to step %s"), *Step.Id);
	StartStep(Index, false);
}

void UIslandStorySubsystem::EndWorld()
{
	bWorldReady = false;
	CurrentWorld.Reset();
	Regions.Reset();
	QuestActors.Reset();
	DialogueQueue.Reset();
	DialogueIndex = -1;
	DialogueFinished = nullptr;
	OpenNoteKey = NAME_None;
}

void UIslandStorySubsystem::StartNewGame()
{
	bShowMainMenu = false;
	bPendingLoad = false;
	if (!bStoryStarted && CurrentWorld.IsValid())
	{
		bStoryStarted = true;
		StartStep(0, false);
		return;
	}
	ReloadCurrentLevel();
}

void UIslandStorySubsystem::ContinueGame()
{
	bShowMainMenu = false;
	bPendingLoad = true;
	ReloadCurrentLevel();
}

void UIslandStorySubsystem::RetryFromCheckpoint()
{
	bShowMainMenu = false;
	bPendingLoad = HasSaveGame();
	ReloadCurrentLevel();
}

void UIslandStorySubsystem::ReturnToMainMenu()
{
	bShowMainMenu = true;
	bPendingLoad = false;
	ReloadCurrentLevel();
}

void UIslandStorySubsystem::ReloadCurrentLevel()
{
	if (UWorld* World = CurrentWorld.Get())
	{
		UGameplayStatics::SetGamePaused(World, false);
		const FString LevelName = UGameplayStatics::GetCurrentLevelName(World, true);
		UGameplayStatics::OpenLevel(World, FName(*LevelName));
	}
}

bool UIslandStorySubsystem::HasSaveGame() const
{
	return UGameplayStatics::DoesSaveGameExist(SaveSlotName, 0);
}

// ------------------------------------------------------------------ Tick

void UIslandStorySubsystem::Tick(float DeltaTime)
{
	UWorld* World = CurrentWorld.Get();
	if (!World)
	{
		return;
	}
	const bool bPaused = World->IsPaused();
#if !UE_BUILD_SHIPPING
	if (!bPaused)
	{
		TickDevScript(DeltaTime);
		TickDevTour(DeltaTime);
	}
#endif
	if (!bPaused && !bShowMainMenu)
	{
		PlayTime += DeltaTime;

		if (IsDialogueActive())
		{
			LineElapsed += DeltaTime;
			if (LineElapsed >= DialogueQueue[DialogueIndex].Duration)
			{
				AdvanceDialogue();
			}
		}

		if (const FQuestStep* Step = GetCurrentStep())
		{
			if (!bCompleting && !bFailed && bStoryStarted)
			{
				StepElapsed += DeltaTime;
				if (Step->TimeLimit > 0.f && StepElapsed >= Step->TimeLimit)
				{
					FailMission(Step->FailText.IsEmpty() ? LOCTEXT("TimeUp", "You ran out of time.") : Step->FailText);
				}
			}
		}
	}

	const double T = Now();
	Toasts.RemoveAll([T](const FIslandToast& Toast) { return T - Toast.Time > 5.0; });
	if (BannerQueue.Num() > 0 && T - BannerStart > BannerQueue[0].Duration)
	{
		BannerQueue.RemoveAt(0);
		BannerStart = T;
	}
	if (bShowCredits && GetCreditsElapsed() > 45.0)
	{
		bShowCredits = false;
	}
}

// ------------------------------------------------------------------ Steps

const FQuestStep* UIslandStorySubsystem::GetCurrentStep() const
{
	return Steps.IsValidIndex(CurrentStep) ? &Steps[CurrentStep] : nullptr;
}

const FMissionInfo* UIslandStorySubsystem::GetCurrentMission() const
{
	const FQuestStep* Step = GetCurrentStep();
	return Step && Missions.IsValidIndex(Step->MissionIndex) ? &Missions[Step->MissionIndex] : nullptr;
}

int32 UIslandStorySubsystem::GetCurrentMissionIndex() const
{
	const FQuestStep* Step = GetCurrentStep();
	return Step ? Step->MissionIndex : 0;
}

FText UIslandStorySubsystem::GetObjectiveText() const
{
	const FQuestStep* Step = GetCurrentStep();
	if (!Step)
	{
		return FText::GetEmpty();
	}
	if (Step->Type == EQuestStepType::FreeRoam)
	{
		return FText::Format(LOCTEXT("FreeRoamFmt", "{0}  ({1}/{2})"), Step->Objective, GetLostPagesFound(), TotalLostPages);
	}
	if ((Step->Type == EQuestStepType::Collect || Step->Type == EQuestStepType::Sequence) && Step->Count > 1)
	{
		return FText::Format(LOCTEXT("ProgressFmt", "{0}  ({1}/{2})"), Step->Objective, Progress, Step->Count);
	}
	return Step->Objective;
}

bool UIslandStorySubsystem::IsMarkerVisible() const
{
	const FQuestStep* Step = GetCurrentStep();
	return Step && Step->bShowMarker && !bCompleting && bStoryStarted;
}

bool UIslandStorySubsystem::GetMarkerLocation(FVector& Out) const
{
	const FQuestStep* Step = GetCurrentStep();
	if (!Step)
	{
		return false;
	}
	const int32 Seq = Step->Type == EQuestStepType::Sequence ? Progress : -1;
	const FName Id = Step->Type == EQuestStepType::Board ? FName(TEXT("Boat")) : Step->Target;
	if (AActor* Actor = FindQuestActor(Id, Seq))
	{
		Out = Actor->GetActorLocation();
		return true;
	}
	return false;
}

bool UIslandStorySubsystem::IsHintAvailable() const
{
	const FQuestStep* Step = GetCurrentStep();
	return Step && !Step->Hint.IsEmpty() && StepElapsed >= Step->HintDelay && !bCompleting;
}

void UIslandStorySubsystem::RevealHint()
{
	if (IsHintAvailable())
	{
		bHintRevealed = true;
	}
}

float UIslandStorySubsystem::GetTimeRemaining() const
{
	const FQuestStep* Step = GetCurrentStep();
	if (!Step || Step->TimeLimit <= 0.f || bCompleting)
	{
		return -1.f;
	}
	return FMath::Max(0.f, Step->TimeLimit - StepElapsed);
}

void UIslandStorySubsystem::StartStep(int32 Index, bool bFromLoad)
{
	CurrentStep = Index;
	StepElapsed = 0.f;
	bHintRevealed = false;
	bCompleting = false;
	bFailed = false;

	const FQuestStep* StepPtr = GetCurrentStep();
	if (!StepPtr)
	{
		return;
	}
	const FQuestStep Step = *StepPtr;

	if (Step.Type == EQuestStepType::Sequence)
	{
		Progress = 0;
		SetSequenceTargetsActivated(Step.Target, false);
	}
	else if (!bFromLoad)
	{
		Progress = 0;
	}

	if (Step.MissionIndex != LastMissionAnnounced && Missions.IsValidIndex(Step.MissionIndex))
	{
		LastMissionAnnounced = Step.MissionIndex;
		ShowBanner(Missions[Step.MissionIndex].Title, Missions[Step.MissionIndex].Intro, 5.f);
	}

	if (Step.bUnlockAll)
	{
		for (const auto& Pair : RegionInfo)
		{
			UnlockRegion(Pair.Key, false);
		}
	}

	if (!bFromLoad)
	{
		float Ignored = 0.f;
		for (const FString& Action : Step.StartActions)
		{
			RunAction(Action, Ignored);
		}
	}

	RefreshTargets();

	if (!Step.StartDialogue.IsEmpty())
	{
		if (Step.Type == EQuestStepType::Dialogue)
		{
			PlayDialogue(Step.StartDialogue, [this]() { CompleteCurrentStep(); });
		}
		else
		{
			PlayDialogue(Step.StartDialogue);
		}
	}
	else if (Step.Type == EQuestStepType::Dialogue)
	{
		CompleteCurrentStep();
		return;
	}

	// A Reach target the player is already standing in completes immediately.
	if (Step.Type == EQuestStepType::Reach)
	{
		for (auto It = QuestActors.CreateConstKeyIterator(Step.Target); It; ++It)
		{
			if (AQuestTarget* Target = Cast<AQuestTarget>(It.Value().Get()))
			{
				if (Target->IsPlayerInside())
				{
					NotifyTargetReached(Step.Target);
					break;
				}
			}
		}
	}
}

void UIslandStorySubsystem::CompleteCurrentStep()
{
	const FQuestStep* StepPtr = GetCurrentStep();
	if (!StepPtr || bCompleting || StepPtr->Type == EQuestStepType::FreeRoam)
	{
		return;
	}
	bCompleting = true;
	bHintRevealed = false;
	const int32 Done = CurrentStep;
	const FQuestStep Step = *StepPtr;

	float Delay = 0.f;
	for (const FString& Action : Step.Actions)
	{
		RunAction(Action, Delay);
	}
	RefreshTargets();

	TWeakObjectPtr<UIslandStorySubsystem> WeakThis(this);
	auto Continue = [WeakThis, Done, Step]()
	{
		UIslandStorySubsystem* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		if (!Step.CompleteDialogue.IsEmpty())
		{
			Self->PlayDialogue(Step.CompleteDialogue, [WeakThis, Done]()
			{
				if (UIslandStorySubsystem* S = WeakThis.Get())
				{
					S->FinishStep(Done);
				}
			});
		}
		else
		{
			Self->FinishStep(Done);
		}
	};

	UWorld* World = CurrentWorld.Get();
	if (Delay > 0.f && World)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(Continue), Delay, false);
	}
	else
	{
		Continue();
	}
}

void UIslandStorySubsystem::FinishStep(int32 CompletedIndex)
{
	if (CurrentStep != CompletedIndex || !Steps.IsValidIndex(CompletedIndex))
	{
		return;
	}
	const FQuestStep Step = Steps[CompletedIndex];
	for (const FName& Region : Step.Unlock)
	{
		UnlockRegion(Region, true);
	}

	const bool bMissionEnd = !Steps.IsValidIndex(CompletedIndex + 1) || Steps[CompletedIndex + 1].MissionIndex != Step.MissionIndex;
	if (bMissionEnd && Missions.IsValidIndex(Step.MissionIndex))
	{
		ShowBanner(LOCTEXT("MissionComplete", "MISSION COMPLETE"), Missions[Step.MissionIndex].Title, 3.5f);
	}

	StartStep(CompletedIndex + 1, false);
	if (Step.bCheckpoint)
	{
		SaveCheckpoint(true);
	}
}

void UIslandStorySubsystem::FailMission(const FText& Reason)
{
	if (bFailed)
	{
		return;
	}
	bFailed = true;
	ShowBanner(LOCTEXT("MissionFailed", "MISSION FAILED"), Reason, 4.f);
	if (UWorld* World = CurrentWorld.Get())
	{
		if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(World, 0))
		{
			Cam->StartCameraFade(0.f, 1.f, 3.5f, FLinearColor::Black, false, true);
		}
		FTimerHandle Handle;
		TWeakObjectPtr<UIslandStorySubsystem> WeakThis(this);
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakThis]()
		{
			if (UIslandStorySubsystem* S = WeakThis.Get())
			{
				S->RetryFromCheckpoint();
			}
		}), 4.f, false);
	}
}

void UIslandStorySubsystem::RunAction(const FString& Action, float& InOutDelay)
{
	FString Verb, Arg;
	if (!Action.Split(TEXT(":"), &Verb, &Arg))
	{
		Verb = Action;
	}
	UWorld* World = CurrentWorld.Get();

	if (Verb == TEXT("ActivateTarget"))
	{
		Items.Add(FName(*(TEXT("Activated_") + Arg)));
		const FName TargetId(*Arg);
		for (auto It = QuestActors.CreateConstKeyIterator(TargetId); It; ++It)
		{
			if (AQuestTarget* Target = Cast<AQuestTarget>(It.Value().Get()))
			{
				Target->SetActivated(true, false);
			}
		}
	}
	else if (Verb == TEXT("GiveItem"))
	{
		GiveItem(FName(*Arg), true);
	}
	else if (Verb == TEXT("ShowNote"))
	{
		OpenNote(FName(*Arg));
	}
	else if (Verb == TEXT("UnlockRegion"))
	{
		UnlockRegion(FName(*Arg), true);
	}
	else if (Verb == TEXT("WakePrincess"))
	{
		bPrincessAwake = true;
		if (APrincessCharacter* Princess = FindPrincess())
		{
			InOutDelay = FMath::Max(InOutDelay, Princess->PlayWakeSequence(GetTraveller()));
		}
		InOutDelay = FMath::Max(InOutDelay, 4.5f);
	}
	else if (Verb == TEXT("LiftCurse"))
	{
		bCurseLifted = true;
		if (World)
		{
			for (TActorIterator<AIslandAtmosphere> It(World); It; ++It)
			{
				It->SetCurseLifted(true, false);
			}
		}
	}
	else if (Verb == TEXT("PrincessFollow"))
	{
		bPrincessFollowing = true;
		if (APrincessCharacter* Princess = FindPrincess())
		{
			Princess->SetFollowing(true);
		}
	}
	else if (Verb == TEXT("Credits"))
	{
		bShowCredits = true;
		CreditsStart = Now();
	}
	else
	{
		UE_LOG(LogIsland, Warning, TEXT("Unknown story action '%s'"), *Action);
	}
}

// ------------------------------------------------------------------ World state

void UIslandStorySubsystem::ApplyWorldState()
{
	UWorld* World = CurrentWorld.Get();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AQuestTarget> It(World); It; ++It)
	{
		AQuestTarget* Target = *It;
		if (ConsumedTargets.Contains(Target->GetUniqueKey()) && Target->bConsumeOnUse)
		{
			Target->Consume();
		}
		if (Items.Contains(FName(*(TEXT("Activated_") + Target->QuestId.ToString()))))
		{
			Target->SetActivated(true, true);
		}
	}
	for (TActorIterator<ARegionGate> It(World); It; ++It)
	{
		It->SetOpen(IsRegionUnlocked(It->RegionId), false);
	}
	for (TActorIterator<AIslandAtmosphere> It(World); It; ++It)
	{
		It->SetCurseLifted(bCurseLifted, true);
	}
	if (APrincessCharacter* Princess = FindPrincess())
	{
		Princess->SetAwake(bPrincessAwake);
		Princess->SetFollowing(bPrincessFollowing);
	}
	RefreshTargets();
}

void UIslandStorySubsystem::RefreshTargets()
{
	UWorld* World = CurrentWorld.Get();
	if (!World)
	{
		return;
	}
	for (TActorIterator<AQuestTarget> It(World); It; ++It)
	{
		It->SetHighlighted(IsTargetCurrent(It->QuestId, It->SequenceIndex));
	}
}

void UIslandStorySubsystem::SetSequenceTargetsActivated(FName QuestId, bool bActivated)
{
	for (auto It = QuestActors.CreateConstKeyIterator(QuestId); It; ++It)
	{
		if (AQuestTarget* Target = Cast<AQuestTarget>(It.Value().Get()))
		{
			Target->SetActivated(bActivated, false);
		}
	}
}

// ------------------------------------------------------------------ Regions

void UIslandStorySubsystem::RegisterRegion(ARegionVolume* Region)
{
	Regions.AddUnique(Region);
}

void UIslandStorySubsystem::UnregisterRegion(ARegionVolume* Region)
{
	Regions.Remove(Region);
}

ARegionVolume* UIslandStorySubsystem::FindRegionAt(const FVector& Location) const
{
	ARegionVolume* Best = nullptr;
	float BestArea = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<ARegionVolume>& Weak : Regions)
	{
		ARegionVolume* Region = Weak.Get();
		if (Region && Region->ContainsLocation(Location))
		{
			const float Area = Region->GetArea();
			if (Area < BestArea)
			{
				BestArea = Area;
				Best = Region;
			}
		}
	}
	return Best;
}

bool UIslandStorySubsystem::IsRegionUnlocked(FName Id) const
{
	if (Id.IsNone() || UnlockedRegions.Contains(Id))
	{
		return true;
	}
	// A region with no locked message (the Sicka Dynasty town) is always open, also in saves made before it existed.
	const FRegionInfo* Info = RegionInfo.Find(Id);
	return Info && Info->LockedMessage.IsEmpty();
}

void UIslandStorySubsystem::DiscoverRegion(FName Id)
{
	if (Id.IsNone() || DiscoveredRegions.Contains(Id))
	{
		return;
	}
	DiscoveredRegions.Add(Id);
	ShowBanner(LOCTEXT("Discovered", "LOCATION DISCOVERED"), GetRegionName(Id), 3.5f);
}

void UIslandStorySubsystem::UnlockRegion(FName Id, bool bAnnounce)
{
	if (Id.IsNone() || UnlockedRegions.Contains(Id))
	{
		return;
	}
	UnlockedRegions.Add(Id);
	if (UWorld* World = CurrentWorld.Get())
	{
		for (TActorIterator<ARegionGate> It(World); It; ++It)
		{
			if (It->RegionId == Id)
			{
				It->SetOpen(true, bAnnounce);
			}
		}
	}
	if (bAnnounce)
	{
		ShowToast(FText::Format(LOCTEXT("NewArea", "New area open: {0}"), GetRegionName(Id)));
	}
}

FText UIslandStorySubsystem::GetRegionName(FName Id) const
{
	const FRegionInfo* Info = RegionInfo.Find(Id);
	return Info ? Info->Name : FText::FromName(Id);
}

FText UIslandStorySubsystem::GetRegionLockedMessage(FName Id) const
{
	const FRegionInfo* Info = RegionInfo.Find(Id);
	return Info && !Info->LockedMessage.IsEmpty() ? Info->LockedMessage : LOCTEXT("Locked", "You can't go there yet.");
}

// ------------------------------------------------------------------ Quest actors

void UIslandStorySubsystem::RegisterQuestActor(FName QuestId, AActor* Actor)
{
	if (!QuestId.IsNone() && Actor)
	{
		QuestActors.AddUnique(QuestId, Actor);
	}
}

void UIslandStorySubsystem::UnregisterQuestActor(FName QuestId, AActor* Actor)
{
	QuestActors.Remove(QuestId, Actor);
}

AActor* UIslandStorySubsystem::FindQuestActor(FName QuestId, int32 SequenceIndex) const
{
	const APawn* Pawn = GetPlayerPawn();
	const FVector From = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	AActor* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	for (auto It = QuestActors.CreateConstKeyIterator(QuestId); It; ++It)
	{
		AActor* Actor = It.Value().Get();
		if (!Actor)
		{
			continue;
		}
		if (const AQuestTarget* Target = Cast<AQuestTarget>(Actor))
		{
			if (Target->IsConsumed() || ConsumedTargets.Contains(Target->GetUniqueKey()))
			{
				continue;
			}
			if (SequenceIndex >= 0 && Target->SequenceIndex != SequenceIndex)
			{
				continue;
			}
		}
		const double D = FVector::DistSquared(From, Actor->GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Best = Actor;
		}
	}
	return Best;
}

bool UIslandStorySubsystem::IsTargetCurrent(FName QuestId, int32 SequenceIndex) const
{
	const FQuestStep* Step = GetCurrentStep();
	if (!Step || bCompleting || !bStoryStarted || Step->Target != QuestId)
	{
		return false;
	}
	switch (Step->Type)
	{
	case EQuestStepType::Interact:
	case EQuestStepType::Collect:
		return true;
	case EQuestStepType::Sequence:
		return SequenceIndex == Progress;
	default:
		return false;
	}
}

bool UIslandStorySubsystem::CanInteractWithTarget(FName QuestId, FName UniqueKey, int32 SequenceIndex, bool bAlwaysInteractable) const
{
	if (ConsumedTargets.Contains(UniqueKey) && QuestId == FName(TEXT("LostPage")))
	{
		return false;
	}
	if (bAlwaysInteractable)
	{
		return true;
	}
	const FQuestStep* Step = GetCurrentStep();
	if (!Step || bCompleting || !bStoryStarted || Step->Target != QuestId)
	{
		return false;
	}
	switch (Step->Type)
	{
	case EQuestStepType::Interact:
		return true;
	case EQuestStepType::Collect:
		return !ConsumedTargets.Contains(UniqueKey);
	case EQuestStepType::Sequence:
		return true;
	default:
		return false;
	}
}

void UIslandStorySubsystem::OpenNoteIfExists(FName UniqueKey, FName QuestId)
{
	if (Notes.Contains(UniqueKey))
	{
		OpenNote(UniqueKey);
	}
	else if (Notes.Contains(QuestId))
	{
		OpenNote(QuestId);
	}
}

void UIslandStorySubsystem::NotifyTargetInteracted(AActor* TargetActor, FName QuestId, FName UniqueKey, int32 SequenceIndex)
{
	AQuestTarget* Target = Cast<AQuestTarget>(TargetActor);

	// Optional collectibles, available any time.
	if (QuestId == FName(TEXT("LostPage")))
	{
		if (ConsumedTargets.Contains(UniqueKey))
		{
			return;
		}
		ConsumedTargets.Add(UniqueKey);
		if (Target)
		{
			Target->Consume();
		}
		ShowToast(FText::Format(LOCTEXT("PageFound", "Lost page found  ({0}/{1})"), GetLostPagesFound(), TotalLostPages));
		OpenNote(UniqueKey);
		SaveCheckpoint(false);
		return;
	}

	const FQuestStep* StepPtr = GetCurrentStep();
	if (!StepPtr || bCompleting || StepPtr->Target != QuestId)
	{
		OpenNoteIfExists(UniqueKey, QuestId);
		return;
	}
	const FQuestStep& Step = *StepPtr;

	switch (Step.Type)
	{
	case EQuestStepType::Interact:
		OpenNoteIfExists(UniqueKey, QuestId);
		CompleteCurrentStep();
		break;

	case EQuestStepType::Collect:
		if (ConsumedTargets.Contains(UniqueKey))
		{
			return;
		}
		ConsumedTargets.Add(UniqueKey);
		if (Target && Target->bConsumeOnUse)
		{
			Target->Consume();
		}
		else if (Target)
		{
			Target->SetActivated(true, false);
		}
		++Progress;
		OpenNoteIfExists(UniqueKey, QuestId);
		ShowToast(FText::Format(LOCTEXT("Collected", "{0} / {1}"), Progress, Step.Count));
		RefreshTargets();
		if (Progress >= Step.Count)
		{
			CompleteCurrentStep();
		}
		else
		{
			SaveCheckpoint(false);
		}
		break;

	case EQuestStepType::Sequence:
		if (Target && Target->IsActivated())
		{
			return;
		}
		if (SequenceIndex == Progress)
		{
			if (Target)
			{
				Target->SetActivated(true, false);
			}
			++Progress;
			RefreshTargets();
			if (Progress >= Step.Count)
			{
				CompleteCurrentStep();
			}
		}
		else
		{
			ShowToast(Step.MistakeText.IsEmpty() ? LOCTEXT("Mistake", "Nothing happens. The order must be wrong.") : Step.MistakeText);
			if (Step.bResetOnMistake)
			{
				Progress = 0;
				SetSequenceTargetsActivated(QuestId, false);
			}
			RefreshTargets();
		}
		break;

	default:
		OpenNoteIfExists(UniqueKey, QuestId);
		break;
	}
}

void UIslandStorySubsystem::NotifyTargetReached(FName QuestId)
{
	const FQuestStep* Step = GetCurrentStep();
	if (Step && !bCompleting && bStoryStarted && Step->Type == EQuestStepType::Reach && Step->Target == QuestId)
	{
		CompleteCurrentStep();
	}
}

void UIslandStorySubsystem::NotifyBoarded()
{
	const FQuestStep* Step = GetCurrentStep();
	if (Step && !bCompleting && bStoryStarted && Step->Type == EQuestStepType::Board)
	{
		CompleteCurrentStep();
	}
}

void UIslandStorySubsystem::NotifyDocked(FName DockId)
{
	const FQuestStep* Step = GetCurrentStep();
	if (Step && !bCompleting && bStoryStarted && Step->Type == EQuestStepType::Dock && Step->Target == DockId)
	{
		CompleteCurrentStep();
	}
}

// ------------------------------------------------------------------ Items

void UIslandStorySubsystem::GiveItem(FName Item, bool bAnnounce)
{
	if (Items.Contains(Item))
	{
		return;
	}
	Items.Add(Item);
	if (bAnnounce)
	{
		FString Pretty = FName::NameToDisplayString(Item.ToString(), false);
		ShowToast(FText::Format(LOCTEXT("Obtained", "Obtained: {0}"), FText::FromString(Pretty)));
	}
	if (Item == FName(TEXT("RoyalMap")))
	{
		if (UWorld* World = CurrentWorld.Get())
		{
			for (TActorIterator<AIslandMapCapture> It(World); It; ++It)
			{
				It->RequestCapture();
			}
		}
	}
}

int32 UIslandStorySubsystem::GetLostPagesFound() const
{
	int32 Count = 0;
	for (const FName& Key : ConsumedTargets)
	{
		if (Key.ToString().StartsWith(TEXT("LostPage")))
		{
			++Count;
		}
	}
	return Count;
}

// ------------------------------------------------------------------ Dialogue

void UIslandStorySubsystem::PlayDialogue(const FString& Key, TFunction<void()> OnFinished)
{
	const TArray<FDialogueLine>* Lines = Dialogues.Find(Key);
	if (!Lines || Lines->Num() == 0)
	{
		UE_LOG(LogIsland, Warning, TEXT("Dialogue '%s' not found"), *Key);
		if (OnFinished)
		{
			OnFinished();
		}
		return;
	}
	// Finish whatever was playing so its callback is not lost.
	if (IsDialogueActive() && DialogueFinished)
	{
		TFunction<void()> Old = MoveTemp(DialogueFinished);
		DialogueFinished = nullptr;
		Old();
	}
	DialogueQueue = *Lines;
	DialogueIndex = 0;
	LineElapsed = 0.f;
	DialogueFinished = MoveTemp(OnFinished);
}

void UIslandStorySubsystem::AdvanceDialogue()
{
	if (!IsDialogueActive())
	{
		return;
	}
	LineElapsed = 0.f;
	++DialogueIndex;
	if (!DialogueQueue.IsValidIndex(DialogueIndex))
	{
		DialogueIndex = -1;
		DialogueQueue.Reset();
		if (DialogueFinished)
		{
			TFunction<void()> Callback = MoveTemp(DialogueFinished);
			DialogueFinished = nullptr;
			Callback();
		}
	}
}

// ------------------------------------------------------------------ Notes

void UIslandStorySubsystem::OpenNote(FName Key)
{
	if (!Notes.Contains(Key))
	{
		return;
	}
	OpenNoteKey = Key;
	ReadNotes.AddUnique(Key);
	if (UWorld* World = CurrentWorld.Get())
	{
		if (!World->IsPaused())
		{
			UGameplayStatics::SetGamePaused(World, true);
			bPausedForNote = true;
		}
	}
}

void UIslandStorySubsystem::CloseNote()
{
	OpenNoteKey = NAME_None;
	if (bPausedForNote)
	{
		bPausedForNote = false;
		if (UWorld* World = CurrentWorld.Get())
		{
			UGameplayStatics::SetGamePaused(World, false);
		}
	}
}

// ------------------------------------------------------------------ UI

void UIslandStorySubsystem::ShowBanner(const FText& Title, const FText& Sub, float Duration)
{
	if (BannerQueue.Num() == 0)
	{
		BannerStart = Now();
	}
	FIslandBanner Banner;
	Banner.Title = Title;
	Banner.Sub = Sub;
	Banner.Duration = Duration;
	BannerQueue.Add(Banner);
}

const FIslandBanner* UIslandStorySubsystem::GetActiveBanner(float& OutAlpha) const
{
	if (BannerQueue.Num() == 0)
	{
		return nullptr;
	}
	const FIslandBanner& Banner = BannerQueue[0];
	const float T = (float)(Now() - BannerStart);
	const float FadeIn = FMath::Clamp(T / 0.5f, 0.f, 1.f);
	const float FadeOut = FMath::Clamp((Banner.Duration - T) / 0.7f, 0.f, 1.f);
	OutAlpha = FMath::Min(FadeIn, FadeOut);
	return &Banner;
}

void UIslandStorySubsystem::ShowToast(const FText& Text)
{
	FIslandToast Toast;
	Toast.Text = Text;
	Toast.Time = Now();
	Toasts.Add(Toast);
	if (Toasts.Num() > 4)
	{
		Toasts.RemoveAt(0);
	}
}

double UIslandStorySubsystem::GetCreditsElapsed() const
{
	return bShowCredits ? Now() - CreditsStart : 0.0;
}

// ------------------------------------------------------------------ Save / load

ATravellerCharacter* UIslandStorySubsystem::GetTraveller() const
{
	if (UWorld* World = CurrentWorld.Get())
	{
		for (TActorIterator<ATravellerCharacter> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

APawn* UIslandStorySubsystem::GetPlayerPawn() const
{
	UWorld* World = CurrentWorld.Get();
	return World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
}

APrincessCharacter* UIslandStorySubsystem::FindPrincess() const
{
	if (UWorld* World = CurrentWorld.Get())
	{
		for (TActorIterator<APrincessCharacter> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

ATravellerBoat* UIslandStorySubsystem::FindBoat() const
{
	if (UWorld* World = CurrentWorld.Get())
	{
		for (TActorIterator<ATravellerBoat> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void UIslandStorySubsystem::SaveCheckpoint(bool bAnnounce)
{
	UIslandSaveGame* Save = Cast<UIslandSaveGame>(UGameplayStatics::CreateSaveGameObject(UIslandSaveGame::StaticClass()));
	Save->StepIndex = CurrentStep;
	Save->Progress = Progress;
	Save->UnlockedRegions = UnlockedRegions.Array();
	Save->DiscoveredRegions = DiscoveredRegions.Array();
	Save->Items = Items.Array();
	Save->ConsumedTargets = ConsumedTargets.Array();
	Save->ReadNotes = ReadNotes;
	Save->bCurseLifted = bCurseLifted;
	Save->bPrincessAwake = bPrincessAwake;
	Save->bPrincessFollowing = bPrincessFollowing;
	Save->PlayTimeSeconds = PlayTime;
	if (const FMissionInfo* Mission = GetCurrentMission())
	{
		Save->SaveDescription = Mission->Title.ToString();
	}
	if (ATravellerCharacter* Traveller = GetTraveller())
	{
		Save->bInBoat = Traveller->IsInBoat();
		Save->PlayerTransform = Traveller->GetSafeTransform();
	}
	if (ATravellerBoat* Boat = FindBoat())
	{
		Save->BoatTransform = Boat->GetActorTransform();
	}
	UGameplayStatics::SaveGameToSlot(Save, SaveSlotName, 0);
	if (bAnnounce)
	{
		ShowToast(LOCTEXT("Saved", "Checkpoint reached. Game saved."));
	}
}

bool UIslandStorySubsystem::LoadSaveInto()
{
	UIslandSaveGame* Save = Cast<UIslandSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, 0));
	if (!Save)
	{
		return false;
	}
	ResetState();
	PendingSave = Save;
	CurrentStep = FMath::Clamp(Save->StepIndex, 0, FMath::Max(0, Steps.Num() - 1));
	Progress = Save->Progress;
	UnlockedRegions = TSet<FName>(Save->UnlockedRegions);
	DiscoveredRegions = TSet<FName>(Save->DiscoveredRegions);
	Items = TSet<FName>(Save->Items);
	ConsumedTargets = TSet<FName>(Save->ConsumedTargets);
	ReadNotes = Save->ReadNotes;
	bCurseLifted = Save->bCurseLifted;
	bPrincessAwake = Save->bPrincessAwake;
	bPrincessFollowing = Save->bPrincessFollowing;
	PlayTime = Save->PlayTimeSeconds;
	return true;
}

void UIslandStorySubsystem::PlacePlayerFromSave()
{
	UIslandSaveGame* Save = PendingSave;
	PendingSave = nullptr;
	if (!Save)
	{
		return;
	}
	ATravellerCharacter* Traveller = GetTraveller();
	ATravellerBoat* Boat = FindBoat();
	if (Boat && !Save->BoatTransform.GetLocation().IsNearlyZero())
	{
		Boat->SetActorTransform(Save->BoatTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (!Traveller)
	{
		return;
	}
	if (Save->bInBoat && Boat)
	{
		Traveller->BoardBoat(Boat, true);
	}
	else
	{
		Traveller->TeleportTraveller(Save->PlayerTransform.GetLocation(), Save->PlayerTransform.Rotator());
		if (APrincessCharacter* Princess = FindPrincess())
		{
			if (bPrincessFollowing)
			{
				Princess->TeleportNear(Traveller);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE

#if !UE_BUILD_SHIPPING
namespace
{
	// Logs the head bone and the centre lip / nose bones of each MetaHuman face, to line up the kiss.
	void DevLogFaces(ACharacter* A, ACharacter* B)
	{
		for (ACharacter* C : {A, B})
		{
			if (!C || !C->GetMesh())
			{
				continue;
			}
			UE_LOG(LogIsland, Display, TEXT("Dev face %s: head bone %s"), *C->GetName(), *C->GetMesh()->GetSocketLocation(TEXT("head")).ToString());
			TArray<UChildActorComponent*> Kids;
			C->GetComponents(Kids);
			for (UChildActorComponent* Kid : Kids)
			{
				AActor* Look = Kid->GetChildActor();
				if (!Look)
				{
					continue;
				}
				TArray<USkeletalMeshComponent*> Parts;
				Look->GetComponents(Parts);
				for (USkeletalMeshComponent* Part : Parts)
				{
					if (Part->GetFName() != TEXT("Face"))
					{
						continue;
					}
					TArray<FName> Names;
					Part->GetBoneNames(Names);
					int32 Logged = 0;
					for (const FName& N : Names)
					{
						const FString S = N.ToString();
						if ((S.Contains(TEXT("_C_Lip")) || S.Contains(TEXT("_C_Nose")) || S.Contains(TEXT("_C_Jaw"))) && Logged < 16)
						{
							UE_LOG(LogIsland, Display, TEXT("Dev face %s: %s %s"), *C->GetName(), *S, *Part->GetBoneLocation(N).ToString());
							++Logged;
						}
					}
					if (Logged == 0)
					{
						UE_LOG(LogIsland, Display, TEXT("Dev face %s: no centre lip bones among %d (first %s)"), *C->GetName(), Names.Num(), Names.Num() ? *Names[0].ToString() : TEXT("-"));
					}
				}
			}
		}
	}
}

void UIslandStorySubsystem::TickDevScript(float DeltaTime)
{
	static const bool bWalk = FParse::Param(FCommandLine::Get(), TEXT("IslandWalk"));
	static const bool bKiss = FParse::Param(FCommandLine::Get(), TEXT("IslandAutoKiss"));
	if ((!bWalk && !bKiss) || DevStage < 0)
	{
		return;
	}
	ATravellerCharacter* Traveller = GetTraveller();
	if (!Traveller || Traveller->IsInBoat())
	{
		return;
	}
	DevClock += DeltaTime;
	auto Shot = [this](const TCHAR* Name)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Screenshots/Dev") / FString::Printf(TEXT("%02d_%s.png"), DevShot++, Name);
		FScreenshotRequest::RequestScreenshot(File, false, false);
		UE_LOG(LogIsland, Display, TEXT("Dev screenshot %s"), *File);
	};

	// Path from the deck, through the front door, up the ladder to the bedside.
	static const FVector Path[] = {
		FVector(1250, -437, 0), FVector(1060, -437, 0), FVector(880, -437, 0), FVector(640, -640, 0),
		FVector(540, -600, 0), FVector(540, -330, 0), FVector(380, -320, 0), FVector(130, -470, 0) };
	constexpr int32 NumPath = UE_ARRAY_COUNT(Path);

	if (DevStage == 0 && DevClock > 4.f)
	{
		if (bWalk)
		{
			Traveller->TeleportTraveller(FVector(1330, -437, 360), FRotator(0, 180, 0));
			DevStage = 1;
			DevWaypoint = 0;
			DevWaypointTime = 0.f;
			Shot(TEXT("Deck"));
		}
		else
		{
			DevStage = 2;
			DevClock = 0.f;
		}
		return;
	}
	if (DevStage == 1)
	{
		DevWaypointTime += DeltaTime;
		DevLogTime += DeltaTime;
		const FVector Loc = Traveller->GetActorLocation();
		if (DevLogTime > 1.f)
		{
			DevLogTime = 0.f;
			UE_LOG(LogIsland, Display, TEXT("Dev walk: wp %d at %s"), DevWaypoint, *Loc.ToString());
		}
		for (TActorIterator<ACabinDoor> It(CurrentWorld.Get()); It; ++It)
		{
			if (!It->IsOpen() && FVector::Dist2D(It->GetActorLocation(), Loc) < 260.f)
			{
				It->Interact(Traveller);
				UE_LOG(LogIsland, Display, TEXT("Dev walk: opened the door"));
			}
		}
		const FVector Goal = Path[DevWaypoint];
		const FVector To = FVector(Goal.X - Loc.X, Goal.Y - Loc.Y, 0.f);
		if (To.Size() < 45.f)
		{
			UE_LOG(LogIsland, Display, TEXT("Dev walk: reached wp %d at %s after %.1fs"), DevWaypoint, *Loc.ToString(), DevWaypointTime);
			if (DevWaypoint == 2 || DevWaypoint == 5 || DevWaypoint == NumPath - 1)
			{
				Shot(DevWaypoint == 2 ? TEXT("Inside") : (DevWaypoint == 5 ? TEXT("LadderTop") : TEXT("Bedside")));
			}
			DevWaypointTime = 0.f;
			if (++DevWaypoint >= NumPath)
			{
				DevStage = bKiss ? 2 : -1;
				DevClock = 0.f;
				UE_LOG(LogIsland, Display, TEXT("Dev walk: done"));
			}
			return;
		}
		if (DevWaypointTime > 15.f)
		{
			UE_LOG(LogIsland, Warning, TEXT("Dev walk: STUCK before wp %d at %s"), DevWaypoint, *Loc.ToString());
			Shot(TEXT("Stuck"));
			DevStage = -1;
			return;
		}
		Traveller->SetActorRotation(FRotator(0.f, To.Rotation().Yaw, 0.f));
		Traveller->AddMovementInput(To.GetSafeNormal(), 1.f);
		return;
	}
	if (DevStage == 2 && DevClock > 1.5f)
	{
		if (APrincessCharacter* Princess = FindPrincess())
		{
			UE_LOG(LogIsland, Display, TEXT("Dev kiss: interacting (can=%d)"), Princess->CanInteract(Traveller) ? 1 : 0);
			Princess->Interact(Traveller);
		}
		DevStage = 3;
		DevClock = 0.f;
		return;
	}
	if (DevStage == 3)
	{
		static const float Times[] = { 1.3f, 2.0f, 2.7f, 3.4f, 4.2f, 8.0f };
		static const TCHAR* Names[] = { TEXT("KissWide"), TEXT("KissLean"), TEXT("KissClose"), TEXT("KissGlow"), TEXT("KissWhite"), TEXT("Awake") };
		const int32 Next = DevWaypoint >= 100 ? DevWaypoint - 100 : 0;
		if (Next < UE_ARRAY_COUNT(Times) && DevClock >= Times[Next])
		{
			Shot(Names[Next]);
			if (Next == 1 || Next == 2)
			{
				DevLogFaces(GetTraveller(), FindPrincess());
			}
			DevWaypoint = 100 + Next + 1;
		}
		if (Next >= UE_ARRAY_COUNT(Times))
		{
			DevStage = -1;
		}
	}
}
#endif

#if !UE_BUILD_SHIPPING
void UIslandStorySubsystem::TickDevTour(float DeltaTime)
{
	static const bool bTour = FParse::Param(FCommandLine::Get(), TEXT("IslandTour"));
	static const bool bScripted = FParse::Param(FCommandLine::Get(), TEXT("IslandWalk")) || FParse::Param(FCommandLine::Get(), TEXT("IslandAutoKiss"));
	if (bScripted && DevStage >= 0)
	{
		return;   // let the walk / kiss script finish first
	}
	UWorld* World = CurrentWorld.Get();
	if (!bTour || TourStage < 0 || !World)
	{
		return;
	}
	ATravellerCharacter* Traveller = GetTraveller();
	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	if (!Traveller || !PC || Traveller->IsInBoat())
	{
		return;
	}
	TourClock += DeltaTime;
	auto Shot = [this](const TCHAR* Name)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Screenshots/Dev") / FString::Printf(TEXT("%02d_%s.png"), DevShot++, Name);
		FScreenshotRequest::RequestScreenshot(File, false, false);
		UE_LOG(LogIsland, Display, TEXT("Dev screenshot %s"), *File);
	};
	auto GroundZ = [World](float X, float Y)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DevTourGround), false);
		return World->LineTraceSingleByChannel(Hit, FVector(X, Y, 60000.f), FVector(X, Y, -20000.f), ECC_Visibility, Params) ? Hit.ImpactPoint.Z : 0.f;
	};
	auto View = [this, World, PC](const FVector& From, const FVector& To)
	{
		if (!TourCam)
		{
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			TourCam = World->SpawnActor<ACameraActor>(From, FRotator::ZeroRotator, SP);
			TourCam->GetCameraComponent()->SetFieldOfView(70.f);
			TourCam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		TourCam->SetActorLocationAndRotation(From, (To - From).Rotation());
		PC->SetViewTarget(TourCam);
	};
	ATravellerBike* Bike = nullptr;
	for (TActorIterator<ATravellerBike> It(World); It; ++It)
	{
		Bike = *It;
		break;
	}
	APrincessCharacter* Princess = nullptr;
	for (TActorIterator<APrincessCharacter> It(World); It; ++It)
	{
		Princess = *It;
		break;
	}
	if (!Bike)
	{
		UE_LOG(LogIsland, Warning, TEXT("Dev tour: no motorbike in the level"));
		TourStage = -1;
		return;
	}
	const FVector BikeLoc = Bike->GetActorLocation();
	switch (TourStage)
	{
	case 0:
		if (TourClock > 3.f)
		{
			// Aurelia awake and with him, so she rides pillion.
			Traveller->TeleportTraveller(BikeLoc - Bike->GetActorRightVector() * 160.f + FVector(0, 0, 60.f), Bike->GetActorRotation());
			if (Princess)
			{
				Princess->SetAwake(true);
				Princess->SetFollowing(true);
				Princess->TeleportNear(Traveller);
			}
			const float G = GroundZ(-44000.f, 0.f);
			View(FVector(-50500.f, -5200.f, G + 1400.f), FVector(-43500.f, 0.f, G + 250.f));
			++TourStage;
		}
		break;
	case 1:
		if (TourClock > 7.f)
		{
			Shot(TEXT("Village"));
			View(BikeLoc + Bike->GetActorRotation().RotateVector(FVector(260.f, -330.f, 120.f)), BikeLoc + FVector(0, 0, 20.f));
			++TourStage;
		}
		break;
	case 2:
		if (TourClock > 9.f)
		{
			Shot(TEXT("Bike"));
			PC->SetViewTarget(Traveller);
			UE_LOG(LogIsland, Display, TEXT("Dev tour: getting on the bike (can=%d)"), Bike->CanInteract(Traveller) ? 1 : 0);
			Bike->Interact(Traveller);
			++TourStage;
		}
		break;
	case 3:
		if (TourClock > 11.f)
		{
			Shot(TEXT("Mounted"));
			UE_LOG(LogIsland, Display, TEXT("Dev tour: riding (pawn %s, pillion %d)"), PC->GetPawn() ? *PC->GetPawn()->GetName() : TEXT("none"),
				Princess && Princess->IsOnBike() ? 1 : 0);
			++TourStage;
		}
		break;
	case 4:
	case 5:
	case 6:
		// Ride inland along a gentle S, flat out after a few seconds.
		Bike->SetBoost(TourClock > 15.f);
		Bike->MoveInput(FVector2D(0.35f * FMath::Sin(TourClock * 0.9f), 1.f));
		if (TourStage == 4 && TourClock > 14.f)
		{
			Shot(TEXT("Riding"));
			++TourStage;
		}
		else if (TourStage == 5 && TourClock > 15.8f)
		{
			Shot(TEXT("RidingFast"));
			++TourStage;
		}
		else if (TourStage == 6 && TourClock > 20.f)
		{
			++TourStage;
		}
		break;
	case 7:
		Bike->SetBoost(false);
		Bike->MoveInput(FVector2D(0.f, -1.f));
		if (FMath::Abs(Bike->GetSpeed()) < 150.f || TourClock > 26.f)
		{
			Bike->TryDismount();
			++TourStage;
		}
		break;
	case 8:
		if (TourClock > 28.f)
		{
			Shot(TEXT("OffBike"));
			UE_LOG(LogIsland, Display, TEXT("Dev tour: off the bike at %s (traveller on bike %d, princess on bike %d)"), *Traveller->GetActorLocation().ToString(),
				Traveller->IsOnBike() ? 1 : 0, Princess && Princess->IsOnBike() ? 1 : 0);
			TourClock = 100.f;
			TourRuin = 0;
			++TourStage;
		}
		break;
	case 9:
	{
		// Each ruin framed from ~26 m, then views down a few roads (to see the streets), then shoot.
		TArray<AActor*> Ruins;
		TArray<FVector> Eyes, Looks;
		TArray<FString> Names;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("DressRuin")))
			{
				Ruins.Add(*It);
				const FVector C = It->GetActorLocation();
				Eyes.Add(C + FVector(-2100.f, -1500.f, 700.f));
				Looks.Add(C + FVector(0, 0, 150.f));
				Names.Add(FString::Printf(TEXT("Ruin%d"), Names.Num()));
			}
		}
		int32 RoadNo = 0;
		for (TActorIterator<AIslandRoad> It(World); It && RoadNo < 6; ++It)
		{
			const TArray<FVector>& P = It->Points;
			if (P.Num() < 40)
			{
				continue;
			}
			const int32 M = P.Num() / 2;
			const FVector Dir = (P[M + 10] - P[M - 10]).GetSafeNormal2D();
			Eyes.Add(P[M - 14] + FVector(0, 0, 700.f) - Dir * 300.f);
			Looks.Add(P[M + 10] + FVector(0, 0, 100.f));
			Names.Add(FString::Printf(TEXT("Road_%s"), *It->GetActorLabel().RightChop(5)));
			++RoadNo;
		}
		// Extra views for checking level changes: Saved/TourViews.txt, one per line "Name EyeX EyeY EyeZ LookX LookY LookZ".
		// A Z below -90000 means "that far above the ground there".
		TArray<FString> ViewLines;
		if (FFileHelper::LoadFileToStringArray(ViewLines, *(FPaths::ProjectSavedDir() / TEXT("TourViews.txt"))))
		{
			for (const FString& Line : ViewLines)
			{
				TArray<FString> F;
				Line.ParseIntoArrayWS(F);
				if (F.Num() < 7)
				{
					continue;
				}
				auto Z = [&](int32 I) { const float V = FCString::Atof(*F[I + 2]); return V < -90000.f ? GroundZ(FCString::Atof(*F[I]), FCString::Atof(*F[I + 1])) + (-90000.f - V) : V; };
				Eyes.Add(FVector(FCString::Atof(*F[1]), FCString::Atof(*F[2]), Z(1)));
				Looks.Add(FVector(FCString::Atof(*F[4]), FCString::Atof(*F[5]), Z(4)));
				Names.Add(F[0]);
			}
		}
		if (TourRuin >= Eyes.Num())
		{
			UE_LOG(LogIsland, Display, TEXT("Dev tour: done (%d ruins)"), Ruins.Num());
			PC->SetViewTarget(PC->GetPawn());
			// Then walk far from the bike (beside the last ruin) to test the compass icon, the call and the map.
			if (Ruins.Num() > 0)
			{
				const FVector R = Ruins.Last()->GetActorLocation() + FVector(-2600.f, 0.f, 0.f);
				Traveller->TeleportTraveller(FVector(R.X, R.Y, GroundZ(R.X, R.Y) + 120.f), FRotator(0.f, 0.f, 0.f));
			}
			TourClock = 0.f;
			TourStage = 10;
			break;
		}
		if (!bTourViewed)
		{
			View(Eyes[TourRuin], Looks[TourRuin]);
			bTourViewed = true;
			TourClock = 100.f;
		}
		else if (TourClock > 102.6f)
		{
			Shot(*Names[TourRuin]);
			++TourRuin;
			bTourViewed = false;
		}
		break;
	}
	case 10:
		if (TourClock > 1.5f && DevShot >= 0 && !bTourViewed)
		{
			Shot(TEXT("CompassBike"));
			bTourViewed = true;
		}
		if (TourClock > 4.f)
		{
			UE_LOG(LogIsland, Display, TEXT("Dev tour: calling the bike from %s (bike at %s)"), *Traveller->GetActorLocation().ToString(), *Bike->GetActorLocation().ToString());
			Bike->SummonTo(Traveller);
			++TourStage;
		}
		break;
	case 11:
		if (TourClock > 6.f)
		{
			Shot(TEXT("Summoned"));
			if (AIslandPlayerController* IPC = Cast<AIslandPlayerController>(PC))
			{
				IPC->OpenMenu(EIslandMenu::Map);
			}
			++TourStage;
		}
		break;
	case 12:
		if (TourClock > 8.5f)
		{
			Shot(TEXT("MapBike"));
			++TourStage;
		}
		break;
	case 13:
		if (TourClock > 11.f)
		{
			if (AIslandPlayerController* IPC = Cast<AIslandPlayerController>(PC))
			{
				IPC->CloseMenu();
			}
			UE_LOG(LogIsland, Display, TEXT("Dev tour: finished"));
			TourStage = -1;
		}
		break;
	default:
		break;
	}
	TourLog -= DeltaTime;
	if (TourLog <= 0.f && TourStage >= 3 && TourStage <= 8)
	{
		TourLog = 1.f;
		UE_LOG(LogIsland, Display, TEXT("Dev tour t=%.1f bike at %s speed %.0f"), TourClock, *Bike->GetActorLocation().ToString(), Bike->GetSpeed());
	}
}
#endif
